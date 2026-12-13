#!/usr/bin/env python3
"""AnalogBEAST Field v103 -> v104: additional performance controls.
Requires v1.2.1 filter-icon patch. No overwrite of saved presets.
Each transform must match reviewed v103 source exactly once, otherwise aborts safely.
"""
from pathlib import Path
import json,shutil,re
root=Path.cwd(); src=root/'analogbeast_field/analogbeast_field.cpp'; recipe=root/'analogbeast_field/recipe.json'
if not src.is_file() or not recipe.is_file():raise SystemExit('ERROR: start inside open-field root')
s=src.read_text(encoding='utf-8'); r=json.loads(recipe.read_text(encoding='utf-8'))
if r.get('version')!=103 or r.get('name')!='analogbeast':raise SystemExit('ERROR: requires analogBEAST-Field version 103')
for m in ('NFTYPE[10]','BRUTE_FACTOR','SUPERSAW','static_assert(sizeof(Voice)==80','preview'):
    if m not in s:raise SystemExit('ERROR: version 103 marker missing: '+m)
orig=s

def rep(old,new,label):
    global s
    count=s.count(old)
    if count!=1:raise SystemExit(f'ERROR: {label}: expected exactly one matching source block, found {count}; no changes made')
    s=s.replace(old,new,1)

# Stage 1: Extra presets are stored in the same fixed array, appended only.
rep('BRUTE_FACTOR, EXTRA_COUNT };','''BRUTE_FACTOR,
    SUB_LEVEL, SUB_OCT, OVERTONE_LEVEL, OVERTONE_HARM,
    GLIDE_TIME, GLIDE_MODE, UNISON_MODE, UNISON_DETUNE,
    MOD1_SOURCE, MOD1_DEST, MOD1_DEPTH, MOD2_SOURCE, MOD2_DEST, MOD2_DEPTH,
    LFO_RATE, LFO_SHAPE, EXTRA_COUNT };''','extra enums')
# Inspect literal initializer arrays, append defaults preserving exact existing values.
for prefix,values in [
 ('INIT',[0,1,0,2,0,0,0,15,0,0,0,0,0,0,6,0]),
 ('MINEX',[0,1,0,2,0,0,0,0,0,0,-63,0,0,-63,0,0]),
 ('MAXEX',[100,2,100,5,127,1,2,100,2,3,63,2,3,63,127,2])]:
    pat=r'(static const int '+prefix+r'\[EXTRA_COUNT\]=\{)([^}]*)(\};)'
    ma=re.search(pat,s)
    if not ma:raise SystemExit('ERROR: cannot locate '+prefix+' initializer')
    fields=[int(x.strip()) for x in ma.group(2).split(',')]
    if len(fields)!=15:raise SystemExit('ERROR: '+prefix+' expected old 15 parameters, got '+str(len(fields)))
    fresh=ma.group(1)+','.join(map(str,fields+values))+ma.group(3)
    s=s[:ma.start()]+fresh+s[ma.end():]
# v1.1 parser returned early only for older 14-count format; allow old 14/15 as well as future shorter arrays.
start='''static int parse_extra(const char* txt,int* values){'''
end='''static void put(char* buf,int* pos,const char* s)'''
a=s.find(start);b=s.find(end)
if a<0 or b<0 or a>b:raise SystemExit('ERROR: parse_extra anchors unavailable')
s=s[:a]+'''static int parse_extra(const char* txt,int* values){
    if(*txt!='[')return 0;
    ++txt;
    // load_extra() prepares INIT defaults for newly appended parameters.
    for(int i=0;i<EXTRA_COUNT;++i){
        int v=0;
        if(*txt==']')return i>=14; // v1.0:14 / v1.1:15 / v1.2.1:15
        if(!json_number(&txt,&v))return 0;
        values[i]=clamp(v,MINEX[i],MAXEX[i]);
        if(*txt==']')return 1;
        if(*txt!=',')return 0;
        ++txt;
    }
    return *txt==']';
}
''' +s[b:]
# Longer serialized parameter arrays require a larger buffer. Bound JSON writer to 384 bytes.
rep('''*pos<190''','''*pos<382''','JSON size limit')
rep('''char buf[192];int tmp[EXTRA_COUNT];''','''char buf[384];int tmp[EXTRA_COUNT];''','preset load buffer')
rep('''char buf[192];extra_json(s,buf);''','''char buf[384];extra_json(s,buf);''','preset save buffer')

