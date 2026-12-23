#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iostream>
#include <string>
#define OP1F_HOST
// Only the PC mock has 64-bit pointers. build.py checks the real ABI.
#define static_assert(...)
#include "build_r6e_card.h"
#undef static_assert
#include "analogbeast_field.cpp"
namespace old {
#define abfield_render reference_render
#include "reference.h"
#undef abfield_render
}
extern "C" const Op1fCard op1f_card_analogbeast={};
static int params[8][PARAMS];
static std::string keep[8];
static unsigned rides=1;
static int busy,fail=-1;
static bool masked;
extern "C" unsigned op1f_mask(){assert(!masked);masked=true;return 0;}
extern "C" void op1f_unmask(unsigned){assert(masked);masked=false;}
extern "C" unsigned op1f_riding(const Op1fCard*,unsigned){return rides;}
extern "C" int op1f_page_stand_in(const Op1fCard*,unsigned,void*){return 1;}
extern "C" int op1f_param_get(const Op1fCard*,unsigned,unsigned s,unsigned i,int* v){
    assert(!masked && i<PARAMS);*v=params[s][i];return 0;
}
extern "C" int op1f_param_set(const Op1fCard*,unsigned,unsigned s,unsigned i,int v){
    assert(!masked && i<PARAMS);
    if(int(i)==fail){fail=-1;return OP1F_NOT_NOW;}
    params[s][i]=v;return 0;
}
extern "C" int op1f_more_get(const Op1fCard* c,unsigned a,unsigned s,unsigned i,int* v){
    return op1f_param_get(c,a,s,i+8,v);
}
extern "C" int op1f_more_set(const Op1fCard* c,unsigned a,unsigned s,unsigned i,int v){
    assert(i<EXTRA_COUNT && v>=MINEX[i] && v<=MAXEX[i]);
    return op1f_param_set(c,a,s,i+8,v);
}
extern "C" int op1f_more_heard(const Op1fCard* c,unsigned a,unsigned s,unsigned i,int* v){
    return op1f_more_get(c,a,s,i,v);
}
extern "C" int op1f_param_heard(const Op1fCard* c,unsigned a,unsigned s,unsigned i,int* v){
    return op1f_param_get(c,a,s,i,v);
}
extern "C" int op1f_value_get(const Op1fCard*,unsigned,unsigned s,const char*,char* buf,unsigned room){
    if(keep[s].empty())return OP1F_NO_FILE;
    assert(keep[s].size()<room);strcpy(buf,keep[s].c_str());return keep[s].size();
}
extern "C" int op1f_value_set(const Op1fCard*,unsigned,unsigned s,const char*,const char* json){
    if(busy){--busy;return OP1F_NOT_NOW;}
    keep[s]=json;return 0;
}
extern "C" void op1f_paint_box(void*,int x,int y,int w,int h,unsigned){
    assert(x>=0 && y>=0 && x+w<=480 && y+h<=224);
}
extern "C" void op1f_paint_line(void*,int x,int y,int a,int b,int,unsigned){
    assert(x>=0 && y>=0 && a>=0 && b>=0 && x<480 && a<480 && y<224 && b<224);
}
static void init(unsigned slot=0){
    int base[]={92,20,0,0,80,0,0,0};
    std::copy(base,base+8,params[slot]);
    std::copy(INIT,INIT+EXTRA_COUNT,params[slot]+8);
}
static void frame(unsigned ms,unsigned shift=0){
    Op1fFrame f={};f.bytes=sizeof f;f.ms=ms;f.canvas=&f;f.page=card;f.shift=shift;
    abfield_frame(&f);
}
static int input(unsigned k,unsigned event=OP1F_DOWN,unsigned shift=0,int delta=1024,unsigned mode=0){
    Op1fInput e={};e.bytes=sizeof e;e.mine=1;e.mode=mode;e.key=k;e.what=event;e.shift=shift;e.turn=delta;
    return abfield_input(&e);
}
static void controls(){
    init();abfield_shown(0,OP1F_SHOWN_UP);frame(0);
    unsigned ms=100;
    bool seen[PARAMS]={};
    for(int page=0;page<5;++page){
        assert(int(ui_page)==page);
        for(int shift=0;shift<2;++shift)for(int k=0;k<4;++k){
            int id=control(page,shift,k);
            if(id<0)continue;
            int before=id<PARAMS?params[0][id]:reset_generation[0];
            int hi=id<8?NMAX[id]:id<PARAMS?MAXEX[id-8]:0;
            assert(input(k,OP1F_TURN,shift,before==hi?-1024:1024));
            frame(ms,shift);assert(visible && popup.id==id && popup.knob==unsigned(k));
            if(id<PARAMS){assert(params[0][id]!=before);seen[id]=true;}
            else assert(int(reset_generation[0])==before+1);
            frame(ms+1499);assert(visible);frame(ms+1500);assert(!visible);
            ms+=2000;
        }
        assert(input(0));frame(ms);assert(help_open);assert(input(0));
        assert(input(57));frame(ms);assert(!visible);
    }
    for(bool b:seen)assert(b);
    for(int k=1;k<54;++k)assert(!input(k));
    for(int k=0;k<65;++k)assert(!input(k,OP1F_DOWN,0,0,7));
    assert(input(0,OP1F_TURN));abfield_shown(1,OP1F_SHOWN_UP);
    init(1);rides=3;frame(ms);assert(params[1][MIX1]==80 && !visible);
    assert(input(0));assert(input(54));frame(ms);assert(popup.id==RANDOM_ID && !help_open);
    assert(input(0,OP1F_TURN));frame(0xfffffffeu);frame(1);assert(visible);
    abfield_shown(0,OP1F_SHOWN_UP);rides=1;
    init();int before[PARAMS];std::copy(params[0],params[0]+PARAMS,before);
    fail=32;assert(!randomise(0,0));assert(!memcmp(params[0],before,sizeof before));
    busy=1;frame(ms);assert(dirty[0]);frame(ms);assert(!dirty[0]);
    keep[0]="[1,2,3]";abfield_changed(OP1F_KEEP_SYNTH,0,OP1F_KEPT_LOADED);
    frame(ms);assert(invalid[0] && keep[0]=="[1,2,3]");
    keep[0]=" [ 4, 2, 1, 0, -63, 9, 0, 0, 1, 0, 0, 0, 0, 1 ] ";
    abfield_changed(OP1F_KEEP_SYNTH,0,OP1F_KEPT_LOADED);frame(ms);
    assert(!invalid[0] && params[0][8]==4 && params[0][8+FTYPE]==9 && params[0][8+SUB_OCT]==1);
    params[0][8]=1;abfield_changed(OP1F_KEEP_SYNTH,0,OP1F_KEPT_START);frame(ms);
    assert(params[0][8]==1);
    init();keep[0]="";params[0][8]=3;abfield_changed(OP1F_KEEP_SYNTH,0,OP1F_KEPT_LOADED);frame(ms);
    assert(params[0][8]==3 && !keep[0].empty());
}

