#!/usr/bin/env python3
"""analogBEAST v1.2 (102) -> v1.2.1 (103): filter response icon preview.
Run from the root of open-field after v1.2 supersaw patch. Source only,
no DSP or control changes. Stops without writing on mismatched source.
"""
from pathlib import Path
import json, shutil

root=Path.cwd()
src=root/'analogbeast_field'/'analogbeast_field.cpp'
recipe=root/'analogbeast_field'/'recipe.json'
if not (src.is_file() and recipe.is_file()):
    raise SystemExit('ERROR: run in open-field root with analogbeast_field')
s=src.read_text(encoding='utf-8')
r=json.loads(recipe.read_text(encoding='utf-8'))
if r.get('name')!='analogbeast' or r.get('version')!=102:
    raise SystemExit('ERROR: requires analogBEAST v1.2 recipe version 102; no changes made')
for m in ('NFTYPE[10]', 'SUPERSAW', 'BRUTE_FACTOR', 'static_assert(sizeof(Voice)==80'):
    if m not in s:raise SystemExit('ERROR: source missing '+m+'; no changes made')

old='''    if(id==CUT || id==RES || id==NATIVE_COUNT+FTYPE || id==NATIVE_COUNT+KEYTR){
        int type=clamp(extras[slot][FTYPE],0,4);
        if(type==2){ // band pass
            line_ui(c,x+5,y+33,x+26,y+31,col);line_ui(c,x+26,y+31,x+47,y+4,col);
            line_ui(c,x+47,y+4,x+65,y+31,col);line_ui(c,x+65,y+31,x+87,y+33,col);
        }else if(type==3){ // high pass
            line_ui(c,x+5,y+33,x+33,y+33,col);line_ui(c,x+33,y+33,x+61,y+5,col);
            line_ui(c,x+61,y+5,x+87,y+5,col);
        }else{ // low pass: actual slope varies by filter type
            int bend=(type==0?19:type==4?14:25);
            line_ui(c,x+5,y+5,x+36,y+5,col);line_ui(c,x+36,y+5,x+62,y+bend,col);
            line_ui(c,x+62,y+bend,x+87,y+33,col);
        }
        return;
    }'''
new='''    if(id==CUT || id==RES || id==NATIVE_COUNT+FTYPE || id==NATIVE_COUNT+KEYTR){
        // Filter response previews: one distinct icon for each of the ten
        // modes, including the new Steiner LP/BP/HP and Ladder 24/12.
        // A 0..127 cutoff shifts the corner / peak across the x axis;
        // resonance adds a visible peak near cutoff. Draw only (no DSP changes).
        const int type=clamp(extras[slot][FTYPE],0,9);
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
    }'''
if s.count(old)!=1:
    raise SystemExit(f'ERROR: expected one legacy filter icon block; found {s.count(old)}; no changes made')
s=s.replace(old,new,1)
# The preview range must match 10 filter positions, not the old 5.
assert 'clamp(extras[slot][FTYPE],0,9)' in s
assert 'NATIVE_COUNT+BRUTE_FACTOR' in s and 'NATIVE_COUNT+FDEC' in s
assert 'static_assert(sizeof(Voice)==80' in s
backup=src.with_suffix('.cpp.before_filter_icons')
recipe_backup=recipe.with_suffix('.json.before_filter_icons')
if backup.exists() or recipe_backup.exists():
    raise SystemExit('ERROR: backups already present; no changes made')
shutil.copy2(src,backup)
shutil.copy2(recipe,recipe_backup)
r['version']=103
r['about']='analogBEAST-field 1.2.1: ten filter response preview icons; retains v1.2 five-saw SUPERSAW, Steiner/Ladder DSP and Brute Factor.'
src.write_text(s,encoding='utf-8')
recipe.write_text(json.dumps(r,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
print('PATCH OK: v103, preview icons for all ten filters, with cutoff and resonance feedback.')
print('UNCHANGED: SUPERSAW, DSP, BRUTE FACTOR, encoder mappings and voice_bytes=80.')
print('BACKUPS:',backup,recipe_backup)
print('Now regenerate card / build3 / check, then verify icons on OP-1 Field.')