# Stage 2: per-voice oscillator and glide state; 4 fields = +16 bytes.
rep('''    u32 supersaw_p[4]; // four additional detuned saw phases, main p1 is saw five''','''    u32 supersaw_p[4]; // four additional detuned saw phases, main p1 is saw five
    u32 sub_phase,unison_lo,unison_hi,glide_step;''','voice state add')
rep('''static_assert(sizeof(Voice)==80,"per-voice RAM");''','''static_assert(sizeof(Voice)==96,"per-voice RAM");''','voice layout')
# Every new voice starts without stale phase; all local EG resets maintain same output behavior.
rep('''        v->p1=v->p2=v->l1phase=0;v->nseed=''', '''        v->p1=v->p2=v->l1phase=0;
        v->sub_phase=v->unison_lo=v->unison_hi=v->glide_step=0;
        v->nseed=''', 'fresh voice phases')
rep('''        v->started=(reset_generation[slot]<<1)|1u;v->p1=v->p2=0;''','''        v->started=(reset_generation[slot]<<1)|1u;v->p1=v->p2=0;
        v->sub_phase=v->unison_lo=v->unison_hi=0;''','trigger phases')
# shared last note pitch permits poly glide starting at latest note across voice slots
rep('''static u32 stood=0;''','''static u32 stood=0;
static volatile u32 last_pitch[SLOTS];''','last pitch')
rep('''        v->eg_stage=1;
    }
    if(b->events&(u32)OP1F_VOICE_ENDS)''','''        v->eg_stage=1;
        u32 previous=last_pitch[slot];
        v->glide_step=(extras[slot][GLIDE_TIME] && previous)?previous:b->step;
        last_pitch[slot]=b->step;
    }
    if(b->events&(u32)OP1F_VOICE_ENDS)''','glide trigger')
# stage3: add new controls via extra pages, old 0/1/2 intact
rep('''static volatile int turns[3][2][4], clicks[3][2][4];''','''static volatile int turns[6][2][4], clicks[6][2][4];''','ui input arrays')
rep('''    static const int adsr[4]={NATIVE_COUNT+FATT,NATIVE_COUNT+FDEC,NATIVE_COUNT+FSUS,NATIVE_COUNT+FREL};''','''    if(page==3){
        static const int plain[4]={NATIVE_COUNT+SUB_LEVEL,NATIVE_COUNT+SUB_OCT,NATIVE_COUNT+OVERTONE_LEVEL,NATIVE_COUNT+OVERTONE_HARM};
        static const int sh[4]={NATIVE_COUNT+SUB_LEVEL,NATIVE_COUNT+SUB_OCT,NATIVE_COUNT+OVERTONE_LEVEL,NATIVE_COUNT+OVERTONE_HARM};
        return shifted?sh[knob]:plain[knob];
    }
    if(page==4){
        static const int plain[4]={NATIVE_COUNT+GLIDE_TIME,NATIVE_COUNT+GLIDE_MODE,NATIVE_COUNT+UNISON_MODE,NATIVE_COUNT+UNISON_DETUNE};
        return plain[knob];
    }
    if(page==5){
        static const int plain[4]={NATIVE_COUNT+MOD1_DEPTH,NATIVE_COUNT+MOD1_DEST,NATIVE_COUNT+MOD2_DEPTH,NATIVE_COUNT+MOD2_DEST};
        static const int sh[4]={NATIVE_COUNT+MOD1_SOURCE,NATIVE_COUNT+LFO_RATE,NATIVE_COUNT+MOD2_SOURCE,NATIVE_COUNT+LFO_SHAPE};
        return shifted?sh[knob]:plain[knob];
    }
    static const int adsr[4]={NATIVE_COUNT+FATT,NATIVE_COUNT+FDEC,NATIVE_COUNT+FSUS,NATIVE_COUNT+FREL};''','new controls')
