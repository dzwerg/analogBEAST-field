# ANALOGBEAST FIELD v1.4.0 · Test report

The BF707 cross-build and host tests passed. On 23 December 2026 the maintainer reported that playing and stress-testing the pack on a real OP-1 Field no longer reproduced the earlier sound-budget shutdown. No quantitative on-device CPU measurements or exhaustive hardware matrix are available. Heavy patches and other processing can still exhaust the budget.

**Tested pack** · version 140 · OS 1.7.3 · Base 65+ · built against Base 88 · 32,524 bytes

**SHA-256** `c93ad174a0ae01a8659f4c30e7c8f06a15f05c5291a4d3bcc7a15912377650ae`

## DSP measurements on the host

The reference was the renderer in [experimental-v1.3 at dd6cdc1](https://github.com/dzwerg/analogBEAST-field/commit/dd6cdc1de329f50190b910adbcdaa527dc46898a), recipe 105. The old checked-in binary and archived v106 patch scripts were excluded. Both sources ran on an Intel Xeon Platinum 8573C under Debian 13 with GCC 14.2, C++14 and `-O2`. [The host harness](tests/host.cpp) measured process CPU time with `clock()` over 12,000 consecutive blocks after note-on. Seven paired runs alternated versions without sanitizers. Values are median nanoseconds per block across the active voices, rounded to the nearest nanosecond.

| Patch | Voices | v1.3 (ns) | v1.4.0 (ns) | CPU time saved |
| --- | ---: | ---: | ---: | ---: |
| Saw, LPF24 | 1 | 2,579 | 1,683 | 34.7% |
| Saw, LPF24 | 6 | 15,186 | 10,757 | 29.2% |
| Wobble | 1 | 3,844 | 3,511 | 8.7% |
| Wobble | 6 | 23,302 | 21,143 | 9.3% |
| Ladder stress | 1 | 5,416 | 5,087 | 6.1% |
| Ladder stress | 6 | 33,308 | 30,733 | 7.7% |

The [wobble test patch](tests/ab14_wobble_test.json) combines Supersaw, Triple Unison, OSC2 ring and sync, Fold, Steiner LP, Brute and LFO modulation of cutoff. The original user's patch was unavailable. The stress case switches to Ladder24 and adds maximum resonance, vibrato, distortion, noise, sub, overtones, negative EG intensity and envelope modulation of detune. Six voices play different pitches. VM timings vary, particularly for complex patches. They exclude firmware, USB, display, mixer and effects work and cannot predict Blackfin cycles.

## Renderer and pack

- Source and assembly inspection identified a shared oscillator, matrix, envelope, filter and saturation loop as the main work in v1.3. There is no per-function cycle profile on hardware.
- The renderer selects filter and unison modes once per block. It precomputes damping, feedback factors, fold gain and fixed detuning. Envelopes, vibrato, routing and filter movement retain sample resolution.
- Inactive paths are skipped, including unused OSC2, modulation targets, the third oscillator in Dual mode, unused LFO shapes and a redundant unison mix in phase modulation. Silent noise advances by 128 steps. Phase and filter history survive live edits.
- As in [VL-1 Field](https://github.com/dzwerg/VL-1-Field/blob/daa7ddd668f6996dd00360a4b7ed1f26b8c2ff7f/field/DSP-PERFORMANCE.md), rendering is silent before the first note and uses no Base calls, allocations or floating point. After note-off, the host amp release determines voice lifetime.
- Blackfin output for `abfield_render` has zero call sites, down from ten. Its prologue saves eight words and reserves 36 additional bytes, 68 bytes total. The v1.3 prologue reserved 460 local bytes. Six voices still use 96 bytes each, with one shared scratch buffer for sequential renders.
- The rebuilt pack grew from 22,760 to 32,524 bytes, code and data from 17,684 to 24,304 bytes, and zero-filled memory from 1,492 to 9,216 bytes. The declaration remains 40,000 cycles per voice. All [Base protections](https://github.com/LaP0573/open-field/blob/f48a45de6170eb35a0a2bc0e57413b5c25065ba5/docs/level-9.md#the-cost-you-declare) remain active.

## Host results

| Check | Coverage and result |
| --- | --- |
| DSP equivalence | 61,320 blocks of 128 Q1.31 samples and complete voice state matched v1.3 exactly. Also checked initial silence and handling of a short `more` block. |
| Boundaries | Both ends of every control across ten filters, 10 × 12 × 12 routing combinations at maximum resonance, positive and negative depths, one and six voices, Dual/Triple, note changes and release. |
| Randomizer | 10,000 sounds rendered and round-tripped through the legacy format. Checked ranges, rollback after a simulated write failure and retry on busy storage. Formal listening assessment remains open. |
| Display and input | All 40 rotary assignments including SHIFT, page navigation, contextual help, popup timeout at 1,500 ms, timer wrap, slot changes and drawing bounds. |
| 32-bit integration | Under QEMU i386 the generated card used open-field's actual `build_b64_more.cpp`. Native JSON transferred 100 random sounds from slot 1 to the other seven in rotation. All 30 extended values matched at the audio block. |
| VL-1 OneKey | The original Melody logic received REC, STOP, PLAY, LIFT and DROP. Gates reached the renderer. Both pack orders relocated after Base 88 with resolved imports. Full firmware and sequencer interaction require device testing. |
| WEB | 1,028 cases twice through the C++ compatibility layer and WEB codec, covering AIFF-C, WEB v1, edits and reimport. Seven source files, one test patch, 18 array lengths and 1,002 boundary/random patches. All 43 values checked. All 13 unchanged WEB tests passed separately. |
| Memory and arithmetic | The 64-bit host run also passed AddressSanitizer and UBSan. C++20 defines the negative-sample left shifts used by the reference code. The pack uses GNU++11. |

## Preset compatibility

The eight knob indices are unchanged. The recipe defines the order, limits and defaults of 30 extra parameters. [open-field more](https://github.com/LaP0573/open-field/blob/f48a45de6170eb35a0a2bc0e57413b5c25065ba5/docs/more-values.md) stores the set values in slots and sends modulated values to the renderer. The host owns `adsr[0..3]` and `adsr[7]`. WEB transport tests cover those five settings. The randomizer leaves them unchanged.

The tested WEB codec reads `abfield_extra` and copies unknown fields on export. When loading a file, a valid legacy array therefore takes precedence over potentially stale `op1f_more`. Without it the native values apply. On restart, non-default native slot values take priority. Legacy arrays of 14–31 entries receive defaults for missing values. Index 13 remains reserved for momentary EG Reset and exports as zero. Unknown formats block editing. The engine never directly writes library files or renames sounds.

Edits and loads refresh the compatibility copy as needed. A rejected write retries on the next frame. Saving during **WEB SYNC PENDING** can capture stale values. WEB accepts up to 1,023 bytes of AIFF-C metadata. Use JSON for larger fields and a current Base to preserve extended data on disk import.

## Reproduction

The original test environment used Python 3.12, Node 24, GCC 14.2, Wine 10 and the open-xy Windows x64 distribution with Blackfin GCC 8.0.0. Start at the FIELD repository root with history through `dd6cdc1`. The WEB checkout requires repository access.

```sh
git clone https://github.com/LaP0573/open-field ../open-field
git -C ../open-field checkout f48a45de6170eb35a0a2bc0e57413b5c25065ba5
git clone https://github.com/etcetc000/open-xy ../open-field/open-xy
git -C ../open-field/open-xy checkout f10f6bdc397b2766bb02ee68041687fcc478bdd1
```

On supported hosts, set up the toolchain with `python3 ../open-field/open-xy/sdk.py toolchain fetch`. The tested Linux setup used the SDK-pinned Windows archive with Wine because that SDK revision lacks Linux fetch support.

```sh
curl -fL https://github.com/etcetc000/open-xy/releases/download/toolchain-1/open-xy-toolchain-windows-x86_64.zip -o ../bfin.zip
echo '6be9516300c6b43c6cb33d01cbcb867ce38e185be0c70a56b7613cdffbb6d9e8  ../bfin.zip' | sha256sum -c - && unzip -q ../bfin.zip -d ..
export BFIN_ROOT="$(cd ../open-xy-toolchain-windows-x86_64 && pwd)"
export WINEDEBUG=-all
bin=../open-field/open-xy/local/toolchain/bin
mkdir -p "$bin"
for tool in g++ as ld objcopy objdump
do
  printf '%s\n' '#!/bin/sh' 'exec wine "$BFIN_ROOT/bin/$(basename "$0").exe" "$@"' > "$bin/bfin-elf-$tool"
  chmod +x "$bin/bfin-elf-$tool"
done
```

```sh
python3 -I build.py ../open-field
git clone https://github.com/dzwerg/analogBEAST-WEB ../analogBEAST-WEB
git -C ../analogBEAST-WEB checkout 67f6952bd9039fe4752fa7f206e731aac8e0f1da
git clone https://github.com/dzwerg/VL-1-Field ../VL-1-Field
git -C ../VL-1-Field checkout daa7ddd668f6996dd00360a4b7ed1f26b8c2ff7f
python3 -I tests/run.py ../open-field ../analogBEAST-WEB ../VL-1-Field --bench
(cd ../analogBEAST-WEB && node --test test/field.test.js test/engine.test.js)
```

The 32-bit check needs Linux with i386 support or `qemu-i386` on PATH and G++ with `-m32`. The build regenerates the card and compiles twice in independent directories. It checks the pack, five factory files, all 16 imports and relocation after Base 88 against the Blackfin linker. Both builds produced identical bytes. Other compiler hosts may change instruction order.

## Further device checks

These are follow-up tests beyond the maintainer's practical stress test.

1. Back up sounds and slots. Record the digest, OS, loader, Base and active packs. Start at low volume and save to new names.
2. Try the original wobble sound, reference patch and Ladder stress case with one, three and six notes. Add a seventh note, fast chord changes and long releases. Distinguish mono, poly, internal Dual/Triple and OP-1 play modes.
3. Repeat with and without FX, tape, USB audio and VL-1 OneKey. Record PERFS load, render counts, mean, peak, overruns and shutdowns. From Base 76, eight blocks above 90% in 512 blocks or a single render above 120,000 cycles can trigger protection. Compare peaks with the 40,000-cycle declaration.
4. Edit copies of v1.3 and random sounds in all eight slots. Compare recall after saving and restarting. Route T4 to an extended parameter. Test FIELD → WEB → FIELD via MTP including amp ADSR, volume, FX and LFO.
5. Check every page and SHIFT layer, help, popup readability and timeout. With OneKey running, switch slots and T1/sequencer views, repeat LIFT/DROP and listen for stuck notes.
