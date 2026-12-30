# Own Songs: Chords, Tuning, Volume, Repeating – Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** On the own songs' page every bar can be set to what is really played, the tuning is shown, the song has its own volume, and a round or a part repeats with one click.

**Architecture:** The rules stay in the core: `btg::Corrections` learns half bars, "no chord" and "as detected" inside the texts it already stores, and says per bar what the chord window needs. The page gets a small window of native radio groups and draws. The shell gets one new message (the volume).

**Tech Stack:** C++20 core (`native/core`), JUCE 8 shell (`native/app`), plain JS modules (`native/app/ui`), Playwright against the real app.

**Spec:** [2026-12-30-eigene-songs-design.md](../specs/2026-12-30-eigene-songs-design.md)

## Global Constraints

- Zweig `feat/own-songs`. Nicht pushen, nicht mergen.
- `native/core/tests/golden` bleibt unverändert. Nach jeder Aufgabe ist `git status --short native/core/tests/golden` leer; nie `--accept`.
- Der Text von `Corrections::view()` ändert sich für heutige Korrekturen um kein Byte. Neues kommt über `Corrections::chords()`. `barChords` bleibt darin.
- `tracks.json` bleibt Version 1. Jede Korrektur ist ein Text, keine Liste und kein Objekt: Eine ältere App verwirft sonst den ganzen Song.
- Nichts ändert sich an Erkennung, Mustern, Generator und dessen Klang.
- Griffbrett, Rad und Spur werden nicht kleiner. Waagerecht scrollt nur die Spur.
- Tests laufen unsichtbar: nie `BTG_SHOW=1`, nie `start.cmd`.
- Alle Texte deutsch und englisch in `track-text.js`. Kommentare englisch, nur das Warum.
- Bauen `.superpowers/werkzeug/b.sh`, Kern-Tests `t1.sh`, Seitentests `npx playwright test -c native/tests/ui --workers=4 <Dateien>`.

## Review Focus

1. **Ungleiche Takte** (Auftakt mit einem Schlag, ein verschluckter Schlag, der letzte Takt): keine Hälften, aber ein ganzer Akkord geht. → Task 1
2. **Zweimal schnell „setzen“,** bevor die erste Antwort da ist: beide gelten, jede in ihrem Takt. → Task 3
3. **Das Fenster steht offen, und ein anderer Song lädt oder die Sprache wechselt:** Es schließt und trägt nichts in den falschen Song ein. → Task 3
4. **Song ohne Muster, ohne Akkorde oder noch ohne Antwort:** Akkordtaste und „Wiederholen“ sind gesperrt, nichts wirft. → Task 3 und 6
5. **Die Stelle liegt vor dem ersten Schlag oder am Ende des Songs:** Akkordtaste, F2 und „Wiederholen“ nehmen den ersten oder letzten Takt. → Task 3 und 6

## Festlegungen dieses Plans

**Schreibweise einer Korrektur.** Ein Takt hat ein Stück oder zwei, durch ein Leerzeichen getrennt; zwei sind die 1. und die 2. Hälfte.

| Stück | heißt |
|---|---|
| `Dbmaj7` | dieser Akkord |
| `N.C.` | kein Akkord |
| `=` | wie erkannt, auch über einer älteren Korrektur (`earlier`) |
| `.` | hier nichts eingetragen; nur neben einem anderen Stück |

`". E"` heißt also: nur die 2. Hälfte ist gesetzt. So bleibt die andere wirklich, wie sie war, und bekommt keinen Strich. Drei Stücke und mehr (nur in alten Dateien denkbar) sind wie bisher ein einziger Text; setzt man dort eine Hälfte, wird die andere `.`.

**Außerdem:**

- **„wie erkannt“ gilt für die gewählte Hälfte,** wenn eine gewählt ist. Sonst nähme es die andere mit weg. Es ist gesperrt, wo nichts von Hand gesetzt ist.
- **Halbierbar ist ein Takt mit gerader Zahl eigener Schläge ab vier.** Ein kurzer Takt mitten im 4/4-Song ist es also nicht.
- **Der Strich in der Spur** liegt an der Unterkante des Akkordfelds und reicht so weit wie das von Hand Gesetzte. Zwei gleiche Akkorde nebeneinander sind in der Spur ein Feld; ein Strich nur unter dem Namen stünde dort am falschen Takt.
- **Die Regel für die anderen Durchgänge** steht nur im Kern. Die Seite zeigt seine Zahl und schickt ein Häkchen.
- **Die Lautstärke hat dieselbe Kurve wie „Gesamt“** (Quadrat des Reglers). Gleiche Stellung klingt also gleich laut.

