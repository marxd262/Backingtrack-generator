# Stimmführung der Rhythmusgitarre: Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Die Rhythmusgitarre kann je Song „geführt“ spielen: Jeder Griff entsteht aus dem vorigen, erzeugt von einem Generator mit Regeln; gewählt wird an der Akkordspur, Standard bleibt der Barré-Griff.

**Architecture:** Reine Funktionen für Griffe (Bund je Saite, Regelliste, Weg, nächster Griff) stehen in einer neuen Datei im Kern. Der Generator legt vor dem Spielen je Takt fest, welche Töne die Akkordspur anschlägt, und alle Stellen, die den Griff brauchen, lesen ihn vom Takt. Die Wahl läuft über den vorhandenen Weg der Aufgaben einer Schicht (`jobs`); die Seite zeigt sie mit dem vorhandenen Baustein.

**Tech Stack:** C++20 im Kern (`native/core`, nlohmann/json), eine Seite aus einfachem JavaScript in der WebView2 (`native/app/ui`), Playwright gegen die echte App (`native/tests/ui`), Werkzeuge in Node (`native/tools`), CMake und ctest über `native\build.ps1`.

**Spec:** [docs/superpowers/specs/2026-12-10-gitarren-stimmfuehrung-design.md](../specs/2026-12-10-gitarren-stimmfuehrung-design.md), vom Nutzer am 2026-12-10 freigegeben. Wo Plan und Spec sich widersprechen, gilt die Spec, und der Widerspruch wird gemeldet.

**Zweig:** `feat/guitar-voice-leading` ab `develop` `1dbe39f`. Gebaut und getestet wird in einem eigenen Arbeitsbaum, der zu Beginn der Umsetzung angelegt wird: Im Hauptordner startet der Nutzer die App, und ein Bau dort würde ändern, was er startet.

**Stand:** Erste Fassung (2026-12-10). Kein Task ist gelaufen.

## Einstieg

| Zweck | Befehl |
|---|---|
| Kern bauen und Kerntests | `native\build.ps1 -NoApp` (PowerShell) |
| alles bauen und testen, am Ende der Klangvergleich | `native\run_tests.cmd` |
| nur die Logiktests | `native\build\core\Release\btg_logic_tests.exe native\core\tests\golden\logic` |
| eingefrorene Ereignisse | `native\build\core\Release\btg_parity_tests.exe native\core\tests\golden\parity.json` |
| Unit-Tests der Werkzeuge und Seitenbausteine | `npm test` |
| Oberflächen-Tests (App unsichtbar auf eigenem Desktop) | `npm run test:app`, eine Datei: `npx playwright test -c native/tests/ui <Datei>` |

Wie eine gewollte Änderung eingefrorener Werte angenommen wird (`--show`, `--accept`), steht in `native/UEBERGABE.md`, „Eine gewollte Änderung annehmen“.

- **Der Griff heute:** `guitarChord`, `guitarChords`, `chordVoicing` in `native/core/src/generator.cpp`; der Anschlag: `compingOf`, `playChords` dort; der gedämpfte Anschlag: `chuck` in `chordRules`, `native/core/src/articulation_harmony.cpp`.
- **Der Stil:** `profileOf` in `native/core/src/articulation.cpp`.
- **Aufgaben einer Schicht:** `music.json` → `layers.<Schicht>.jobs` (die erste ist der Standard), Aktion `setJob` und `derived()` in `native/core/src/session.cpp`, `completeJobs` in `track.cpp`, `native/app/ui/jobs-panel.js`, Test `native/tests/ui/jobs-ui.spec.js`.
- **Tests im Kern:** Blöcke in `native/core/tests/test_logic.cpp`, jeder mit eigenem Zähler und einer Zeile `<name>: N of M checks wrong`; Vorbild ist der Block „style“ (`styleWrong`), auch dafür, wie der Zähler in das Ergebnis des Programms eingeht und wie `track-funk.json` geladen und abgewandelt wird.

## Global Constraints

