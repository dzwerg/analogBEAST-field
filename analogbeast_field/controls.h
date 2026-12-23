// Small FIFO keeps clicks and turns in order across page changes. Only
// publish/consume single events under the mask, never call a setter there.
enum { RANDOM_ID=PARAMS+1, QUEUE=64 };
struct Edit {int id,delta;unsigned page,shift,knob;};
static Edit queue[QUEUE],popup;
static volatile unsigned head,tail;
static u32 popupAt;
static volatile bool visible,editFailed;

static void clear_edits(){
    unsigned key=op1f_mask();
    tail=head;
    help_open=0;
    visible=editFailed=false;
    op1f_unmask(key);
}
extern "C" void abfield_changed(unsigned where,unsigned which,unsigned how) OP1F_NAMED("abfield_changed");
extern "C" void abfield_changed(unsigned where,unsigned which,unsigned how){
    if(where!=OP1F_KEEP_SYNTH || which>=SLOTS || how==OP1F_KEPT_SAVED)return;
    pending[which]=how;
    ready[which]=dirty[which]=invalid[which]=0;
    if(which==current_slot)clear_edits();
}
extern "C" void abfield_shown(unsigned slot,unsigned flags) OP1F_NAMED("abfield_shown");
extern "C" void abfield_shown(unsigned slot,unsigned flags){
    if(slot!=current_slot || flags!=OP1F_SHOWN_UP)clear_edits();
    current_slot=slot;shown_flags=flags;
}

extern "C" int abfield_input(const Op1fInput* e) OP1F_NAMED("abfield_input");
extern "C" int abfield_input(const Op1fInput* e){
    if(e->bytes<INPUT_BYTES || !e->mine || e->mode || current_slot>=SLOTS ||
       shown_flags!=OP1F_SHOWN_UP)return 0;
    bool turn=e->what==OP1F_TURN;
    bool down=e->what==OP1F_DOWN || e->what==OP1F_DOWN_SHIFT;
    unsigned shift=!!(e->shift || e->what==OP1F_DOWN_SHIFT);
    if(!turn && !e->key && !shift){
        if(down){help_open^=1u;visible=false;}
        return down || e->what==OP1F_UP;
    }
    if(turn ? e->key>=4 : (!down || e->key<54 || e->key>57))return 0;
    unsigned page=ui_page,knob=turn?e->key:e->key-54;
    int id=turn?control(page,shift,knob):clicked(page,knob);
    if(id==-2){
        unsigned next=page+(shift?4:1);
        ui_page=next>=5?next-5:next;
        visible=false;
        return 1;
    }
    if(help_open){
        if(turn || knob!=0 || shift)return 1;
        id=RANDOM_ID;
        help_open=0;
    }
    if(id<0)return 0;
    int delta=turn?e->turn/1024:shift?-1:1;
    if(!delta)return 1;
    unsigned key=op1f_mask();
    if(head-tail<QUEUE){
        queue[head&(QUEUE-1)]={id,delta,page,shift,knob};
        ++head;
    }else editFailed=true;
    op1f_unmask(key);
    return 1;
}

static bool apply(unsigned slot,const Edit& edit,unsigned ms){
    int id=edit.id;
    if(id==RANDOM_ID)return randomise(slot,ms);
    if(id==NATIVE_COUNT+EGRESET){++reset_generation[slot];return true;}
    int value;
    if(read_value(slot,id,&value))return false;
    int j=id-NATIVE_COUNT;
    int lo=j<0?NMIN[id]:MINEX[j],hi=j<0?NMAX[id]:MAXEX[j];
    value+=edit.delta;
    if(j==W1 || j==W2 || j==MOD2 || j==FTYPE || j==DIST){
        int range=hi-lo+1;
        while(value<lo)value+=range;
        while(value>hi)value-=range;
    }
    return !write_value(slot,id,clamp(value,lo,hi));
}
static void events(unsigned slot,unsigned ms){
    unsigned end=head;
    while(tail!=end){
        unsigned key=op1f_mask();
        Edit edit=queue[tail&(QUEUE-1)];
        ++tail;
        op1f_unmask(key);
        editFailed=!apply(slot,edit,ms);
        popup=edit;popupAt=ms;
        visible=edit.page==ui_page;
    }
    if(ms-popupAt>=1500u)visible=false;
}
