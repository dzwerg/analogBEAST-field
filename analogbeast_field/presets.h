// Display thread only. more is the live store. Keep the v1.3 array solely
// as an interchange format for WEB and older devices.
enum { LEGACY_RESET=13, PARAMS=NATIVE_COUNT+EXTRA_COUNT };
static u32 pending[SLOTS],dirty[SLOTS],invalid[SLOTS],ready[SLOTS];
static char legacy[OP1F_VALUE_MOST+1];

static void spaces(const char*& p){
    while(*p==' ' || *p=='\n' || *p=='\t' || *p=='\r')++p;
}
static bool parse_extra(const char* p,int* values){
    for(int j=0;j<EXTRA_COUNT;++j)values[j]=INIT[j];
    spaces(p);
    if(*p++!='[')return false;
    for(int i=0;i<=EXTRA_COUNT;++i){
        spaces(p);
        bool negative=*p=='-';
        if(negative)++p;
        if(*p<'0' || *p>'9')return false;
        int n=0;
        while(*p>='0' && *p<='9'){
            n=10*n+(*p++-'0');
            if(n>99999)return false;
        }
        if(i!=LEGACY_RESET){
            int j=i-(i>LEGACY_RESET);
            int value=negative?-n:n;
            if(value<MINEX[j] || value>MAXEX[j])return false;
            values[j]=value;
        }
        spaces(p);
        if(*p==']'){
            ++p;spaces(p);
            return i>=LEGACY_RESET && !*p;
        }
        if(*p++!=',')return false;
    }
    return false;
}

static int read_value(unsigned slot,int id,int* v){
    if(id<NATIVE_COUNT)return op1f_param_get(card,0,slot,id,v);
    return op1f_more_get(card,0,slot,id-NATIVE_COUNT,v);
}
static int write_value(unsigned slot,int id,int v){
    if(id<NATIVE_COUNT)return op1f_param_set(card,0,slot,id,v);
    int status=op1f_more_set(card,0,slot,id-NATIVE_COUNT,v);
    if(!status)dirty[slot]=1;
    return status;
}
static void mirror(unsigned slot){
    if(!dirty[slot] || invalid[slot] || !ready[slot])return;
    char* at=legacy;
    *at++='[';
    for(int j=0;j<EXTRA_COUNT;++j){
        if(j)*at++=',';
        if(j==LEGACY_RESET){*at++='0';*at++=',';}
        int value;
        if(op1f_more_get(card,0,slot,j,&value))return;
        int_text(at,value);
        while(*at)++at;
    }
    *at++=']';*at=0;
    if(!op1f_value_set(card,OP1F_KEEP_SYNTH,slot,"abfield_extra",legacy))dirty[slot]=0;
}
static void restore(unsigned slot){
    if(ready[slot])return;
    int values[EXTRA_COUNT];
    int n=op1f_value_get(card,OP1F_KEEP_SYNTH,slot,"abfield_extra",legacy,sizeof legacy);
    if(n<0 && n!=OP1F_NO_FILE)return;
    if(n>=0 && !parse_extra(legacy,values)){
        // Leave unrecognised data untouched and announce it before any edits.
        invalid[slot]=ready[slot]=1;
        return;
    }
    bool native=false;
    for(int j=0;j<EXTRA_COUNT;++j){
        int value;
        if(op1f_more_get(card,0,slot,j,&value))return;
        if(value!=INIT[j])native=true;
    }
    // WEB preserves unknown JSON verbatim, so its edited legacy values win
    // over a stale op1f_more on file load. Prefer the live slot on restart.
    if(n>=0 && (pending[slot]==OP1F_KEPT_LOADED || !native)){
        for(int j=0;j<EXTRA_COUNT;++j)
            if(op1f_more_set(card,0,slot,j,values[j]))return;
    }else if(native)dirty[slot]=1;
    ready[slot]=1;
}

// Same distribution as WEB public/patches.js randomPatch for the engine.
// Amp ADSR and patch gain remain under firmware control.
static u32 seed=0x42454153u;
static int pick(int count){return int((noise32(&seed)>>16)*count>>16);}
static bool randomise(unsigned slot,unsigned ms){
    seed^=ms;
    if(!seed)seed=1;
    int before[PARAMS],patch[PARAMS];
    for(int i=0;i<PARAMS;++i){
        if(read_value(slot,i,before+i))return false;
        int lo=i<NATIVE_COUNT?NMIN[i]:MINEX[i-NATIVE_COUNT];
        int hi=i<NATIVE_COUNT?NMAX[i]:MAXEX[i-NATIVE_COUNT];
        patch[i]=lo+int(((noise32(&seed)>>16)*(hi-lo)+32768)>>16);
    }
    patch[CUT]=45+pick(83);
    patch[MIX1]=65+pick(36);
    patch[MIXN]>>=3;
    patch[NATIVE_COUNT+GLIDE_TIME]>>=2;
    for(int i=0;i<PARAMS;++i){
        if(write_value(slot,i,patch[i])){
            while(i>0){--i;write_value(slot,i,before[i]);}
            return false;
        }
    }
    return true;
}
