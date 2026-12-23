// Audio thread only. Level 9 renders voices sequentially. Scratch never
// survives a call, and stays off the 1 KiB render stack.
namespace {
struct Scratch {
    u32 phase[FRAMES+1], shape[FRAMES];
    int osc2[FRAMES], env[FRAMES], vibrato[FRAMES], lfo[FRAMES];
    int mod[4][FRAMES], cut[FRAMES];
};
static Scratch work;

static void envelope(Voice& v,const int* e,bool capture){
    int eg=v.eg,stage=v.eg_stage;
    const int attack=4+(e[FATT]>>4),decay=6+(e[FDEC]>>4),release=6+(e[FREL]>>4);
    const int sustain=e[FSUS]*32767>>7;
    for(int i=0;i<FRAMES;++i){
        int prior=eg,oldStage=stage;
        if(stage==1){eg+=(32767-eg)>>attack;if(eg>=32500){eg=32767;stage=2;}}
        else if(stage==2)eg+=(sustain-eg)>>decay;
        else if(stage==3){eg-=eg>>release;if(eg<4){eg=0;stage=0;}}
        if(capture)work.env[i]=eg-16384;
        else if(prior==eg && oldStage==stage)break;
    }
    v.eg=eg;v.eg_stage=stage;
}

// Keep each route's Q15 rounding, including when both share a destination.
static unsigned modulation(Voice& v,const int* e,int wave){
    unsigned active=0;
    bool useLfo=false,useEnv=e[EGINT]!=0;
    for(int j=MOD1_SOURCE;j<=MOD2_SOURCE;j+=3){
        if(!e[j] || !e[j+2] || (e[j+1]==2 && wave!=1) || (e[j+1]==3 && wave!=4))continue;
        active|=1u<<(j-MOD1_SOURCE);
        if(e[j]==1)useLfo=true;
        else useEnv=true;
    }
    envelope(v,e,useEnv);
    u32 phase=v.l1phase,rate=0x3600u+u32(e[LFO_RATE])*0x1000u;
    v.l1phase+=rate*FRAMES;
    const int shape=e[LFO_SHAPE];
    if(e[CTRL2] || (useLfo && !shape))
        for(int i=0;i<FRAMES;++i)work.vibrato[i]=sine(phase+i*rate);
    if(useLfo && shape){
        for(int i=0;i<FRAMES;++i,phase+=rate)
            work.lfo[i]=shape==1?tri(phase):pulse(phase,0x80000000u);
    }
    unsigned mask=0;
    for(int j=MOD1_SOURCE;j<=MOD2_SOURCE;j+=3){
        if(!(active&(1u<<(j-MOD1_SOURCE))))continue;
        int dest=e[j+1],depth=e[j+2];
        const int* src=e[j]==2?work.env:shape?work.lfo:work.vibrato;
        int* __restrict__ dst=work.mod[dest];
        if(mask&(1u<<dest)){
            for(int i=0;i<FRAMES;++i)dst[i]+=qmul(src[i],depth);
        }else{
            for(int i=0;i<FRAMES;++i)dst[i]=qmul(src[i],depth);
        }
        mask|=1u<<dest;
    }
    return mask;
}

static void phases(Voice& v,const int* e,u32 step,unsigned mask,int* __restrict__ out){
    u32 ph=v.p1,sub=v.sub_phase;
    int oct=e[SUB_OCT],level=e[SUB_LEVEL],vib=e[CTRL2];
    if(!vib && !(mask&1)){
        for(int i=0;i<FRAMES;++i,ph+=step)work.phase[i]=ph;
        if(level){
            for(int i=0;i<FRAMES;++i,sub+=step>>oct)out[i]=pulse(sub,0x80000000u)*level>>7;
        }else sub+=(step>>oct)*FRAMES;
    }else{
        const int scale=step>>9,depth=step>>12;
        for(int i=0;i<FRAMES;++i){
            u32 inc=step;
            if(vib)inc+=u32(scale*qmul(work.vibrato[i],vib)>>4);
            if(mask&1)inc+=u32(depth*clamp(work.mod[0][i],-100,100)>>3);
            work.phase[i]=ph;
            ph+=inc;
            if(level)out[i]=pulse(sub,0x80000000u)*level>>7;
            sub+=inc>>oct;
        }
    }
    work.phase[FRAMES]=ph;
    v.p1=ph;v.sub_phase=sub;
}

static inline int basic(u32 phase,int wave,u32 width){
    if(wave==1)return pulse(phase,width);
    if(wave==2)return tri(phase);
    if(wave==3)return sine(phase);
    return saw(phase);
}

// Express the side oscillators as offsets from OSC1. This preserves wrapping
// and previously divergent phases even when detune is turned back to zero.
static void supersaw(Voice& v,u32 step,int ctrl,bool moving,bool audible,int* a){
    u32 lo=v.supersaw_p[0]-work.phase[0],midlo=v.supersaw_p[1]-work.phase[0];
    u32 midhi=v.supersaw_p[2]-work.phase[0],hi=v.supersaw_p[3]-work.phase[0];
    u32 spread=(step>>12)*ctrl;
    if(!moving && !audible){
        lo-=spread*FRAMES;midlo-=(spread>>1)*FRAMES;
        midhi+=(spread>>1)*FRAMES;hi+=spread*FRAMES;
    }else if(!moving && !(spread|lo|midlo|midhi|hi)){
        // 5*6554 != 32768. Retain the original gain even for coincident saws.
        for(int i=0;i<FRAMES;++i)a[i]=(saw(work.phase[i])*32770)>>15;
    }else{
        for(int i=0;i<FRAMES;++i){
            u32 p=work.phase[i];
            if(audible){
                int sum=saw(p)+saw(p+lo)+saw(p+midlo)+saw(p+midhi)+saw(p+hi);
                a[i]=sum*6554>>15;
            }
            if(moving)spread=(step>>12)*clamp(ctrl+work.mod[3][i],0,100);
            lo-=spread;midlo-=spread>>1;midhi+=spread>>1;hi+=spread;
        }
    }
    v.supersaw_p[0]=v.p1+lo;v.supersaw_p[1]=v.p1+midlo;
    v.supersaw_p[2]=v.p1+midhi;v.supersaw_p[3]=v.p1+hi;
}

template<int wave,bool triple>
static void unison(int* a,u32 lo,u32 hi,u32 detune){
    for(int i=0;i<FRAMES;++i,lo-=detune,hi+=detune){
        u32 p=work.phase[i],width=wave==1?work.shape[i]:0;
        int sum=a[i]+basic(p+lo,wave,width);
        a[i]=triple?((sum+basic(p+hi,wave,width))*10923)>>15:sum>>1;
    }
}
template<int wave>
static void layer(int* a,u32 lo,u32 hi,u32 detune,int mode){
    if(mode==1)unison<wave,false>(a,lo,hi,detune);
    else unison<wave,true>(a,lo,hi,detune);
}

// Noise at zero gain must still resume at exactly the same sample.
// Each column is noise32 iterated FRAMES times on a single input bit.
// Xorshift is linear under XOR, so this skips 128 muted samples at once.
static u32 skip_noise(u32 state){
    static const u32 columns[32]={
        0x7fcbb52du, 0x1d0936e9u, 0x83e2b377u, 0xd88c7e6fu,
        0x357cacfcu, 0x80465ae3u, 0x0946923bu, 0x91d0fac0u,
        0x243a2415u, 0x5a96b533u, 0x7ee95401u, 0x3d1a8771u,
        0xd69b681bu, 0xf9de1a0fu, 0x370b2b47u, 0xa0db100au,
        0x01d59a81u, 0x20cc5afdu, 0x22ffd71bu, 0x6211e4f6u,
        0xd6e2562cu, 0x4214ccd4u, 0x0c2741d1u, 0xe0468f85u,
        0xff4dd0d0u, 0x32809389u, 0x87b4d668u, 0x9537270cu,
        0xd36a4651u, 0x57afff10u, 0xd1a17042u, 0x586b8a48u,
    };
    u32 result=0;
    for(int i=0;i<32;++i,state>>=1)result^=columns[i] & (0u-(state&1u));
    return result;
}

static void oscillators(Voice& v,const int* p,const int* e,u32 step,unsigned mask,int* __restrict__ out){
    // Reuse vibrato scratch once all phases have been computed.
    int* a=work.vibrato;
    const int wave=e[W1],ctrl=p[CTRL1],mode=e[MOD2],level1=p[MIX1],level2=p[MIX2];
    bool ring=(mode&1) && level2,need1=level1 || ring;
    bool fm=need1 && wave==3 && ctrl;
    u32 ph=v.p2,step2=tuned(step,p[SEMI],e[TUNE2]);
    const int wave2=e[W2];
    if(level2 || fm){
        for(int i=0;i<FRAMES;++i){
            work.osc2[i]=basic(ph,wave2,0x80000000u);
            ph+=step2;
            if((mode&2) && work.phase[i+1]<work.phase[i])ph=0;
        }
    }else if(mode&2){
        // Only the most recent sync affects the final phase.
        int i=FRAMES;
        while(i && work.phase[i]>=work.phase[i-1])--i;
        ph=(i?0:ph)+step2*(FRAMES-i);
    }else ph+=step2*FRAMES;
    v.p2=ph;
    if(wave==4)supersaw(v,step,ctrl,mask&8,need1,a);
    else if(need1){
        if(fm){
            for(int i=0;i<FRAMES;++i)a[i]=sine(work.phase[i]+u32(work.osc2[i]*ctrl*128));
        }else if(wave==1){
            const u32 width=0x80000000u-u32(ctrl)*0x011f5c28u;
            for(int i=0;i<FRAMES;++i){
                int shift=(mask&4)?clamp(work.mod[2][i],-100,100)*5000000:0;
                work.shape[i]=u32(clamp(int(width>>1)+(shift>>1),0,0x7fffffff))<<1;
                a[i]=pulse(work.phase[i],work.shape[i]);
            }
        }else if(wave==2 && ctrl){
            int gain=256+ctrl*15;
            for(int i=0;i<FRAMES;++i)a[i]=folded(tri(work.phase[i]),gain);
        }else if(!wave && ctrl){
            const int mix=ctrl*327;
            for(int i=0;i<FRAMES;++i){
                int x=saw(work.phase[i]);
                a[i]=sat16(x+qmul(saw(work.phase[i]<<1)-x,mix));
            }
        }else{
            for(int i=0;i<FRAMES;++i)a[i]=basic(work.phase[i],wave,0);
        }
    }
    if(e[UNISON_MODE]){
        u32 lo=v.unison_lo-work.phase[0],hi=v.unison_hi-work.phase[0];
        u32 detune=(step>>12)*e[UNISON_DETUNE];
        v.unison_lo=v.p1+lo-detune*FRAMES;
        v.unison_hi=v.p1+hi+detune*FRAMES;
        // v1.3 phase modulation replaces the unison sum.
        if(need1 && !fm){
            int n=e[UNISON_MODE];
            switch(wave){
            case 1:layer<1>(a,lo,hi,detune,n);break;
            case 2:layer<2>(a,lo,hi,detune,n);break;
            case 3:layer<3>(a,lo,hi,detune,n);break;
            default:layer<0>(a,lo,hi,detune,n);break;
            }
        }
    }
    if(!e[SUB_LEVEL]){
        if(level1)for(int i=0;i<FRAMES;++i)out[i]=a[i]*level1>>7;
        else for(int i=0;i<FRAMES;++i)out[i]=0;
    }else if(level1)for(int i=0;i<FRAMES;++i)out[i]+=a[i]*level1>>7;
    if(level2){
        for(int i=0;i<FRAMES;++i){
            int b=work.osc2[i];
            if(ring)b=qmul(a[i],b);
            out[i]+=b*level2>>7;
        }
    }
    const int noise=p[MIXN],over=e[OVERTONE_LEVEL],harm=e[OVERTONE_HARM];
    if(noise){
        u32 seed=v.nseed;
        for(int i=0;i<FRAMES;++i)out[i]+=saw(noise32(&seed))*noise>>7;
        v.nseed=seed;
    }else v.nseed=skip_noise(v.nseed);
    if(over){
        for(int i=0;i<FRAMES;++i)out[i]+=saw(work.phase[i]*harm)*over>>7;
    }
    if(p[FOLD]){
        int gain=256+p[FOLD]*15;
        for(int i=0;i<FRAMES;++i)out[i]=folded(sat16(out[i])>>1,gain);
    }else for(int i=0;i<FRAMES;++i)out[i]=sat16(out[i])>>1;
}

// Dispatch once per block. Preserve the state updates under LP bypass and
// the post-distortion feedback of the three Steiner modes.
template<int type>
static void filter(Voice& v,int* __restrict__ out,int cutoff,bool moving,int res,int brute,int dist){
    const int damp=type<=4?clamp(31000-res*287,1800,31000):
                   type<=7?clamp(29000-res*255,2500,29000):res*260;
    int lp=v.lp,bp=v.bp,lp2=v.lp2,bp2=v.bp2,fb=v.brute_feedback;
    int z1=v.ld1,z2=v.ld2,z3=v.ld3,z4=v.ld4;
    int square=cutoff*cutoff;
    for(int i=0;i<FRAMES;++i){
        if(moving){cutoff=work.cut[i];square=cutoff*cutoff;}
        int m=out[i],y;
        if(type<=4){
            int g=60+(square>>1);
            if(type==4)m=soft(m*2);
            y=filter_one(m,g,damp,&lp,&bp,type==2?1:type==3?2:0);
            if(type==0)y=filter_one(y,g,26000,&lp2,&bp2,0);
            if(type<=1 && cutoff==127)y=m;
        }else if(type<=7){
            int incoming=soft(m+((fb*brute)>>7));
            y=filter_one(incoming,80+square,damp,&lp,&bp,type-5);
        }else{
            int g=100+square;
            int x=soft(sat16(m-2*qmul(type==8?z4:z2,damp)));
            y=ladder_pole(ladder_pole(x,&z1,g),&z2,g);
            if(type==8)y=ladder_pole(ladder_pole(y,&z3,g),&z4,g);
        }
        if(dist)y=soft(y*4);
        if(type>=5 && type<=7)fb=y;
        out[i]=int(u32(y)<<16);
    }
    v.lp=lp;v.bp=bp;v.lp2=lp2;v.bp2=bp2;
    v.ld1=z1;v.ld2=z2;v.ld3=z3;v.ld4=z4;
    v.brute_feedback=type>=5 && type<=7?fb:0;
}
} // namespace