## Dateien

| Datei | was |
|---|---|
| `native/core/src/session.cpp`, `include/btg/session.h` | Stücke lesen und schreiben, `Corrections::chords()`, `enterChord` mit `half` und `others` |
| `native/app/PluginProcessor.{h,cpp}`, `PluginEditor.cpp` | `chords` im Ereignis `corrections`; Nachricht `fileVolume`; `engine.peaks.file` |
| `native/app/ui/bar-chord.js` (neu) | das Akkordfenster |
| `native/app/ui/track.{html,js}`, `track-text.js`, `app.css` | Akkordtaste, Strich, Stimmung, Lautstärke, Wiederholen |
| `native/tests/ui/bar-chord.spec.js`, `track-tools.spec.js` (neu) | Tests des Fensters; Tests von Stimmung, Lautstärke, Wiederholen und Platz |
| `native/tools/track-check.mjs`, `track-page-check.mjs` | benutzen `#edit`, `#loop-off` und `#generator` |

---

### Task 1: Kern: Hälften, „kein Akkord“, „wie erkannt“

**Files:**
- Modify: `native/core/src/session.cpp` (`enteredBefore`, `derive`, `spelled`, `apply`), `native/core/include/btg/session.h`
- Modify: `native/PROTOKOLL.md` 4c (`edits`), 4d (`enterChord`)
- Test: `native/core/tests/test_logic.cpp`, hinter dem Block „the chords entered move with their bars“

**Interfaces:**
- Produces: Aktion `enterChord { at, chord, half?: 1|2 }`. Ohne `half` wie bisher, dazu `chord: "="`. `struct Beat` bekommt `bool hand` (von Hand gesetzt; nicht `=`).
- **Abgelehnt** (`false`, nichts geschrieben): `half` kein 1 oder 2; ein nicht halbierbarer Takt mit `half`; `half` mit einem Namen, der leer ist oder ein Leerzeichen hat; `chord: "."`; `=`, wo in Takt oder Hälfte nichts von Hand steht.
- **Geschrieben** wird die kürzeste Form: `E E` → `E`, `= =` → `=`, `. .` → kein Eintrag. Ohne `earlier` wird aus `=` ein `.`, denn darunter liegt nur das Erkannte.

**Welches Stück ein Schlag bekommt.** Im eigenen Takt: das erste, wenn `2 · (j − first) < stop − first`. In einer älteren Einteilung (`enteredAt`) bleibt die Suche nach dem Takt, wie sie ist. Dann:

```
ratio = per * placed.beat / e.bar
ratio < 1 (der alte Takt war länger):  zweites Stück, wenn t >= Mitte zwischen seinem Anfang und dem des nächsten (letzter Takt: Anfang + e.bar / 2)
sonst:                                 zweites Stück, wenn 2 * ((j − first) − floor((j − first) / part) * part) >= part
```

`.` geht zur nächstälteren Einteilung weiter, `=` endet beim Erkannten.

- [ ] **Step 1: Tests.** Song `A` (Am F C G Am F C G, 0,5 s je Schlag), Helfer `enter(at, chord, half = 0)`; `labels` wie im Block davor:

