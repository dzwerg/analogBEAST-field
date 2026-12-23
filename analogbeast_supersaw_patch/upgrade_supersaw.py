#!/usr/bin/env python3
"""Upgrade analogBEAST-field Steiner/Ladder/Brute v1.1 (recipe 101) to v1.2.
Five-saw supersaw on OSC1 wave 4, CTRL1 = detune. Fails without modifying files
when a reviewed source anchor is missing. Run from open-field root.
"""
from pathlib import Path
import json, shutil

root = Path.cwd()
src = root / 'analogbeast_field' / 'analogbeast_field.cpp'
recipe = root / 'analogbeast_field' / 'recipe.json'
if not src.is_file() or not recipe.is_file():
    raise SystemExit('ERROR: open-field root with analogbeast_field/ is required')
s = src.read_text(encoding='utf-8')
r = json.loads(recipe.read_text(encoding='utf-8'))
if r.get('name') != 'analogbeast' or r.get('version') != 101:
    raise SystemExit('ERROR: expected installed Steiner/Ladder/Brute recipe v101; no changes made')
if 'BRUTE_FACTOR' not in s or 'LADDER24' not in s or 'NFTYPE[10]' not in s:
    raise SystemExit('ERROR: v1.1 source markers missing; no changes made')
if 'SUPERSAW' in s or 'supersaw_p' in s:
    raise SystemExit('ERROR: supersaw appears already installed; no changes made')

def repl(old, new, description):
    global s
    count = s.count(old)
    if count != 1:
        raise ValueError(f'{description}: expected exactly one matching source block, found {count}; no changes made')
    s = s.replace(old, new, 1)

repl('''static const int MAXEX[EXTRA_COUNT]={3,2,3,127,63,9,63,63,1,127,127,127,127,1,100};''',
     '''static const int MAXEX[EXTRA_COUNT]={4,2,3,127,63,9,63,63,1,127,127,127,127,1,100};''',
     'fifth waveform range')
repl('''    int ld1,ld2,ld3,ld4,brute_feedback;
};
static_assert(sizeof(Voice)==64,"per-voice RAM");''',
     '''    int ld1,ld2,ld3,ld4,brute_feedback;
    u32 supersaw_p[4]; // four additional detuned saw phases, main p1 is saw five
};
static_assert(sizeof(Voice)==80,"per-voice RAM");''',
     'voice memory')
# The line above occurs twice in v1.1 (fresh and EG reset), replace both together.
old='''        v->ld1=v->ld2=v->ld3=v->ld4=v->brute_feedback=0;'''
if s.count(old)!=2:
    raise ValueError(f'supersaw reset: expected two reset sites, found {s.count(old)}; no changes made')
s=s.replace(old, old+'\n        for(int k=0;k<4;++k)v->supersaw_p[k]=0;')
repl('''        v->started=(reset_generation[slot]<<1)|1u;v->p1=v->p2=0;
        v->eg_stage=1;''',
     '''        v->started=(reset_generation[slot]<<1)|1u;v->p1=v->p2=0;
        for(int k=0;k<4;++k)v->supersaw_p[k]=0;
        v->eg_stage=1;''',
     'voice trigger')
repl('''    u32 ph1=v->p1,ph2=v->p2,ns=v->nseed,lphase=v->l1phase;''',
     '''    u32 ph1=v->p1,ph2=v->p2,ns=v->nseed,lphase=v->l1phase;
    u32 ss0=v->supersaw_p[0],ss1=v->supersaw_p[1];
    u32 ss2=v->supersaw_p[2],ss3=v->supersaw_p[3];
    // Maximum detune is about +/-2.44%; zero detune produces exact unison.
    // Calculate detune once per 128-sample block (without integer division).
    const u32 ss_spread=(step1>>12)*(u32)ctrl;
    const u32 ss_half=ss_spread>>1;''',
     'supersaw phases and detune')
repl('''        switch(w1){
            case 1:a=pulse(ph1,width);break;''',
     '''        switch(w1){
            case 4:{ // SUPERSAW: five saws total, symmetric +/- detuning
                int sum=saw(ph1)+saw(ss0)+saw(ss1)+saw(ss2)+saw(ss3);
                a=(sum*6554)>>15; // ~= 1/5; bounded to Q15 audio range
                break;
            }
            case 1:a=pulse(ph1,width);break;''',
     'supersaw DSP')
