# Reverb and Echo per Instrument, and a Warm, Calm Ballad Guitar – Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Bass, chords, pad and lead each get their own reverb and echo knob in the mixer, and the ballad's guitar is warm, laid down slowly and rings out by itself.

**Architecture:** The knobs are eight new timbre fields, so profiles, undo, tags and reset work as they do for every other sound knob. The engine keeps its one reverb and one echo and only weighs what each instrument sends into them. A style may bring fine values of its own (`fine` in `music.json`), among them another hall; the ballad's new way of playing comes under a new rules number, so saved ballads keep their notes.

**Tech Stack:** C++20 core (`native/core`), JUCE shell (`native/app`), plain JS modules (`native/app/ui`), Playwright against the real app.

**Spec:** [2026-12-31-hall-je-instrument-design.md](../specs/2026-12-31-hall-je-instrument-design.md)

## Global Constraints

- Zweig `feat/instrument-hall`. Nicht pushen, nicht mergen.
- Alle Stile außer der Ballade klingen Sample für Sample wie bei `de2e2a8`, solange kein neuer Knopf bewegt wird.
- Eingefrorene Werte (`native/core/tests/golden`) erst annehmen, wenn `.superpowers/werkzeug/frozen.py` nur die Felder zeigt, die die Aufgabe nennt.
- Gespeicherte Balladen (Regeln 7) behalten Noten, Schlagworte und Amps.
- Auf dem Audio-Thread kein Speicher holen oder freigeben.
- Alle Texte deutsch und englisch. Kommentare im Kern englisch, nur das Warum. Dateien mit LF.
- Tests laufen unsichtbar: nie `BTG_SHOW=1`, nie `start.cmd`. Nie zwei Läufe der Seitentests zugleich.
- NAM-Profile nicht ins Git, ihre Namen nicht ausgeben. Hörpaare mit der NAM-Sammlung und den Klang-Tags rendern.
- Bauen `.superpowers/werkzeug/b.sh`, Kern-Tests `t1.sh`, Seitentests `ui.sh <Datei>`.

## Review Focus

1. **Stilwechsel weg von der Ballade, während ihr Hall noch klingt:** kein Knacken, und der alte Hall taucht später nicht wieder auf. → Task 3
2. **Song oder Profil von früher, ohne die neuen Felder:** klingt unverändert, die Knöpfe stehen auf 50 % (Echo am Bass 0 %). → Task 1
3. **Ballade mit E-Piano, Orgel, Synth oder einer anderen Gitarre:** Tasten spielen wie bei „gezupft“, die neuen Feinwerte treffen nur die Standard-Gitarre. → Task 4
4. **Alle neuen Knöpfe und beide Gesamtknöpfe auf 100 %:** das Echo schaukelt sich nicht auf, der Begrenzer hält, nichts wird unendlich. → Task 1
5. **Eigene Feinwerte des Nutzers für die Gitarre** (Klangprobe): Sie gewinnen gegen die des Stils, und die Klangprobe klingt in jedem Stil gleich. → Task 3

## Festlegungen dieses Plans

**Eine Abweichung vom Entwurf: Das Schlagwort „sanft“ (im Entwurf „weich“) entfällt bei der Ballade.** Es macht die Gitarre in fünf von acht Songs zu dunkel, weil jeder Song seine Helligkeit zusätzlich um bis zu 8 Punkte würfelt. Die Wärme kommt stattdessen aus der Klangregelung der Gitarre selbst. Gemessen an acht Songs, Anteil 2–4 kHz, Ziel −17 bis −31 dB:

| | acht Songs | im Ziel |
|---|---|---|
| mit „sanft“ | fünf davon −31 bis −48 dB | drei von acht |
| Klangregelung (`highDb` −12, `highHz` 2200) | −22,7 bis −30,2 dB | alle acht |

Die Höhen im Anschlag liegen damit bei −21,8 bis −33,6 dB (Vorbilder −19 bis −34). Die Gitarre bleibt im Mittel so laut wie heute, einzelne Songs weichen um −2,5 bis +1,0 dB ab.