```cpp
// halves
enter(3, "E", 2);  labels.at("4") == "F E";  fix.edits == {"4": ". E"};  const withHalf = labels
enter(3, "Am", 1); labels.at("4") == "Am E"; enter(3, "E", 1); fix.edits == {"4": "E"}
// moved, from withHalf
oneOn:       at("5") == "F E", at("1") == "Am F";   back: labels == withHalf, fix as before
tempoHalf:   at("0") == "Am F E";                   back: labels == withHalf
tempoDouble: at("8") == "F", at("12") == "E", at("4") == "Am"; back: labels == withHalf
// no chord
enter(3, "N.C."): at("4") == "N.C."; oneOn: at("5") == "N.C."
// as detected, nothing below
enter(3, "E"); enter(3, "=") == true; fix == none; enter(3, "=") == false
// as detected over an earlier layer
enter(3, "E"); oneOn; enter(3.2, "=");  at("5") == "F C"; fix.edits == {"5": "="}; oneBack: labels == plain
enter(3, "E"); oneOn; enter(3.2, "B", 1); at("5") == "B E"; fix.edits == {"5": "B ."}
// spelling: both halves follow the key, stored as entered
enter(3, "Db", 1); enter(3, "Gb", 2); setKey E major: at("4") == "C# F#", fix.edits == {"4": "Db Gb"}
// an old file: three names stay one text
tracks.json {"4": "C Am Dm"}: at("4") == "C Am Dm"
```

  - Taktarten: `A` mit `beatsPerBar` 6 (`bars` 0, 6, 12, …) und `enter(4, "E", 2)` → „F C E“ im Takt ab Schlag 6; 12 → geht; 3 und 5 → abgelehnt, `st.log` leer.
  - Review Focus 1: nach `oneOn` ist im Takt 0 (ein Schlag) und im letzten (drei Schläge) `half` abgelehnt, ein ganzer Akkord gilt.
  - Alle 18 Arten auf allen 12 Grundtönen: Das Label ist der eingegebene Name, und `displays` gibt mit ihm Namen und Töne.
  - `displays` mit `current: "N.C."` und `chords: ["Am", "N.C."]` gleicht dem mit `current: null` und `chords: ["Am"]`.
  - Jede abgelehnte Eingabe von oben.
- [ ] **Step 2: Rot sehen.** Run: `b.sh btg_logic_tests && native/build/core/Release/btg_logic_tests.exe native/core/tests/golden/logic`. Expected: FAIL „tracks: …“, zuerst die Hälften.
- [ ] **Step 3: Umsetzen.** `spelled` schreibt jedes Stück einzeln um; `=`, `.` und `N.C.` haben keinen Grundton und bleiben. Ein `Json* name` je Takt wird zu einem Stück je Schlag.
- [ ] **Step 4: Grün.** Run: `t1.sh`. Expected: `exit 0`, Golden unverändert.
- [ ] **Step 5: Vertrag.** 4c und 4d: die vier Stücke, `half`, die Ablehnungen; „Einen Takt leeren gibt es nicht“ entfällt.
- [ ] **Step 6: Commit:** `feat: half bars, no chord and as detected in an own song's corrections`

---

### Task 2: Kern und Hülle: was das Fenster braucht, und die anderen Durchgänge

**Files:**
- Modify: `session.cpp` (`Memory::rebuild`, `apply`), `session.h`; `PluginProcessor.{h,cpp}` (`Corrected`, `correct`, `correctionsNow`); `PluginEditor.cpp` (`Done`, `emitCorrections`, seine drei Aufrufer)
- Modify: `native/PROTOKOLL.md` 4d, 7 (Ereignis `corrections`)
- Test: `test_logic.cpp`, `native/tests/ui/corrections.spec.js`

**Interfaces:**
- Consumes: Stücke und `Beat::hand` aus Task 1.
- Produces:
  - `std::string Corrections::chords() const;` – eine JSON-Liste, je Takt von `view().view.bars` ein Eintrag in derselben Reihenfolge, `[]` ohne Lied oder ohne `view`:
    `{ "now": [Text…], "read": [Text…], "hand": [bool…], "others": [Zahl…] }`, jede Liste mit drei Werten (ganzer Takt, 1. Hälfte, 2. Hälfte) oder mit einem, wenn der Takt nicht halbierbar ist. `now`: was gilt. `read`: was erkannt wurde. Beide in der Schreibweise der Tonart, mehrere Namen mit Leerzeichen. `hand`: etwas darin ist von Hand gesetzt. `others`: in wie vielen anderen Durchgängen desselben Teils an derselben Stelle dasselbe `now` steht.
  - `enterChord` mit `others?: bool`: trägt dasselbe in genau diese Takte ein; bei `=` nur in die mit `hand`. Kein Wahrheitswert: abgelehnt.
  - Ereignis `corrections`: Feld `chords` (Text) neben `json`, beide leer oder beide gefüllt.

