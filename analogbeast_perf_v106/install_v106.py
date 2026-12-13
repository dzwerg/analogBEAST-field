#!/usr/bin/env python3
"""Transaction-like installer: accepts v104 or v105, produces v106.
Runs patch scripts on an isolated copy before modifying the real checkout.
"""
from pathlib import Path
import json,shutil,subprocess,tempfile,sys
root=Path.cwd()
source=root/'analogbeast_field/analogbeast_field.cpp'
recipe=root/'analogbeast_field/recipe.json'
if not source.is_file() or not recipe.is_file():sys.exit('ERROR: start inside open-field repository')
ver=json.loads(recipe.read_text(encoding='utf-8')).get('version')
if ver not in (104,105):sys.exit(f'ERROR: requires analogBEAST v104 or v105, found {ver!r}. No changes.')
package=Path(__file__).resolve().parent
stages=([package/'upgrade_v105.py'] if ver==104 else [])+[package/'upgrade_v106.py']
for p in stages:
    if not p.is_file():sys.exit('ERROR: missing '+str(p))
orig_source=source.read_bytes();orig_recipe=recipe.read_bytes()
with tempfile.TemporaryDirectory(prefix='analogbeast_v106_preflight_') as tmp:
    testroot=Path(tmp); testdir=testroot/'analogbeast_field'; testdir.mkdir()
    (testdir/source.name).write_bytes(orig_source)
    (testdir/recipe.name).write_bytes(orig_recipe)
    for p in stages:
        print('PREFLIGHT:',p.name,flush=True)
        result=subprocess.run([sys.executable,str(p)],cwd=testroot)
        if result.returncode:sys.exit('ERROR: preflight failed. Real source untouched.')
    final=json.loads((testdir/recipe.name).read_text(encoding='utf-8'))
    if final.get('version')!=106:sys.exit('ERROR: incomplete preflight')
# Keep a user-facing, unique, pre-install recovery pair.
rollback_source=source.with_name(source.name+'.before_v106_install')
rollback_recipe=recipe.with_name(recipe.name+'.before_v106_install')
if rollback_source.exists() or rollback_recipe.exists():
    sys.exit('ERROR: recovery copy already exists. Refusing overwrite.')
shutil.copy2(source,rollback_source);shutil.copy2(recipe,rollback_recipe)
try:
    for p in stages:
        print('APPLY:',p.name,flush=True)
        result=subprocess.run([sys.executable,str(p)],cwd=root)
        if result.returncode:raise RuntimeError('ERROR: '+p.name+' failed')
    final=json.loads(recipe.read_text(encoding='utf-8'))
    if final.get('version')!=106:raise RuntimeError('Wrong final version')
except Exception:
    source.write_bytes(orig_source)
    recipe.write_bytes(orig_recipe)
    print('ROLLBACK: restored original source and recipe')
    raise
print('INSTALL COMPLETE: v106; previous source and recipe backed up')