**Werte der Ballade** (`music.json`, `styles[ballad].fine`; Schritt und Grenzen wie in `sound.json`):

| Schlüssel | Werte |
|---|---|
| `mix/hall` | `seconds` 4, `decay` 1.7, `tone` 2500 |
| `chords/sample/guitar` | `level` 1.3, `decay` 0, `strum` 0.03, `highDb` −12, `highHz` 2200 |

**Außerdem:**

- **Kurven der Knöpfe:** Hall `lin(v, 0, 1, 16)`, Echo `lin(v, 0, 1, 4)`. Bei 50 % ist der Faktor genau 1, darum ändert sich dort kein Bit.
- **Hall 0 %** nimmt den Hall des Instruments weg, nicht den seiner Echos. Die Echos gehen wie heute mit in den Hall.
- **Der Hall-Anteil folgt Stummtaste, Regler und Pan** des Kanals, das Echo zweigt wie heute vor dem Pan ab.
- **Alter Hall beim Wechsel:** Er bekommt nichts Neues mehr und wird in 50 ms ausgeblendet. Der neue beginnt leer. Der neue Setup hält den alten Faltungshall fest, so gibt ihn nie der Audio-Thread frei.
- **`decay` 0** heißt: keine künstliche Absenkung. Die Untergrenze in `sound.json` sinkt für `chords/sample/guitar` von 0.2 auf 0.
- **Regeln 11** sind die Ballade mit „gelegt“. In diesen Songs gelten 40/20/20/20, bei Regeln 7 weiter 40/30/30.
- **Schlagwort:** Kennung `chordSound.reverberant`, deutsch „hallig“, englisch „reverberant“, Wirkung `chords.reverb` +0.23 (73 %).

## Dateien

| Datei | was |
|---|---|
| `native/core/src/sound_model.{h,cpp}`, `timbre.cpp` | acht Felder, ihre Kurven, „wirkt immer“ |
| `native/core/src/engine.cpp`, `convolver.{h,cpp}` | Anteile, Hall je Stil, Ausblenden des alten |
| `native/core/src/session.cpp`, `data/music.json`, `data/sound.json` | Feinwerte je Stil, Schlagwort, Ballade |
| `native/core/src/band.h`, `band.cpp`, `band_ballad.cpp`, `track.cpp` | „gelegt“, Regeln 11 |
| `native/app/ui/{mixer,timbre-panel,knob-slots}.js`, `app.css`, `i18n/{de,en}.js` | Knöpfe im Mixer, Texte |
| Tests | `test_engine.cpp`, `test_logic.cpp`, `test_band.cpp`, `ExportTests.cpp`, `timbre.spec.js`, `mixer.spec.js`, `tuning.spec.js` |
| `docs/interface.md`, `native/PROTOKOLL.md`, `native/UEBERGABE.md` | Felder, Schlagwort, `mix/hall`, Stand |

---

### Task 1: Anteile an Hall und Echo im Kern

**Files:** `sound_model.{h,cpp}`, `timbre.cpp`, `engine.cpp`, `timbre-panel.js` (eine Zeile); Test `test_engine.cpp`, `test_logic.cpp`, `ExportTests.cpp`

**Interfaces:**
- Produces: Felder `reverb` und `echo` in `BassTimbre`, `ChordsTimbre`, `PadTimbre`, `LeadTimbre` (`double`, 0 bis 1), je als letzte ihrer Gruppe in der Reihenfolge `reverb`, `echo`. Standard 0.5 und 0.5, beim Bass `echo` 0.
- Produces: `struct Sends { double reverb, echo; }; Sends sendsOf(double reverb, double echo);` in `sound_model.h`; `Setup::sends[layerCount]`, für Schlagzeug und Percussion `{ 1, 0 }`.