# page3 SHIFT was used twice for same controls, avoid confusing duplicates by using only normal and show same w shift on page3, page4 shift too.
if s.count('for(int page=0;page<3;++page)')!=2:
    raise SystemExit('ERROR: expected two page loops, no changes made')
s=s.replace('for(int page=0;page<3;++page)','for(int page=0;page<6;++page)')
rep('''u32 next=ui_page+(shift?2u:1u);if(next>=3u)next-=3u;''','''u32 next=ui_page+(shift?5u:1u);if(next>=6u)next-=6u;''','page wrap and shift-prev')
rep('''unsigned page=ui_page<3?ui_page:0;''','''unsigned page=ui_page<6?ui_page:0;''','page display range')
# Expand 2D labels and SHIFT labels carefully, keeping previous 3 pages unchanged.
for var in ('ROT','SHROT','PRESSES'):
    marker='static const char* const '+var+'[3][4]'
    idx=s.find(marker)
    if idx<0:raise SystemExit('ERROR: missing '+var)
    start_idx=s.find('{',idx)
    end_idx=s.find(';',start_idx)
    literal=s[start_idx:end_idx]
    if var=='ROT':new='''{"SUB LEVEL","SUB OCT","OVERTONES","HARMONIC"},{"GLIDE TIME","GLIDE MODE","UNISON","DETUNE"},{"MOD 1 AMT","MOD 1 DEST","MOD 2 AMT","MOD 2 DEST"}'''
    elif var=='SHROT':new='''{"SUB LEVEL","SUB OCT","OVERTONES","HARMONIC"},{"GLIDE TIME","GLIDE MODE","UNISON","DETUNE"},{"MOD 1 SRC","LFO RATE","MOD 2 SRC","LFO SHAPE"}'''
    else:new='''{"","","","PAGE"},{"","","","PAGE"},{"","","","PAGE"}'''
    if not literal.endswith('}'):raise SystemExit('ERROR: '+var+' array malformed')
    literal=literal[:-1]+','+new+'}'
    s=s[:idx]+s[idx:].replace(marker,'static const char* const '+var+'[6][4]',1)
    # after modifying marker, re-find the array delimiters
    idx=s.find('static const char* const '+var+'[6][4]'); a=s.find('{',idx); b=s.find(';',a)
    s=s[:a]+literal+s[b:]
# table value display for enumerated controls.
rep('''    if(id==NATIVE_COUNT+DIST)return v?"ON":"OFF";''','''    if(id==NATIVE_COUNT+DIST)return v?"ON":"OFF";
    if(id==NATIVE_COUNT+GLIDE_MODE)return v?"ON":"OFF";
    if(id==NATIVE_COUNT+UNISON_MODE){static const char* const names[3]={"OFF","DUAL","TRIPLE"};return names[clamp(v,0,2)];}
    if(id==NATIVE_COUNT+MOD1_SOURCE || id==NATIVE_COUNT+MOD2_SOURCE){static const char* const sources[3]={"OFF","LFO","ENV"};return sources[clamp(v,0,2)];}
    if(id==NATIVE_COUNT+MOD1_DEST || id==NATIVE_COUNT+MOD2_DEST){static const char* const dest[4]={"PITCH","CUTOFF","PWM","DETUNE"};return dest[clamp(v,0,3)];}
    if(id==NATIVE_COUNT+LFO_SHAPE){static const char* const shape[3]={"SINE","TRI","SQUARE"};return shape[clamp(v,0,2)];}''','extra displayed values')
# click cycling for new enumerations is optional, no new clicks (except orange page), SHIFT/turn for values supported.
# Important: don't access existing 3-page tables out of bounds; page3+ labels now exist.

