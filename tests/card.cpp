// Freestanding i386 test. Link the pack's generated card and callbacks to
// open-field's actual more implementation and the VL-1 OneKey state machine.
#include "build_r6e_card.h"
#include "build_r5_base.h"
#include "melody.h"

static unsigned mock_mask_off(){return 0;}
static void mock_mask_on(unsigned){}
static unsigned mock_cycles(){return 1;}
static int (*mock_keeps_more_set)(unsigned,const char*);
static void (*mock_lfo_more_frame)();
static int (*mock_lfo_more_fits_now)(unsigned,unsigned);
Op1fCards2 op1f_cards_2;
extern "C" void op1f_cards_lists(){}
extern "C" int op1f_cards_verdict(unsigned){return 0;}
extern "C" unsigned op1f_cards_calling(){return 1;}
extern "C" int op1f_cards_inside(const Op1fCard*){return 0;}
extern "C" void op1f_log(int,const char*,int,const char*,...){}
#include "build_b64_more.cpp"

extern "C" const Op1fCard op1f_card_analogbeast;
extern "C" const unsigned op1f_level_10=1;
extern "C" unsigned op1f_mask(){return 0;}
extern "C" void op1f_unmask(unsigned){}
extern "C" unsigned op1f_riding(const Op1fCard*,unsigned){return 255;}
extern "C" void op1f_paint_box(void*,int,int,int,int,unsigned){}
extern "C" void op1f_paint_line(void*,int,int,int,int,int,unsigned){}
extern "C" int op1f_page_stand_in(const Op1fCard*,unsigned,void*){return 1;}
static int knobs[8][8];
static char extra[8][200];
extern "C" int op1f_param_get(const Op1fCard*,unsigned,unsigned s,unsigned i,int* v){
    *v=knobs[s][i];return 0;
}
extern "C" int op1f_param_heard(const Op1fCard* c,unsigned a,unsigned s,unsigned i,int* v){
    return op1f_param_get(c,a,s,i,v);
}
extern "C" int op1f_param_set(const Op1fCard*,unsigned,unsigned s,unsigned i,int v){
    knobs[s][i]=v;return 0;
}
extern "C" int op1f_value_get(const Op1fCard*,unsigned,unsigned s,const char*,char* buf,unsigned size){
    if(!extra[s][0])return OP1F_NO_FILE;
    for(unsigned i=0;i<size;++i)if(!(buf[i]=extra[s][i]))return i;
    return OP1F_TOO_LARGE;
}
extern "C" int op1f_value_set(const Op1fCard*,unsigned,unsigned s,const char*,const char* json){
    for(unsigned i=0;i<sizeof extra[s];++i)if(!(extra[s][i]=json[i]))return 0;
    return OP1F_TOO_LARGE;
}
#define CHECK(c) do {if(!(c))return __LINE__;}while(0)
static int exercise(){
    const Op1fCard& card=op1f_card_analogbeast;
    const auto* t=static_cast<const Op1fEngineMore*>(card.asks[0].what);
    CHECK(t->more.count==30 && t->engine.count==8);
    op1f_cards_2.count=1;
    op1f_cards_2.slots[0].card=&card;
    op1f_cards_2.slots[0].first=8;
    op1f_cards_2.slots[0].end=0xfffffff0u;
    for(unsigned s=0;s<8;++s)op1f_more_ride(s,0,t,OP1F_MORE_PICKED);
    t->engine.head.shown(0,OP1F_SHOWN_UP);
    Op1fFrame f={};f.page=&card;f.bytes=sizeof f;
    Op1fInput e={};e.bytes=sizeof e;e.mine=1;e.what=OP1F_DOWN;
    card.frame(&f);
    char saved[512];
    int values[64],other[64];
    for(unsigned n=1;n<=100;++n){
        e.key=0;CHECK(card.input(&e));e.key=54;CHECK(card.input(&e));
        f.ms+=30;card.frame(&f);
        CHECK(extra[0][0]=='[' && knobs[0][4]>=65);
        CHECK(op1f_more_member_text(0,saved,sizeof saved)>0);
        CHECK(op1f_more_hand(0,0,t,n,values)==30);
        unsigned s=1+n%7;
        op1f_more_member_taken(s,saved);
        op1f_more_ride(s,0,t,OP1F_MORE_LOADED);
        CHECK(op1f_more_hand(s,0,t,n,other)==30);
        for(int i=0;i<30;++i)CHECK(values[i]==other[i]);
    }
    vl::Melody song={};
    const unsigned keys[]={vl::Rec,vl::Stop,vl::Play,vl::Stop,vl::Lift,vl::Drop};
    for(unsigned key:keys){
        e.key=key;e.what=OP1F_DOWN;
        CHECK(!card.input(&e) && song.button(key,true));
        if(key==vl::Rec){song.hear(69,100);song.tick();song.hear(69,0);}
        if(key==vl::Play || key==vl::Lift || key==vl::Drop){
            if(key==vl::Play)song.tick();
            bool on=false;
            CHECK((song.next(on)&255)==69 && on);
            unsigned voice[24]={};
            int out[130]={};out[0]=out[129]=123;
            Op1fVoiceBlockMore b={{60,0,0,128,88200,out+1,knobs[0],21426141,100<<24,
                OP1F_VOICE_FRESH|OP1F_VOICE_BEGINS,0,0,voice},values,30};
            t->engine.render(&b.block);
            CHECK(voice[0] && out[0]==123 && out[129]==123);
            if(key!=vl::Play){
                e.what=OP1F_UP;
                CHECK(!card.input(&e) && song.button(key,false));
                CHECK((song.next(on)&255)==69 && !on);
                b.block.events=OP1F_VOICE_ENDS;
                t->engine.render(&b.block);
            }
        }else if(key==vl::Stop){bool on;while(song.next(on))CHECK(!on);}
    }
    return 0;
}
extern "C" void _start(){
    int code=exercise();
    asm volatile("int $0x80"::"a"(1),"b"(code));
}
