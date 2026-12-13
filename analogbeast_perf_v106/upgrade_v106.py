#!/usr/bin/env python3
"""analogBEAST-Field v105 -> v106: conservative audio hot-loop optimization.

The script makes only exact, individually checked changes to the previously
built v105 source. Nothing is written if an anchor is missing.
"""
from pathlib import Path
import json
import shutil
import sys

root = Path.cwd()
cpp = root / 'analogbeast_field' / 'analogbeast_field.cpp'
recipe = root / 'analogbeast_field' / 'recipe.json'
if not cpp.is_file() or not recipe.is_file():
    sys.exit('ERROR: run in C:\\Users\\daten\\open-field')
s = cpp.read_text(encoding='utf-8')
r = json.loads(recipe.read_text(encoding='utf-8'))
if r.get('version') != 105 or r.get('name') != 'analogbeast':
    sys.exit(f'ERROR: expected v105; found {r.get("version")!r}. No changes.')
if r.get('card',{}).get('asks',[{}])[0].get('voice_bytes') != 96:
    sys.exit('ERROR: v105 voice layout mismatch. No changes.')
if 'static_assert(sizeof(Voice)==96' not in s or 'turns[5][2][4]' not in s:
    sys.exit('ERROR: source not expected v105. No changes.')
orig = s
changes=[]
def rep(old,new,label):
    global s
    n=s.count(old)
    if n!=1:
        sys.exit(f'ERROR: {label}: expected 1 anchor, found {n}. No changes.')
    s=s.replace(old,new,1)
    changes.append(label)

# 1) Modulation: off, zero-depth and ENV-only slots no longer force a
# sine/triangle/pulse evaluation on EVERY audio sample.
rep('''        int lfo_val=sine(lphase);
        if(lfo_shape==1)lfo_val=tri(lphase);
        else if(lfo_shape==2)lfo_val=pulse(lphase,0x80000000u);''',
'''        // Fast path: no LFO waveform evaluation unless a nonzero-depth
        // matrix slot actually uses LFO. ENV-only matrix stays unchanged.
        int lfo_val=0;
        if((msrc1==1 && mdepth1) || (msrc2==1 && mdepth2)){
            if(lfo_shape==1)lfo_val=tri(lphase);
            else if(lfo_shape==2)lfo_val=pulse(lphase,0x80000000u);
            else lfo_val=sine(lphase);
        }''', 'skip unused LFO DSP')

# 2) Unison: DUAL mode must not render an unused third oscillator. TRIPLE
# retains the same samples and arithmetic, keeping tuning and voice count.
rep('''            if(w1==1){l=pulse(unilo,pulse_width);h=pulse(unihi,pulse_width);}
            else if(w1==2){l=tri(unilo);h=tri(unihi);}
            else if(w1==3){l=sine(unilo);h=sine(unihi);}
            else{l=saw(unilo);h=saw(unihi);}
            if(unison==1)a=(a+l)>>1;
            else a=((a+l+h)*10923)>>15;''',
'''            if(w1==1){l=pulse(unilo,pulse_width);if(unison==2)h=pulse(unihi,pulse_width);}
            else if(w1==2){l=tri(unilo);if(unison==2)h=tri(unihi);}
            else if(w1==3){l=sine(unilo);if(unison==2)h=sine(unihi);}
            else{l=saw(unilo);if(unison==2)h=saw(unihi);}
            if(unison==1)a=(a+l)>>1;
            else a=((a+l+h)*10923)>>15;''', 'skip unused third oscillator in DUAL')

# 3) Supersaw: when DETUNE is not an active modulation destination,
# compute phase spread once per block; avoid both per-sample clamp and
# multiply. When DETUNE is modulated, preserve exact prior behavior.
rep('''    const int lfo_shape=clamp(e[LFO_SHAPE],0,2);
    const u32 lfo_increment=''',
'''    const int lfo_shape=clamp(e[LFO_SHAPE],0,2);
    const int dynamic_detune = (msrc1 && mdepth1 && mdst1==3) ||
                               (msrc2 && mdepth2 && mdst2==3);
    const u32 steady_spread=(step1>>12)*(u32)ctrl;
    const u32 steady_half=steady_spread>>1;
    const u32 lfo_increment=''', 'prepare block-constant supersaw spread')