- [ ] **Step 1: Tests im Kern.** `P` = Am F C G · Am **Dm** C G · Am F C G · Am F C G:

```cpp
load P: chords()[1] == {now: ["F","F","F"], read: ["F","F","F"], hand: [false,false,false], others: [2,2,2]}; chords()[5].others[0] == 0
enter(3, "Fm7", others): bars 1, 9, 13 "Fm7", bar 5 "Dm"; chords()[9].hand[0] == true, chords()[9].read[0] == "F"
enter(3, "=", others):   fix == none, labels == plain
enter(3, "C7", 2, others): bars 1, 9, 13 "F C7"; chords()[1].hand == [true,false,true], .now == ["F C7","F","C7"]
oneOn: chords()[0] has one value per list (a bar of one beat)
no song: "[]"; an analysis without chords: "[]"
a free part (no pattern): others all 0
```

  Dazu: `view()` ist vor und nach dieser Aufgabe für denselben Song Byte für Byte gleich (die eingefrorenen Fälle prüfen es).
- [ ] **Step 2: Test der Seite.** `corrections.spec.js`: Nach Laden, Eingabe und Neuladen der Seite hat jedes Ereignis `corrections` mit `json` ein `chords`, dessen Länge die von `view.bars` ist; eine Eingabe ohne Wirkung schickt beide leer.
- [ ] **Step 3: Rot sehen.** Expected: `chords` fehlt (Übersetzungsfehler im Kern, `undefined` auf der Seite).
- [ ] **Step 4: Umsetzen.** Einmal je Änderung in `rebuild()`, wie `view`. `read` kommt aus `derive` auf derselben Anfrage ohne `edits` und `earlier`.
- [ ] **Step 5: Grün.** Run: `t1.sh`, `corrections.spec.js`. Expected: alles grün, Golden unverändert.
- [ ] **Step 6: Commit:** `feat: the core says what a bar's chord window needs, and enters a chord in every round`

---

### Task 3: Seite: das Akkordfenster

**Files:**
- Create: `native/app/ui/bar-chord.js`, `native/tests/ui/bar-chord.spec.js`
- Modify: `track.html`, `track.js`, `track-text.js`, `app.css` (Regeln `#add-pop …` für Fläche, Chips und Fokus: `:is(#add-pop, #bar-pop)`)
- Modify: `track-helpers.js`, `track-page.spec.js` (Zeilen 22 und 165), `corrections.spec.js` (`#edit`), `track-check.mjs:247`, `track-page-check.mjs:323`
- Modify: `native/PROTOKOLL.md` 5b

**Interfaces:**
- Consumes: Ereignisfeld `chords`, `enterChord { at, chord, half?, others? }`; `corrected.barChords.slice(0, 12)` = die zwölf Grundtöne in der Schreibweise der Tonart.
- Produces:
  - `createBarChord(pop, { tr, enter })` → `{ open({ bar, part, entry, roots, at, source }), close() }`. `bar`: Nummer ab 1; `part`: 0 ganzer Takt, 1, 2; `entry`: der Eintrag aus `chords`; `at`: Anfang des Takts in Sekunden; `source`: das Element, an dem es steht. `enter(action)` bekommt die fertige Aktion.
  - `track-helpers.js`: `enterChord(page, name, { part = 0, others = false } = {})` öffnet mit `#bar-chord`, wählt, setzt und wartet auf die Antwort. `name` auch `'N.C.'` und `'='`.
- **Aufbau:** `#bar-chord` (Taste, ersetzt `#edit-field`), `#bar-pop` (`popover`, `role="dialog"`, `aria-labelledby="bar-title"`), darin `#bar-form` mit drei Radiogruppen `part` (`0`, `1`, `2`), `root` (`0` bis `11`), `kind`, `#bar-why`, `#bar-others`, `#bar-cancel`, `#bar-take`. Die Werte von `kind` sind die 18 Zeichen selbst (Dur ist leer), dazu `N.C.` und `=`; der Name ist Grundton plus Zeichen. Sie stehen als Liste `KINDS` in `bar-chord.js`, in der Reihenfolge des Entwurfs (`tables()` kennt sie nicht, und sein Text ist eingefroren). Radiogruppen, weil Pfeiltasten, Leertaste und Enter darin von selbst gehen.