extern "C" void abfield_render(const Op1fVoiceBlock* b) OP1F_NAMED("abfield_render");
extern "C" void abfield_render(const Op1fVoiceBlock* b){
    int* out=b->out;
    unsigned count;
    const int* e=op1f_more_of_voice(b,&count);
    const int* p=b->values;
    if(!b->state || !p || !e || count<EXTRA_COUNT || b->frames!=FRAMES || b->rate!=88200){
        for(u32 i=0;i<b->frames;++i)out[i]=0;
        return;
    }
    Voice& v=*static_cast<Voice*>(b->state);
    u32 slot=b->slot<SLOTS?b->slot:0;
    u32 tag=(reset_generation[slot]<<1)|1u;
    if(b->events&OP1F_VOICE_FRESH){
        v.p1=v.p2=v.l1phase=v.started=0;
        v.sub_phase=v.unison_lo=v.unison_hi=v.glide_step=0;
        v.lp=v.bp=v.lp2=v.bp2=v.eg=v.eg_stage=0;
        v.ld1=v.ld2=v.ld3=v.ld4=v.brute_feedback=0;
        for(int i=0;i<4;++i)v.supersaw_p[i]=0;
        v.nseed=0x9e3779b9u^(b->voice*0x01010101u);
    }
    if(b->events&OP1F_VOICE_BEGINS){
        v.started=tag;v.p1=v.p2=v.sub_phase=v.unison_lo=v.unison_hi=0;
        for(int k=0;k<4;++k)v.supersaw_p[k]=0;
        v.eg_stage=1;
        u32 prev=last_pitch[slot];
        v.glide_step=e[GLIDE_TIME] && prev?prev:b->step;
        last_pitch[slot]=b->step;
    }
    if(b->events&OP1F_VOICE_ENDS)v.eg_stage=3;
    // The host owns the amp release. A finished filter EG is not a silent voice.
    if(!v.started){for(int i=0;i<FRAMES;++i)out[i]=0;return;}
    if(v.started!=tag){
        v.eg=0;v.eg_stage=1;v.lp=v.bp=v.lp2=v.bp2=0;
        v.ld1=v.ld2=v.ld3=v.ld4=v.brute_feedback=0;
        for(int k=0;k<4;++k)v.supersaw_p[k]=0;
        v.started=tag;
    }
    u32 step=b->step,cur=v.glide_step;
    if(e[GLIDE_MODE] && e[GLIDE_TIME] && cur && step!=cur){
        int shift=2+(e[GLIDE_TIME]>>4);
        u32 move=(cur<step?step-cur:cur-step)>>shift;
        if(!move)move=1;
        step=cur<step?cur+move:cur-move;
    }
    v.glide_step=step;
    unsigned mask=modulation(v,e,e[W1]);
    phases(v,e,step,mask,out);
    oscillators(v,p,e,step,mask,out);
    int cutoff=clamp(p[CUT]+(((int(b->step>>21)-10)*e[KEYTR])>>5),0,127);
    const int amount=e[EGINT];
    bool moving=amount || (mask&2);
    if(moving){
        for(int i=0;i<FRAMES;++i){
            int c=cutoff;
            if(amount)c=clamp(c+qmul(work.env[i]+16384,amount),0,127);
            if(mask&2)c=clamp(c+work.mod[1][i],0,127);
            work.cut[i]=c;
        }
    }
#define FILTER_CASE(n) case n: filter<n>(v,out,cutoff,moving,p[RES],e[BRUTE_FACTOR]*3,e[DIST]);break
    switch(e[FTYPE]){
        FILTER_CASE(0);FILTER_CASE(1);FILTER_CASE(2);FILTER_CASE(3);FILTER_CASE(4);
        FILTER_CASE(5);FILTER_CASE(6);FILTER_CASE(7);FILTER_CASE(8);FILTER_CASE(9);
    }
#undef FILTER_CASE
}
