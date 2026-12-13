# analogBEAST-field 1.2 SUPERSAW patch

**Requires existing v1.1 Steiner/Ladder/Brute source (recipe version 101).** Do not apply to the old v1.0 repo source (version 100).

Adds OSC1 fifth wave `SUPERSAW`, built from five saw oscillators. OSC1 CTRL1 sets their symmetric detune from unison to approximately +/-2.44%. Existing 4 OSC1 waveforms remain unchanged; OSC2 is unchanged. The ten filters, Steiner BRUTE FACTOR, SHIFT+Yellow Decay, native parameter indices and preset format remain unchanged. Voice state expands 64 -> 80 bytes; recipe version 102.

## Windows PowerShell, from the Open-Field checkout

```powershell
cd C:\Users\daten\open-field
Expand-Archive "$HOME\Downloads\analogBEAST-field-v1.2-SUPERSAW-PATCH.zip" -DestinationPath . -Force
python .\analogbeast_supersaw_patch\upgrade_supersaw.py
if ($LASTEXITCODE -ne 0) { throw 'PATCH FEHLER' }
python -I tools/pack_build.py card --recipe analogbeast_field/recipe.json --out analogbeast_field/analogbeast_field_card.s
if ($LASTEXITCODE -ne 0) { throw 'CARD FEHLER' }
python -I tools/pack_build.py build3 --recipe analogbeast_field/recipe.json --profile profiles/op1f-1.7.3.json --out analogbeast-v1.2-supersaw.pack
if ($LASTEXITCODE -ne 0) { throw 'BUILD FEHLER' }
$r = python -I tools/pack_build.py check --pack analogbeast-v1.2-supersaw.pack
if ($LASTEXITCODE -ne 0) { throw 'CHECK FEHLER' }
$r
```

This patch was Python-syntax-checked, but the Blackfin cross-compile and hardware runtime test must run on your Windows system. Verify that `check` returns name `analogbeast` and version `102`. Check supersaw while playing a six-note chord, sustain, oscillator wave toggles, all ten filters, and your old presets. Filter/DSP cycle budget is still declared 40000 cycles/voice; only the hardware can confirm worst-case performance.