**Regeln über den Entwurf hinaus:**
- Solange weder Grundton noch Art angefasst sind, folgt die Auswahl einem Wechsel der Hälfte. Ein ganzer Takt mit zwei Akkorden zeigt den ersten als gewählt.
- `N.C.` und `=` lassen den Grundton stehen, er zählt dann nicht.
- `#bar-others` ist verborgen, wo `others` der gewählten Hälfte 0 ist, und beim Öffnen immer leer.
- Doppelklick in der Spur nur in der Reihe der Akkorde; es zählt die Stelle, die der erste Klick traf (die Spur kann beim Spielen weiterrutschen).
- Das Fenster schließt, wenn ein Lied geladen wird oder die Sprache wechselt.

| Schlüssel | deutsch | englisch |
|---|---|---|
| `track.barChord` | Takt {bar}: {chord} | Bar {bar}: {chord} |
| `track.editBar` (bleibt) | Akkord in Takt {bar} | Chord in bar {bar} |
| `track.barWhole`, `barFirst`, `barSecond` | ganzer Takt, 1. Hälfte, 2. Hälfte | whole bar, 1st half, 2nd half |
| `track.barWhy` | Hälften gibt es nur in Takten mit gerader Schlagzahl ab vier. | Halves need a bar with an even number of beats, four or more. |
| `track.barRoot`, `barKind` | Grundton, Art | Root, Kind |
| `track.barNone`, `barRead` | kein Akkord, wie erkannt: {chord} | no chord, as detected: {chord} |
| `track.barOthers` | auch in den {n} anderen Durchgängen mit {chord} | also in the {n} other rounds with {chord} |
| `track.barOther` | auch im anderen Durchgang mit {chord} | also in the other round with {chord} |
| `track.barTake`, `barTakeRead` | {chord} setzen, wie erkannt setzen | Set {chord}, Set as detected |
| `track.hint` | dazu: „Doppelklick auf einen Akkord: ändern.“ | “Double click on a chord: change it.” |

„Dur“ kommt aus `mode.major`, „Abbrechen“ aus `ui.profileCancel`. `track.edit` entfällt.

- [ ] **Step 1: Tests**, `bar-chord.spec.js` (Song mit 16 Takten, zwei Durchgänge):
  - „Drei Wege öffnen es“: Taste, Doppelklick auf einen Akkord, F2 in der Spur; jeweils Takt und Hälfte richtig, gewählt ist, was dort steht, und ohne „setzen“ ändert sich nichts. Ein einzelner Klick und ein Doppelklick auf die Wellenform öffnen nicht. Escape und „Abbrechen“ schicken nichts, und der Fokus steht wieder, wo er war.
  - „Der Takt bleibt“: Fenster in Takt 5 geöffnet, während der Song läuft; bei Takt 6 gesetzt, geändert ist nur Takt 5 (ersetzt den Test in `track-page.spec.js:22`).
  - „Alles, was der Entwurf nennt“: eine Art mit Doppelklick; `Dbmaj7` und nach einer anderen Tonart `C#maj7`; 2. Hälfte, die 1. bleibt; „kein Akkord“: `#chord` zeigt `N.C.`, auf dem Griffbrett stehen nur Töne der Tonleiter, das Rad markiert nichts; „wie erkannt“ stellt den Takt wieder her und ist danach gesperrt.
  - „Auch in den anderen Durchgängen“: Häkchen sichtbar mit der Zahl des Kerns, gesetzt gelten beide Durchgänge; ohne andere fehlt es.
  - „Mit der Tastatur“: F2, Tab, Pfeile, Enter setzen einen Akkord; die Leertaste wählt im Fenster und startet den Song nicht.
  - „Zweimal schnell“ (Review Focus 2): zwei Takte in einem Rutsch gesetzt, ohne auf die Antwort zu warten: beide gelten.
  - „Ein anderer Song, eine andere Sprache“ (Review Focus 3): Das Fenster ist zu, die Korrekturen des neuen Songs sind leer; danach stehen alle Texte englisch.
  - „Nichts zu ändern“ (Review Focus 4 und 5): Ohne Lied und mit `view: null` ist `#bar-chord` gesperrt und F2 tut nichts; vor dem ersten Schlag zeigt die Taste Takt 1, am Ende des Songs den letzten.
  - „Die Arten“: `KINDS` ist genau die Menge der `symbol` in `music.json` `chords`.
  - „Der Strich“: Pixel an der Unterkante des Akkordfelds haben über dem gesetzten Bereich die Farbe des Strichs, daneben nicht; nach „wie erkannt“ nirgends.
  - „Platz“: Fenster bei 1536 × 800 und 1100 × 800 ganz im Bild, kein waagerechtes Scrollen, auch englisch.
