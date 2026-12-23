# ANALOGBEAST FIELD v1.4 · Prüfbericht

**Release v1.4 für OS 1.7.3.** BF707-Cross-Build und Rechnertests bestanden. Am 23.12.2026 meldete der Maintainer nach praktischen Spiel- und Belastungstests des Packs auf seinem OP-1 Field, dass er die frühere Schutzabschaltung nicht mehr reproduzieren konnte. Keine quantitativen Gerätemesswerte oder vollständige Hardware-Testmatrix liegen vor.

## DSP und Messungen

Verglichen wurde der Rendercode aus [experimental-v1.3, dd6cdc1](https://github.com/dzwerg/analogBEAST-field/commit/dd6cdc1de329f50190b910adbcdaa527dc46898a), Rezept 105. Das damals eingecheckte Pack und die separat archivierten v106-Patchskripte sind keine Messgrundlage. Beide Quellen liefen mit GCC 14.2, C++14, `-O2` auf einem Intel Xeon Platinum 8573C unter Debian 13. [tests/host.cpp](tests/host.cpp) misst die Prozess-CPU-Zeit per `clock()` über je 12.000 aufeinanderfolgende Blöcke nach dem Note-on. Pro Fall liefen sieben Paare v1.3/v1.4 ohne Sanitizer im Wechsel. Angegeben ist der Median je Block einschließlich aller beteiligten Stimmen, gerundet auf Nanosekunden.

| Klang | Stimmen | v1.3 in ns | v1.4 in ns | weniger CPU-Zeit |
| --- | ---: | ---: | ---: | ---: |
| Saw, LPF24 | 1 | 2.579 | 1.683 | 34,7 % |
| Saw, LPF24 | 6 | 15.186 | 10.757 | 29,2 % |
| Wobble-Testfall | 1 | 3.844 | 3.511 | 8,7 % |
| Wobble-Testfall | 6 | 23.302 | 21.143 | 9,3 % |
| Ladder-Stresstest | 1 | 5.416 | 5.087 | 6,1 % |
| Ladder-Stresstest | 6 | 33.308 | 30.733 | 7,7 % |

Der [Wobble-Testfall](tests/ab14_wobble_test.json) kombiniert Supersaw, Triple Unison, OSC2 mit Ring und Sync, Fold, Steiner LP, Brute und LFO auf Cutoff. Das konkrete Nutzerpreset lag nicht vor. Der Stresstest wechselt auf Ladder24 und ergänzt maximale Resonanz, Vibrato, Verzerrung, Noise, Sub, Obertöne, negative EG-Intensität und Hüllkurve auf Detune. Die sechs Stimmen spielen gleichzeitig verschiedene Tonhöhen. Host-Zeiten schwanken in der VM, insbesondere bei den komplexen Fällen. Sie enthalten keine Firmware-, USB-, Display-, Mixer- oder FX-Last und erlauben keine Umrechnung in Blackfin-Zyklen.

Die größte laufende Arbeit in v1.3 steckte in einer gemeinsamen Schleife mit Oszillatoren, Matrix, Hüllkurve, Filterzuständen und Sättigungen. Das sind Befunde aus dem Code und dem erzeugten Assembly. Eine Aufschlüsselung der Gerätezyklen pro Teilfunktion liegt nicht vor.

- v1.4 wählt Filtertyp und Unison-Schichtung je Block. Filterdämpfung, Feedback-Faktoren, Fold-Gain und feste Verstimmungen werden vor den jeweiligen Schleifen bestimmt. Hüllkurve, Vibrato, Routing und Filterbewegung behalten ihre Sample-Auflösung.
- OSC2 ohne Signalweg, inaktive Modulationsziele, der dritte Dual-Oszillator und nicht benötigte LFO-Formen entfallen. Bei stummem Rauschen wird der Generator um genau 128 Schritte weitergeschaltet. Bei Phasenmodulation entfällt ein von v1.3 anschließend überschriebener Unison-Mix. Alle Phasen und Filterzustände bleiben für Live-Änderungen erhalten.
- Wie bei [VL-1 Field](https://github.com/dzwerg/VL-1-Field/blob/daa7ddd668f6996dd00360a4b7ed1f26b8c2ff7f/field/DSP-PERFORMANCE.md) erzeugt der Renderer vor der ersten Note Stille und verwendet keine Base-Aufrufe, Allokationen oder Gleitkommaoperationen. Nach Note-off läuft die Stimme weiter, bis der Host die Amp-Release beendet. Die Filterhüllkurve entscheidet nicht über das Abschalten einer Stimme.
- Die Blackfin-Ausgabe von `abfield_render` hat 0 Aufrufstellen gegenüber 10 in v1.3. Der Prolog sichert acht Wörter und reserviert 36 weitere Byte, zusammen 68 Byte. v1.3 reservierte bereits mit `LINK 460` 460 lokale Byte. Die sechs Stimmen belegen weiterhin jeweils 96 Byte. Für die sequenziellen Render-Aufrufe gibt es einen gemeinsamen temporären Puffer.
- Das neu kompilierte Pack wächst von 22.760 auf 32.524 Byte, der Code- und Datenbereich von 17.684 auf 24.304 Byte und der beim Laden genullte Speicher von 1.492 auf 9.216 Byte. Die Deklaration bleibt bei 40.000 Zyklen pro Stimme. Alle [Schutzmechanismen der Base](https://github.com/LaP0573/open-field/blob/f48a45de6170eb35a0a2bc0e57413b5c25065ba5/docs/level-9.md#the-cost-you-declare) bleiben aktiv.

## Funktion und Kompatibilität

| Prüfung | Ergebnis am Rechner |
| --- | --- |
| DSP | 61.320 Blöcke mit je 128 Q1.31-Samples und vollständigem Stimmenzustand stimmen exakt mit v1.3 überein. Zusätzlich Stille vor dem ersten Start und Schutz bei zu kurzem `more`-Block geprüft. |
| Grenzwerte | Zehn Filter, jeweils beide Enden aller Regler. Dazu 10 × 12 × 12 Kombinationen der beiden Modulationsrouten bei maximaler Resonanz, positive und negative Tiefen, Mono- und Sechsstimmenbetrieb, Dual/Triple, Notenwechsel und Release. |
| Randomizer | 10.000 erzeugte Sounds durch Render- und Legacy-Rundlauf. Bereichsgrenzen, Zurücksetzen nach einem simulierten Schreibfehler und Wiederholung bei belegtem Speicher geprüft. Musikalische Beurteilung per Hörtest steht aus. |
| Display und Eingabe | Alle 40 Drehbelegungen einschließlich SHIFT, Seiten und kontextbezogener Hilfe. Popup-Grenze bei 1.500 ms, Uhrüberlauf, Slotwechsel und Zeichenbereich geprüft. |
| 32-Bit-Integration | Generierte Card mit der echten `build_b64_more.cpp` aus open-field unter QEMU i386. 100 Zufallssounds von Slot 1 wechselnd in die anderen sieben Slots über die native JSON-Funktion übertragen und alle 30 Werte am Audioblock verglichen. |
| VL-1 OneKey | Die originale `Melody`-Logik erhält REC, STOP, PLAY, LIFT und DROP. Der Test reicht Gates an den Renderer weiter. Beide Packs ließen sich in beiden Reihenfolgen hinter Base 88 platzieren und ihre Imports auflösen. Firmware und kompletter Sequencer-Betrieb bleiben Gerätetests. |
| WEB | 1.028 Fälle zweimal durch die C++-Kompatibilitätsschicht und den WEB-Codec, einschließlich AIFF-C, WEB v1, Änderungen und Rückimport. Sieben Ausgangsdateien, Testpreset, 18 Arraylängen und 1.002 Grenzwert-/Zufallspatches. Alle 43 Werte geprüft. Die 13 unveränderten WEB-Tests bestanden separat. |
| Speicher und Rechenfehler | Der 64-Bit-Hosttest lief zusätzlich mit AddressSanitizer und UBSan ohne Befund. C++20 definiert die Linksverschiebung negativer Samples im alten Vergleichscode. Das Pack verwendet GNU++11. |

### Speicherformat

Die acht bisherigen Knob-Indizes bleiben gleich. Für 30 zusätzliche Werte sind Reihenfolge, Bereiche und Startwerte im Rezept festgelegt. [open-field more](https://github.com/LaP0573/open-field/blob/f48a45de6170eb35a0a2bc0e57413b5c25065ba5/docs/more-values.md) verwaltet die Slots und liefert die modulierten Werte an den Renderer. Gespeichert werden die eingestellten Werte. `adsr[0..3]` und `adsr[7]` gehören dem Host. Diese fünf Einstellungen werden im WEB-Transport getestet, im Pack weder neu berechnet noch vom Randomizer überschrieben.

WEB liest aktuell nur `abfield_extra` und kopiert unbekannte Felder beim Export mit. Darum gewinnt beim Laden einer Datei ein gültiges Legacy-Array gegenüber eventuell veralteten `op1f_more`-Werten. Fehlt es, gelten die nativen Werte. Beim Neustart haben vom Startwert abweichende native Slotwerte Vorrang. Alte Arrays mit 14 bis 31 Einträgen werden um Vorgabewerte ergänzt. Index 13 bleibt für den momentanen EG Reset reserviert und wird als 0 exportiert. Bei unbekannten Formaten blockiert die Seite Bearbeitungen. Die Engine schreibt keine Bibliotheksdatei direkt und benennt keine Benutzersounds um.

Die Legacy-Kopie wird nach Änderungen und bei Bedarf nach einem Ladevorgang aktualisiert. Eine vorübergehende Ablehnung wird im nächsten Frame erneut versucht. Ein Save während ausstehender Synchronisation kann veraltete Werte enthalten. Bei AIFF-C lässt WEB maximal 1.023 Byte Metadaten zu. Bei sehr großen Zusatzfeldern JSON verwenden. Am Gerät für den Austausch die aktuelle Base einsetzen, da erst neuere Versionen die zusätzlichen Felder auch beim Import über die Festplatte erhalten.

## Reproduktion

Getestet mit Python 3.12, Node 24, GCC 14.2, Wine 10 und dem Windows-x64-Archiv von open-xy mit Blackfin GCC 8.0.0. Die Befehle beginnen im Root von analogBEAST-field. Für die Hosttests muss die Git-Historie bis einschließlich `dd6cdc1` vorliegen.

```sh
git clone https://github.com/LaP0573/open-field ../open-field
git -C ../open-field checkout f48a45de6170eb35a0a2bc0e57413b5c25065ba5
git clone https://github.com/etcetc000/open-xy ../open-field/open-xy
git -C ../open-field/open-xy checkout f10f6bdc397b2766bb02ee68041687fcc478bdd1
```

Auf unterstützten Hosts die Toolchain mit `python3 ../open-field/open-xy/sdk.py toolchain fetch` einrichten. Für den hier geprüften Linux-Weg das im SDK-Profil per SHA-256 festgelegte Windows-Archiv mit Wine verwenden. Das SDK bietet bei diesem Stand keinen Linux-Fetch.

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

Der 32-Bit-Test benötigt Linux mit i386-Unterstützung oder `qemu-i386` im PATH und einen G++ mit `-m32`. Der Build erzeugt die Card neu, kompiliert zweimal in unabhängigen Verzeichnissen und prüft das Pack, die fünf Werksdateien, alle 16 Imports und die Relokation hinter Base 88 gegen den Blackfin-Linker. Beide Builds lieferten dieselben Bytes. Andere Compiler-Hosts können eine andere Instruktionsreihenfolge ergeben.

**SHA-256 von analogbeast.pack**
`c93ad174a0ae01a8659f4c30e7c8f06a15f05c5291a4d3bcc7a15912377650ae`

## Weitere systematische Tests am OP-1 Field

1. Eigene Sounds und Slots sichern, Pack-Hash, OS, Loader, Base und aktive Packs protokollieren. Mit geringer Lautstärke beginnen. Ein neues Preset für jeden Speichertest verwenden.
2. Tatsächliches Wobble-Preset, Testpreset und Ladder-Stresstest mit einer, drei und sechs gehaltenen Noten spielen. Dann siebte Note, schnelle Akkordwechsel und lange Releases. Mono, Poly, internes Dual/Triple und die Spielmodi des OP-1 unterscheiden.
3. Jeweils ohne und mit FX, Tape, USB-Audio und VL-1 OneKey wiederholen. Auf PERFS Gesamtlast und in den Logs Renderzahl, Mittelwert, Spitze, Overruns und Abschaltungen festhalten. Ab Base 76 können acht Blöcke über 90 % in 512 Blöcken oder ein einzelner Render über 120.000 Zyklen eine Abschaltung verursachen. Die 40.000-Zyklen-Deklaration anhand der gemessenen Spitzen prüfen.
4. v1.3-Kopien und Zufallssounds in allen acht Slots ändern, unter neuen Namen speichern, neu laden und nach Neustart vergleichen. T4 auf einen zusätzlichen Wert routen. FIELD → WEB → FIELD über MTP prüfen, einschließlich Amp-ADSR, Lautstärke, FX und LFO. Originale unverändert lassen.
5. Alle Seiten und SHIFT-Ebenen, Hilfetext, Popup-Lesbarkeit und Ablaufzeit prüfen. Bei laufendem OneKey zwischen Slots und T1/Sequencer wechseln, wiederholt LIFT/DROP auslösen und auf hängende Noten hören. Erst nach stabilem Dauerbetrieb ohne Abschaltungen die Hardwaretauglichkeit bewerten.