# Stage 4: DSP - minimal bounded additions, fixed-point; preserve old path when settings zero.
rep('''    u32 step1=b->step,step2=tuned(step1,semi,e[TUNE2]);''','''    u32 step1=b->step,step2=tuned(step1,semi,e[TUNE2]);
    // Poly glide: each new note glides from previous played note when enabled.
    // GLIDE_MODE=0 disables it. 1 uses exponential pitch smoothing.
    if(e[GLIDE_MODE] && e[GLIDE_TIME] && v->glide_step){
        u32 cur=v->glide_step,target=step1;
        int rate=clamp(2+(e[GLIDE_TIME]>>4),2,9);
        if(cur<target){u32 move=(target-cur)>>rate;cur+=move?move:1u;if(cur>target)cur=target;}
        else if(cur>target){u32 move=(cur-target)>>rate;cur-=move?move:1u;if(cur<target)cur=target;}
        v->glide_step=cur;
        step1=cur;
        step2=tuned(step1,semi,e[TUNE2]);
    }else v->glide_step=step1;''','glide DSP')
# Need call glide smoothing per sample, not per block? model uses per block, sample loop updates phase constant; acceptable slew time broad.
rep('''    u32 ph1=v->p1,ph2=v->p2,ns=v->nseed,lphase=v->l1phase;''','''    u32 ph1=v->p1,ph2=v->p2,ns=v->nseed,lphase=v->l1phase;
    u32 subph=v->sub_phase,unilo=v->unison_lo,unihi=v->unison_hi;
    const int sublevel=clamp(e[SUB_LEVEL],0,100);
    const int overlevel=clamp(e[OVERTONE_LEVEL],0,100);
    const int overharm=clamp(e[OVERTONE_HARM],2,5);
    const int unison=clamp(e[UNISON_MODE],0,2);
    const u32 ud=(step1>>12)*(u32)clamp(e[UNISON_DETUNE],0,100);''','new phase state and levels')
# Common synthesis wave generator for unison match W1; supersaw uses saw for additional detune layers.
rep('''        // OSC2 need not be evaluated if it cannot reach either mixer or''','''        // 2 or 3 internal voices per key (not extra OP-1 voice allocations).
        if(unison){
            int l=0,h=0;
            if(w1==1){l=pulse(unilo,width);h=pulse(unihi,width);}
            else if(w1==2){l=tri(unilo);h=tri(unihi);}
            else if(w1==3){l=sine(unilo);h=sine(unihi);}
            else{l=saw(unilo);h=saw(unihi);}
            if(unison==1)a=(a+l)>>1;
            else a=(a+l+h)/3; // bounded: each term [-32768..32767]
        }
        // OSC2 need not be evaluated if it cannot reach either mixer or''','unison waveform')
# Bug: `a+l+h` can be 98k safe, division generates libgcc symbol? cross-build no division (runtime helper) use multiply fixedpoint.
rep('''else a=(a+l+h)/3; // bounded: each term [-32768..32767]''','''else a=((a+l+h)*10923)>>15; // ~= divide by 3, fixed-point''','no div runtime')
rep('''        int m=sat16(((a*level1)>>7)+((bb*level2)>>7)+((n*leveln)>>7));''','''        // Sub: octave 1/2 below OSC1, square. Harmonics: 2nd..5th saw partial.
        int sub=sublevel?pulse(subph,0x80000000u):0;
        int overt=overlevel?saw(ph1*(u32)overharm):0;
        int m=sat16(((a*level1)>>7)+((bb*level2)>>7)+((n*leveln)>>7)
                    +((sub*sublevel)>>7)+((overt*overlevel)>>7));''','sub overtone mixing')
rep('''        if((mod==2||mod==3)&&ph1<prior)ph2=0;''','''        if(unison){unilo+=incr-ud;unihi+=incr+ud;}
        subph+=(incr>>(e[SUB_OCT]==2?2:1));
        if((mod==2||mod==3)&&ph1<prior)ph2=0;''','additional phases')