- Antworten an den Nutzer auf Deutsch; Commit-Nachrichten auf Englisch; Bezeichner und Kommentare im Kern und in den Werkzeugen auf Englisch, Kommentare in `native/app/ui` und in den Tests der Seite auf Deutsch. Stil der Datei übernehmen.
- Nie nach `develop` zusammenführen, nie pushen. Ein Commit je Task auf dem Zweig.
- Quelltext mit dem Edit-Werkzeug ändern, nicht mit Skripten. Keine Änderung an `.github/workflows`. Kein `npm install`.
- Tests und Prüfungen dürfen die App nicht sichtbar starten: nur die Befehle der Tabelle oben und die Werkzeuge unter `native/tools`; `BTG_SHOW=1` nicht setzen, `native\start.cmd` nicht ausführen.
- **Eingefrorene Ereignisse und eingefrorener Klang bewegen sich nicht** (`parity.json`, `sound-compare.mjs`): kein `--accept`, kein `--freeze`. Bewegt sich dort etwas, ist das ein Fehler.
- **Eingefrorene Logikwerte** dürfen sich nur um den neuen Eintrag `jobs.chords` und das neue Feld `usesJob` bewegen (Task 2 und 3, mit Stichprobe).
- Die Griff-Funktionen ziehen keine Zufallszahl.
- Werte der Spec, wörtlich: Saiten D, G, H, e; Spanne höchstens 3 Bünde Abstand; kein Bund über 12; weglassen darf ein Griff nur Grundton und reine Quinte; e-Saite zählt im Weg doppelt; Aufgaben `barre` (Standard) und `led`; Beschriftung „Griffe“, Werte „Barré“ und „geführt“.

## Review Focus

