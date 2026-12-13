# analogBEAST-field 1.2.1 – Filter preview icons

A source-only UI fix **on top of v1.2 (recipe version 102)**.

- Ten filter modes get distinct response curves; cutoff shifts the corner and resonance raises a peak.
- Steiner LP/BP/HP and Ladder24/12 are no longer treated as one legacy lowpass symbol.
- SUPERSAW, BRUTE FACTOR, DSP and encoder routing unchanged.
- Backs up C++ and recipe once. Fails if patch not based on version 102.

In PowerShell from `C:\Users\daten\open-field`:

```powershell
Expand-Archive "$HOME\Downloads\analogBEAST-field-v1.2.1-FILTER-ICONS-PATCH.zip" -DestinationPath . -Force
python .\analogbeast_filter_icons_patch\upgrade_filter_icons.py
if ($LASTEXITCODE -ne 0) { throw 'PATCH FEHLER' }
python -I tools/pack_build.py card --recipe analogbeast_field/recipe.json --out analogbeast_field/analogbeast_field_card.s
if ($LASTEXITCODE -ne 0) { throw 'CARD FEHLER' }
python -I tools/pack_build.py build3 --recipe analogbeast_field/recipe.json --profile profiles/op1f-1.7.3.json --out analogbeast-v1.2.1-filter-icons.pack
if ($LASTEXITCODE -ne 0) { throw 'BUILD FEHLER' }
python -I tools/pack_build.py check --pack analogbeast-v1.2.1-filter-icons.pack
if ($LASTEXITCODE -ne 0) { throw 'CHECK FEHLER' }
```

Notes: tested Python syntax only; Blackfin cross-build and hardware UI not tested here. Dynamic preview is an **illustrative frequency response**, not a scientific measurement of the actual filter transfer curve.