- [ ] **Step 2: Rot sehen.** Run: `npx playwright test -c native/tests/ui --workers=4 bar-chord`. Expected: `#bar-chord` fehlt.
- [ ] **Step 3: Umsetzen.** Das Fenster steht an der Taste (`showPopover({ source })`, `position-area` nach oben, sonst nach unten). Der Klick ins Rad bleibt, wie er ist.
- [ ] **Step 4: Alte Tests und Werkzeuge** auf `enterChord` umstellen, mit denselben Prüfungen; `corrections.spec.js:211` und `track-page-check.mjs:323` behalten den Wettlauf „Akkord und gleich danach die Eins“ über zwei Nachrichten in einem Zug. Expected: `grep -rn "'edit'\|#edit" native/app/ui native/tests/ui native/tools` findet nichts.
- [ ] **Step 5: Grün.** Run: `bar-chord`, `track-page`, `corrections`, `count-in`, `space-key`, `chord-guide`; dazu `node native/tools/track-page-check.mjs` und `track-check.mjs`. Expected: alles grün; `chord-guide` beweist, dass die Liste des Generators aussieht wie vorher.
- [ ] **Step 6: Commit:** `feat: a window for a bar's chord, with every kind, halves and all rounds`

---

### Task 4: Stimmung, und „Zum Generator“ entfällt

**Files:**
- Modify: `track.html`, `track.js`, `track-text.js`, `track-page-check.mjs:460`, `native/PROTOKOLL.md` 5b und 7
- Create: `native/tests/ui/track-tools.spec.js`

**Interfaces:**
- Consumes: `track.analysis.tuningCents` (ganze Cent; positiv: der Song liegt höher).
- Produces: `#tuning` im Kopf hinter `#tempo`. `tuningText(cents)`: unter 10 Cent Betrag `440 Hz`, sonst `{Math.round(440 * 2 ** (cents / 1200))} Hz ({±}{|cents|} Cent)`, Minus als `−` (U+2212).

- [ ] **Step 1: Test** „Stimmung“: die Analyse mit anderem `tuningCents` noch einmal an die Seite gegeben: 0, 9 und −9 → `440 Hz`; −27 → `433 Hz (−27 Cent)`; 10 → `443 Hz (+10 Cent)`; englisch `(−27 cents)`. Vor dem ersten Lied `–`. Der Hinweis erscheint beim Überfahren und mit dem Tastaturfokus. `#generator` gibt es nicht; die Taste der Leiste führt zum Generator, und der Song steht dort still.
- [ ] **Step 2: Rot sehen.**
- [ ] **Step 3: Umsetzen.** Hinweis über `initHints()` und `data-hint-text`, das Feld mit `tabindex="0"`. Text: „So stimmst du dazu passend: das Stimmgerät auf diesen Wert stellen. Gemessen ist nur der Abstand zum nächsten Halbton. Ab etwa 40 Cent können alle Akkordnamen um einen Halbton danebenliegen.“ / “Set your tuner to this value to match the song. Only the distance to the nearest semitone is measured. From about 40 cents on, every chord name may be a semitone off.”
- [ ] **Step 4: Grün.** Run: `track-tools`, `pages`, `track-page`, `hints`, `track-page-check.mjs`.
- [ ] **Step 5: Commit:** `feat: an own song's tuning beside its tempo`

---

### Task 5: Eigene Lautstärke