- [ ] **Schritt 1: Alten Stand sichern.** `btg_core.lib` und `btg_nam.lib` aus `native/build/core/Release` nach `.superpowers/sdd/2026-12-31-hall-je-instrument/old/` kopieren `git diff --stat de2e2a8 -- native` muss dabei leer sein. Daraus bauen: `same/probe-build.bat` das Programm `probe-old.exe` (für die Hörpaare), `perf/mk.sh` die Programme `ref`, `fixed`, `load` und `switch`. Damit für alle vierzehn Stile je 40 s Klang und die Noten von `fixed` ablegen, dazu Last und Dauer des Stilwechsels ins Ledger schreiben. Das ist der **alte Stand** für alle Vergleiche in diesem Plan. (`hoerseite/same.sh` macht dasselbe, zeigt aber noch auf den Stand vor Jazz; seine Pfade anpassen.)

- [ ] **Schritt 2: Tests schreiben** (`test_engine.cpp`, Begrenzer aus, `mix/bus.on` 0, damit alles linear ist)
  - `played(R"({})")` ist gleich `played(<alle acht Felder auf Standard>)`, Bit für Bit.
  - Nur Akkorde hörbar, `nass(r)` = Render mit `chords.reverb` r minus Render mit `master.reverb` 0: `nass(1)` gegen `nass(0.5)` 24.1 dB ± 0.3; `nass(0)` mindestens 60 dB unter `nass(0.5)`.
  - Mit `master.echo` 0.5, `echoAnteil(e)` = Render mit `chords.echo` e minus Render mit `chords.echo` 0: `echoAnteil(1)` gegen `echoAnteil(0.5)` 12.0 dB ± 0.3.
  - Nur Bass hörbar: `bass.echo` 0 ist Bit für Bit der Standard, 0.5 klingt anders.
  - Percussion und Schlagzeug allein klingen Bit für Bit gleich, egal wie die acht Felder stehen.
  - Alle acht Felder, `master.reverb` und `master.echo` auf 1, Begrenzer an, 20 s: jeder Wert endlich, der Spitzenwert höchstens 1.0, und die letzte Sekunde nach dem Songende leiser als die erste danach.

- [ ] **Schritt 3: Tests für Felder und Export**
  - `test_logic.cpp:566`: Reihenfolge der Felder um die acht ergänzen. Dazu: Ein Song mit gespeichertem Klang ohne die Felder ergibt 0.5/0.5 und beim Bass 0.5/0; `usesTimbreField` ist für alle acht bei jeder Stimme wahr.
  - `ExportTests.cpp`, `sound()`: dem Klangtext `"chords":{"reverb":0.8,"echo":0.7},"bass":{"echo":0.4},"pad":{"reverb":0.1}` und `"master":{"echo":0.4}` hinzufügen. Die Erwartung „mehrere Engines geben, was eine gibt“ bleibt.

- [ ] **Schritt 4: Tests scheitern sehen.** `b.sh btg_engine_tests btg_logic_tests btg_export_tests`, dann laufen lassen. Erwartet: Die Pegel- und Feldtests scheitern, weil es die Felder nicht gibt.

- [ ] **Schritt 5: Bauen.**
  - Felder in die vier Structs und in `forEachField`, `reverb` und `echo` in `ALWAYS_ON` (`timbre.cpp`). Die Zahl der Felder in den Kommentaren stimmt danach (49 → 57).
  - `engine.cpp`: `sendsNow[layerCount]` läuft wie `roomSendsNow` über `follow` und wird in `settleSum` gesetzt. Im ersten Durchgang geht `sends.echo · x` in `echoIn` (ersetzt `echoLayer`), und nach dem Pan sammelt `hallExtra` den Wert `(sends.reverb − 1) · x`. In den Hall geht `dry + roomSendNow · drumsSend + masterGainNow · hallExtra`.
  - `timbre-panel.js`: `buildKnobs` überspringt Felder ohne Platz in `slots`, damit die Seite bis Aufgabe 2 ganz bleibt.

- [ ] **Schritt 6: Eingefrorene Werte.** `frozen.py` darf nur die acht neuen Felder zeigen (`completeTimbre`, `resolveTimbre`, `resolveTrackTimbre`, `timbreFields`, `tables`, `session`, gegebenenfalls `factoryProfiles`). Dann annehmen.

