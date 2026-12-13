#!/usr/bin/env python3
"""analogBEAST-Field v104 -> v105: merge performance page into page 4 SHIFT.
No DSP or preset-layout changes. Run from open-field repository root.
"""
from pathlib import Path
import json
import re
import sys

root = Path.cwd()
cpp = root / 'analogbeast_field' / 'analogbeast_field.cpp'
recipe = root / 'analogbeast_field' / 'recipe.json'
backup_cpp = cpp.with_name(cpp.name + '.before_ui_v105')
backup_recipe = recipe.with_name(recipe.name + '.before_ui_v105')
if not cpp.is_file() or not recipe.is_file():
    sys.exit('ERROR: open-field root or analogbeast_field source missing')
source = cpp.read_text(encoding='utf-8')
r = json.loads(recipe.read_text(encoding='utf-8'))
if r.get('version') != 104:
    sys.exit(f'ERROR: expected recipe version 104, got {r.get("version")!r}; no changes made')
if backup_cpp.exists() or backup_recipe.exists():
    sys.exit('ERROR: v105 backup already exists; refusing to overwrite or reapply')

s = source

def replace_once(old, new, name):
    global s
    count = s.count(old)
    if count != 1:
        sys.exit(f'ERROR: {name} has {count} matches instead of 1; no changes made')
    s = s.replace(old, new, 1)

replace_once('turns[6][2][4], clicks[6][2][4]',
             'turns[5][2][4], clicks[5][2][4]', 'input arrays')

# Keep the original three pages exactly as they are; change only new pages 4+.
beg = s.find('    if(page==3){', s.find('static int control('))
end = s.find('    static const int adsr[4]=', beg)
if beg < 0 or end < 0 or beg >= end:
    sys.exit('ERROR: expected v104 control dispatch not found')
old_dispatch = s[beg:end]
for needle in ('SUB_LEVEL','SUB_OCT','OVERTONE_LEVEL','OVERTONE_HARM',
               'GLIDE_TIME','GLIDE_MODE','UNISON_MODE','UNISON_DETUNE',
               'MOD1_DEPTH','MOD1_SOURCE','MOD2_DEST','LFO_SHAPE'):
    if needle not in old_dispatch:
        sys.exit(f'ERROR: missing expected v104 controller {needle}')
s = s[:beg] + '''    if(page==3){
        static const int plain[4]={NATIVE_COUNT+SUB_LEVEL,NATIVE_COUNT+SUB_OCT,NATIVE_COUNT+OVERTONE_LEVEL,NATIVE_COUNT+OVERTONE_HARM};
        static const int sh[4]={NATIVE_COUNT+GLIDE_TIME,NATIVE_COUNT+GLIDE_MODE,NATIVE_COUNT+UNISON_MODE,NATIVE_COUNT+UNISON_DETUNE};
        return shifted?sh[knob]:plain[knob];
    }
    if(page==4){
        static const int plain[4]={NATIVE_COUNT+MOD1_DEPTH,NATIVE_COUNT+MOD1_DEST,NATIVE_COUNT+MOD2_DEPTH,NATIVE_COUNT+MOD2_DEST};
        static const int sh[4]={NATIVE_COUNT+MOD1_SOURCE,NATIVE_COUNT+LFO_RATE,NATIVE_COUNT+MOD2_SOURCE,NATIVE_COUNT+LFO_SHAPE};
        return shifted?sh[knob]:plain[knob];
    }
''' + s[end:]

if s.count('for(int page=0;page<6;++page)') != 2:
    sys.exit('ERROR: unexpected v104 event loops')
s = s.replace('for(int page=0;page<6;++page)', 'for(int page=0;page<5;++page)')
replace_once('u32 next=ui_page+(shift?5u:1u);if(next>=6u)next-=6u;',
             'u32 next=ui_page+(shift?4u:1u);if(next>=5u)next-=5u;', 'page navigation')
replace_once('unsigned page=ui_page<6?ui_page:0;',
             'unsigned page=ui_page<5?ui_page:0;', 'display page clamp')

# Existing pages 1-3 are preserved. Page 4 keeps the SUB labels and adopts
# the previous page-5 labels for SHIFT. Old page 6 becomes the new page 5.
for variable in ('ROT', 'SHROT', 'PRESSES'):
    rx = re.compile(r'(static const char\* const '+variable+r')\[6\]\[4\]=(\{\{.*?\}\});', re.S)
    match = rx.search(s)
    if not match:
        sys.exit(f'ERROR: cannot locate v104 {variable} labels')
    initializer = match.group(2)
    rows = re.findall(r'\{[^{}]*\}', initializer)
    if len(rows) != 6:
        sys.exit(f'ERROR: expected six {variable} rows, found {len(rows)}')
    if variable == 'ROT':
        merged = [*rows[:3], rows[3], rows[5]]
    elif variable == 'SHROT':
        # Prior page 5 NORMAL labels become page 4 SHIFT labels.
        # Previous page-5 regular labels become page-4 SHIFT labels.
        merged = [*rows[:3], '{"GLIDE TIME","GLIDE MODE","UNISON","DETUNE"}', rows[5]]
    else:
        merged = [*rows[:3], rows[3], rows[5]]
    replacement = match.group(1) + '[5][4]={' + ','.join(merged) + '};'
    s = s[:match.start()] + replacement + s[match.end():]

# The source has no new click actions on pages 4/5 except orange PAGE.
# Retain clicked() unchanged, including old-page-3 EG RESET.
assert 'if(knob==3)return -2;' in s
assert 'if(page==3){' in s and 'if(page==4){' in s
assert 'for(int page=0;page<5;++page)' in s
assert 'turns[5][2][4], clicks[5][2][4]' in s
assert 'static const char* const SHROT[5][4]' in s
assert '"GLIDE TIME","GLIDE MODE","UNISON","DETUNE"' in s
assert 'NATIVE_COUNT+FDEC' in s

# Write only after all anchors and assertions have passed.
backup_cpp.write_text(source, encoding='utf-8')
backup_recipe.write_text(recipe.read_text(encoding='utf-8'), encoding='utf-8')
cpp.write_text(s, encoding='utf-8')
r['version'] = 105
recipe.write_text(json.dumps(r, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
print('PATCH OK version 105: 5 pages; previous page 5 is SHIFT on page 4; previous page 6 is page 5.')
print('PAGES 1-3 unchanged. PAGE4: SUB/OVERTONES; SHIFT: GLIDE/UNISON. PAGE5: MOD MATRIX.')
print('Orange CLICK remains page navigation. DSP, voice bytes, and preset extras unchanged.')
print('BACKUPS:', backup_cpp, backup_recipe)