static Voice states[6];
static old::Voice refs[6];
static int output[6][FRAMES],expected[6][FRAMES];
static Op1fVoiceBlockMore block(unsigned voice,unsigned step,unsigned events){
    return {{sizeof(Op1fVoiceBlockMore),0,voice,FRAMES,88200,output[voice],params[0],
             step,0,events,0,0,&states[voice]},params[0]+8,EXTRA_COUNT};
}
static void sync_old(){
    old::reset_generation[0]=reset_generation[0];
    for(int j=0;j<EXTRA_COUNT;++j)old::extras[0][j+(j>=LEGACY_RESET)]=params[0][j+8];
}
static void compare(unsigned i,unsigned step,unsigned events){
    auto b=block(i,step,events);
    abfield_render(&b.block);
    b.block.out=expected[i];b.block.state=&refs[i];
    old::reference_render(&b.block);
    if(memcmp(output[i],expected[i],sizeof output[i]) || memcmp(&states[i],&refs[i],sizeof(Voice))){
        for(int j=0;j<FRAMES;++j)if(output[i][j]!=expected[i][j]){
            fprintf(stderr,"voice %u sample %d got %d expected %d\n",i,j,output[i][j],expected[i][j]);break;
        }
        for(int n:params[0])fprintf(stderr,"%d ",n);
        abort();
    }
}
static void regression(){
    init();sync_old();compare(0,1234,OP1F_VOICE_FRESH);
    for(int n:output[0])assert(n==0);
    auto bad=block(0,100,OP1F_VOICE_BEGINS);bad.more_count=1;
    output[0][55]=1;abfield_render(&bad.block);assert(!output[0][55]);
    for(unsigned i=0;i<32;++i){
        unsigned x=1u<<i;
        for(int j=0;j<FRAMES;++j)noise32(&x);
        assert(skip_noise(1u<<i)==x);
    }
    int* e=params[0]+8;
    // Boundaries outside the WEB randomizer distribution. Exercise
    // mid-note edits, simultaneous on/off and long amp release renders.
    for(int filter=0;filter<10;++filter)for(int side=0;side<2;++side){
        std::copy_n(side?NMAX:NMIN,8,params[0]);
        std::copy_n(side?MAXEX:MINEX,EXTRA_COUNT,e);
        e[FTYPE]=filter;sync_old();
        compare(0,21426141,OP1F_VOICE_FRESH|OP1F_VOICE_BEGINS);
        for(int n=0;n<64;++n)compare(0,21426141,n==16?OP1F_VOICE_ENDS:0);
        compare(0,42852282,OP1F_VOICE_BEGINS|OP1F_VOICE_ENDS);
    }
    for(int n=0;n<10000;++n){
        assert(randomise(0,n));mirror(0);
        int check[EXTRA_COUNT];assert(parse_extra(keep[0].c_str(),check));
        assert(!memcmp(check,e,sizeof check));
        assert(params[0][CUT]>=45 && params[0][MIX1]>=65 && params[0][MIXN]<=12 && e[GLIDE_TIME]<=31);
        for(int j=0;j<8;++j)assert(params[0][j]>=NMIN[j] && params[0][j]<=NMAX[j]);
        if(n<1440){
            int a=n/12%12,b=n%12;
            e[FTYPE]=n/144;e[MOD1_SOURCE]=a/4;e[MOD1_DEST]=a%4;
            e[MOD2_SOURCE]=b/4;e[MOD2_DEST]=b%4;
            e[MOD1_DEPTH]=-63;e[MOD2_DEPTH]=63;params[0][RES]=100;
            e[EGINT]=n&1?63:-63;e[CTRL2]=127;e[BRUTE_FACTOR]=100;
        }else if(n%4==0){
            params[0][MIX1]=params[0][MIX2]=params[0][MIXN]=0;
            e[CTRL2]=e[SUB_LEVEL]=e[EGINT]=0;
            e[MOD1_SOURCE]=e[MOD2_SOURCE]=0;
        }else if(n%7==0){
            e[W1]=4;params[0][CTRL1]=0;e[UNISON_MODE]=2;
        }
        if(!(n%199))++reset_generation[0];
        sync_old();
        for(unsigned i=0;i<6;++i){
            unsigned flags=n%113==0?OP1F_VOICE_FRESH|OP1F_VOICE_BEGINS:
                           n%17==0?OP1F_VOICE_BEGINS:n%17==12?OP1F_VOICE_ENDS:0;
            compare(i,1000000+9000000*i+unsigned(n)*103,flags);
        }
    }
    puts("10,000 random presets, 61,320 mono/poly renders and states match v1.3");
}
static double bench(bool modern,int voices){
    Op1fVoiceBlockMore blocks[6];
    for(int i=0;i<voices;++i){
        static const unsigned chord[]={10713070,13497910,16051600,20223600,24052100,32097100};
        blocks[i]=block(i,chord[i],OP1F_VOICE_FRESH|OP1F_VOICE_BEGINS);
        if(!modern)blocks[i].block.state=&refs[i];
    }
    auto render=modern?abfield_render:old::reference_render;
    for(int i=0;i<voices;++i){render(&blocks[i].block);blocks[i].block.events=0;}
    const int count=12000;
    auto start=clock();
    for(int n=0;n<count;++n)for(int i=0;i<voices;++i)render(&blocks[i].block);
    return 1e9*(clock()-start)/CLOCKS_PER_SEC/count;
}
static void benchmark(){
    for(int scenario=0;scenario<3;++scenario){
        init();
        int* p=params[0];int* e=p+8;
        if(scenario){
            p[CUT]=74;p[RES]=93;p[CTRL1]=48;p[FOLD]=43;p[MIX2]=52;
            e[W1]=4;e[W2]=2;e[MOD2]=3;e[UNISON_MODE]=2;e[FTYPE]=5;
            e[BRUTE_FACTOR]=37;e[MOD1_SOURCE]=1;e[MOD1_DEST]=1;
            e[MOD1_DEPTH]=53;e[LFO_RATE]=25;
        }
        if(scenario==2){
            e[FTYPE]=8;e[DIST]=1;e[CTRL2]=127;e[EGINT]=-63;p[MIXN]=100;p[RES]=100;
            e[MOD2_SOURCE]=2;e[MOD2_DEST]=3;e[MOD2_DEPTH]=63;
            e[SUB_LEVEL]=100;e[OVERTONE_LEVEL]=100;
        }
        sync_old();
        for(int voices:{1,6}){
            double times[2][7];
            for(int n=0;n<7;++n)for(int m=0;m<2;++m)times[m][n]=bench(m,voices);
            for(auto& row:times)std::sort(row,row+7);
            printf("case %d voices %d v1.3 %.0f v1.4 %.0f ns/block (%+.1f%%)\n",scenario,
                   voices,times[0][3],times[1][3],100*(times[1][3]/times[0][3]-1));
        }
    }
}
static void bridge(){
    // Exercise actual frame restore and export on documents from WEB.
    std::string line;
    while(std::getline(std::cin,line)){
        init();keep[0]=line;
        abfield_changed(OP1F_KEEP_SYNTH,0,OP1F_KEPT_LOADED);
        restore(0);assert(ready[0] && !invalid[0]);
        dirty[0]=1;mirror(0);
        std::cout<<keep[0];
        for(int j=0;j<EXTRA_COUNT;++j)std::cout<<" "<<params[0][8+j];
        std::cout<<"\n";
    }
}
int main(int argc,char** argv){
    if(argc>1 && !strcmp(argv[1],"bridge"))bridge();
    else if(argc>1 && !strcmp(argv[1],"bench"))benchmark();
    else {controls();regression();}
}
