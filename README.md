# ANALOGBEAST FIELD v1.4.0

## 1.4.1 · MOVE Factory v1

Experimental build for Base 89+ only. Base 88 supplied by the SDK does not support op1f_more in factory sounds. Do not install on older bases. The card holds 32 MOVE sounds. File keys must be lowercase. Original case is retained in JSON. The five previous sounds are included separately under Legacy in the release ZIP due to the 32-slot limit. Back up user data before testing. The 1.4.0 instructions below apply to the older build.


A two-oscillator synthesizer for **OP-1 Field OS 1.7.3 with open-field Base 65 or later**. Shape a sound across five pages, try one of five factory patches or generate a new starting point with HELP and the blue encoder.

**[Download analogbeast.pack](https://github.com/dzwerg/analogBEAST-field/releases/download/v1.4.0/analogbeast.pack)** · [Installation and checksum](INSTALL.md) · [Release notes](https://github.com/dzwerg/analogBEAST-field/releases/tag/v1.4.0) · [Changelog](CHANGELOG.md)

**[Play analogBEAST WEB](https://analogbeast-web.pages.dev/)** · [Open BEAST Lessons](https://analogbeast-web.pages.dev/?learn=1) · [Exchange FIELD presets](#exchange-presets-with-web)

Start with one sawtooth and build a sound across 63 free interactive lessons in English, German or Tagalog. Select the graduation cap next to the folder in WEB to switch between the full synth and the course. Your edits stay separate while you switch.

## What's new

Version 140 keeps the original sound, all 10 filter modes and all 43 parameters. In six-voice host benchmarks, the optimized DSP used up to 29.2% less CPU time than v1.3. All 61,320 render blocks in the comparison matched bit for bit.

The maintainer tested this pack on a real OP-1 Field and could no longer reproduce the earlier sound-budget shutdown during practical stress tests. Actual load depends on the patch, voices and other processing. The CPU figures come from a computer. [Test results and limits](TEST-REPORT.md)

## Play and edit

Press **orange** for the next page or **SHIFT + orange** for the previous one. Turn an encoder to see its function and set value for 1.5 seconds. The columns show the values you hear, including LFO movement. **HELP** toggles the guide for the current page.

| Page | Blue | Yellow | Grey | Orange |
| --- | --- | --- | --- | --- |
| 1 Mix | OSC1 Level | OSC2 Level | OSC2 Semi | Noise Level |
| 1 + SHIFT | OSC1 CTRL1 | OSC1 CTRL2 | OSC2 Tune | Fold |
| 2 Filter | Cutoff | Resonance | Key Track | EG Int |
| 2 + SHIFT | Filter Type | OSC1 Wave | OSC2 Mod | OSC2 Wave |
| 3 Drive | Dist | Brute Factor | EG Reset | Fold |
| 3 + SHIFT | Filter Attack | Decay | Sustain | Release |
| 4 Performance | Sub Level | Sub Oct | Overtones | Harmonic |
| 4 + SHIFT | Glide Time | Glide Mode | Unison | Detune |
| 5 Modulation | Mod 1 Amount | Mod 1 Destination | Mod 2 Amount | Mod 2 Destination |
| 5 + SHIFT | Mod 1 Source | LFO Rate | Mod 2 Source | LFO Shape |

- **Mix** — Press blue or yellow to cycle OSC1 or OSC2 waveforms. Press grey to cycle OSC2 mode. Hold SHIFT to reverse direction.
- **Filter** — Press blue to cycle filters or SHIFT + blue to go backwards. Choose LPF24, LPF12, BPF, HPF, MS20, Steiner LP/BP/HP or Ladder 24/12. Brute Factor affects the Steiner modes.
- **Drive** — Press grey to restart the filter envelope. EG Reset is momentary. Orange also adjusts Fold here.
- **Performance and modulation** — Internal unison is independent of the OP-1 play mode. PWM targets Pulse and Detune targets Supersaw. Transport, LIFT and DROP remain available for VL-1 OneKey.

## Generate a sound

Save any edits you want to keep. Open **HELP**, then **press blue**. The musical randomizer replaces the working sound in the current slot. It keeps OSC1 audible, starts cutoff at 45 or higher and limits noise and glide. The OP-1 amp envelope and volume stay as they were. Check the amp page if the result is too short or quiet.

Edit the result freely. To keep it, wait for **WEB SYNC PENDING** to clear and save a new synth preset on the OP-1. Generating a sound never writes it to the library automatically.

## Save and recall presets

The OP-1 stores eight native controls and 30 additional engine values through open-field's `more` API. Amp ADSR and volume account for the other five parameters. Save and reload a named preset using the normal synth workflow. Existing v1.3 sounds still load under the engine name `analogbeast`.

- **WEB SYNC PENDING** — Wait before saving. The compatibility copy is still being updated.
- **UNKNOWN PRESET - READ ONLY** — Back up the original. Editing is disabled for an unrecognized format.
- **EDIT FAILED** — Check the selected slot and the last value you changed.

## Exchange presets with WEB

1. **FIELD → WEB** — Save a named sound after sync finishes. Transfer a copy to your computer via MTP. Import the native FIELD JSON or supported AIFF-C preset in WEB.
2. **WEB → FIELD** — Edit the sound and export a **FIELD preset**. Use a new filename, transfer it back to the device's synth library and recall it on the OP-1. Keep WEB banks for WEB backups.

Use the latest compatible Base for disk imports so extra fields survive. Use JSON if AIFF-C metadata exceeds 1,023 bytes. See [preset compatibility](TEST-REPORT.md#preset-compatibility) for the handling of legacy data.

## Development

For the released binary, use the download above. Developers can run `python3 -I build.py ../open-field` with a configured sibling [open-field SDK](https://github.com/LaP0573/open-field). See [reproduction steps](TEST-REPORT.md#reproduction), the [wobble test preset](tests/ab14_wobble_test.json) and [catalog procedure](CATALOG-SUBMISSION.md). The older patch scripts are historical.

Independent community project by dzwerg, unaffiliated with Teenage Engineering. Source licensed under [GPL-3.0-only](LICENSE). The pack contains no OP-1 firmware. Packs execute native code on the device. Install only from authors you trust.