1. **Stimme wechselt bei gewählter Führung** (Gitarre → Tasten → Gitarre): Die Auswahl verschwindet und kommt wieder, die Wahl „geführt“ bleibt im Song, mit Tasten klingt es wie ohne. Test in Task 3.
2. **Akkord ohne Griff mitten in der Folge** (F5, F#5): Er klingt als Barré-Griff, danach beginnt die Führung neu, nichts wirft. Test in Task 2.
3. **Halbtakt-Akkord:** Der zweite Akkord entsteht aus dem ersten; jeder Ton vor dem Wechsel gehört zum ersten Griff, jeder danach zum zweiten, auch der gedämpfte Anschlag. Test in Task 2.
4. **Song oder Profil von vor der Änderung** (ohne `jobs.chords`): lädt ohne Fehler, die Wahl steht auf „Barré“, die Ereignisse sind die alten. Test in Task 2 (Kern) und Task 3 (Profil).
5. **Stilwechsel bei gewählter Führung** (Funk → Rock → Funk): Die Wahl bleibt stehen; im Rock sind die Ereignisse die des Barré-Griffs. Test in Task 2 (Kern) und Task 3 (Seite).

---

### Task 1: Griffe erzeugen (reine Funktionen)

**Files:**
- Create: `native/core/src/shapes.cpp`
- Modify: `native/core/src/generator_internal.h` (Deklarationen bei `guitarChord`), `native/core/CMakeLists.txt` (Quelle neben `src/generator.cpp`)
- Test: `native/core/tests/test_logic.cpp` (neuer Block „shapes“)

**Interfaces:**
- Consumes: `Chord`, `chordTones(chord, 0)`, `noteToPc`, `guitarChord(chord)` (alle `generator_internal.h`).
- Produces, in `namespace btg::detail`:

```cpp
using Shape = std::array<int, 6>;                 // the fret per string (E A D G B e), -1: muted
inline constexpr std::array<int, 6> OPEN_STRINGS { 40, 45, 50, 55, 59, 64 };
struct ShapeRule { const char* name; bool (*passes)(const Shape&, const Chord&); };
const std::vector<ShapeRule>& shapeRules();       // one entry per rule of the design; a new rule is a new entry
bool shapePasses(const Shape& shape, const Chord& chord);              // every rule
int shapeWay(const Shape& from, const Shape& to);                      // frets moved on D, G, B, plus twice those on e
Shape startShape(const Chord& chord);                                  // { -1, -1, p, p, p, p }, p the fret of today's barre shape
std::optional<Shape> nextShape(const Shape& prev, const Chord& chord); // the nearest shape that passes; none: nullopt
std::vector<int> shapeTones(const Shape& shape, const Chord& chord, bool withRoot); // MIDI, low to high
```

- [ ] **Step 1: Den Block „shapes“ schreiben.** Schreibweise unten: `xx2210` steht für `Shape { -1, -1, 2, 2, 1, 0 }`. `led(chords)` führt eine Folge: der erste Griff ist `nextShape(startShape(c), c)`, jeder weitere `nextShape(voriger, c)`.

```cpp
// 1 and 2: the design's two progressions
led({ {"A","min"}, {"F","maj"}, {"C","maj"}, {"G","maj"} })      == { xx2210, xx3211, xx2010, xx0003 }
led({ {"E","min7"}, {"A","dom7"}, {"D","maj7"}, {"B","m7b5"} })  == { xx0000, xx2020, xx0222, xx0231 }
// 3: every quality of chordTones' table, 12 roots, p = 0..9, prev = { -1, -1, p, p, p, p }
nextShape(prev, chord).has_value() == !(quality == "power" && (root == "F" || root == "F#"))
// and where there is one: shapePasses(*shape, chord) && (*shape)[0] == -1 && (*shape)[1] == -1
// 4: the way
shapeWay(xx2210, xx3211) == 3
// 5: the rules, one shape each
shapePasses(xx2010, {"C","maj"})                          // true
!shapePasses({ -1, -1, -1, 0, 1, 0 }, {"C","maj"})        // a muted string among the four
!shapePasses({ -1, -1, 2, 0, 1, 1 }, {"C","maj"})         // F is no tone of the chord
!shapePasses({ -1, -1, 2, 0, 1, 8 }, {"C","maj"})         // span
!shapePasses({ -1, -1, 14, 12, 13, 12 }, {"C","maj"})     // above the 12th fret
!shapePasses(xx2010, {"C","dom7"})                        // the seventh is missing
// 6: the full strike
shapeTones(xx2010, {"C","maj"}, true)  == { 48, 52, 55, 60, 64 }   // the root on the A string
shapeTones(xx0003, {"G","maj"}, true)  == { 43, 50, 55, 59, 67 }   // on the E string, the A string muted
shapeTones(xx3211, {"F","maj"}, true)  == { 41, 53, 57, 60, 65 }
shapeTones(xx0222, {"D","maj7"}, true) == { 50, 57, 61, 66 }       // no root within the span
shapeTones(xx2010, {"C","maj"}, false) == { 52, 55, 60, 64 }
```

Der Block endet mit `shapes: %d of 6 checks wrong`.

- [ ] **Step 2:** `native\build.ps1 -NoApp`. Erwartet: Der Bau scheitert, weil die Funktionen fehlen.

- [ ] **Step 3: `shapes.cpp` schreiben.** Was Signaturen und Test nicht festlegen:
  - **Die Regeln** (Namen `strings`, `span`, `fret`, `tones`, `kinds`): (1) E und A sind stumm, D, G, B, e klingen, und jeder Ton gehört zum Akkord; (2) höchster minus tiefster Bund der klingenden Saiten ≤ 3, eine leere Saite ist Bund 0; (3) kein Bund über 12; (4) jedes Intervall des Akkords außer 0 und 7 (modulo 12) ist enthalten; (5) mindestens so viele verschiedene Töne wie der Akkord hat, höchstens verlangt: 3.
  - **`nextShape`:** alle Belegungen von D, G, B, e mit Bünden 0 bis 12 in aufsteigender Reihenfolge (D außen, e innen); es gewinnt der kleinste `shapeWay`, bei Gleichstand die kleinere Summe der vier Bünde, dann der zuerst gefundene.
  - **`startShape`:** `p` ist der tiefste Ton von `guitarChord(chord)` minus 40, wenn er unter 45 liegt, sonst minus 45.
  - **`shapeTones`:** die vier Saiten; mit `withRoot` davor der Grundton auf der A-Saite (Bund 0 bis 12), wenn die Spanne mit ihm ≤ 3 bleibt, sonst auf der E-Saite nach derselben Regel, sonst keiner.

- [ ] **Step 4:** `native\build.ps1 -NoApp`. Erwartet: `shapes: 0 of 6 checks wrong`, alle anderen Kerntests wie vorher grün.

- [ ] **Step 5: Commit** `feat(generator): shapes of the rhythm guitar from rules, led from the shape before`.

---

### Task 2: Die Wahl im Song und der geführte Griff im Generator

Nach diesem Task zeigt die Seite schon eine dritte Auswahl, die im Akkordmodul falsch sitzt; `npm run test:app` wird erst nach Task 3 grün erwartet.

**Files:**
- Modify: `native/core/data/music.json` (`layers.chords.jobs`), `native/core/src/generator_internal.h` (`Bar`, `tonesAt`, Deklarationen), `native/core/src/generator.cpp` (`parseTrack` bei `t.jobs`, `voiceChords`, `buildSong`, `playChords`), `native/core/src/articulation_harmony.cpp` (`chuck`)
- Test: `native/core/tests/test_logic.cpp` (neuer Block „led“), eingefrorene Logikwerte unter `native/core/tests/golden/logic`

**Interfaces:**
- Consumes: alles aus Task 1; `compingOf`, `guitarChords`, `chordVoicing`, `Section::plays`.
- Produces:

```cpp
// in struct Bar
std::vector<int> tones, secondTones;   // what the chords strike: the bar's chord, and its second chord from changeStep on
// next to chordAt
inline const std::vector<int>& tonesAt(const Bar& b, int step) { return b.changeStep >= 0 && step >= b.changeStep ? b.secondTones : b.tones; }
bool ledChords(const Track& track);    // a sampled guitar, jobs.chords "led", and a comping on the high strings (Comping::part "high")
void voiceChords(std::vector<Bar>& bars, const std::vector<Section>& sections, const Track& track);
```

`music.json`: `"chords": { "defaultOn": true, "jobs": ["barre", "led"] }`.

- [ ] **Step 1: Stichprobe vor der Änderung.** Mit Grep die Dateien unter `native/core/tests/golden/logic` suchen, die `jobs` enthalten. Für zwei davon (eine Funktion, die einen Track ergänzt, und `session`) `btg_logic_tests native\core\tests\golden\logic --show <Funktion> 0` in je eine Datei im Scratch-Ordner schreiben. Ebenso `btg_parity_tests ... --show <Track>` für einen Track mit Gitarre.

- [ ] **Step 2: Den Block „led“ schreiben.** Die Tracks entstehen aus `track-funk.json` wie im Block „style“: Akkordspur an, Stimme `{ "id": "sample", "variant": "guitar" }`, dazu `track["jobs"]["chords"]`. Drei Fassungen der Schlagworte, jede ersetzt `track["tags"]` ganz (alle anderen Kategorien leer): **Funk** `rhythm: ["funky"]`; **Ballade** `rhythm: ["straight"]`, `drums: ["halftime"]`; **Rock** `rhythm: ["straight"]`. Ereignisse vergleicht `same(a, b)`: gleiche Zahl, und je Ereignis gleich in `layer`, `t`, `midi`, `vel`, `dur`, `art`.

```cpp
// 1: an old track has the default
normalizeTrack(track-funk.json as it is).at("jobs").at("chords") == "barre"
// 2: led changes what the guitar strikes (funk, ballad)
!same(events(funk, "led"), events(funk, "barre"))   &&   !same(events(ballad, "led"), events(ballad, "barre"))
// 3: without effect (rock; keys in funk)
same(events(rock, "led"), events(rock, "barre"))   &&   same(events(funkWithEpiano, "led"), events(funkWithEpiano, "barre"))
// 4: one bar, one shape (funk: withRoot false; ballad: withRoot true): replay the chord events in their order.
//    prev is empty at the start and after a bar without a note of the chords; shape = nextShape(prev or startShape(chord), chord);
//    allowed = shapeTones(*shape, chord, withRoot); without a shape: allowed = chordVoicing(track, chord) and prev is empty again.
//    Every note of the chords in the chord event's bar from its beat on (up to the next chord event's beat in the same bar) has its midi in `allowed`.
// 5: the same replay holds with bars[1].chord = { "root": "F", "quality": "power" } (ballad) and builds without throwing
// 6: the same replay holds with a half-bar chord: bars[0].change = { "at": 2, "chord": { "root": "G", "quality": "maj" } } (ballad)
```

Der Block endet mit `led: %d of 6 checks wrong`. Die Wiederholung in 4 setzt „ein Takt ohne Ton der Akkordspur“ mit „die Akkordspur schweigt in diesem Teil“ gleich; passt das für einen Takt nicht, melden und nicht die Prüfung biegen.

- [ ] **Step 3:** Bauen. Erwartet: `led` scheitert an 1 (kein `jobs.chords`) oder der Bau an den fehlenden Funktionen.

- [ ] **Step 4: Umsetzen.**
  - `music.json` wie oben. In `parseTrack` bekommt `t.jobs` den Eintrag `{ "chords", "barre" }`.
  - `voiceChords` füllt jeden Takt. Nicht geführt (`!ledChords(track)`): `tones = chordVoicing(track, b.chord)`, `secondTones` ebenso für `b.second`. Geführt: der Griff des Takts aus dem vorigen (`nextShape`), der zweite Akkord eines geteilten Takts aus dem ersten; ohne vorigen Griff aus `startShape`; kein voriger Griff am Anfang und nach einem Takt, dessen Teil die Akkordspur nicht spielt (`!sec.plays("chords")`); `withRoot` ist `!track.tag("rhythm", "funky")`; gibt `nextShape` nichts, klingt `chordVoicing`, und der vorige Griff ist wieder leer.
  - `buildSong` ruft `voiceChords(bars, sections, track)`, bevor die Schichten laufen.
  - `playChords` nimmt `first` und `second` aus `b.tones` und `b.secondTones` und sein `tonesAt` aus der Kopfdatei; `chuck` nimmt `tonesAt(b, s)` statt `chordVoicing(track, chordAt(b, s))`.

- [ ] **Step 5:** `native\build.ps1 -NoApp`. Erwartet: `led: 0 of 6 checks wrong`, `shapes` und `style` unverändert, `btg_parity_tests` grün ohne `--accept`. Die Logiktests melden Abweichungen in den Funktionen, die Aufgaben ausgeben.

- [ ] **Step 6: Eingefrorene Logik annehmen.** Die Stichprobe aus Step 1 noch einmal mit `--show` schreiben und vergleichen: Der einzige Unterschied ist `"chords":"barre"` in `jobs`. Die Paritäts-Stichprobe ist gleich geblieben. Dann `btg_logic_tests native\core\tests\golden\logic --accept`; die genannten Funktionen kommen in die Commit-Nachricht. Bewegt sich in der Stichprobe mehr, nicht annehmen und melden.

- [ ] **Step 7: Commit** `feat(generator): the rhythm guitar leads its shapes where the chords' job says so`, mit der Liste der angenommenen Funktionen.

---

### Task 3: Die Auswahl im Akkordmodul

**Files:**
- Modify: `native/core/src/session.cpp` (`derived()`), `native/PROTOKOLL.md` (wo `derived()` und `jobs` beschrieben sind), `native/app/ui/jobs-panel.js`, `native/app/ui/app.css` (bei `.inst-job`), `native/app/ui/i18n/de.js`, `native/app/ui/i18n/en.js` (bei `ui.job.lead`)
- Test: `native/tests/ui/jobs-ui.spec.js`, eingefrorene Logikwerte (`session`)

**Interfaces:**
- Consumes: `layers.chords.jobs` und `track.jobs.chords` aus Task 2; `detail::guitarVariant`.
- Produces: `derived().usesJob`, ein Objekt mit einem Wahrheitswert je Schicht, die Aufgaben hat: `lead` und `percussion` immer `true`, `chords` genau dann, wenn die Stimme der Akkordspur `sample` mit einer Gitarren-Variante ist.

Texte, wörtlich:

| Schlüssel | Deutsch | Englisch |
|---|---|---|
| `ui.job.chords` | Griffe | Shapes |
| `job.chords.barre` | Barré | Barre |
| `job.chords.led` | geführt | led |
| `hint.job.chords` | Barré: jeder Akkord mit seinem festen Barré-Griff. Geführt: Jeder Griff entsteht aus dem vorigen, gemeinsame Töne bleiben liegen. Das wirkt, wo die Gitarre auf den hohen Saiten begleitet, etwa in Funk, Reggae und Country. Wo sie Grundton und Quinte spielt, wie im Rock und im Blues, ändert sich nichts. | Barre: every chord with its fixed barre shape. Led: each shape grows out of the one before, shared notes stay where they are. This works where the guitar comps on the high strings, as in funk, reggae and country. Where it plays root and fifth, as in rock and blues, nothing changes. |

- [ ] **Step 1: Tests in `jobs-ui.spec.js` schreiben und anpassen.**
  - Im ersten Test: `select[id^="job-"]` hat 3 statt 2 Einträge.
  - Neu, „Akkordmodul: Griffe nur mit Gitarre“: `#voice-chords` auf `sample/guitar` → `#job-chords` ist sichtbar, hat den Wert `barre`, die Werte `['barre', 'led']`, `label[for="job-chords"]` zeigt „Griffe“ und trägt `data-i18n-hint="hint.job.chords"`; `led` wählen, `answered` → `state.track.jobs.chords` ist `led` (gelesen wie `fromSession` in `holds.spec.js`); `#voice-chords` auf `sample/epiano` → `#job-chords` ist nicht sichtbar, `state.track.jobs.chords` bleibt `led`; zurück auf `sample/guitar` → sichtbar mit dem Wert `led`.
  - Neu, „die Auswahl ändert die Höhe des Akkordmoduls nicht“: die Höhe von `.instrument[data-layer="chords"]` ist mit `sample/guitar` und mit `sample/epiano` gleich, und die Auswahl überdeckt keinen Knopf (ihr Rechteck schneidet kein `.knob-cell` des Moduls).
  - Im Test des Stilwechsels: auch `#job-chords` behält `led` (Gitarre vorher wählen).
  - Im Test des Sprachwechsels: `label[for="job-chords"]` zeigt englisch „Shapes“ (Gitarre vorher wählen); `RAW_KEY` nimmt `hint` auf.
  - Neu, „ein Profil trägt die Wahl“: nach dem Muster eines Tests in `profiles.spec.js`, der eine Stimme speichert und lädt: `led` wählen, als Profil speichern, `barre` wählen, das Profil laden → `led`. Und: Ein Profil der Fassung 1 ohne `jobs.chords` (das Objekt `v1` in `profiles.spec.js`) lädt mit `barre`.

- [ ] **Step 2:** `npx playwright test -c native/tests/ui jobs-ui.spec.js`. Erwartet: Die neuen Tests scheitern (die Auswahl ist ohne Gitarre sichtbar, Texte fehlen).

- [ ] **Step 3: Umsetzen.**
  - `derived()`: `usesJob` neben `jobs`.
  - `jobs-panel.js` bleibt ohne Wissen über einzelne Schichten: Die Zeile einer Schicht (`.inst-job`) ist `hidden`, solange `session.derived.usesJob[layer]` falsch ist. Das Etikett bekommt `data-i18n-hint="hint.job.<Schicht>"`, wenn es den Text gibt (`t(key) !== key`).
  - `app.css`: `.inst-job[hidden] { display: none; }`. Im Akkordmodul liegt die Auswahl in Zeile 2 des Rasters über alle Spalten, Etikett und Auswahl nebeneinander in einer Zeile; die Zeilen 1, 3 und 4 bleiben, wo sie sind.
  - Die vier Texte in beide Sprachdateien.
  - `PROTOKOLL.md`: `usesJob` bei `derived()`, die Aufgabe der Akkordspur bei `jobs`.

- [ ] **Step 4: Eingefrorene Logik annehmen.** `native\build.ps1 -NoApp`; die Logiktests melden `session` (und was sonst `derived()` ausgibt). Stichprobe mit `--show` gegen die Datei aus Task 2, Step 6: Der einzige Unterschied ist `usesJob`. Dann `--accept`.

- [ ] **Step 5:** `npm test`, `npm run test:app`, `node native/tools/ui-check.mjs`, `node native/tools/page-check.mjs`. Erwartet: grün; wo eine Prüfung die Zahl der Aufgaben-Auswahlen oder die Aufgaben eines Songs wörtlich erwartet, dort nachziehen.

- [ ] **Step 6: Commit** `feat(ui): the chords' module chooses barre or led shapes when a guitar plays`.

---

### Task 4: Hörpaare, Übergabe, Gesamtlauf

**Files:**
- Modify: `native/tools/style-ab.mjs` (`trackFor`), `native/UEBERGABE.md`
- Create: `native/tools/shapes-ab.mjs`

**Interfaces:**
- Consumes: `trackFor`, `CASES` aus `style-ab.mjs`; `writeAbPage` aus `ab-page.mjs`; die Aktionen `setVoice` und `setJob`.
- Produces: `trackFor(bin, work, style, variant = 17, extra = [])`: `extra` sind weitere Aktionen (Texte wie die von `A(...)`), die nach den festen Schritten laufen. `node native/tools/shapes-ab.mjs <Ordner>` schreibt je Stil `<stil>-vorher.wav` (Barré) und `<stil>-nachher.wav` (geführt), `LIESMICH.txt` und die Seite mit `ab-open.cmd`.

- [ ] **Step 1: `shapes-ab.mjs` schreiben.** Stile `funk`, `dreamy`, `reggae`, `country`; beide Aufnahmen aus dem neuen Bau (`native/build/core/Release`), derselbe Song (Variante 17, 32 Takte), beide mit `setVoice { layer: 'chords', id: 'sample', variant: 'guitar' }`, „nachher“ dazu mit `setJob { layer: 'chords', job: 'led' }`. Sind die beiden WAV-Dateien eines Stils Byte für Byte gleich, bricht das Werkzeug mit dem Namen des Stils ab. `LIESMICH.txt` nennt je Stil Tonart, Tempo und Akkorde wie `style-ab.mjs`.

- [ ] **Step 2:** `node native/tools/shapes-ab.mjs .superpowers/shapes-ab`. Erwartet: acht WAV-Dateien, die Seite, kein Abbruch. Bricht es für einen Stil ab, ist dieser Stil kein Stil der hohen Saiten: aus der Liste nehmen, den Hinweistext aus Task 3 prüfen (er nennt Funk, Reggae, Country) und melden.

- [ ] **Step 3: `native/UEBERGABE.md` ergänzen:** was gebaut ist, wo Regeln und Weg stehen und wie eine Regel dazukommt (ein Eintrag in `shapeRules`), die Grenzen aus der Spec („Bekannte Grenzen“), die Setzungen, über die der Nutzer noch nicht geurteilt hat (Spec, „Meine Setzungen“), und wo die Hörpaare liegen.

- [ ] **Step 4: Gesamtlauf.** `native\run_tests.cmd`. Erwartet: alles grün, der Klangvergleich meldet keine Bewegung. Dann `npm test` und `npm run test:app`.

- [ ] **Step 5: Commit** `chore: listening pairs for led shapes, handover`. Danach dem Nutzer berichten: welcher Stand gebaut und geprüft ist, den vollständigen Pfad zu `ab-open.cmd`, und dass die Paare nach seinem Urteil gelöscht werden.