- [ ] **Schritt 7: Prüfen.** `t1.sh`, `btg_export_tests` und `ui.sh timbre.spec.js`. Erwartet: alles grün. Vergleich mit dem alten Stand: alle vierzehn Stile Sample für Sample gleich.

- [ ] **Schritt 8: Commit** `feat: every instrument sends its own share into the reverb and the echo`

---

### Task 2: Die Knöpfe im Mixer und das Schlagwort „hallig“

**Files:** `mixer.js`, `timbre-panel.js`, `app.css`, `i18n/de.js`, `i18n/en.js`, `music.json`, `docs/interface.md`; Test `mixer.spec.js`, `timbre.spec.js`, `test_logic.cpp`

**Interfaces:**
- Consumes: die acht Felder aus Aufgabe 1.
- Produces: je Kanal ein Platz `.mix-sends[data-sends="<Schicht>"]` unter dem Pan, bei Schlagzeug und Percussion leer; Regler `#timbre-<Schicht>-reverb` und `#timbre-<Schicht>-echo`.

- [ ] **Schritt 1: Tests schreiben**
  - `mixer.spec.js`: Bass, Akkorde, Pad und Lead haben je zwei Regler mit den Namen „Hall Akkorde“, „Echo Akkorde“ usw.; sie stehen auf 50/50, beim Bass 50/0. Schlagzeug, Percussion und Gesamt haben keine. Alle Stummtasten liegen auf derselben Höhe.
  - `mixer.spec.js`: „Hall Akkorde“ auf 80 ziehen setzt `derived.timbre.chords.reverb` auf 0.8, Rückgängig stellt 0.5 her, „Zurücksetzen“ im Modul Akkorde ebenso.
  - `mixer.spec.js`: bei 1360 px Breite scrollt die Seite nicht waagerecht.
  - `timbre.spec.js`: Werteliste (Zeile 27) und Tab-Reihenfolge (Zeile 305) anpassen. In den Instrument-Modulen steht kein Knopf „Hall“.
  - `test_logic.cpp`: Mit dem Schlagwort `chordSound.reverberant` ist `chords.reverb` 0.73, sonst ändert sich kein Feld.

- [ ] **Schritt 2: Scheitern sehen.** `ui.sh mixer.spec.js`. Erwartet: Die Regler fehlen.

- [ ] **Schritt 3: Bauen.**
  - `mixer.js` legt die Plätze an, `initTimbrePanel` (läuft danach, `app.js:340`) füllt sie mit demselben Knopf-Baustein wie in den Modulen, Größe `s`. Der Name kommt über `aria-label` aus `ui.mixLayerSend`: „{knob} {layer}“.
  - `.mix-sends`: zwei Spalten in den 4.2rem des Kanals, Mindesthöhe wie eine Knopfzelle.
  - Texte (de / en):

| Schlüssel | deutsch | englisch |
|---|---|---|
| `timbre.<Schicht>.reverb` | Hall | Reverb |
| `timbre.<Schicht>.echo` | Echo | Echo |
| `hint.timbre.reverb` | Wie viel von diesem Instrument in den Hall geht. 50 % ist normal. Wie laut der Hall insgesamt ist, stellst du im Gesamtklang ein. | How much of this instrument goes into the reverb. 50 % is normal. Set how loud the reverb is as a whole in the master sound. |
| `hint.timbre.echo` | Wie viel von diesem Instrument ins Echo geht. Du hörst es nur, wenn das Echo im Gesamtklang aufgedreht ist. | How much of this instrument goes into the echo. You only hear it when the echo is turned up in the master sound. |
| `hint.timbre.master.echo` | Ein Echo im Takt des Songs. Wie viel davon jedes Instrument bekommt, stellst du im Mixer ein. | An echo in time with the song. Set how much of it each instrument gets in the mixer. |
| `tag.chordSound.reverberant` | hallig | reverberant |

  - `music.json`: Schlagwort hinter `ringing`, Wirkung `{ "chords.reverb": 0.23 }`.
  - `docs/interface.md`: Felder (Zeile 56) und Schlagworte (Tabelle ab Zeile 317).

