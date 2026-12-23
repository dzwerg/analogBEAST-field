# ANALOGBEAST FIELD v1.4

Synthesizer für den **OP-1 Field mit OS 1.7.3 und open-field ab Base 65**. Der Build wurde mit Base 88 geprüft. Der Maintainer hat v1.4 am eigenen OP-1 Field einem praktischen Stresstest unterzogen und konnte die frühere Schutzabschaltung „SOUND BUDGET FULL“ nicht mehr reproduzieren. Weitere systematische Gerätetests bleiben dokumentiert.

[Pack herunterladen](analogbeast.pack?raw=true) · [Messwerte, Build und Gerätetest](TEST-REPORT.md) · [Wobble-Testpreset](tests/ab14_wobble_test.json)

Das Pack trägt die Versionsnummer 140 und enthält die fünf bisherigen Werkssounds. Vor dem Update eigene Sounds und Slots sichern. Das Pack lässt sich über den Pack-Bereich des [open-field-Installers](https://lap0573.github.io/open-field/) einspielen. Der Installer benötigt die Datei `analogbeast.pack`. Eine ältere Base als 65 überspringt dieses Pack wegen der benötigten `more`-API.

## Bedienung

**Orange drücken** wechselt zur nächsten Seite, **SHIFT + Orange drücken** zur vorherigen. Beim Drehen zeigt ein Popup Funktion und eingestellten Wert für 1,5 Sekunden. Die vier Spalten zeigen die gehörten Werte einschließlich LFO-Bewegung. **HELP** öffnet und schließt die Hilfe zur aktuellen Seite.

**Zufallssound erzeugen** mit **HELP öffnen → blauen Encoder drücken**. Das ersetzt den aktuellen Bearbeitungsstand im Slot. Vorher ungesicherte Änderungen als eigenes Preset speichern. Der Zufallssound ist sofort editierbar und kann wie jeder andere Synth-Sound unter einem neuen Namen gespeichert werden. Es gibt keinen automatischen Schreibvorgang in die Preset-Bibliothek.

| Seite | Blau | Gelb | Grau | Orange |
| --- | --- | --- | --- | --- |
| 1 Mix | OSC1 Level | OSC2 Level | OSC2 Semi | Noise Level |
| 1 mit SHIFT | OSC1 CTRL1 | OSC1 CTRL2 | OSC2 Tune | Fold |
| 2 Filter | Cutoff | Resonance | Key Track | EG Int |
| 2 mit SHIFT | Filter Type | OSC1 Wave | OSC2 Mod | OSC2 Wave |
| 3 Drive | Dist | Brute Factor | EG Reset | Fold |
| 3 mit SHIFT | Filter Attack | Decay | Sustain | Release |
| 4 Performance | Sub Level | Sub Oct | Overtones | Harmonic |
| 4 mit SHIFT | Glide Time | Glide Mode | Unison | Detune |
| 5 Modulation | Mod 1 Amount | Mod 1 Destination | Mod 2 Amount | Mod 2 Destination |
| 5 mit SHIFT | Mod 1 Source | LFO Rate | Mod 2 Source | LFO Shape |

Auf Seite 1 schalten Druck auf Blau, Gelb und Grau die beiden Wellenformen und den OSC2-Modus um. Auf Seite 2 schaltet Blau die Filter durch. SHIFT kehrt die Richtung beim Drücken um. Auf Seite 3 startet Grau die Filterhüllkurve neu. Der zuvor freie orange Drehregler dieser Seite erreicht jetzt ebenfalls Fold. Die Transporttasten, LIFT und DROP bleiben für VL-1 OneKey frei.

Die zehn Filter sind LPF24, LPF12, BPF, HPF, MS20, Steiner LP/BP/HP und Ladder 24/12. Brute Factor wirkt auf die Steiner-Filter. Die Matrixziele PWM und Detune wirken auf Pulse bzw. Supersaw. Die interne Unison-Schichtung ist vom Spielmodus des OP-1 unabhängig.

## Sounds und WEB

Die 43 Werte umfassen acht native Regler, 30 weitere Engine-Werte und fünf Einstellungen des OP-1 für Amp-ADSR und Lautstärke. EG Reset ist ein Taster. Der Randomizer übernimmt die Verteilung aus [ANALOGBEAST WEB](https://github.com/dzwerg/analogBEAST-WEB/tree/67f6952bd9039fe4752fa7f206e731aac8e0f1da) für die Engine. OSC1 bleibt gut hörbar, Cutoff startet ab 45, Noise und Glide werden reduziert. Danach sind alle Bereiche frei editierbar. Der OP-1 verwaltet die Amp-Werte selbst. Sie bleiben beim Würfeln unverändert, weil die öffentliche Engine-API sie nicht setzen kann. Bei sehr leisem oder kurzem Klang auch die Amp-Seite prüfen.

Für WEB ein natives FIELD-Preset als JSON oder unterstützte AIFF-C-Datei importieren. Aus WEB als FIELD-Preset exportieren. WEB-Bankdateien sind für die Sicherung in WEB bestimmt. Das Gerät behält den Engine-Namen `analogbeast`. v1.3 und WEB verwenden weiter `abfield_extra`. Der [Testbericht](TEST-REPORT.md) erklärt die Priorität bei widersprüchlichen Feldern und die Grenzen beim Import.

**WEB SYNC PENDING** bedeutet, dass die Kompatibilitätskopie noch nicht geschrieben wurde. Vor dem Speichern warten, bis der Hinweis verschwindet. Bei **UNKNOWN PRESET - READ ONLY** die Originaldatei sichern und auf ein unbekanntes Format prüfen. Die Engine bearbeitet dieses Preset nicht. Bei **EDIT FAILED** den Slot und den zuletzt geänderten Wert prüfen.

## Entwicklung

Mit einem separat eingerichteten [open-field](https://github.com/LaP0573/open-field)-SDK im Nachbarordner den Befehl `python3 -I build.py ../open-field` ausführen. Der [Testbericht](TEST-REPORT.md) nennt die exakten Revisionen, Tools und Testbefehle. Die älteren Upgrade-Skripte im Repository sind historische Zwischenstände und werden für v1.4 nicht benötigt.

Unabhängiges Community-Projekt von dzwerg, ohne Verbindung zu Teenage Engineering. Quellcode unter [GPL-3.0-only](LICENSE). open-field und die Blackfin-Toolchain sind separate Build-Abhängigkeiten. Das Pack enthält keine OP-1-Firmware. Packs führen Code auf dem Gerät aus. Nur aus vertrauenswürdigen Quellen installieren.
