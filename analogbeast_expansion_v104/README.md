# analogBEAST-Field v1.3 experimental – upgrade from v1.2.1 (recipe 103)

**Prerequisite:** successful local v1.2.1 / recipe version 103 with all filter icons.

## New UI pages (old pages 1–3 are retained)

| Page | Blue | Yellow | Grey | Orange TURN |
|---|---|---|---|---|
| 4: SUB / OVERTONES | SUB LEVEL 0–100 | SUB OCT 1 / 2 | OVERTONES 0–100 | HARMONIC 2–5 |
| 5: GLIDE / UNISON | GLIDE TIME 0–127 | GLIDE MODE OFF/ON | UNISON OFF/DUAL/TRIPLE | DETUNE 0–100 |
| 6 normal: MOD MATRIX | MOD1 AMT −63..63 | MOD1 DEST | MOD2 AMT −63..63 | MOD2 DEST |
| 6 SHIFT | MOD1 SRC | LFO RATE 0–127 | MOD2 SRC | LFO SHAPE |

**Navigation:** Orange CLICK = next page; SHIFT+Orange CLICK = previous page.
On page 6, Orange TURN is used for MOD2 DEST; page navigation remains Orange CLICK.

- Mod sources: OFF / LFO / ENV (filter envelope)
- Mod targets: PITCH / CUTOFF / PWM / DETUNE (supersaw only)
- LFO shapes: SINE / TRI / SQUARE
- SUB oscillator: square wave, one or two octaves below OSC1.
- OVERTONES: adjustable upper saw harmonic (2nd–5th).
- UNISON: internal two- or three-layer detune per native OP-1 voice. CPU load may be high with six notes and SUPERSAW.
- GLIDE: cross-note pitch smoothing based on last note on the same instrument slot; **not native FM-1 legato/mono voice-stealing**.
- BRUTE: feedback coefficient/insertion follows FM-1 direction, but **not DSP-identical**: OP-1 native amp/VCA is outside the plugin and the Steiner filter remains a stable approximation.

**Preset compatibility:** Appends new extras after the existing 15 entries; previous 14 and 15 item arrays load with defaults. Does not rewrite existing preset files. When the firmware later saves a sound, it persists the extended array.

**Important:** The Python patch is syntax-checked, but the complete transformed C++ source has **NOT** been Blackfin-built in this environment. No hardware run or CPU-cycle verification. Treat as a candidate, not final firmware. BFIN code generation/linking and hardware tests are required.

## PowerShell in Windows

```powershell
cd C:\Users\daten\open-field
Expand-Archive "$HOME\Downloads\analogBEAST-field-v1.3-PERFORMANCE-PATCH.zip" -DestinationPath . -Force
python .\analogbeast_expansion_v104\upgrade_v104.py
if ($LASTEXITCODE -ne 0) { throw "PATCH FEHLER" }
python .\analogbeast_expansion_v104\smoke_check.py
if ($LASTEXITCODE -ne 0) { throw "SOURCE CHECK FEHLER" }
python -I tools/pack_build.py card --recipe analogbeast_field/recipe.json --out analogbeast_field/analogbeast_field_card.s
if ($LASTEXITCODE -ne 0) { throw "CARD FEHLER" }
python -I tools/pack_build.py build3 --recipe analogbeast_field/recipe.json --profile profiles/op1f-1.7.3.json --out analogbeast-v1.3-performance-test.pack
if ($LASTEXITCODE -ne 0) { throw "BUILD FEHLER" }
python -I tools/pack_build.py check --pack analogbeast-v1.3-performance-test.pack
if ($LASTEXITCODE -ne 0) { throw "CHECK FEHLER" }
```

Backups are generated next to original C++ and recipe filenames, with `.before_performance_v104` suffix. The patch stops if they already exist (no repeat overwrite). Keep the last working v1.2.1 pack for immediate rollback.