repl('''        u32 prior=ph1;ph1+=step1+(u32)pitch_offset;ph2+=step2;
        if((mod==2||mod==3)&&ph1<prior)ph2=0;''',
     '''        u32 prior=ph1;u32 incr=step1+(u32)pitch_offset;
        ph1+=incr;ph2+=step2;
        if(w1==4){
            // Every saw shares OSC1 vibrato, with four symmetrical detuned rates.
            ss0+=incr-ss_spread;ss1+=incr-ss_half;
            ss2+=incr+ss_half;ss3+=incr+ss_spread;
        }
        if((mod==2||mod==3)&&ph1<prior)ph2=0;''',
     'phase advancement')
repl('''    v->p1=ph1;v->p2=ph2;v->nseed=ns;v->l1phase=lphase;''',
     '''    v->p1=ph1;v->p2=ph2;v->nseed=ns;v->l1phase=lphase;
    v->supersaw_p[0]=ss0;v->supersaw_p[1]=ss1;
    v->supersaw_p[2]=ss2;v->supersaw_p[3]=ss3;''',
     'persist phases')
repl('''static const char* const NW1[4]={"SAW","PULSE","TRI","SINE"};''',
     '''static const char* const NW1[5]={"SAW","PULSE","TRI","SINE","SUPERSAW"};''',
     'OSC1 wave names')
repl('''    if(id==NATIVE_COUNT+W1)return NW1[clamp(v,0,3)];''',
     '''    if(id==NATIVE_COUNT+W1)return NW1[clamp(v,0,4)];''',
     'OSC1 value display')
repl('''        draw_wave(c,x,y,clamp(extras[slot][j],0,(j==W1?3:2)),88,col);''',
     '''        draw_wave(c,x,y,clamp(extras[slot][j],0,(j==W1?4:2)),88,col);''',
     'OSC waveform display')
repl('''        draw_wave(c,x,y,clamp(extras[slot][W1],0,3),88,col);return;''',
     '''        draw_wave(c,x,y,clamp(extras[slot][W1],0,4),88,col);return;''',
     'OSC1 visual')
repl('''        }else if(kind==1){ // pulse / square''',
     '''        }else if(kind==4){ // supersaw: visibly layered saw edges
            line_ui(c,ox,y+30,ox+38,y+7,color);
            line_ui(c,ox,y+25,ox+38,y+2,color);
            line_ui(c,ox+38,y+2,ox+38,y+30,color);
        }else if(kind==1){ // pulse / square''',
     'supersaw UI icon')
# Ensure the normal/shift encoder and filter extensions are intact.
for invariant in ['NATIVE_COUNT+BRUTE_FACTOR', 'NATIVE_COUNT+FDEC', 'NFTYPE[10]',
                  'static_assert(sizeof(Voice)==80', 'SUPERSAW', 'ss0+=incr-ss_spread']:
    assert invariant in s, invariant

r['version'] = 102
r['about'] = 'analogBEAST-field 1.2: 5-saw SUPERSAW on OSC1 (CTRL1 detune), preserving v1.1 Steiner/Ladder/Brute filters and legacy presets.'
r['card']['asks'][0]['voice_bytes']=80
backup = src.with_suffix('.cpp.before_supersaw')
if backup.exists():
    raise SystemExit('ERROR: supersaw backup already exists; refusing to overwrite')
# Back up BOTH files before touching either.
recipe_backup = recipe.with_suffix('.json.before_supersaw')
if recipe_backup.exists():
    raise SystemExit('ERROR: recipe backup already exists; refusing to overwrite')
shutil.copy2(src, backup)
shutil.copy2(recipe, recipe_backup)
src.write_text(s,encoding='utf-8')
recipe.write_text(json.dumps(r,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
print('PATCH OK: v102, OSC1 fifth waveform SUPERSAW, CTRL1 detune 0..100, 5 total saws.')
print('10 filters and BRUTE FACTOR retained. Voice bytes:',r['card']['asks'][0]['voice_bytes'])
print('BACKUPS:',backup,recipe_backup)
print('Now regenerate card, build3, check, then test on OP-1 Field.')
