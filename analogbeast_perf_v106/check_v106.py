#!/usr/bin/env python3
from pathlib import Path
import json,sys
root=Path.cwd(); cpp=root/'analogbeast_field/analogbeast_field.cpp'; recipe=root/'analogbeast_field/recipe.json'
if not cpp.exists() or not recipe.exists():sys.exit('ERROR: open-field root missing')
s=cpp.read_text(encoding='utf-8'); r=json.loads(recipe.read_text(encoding='utf-8'))
checks={
    'recipe v106':r['version']==106,
    '96-byte voice':r['card']['asks'][0]['voice_bytes']==96 and 'static_assert(sizeof(Voice)==96' in s,
    'five pages':'turns[5][2][4]' in s and 'ui_page<5' in s,
    'BRUTE FACTOR':'BRUTE_FACTOR' in s,
    'ten filters':'NFTYPE[10]' in s,
    'SUPERSAW':'SUPERSAW' in s,
    'SUB':'SUB_LEVEL' in s,
    'UNISON':'UNISON_MODE' in s,
    'GLIDE':'GLIDE_MODE' in s,
    'modulation matrix':'MOD1_SOURCE' in s and 'MOD2_SOURCE' in s,
    'LFO fast path':'if((msrc1==1 && mdepth1) || (msrc2==1 && mdepth2))' in s,
    'constant detune path':'if(dynamic_detune)' in s,
    'DUAL avoids third saw':'if(unison==2)h=saw(unihi)' in s,
    'old preset parser':'return i>=14;' in s,
    'page3 DECAY':'NATIVE_COUNT+FDEC' in s,
}
for k,v in checks.items():print(('PASS' if v else 'FAIL')+' '+k)
if not all(checks.values()):sys.exit('STATIC CHECK FAILED')
print('STATIC CHECK PASS. Does not verify BF707 realtime cycles or audio hardware.')