- [ ] **Schritt 4: Prüfen.** `ui.sh mixer.spec.js`, danach `ui.sh timbre.spec.js`, `t1.sh`. `frozen.py` zeigt nur das neue Schlagwort. Ein Bildschirmfoto des Mixers in Deutsch und Englisch ansehen: keine abgeschnittenen Namen, Griffbrett und Rad so groß wie vorher.

- [ ] **Schritt 5: Commit** `feat: reverb and echo knobs in the mixer, and the chord sound "reverberant"`

---

### Task 3: Feinwerte je Stil und der eigene Hall der Ballade

**Files:** `convolver.{h,cpp}`, `engine.cpp`, `session.cpp`, `sound.json`, `music.json`, `native/PROTOKOLL.md`; Test `test_engine.cpp`, `test_logic.cpp`

**Interfaces:**
- Produces: `std::vector<std::vector<float>> hallNoise(double seconds, double decay, double toneHz, double sampleRate)` in `convolver.h`. `toneHz` 0: ohne Dämpfung.
- Produces: Feinwert `mix/hall` mit `seconds` (0.5 bis 6), `decay` (0.5 bis 6), `tone` (0 oder 500 bis 20000). Fehlt er, gilt 2, 3, 0. Wie `mix/style` steht er nicht in `tables().TUNABLES`, und `setTunable` nimmt ihn nicht an.
- Produces: `styles[].fine` in `music.json`, ein Objekt `{ "<Schlüssel>": { "<Name>": Zahl } }`.

- [ ] **Schritt 1: Tests schreiben**
  - `test_engine.cpp`: `hallNoise(2, 3, 0, 48000)` ist Bit für Bit `normalizedNoise("reverb", 2, 3, 48000)`. `hallNoise(4, 1.7, 0, …)` beginnt mit demselben Wert (± 1e-6). Mit `tone` 2500 liegt der Anteil über 5 kHz mindestens 12 dB tiefer als ohne.
  - `test_engine.cpp`, Wechsel beim Spielen: nur Akkorde, `chords.reverb` 1, `mix/hall` der Ballade; nach 3 s kommt eine Abstimmung ohne `mix/hall`. Der größte Sprung von Sample zu Sample in den 100 ms um den Wechsel ist höchstens 1.5-mal der größte in der Sekunde davor. Danach zurück zur Ballade mit stummen Akkorden: Vom Hall davor ist nichts zu hören (unter −90 dB).
  - `test_engine.cpp`: `chords/sample/guitar.decay` 0 klingt länger als 3 (Pegel 2 s nach dem Anschlag mindestens 15 dB höher).
  - `test_logic.cpp` bei 7561: Jeder Wert in `fine` jedes Stils gehört zu einem Feinwert aus `sound.json` oder zu `mix/hall`, liegt in dessen Grenzen und auf seinem Schritt. `tuning()` enthält ihn, nach dem Wechsel zu einem anderen Stil nicht mehr.
  - `test_logic.cpp` bei 3147: Setzt der Nutzer `chords/sample/guitar.level` auf 2, enthält `tuning()` 2 und weiter `decay` 0. `probe(…)` enthält in der Ballade weder `mix/hall` noch die Werte des Stils, wohl aber die des Nutzers.

- [ ] **Schritt 2: Scheitern sehen.** `b.sh btg_engine_tests btg_logic_tests`. Erwartet: `hallNoise` fehlt, die übrigen Prüfungen scheitern.