**Files:**
- Modify: `PluginProcessor.{h,cpp}` (`processBlock` 622–640), `PluginEditor.cpp` (Nachricht, `peaks`), `track.html`, `track.js`, `track-text.js`, `native/PROTOKOLL.md` 7
- Test: `native/core/tests/test_analysis.cpp` (Schleife `loop, jump, speed, clip, stop`), `track-tools.spec.js`

**Interfaces:**
- Produces:
  - Nachricht `fileVolume { volume: 0..1 }`, sofort auf dem Thread der Oberfläche, nicht in der Schlange: `std::atomic<float> fileVolume { 1.0f }`, begrenzt auf 0 bis 1, etwas anderes als eine Zahl ändert nichts.
  - In `processBlock` **eine** Zahl für Song und Einzähler: `const float volume = file ? fileVolume.load() : master->load();`, Song `volume²`, Klick `0.6 · volume²`.
  - `engine.peaks.file` = `filePlayer.takePeak()`, damit sich die Lautstärke in der echten App messen lässt.
  - `#volume`, `#volume-out` wie `#rate`; gemerkt als ganze Zahl unter `btg.fileVolume`. Fehlt sie oder ist sie unbrauchbar: `Math.round(100 * session.state.mix.master)`, gleich gemerkt. `build()` schickt den Wert vor `hello`. Der Regler geht auch ohne Lied.

- [ ] **Step 1: Test im Kern.** Fall `gain` in der Schleife: `setGain(0.25f)` bei Block 101. Der größte Schritt bleibt unter 0,06, das Ende liegt bei einem Viertel. Er ist sofort grün und hält das Überblenden fest, auf das sich der Regler verlässt.
- [ ] **Step 2: Test der Seite** „Lautstärke“:
  - Beim ersten Öffnen steht der Regler auf „Gesamt“ (vorher auf 60 gestellt); danach `setLevel` für `master` auf 1: Der Regler bleibt bei 60, auch nach einem Neustart der App und mit einem anderen Song.
  - Dieselben zwei Sekunden bei 100 und bei 50 %: das Maximum von `engine.peaks.file` sinkt auf 0,25 ± 0,03; `setLevel` für `master` ändert es nicht.
  - 0 % ist still, und der Song läuft weiter.
  - `fileVolume` mit `"laut"`, `null`, 7 und −1: kein Fehler, nie über 100 %.
- [ ] **Step 3: Test** „Platz“: Kopfzeile ohne Umbruch bei 1920 und 1536 (Höhe ≤ 90 px), zwei Zeilen bei 1280 (≤ 140 px); mit `433 Hz (−27 Cent)`, langem Dateinamen, deutsch und englisch; kein waagerechtes Scrollen bei 1920, 1536, 1280 und 1100. Reicht der Platz nicht, werden die beiden Regler schmaler (9 rem → 7 rem), sonst nichts.
- [ ] **Step 4: Rot sehen.** Expected: `peaks.file` und `#volume` fehlen.
- [ ] **Step 5: Umsetzen, grün.** Run: `b.sh`, `ctest -R analysis`, `track-tools`, `count-in`, `mixer`.
- [ ] **Step 6: Commit:** `feat: own songs have a volume of their own`

---

### Task 6: Wiederholen, und die Spur zeigt jeden Sprung

**Files:**
- Modify: `track.html`, `track.js`, `track-text.js`, `track-check.mjs:240`, `native/PROTOKOLL.md` 5b
- Test: `track-tools.spec.js`, `track-page.spec.js:178` (`#loop-off` bleibt)

**Interfaces:**
- Produces: Gruppe mit `#loop-round`, `#loop-part` (`aria-pressed`) und `#loop-off`; Texte `track.repeat` „Wiederholen“ / “Repeat”, `track.repeatRound` „Durchgang“ / “Round”, `track.repeatPart` „Teil“ / “Part”, `track.repeatOff` „Aus“ / “Off”; `track.loopOff` entfällt. `setLoop(next, kind = null)`, `kind`: `'round'`, `'part'` oder `null`.
- **Durchgang:** vom `start` des ersten bis zum `end` des letzten Takts mit demselben `part` und `turn` wie der Takt an der Stelle, von der die Eingaben zählen (`intended()`). **Teil:** `start` und `end` von `sections[part]`. Beide schicken nur `loop`, kein `seek`.
- Ziehen, „Aus“, ein Sprung hinter das Ende und ein neues Lied löschen `kind`, die Taste geht aus.
- `seekTo` holt die neue Stelle in die Spur, wenn sie außerhalb liegt, auch im Stand und auch in den vier Sekunden nach dem Mausrad: Sie steht dann bei 15 % der Breite, wie beim Mitlaufen. Liegt sie im Bild, rührt sich die Spur nicht.