rep('''            u32 spread=(step1>>12)*(u32)clamp(ctrl+detune_mod,0,100);
            u32 half=spread>>1;
            ss0+=incr-spread;ss1+=incr-half;
            ss2+=incr+half;ss3+=incr+spread;''',
'''            u32 spread=steady_spread,half=steady_half;
            if(dynamic_detune){
                spread=(step1>>12)*(u32)clamp(ctrl+detune_mod,0,100);
                half=spread>>1;
            }
            ss0+=incr-spread;ss1+=incr-half;
            ss2+=incr+half;ss3+=incr+spread;''', 'constant supersaw spread fast path')

# 4) Supersaw: when all five phases are identical (zero detune, no
# prior divergence), a single saw is mathematically equivalent to the
# five-saw sum within +/-1 LSB. Only use when all phases are equal.
# Retain original phase progression so later detune changes are safe.
rep('''            case 4:{ // SUPERSAW: five saws total, symmetric +/- detuning
                int sum=saw(ph1)+saw(ss0)+saw(ss1)+saw(ss2)+saw(ss3);
                a=(sum*6554)>>15; // ~= 1/5; bounded to Q15 audio range
                break;
            }''',
'''            case 4:{ // SUPERSAW: exact phase-alignment fast path
                if(!dynamic_detune && ctrl==0 &&
                   ph1==ss0 && ph1==ss1 && ph1==ss2 && ph1==ss3){
                    // Original: (5*saw*6554)>>15; preserve same Q15 rounding.
                    int one=saw(ph1);
                    a=(one*32770)>>15;
                }else{
                    int sum=saw(ph1)+saw(ss0)+saw(ss1)+saw(ss2)+saw(ss3);
                    a=(sum*6554)>>15;
                }
                break;
            }''', 'single saw for aligned supersaw phases')
# 32770 * 32768 would overflow? 32770*32768=1,073,807,360 within signed 32-bit.

# 5) No need to compute cutoff square twice when one mod slot is
# configured for CUTOFF but sends zero on the current audio sample.
rep('''        if(filter_mod){
            int adjusted=clamp(fcut+filter_mod,0,127);
            fcut=adjusted;g=60+((adjusted*adjusted)>>1);
        }''',
'''        if(filter_mod){
            int adjusted=clamp(fcut+filter_mod,0,127);
            if(adjusted!=fcut){
                fcut=adjusted;g=60+((adjusted*adjusted)>>1);
            }
        }''', 'skip redundant filter coefficient work')

# 6) Only convert four detune phases to local stack state when selected;
# keep their progression for continuity. Existing release and preset data
# remain intact, so no voice layout, serialization or envelope changes.
for invariant in ('"BRUTE FACTOR"','"SUPERSAW"','NFTYPE[10]',
                  'NATIVE_COUNT+FDEC','static_assert(sizeof(Voice)==96',
                  'turns[5][2][4]','if(knob==3)return -2;',
                  'SUB_LEVEL','MOD2_SOURCE','UNISON_MODE'):
    if invariant not in s:
        sys.exit('ERROR: invariant missing after patch: '+invariant)
if len(changes)!=6:
    sys.exit('ERROR: incomplete patch. No changes.')
backup_cpp=cpp.with_name(cpp.name+'.before_perf_v106')
backup_recipe=recipe.with_name(recipe.name+'.before_perf_v106')
if backup_cpp.exists() or backup_recipe.exists():
    sys.exit('ERROR: backups already exist, refusing to overwrite.')
r['version']=106
r['about']='analogBEAST-Field v1.3.2: v105 five-page UI, conservative DSP fast paths (LFO, DUAL Unison, Supersaw spread, zero-detune, cutoff); experimental.'
# Write only after verifying all replacements; preserve rollback files.
shutil.copy2(cpp,backup_cpp)
shutil.copy2(recipe,backup_recipe)
try:
    cpp.write_text(s,encoding='utf-8')
    recipe.write_text(json.dumps(r,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
except Exception:
    shutil.copy2(backup_cpp,cpp)
    shutil.copy2(backup_recipe,recipe)
    raise
print('PATCH OK version 106: '+', '.join(changes))
print('UNCHANGED: 5 pages, encoders, voice_bytes=96, preset format, FM-1-inspired feedback')
print('BACKUPS:',backup_cpp,backup_recipe)
print('NOTE: no GUI frame throttling: canvas persistence is not verified')
print('Build, check and test on OP-1 Field. No realtime cycle benchmark has been run.')