- [ ] **Schritt 3: Bauen.**
  - `hallNoise`: Rauschen wie `normalizedNoise("reverb", …)`, aber mit dem Lautstärkefaktor des heutigen Halls (2 s, 3). Danach zwei einpolige Tiefpässe bei `toneHz`. So bleibt der Hall für die anderen Instrumente so laut wie heute (gemessen −24,4 gegen −25 dB).
  - `makeSetup`: neuer Hall nur, wenn sich einer der drei Werte ändert, nach dem Vorbild von `roomSize`. Der alte kommt als `reverbBefore` in den Setup.
  - Audio-Thread: Beim Übernehmen eines Setups mit anderem `reverb` läuft `reverbBefore` 50 ms mit leerem Eingang weiter und wird linear ausgeblendet. `clearSends` bricht das ab.
  - `session.cpp`: `fineOf(s)` liefert `styles[].fine` oder ein leeres Objekt, geht in `pushedKey` ein und wird in `tuningOf` vor den Werten des Nutzers je Name eingetragen. `probe` lässt `fineOf` und `mix/style` weg.
  - `sound.json`: Untergrenze von `chords/sample/guitar.decay` auf 0. `music.json`: `fine` der Ballade mit den Werten aus den Festlegungen.
  - `PROTOKOLL.md` bei `mix/style` (Zeile 152): `mix/hall` und `fine` je ein Satz.

- [ ] **Schritt 4: Prüfen.** `t1.sh` mit `btg_switch_tests` (kein Speicherholen auf dem Audio-Thread). `frozen.py` zeigt nur die Untergrenze und die Feinwerte der Ballade. Vergleich mit dem alten Stand: dreizehn Stile Sample für Sample gleich, nur die Ballade anders, ihre Noten gleich.

- [ ] **Schritt 5: Commit** `feat: a style brings fine values of its own, and the ballad a long, warm hall`

---

### Task 4: Die Ballade spielt „gelegt“

**Files:** `band.h`, `band.cpp`, `band_ballad.cpp`, `track.cpp`, `music.json`; Test `test_band.cpp`, `test_logic.cpp`, `tuning.spec.js`

**Interfaces:**
- Consumes: Schlagwort `reverberant` (Aufgabe 2), `fine` der Ballade (Aufgabe 3).
- Produces: `BandWay::laid`, im `enum` direkt vor `plucked`; `BandBar::ballad()` reicht von `laid` bis `grand`. Regeln 11 = Ballade mit „gelegt“.

- [ ] **Schritt 1: Alte Balladen festhalten.** In `test_band.cpp` eine Prüfsumme (`fnv.h`) über die Events von 40 Songs mit `band` 7 (Varianten 1 bis 40, Gitarre) eintragen, gerechnet mit dem heutigen Code. Der Test ist sofort grün und muss es bleiben.

- [ ] **Schritt 2: Tests schreiben**
  - `songOf("ballad", …)` bekommt `band` 11. `BALLAD_WAYS` ist `{ laid 0.4, plucked 0.2, strummed 0.2, grand 0.2 }`, Toleranz wie bisher 0.07 auf 400 Varianten.
  - Ein Takt „gelegt“ ohne Akkordwechsel hat genau diese Töne (`{Schritt, Ton}`, Ton 0 ist der tiefste):

```cpp
const std::vector<std::pair<int, int>> LAID { { 0, 0 }, { 2, 1 }, { 3, 2 }, { 3, 3 }, { 5, 1 }, { 6, 2 }, { 7, 3 } };
const std::vector<std::pair<int, int>> LAID_FOURTH { { 0, 0 }, { 2, 1 }, { 3, 2 }, { 3, 3 }, { 6, 1 }, { 7, 2 }, { 12, 3 }, { 14, 2 } }; // the 4th, 8th … bar of a part
```

  - Mit Wechsel auf Schritt `c`: die Töne vor `c` wie oben, dann `{c, 0}, {c+1, 1}, {c+2, 2}, {c+3, 3}`, soweit sie in den Takt passen.
  - Strophe und Refrain haben dieselben Töne. Steht ein Songteil auf „anschlagen“ (`attack` `strum`), werden dort ganze Akkorde geschlagen.
  - Mit E-Piano, Orgel und Synth kommt `laid` nicht vor. Dieselbe Variante hat dann `plucked` und dieselben Trommeln und Bässe wie mit Gitarre.
  - `band` 7 ergibt nie `laid`. Die Schleife „no other number has its plan“ nimmt 7 aus und 9 und 10 dazu.
  - `test_logic.cpp:2280`: 11 wird angenommen, 12 abgelehnt. Neue Songs der Ballade haben `band` 11. Ein Profil mit `band` 7 behält 7.
  - `tuning.spec.js:620`: Schlagworte der Ballade `chordSound.ringing` und `chordSound.reverberant` statt `chordSound.chorused`.

