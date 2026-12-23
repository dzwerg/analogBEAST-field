// analogBEAST FIELD v1.4, OP-1 Field 1.7.3, open-field base 65+
// Source implementation, fixed-point, six-voice level 10 engine.
// The analogue filter models are approximations, NOT bit-identical GOLANA filters.
#include "build_r6e_card.h"
typedef unsigned int u32;
extern "C" const Op1fCard op1f_card_analogbeast OP1F_NAMED("op1f_card_analogbeast");

enum { ASK_ENGINE=0, ASK_KEEPS=1, FRAMES=128, VOICES=6, SLOTS=8, INPUT_BYTES=36, FRAME_BYTES=40, BLOCK_BYTES=52 };
// Native indices are fixed for the OP-1 LFO and saved synth knobs.
enum { CUT, RES, CTRL1, FOLD, MIX1, MIX2, MIXN, SEMI, NATIVE_COUNT };
// Consecutive native more indices. Legacy element 13 is a momentary action.
enum { W1, W2, MOD2, CTRL2, TUNE2, FTYPE, KEYTR, EGINT, DIST, FATT, FDEC, FSUS, FREL, BRUTE_FACTOR,
    SUB_LEVEL, SUB_OCT, OVERTONE_LEVEL, OVERTONE_HARM,
    GLIDE_TIME, GLIDE_MODE, UNISON_MODE, UNISON_DETUNE,
    MOD1_SOURCE, MOD1_DEST, MOD1_DEPTH, MOD2_SOURCE, MOD2_DEST, MOD2_DEPTH,
    LFO_RATE, LFO_SHAPE, EXTRA_COUNT, EGRESET=EXTRA_COUNT };
static const int INIT[EXTRA_COUNT]={0,0,0,0,0,0,32,0,0,0,64,64,50,0,0,1,0,2,0,0,0,15,0,0,0,0,0,0,6,0};
static const int MINEX[EXTRA_COUNT]={0,0,0,0,-63,0,-63,-63,0,0,0,0,0,0,0,1,0,2,0,0,0,0,0,0,-63,0,0,-63,0,0};
static const int MAXEX[EXTRA_COUNT]={4,2,3,127,63,9,63,63,1,127,127,127,127,100,100,2,100,5,127,1,2,100,2,3,63,2,3,63,127,2};
static const Op1fCard* const card=&op1f_card_analogbeast;
static volatile u32 current_slot,shown_flags,ui_page,help_open;
static volatile u32 reset_generation[SLOTS];
static u32 stood;
static u32 last_pitch[SLOTS];

static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
static int abs_i(int a){return a<0?-a:a;}
static int qmul(int a,int b){return (a*b)>>15;} // callers clamp to avoid overflow
static int sat16(int a){return clamp(a,-32768,32767);}
static u32 noise32(u32* v){u32 x=*v;x^=x<<13;x^=x>>17;x^=x<<5;*v=x;return x;}
static int saw(u32 p){return (int)(p>>16)-32768;}
static int tri(u32 p){u32 x=p>>15;return x<65536u?(int)x-32768:98303-(int)x;}
static int sine(u32 p){int x=(int)p>>16;int a=abs_i(x);return sat16((x*(32768-a))>>13);}
static int pulse(u32 p,u32 width){return p<width?32767:-32767;}
static const unsigned short RATIOS[49]={1024,1085,1149,1218,1290,1367,1448,1534,1625,1722,1825,1933,2048,2170,2299,2435,2580,2734,2896,3069,3251,3444,3649,3866,4096,4340,4598,4871,5161,5468,5793,6137,6502,6889,7298,7732,8192,8679,9195,9742,10321,10935,11585,12274,13004,13777,14596,15464,16384};
static u32 tuned(u32 step,int semitone,int cents){
    // 32-bit arithmetic only; pitch fine-tune approximately +/- 63 cents.
    int centshift=cents*20; // Q15 fractional change approximation near unison
    u32 r=RATIOS[clamp(semitone,-24,24)+24];
    if(step>0x0fffffffu)step=0x0fffffffu;
    u32 out=(step>>12)*r;
    // avoid 64-bit and signed overflow: cents shifts by <=4%.
    int d=(int)(out>>12)*centshift;
    if(d>0 && out>(u32)(0x7fffffffu-(u32)d))return 0x7fffffffu;
    return (u32)((int)out+d);
}

