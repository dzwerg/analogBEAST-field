# analogBEAST-Field v1.3.2 / v106 — conservative DSP optimization

Applies to installed **v104 or v105** in `C:\Users\daten\open-field`.
Version 104 is automatically advanced to v105 (five pages) first, then to v106.
The installer performs the complete patch on an isolated temporary copy before
modifying the actual source tree. It makes rollback files and stops on mismatches.

## What changes

1. No `sine()` / triangle / square LFO evaluation if neither modulation slot needs an LFO.
2. In DUAL Unison the unused third oscillator no longer produces samples.
3. Supersaw detune rate is computed per block when DETUNE is not an active modulation target.
4. If all five Supersaw phases are identical and detune is zero, a single saw evaluation suffices.
5. Skip needless filter coefficient recomputation when cutoff modulation has no actual effect.

## What deliberately does not change

- Six OP-1 voices, 96-byte voice state, all ten filters, full Supersaw sound at nonzero detune.
- Five menu pages; pages 1–3 unchanged, page 4 SHIFT is performance, page 5 is modulation.
- Native controls, extra JSON preset layout, FM-1-inspired feedback and all stored values.
- **No guessed display frame-skipping.** Canvas persistence is not verified: skipping repaint
  could create blank/old screens. `queue[94]: already pushing` is not yet proven to be DSP-caused.

## PowerShell — paste as ONE block

```powershell
cd C:\Users\daten\open-field
Expand-Archive "$HOME\Downloads\analogBEAST-field-v1.3.2-PERFORMANCE-FIX-v106.zip" -DestinationPath . -Force
python .\analogbeast_perf_v106\install_v106.py
if ($LASTEXITCODE -ne 0) { throw 'PATCH FEHLER' }
python .\analogbeast_perf_v106\check_v106.py
if ($LASTEXITCODE -ne 0) { throw 'SOURCE CHECK FEHLER' }
python -I tools/pack_build.py card --recipe analogbeast_field/recipe.json --out analogbeast_field/analogbeast_field_card.s
if ($LASTEXITCODE -ne 0) { throw 'CARD FEHLER' }
python -I tools/pack_build.py build3 --recipe analogbeast_field/recipe.json --profile profiles/op1f-1.7.3.json --out analogbeast-v1.3.2-performance-v106.pack
if ($LASTEXITCODE -ne 0) { throw 'BUILD FEHLER' }
$r = python -I tools/pack_build.py check --pack analogbeast-v1.3.2-performance-v106.pack
if ($LASTEXITCODE -ne 0) { throw 'CHECK FEHLER' }
$r
if ($r | Select-String '___(u?divsi3|u?modsi3)') { throw 'RUNTIME SYMBOLE OFFEN' }
```

## Validation

First test **one voice**, then 2, then 4 voices using your photographed configuration.
Use the same MIDI sequence and repeat while turning NOISE from 0 to 100. If the OP-1
crashes or goes silent again, retain v103 as a recovery build and send the crash photo.
A build or `pack check` cannot measure the 40,000-cycle-per-voice budget.

**Status:** Python scripts syntax-checked and mock installation tests executed.
No BF707 compiler or OP-1 Field hardware is available in this environment.