- [ ] **Schritt 3: Scheitern sehen.** `b.sh btg_band_tests btg_logic_tests`. Erwartet: `laid` fehlt, `band` 11 wird abgelehnt.

- [ ] **Schritt 4: Bauen.** In `planBallad` wählt `track.band` die Gewichte. Ohne Gitarre auf den Akkorden wird `laid` nach dem Ziehen zu `plucked`, so bleiben alle übrigen Würfe gleich. `wayName` braucht keinen Eintrag. `music.json`: `band` 11, `chordSound` `["ringing", "reverberant"]`.

- [ ] **Schritt 5: Lautstärke.** `.superpowers/pegel` löschen, `pegel.py` laufen lassen. Die Ballade muss zwischen −14 und −15.6 LUFS liegen, sonst `level` in Schritten von 0.5 anpassen.

- [ ] **Schritt 6: Klang messen** (`.superpowers/ballade-2026-12-31/bright.py` und `feel.py`, Varianten 3, 11, 24, 48, 5, 17, 30, 60, mit der NAM-Sammlung)
  - Anteil 2–4 kHz der Gitarre: alle acht zwischen −17 und −31 dB.
  - Gelegter Akkord bei 60 bpm, Gitarre allein: Taktende höchstens 16 dB unter der lautesten Stelle im Takt.

- [ ] **Schritt 7: Prüfen.** `t1.sh`, `ui.sh tuning.spec.js`. `frozen.py` zeigt nur Regeln, Schlagworte und Noten der Ballade. Prüfsumme aus Schritt 1 unverändert.

- [ ] **Schritt 8: Commit** `feat: the ballad's guitar lays its chords down and lets them ring`

---

### Task 5: Gesamtprüfung, Hörpaare, Übergabe

**Files:** `native/UEBERGABE.md`, Entwurf (Stand), `.superpowers/werkzeug/messungen/ballade-2026-12-31.md`

- [ ] **Schritt 1: Alles testen.** `all.sh <Ordner>`: Kern, App und Seiten (in zwei Hälften nacheinander). Erwartet: alles grün.
- [ ] **Schritt 2: Vergleich.** Mit dem alten Stand: dreizehn Stile Sample für Sample gleich, ihre Noten ebenso.
- [ ] **Schritt 3: Geschwindigkeit.** `load` und `switch` gegen die Zahlen aus Aufgabe 1. Erwartet: Last höchstens 0,5 Prozentpunkte höher, Stilwechsel im Rahmen der Streuung. Dauert der Wechsel zur Ballade messbar länger, wird das fertige Rauschen je Hall aufgehoben und nur der Zustand neu angelegt.
- [ ] **Schritt 4: Hörpaare.** Vier Balladen (je eine gelegt, gezupft, geschlagen, groß) vorher und nachher, gleich laut, dazu ein Song eines anderen Stils mit „Hall Akkorde“ auf 50 und 90 %. Vor dem Verschicken Pegel, Lage und Höhen jeder Spur messen. Eine Seite, die mit einem Doppelklick aufgeht.
- [ ] **Schritt 5: Übergabe** schreiben: was neu ist, die Regel für Balladen von früher, was offen ist (Hörurteil).
- [ ] **Schritt 6: Commit** `docs: reverb per instrument and the calm ballad, state and measurements`
- [ ] **Schritt 7: Durchsicht** des ganzen Zweigs durch einen frischen Prüfer, dann die Meldung mit den Hörpaaren.