rep('''    v->p1=ph1;v->p2=ph2;v->nseed=ns;v->l1phase=lphase;''','''    v->p1=ph1;v->p2=ph2;v->nseed=ns;v->l1phase=lphase;
    v->sub_phase=subph;v->unison_lo=unilo;v->unison_hi=unihi;''','persist additional phases')

# Stage 5: modulation matrix; per-sample LFO / filter ENV to cutoff, pitch, PWM, supersaw detune.
# Mod is intentionally a small bounded 2-slot matrix, not a fully general MIDI matrix.
rep('''    const u32 ss_spread=(step1>>12)*(u32)ctrl;''','''    const u32 ss_spread=(step1>>12)*(u32)ctrl;
    const int msrc1=clamp(e[MOD1_SOURCE],0,2),mdst1=clamp(e[MOD1_DEST],0,3),mdepth1=clamp(e[MOD1_DEPTH],-63,63);
    const int msrc2=clamp(e[MOD2_SOURCE],0,2),mdst2=clamp(e[MOD2_DEST],0,3),mdepth2=clamp(e[MOD2_DEPTH],-63,63);
    const int lfo_shape=clamp(e[LFO_SHAPE],0,2);
    const u32 lfo_increment=0x00003600u+(u32)clamp(e[LFO_RATE],0,127)*0x00001000u;''','mod matrix setup')
# Per-sample before oscillator output calculate 4 modulation values from 2 sources.
rep('''        int a=0,bb=0;
        switch(w1){''','''        int lfo_val=sine(lphase);
        if(lfo_shape==1)lfo_val=tri(lphase);
        else if(lfo_shape==2)lfo_val=pulse(lphase,0x80000000u);
        int pitch_mod=0,filter_mod=0,pwm_mod=0,detune_mod=0;
        if(msrc1 && mdepth1){
            int value=(msrc1==1?lfo_val:(eg-16384));
            int amount=(value*mdepth1)>>15;
            if(mdst1==0)pitch_mod+=amount;
            if(mdst1==1)filter_mod+=amount;
            if(mdst1==2)pwm_mod+=amount;
            if(mdst1==3)detune_mod+=amount;
        }
        if(msrc2 && mdepth2){
            int value=(msrc2==1?lfo_val:(eg-16384));
            int amount=(value*mdepth2)>>15;
            if(mdst2==0)pitch_mod+=amount;
            if(mdst2==1)filter_mod+=amount;
            if(mdst2==2)pwm_mod+=amount;
            if(mdst2==3)detune_mod+=amount;
        }
        int a=0,bb=0;
        // Envelope-based PWM modulation is bounded around original pulse width.
        u32 pulse_width=width;
        if(pwm_mod){
            int shift=clamp(pwm_mod,-100,100)*5000000;
            pulse_width=(u32)clamp((int)(width>>1)+(shift>>1),0,0x7fffffffu)<<1;
        }
        switch(w1){''','two-slot mod matrix')
# 5000000 *100 fits +/-500M (safe). width>>1 1G +250M fine. clamp signed int max 2G.
rep('''case 1:a=pulse(ph1,width);break;''','''case 1:a=pulse(ph1,pulse_width);break;''','modulated pulse width')
rep('''if(w1==1){l=pulse(unilo,width);h=pulse(unihi,width);}''','''if(w1==1){l=pulse(unilo,pulse_width);h=pulse(unihi,pulse_width);}''','unison PWM')
rep('''        int y=0;
        if(type<=4){''','''        if(filter_mod){
            int adjusted=clamp(fcut+filter_mod,0,127);
            fcut=adjusted;g=60+((adjusted*adjusted)>>1);
        }
        int y=0;
        if(type<=4){''','filter modulation')
rep('''        u32 prior=ph1;u32 incr=step1+(u32)pitch_offset;''','''        // Pitch modulation: +/- about one semitone, bounded relative to step.
        int pitch_depth=clamp(pitch_mod,-100,100);
        int pitch_delta=((int)(step1>>12)*pitch_depth)>>3;
        u32 prior=ph1;u32 incr=step1+(u32)(pitch_offset+pitch_delta);''','pitch matrix destination')