// Native 8 indices follow the stable LFO mapping. All other settings by slot.
struct Voice {
    u32 p1,p2,nseed,l1phase;
    int lp,bp,lp2,bp2,eg,eg_stage;
    u32 started;
    int ld1,ld2,ld3,ld4,brute_feedback;
    u32 supersaw_p[4]; // four additional detuned saw phases, main p1 is saw five
    u32 sub_phase,unison_lo,unison_hi,glide_step;
};
static_assert(sizeof(Voice)==96,"per-voice RAM");
static inline __attribute__((always_inline)) int filter_one(int x,int g,int damp,int *lp,int *bp,int tap){
    // Bounded digital state-variable filter, Q15 coefficient and signals.
    int hp=sat16(x-*lp-qmul(damp,*bp));
    int b=sat16(*bp+qmul(g,hp));
    int l=sat16(*lp+qmul(g,b));
    *bp=b;*lp=l;
    return tap==1?b:tap==2?hp:l;
}
// Stable fixed-point four-stage lowpass. Q15 gain, all intermediate states bounded.
static inline __attribute__((always_inline)) int ladder_pole(int x,int* z,int g){
    int delta=qmul(g,x-*z);
    // 0 < g < 32768, so this step always stays between *z and x.
    *z+=delta;
    return *z;
}
static inline int folded(int x,int gain){
    int pos=((x*gain>>8)+32768)&0x1ffff;
    return pos<65536?pos-32768:98303-pos;
}
static inline __attribute__((always_inline)) int soft(int x){
    // Linear centre and quarter-slope shoulders without sign branches.
    int centre=clamp(x,-16384,16384);
    return centre+(clamp(x-centre,-32768,32767)>>2);
}

#include "dsp.h"

static void int_text(char* dst,int x){
    int i=0;if(x<0){dst[i++]='-';x=-x;}
    char rev[12];int n=0;
    do{int q=0;while(x>=10){x-=10;++q;}rev[n++]=(char)('0'+x);x=q;}while(x && n<11);
    while(n){dst[i++]=rev[--n];}
    dst[i]=0;
}
static const int NMIN[NATIVE_COUNT]={0,0,0,0,0,0,0,-24};
static const int NMAX[NATIVE_COUNT]={127,100,100,100,100,100,100,24};
#include "presets.h"

static int control(int page,int shifted,int knob){
    // The more values follow the eight native knob IDs.
    if(page==0){
        static const int plain[4]={MIX1,MIX2,SEMI,MIXN};
        static const int sh[4]={CTRL1,NATIVE_COUNT+CTRL2,NATIVE_COUNT+TUNE2,FOLD};
        return shifted?sh[knob]:plain[knob];
    }
    if(page==1){
        static const int plain[4]={CUT,RES,NATIVE_COUNT+KEYTR,NATIVE_COUNT+EGINT};
        static const int sh[4]={NATIVE_COUNT+FTYPE,NATIVE_COUNT+W1,NATIVE_COUNT+MOD2,NATIVE_COUNT+W2};
        return shifted?sh[knob]:plain[knob];
    }
    if(page==3){
        static const int plain[4]={NATIVE_COUNT+SUB_LEVEL,NATIVE_COUNT+SUB_OCT,NATIVE_COUNT+OVERTONE_LEVEL,NATIVE_COUNT+OVERTONE_HARM};
        static const int sh[4]={NATIVE_COUNT+GLIDE_TIME,NATIVE_COUNT+GLIDE_MODE,NATIVE_COUNT+UNISON_MODE,NATIVE_COUNT+UNISON_DETUNE};
        return shifted?sh[knob]:plain[knob];
    }
    if(page==4){
        static const int plain[4]={NATIVE_COUNT+MOD1_DEPTH,NATIVE_COUNT+MOD1_DEST,NATIVE_COUNT+MOD2_DEPTH,NATIVE_COUNT+MOD2_DEST};
        static const int sh[4]={NATIVE_COUNT+MOD1_SOURCE,NATIVE_COUNT+LFO_RATE,NATIVE_COUNT+MOD2_SOURCE,NATIVE_COUNT+LFO_SHAPE};
        return shifted?sh[knob]:plain[knob];
    }
    static const int adsr[4]={NATIVE_COUNT+FATT,NATIVE_COUNT+FDEC,NATIVE_COUNT+FSUS,NATIVE_COUNT+FREL};
    static const int plain[4]={NATIVE_COUNT+DIST,NATIVE_COUNT+BRUTE_FACTOR,NATIVE_COUNT+EGRESET,FOLD};
    return shifted?adsr[knob]:plain[knob];
}
static int clicked(int page,int knob){
    if(knob==3)return -2; // NEXT / PREV, unchanged
    if(page==0){
        static const int selections[3]={W1,W2,MOD2};
        return NATIVE_COUNT+selections[knob];
    }
    if(page==1 && knob==0)return NATIVE_COUNT+FTYPE;
    if(page==2 && knob==2)return NATIVE_COUNT+EGRESET;
    return -1;
}
#include "controls.h"