- [ ] **Step 1: Tests:**
  - „Durchgang und Teil“: im zweiten Durchgang gedrückt, geht `loop` mit dessen erstem und letztem Takt hinaus, kein `seek`, nur diese Taste leuchtet; „Teil“ ersetzt es; „Aus“ schickt 0 und 0. Beim Spielen läuft die Zeit ohne Sprung weiter und springt am Ende an den Anfang des Durchgangs.
  - „Der letzte Teil des Songs“: Seine Schleife endet am Ende des Songs, und der Song hält dort nicht an, sondern beginnt den Teil neu (drei Sekunden vor Schluss gestartet).
  - „Ziehen und Springen“: Ziehen löscht das Leuchten und setzt seine Schleife; ein Klick hinter das Ende löst sie wie bisher.
  - „Ohne Muster“ (Review Focus 4 und 5): In einem Teil ohne Muster ist „Durchgang“ gesperrt, „Teil“ geht; ohne Lied und mit `view: null` sind beide gesperrt; vor dem ersten Schlag gilt der erste Durchgang.
  - „Der Sprung im Stand“: Song steht bei 0:00, hineingezoomt; ein Klick auf ein Muster, dessen nächstes Vorkommen außerhalb liegt, bringt die Stelle ins Bild (der bekannte Fehler). Ein Klick in die sichtbare Spur verschiebt sie nicht.
  - „Platz“: Werkzeugzeile einzeilig (≤ 64 px) bei 1920, 1536 und 1280, deutsch und englisch, mit „Takt 128: Bbmaj7 Ebm7b5“ auf der Taste. Reicht es nicht, wird nur der Hinweistext schmaler.
- [ ] **Step 2: Rot sehen.** Expected: `#loop-round` fehlt; beim Sprung im Stand bleibt `scrollLeft` 0.
- [ ] **Step 3: Umsetzen, grün.** Run: `track-tools`, `track-page`, `corrections`, `track-check.mjs`, `track-page-check.mjs`.
- [ ] **Step 4: Commit:** `feat: a round or a part of an own song repeats with one click`

---

### Task 7: Doku und Gesamtprüfung

**Files:**
- Modify: `native/UEBERGABE.md`, `docs/superpowers/specs/2026-12-30-eigene-songs-design.md` (Stand), `README.md` (nur, wenn es die Seite beschreibt)

- [ ] **Step 1: Alles laufen lassen.** Run: `all.sh .superpowers/sdd/2026-12-30-eigene-songs/all noui`, dann die Seitentests in zwei Hälften. Expected: alles grün, Golden unverändert. Ein Fehlschlag wird einzeln wiederholt und im Bericht genannt, auch wenn er dann grün ist.
- [ ] **Step 2: Ansehen.** Bilder der Seite bei 1920, 1536, 1280 und 1100 px mit offenem Fenster, einem geteilten Takt und „Durchgang“ (unsichtbares Fenster, wie die Tests). Prüfen: Umbrüche, abgeschnittene Texte, Größe von Griffbrett, Rad und Spur gegen den Stand `f95d04d`.
- [ ] **Step 3: Ältere App.** `tracks.json` mit `". E"`, `"N.C."` und `"="` in einen Bau von `f95d04d` geben. Expected: Der Song lädt, seine übrigen Korrekturen gelten, die Datei bleibt lesbar.
- [ ] **Step 4: Übergabe schreiben:** was neu ist, die Schreibweise der Korrekturen, die Messwerte aus dem Entwurf, die Grenzen (Stimmung nur bis zum nächsten Halbton, höchstens zwei Akkorde je Takt, der Einzähler folgt dem Regler durch dieselbe Zahl im Code und ist nicht gemessen).
- [ ] **Step 5: Commit:** `docs: own songs, how chords, tuning, volume and repeating work`