rep('''            ss0+=incr-ss_spread;ss1+=incr-ss_half;
            ss2+=incr+ss_half;ss3+=incr+ss_spread;''','''            u32 spread=(step1>>12)*(u32)clamp(ctrl+detune_mod,0,100);
            u32 half=spread>>1;
            ss0+=incr-spread;ss1+=incr-half;
            ss2+=incr+half;ss3+=incr+spread;''','detune destination')
# Remove old variables rendered unused; warnings -Werror.
rep('''    const u32 ss_half=ss_spread>>1;''','''    (void)ss_spread;''','unused spread')
rep('''        lphase+=0x00009600u;''','''        lphase+=lfo_increment;''','lfo rate')
# Stage 6: make Steiner-Brute reinjection closer to FM-1 Golana semantics.
# FM-1 source uses previous sample's VCA output for filter-input feedback,
# after distortion but before external FX. Open-field owns the final VCA, so
# we feed our final *synth* sample instead; an exact hardware match is impossible.
rep('    const int brute_gain=brute*230; // Q15, feedback below unity; only Steiner modes',
    '    // The FM-1 uses roughly 0..3x previous-sample feedback before input saturation.',
    'brute feedback coefficient')
rep('            int incoming=soft(sat16(m+qmul(brute_fb,brute_gain)));',
    '            int injected=(brute_fb*brute*3)>>7; // bounded FM-1 style gain\n            int incoming=soft(clamp(m+injected,-49152,49151));',
    'brute reinjection')
rep('            brute_fb=sat16(y);',
    '            // Feedback sample is captured after optional synth distortion.',
    'brute capture deferral')
rep('        if(e[DIST])y=soft(y<<2);',
    '        if(e[DIST])y=soft(y<<2);\n        if(type>=5 && type<=7)brute_fb=sat16(y);',
    'brute post-distortion sample')

# Preserve default LFO rate of old firmware on empty settings by choosing default rate=6:
# new LFO_INCREMENT 0x3600+6*0x1000 = 0x9600 (exact old default).
# only MOD destinations enabled affect synth paths.

# Rendering: small caption for new pages, no modification to old menu control routes.
# UI existing uses 3 page distinct control labels, expanded 6.
rep('''    // The unassigned orange TURN on page 3 deliberately has no parameter display.''','''    // Orange TURN remains unused on the original third page.
    // New pages use all four encoders for performance/modulation parameters.''','ui comment')
# Limit v104 scope and refuse if any code invariant is missing.
for invariant in ('"BRUTE FACTOR"','"SUPERSAW"','NFTYPE[10]','static_assert(sizeof(Voice)==96','NATIVE_COUNT+FDEC','MOD1_SOURCE','MOD2_SOURCE','SUB_LEVEL','OVERTONE_LEVEL'):
    if invariant not in s:raise SystemExit('ERROR: lost invariant '+invariant)
r['version']=104
r['about']='analogBEAST-Field v1.3: SUB, OVERTONES, glide, internal 2/3-voice unison, two-slot modulation matrix, plus new pages. Experimental.'
r['card']['asks'][0]['voice_bytes']=96
backup=src.with_suffix('.cpp.before_performance_v104'); recipe_backup=recipe.with_suffix('.json.before_performance_v104')
if backup.exists() or recipe_backup.exists():raise SystemExit('ERROR: backup exists; refusing overwrite')
shutil.copy2(src,backup);shutil.copy2(recipe,recipe_backup)
src.write_text(s,encoding='utf-8');recipe.write_text(json.dumps(r,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
print('PATCH OK version 104: SUB/OVERTONES/GLIDE/UNISON/MOD MATRIX; three new menus')
print('SOURCE/RECIPE BACKUPS:',backup,recipe_backup)
print('NOTE: FM-1 Brute-Factor feedback amount and post-distortion capture approximated. OP-1 native VCA and Steiner integrator topology still differ.')
print('Regenerate card and build3, then test on OP-1 Field. Do not install if build/check fails.')