// Display: four columns in the upper 224 pixels.
// Physical knob colours: blue, ochre-yellow, light grey, orange.
static const unsigned COLOR[4]={OP1F_COLOUR(91,177,245),OP1F_COLOUR(247,215,46),OP1F_COLOUR(232,234,236),OP1F_COLOUR(255,127,42)};
static const unsigned DARK[4]={OP1F_COLOUR(10,34,70),OP1F_COLOUR(59,47,5),OP1F_COLOUR(46,48,50),OP1F_COLOUR(61,29,9)};
static const unsigned BG=OP1F_COLOUR(2,4,6),WHITE=OP1F_COLOUR(247,248,249),MUTED=OP1F_COLOUR(102,113,122);
static const char* const ROT[5][4]={{"OSC1 LEVEL","OSC2 LEVEL","OSC2 SEMI","NOISE LEVEL"},{"CUTOFF","RES","KEY TRACK","EG INT"},{"DIST","BRUTE FACTOR","EG RESET","FOLD"},{"SUB LEVEL","SUB OCT","OVERTONES","HARMONIC"},{"MOD 1 AMT","MOD 1 DEST","MOD 2 AMT","MOD 2 DEST"}};
static const char* const SHROT[5][4]={{"OSC1 CTRL1","OSC1 CTRL2","OSC2 TUNE","FOLD"},{"FILTER TYPE","OSC1 WAVE","OSC2 MOD","OSC2 WAVE"},{"ATTACK","DECAY","SUSTAIN","RELEASE"},{"GLIDE TIME","GLIDE MODE","UNISON","DETUNE"},{"MOD 1 SRC","LFO RATE","MOD 2 SRC","LFO SHAPE"}};
static const char* const NW1[5]={"SAW","PULSE","TRI","SINE","SUPERSAW"};
static const char* const NW2[3]={"SAW","SQUARE","TRI"};
static const char* const NMOD[4]={"OFF","RING","SYNC","BOTH"};
static const char* const NFTYPE[10]={"LPF24","LPF12","BPF","HPF","MS20","STEIN LP","STEIN BP","STEIN HP","LADDER24","LADDER12"};
static int letters(const char* v){int n=0;while(v[n])++n;return n;}
static const unsigned char FONT5X7[][7]={
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, // 'A'
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // 'B'
    {0x0F,0x10,0x10,0x10,0x10,0x10,0x0F}, // 'C'
    {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}, // 'D'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, // 'E'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // 'F'
    {0x0F,0x10,0x10,0x17,0x11,0x11,0x0F}, // 'G'
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // 'H'
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x1F}, // 'I'
    {0x07,0x02,0x02,0x02,0x12,0x12,0x0C}, // 'J'
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, // 'K'
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // 'L'
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, // 'M'
    {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, // 'N'
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, // 'O'
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // 'P'
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, // 'Q'
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // 'R'
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, // 'S'
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // 'T'
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, // 'U'
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // 'V'
    {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}, // 'W'
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // 'X'
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, // 'Y'
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // 'Z'
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // '0'
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // '1'
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, // '2'
    {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}, // '3'
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // '4'
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // '5'
    {0x07,0x08,0x10,0x1E,0x11,0x11,0x0E}, // '6'
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // '7'
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // '8'
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x1C}, // '9'
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, // '+'
    {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, // '-'
    {0x01,0x01,0x02,0x04,0x08,0x10,0x10}, // '/'
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, // '.'
    {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}, // ':'
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, // '?'
    {0x02,0x04,0x08,0x08,0x08,0x04,0x02}, // '('
    {0x08,0x04,0x02,0x02,0x02,0x04,0x08}, // ')'
    {0x00,0x1F,0x00,0x1F,0x00,0x00,0x00}, // '='
    {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}, // '_'
};
static const char GLYPHS[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-/.:?()=_";
static int glyph_index(char c){
    if(c>='a' && c<='z')c=(char)(c-32);
    for(int k=0;GLYPHS[k];++k)if(GLYPHS[k]==c)return k;
    return 0;
}
// Independent, readable geometric sans font. Draw continuous pixel runs,
// reducing draw calls compared with painting individual font pixels.
static void ui_text(void* c,int x,int y,const char* str,unsigned color,int scale){
    for(int a=0;str[a];++a){
        const unsigned char* g=FONT5X7[glyph_index(str[a])];
        for(int yy=0;yy<7;++yy){
            unsigned bits=g[yy];
            for(int xx=0;xx<5;){
                if(!(bits&(16u>>xx))){++xx;continue;}
                int start=xx;
                do{++xx;}while(xx<5 && (bits&(16u>>xx)));
                op1f_paint_box(c,x+(a*6+start)*scale,y+yy*scale,(xx-start)*scale,scale,color);
            }
        }
    }
}
static void ui_center(void* c,int x,int y,const char* str,unsigned color,int scale){
    ui_text(c,x-(letters(str)*6*scale)/2,y,str,color,scale);
}
// A two-line parameter heading; never reduce the font for long names.
static void column_label(void* c,int cx,int y,const char* label,unsigned color,bool force_two){
    int n=letters(label);
    if(n<=9 && !force_two){ui_center(c,cx,y+8,label,color,2);return;}
    const char* split=0;
    for(const char* q=label;*q;++q)if(*q==' ')split=q;
    if(!split){ui_center(c,cx,y+8,label,color,1);return;}
    char a[20];int z=0;
    while(label+z<split && z<19){a[z]=label[z];++z;}
    a[z]=0;
    // Prefer splitting at the last word. Both rows retain 2x scale.
    if(z<=9 && letters(split+1)<=9){
        ui_center(c,cx,y,a,color,2);
        ui_center(c,cx,y+20,split+1,color,2);
    }else{
        // Fallback to a single clean 1x line if a word cannot fit.
        ui_center(c,cx,y+8,label,color,1);
    }
}
static int value_for(unsigned slot,int id){
    int val=0;if(id<0)return 0;
    if(id<NATIVE_COUNT){op1f_param_heard(&op1f_card_analogbeast,ASK_ENGINE,slot,(u32)id,&val);return val;}
    if(id<NATIVE_COUNT+EXTRA_COUNT)op1f_more_heard(card,0,slot,id-NATIVE_COUNT,&val);
    return val;
}
static void rect_outline(void* c,int x,int y,int w,int h,unsigned col){
    op1f_paint_box(c,x,y,w,2,col);
    op1f_paint_box(c,x,y+h-2,w,2,col);
    op1f_paint_box(c,x,y,2,h,col);
    op1f_paint_box(c,x+w-2,y,2,h,col);
}
// Every icon represents an actual parameter value, never a fixed placeholder.
static void line_ui(void* c,int x0,int y0,int x1,int y1,unsigned color){
    op1f_paint_line(c,x0,y0,x1,y1,2,color);
}
static void draw_wave(void* c,int x,int y,int kind,int w,unsigned color){
    // The 88x38px drawing repeats the selected waveform twice.
    for(int j=0;j<2;++j){
        int ox=x+j*43;
        if(kind==0){ // saw
            line_ui(c,ox,y+33,ox+38,y+4,color);line_ui(c,ox+38,y+4,ox+38,y+33,color);
        }else if(kind==4){ // supersaw: visibly layered saw edges
            line_ui(c,ox,y+30,ox+38,y+7,color);
            line_ui(c,ox,y+25,ox+38,y+2,color);
            line_ui(c,ox+38,y+2,ox+38,y+30,color);
        }else if(kind==1){ // pulse / square
            line_ui(c,ox,y+33,ox,y+5,color);line_ui(c,ox,y+5,ox+19,y+5,color);
            line_ui(c,ox+19,y+5,ox+19,y+33,color);line_ui(c,ox+19,y+33,ox+38,y+33,color);
        }else if(kind==2){ // triangle
            line_ui(c,ox,y+33,ox+19,y+4,color);line_ui(c,ox+19,y+4,ox+38,y+33,color);
        }else{ // sine, piecewise approximation
            int px[9]={0,5,10,15,20,25,30,35,38};
            int py[9]={19,9,4,9,19,29,34,29,19};
            for(int n=1;n<9;++n)line_ui(c,ox+px[n-1],y+py[n-1],ox+px[n],y+py[n],color);
        }
    }
    (void)w;
}
// OSC2 mode visual (88x38): four deliberately distinct, live mode icons.
// OFF: two isolated oscillator traces. RING: intersecting oscillations (multiplication).
// SYNC: two ramps sharing a hard phase reset. BOTH: ring traces plus reset marker.
static void mod2_visual(void* c,int x,int y,int mode,unsigned col){
    mode=clamp(mode,0,3);
    if(mode==0){
        // Independent oscillators: separate traces without a joining link.
        line_ui(c,x+4,y+7,x+19,y+7,col);
        line_ui(c,x+19,y+7,x+30,y+18,col);
        line_ui(c,x+30,y+18,x+43,y+7,col);
        line_ui(c,x+47,y+30,x+61,y+30,col);
        line_ui(c,x+61,y+30,x+72,y+19,col);
        line_ui(c,x+72,y+19,x+84,y+30,col);
    }else if(mode==1 || mode==3){
        // Two interlocking oscillations, phase-offset, with crossing at center.
        for(int i=0;i<4;++i){
            int bx=x+5+i*20;
            line_ui(c,bx,y+20,bx+5,y+7,col);
            line_ui(c,bx+5,y+7,bx+10,y+20,col);
            line_ui(c,bx+10,y+20,bx+15,y+33,col);
            line_ui(c,bx+15,y+33,bx+20,y+20,col);
        }
        if(mode==1){
            // Ring product: crossing marker, not a hard-sync reset.
            line_ui(c,x+40,y+13,x+48,y+23,col);
            line_ui(c,x+48,y+13,x+40,y+23,col);
        }
    }
    if(mode==2){
        // Hard sync: two ramps reset together at x=43.
        line_ui(c,x+4,y+32,x+42,y+5,col);
        line_ui(c,x+42,y+5,x+42,y+32,col);
        line_ui(c,x+42,y+32,x+82,y+5,col);
        line_ui(c,x+4,y+22,x+42,y+10,col);
        line_ui(c,x+42,y+10,x+42,y+22,col);
        line_ui(c,x+42,y+22,x+82,y+10,col);
    }else if(mode==3){
        // Ring + sync: the shared reset edge through the interlocking waves.
        line_ui(c,x+43,y+2,x+43,y+35,col);
        line_ui(c,x+38,y+9,x+43,y+3,col);
        line_ui(c,x+48,y+9,x+43,y+3,col);
    }
}
// One-shot envelope reset: rising attack, decaying slope, and return-to-start arrow.
static void reset_visual(void* c,int x,int y,unsigned col){
    line_ui(c,x+7,y+33,x+22,y+33,col);
    line_ui(c,x+22,y+33,x+34,y+5,col);
    line_ui(c,x+34,y+5,x+52,y+24,col);
    line_ui(c,x+52,y+24,x+76,y+24,col);
    line_ui(c,x+76,y+24,x+83,y+33,col);
    // Curved return path below: next trigger jumps back to the attack.
    line_ui(c,x+72,y+36,x+51,y+38,col);
    line_ui(c,x+51,y+38,x+26,y+38,col);
    line_ui(c,x+26,y+38,x+14,y+32,col);
    line_ui(c,x+14,y+32,x+22,y+31,col);
    line_ui(c,x+14,y+32,x+16,y+24,col);
}
static void signal_visual(void* c,unsigned slot,int id,int x,int y,unsigned col){
    if(id==NATIVE_COUNT+W1 || id==NATIVE_COUNT+W2){
        int j=id-NATIVE_COUNT;
        draw_wave(c,x,y,clamp(value_for(slot,NATIVE_COUNT+j),0,(j==W1?4:2)),88,col);
        return;
    }
    // The two OSC mixer columns also show the real currently selected waves.
    if(id==MIX1 || id==CTRL1 || id==NATIVE_COUNT+CTRL2){
        draw_wave(c,x,y,clamp(value_for(slot,NATIVE_COUNT+W1),0,4),88,col);return;
    }
    // SEMI doubles as the OSC2 modulation status display: never duplicate
    // OSC2's waveform here. The icon follows OFF/RING/SYNC/BOTH live.
    if(id==SEMI || id==NATIVE_COUNT+MOD2){
        mod2_visual(c,x,y,value_for(slot,NATIVE_COUNT+MOD2),col);return;
    }
    if(id==MIX2 || id==NATIVE_COUNT+TUNE2){
        draw_wave(c,x,y,clamp(value_for(slot,NATIVE_COUNT+W2),0,2),88,col);return;
    }
    if(id==CUT || id==RES || id==NATIVE_COUNT+FTYPE || id==NATIVE_COUNT+KEYTR){
        // Filter response previews: one distinct icon for each of the ten
        // modes, including the new Steiner LP/BP/HP and Ladder 24/12.
        // A 0..127 cutoff shifts the corner / peak across the x axis;
        // resonance adds a visible peak near cutoff. Draw only (no DSP changes).
        const int type=clamp(value_for(slot,NATIVE_COUNT+FTYPE),0,9);
        int cutoff=0,resonance=0;
        op1f_param_heard(&op1f_card_analogbeast,ASK_ENGINE,slot,(u32)CUT,&cutoff);
        op1f_param_heard(&op1f_card_analogbeast,ASK_ENGINE,slot,(u32)RES,&resonance);
        cutoff=clamp(cutoff,0,127);
        resonance=clamp(resonance,0,100);
        const int left=x+5,right=x+87,top=y+5,bottom=y+33;
        // Stable 8-point frequency-response line, sampled from left to right.
        // The cutoff marker tracks the actual native synth cutoff setting.
        const int corner=left+12+((cutoff*58)>>7);
        int px=left,py=bottom;
        for(int j=0;j<=16;++j){
            const int xx=left+j*5;
            const int diff=xx-corner;
            int yy=0;
            if(type==0 || type==1 || type==4 || type==5 || type==8 || type==9){
                // Lowpasses: LPF24, LPF12, MS20, STEIN LP, LADDER24/12.
                // Steeper 24dB curves reach the stop band sooner.
                int slope=(type==0 || type==8)?3:(type==4?2:1);
                yy=top+clamp(14+diff*slope,0,28);
                if(type==5)yy=top+clamp(8+diff*2,0,28);
                if(type==8 || type==9){
                    // Ladder response has a recognisable resonance shelf.
                    if(diff>=-11 && diff<=8)yy=clamp(yy-5,top,bottom);
                }
            }else if(type==2 || type==6){
                // BPF and Steiner BP: hill around cutoff, Steiner wider.
                int spread=(type==6?2:3);
                yy=top+clamp((abs_i(diff)*spread)>>1,0,28);
            }else{
                // HPF and Steiner HP: ascending response toward treble.
                int slope=(type==7?2:3);
                yy=top+clamp(14-diff*slope,0,28);
            }
            // Highlight resonance peak at transition or passband centre.
            if(resonance && diff>=-5 && diff<=5)
                yy=clamp(yy-(resonance>>3),top,bottom);
            if(j)line_ui(c,px,py,xx,yy,col);
            px=xx;py=yy;
        }
        return;
    }
    if(id==NATIVE_COUNT+FATT || id==NATIVE_COUNT+FDEC || id==NATIVE_COUNT+FSUS || id==NATIVE_COUNT+FREL || id==NATIVE_COUNT+EGINT){
        // ADSR shape uses the actual four filter-envelope settings.
        int a=clamp(value_for(slot,NATIVE_COUNT+FATT),0,127),d=clamp(value_for(slot,NATIVE_COUNT+FDEC),0,127);
        int sus=clamp(value_for(slot,NATIVE_COUNT+FSUS),0,127),r=clamp(value_for(slot,NATIVE_COUNT+FREL),0,127);
        int xa=x+7+(a>>3),xd=xa+8+(d>>3),xr=x+70-(r>>4),ys=y+33-(sus>>2);
        if(xd>xr-4)xd=xr-4;
        line_ui(c,x+6,y+34,xa,y+4,col);line_ui(c,xa,y+4,xd,ys,col);
        line_ui(c,xd,ys,xr,ys,col);line_ui(c,xr,ys,x+88,y+34,col);
        return;
    }
    if(id==MIXN){
        int prev=18;
        const int amp[9]={15,-9,12,-18,7,-13,17,-6,8};
        for(int i=0;i<9;++i){int yy=18+amp[i];line_ui(c,x+i*10,y+prev,x+(i+1)*10,y+yy,col);prev=yy;}
        return;
    }
    if(id==NATIVE_COUNT+DIST || id==NATIVE_COUNT+EGRESET){
        int on=value_for(slot,id);
        draw_wave(c,x,y,on?1:0,88,col);
        return;
    }
    // Other continuous parameters: readable parameter curve, not a fake waveform.
    int val=value_for(slot,id);
    int lo=(id<NATIVE_COUNT)?NMIN[id]:MINEX[id-NATIVE_COUNT];
    int hi=(id<NATIVE_COUNT)?NMAX[id]:MAXEX[id-NATIVE_COUNT];
    int steps=0,span=hi-lo;
    if(span>0){int n=clamp(val-lo,0,span)*16;
        for(int i=1;i<=8;++i)if(n>=(2*i-1)*span)++steps;}
    line_ui(c,x+5,y+33,x+14,y+33,col);
    line_ui(c,x+14,y+33,x+14+steps*9,y+5,col);
    line_ui(c,x+14+steps*9,y+5,x+88,y+5,col);
}
// Format only the displayed value. Control routing and stored values stay unchanged.
static const char* display_value(int id,int v,char* buf){
    if(id==NATIVE_COUNT+W1)return NW1[clamp(v,0,4)];
    if(id==NATIVE_COUNT+W2)return NW2[clamp(v,0,2)];
    if(id==NATIVE_COUNT+MOD2)return NMOD[clamp(v,0,3)];
    if(id==NATIVE_COUNT+FTYPE)return NFTYPE[clamp(v,0,9)];
    if(id==NATIVE_COUNT+DIST)return v?"ON":"OFF";
    if(id==NATIVE_COUNT+GLIDE_MODE)return v?"ON":"OFF";
    if(id==NATIVE_COUNT+UNISON_MODE){static const char* const names[3]={"OFF","DUAL","TRIPLE"};return names[clamp(v,0,2)];}
    if(id==NATIVE_COUNT+MOD1_SOURCE || id==NATIVE_COUNT+MOD2_SOURCE){static const char* const sources[3]={"OFF","LFO","ENV"};return sources[clamp(v,0,2)];}
    if(id==NATIVE_COUNT+MOD1_DEST || id==NATIVE_COUNT+MOD2_DEST){static const char* const dest[4]={"PITCH","CUTOFF","PWM","DETUNE"};return dest[clamp(v,0,3)];}
    if(id==NATIVE_COUNT+LFO_SHAPE){static const char* const shape[3]={"SINE","TRI","SQUARE"};return shape[clamp(v,0,2)];}
    int_text(buf,v);
    int lo=id<NATIVE_COUNT?NMIN[id]:MINEX[id-NATIVE_COUNT];
    int hi=id<NATIVE_COUNT?NMAX[id]:MAXEX[id-NATIVE_COUNT];
    if(lo<0 && hi>0 && v>0){
        char old[20];int n=0;
        while(buf[n] && n<18){old[n]=buf[n];++n;}
        old[n]=0;buf[0]='+';
        for(int i=0;i<=n;++i)buf[i+1]=old[i];
    }
    return buf;
}
static void draw_column(void* c,int page,int k,int x,unsigned slot,int shift){
    // 480x240: 14px outer margins, 10px gaps, and 20px bottom clearance.
    // The actual encoder controls (including SHIFT / push) are unchanged.
    const int w=106,h=204,y=14;
    int id=control(page,shift,k);
    const char* name=(shift && SHROT[page][k][0])?SHROT[page][k]:ROT[page][k];
    // The previously empty orange control on Drive also edits Fold.
    // New pages use all four encoders for performance/modulation parameters.
    // Grey non-SHIFT TURN is a momentary action, not a numeric setting.
    bool empty=(id<0),momentary=(id==NATIVE_COUNT+EGRESET);
    int lo=0,hi=127;
    if(id>=0 && id<NATIVE_COUNT){lo=NMIN[id];hi=NMAX[id];}
    else if(id>=NATIVE_COUNT && !momentary){lo=MINEX[id-NATIVE_COUNT];hi=MAXEX[id-NATIVE_COUNT];}
    int v=empty?0:value_for(slot,id);
    op1f_paint_box(c,x,y,w,h,DARK[k]);
    rect_outline(c,x,y,w,h,COLOR[k]);
    // Big white parameter name: fits across one or two lines.
    if(!empty){
        // Explicit two-line titles: the previous three plus four SHIFT controls.
        bool force_two=(!shift && ((page==0 && k==2) || (page==1 && k==2) || (page==2 && k==2))) ||
                       (shift && ((page==0 && k==2) || (page==1 && (k==1 || k==2 || k==3))));
        column_label(c,x+w/2,y+11,name,WHITE,force_two);
    }
    // Momentary EG RESET has a distinct envelope-retrigger symbol, not a value or meter.
    if(momentary)reset_visual(c,x+9,y+70,COLOR[k]);
    if(!empty && !momentary){
    signal_visual(c,slot,id,x+9,y+70,COLOR[k]);
    // Compact meter, then a deliberately small numeric value BELOW the bar.
    const int bar_x=x+9,bar_y=y+148,bar_w=88,bar_h=8;
    op1f_paint_box(c,bar_x,bar_y,bar_w,bar_h,MUTED);
    int span=hi-lo,steps=0;
    if(lo<0 && hi>0){
        // Signed parameters: neutral center, negative fills left, positive right.
        // Integer comparisons avoid unsupported Blackfin runtime division.
        const int half=bar_w/2;
        int maximum=v<0?-lo:hi, magnitude=v<0?-v:v;
        if(maximum>0){for(int i=1;i<=half;++i)
            if(magnitude*half*2 >= (2*i-1)*maximum)++steps;}
        if(steps){
            int bx=v<0?bar_x+half-steps:bar_x+half;
            op1f_paint_box(c,bx,bar_y,steps,bar_h,COLOR[k]);
        }
        op1f_paint_box(c,bar_x+half-1,bar_y-2,2,bar_h+4,WHITE);
    }else{
        if(span>0){int n=clamp(v-lo,0,span)*44;
            for(int i=1;i<=22;++i)if(n>=(2*i-1)*span)++steps;}
        if(steps)op1f_paint_box(c,bar_x,bar_y,steps*4,bar_h,COLOR[k]);
    }
    char digits[20];const char* shown=display_value(id,v,digits);
    // Values use the same 2x font size as parameter headings.
    ui_center(c,x+w/2,y+166,shown,WHITE,2);
    }

}
static void paint_help(void* c,unsigned page){
    static const char* const title[]={"1 MIX","2 FILTER","3 DRIVE AND EG","4 PERFORMANCE","5 MOD MATRIX"};
    static const char* const line1[]={"PRESS BLUE OR YELLOW FOR WAVES","SHIFT BLUE SELECTS 10 FILTERS","BRUTE FEEDS THE STEIN FILTERS","SUB ADDS A LOWER SQUARE WAVE","SHIFT BLUE AND GREY SET SOURCES"};
    static const char* const line2[]={"GREY SELECTS RING AND SYNC","EG INT SETS FILTER ENV DEPTH","GREY RETRIGGERS THE FILTER EG","SHIFT GREY SELECTS UNISON","PWM IS PULSE. DETUNE IS SUPERSAW."};
    op1f_paint_box(c,12,10,456,208,BG);
    rect_outline(c,12,10,456,208,COLOR[0]);
    ui_center(c,240,23,title[page],COLOR[0],2);
    ui_center(c,240,53,line1[page],WHITE,2);
    ui_center(c,240,77,line2[page],WHITE,2);
    ui_center(c,240,109,"SHIFT+TURN  ALT CONTROLS",WHITE,2);
    ui_center(c,240,132,"ORANGE  NEXT / SHIFT  BACK",COLOR[3],2);
    ui_center(c,240,165,"PRESS BLUE  RANDOM SOUND",COLOR[0],2);
    ui_center(c,240,190,"HELP  CLOSE",WHITE,2);
}
static void paint_popup(void* c,unsigned slot,const char* warning){
    unsigned k=popup.knob;
    const char* label=warning;
    const char* text="";
    char digits[20];
    if(!warning){
        int id=popup.id;
        if(id==RANDOM_ID){label="RANDOM SOUND";text="READY";}
        else if(id==NATIVE_COUNT+EGRESET){label="EG RESET";text="TRIGGER";}
        else{
            // A push shortcut may point at a different parameter than TURN.
            label=popup.shift?SHROT[popup.page][k]:ROT[popup.page][k];
            if(id!=control(popup.page,popup.shift,k)){
                if(id==NATIVE_COUNT+W1)label="OSC1 WAVE";
                if(id==NATIVE_COUNT+W2)label="OSC2 WAVE";
                if(id==NATIVE_COUNT+MOD2)label="OSC2 MOD";
                if(id==NATIVE_COUNT+FTYPE)label="FILTER TYPE";
            }
            int value;
            if(read_value(slot,id,&value))return;
            text=display_value(id,value,digits);
        }
    }
    unsigned color=warning?COLOR[3]:COLOR[k];
    op1f_paint_box(c,72,65,336,94,BG);
    rect_outline(c,72,65,336,94,color);
    ui_center(c,240,warning?105:81,label,color,2);
    ui_center(c,240,113,text,WHITE,4);
}
extern "C" void abfield_frame(const Op1fFrame* now) OP1F_NAMED("abfield_frame");
extern "C" void abfield_frame(const Op1fFrame* now){
    if(now->bytes<FRAME_BYTES)return;
    if(!stood)stood=op1f_page_stand_in(card,0,0)!=0;
    unsigned slot=current_slot;
    bool paint=now->page==card && !now->mode && slot<SLOTS && (shown_flags&OP1F_SHOWN_UP);
    bool own=paint && shown_flags==OP1F_SHOWN_UP;
    if(now->disk || !own)clear_edits();
    if(now->disk)return;
    unsigned rides=op1f_riding(card,0);
    for(unsigned s=0;s<SLOTS;++s){
        if(!(rides&(1u<<s)))continue;
        restore(s);
        if(own && s==slot && ready[s] && !invalid[s])events(s,now->ms);
        mirror(s);
    }
    if(!paint || !now->canvas || !(rides&(1u<<slot)))return;
    void* c=now->canvas;
    unsigned page=ui_page;
    op1f_paint_box(c,0,0,480,224,BG);
    for(int k=0;k<4;++k)draw_column(c,page,k,14+k*116,slot,!!now->shift);
    const char* warning=(shown_flags&OP1F_SHOWN_OFF)?"ENGINE OFF - CHECK PERFS":
                        invalid[slot]?"UNKNOWN PRESET - READ ONLY":
                        !ready[slot]?"LOADING":dirty[slot]?"WEB SYNC PENDING":
                        editFailed?"EDIT FAILED":0;
    if(warning)paint_popup(c,slot,warning);
    else if(help_open)paint_help(c,page);
    else if(visible)paint_popup(c,slot,0);
}
