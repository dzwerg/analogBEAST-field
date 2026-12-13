#!/usr/bin/env python3
"""Static source and recipe consistency tests; NOT a hardware test."""
from pathlib import Path
import json,re,sys
root=Path.cwd();p=root/'analogbeast_field/analogbeast_field.cpp';q=root/'analogbeast_field/recipe.json'
s=p.read_text(encoding='utf-8');r=json.loads(q.read_text(encoding='utf-8'))
checks={
 'recipe v104':r['version']==104,
 '96-byte voice':r['card']['asks'][0]['voice_bytes']==96 and 'static_assert(sizeof(Voice)==96' in s,
 'six UI pages':all(x in s for x in ('turns[6][2][4]','ROT[6][4]','SHROT[6][4]','ui_page<6','shift?5u:1u')),
 'legacy filter names': 'NFTYPE[10]' in s,
 'supersaw': 'SUPERSAW' in s and 'supersaw_p[4]' in s,
 'brute factor': 'NATIVE_COUNT+BRUTE_FACTOR' in s and 'brute_fb*brute*3' in s,
 'sub oscillator': 'subph+=' in s and 'SUB_LEVEL' in s,
 'overtone oscillator': 'OVERTONE_HARM' in s and 'saw(ph1*(u32)overharm)' in s,
 'glide': 'glide_step' in s and 'last_pitch[SLOTS]' in s,
 'unison': 'unison_lo' in s and 'unison_hi' in s,
 'two mod slots': 'MOD1_SOURCE' in s and 'MOD2_SOURCE' in s,
 'preset legacy support': "if(*txt==']')return i>=14" in s,
 'page3 decay': 'NATIVE_COUNT+FDEC' in s,
}
for key,value in checks.items():print(('PASS' if value else 'FAIL')+' '+key)
if not all(checks.values()):sys.exit(1)
print('STATIC CHECK PASS: requires Blackfin build, runtime tests, auditory tests')
