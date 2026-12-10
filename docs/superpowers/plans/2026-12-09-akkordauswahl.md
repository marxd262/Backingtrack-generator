# Geführte Akkordauswahl mit Anhören: Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Wer einen Akkord anfügt oder ändert, bekommt eine Liste, die nach Musiktheorie führt (Farbe = Wirkung, Reihenfolge = Nähe, Erklärung beim Überfahren), und kann jeden Akkord und jede Folge anhören, bevor und nachdem er sie setzt.

**Architecture:** Die Regeln stehen im Kern (Tabellen in `music.json`, Code in einer neuen Datei `guide.cpp`) und antworten der Seite mit Gründen als Schlüssel samt Werten; die Seite setzt daraus Sätze aus ihren Texten in zwei Sprachen. Angehört wird über einen kurzen Vorschau-Track, den die Sitzung baut und den derselbe Weg spielt wie den Song (Erzeugung, Engine, Mischpult); die Uhr bekommt dafür ein Ende. Die Seite bekommt einen eigenen Baustein für die Liste und einen für die Vorschau.

**Tech Stack:** wie in den Plänen davor: C++20 im Kern (`native/core`), JUCE-Hülle (`native/app`), eine Seite aus einfachem JavaScript in der WebView2 (`native/app/ui`), Playwright gegen die echte App (`native/tests/ui`), Werkzeuge in Node (`native/tools`).

**Spec:** [docs/superpowers/specs/2026-12-09-akkordauswahl-design.md](../specs/2026-12-09-akkordauswahl-design.md) mit dem Anhang [2026-12-09-akkordauswahl-regeln.js](../specs/2026-12-09-akkordauswahl-regeln.js) (die Regeln als laufender Code und alle deutschen Sätze, Tabelle `TEXTS`), vom Nutzer am 2026-12-09 freigegeben. Wo Plan und Spec sich widersprechen, gilt die Spec, und der Widerspruch wird gemeldet.

**Zweig:** `feat/progression-editor` ab `develop` `9c21538`, im Arbeitsbaum `C:\dev\git\backingtrack-generator-starts` (der Hauptordner gehört dem Nutzer, der dort die App startet). Nichts wird zusammengeführt oder gepusht.

**Stand:** Erste Fassung (2026-12-09), nicht gegengelesen. Kein Task ist gelaufen.

## Einstieg

Wo was liegt, die Befehle, wie eine Aktion und ein Test im Kern gebaut sind: [2026-12-06-folgen-bausteine.md](2026-12-06-folgen-bausteine.md) („Einstieg für jemanden ohne Vorwissen“) und [2026-12-08-mehrere-folgen.md](2026-12-08-mehrere-folgen.md) („Einstieg“); wie die Seite sich zeichnet und wie Oberflächen-Tests laufen: [2026-12-07-panels.md](2026-12-07-panels.md) („Einstieg“). Zeilennummern dort sind älter; nach Namen suchen. Dazu für diesen Plan:

- **Die Folge bearbeiten** heute: `native/app/ui/progression-editor.js` (Chips, „+“, das Fenster `#add-pop` in `index.html` mit Grundton und Akkordart, „½ Takt“). Die Regeln: `addChord`, `removeChord` in der Tabelle der Aktionen von `native/core/src/session.cpp`; `chordOptions`, `allowedChords` in `track.cpp`.
- **Ein Takt** in `track.bars`: `{ "chord": { "root", "quality" }, "beats" }`, geteilt mit `"change": { "at", "chord" }`. Die Takte der Folge `i` sind ihr Abschnitt `track.progressions[i]` (`start`, `length`); ohne die Liste ist es die eine Folge.
- **Akkordarten:** `music.json` → `chords.<Art>` mit `symbol`, `on` (auf welchem Grundakkord `maj`, `min`, `dim` sie stehen darf), `intervals`. `colorChord(chord, color, key)` in `harmony.cpp` gibt die Art der Akkordfarbe; `romanDegree(key, chord)` die Stufe, wie die Akkordfelder sie zeigen.
- **Fragen an die Sitzung ohne Aktion:** Vorbild `chordDisplays` (Seite für eigene Tracks): Nachricht in der Schlange (`queued` in `native/app/PluginEditor.cpp`), Antwort als Ereignis mit `json`. Die Seite schickt mit `post(type, fields)` und hört mit `on(name, fn)` (`native/app/ui/session.js`).
- **Spielen:** `BackingtrackProcessor::playSession`, `everything`, `playFrom`, `stopTransport` in `native/app/PluginProcessor.cpp`; die Uhr `native/core/include/btg/transport.h`; die Meldung `engine` (30-mal je Sekunde) baut `timerCallback` in `PluginEditor.cpp`. Die Anzeigen des Songs folgen `position(at)`, und `at` ist nur dann die Uhr, wenn `sessionPlays` gesetzt ist.
- **Das Akkordinstrument:** `playChords` in `native/core/src/generator.cpp`; ein Track ohne Liedform läuft über `buildArrangement`, einer mit Liedform über die Teile (`resolveSection`).
- **Hinweise:** `native/app/ui/hints.js` (`data-i18n-hint`, `data-hint-text`). **Texte:** `native/app/ui/i18n/de.js` und `en.js`, `t(key, params)` ersetzt `{name}`; ein Test hält, dass beide Sprachen dieselben Schlüssel haben.
- **Tests der Seite** greifen über `native/tests/ui/chord-helpers.js` (`addChordByName`, `toOneChord`) und direkt auf `#add-btn`, `#add-roots`, `#add-qualities`, `#add-half`, `#progression button`: 19 Dateien unter `native/tests/ui` und `native/tools/page-check.mjs`, `shell-check.mjs` (mit `grep` suchen).

## Global Constraints

- Antworten an den Nutzer auf Deutsch; Commit-Nachrichten auf Englisch; Bezeichner und Kommentare im Kern, in der Hülle und in den Werkzeugen auf Englisch, Kommentare in `native/app/ui` und in den Tests der Seite auf Deutsch. Stil der Datei übernehmen.
- Nie nach `develop` zusammenführen, nie pushen. Umsetzer committen nicht; die leitende Sitzung committet nach ihrem Bericht.
- Quelltext mit dem Edit-Werkzeug ändern, nicht mit Skripten. Keine Änderung an `.github/workflows`. Kein `npm install` im Arbeitsbaum.
- Tests und Prüfungen dürfen die App nicht sichtbar starten: nur `native\build.ps1`, `npm run test:app`, `npx playwright test -c native/tests/ui <Datei>` und die Werkzeuge unter `native/tools`; `BTG_SHOW=1` nicht setzen, `native\start.cmd` nicht ausführen, kein Programm der App von Hand starten.
- Nach der letzten Änderung neu bauen und die Tests noch einmal fahren; ein Bericht nennt, welcher Stand gebaut und geprüft ist.
- **Nichts Altes ändert sich:** Die eingefrorenen Werte unter `native/core/tests/golden` bleiben ohne `--accept` gleich; neu sind nur neue Dateien und neue Fälle. Ein Track ohne das neue Feld der Vorschau erzeugt dieselben Ereignisse wie heute (Paritäts- und Klangvergleich unverändert).
- **Die Tabellen und Sätze kommen wörtlich aus dem Anhang:** Gruppen je Stufe, geliehene Akkorde, Punkte der Reihenfolge (`MODES`, `MARK_STEP`, `MOTION_SCORE`, `FLOW`) und die deutschen Texte (`TEXTS`).
- **Schlüssel der Gründe:** ein Schlüssel `K` des Anhangs heißt in der App `guide.K`; nur `mode.<Skalenart>` und `chord.<Art>` bleiben, wie sie sind (die gibt es schon). `chord.*`-Einträge des Anhangs sind nur für die Skizze und kommen nicht in die App.
- **Anhören ändert nichts:** kein Feld des Zustands, kein Schloss, keine Meldung, nichts gespeichert, die Stelle von „Los“ bleibt. Einzige Ausnahme: Ein laufender Song hält an wie mit „Stopp“ (samt dem, was „Stopp“ sich merkt).
- **Die Akkordfelder bleiben 49 × 44 px** und behalten ihre Farben. Die Liste ist dunkel wie `.lcd-list`. Jede Zeile der Liste und jede Taste ist mindestens 44 px hoch (`--target`); nichts scrollt waagerecht, auch nicht bei 360 px Breite.
- Ein gesperrtes Bedienelement sagt, warum. Keine Gruppe ist nur an der Farbe zu erkennen.
- Die Stufen schreibt `romanDegree` wie heute; die Namen von Tönen und Akkorden schreibt der Kern.
- Die Nachricht der Vorschau heißt `preview`, nicht `audition` (so heißt die Seite „Hörprobe“).

## Review Focus

1. **Doppelklick auf einen Akkord, während der Song läuft:** Der erste Klick hält den Song an und spielt den Akkord einmal, die Liste öffnet sich, nichts spielt doppelt, und nach dem Schließen läuft nichts von selbst weiter. „Los“ spielt danach den Song von seiner Stelle. Test in Task 6.
2. **Schnelle Klicks auf mehrere Akkorde oder Zeilen:** Jede Vorschau ersetzt die laufende; es klingt nie mehr als eine, am Ende die letzte; keine Taste bleibt auf „■“ stehen. Test in Task 4 (Hülle) und Task 5 (Liste).
3. **Tonart oder Skalenart ändert sich, während die Liste offen ist** (Tastenkürzel, ein geladenes Profil): Die Liste schließt sich; ein Kandidat der alten Tonart wird nicht übernommen (die Sitzung lehnt ihn ab, die Seite bleibt heil). Test in Task 5.
4. **Die Folge ist voll** (`MAX_CHORDS`): „Übernehmen“ beim Anfügen wird abgelehnt, die Liste schließt sich, und die Meldung `ui.progressionFull` wird angesagt wie heute. „½ Takt“ geht weiter, wenn der letzte Takt eine Hälfte frei hat. Test in Task 5.
5. **Die Sprache wechselt, während die Liste offen ist:** Titel, Wörter, Tasten und der Text des Hinweises stehen danach in der neuen Sprache; kein roher Schlüssel. Test in Task 5.

## Modellwahl

| Arbeit | Modell | Warum |
|---|---|---|
| Task 1 (Regeln im Kern) | Opus; Durchsicht Opus | viele Fälle, die Vorlage ist Code, die Prüfung eingefroren |
| Task 2 (Sitzung, Aktionen) und Task 3 (Vorschau-Track, Erzeugung, Uhr) | Opus; Durchsicht Opus | Regeln der Sitzung, eingefrorene Werte, Audio-Thread |
| Task 4 (Hülle) | Opus; Durchsicht Opus | Threads der Hülle, Reihenfolge der Nachrichten |
| Task 5 (Liste) und Task 6 (Folge) | Sonnet; Durchsicht Opus | Seite nach Skizze, dazu viele Tests umzuziehen |
| Task 7 (Läufe, Übergabe) | leitende Sitzung, Läufe als Hintergrundbefehl | Werkzeug-Aufrufe |
| Schlussdurchsicht über den Zweig ab `9c21538` | Fable | wie bisher |

## Tor und Zwischenstand

- **Zwischenstand nach Task 5:** Die Liste zum Anfügen ist benutzbar. Die leitende Sitzung legt dem Nutzer eine Kopie der gebauten App mit einem Schritt zum Starten hin (`.superpowers\try-editor\start.cmd`, eigener Speicherordner; sie startet sie nicht selbst) und sagt ihm, was zu hören und zu lesen ist. Die Arbeit läuft weiter.
- **Tor am Ende (Task 7):** sein Urteil zu den Wörtern nach Gehör und zum Klang von „einzeln“ und „in der Folge“. Nichts wird ohne sein Wort zusammengeführt.

---

### Task 1: Die Regeln im Kern

**Files:**
- Create: `native/core/src/guide.h`, `native/core/src/guide.cpp`, `native/tools/guide-golden.mjs`, `native/core/tests/golden/guide.json`
- Modify: `native/core/data/music.json` (neuer Abschnitt `guide`), `native/core/CMakeLists.txt` (die neue Quelle), `native/core/tests/test_logic.cpp` (Block „guide“)

**Interfaces:**
- Consumes: `diatonicChords`, `noteToPc`, `chordName`, `romanDegree`, `colorChord`, die Daten `modes` und `chords` (vorhanden).
- Produces (in `guide.h`, Namensraum `btg::detail`; ein Akkord ist `{ "root", "quality" }` oder `null`):

```cpp
// The candidates of a key for a place between two chords. loop: `after` is the progression's first chord. color: the song's chord colour or null.
// current: the chord that stands at the place (when one is changed), or null.
Json chordGuide(const Json& key, const Json& before, const Json& after, bool loop, const Json& color, const Json& current);
// true when { root, quality } is one of the key's candidates (in the key or from outside) with one of its kinds
bool guideOffers(const Json& key, const Json& chord);
```

Die Antwort von `chordGuide`:

```
{ "current": C | null, "inKey": [C…], "outside": [C…] }
C = { "root": "E", "base": "maj", "name": "E", "degree": "V", "group": "home" | "move" | "tension" | "outside",
      "words": [R…], "explain": [[R…]…], "here": false,
      "kinds": [ { "quality": "dom7", "name": "E7", "tones": ["E","G#","B","D"], "outside": [], "colour": false, "explain": [[R…]…] } ] }
R = { "key": "guide.step.stepDown", "params": { … } }
```

`params` fehlt, wo der Text keine Werte hat; ein Wert ist ein Text, eine Liste von Texten oder selbst ein `R`. `explain` sind bis zu drei Absätze (Schritt, Rolle, Danach), jeder eine Liste von Gründen. `here`: Grundton und Grundakkord gleichen denen von `current`. `colour`: die Art, die `colorChord` für den Grundakkord gibt (ohne `color` keine). `current` ist nur gesetzt, wenn an der Stelle ein Akkord steht, den die Regeln nicht kennen: `{ root, base, name, degree, group: "outside", words: [{ key: "guide.word.unknown" }], explain: [[{ key: "guide.role.unknown", params: { name } }]], here: true, kinds: [] }`.

**Was der Code tut** (alles Weitere steht im Anhang, Funktion für Funktion: `chordsOf`, `motion`, `common`, `score`, `words`, `stepReasons`, `roleReasons`, `nextReasons`, `typeOf`, `candidates`):
- Der Grundakkord eines Nachbarn oder von `current` ist der des Kandidaten mit demselben Grundton, auf dem seine Art stehen darf (zuerst in der Tonart, dann von außerhalb); gibt es keinen, zählt der Akkord als Gruppe „move“ von außerhalb mit dem ersten Grundakkord aus `chords.<Art>.on`. In den Gründen steht der Name des Nachbarn, wie er ist („Fmaj7 → E“).
- Die Reihenfolge rechnet mit den Punkten des Anhangs; `inKey` und `outside` sind je für sich geordnet, bei Gleichstand die niedrigere Stufe (die Dur-Dominante in Moll hat Stufe 4).

- [ ] **Step 1: Das Werkzeug für die eingefrorenen Erwartungen.** `native/tools/guide-golden.mjs` lädt den Anhang (`new Function('self', text)(g)`), rechnet seine Fälle und schreibt `native/core/tests/golden/guide.json`: `{ "cases": [ { "key", "before", "after", "loop", "sum" } ] }`. Fälle: jeder der zwölf Grundtöne aus `music.json` (`roots`) mit jeder Skalenart; `before` nichts und jeder Kandidat der Tonart (`chordsOf`: erst `inKey`, dann `outside`); `after` nichts (nur mit `loop: true`), `inKey[0]` und `inKey[3]` (je mit `loop` wahr und falsch). `sum` ist FNV-1a (32 Bit, hex, wie `native/core/tests/fnv.h`) über den kanonischen Text des Falls:
  - eine Zeile je Kandidat in der Reihenfolge der Liste, erst `inKey`, dann `outside`: `<Tonhöhe 0–11> <Grundakkord> <Gruppe> | <Wörter> | <Absätze>`, und nur in den Fällen ohne `before` und ohne `after` dahinter ` | <Akkordarten>`;
  - ein Grund: `key(name=wert,…)` mit den Werten nach Namen sortiert, der Schlüssel schon als Schlüssel der App (`guide.…`); ein Grund als Wert in derselben Form; Wörter und die Gründe eines Absatzes mit `+` verbunden, Absätze mit `/`;
  - ein Ton als seine Tonhöhe (Werte `fromRoot`, `toRoot`, `tone`, `third`, `fifth`, `tonicNote`, `root` und die Einträge von `tones`), ein Akkordname als Tonhöhe des Grundtons und der Rest des Namens (Werte `from`, `to`, `name`, `tonic`, `target`, `chord`); Listen mit Leerzeichen;
  - eine Akkordart: `<Art>:<Tonhöhen ihrer Töne>:<Tonhöhen der fremden Töne>:<Absätze>`, Arten mit `;` verbunden.
  
  `--show <Nummer>` druckt den kanonischen Text eines Falls, `--self-test` prüft mit `assert` die Form an zwei festen Fällen (a-Moll ohne Nachbarn; a-Moll nach F vor Am). Stufen, `here`, `colour` und `current` sind nicht Teil der Summe.
- [ ] **Step 2: Werkzeug laufen lassen.** `node native/tools/guide-golden.mjs --self-test`, dann `node native/tools/guide-golden.mjs`. Erwartet: die Datei mit rund 3 800 Fällen.
- [ ] **Step 3: Der Test, der scheitert.** Block „guide“ in `test_logic.cpp` (die Datei liegt wie `blocks-order.json` einen Ordner über den eingefrorenen Dateien). Er baut zu jedem Fall der Datei den kanonischen Text aus `chordGuide(key, before, after, loop, null, null)` und vergleicht die Summe; bei einer Abweichung nennt er die Nummer des Falls und druckt seinen kanonischen Text (zum Vergleich mit `--show`). Dazu von Hand, mit den Werten der Spec:
  - a-Moll, davor F, danach Am, `loop`: `inKey` in der Reihenfolge E, Em, Am, C, G, Dm, F, Bdim; `outside` Bb, D. Wörter: E `guide.word.tension`; Em `guide.word.tension` + `guide.word.soft`; Am `guide.word.home`; C `guide.word.home` + `guide.word.brighter`; G `guide.word.move`; Dm `guide.word.move` + `guide.word.darker`; F `guide.word.stays`; Bdim `guide.word.awkward`; Bb `guide.word.borrowed.flatTwo`; D `guide.word.borrowed.dorianSixth`.
  - derselbe Fall, die Erklärung von E: `[[guide.step.stepDown{from: "F", to: "E", stay: guide.stay.none}], [guide.borrowed.lead{name: "E", third: "G#", tonicNote: "A", tonic: "Am"}], [guide.next.loop{to: "Am", tail: guide.tail.resolves}]]`; von C: `guide.step.fifthUp{from: "F", to: "C", fromRoot: "F", toRoot: "C"}`, `guide.role.relatedBrighter{name: "C", tonic: "Am", tones: ["C","E"]}`, `guide.next.loop{to: "Am", tail: guide.tail.third}`.
  - a-Moll, davor Am, danach Am, `loop`: Dm, G, E, F, Em, C, Bdim, Am; `outside` D, Bb.
  - a-Moll, davor E, ohne danach: Am zuerst mit `guide.word.resolves` und der Rolle `guide.role.tonic{name: "Am", key: guide.keyName{root: "A", mode: mode.minor}}` + `guide.role.resolved{from: "E"}`.
  - a-Moll ohne Nachbarn: Am, C, Dm, E, F, G, Em, Bdim; die Erklärung von Am hat einen Absatz.
  - C-Dur, davor F, danach C, `loop`: G, Em, C, Am, Dm, F, Bdim; `outside` D, Bb, Ab, Fm; G: `guide.role.tension{name: "G", tonic: "C"}` + `guide.role.pullLead{tone: "B", tonicNote: "C"}`; Fm: `guide.step.sameRoot{from: "F", to: "Fm"}` und `guide.borrowed.minorFour{name: "Fm", third: "Ab", fifth: "G"}`.
  - die prägende Stufe: D-Dorisch nach Dm: G zuerst, Wörter `guide.word.move` + `guide.word.typical{adj: guide.adj.dorian}`, Rolle `guide.role.move{name: "G", tonic: "Dm"}` + `guide.role.mark{tone: "B", mode: mode.dorian}`; E-Phrygisch nach Em: F mit `guide.role.tension{name: "F", tonic: "Em"}` + `guide.role.pullRoot{tonicNote: "E"}` + `guide.role.markThis{mode: mode.phrygian}`; F-Lydisch nach F: G mit `guide.role.mark{tone: "B", mode: mode.lydian}`; G-Mixolydisch nach G: F mit `guide.role.mark{tone: "F", mode: mode.mixolydian}`.
  - ein Nachbar mit Akkordart: a-Moll, davor `{F, maj7}`, danach Am: dieselbe Reihenfolge wie nach F; die Erklärung von E beginnt mit `guide.step.stepDown{from: "Fmaj7", to: "E", …}`.
  - ein Nachbar, den die Tonart nicht kennt: a-Moll, davor `{A, dom7}`, ohne danach: Dm, C, E, G, Em, F, Am, Bdim; Dm: `guide.step.fifthDown{from: "A7", to: "Dm", fromRoot: "A", toRoot: "D"}`; Am: `guide.step.sameRoot{from: "A7", to: "Am"}`.
  - Akkordarten in a-Moll: E hat `maj, aug, sus2, sus4, power, dom7, maj7, maj6, add9, dom9`; fremde Töne bei `sus2` (F#), `maj7` (D#), `maj6` (C#), `add9` (F#), `dom9` (F#); E7: Töne E G# B D, zweiter Absatz `guide.fits.same{chord: "E"}`, dritter `guide.fits.dominant{tonic: "Am"}`; F7 fremd Eb, Fmaj7 `guide.fits.all`; Am6 fremd F#; B5 (auf Bdim) fremd F#; der erste Absatz jeder Art ist `guide.kind.head{name, kind: chord.<Art>, tones}` + `guide.sound.<Art>`.
  - `colour`: a-Moll mit Farbe `sevenths`: an E die Art `dom7`, an F `maj7`, an Am `min7`, an Bdim `m7b5`; ohne Farbe keine.
  - `here` und `current`: `current` `{F, maj7}` setzt `here` an der Zeile F und lässt `current` leer; `current` `{A, dom7}` gibt die Zeile oben wie beschrieben (Name „A7“), und keine andere Zeile hat `here`.
  - `guideOffers` in a-Moll: ja für `{E, dom7}`, `{E, min7}` (Em ist Kandidat), `{D, maj}` (von außerhalb), `{B, power}`; nein für `{A, dom7}` (A-Dur ist kein Kandidat), `{F, min}` und `{F, min7}` (F-Moll ist keiner), eine Art, die es nicht gibt, einen Grundton, der kein Ton ist, und `null`.
- [ ] **Step 4: Scheitern sehen.** `powershell -NoProfile -ExecutionPolicy Bypass -File native/build.ps1`, dann `native\build\core\Release\btg_logic_tests.exe native\core\tests\golden\logic`. Erwartet: Der Bau scheitert an `chordGuide` (nicht deklariert).
- [ ] **Step 5: `guide` in `music.json` und `chordGuide`, `guideOffers` in `guide.cpp`.** Der Abschnitt trägt je Skalenart `type`, die Gruppen der sieben Stufen, die prägende Stufe und den prägenden Ton der Tonleiter, die geliehenen Akkorde der Tonart (`extra` des Anhangs) und die von außerhalb (je Stufe, Halbtöne, Grundakkord, Gruppe, `why`), dazu die Punkte der Reihenfolge. Kein Wert steht im Code.
- [ ] **Step 6: Bestehen sehen.** Bauen, `btg_logic_tests` wie oben: Block „guide“ ohne Befund, alle eingefrorenen Fälle unverändert, kein `--accept`. `ctest` im Ordner `native\build`: alle bestehen.
- [ ] **Step 7: Bericht.** Geänderte Dateien, die Zahl der Fälle, die Ausgabe der Läufe. Die leitende Sitzung committet.

---

### Task 2: Die Sitzung: die Liste für eine Stelle, ändern, eine Hälfte entfernen

**Files:**
- Modify: `native/core/include/btg/session.h`, `native/core/src/session.cpp`, `native/core/tests/test_logic.cpp` (Block „guide session“), `native/PROTOKOLL.md` (Abschnitt 3: die Aktionen; Abschnitt 4: die neue Frage)

**Interfaces:**
- Consumes: `chordGuide`, `guideOffers` aus Task 1.
- Produces:

```cpp
// btg::Session: the guided chord choice for a place of a progression (PROTOKOLL.md section 4). requestJson: { "progression"?: int, "at"?: int | null,
// "half"?: 0 | 1, "addHalf"?: bool }. Empty for a request that is not valid. Never throws.
std::string chordGuide(const std::string& requestJson) const;
```

Die Antwort ist die von Task 1, dazu `"progression"`, `"at"` (oder `null`), `"half"` (oder `null`), `"before"` und `"after"` (die Namen der Nachbarn, wie sie stehen, oder `null`) und `"loop"`.

Aktionen (Felder wie bei `addChord`; `progression` fehlt: 0):

| Aktion | Felder | Gültig | Wirkung |
|---|---|---|---|
| `addChord` | wie heute | wie heute, aber Grundton und Art müssen `guideOffers` genügen (statt `chordOptions`) | wie heute |
| `replaceChord` | `index`, `half`? (0, 1), `root`, `quality` | der Takt gibt es; `half` nur an einem geteilten Takt und dort Pflicht; der Akkord genügt `guideOffers` oder ist der, der dort steht | ersetzt den Akkord (die Hälfte); Takt, Schläge und die andere Hälfte bleiben; setzt `held.chords`, startet einen laufenden Song an seiner Stelle neu; derselbe Akkord wie vorher: gar nichts (kein Schloss, kein Neustart, keine Merker) |
| `removeChord` | `index`, `half`? | wie heute; `half` nur an einem geteilten Takt | mit `half`: diese Hälfte geht, die andere füllt den Takt; ohne: wie heute |

**Die Nachbarn** (Spec, Abschnitt 2):

| Stelle | davor | danach | `loop` |
|---|---|---|---|
| anfügen (`at` fehlt) | der letzte Akkord der Folge (bei geteiltem Takt dessen zweiter) | der erste Akkord der Folge | ja |
| anfügen mit `addHalf` (nur wenn der letzte Takt eine Hälfte hat und nicht geteilt ist) | der Akkord des letzten Takts | der erste | ja |
| ändern, Takt `k` ganz | der letzte Akkord von Takt `k−1` (für `k` = 0 der letzte der Folge) | der erste Akkord von Takt `k+1` (für den letzten Takt der erste der Folge) | nur am letzten Takt |
| ändern, `half` 0 | wie beim ganzen Takt | die zweite Hälfte desselben Takts | nein |
| ändern, `half` 1 | die erste Hälfte desselben Takts | wie beim ganzen Takt | nur am letzten Takt |
| die Folge hat nur diesen einen, ungeteilten Akkord | nichts | nichts | nein |

`current` ist beim Ändern der Akkord der Stelle, `color` der Zustand `chordColor`.

- [ ] **Step 1: Der Test, der scheitert.** Block „guide session“ nach dem Vorbild „code session“ (`fresh()`, `act`, `state`, `bars`). Eine Sitzung in a-Moll mit einer Folge Am, F, C, G als Dreiklänge (über Aktionen gebaut; der Block sagt, wie). Geprüft, mit `chordGuide` als geparstem JSON:
  - `{}` (anfügen): `before` „G“, `after` „Am“, `loop` wahr, `at` und `half` `null`.
  - `{at: 0}`: `before` „G“, `after` „F“, `loop` falsch; die Zeile Am hat `here`.
  - `{at: 3}`: `before` „C“, `after` „Am“, `loop` wahr.
  - nach `setChordColor` mit `sevenths`: `{at: 1}`: die Zeile F hat `here`, und unter ihren Arten hat genau `maj7` `colour`.
  - Folge Am │ F G │ C (zweiter Takt geteilt): `{at: 1, half: 0}`: `before` „Am“, `after` „G“, `loop` falsch; `{at: 1, half: 1}`: `before` „F“, `after` „C“; `{at: 1}` ohne `half`: leer.
  - `{addHalf: true}` bei ungeteiltem letzten Takt: `before` der letzte Akkord, `after` „Am“; bei geteiltem letzten Takt und in 3/4: leer.
  - Folge mit einem Akkord: `{at: 0}`: `before` und `after` `null`, die Liste in der Reihenfolge Am, C, Dm, E, F, G, Em, Bdim.
  - ungültig (je leer): `progression` 5, `at` 99, `at` −1, `half` 2, `half` an einem ungeteilten Takt, kein JSON.
  - `replaceChord {index: 1, root: "E", quality: "dom7"}`: Takte Am, E7, C, G; `held.chords` der Folge wahr; ihre Zahl zeigt `*`. Derselbe Akkord noch einmal: `apply` gibt keine Merker, der Zustand ist Zeichen für Zeichen derselbe.
  - `replaceChord` mit `{D, maj}` (von außerhalb): genommen. Mit `{A, dom7}`: abgelehnt, nichts ändert sich. An einer Stelle, an der `{A, dom7}` schon steht (eine Zahl mit der Würze `secondaryDominant` baut in a-Moll eine Zwischendominante; der Test nennt Zahl und Akkord), mit demselben Akkord: gültig und ohne Wirkung; `chordGuide` dort gibt `current` mit `here`.
  - `replaceChord` an einem geteilten Takt: `half: 1` ersetzt nur den zweiten Akkord, `half: 0` nur den ersten, ohne `half` abgelehnt; an einem ungeteilten mit `half` abgelehnt.
  - `removeChord {index: 1, half: 0}` an „F G“: der Takt ist G; `half: 1`: F; ohne `half`: F (wie heute). Am einzigen Takt, geteilt: beide Hälften gehen einzeln.
  - `addChord {root: "D", quality: "maj"}`: genommen (heute abgelehnt); `{A, dom7}` abgelehnt.
- [ ] **Step 2: Scheitern sehen.** Bauen; erwartet: `chordGuide` ist kein Mitglied von `Session`.
- [ ] **Step 3: `Session::chordGuide`, `replaceChord`, `removeChord` mit `half`, `addChord` über `guideOffers`.** Die Aktion steht in der Tabelle der Aktionen neben `addChord`; `replaceKey` bleibt für sie leer.
- [ ] **Step 4: Bestehen sehen.** Bauen, `btg_logic_tests`: beide neuen Blöcke ohne Befund, die eingefrorenen Sitzungsfälle (`session.json`) ohne `--accept` unverändert. `ctest`: alle bestehen.
- [ ] **Step 5: `PROTOKOLL.md`.** Die drei Aktionen in der Tabelle von Abschnitt 3, die Frage und ihre Antwort (alle Felder, die Tabelle der Nachbarn) in Abschnitt 4.
- [ ] **Step 6: Bericht.** Die leitende Sitzung committet.

---

### Task 3: Der Vorschau-Track, der eine Anschlag, das Ende der Uhr

**Files:**
- Modify: `native/core/include/btg/session.h`, `native/core/src/session.cpp`, `native/core/src/generator.cpp` (und `generator_internal.h`, wo `Track` steht), `native/core/include/btg/transport.h`, `native/core/tests/test_logic.cpp` (Block „preview track“), `native/core/tests/test_engine.cpp`, `native/PROTOKOLL.md` (Abschnitt 4)

**Interfaces:**
- Consumes: `guideOffers` (Task 1), die Stellen und Hälften wie in Task 2.
- Produces:

```cpp
// btg::Session: the track of a preview (for Engine::setTrack), built from the session's song. requestJson: { "kind": "chord" | "progression",
// "progression"?: int, "at"?: int | null, "half"?: 0 | 1, "addHalf"?: bool, "chord"?: { "root", "quality" }, "band"?: bool }.
// Empty for a request that is not valid. Changes nothing. Never throws.
std::string previewTrack(const std::string& requestJson) const;

// btg::Transport: with endBeats > startBeats the clock stops when it reaches endBeats (the block is cut there, playing() is false after it)
void play(double startBeats, double bpm, double leadSeconds = 0.0, double endBeats = 0.0);
```

Im Track: das neue Feld `"strum": true`. Mit ihm schlägt das Akkordinstrument in jedem Takt auf der Eins den ganzen Akkord an (alle Töne von `chordVoicing`, mit `strum`-Angabe wie beim Anschlag „mix“, Anschlagstärke 0,8 ohne Zufall) und hält ihn bis zum Ende des Takts; sonst erzeugt es nichts.

**Der Vorschau-Track:** `key`, `bpm`, `meter`, `tags`, `voices`, `timbre`, `jobs`, `seed`, `variety` wie `track()`; keine `progressions`; `length` = Zahl seiner Takte; dazu:

| `kind` | Takte | `layers` | `strum` | Liedform |
|---|---|---|---|---|
| `chord` | ein Takt mit einem Akkord: `chord`, sonst der Akkord der Stelle (`at`, bei geteiltem Takt `half`) | nur `chords` an | `true` | ein Teil `verse` |
| `progression` | die Takte der Folge; mit `chord` an der Stelle ersetzt (`at`, `half`) oder angefügt (`at` fehlt: ein neuer Takt; mit `addHalf` in die zweite Hälfte des letzten) | `band` wahr: wie `state().track.layers`; sonst nur `chords` an | fehlt | ein Teil nach der Regel unten |

**Der eine Teil der Liedform** (Spec, Abschnitt 4): so lang wie der Track; `transition` `none`, `crash` `false`; Typ und, wo der Teil sie trägt, `level`, `density`, `attack` vom ersten Teil der Liedform des Songs, der diese Folge spielt und `verse`, `chorus` oder `bridge` ist; gibt es keinen oder hat der Song keine Liedform: der Typ zum Buchstaben (0 `verse`, 1 `chorus`, 2 `bridge`) ohne eigene Werte. `feel` wie in der Liedform des Songs, sonst die Vorgaben.

Gültig: `kind` bekannt; die Folge und die Stelle gibt es (Regeln von Task 2); `chord` genügt `guideOffers` oder ist der Akkord, der an der Stelle steht; `kind: chord` ohne `chord` braucht eine Stelle; `kind: progression` mit `chord` und ohne `at` darf die Folge über `MAX_CHORDS` hinaus um diesen einen Takt verlängern (nur zum Anhören).

- [ ] **Step 1: Die Tests, die scheitern.**
  - `test_logic.cpp`, Block „preview track“, an der Sitzung aus Task 2 (a-Moll, Am F C G), mit Liedform und ohne:
    - `{kind: "chord", chord: {root: "E", quality: "dom7"}}`: ein Takt E7, `strum` wahr, `layers` nur `chords`, `length` 1, keine `progressions`.
    - `{kind: "chord", at: 1}`: ein Takt F. An „F G“ mit `half: 1`: ein Takt G, ungeteilt.
    - `{kind: "progression", band: true}`: die vier Takte, `layers` wie der Zustand (der Test schaltet vorher das Pad mit der Aktion aus, die eine Schicht schaltet: im Vorschau-Track ist `pad` aus, die anderen an), kein `strum`.
    - `{kind: "progression", band: false}`: `layers` nur `chords`.
    - `{kind: "progression", chord: {E, dom7}}`: fünf Takte, der letzte E7; mit `at: 1`: vier Takte, der zweite E7; mit `addHalf`: vier Takte, der letzte geteilt mit E7.
    - die Liedform: Song mit Liedform, Folge 1 (B): der Teil hat Typ, `level`, `density`, `attack` des ersten Refrains, `transition` `none`, `crash` `false`, `bars` = Länge; Folge 0 in einem Song, dessen erster Teil ein Intro ist: der Typ ist der der ersten Strophe; Song ohne Liedform: `verse`; Folge 2 ohne Bridge im Song: `bridge`.
    - ungültig (je leer): `kind` fehlt, `chord` `{A, dom7}`, Stelle wie in Task 2.
    - `state()`, `track()`, `profiles()` und alles Gespeicherte sind vor und nach jedem Aufruf Zeichen für Zeichen gleich.
    - jeder Vorschau-Track dieses Blocks ist gültig (`validateTrack`) und lässt sich bauen (`buildSong` wirft nicht), in jedem der neun Stile.
  - `test_engine.cpp`:
    - der eine Anschlag: `buildSong` eines `strum`-Tracks mit einem Takt Am in 4/4 gibt nur Ereignisse der Schicht `chords`, alle auf Schlag 0 des Takts, so viele wie `chordVoicing` Töne hat, jedes so lang wie der Takt.
    - derselbe Track ohne `strum` erzeugt, was er heute erzeugt (die Paritätsprüfung bleibt unverändert grün).
    - „Akkorde“ über mehr als acht Takte: ein Vorschau-Track mit zwölf Takten, dem Schlagwort `buildsSlowly` und nur `chords` an hat in jedem Takt Ereignisse der Schicht `chords`.
    - die Uhr: `play(0, 120, 0, 8)` und `advance` in Blöcken von 512 Frames bei 48 kHz: Der letzte Block ist an Schlag 8 geschnitten, danach ist `playing()` falsch und `beats()` nicht über 8; `play` ohne Ende läuft wie heute; ein neues `play` löscht ein altes Ende; ein Ende in einer Schleife (`setLoop`) gilt nicht (die Schleife gewinnt).
- [ ] **Step 2: Scheitern sehen.** Bauen; erwartet: `previewTrack` und der vierte Parameter von `play` fehlen.
- [ ] **Step 3: `Transport::play` mit Ende, `strum` in der Erzeugung, `Session::previewTrack`.** Das Ende wird wie `startBeats_` vor dem Zähler `starts_` geschrieben. `strum` ist ein Feld des Tracks wie `jobs` (gelesen, wo `Track` aus JSON entsteht) und wird von `validateTrack` als Wahrheitswert geduldet.
- [ ] **Step 4: Bestehen sehen.** Bauen; `btg_logic_tests`, `btg_engine_tests`, `ctest` (auch `parity` und die Klangwerte): alle bestehen, nichts neu angenommen.
- [ ] **Step 5: `PROTOKOLL.md`.** `previewTrack` mit seiner Tabelle und der Regel des einen Teils in Abschnitt 4; das Feld `strum` beim Track.
- [ ] **Step 6: Bericht.** Die leitende Sitzung committet.

---

### Task 4: Die Hülle fragt und spielt vor

**Files:**
- Modify: `native/app/PluginProcessor.h`, `native/app/PluginProcessor.cpp`, `native/app/PluginEditor.cpp`, `native/app/ui/app.js` (die Seite liest `preview` der Meldung `engine`), `native/PROTOKOLL.md` (Abschnitt 7)
- Create: `native/tests/ui/preview.spec.js`

**Interfaces:**
- Consumes: `Session::chordGuide`, `Session::previewTrack`, `Transport::play` mit Ende.
- Produces (Nachrichten der Seite, beide in der Schlange `queued`):

| Nachricht | Felder | Antwort |
|---|---|---|
| `chordGuide` | `json` (die Frage aus Task 2), `seq` | Ereignis `chordGuide` mit `seq` und `json` (die Antwort; leer bei ungültiger Frage) |
| `preview` | `json` (die Frage aus Task 3), `seq` (ganze Zahl ab 1) | keine; die Meldung `engine` trägt `preview: seq`, solange diese Vorschau spielt, und ihr `beats` ist dann der Ort in der Vorschau (daraus rechnet die Seite den Takt, der klingt; das ist das „nennen ihren Takt“ der Spec) |

Was `preview` tut, in dieser Reihenfolge: Spielt der Song der Sitzung, hält es ihn an wie die Nachricht `stop` (samt deren Antwort an die Seite). Dann holt es den Vorschau-Track (leer: nichts weiter), gibt der Engine Feinwerte, Track, Klang und Mischpult wie `everything`, mit den Schichten des Vorschau-Tracks statt denen des Zustands (stumm ist, was dort aus ist), merkt sich `seq` und startet die Uhr bei 0 mit dem Vorlauf von heute und dem Ende `engine.lengthBeats()`. `sessionPlays` bleibt falsch, die Marke `cursor` unberührt.

Was eine Vorschau beendet: ihr Ende (die Uhr steht), die Nachricht `stop`, eine neue `preview`, `playSession`, und jede Aktion, deren Antwort Ereignisse oder einen Neustart verlangt. Danach fehlt `preview` in `engine`. Das nächste `playSession` spielt den Song wie immer.

**Die Seite:** Solange die Meldung `engine` `preview` trägt, gilt der Song als stehend: Die Spieltaste zeigt „Los“, die Taktzeile und die Anzeigen laufen nicht, obwohl `playing` wahr ist. Mehr tut die Seite in diesem Task nicht mit der Vorschau.

- [ ] **Step 1: Die Tests, die scheitern.** `native/tests/ui/preview.spec.js` gegen die echte App (stumm, unsichtbar wie alle), die Nachrichten direkt geschickt (`page.evaluate` mit `post` aus `session.js`), die Meldungen `engine` mitgeschrieben:
  - `chordGuide` für die Stelle „anfügen“: Die Antwort kommt mit derselben `seq`, ihr `json` hat `inKey`, `outside`, `before`, `after`; eine ungültige Frage gibt ein leeres `json`.
  - `preview` eines Akkords im Stand: `engine.preview` ist die `seq`, `playing` wahr, nach dem einen Takt (Tempo des Songs) `playing` falsch und `preview` weg; `peaks.chords` war über 0, die anderen Schichten 0.
  - das Akkordinstrument ist im Song aus (mit der Aktion, die eine Schicht schaltet): Die Vorschau eines Akkords klingt trotzdem (`peaks.chords` über 0); danach ist die Schicht im Zustand weiter aus.
  - `preview` einer Folge mit `band: true`: mehrere Schichten haben Pegel; mit `band: false` nur `chords`.
  - der Song läuft: `preview` hält ihn an (die Seite bekommt die Antwort des Stopps, „Los“ steht wieder da), die Vorschau spielt; nach ihrem Ende läuft nichts; die Anzeige des Takts stand während der Vorschau (keine neue Meldung `position` mit anderem Takt); `playSession` danach spielt den Song ab seiner Marke.
  - Zustand: `state()` vor und nach einer Vorschau im Stand ist gleich, und im Ordner des Tests ist keine Datei neu oder geändert.
  - drei `preview` schnell nacheinander (drei Akkorde): Am Ende trägt `engine.preview` die dritte `seq`, dann nichts; es gab nie zwei zugleich (jede Meldung trägt höchstens eine).
  - `stop` während einer Vorschau: `playing` falsch, `preview` weg.
  - eine Aktion, die die Folge ändert (`addChord`), während einer Vorschau: Die Vorschau endet; `playSession` danach spielt die geänderte Folge.
  - eine eben gewählte andere Stimme des Akkordinstruments und gleich `preview`: Die Vorschau wartet in der Schlange und klingt mit der neuen Stimme (die Meldung `voices` nennt sie bereit, bevor `engine.preview` kommt).
- [ ] **Step 2: Scheitern sehen.** `npx playwright test -c native/tests/ui preview`: Die Tests scheitern (keine Antwort, kein `preview` in `engine`).
- [ ] **Step 3: Die beiden Nachrichten, der Zustand der Vorschau im Prozessor, `preview` in der Meldung `engine`.**
- [ ] **Step 4: Bestehen sehen.** `native\build.ps1`, dann `npx playwright test -c native/tests/ui preview` und `npx playwright test -c native/tests/ui play-page pages start`: alle bestehen.
- [ ] **Step 5: `PROTOKOLL.md`, Abschnitt 7.** Beide Nachrichten, das Feld `preview` der Meldung `engine`, was eine Vorschau beendet.
- [ ] **Step 6: Bericht.** Die leitende Sitzung committet.

---

### Task 5: Die Liste zum Anfügen

**Files:**
- Create: `native/app/ui/chord-guide.js`, `native/app/ui/preview.js`, `native/tests/ui/chord-guide.spec.js`, `native/tests/unit/guide-texts.test.js`
- Modify: `native/app/ui/index.html` (der Inhalt von `#add-pop`), `native/app/ui/app.css`, `native/app/ui/hints.js`, `native/app/ui/i18n/de.js`, `native/app/ui/i18n/en.js`, `native/app/ui/progression-editor.js`, `native/app/ui/layout-state.js`, `native/app/ui/app.js`, `native/tests/ui/chord-helpers.js`, `native/tests/unit/layout-state.test.js` (wo sie heißt), die Tests, die das alte Fenster anfassen
- Delete: `native/tests/ui/chord-picker.spec.js` (ersetzt)

**Interfaces:**
- Consumes: die Nachrichten `chordGuide` und `preview` (Task 4), die Form der Antwort (Task 1 und 2), `addChord`.
- Produces:

```js
// preview.js: die Vorschau der Seite. Jede neue ersetzt die laufende.
export function preview(fields)          // schickt `preview` mit der Frage aus Task 3, gibt ihre seq zurück
export function stopPreview()            // schickt `stop`, wenn eine Vorschau läuft
export function onPreview(fn)            // fn({ seq, beats }) solange eine spielt, fn(null) wenn sie endet
export const previewBand = () => …       // true: Band, false: Akkorde (aus dem Gedächtnis der Seite)
export function setPreviewBand(band)

// chord-guide.js: die Liste. Sie gehört zu #add-pop.
export function initChordGuide()
export function openGuide({ progression, at = null, half = null, anchor })   // at null: anfügen
```

`layout-state.js` bekommt das Feld `preview` (`'band'` oder `'chords'`, Vorgabe `'band'`, ungültige Werte fallen auf die Vorgabe).

Für die Tests feste Namen: `#add-pop` (die Liste), `.guide-row` mit `data-root` und `data-base`, `.guide-more` („Art“), `.guide-kind` mit `data-quality`, `#guide-line`, `#guide-hear`, `#guide-hear-all`, `#guide-take`, `#add-half`, die Wahltasten des Schalters `input[name="guide-band"]` mit den Werten `band` und `chords`.

**Die Texte:** Jeder Eintrag von `TEXTS` des Anhangs außer `chord.*`, `mode.*` kommt wörtlich nach `de.js` als `guide.<Schlüssel>`; `en.js` bekommt dieselben Schlüssel in Englisch. Dazu die Texte der Bedienelemente (Deutsch wie in der Skizze):

| Schlüssel | Deutsch |
|---|---|
| `guide.title.add` | Nächster Akkord nach {chord} |
| `guide.order` | Oben steht, was nach {chord} am nächsten liegt. |
| `guide.orderNone` | Der einzige Akkord der Folge: die Reihenfolge ist die der Tonleiter. |
| `guide.outside` | von außerhalb der Tonart |
| `guide.kinds` / `guide.kindsOf` | Art / andere Akkordart für {chord} |
| `guide.kindOutside` | bringt einen Ton von außerhalb der Tonleiter mit |
| `guide.kindColour` | passt zur Akkordfarbe des Songs |
| `guide.line` | Folge: |
| `guide.hear` / `guide.hearAll` / `guide.stop` | ▶ Akkord / ▶ In der Folge / ■ Stopp |
| `guide.take` | Übernehmen |
| `guide.pickFirst` | Erst einen Akkord in der Liste wählen. |
| `guide.band` / `guide.chordsOnly` | Band / Akkorde |
| `guide.bandHint` | Was beim Anhören einer Folge spielt: die ganze Band wie im Song oder nur das Akkordinstrument. Ein einzelner Akkord klingt immer allein. |
| `hint.chords` (geändert) | Die Akkorde der Folge, ein Feld je Takt. + fügt einen an. Unter dem Namen steht die Stufe in der Tonart. |

Die Schlüssel `ui.addRoot`, `ui.addQuality`, `ui.addChordKind` entfallen mit dem alten Fenster.

**Wie die Liste sich verhält** (Spec, Abschnitt 5; die Skizze `.superpowers/sketch-editor/index.html` zeigt es):
- „+“ öffnet sie an seiner Stelle wie heute `#add-pop` (Popover, an der Taste verankert). Sie fragt mit `chordGuide`; bis die Antwort da ist, steht nichts Halbes da.
- Kopf: Titel, die Legende der vier Gruppen (jede mit Hinweis `guide.group.<Gruppe>.hint`), die Zeile zur Reihenfolge. Dann die Zeilen von `inKey`, der Trenner `guide.outside`, die Zeilen von `outside`.
- Eine Zeile: Balken und Tönung in der Farbe der Gruppe, Name, Stufe, das kurze Wort (die Wörter mit „, “ verbunden); daneben „Art“, das die Akkordarten aufklappt. Eine Art mit fremdem Ton ist gestrichelt und sagt es im zugänglichen Namen (`guide.kindOutside`); die Art der Akkordfarbe ist gekennzeichnet (`guide.kindColour`).
- Ein Klick auf eine Zeile wählt den Kandidaten in der Art der Akkordfarbe (ohne solche Art: der Grundakkord) und spielt ihn einzeln (`preview` mit `kind: chord`). Ein Klick auf eine Art wählt und spielt diese. Der zweite Klick eines Doppelklicks (`detail` ab 2) spielt nicht.
- Der Fuß bleibt beim Scrollen stehen: die Folge mit dem Kandidaten an seiner Stelle (`#guide-line`, der Kandidat hervorgehoben, ohne Wahl „?“), „▶ Akkord“, „▶ In der Folge“ (`kind: progression` mit Kandidat und dem Schalter; beim Spielen `guide.stop`, und der Akkord, der klingt, ist in `#guide-line` markiert, gerechnet aus `beats` und den Schlägen der Takte), der Schalter, „Übernehmen“, „½ Takt“ (Regel von heute; an: die Frage und die Vorschau tragen `addHalf`).
- „Übernehmen“ und ein Doppelklick auf Zeile oder Art schicken `addChord` (mit `half` bei „½ Takt“) und schließen die Liste. Ohne Wahl sind die drei Tasten gesperrt und tragen `guide.pickFirst` als Hinweis.
- Tastatur: Pfeile gehen durch die Zeilen, Enter wie Klick, Tab erreicht „Art“, die Arten und den Fuß, Esc schließt. Schließen beendet eine laufende Vorschau.
- Ändert sich die Tonart oder Skalenart oder die Folge, während die Liste offen ist, schließt sie sich. Wechselt die Sprache, zeichnet sie sich neu.
- **Hinweise:** Jede Zeile und jede Art trägt ihre Erklärung als `data-hint-text`, die Absätze durch eine Leerzeile getrennt. `hints.js` lernt zweierlei, ohne die übrigen Hinweise zu ändern: Absätze im Text, und für ein Element in einem Behälter mit `data-hint-beside` steht der Kasten neben dem Behälter (rechts, sonst links, sonst wie bisher) und ist dort bis 21 rem breit.
- **Der Song und die Vorschau:** `preview.js` liest `preview` und `beats` der Meldung `engine` und ruft `onPreview` (dass der Song dabei als stehend gilt, ist seit Task 4 so).
- **Farben:** vier Variablen in `app.css` aus vorhandenen Werten: kommt an `--lcd-ink`, führt weiter `--lcd-ink-2`, Spannung Pink (für Schrift auf dem dunklen Grund mit Weiß aufgehellt), von außerhalb `--led-off` mit gestricheltem Balken.

- [ ] **Step 1: Der Test der Texte.** `native/tests/unit/guide-texts.test.js`: lädt den Anhang und `de.js`; für jeden Schlüssel `K` von `TEXTS`, der nicht mit `chord.` oder `mode.` beginnt, ist `de['guide.' + K]` Zeichen für Zeichen der Text des Anhangs; für `mode.*` ist `de[K]` der des Anhangs. `npm test`: scheitert an den fehlenden Schlüsseln.
- [ ] **Step 2: Die Texte in `de.js` und `en.js`.** `npm test`: besteht (auch der vorhandene Test gleicher Schlüssel und Platzhalter in beiden Sprachen).
- [ ] **Step 3: Die Tests der Liste, die scheitern.** `chord-guide.spec.js`, a-Moll mit Folge Am, F als Dreiklänge:
  - „+“ öffnet die Liste: Titel „Nächster Akkord nach F“; Zeilen in der Reihenfolge E, Em, Am, C, G, Dm, F, Bdim, dann der Trenner, dann Bb, D; die Wörter „Spannung“, „Spannung, weich“, „kommt an“, „kommt an, heller“, „führt weiter“, „führt weiter, dunkler“, „bleibt“, „sperrig“, „düster“, „heller“; jede Zeile trägt die Gruppe als Klasse oder Attribut, und Stufe und Name stimmen mit `chordGuide`.
  - ohne Wahl: `#guide-hear`, `#guide-hear-all`, `#guide-take` gesperrt, Hinweis `guide.pickFirst`; `#guide-line` zeigt „Am · F · ?“.
  - Klick auf E: genau eine Nachricht `preview` (`kind: chord`, `chord` E als `maj`); die Folge ist unverändert; `#guide-line` „Am · F · E“; die drei Tasten frei.
  - mit Akkordfarbe `sevenths`: der Klick auf die Zeile E wählt die Art `dom7` (die Nachricht trägt sie, `#guide-line` endet auf „E7“), und unter „Art“ ist E7 als Art der Akkordfarbe gekennzeichnet.
  - „Art“ an E: die zehn Arten; gestrichelt sind Esus2, Emaj7, E6, Eadd9, E9; ein Klick auf E7 schickt eine Vorschau mit `dom7` und setzt „E7“ in die Zeile der Folge.
  - „▶ In der Folge“: eine Nachricht `preview` (`kind: progression`, `chord`, `band` wie der Schalter); die Taste heißt „■ Stopp“; der erste Akkord ist in `#guide-line` markiert, später der nächste; am Ende heißt sie wieder „▶ In der Folge“; ein Klick auf „■ Stopp“ schickt `stop`.
  - der Schalter: „Akkorde“ gewählt: die nächste Vorschau der Folge trägt `band: false`; nach einem Neustart der App steht er noch auf „Akkorde“.
  - „Übernehmen“: `addChord` mit E7, die Liste zu, die Folge Am, F, E7. Doppelklick auf eine Zeile: eine Vorschau, ein `addChord`.
  - „½ Takt“: an; die Frage `chordGuide` trägt `addHalf`; „Übernehmen“ teilt den letzten Takt; in 3/4 ist die Taste gesperrt mit ihrem Hinweis von heute.
  - Hinweis: 600 ms über der Zeile E zeigt den Kasten mit drei Absätzen, dem Wortlaut des Anhangs für diesen Fall („F → E: Die Grundtöne sind Nachbarn, …“), und er steht neben der Liste, nicht über einer Zeile; mit der Tastatur sofort.
  - Tastatur allein: öffnen, mit Pfeilen zu C, Enter (eine Vorschau), Tab zu „Übernehmen“, Enter: C ist angefügt; Esc schließt und beendet eine laufende Vorschau (eine Nachricht `stop`).
  - Review Focus 2: drei schnelle Klicks auf drei Zeilen: drei Vorschauen, `#guide-line` zeigt die dritte Wahl, keine Taste steht auf „■ Stopp“.
  - Review Focus 3: `setScale` zu Dur bei offener Liste (als Aktion aus dem Test): Die Liste ist zu, kein Fehler der Seite; ein `addChord` mit dem alten Kandidaten ändert nichts.
  - Review Focus 4: eine Folge mit `MAX_CHORDS` Takten: „Übernehmen“ schließt die Liste, die Folge bleibt, `#tuning-message` sagt den Text von `ui.progressionFull`.
  - Review Focus 5: Sprachwechsel bei offener Liste: Titel, Wörter, Tasten englisch, kein roher Schlüssel (das Muster der vorhandenen Tests).
  - beide Sprachen: kein roher Schlüssel in Liste und Hinweisen, in allen sechs Skalenarten (je eine Tonart).
  - 360 px Breite und 560 px Höhe: nichts scrollt waagerecht, der Fuß mit „Übernehmen“ steht im Bild, jede Zeile ist mindestens 44 px hoch.
  - Zugänglichkeit: die Liste hat einen Namen (der Titel), jede Zeile einen Namen aus Akkord, Stufe und Wort und die Erklärung als Beschreibung; der Schalter ist eine `radiogroup` mit Namen.
- [ ] **Step 4: Scheitern sehen.** `npx playwright test -c native/tests/ui chord-guide`.
- [ ] **Step 5: `preview.js`, `chord-guide.js`, das neue `#add-pop`, die Farben, `hints.js`, `layout-state.js`; `progression-editor.js` gibt Grundton, Akkordart und „½ Takt“ an die Liste ab** (die Chips der Folge bleiben in diesem Task, wie sie sind: ein Klick entfernt).
- [ ] **Step 6: Die alten Tests umziehen.** `chord-helpers.js`: `addChordByName` fügt über die Liste an (Zeile, bei Bedarf „Art“ und die Art, „Übernehmen“) und behält seine Signatur. Jeder der dreizehn Tests von `chord-picker.spec.js` hat in `chord-guide.spec.js` ein Gegenstück oder steht im Bericht mit Grund als entfallen. Jede andere Stelle, die `#add-roots`, `#add-qualities` oder die alten Texte anfasst (`grep` über `native/tests/ui` und `native/tools`), zieht um.
- [ ] **Step 7: Bestehen sehen.** `npm test`; `npx playwright test -c native/tests/ui chord-guide`; dann die ganze Suite `npm run test:app` (rund 13 Minuten, als Hintergrundbefehl): alle bestehen. `node native/tools/ui-check.mjs`: ohne Befund.
- [ ] **Step 8: Bericht** mit den Bildern der Liste aus der echten App (dunkel, mit aufgeklappten Arten, mit Hinweis, bei 360 px) unter `.superpowers\sketch-editor\app\task5`. Die leitende Sitzung sieht sie an, committet und legt den Zwischenstand hin (Abschnitt „Tor und Zwischenstand“).

---

### Task 6: Die Folge: anhören, ändern, entfernen

**Files:**
- Create: `native/tests/ui/progression-edit.spec.js`
- Modify: `native/app/ui/progression-editor.js`, `native/app/ui/chord-guide.js`, `native/app/ui/index.html` (Fußzeile des Panels), `native/app/ui/app.css`, `native/app/ui/i18n/de.js`, `native/app/ui/i18n/en.js`, `native/tests/ui/chord-helpers.js`, die Tests und Werkzeuge, die mit einem Klick auf einen Akkord entfernen

**Interfaces:**
- Consumes: `preview.js`, `openGuide` (Task 5), `replaceChord`, `removeChord` mit `half` (Task 2).
- Produces: `openGuide` mit einer Stelle (`at`, `half`) ist der Weg „ändern“. Für die Tests feste Namen: `#play-progression` („▶“ der gewählten Folge), `input[name="preview-band"]` (der Schalter in der Fußzeile), `#guide-remove` („Entfernen“ im Kopf der Liste), `.chip-half` (die Klickfläche einer Hälfte, mit `data-half`).

Texte (Deutsch):

| Schlüssel | Deutsch |
|---|---|
| `hint.chord` | Klick: anhören. Doppelklick: ändern. Taste Entf: entfernen. |
| `ui.hearChord` | {chord}, Stufe {degree}: anhören |
| `guide.title.change` | {chord} ersetzen (nach {before}) |
| `guide.title.changeOnly` | {chord} ersetzen |
| `guide.here` | steht hier |
| `guide.remove` | Entfernen |
| `guide.lastChord` | Die Folge braucht mindestens einen Akkord. |
| `ui.playProgression` / `ui.playProgressionLetter` | Folge anhören / Folge {letter} anhören |
| `ui.stopPreview` | Anhören beenden |
| `hint.playProgression` | Spielt diese Folge einmal durch. |
| `ui.previewWhat` | Anhören |
| `hint.chords` (geändert) | Die Akkorde der Folge, ein Feld je Takt. Klick: anhören, Doppelklick: ändern, + fügt einen an. Unter dem Namen steht die Stufe in der Tonart. |

`ui.removeChord` entfällt.

**Wie die Folge sich verhält** (Spec, Abschnitt 5):
- Ein Klick auf einen Akkord (`detail` unter 2) wählt seine Folge und spielt ihn einzeln (`preview` mit `kind: chord` und der Stelle, ohne `chord`). Nichts öffnet sich, nichts wird entfernt.
- Doppelklick oder F2: `openGuide` mit der Stelle. Entf: `removeChord` (am einzigen, ungeteilten Akkord nichts); der Fokus bleibt in der Folge, an derselben Stelle oder am neuen letzten Akkord.
- Ein geteilter Takt hat in seinem Feld zwei Klickflächen (`.chip-half`), eine je Hälfte, je mit Namen und Stufe; jede lässt sich für sich anhören (`half`), ändern und entfernen. Das Feld behält seine Größe.
- Jeder Akkord trägt den Hinweis `hint.chord` und den zugänglichen Namen `ui.hearChord`.
- **Die Liste beim Ändern:** Titel `guide.title.change` (ohne Nachbarn `guide.title.changeOnly`); die Zeile mit `here` trägt `guide.here` und ist vorgewählt (die Art, die dort steht), die Tasten im Fuß sind sofort frei; steht dort ein Akkord, den die Regeln nicht kennen, steht `current` als Zeile ganz oben. Im Kopf „Entfernen“ (`#guide-remove`; am einzigen Akkord gesperrt mit `guide.lastChord`). „Übernehmen“ und der Doppelklick schicken `replaceChord`. „½ Takt“ gibt es beim Ändern nicht.
- **Fußzeile des Panels** (neben Akkordfarbe und „Folgen“): `#play-progression` spielt die gewählte Folge einmal (`kind: progression` ohne `chord`, `band` wie der Schalter); bei mehreren Folgen trägt sie den Buchstaben wie der Würfel der Folge; beim Spielen zeigt sie „■“ und heißt `ui.stopPreview`, ein Klick beendet. Daneben der Schalter „Band | Akkorde“ im Aussehen des Schalters „Würfel“ (zwei Stellungen), mit Namen `ui.previewWhat` und Hinweis `guide.bandHint`; er und der Schalter der Liste zeigen dieselbe Stellung.
- Während eine Folge vorgespielt wird, ist ihr Akkord, der klingt, markiert wie beim Song (`role-now`); die anderen Folgen und die Anzeigen des Songs bleiben, wie sie sind.

- [ ] **Step 1: Die Tests, die scheitern.** `progression-edit.spec.js`, a-Moll, Folge Am, F, C, G:
  - Klick auf F: eine Nachricht `preview` (`kind: chord`, `at: 1`); die Liste ist zu; die Folge unverändert.
  - Doppelklick auf F: eine Vorschau (nicht zwei), die Liste offen mit „F ersetzen (nach Am)“, die Zeile F trägt „steht hier“ und ist gewählt, `#guide-hear` und `#guide-take` sind frei.
  - in der Liste G wählen und „Übernehmen“: `replaceChord {index: 1, root: "G", quality: "maj"}`, die Folge Am, G, C, G; das Schloss der Akkorde ist zu.
  - F2 öffnet dieselbe Liste; „Entfernen“ in ihr nimmt den Akkord weg.
  - Entf auf C: die Folge Am, F, G; der Fokus liegt auf G. Bis ein Akkord bleibt: Entf tut dann nichts, und „Entfernen“ in der Liste ist gesperrt mit `guide.lastChord`.
  - geteilter Takt „F G“: zwei Klickflächen; Klick auf die zweite: `preview` mit `half: 1`; Doppelklick auf die erste: die Liste mit `half: 0`, „Übernehmen“ ersetzt nur die erste Hälfte; Entf auf der ersten: der Takt ist G. Das Feld ist so breit und hoch wie ein ungeteiltes (49 × 44 px bei 1280 px Fensterbreite).
  - ein Akkord, den die Regeln nicht kennen (die Zahl aus Task 2): Doppelklick: seine Zeile steht oben mit „steht hier“ und „von einem Baustein“; „Übernehmen“ ändert nichts.
  - `#play-progression`: eine Vorschau `kind: progression` der gewählten Folge mit `band` wie der Schalter; die Taste zeigt „■“; das Feld des Akkords, der klingt, trägt `role-now` und wandert; am Ende „▶“; ein Klick währenddessen schickt `stop`. Mit zwei Folgen und B gewählt: die Taste trägt „B“, die Vorschau nennt Folge 1, in Folge A ist nichts markiert.
  - der Schalter der Fußzeile und der der Liste zeigen dieselbe Stellung, nach einem Wechsel in jedem der beiden.
  - Review Focus 1: Der Song läuft; Doppelklick auf einen Akkord: der Song steht („Los“), eine Vorschau, die Liste offen; nach Esc spielt nichts; „Los“ spielt den Song von seiner Marke.
  - Hinweis und Name: der Akkord trägt `hint.chord`; sein zugänglicher Name ist `ui.hearChord` mit Akkord und Stufe; beide Sprachen ohne rohen Schlüssel.
  - Tastatur allein: mit Tab in die Folge, Enter spielt an, F2 öffnet, Esc schließt, Entf entfernt.
  - 360 px: nichts scrollt waagerecht; die Fußzeile bricht um, ohne etwas zu verdecken.
- [ ] **Step 2: Scheitern sehen.** `npx playwright test -c native/tests/ui progression-edit`.
- [ ] **Step 3: Umbau der Folge und der Weg „ändern“ der Liste.**
- [ ] **Step 4: Die alten Tests und Werkzeuge umziehen.** `toOneChord` in `chord-helpers.js` entfernt mit der Taste Entf (oder der Aktion), mit derselben Signatur. Jeder Test, der mit einem Klick auf einen Akkord entfernt oder den alten Hinweis und Namen prüft (`grep` nach `#progression button`, `ui.removeChord`, `hint.chords`), zieht um; ebenso `native/tools/page-check.mjs` und `shell-check.mjs`. Der Bericht nennt jede umgezogene Stelle.
- [ ] **Step 5: Bestehen sehen.** `npm test`; `npx playwright test -c native/tests/ui progression-edit chord-guide progression-list hints`; die ganze Suite `npm run test:app`; `node native/tools/ui-check.mjs`: alles besteht.
- [ ] **Step 6: Bericht** mit Bildern der echten App (die Folge mit geteiltem Takt, die Liste beim Ändern, die Fußzeile, die Markierung beim Vorspielen, 360 px) unter `.superpowers\sketch-editor\app\task6`. Die leitende Sitzung sieht sie an und committet.

---

### Task 7: Abschluss und Tor

**Files:**
- Modify: `native/UEBERGABE.md` (neuer Abschnitt „Geführte Akkordauswahl mit Anhören“)
- Create (nicht in Git): `.superpowers\try-editor\start.cmd` mit einer Kopie der gebauten App

- [ ] **Step 1: Alles am letzten Stand.** `native\build.ps1` (ctest), `btg_logic_tests` (kein `--accept` nötig, die neuen Blöcke ohne Befund), `npm test`, `npm run test:app`, `node native/tools/ui-check.mjs`, der Klangvergleich. Erwartet: alles besteht; im Protokoll der Suite steht keine Zeile „tried again“, oder sie ist genannt.
- [ ] **Step 2: Schlussdurchsicht** über den Zweig ab `9c21538` (Fable), eine Korrekturrunde mit Gegenprüfung.
- [ ] **Step 3: Übergabe.** Der Abschnitt in `native/UEBERGABE.md` nach dem Muster der Abschnitte davor: was gebaut ist, was sich für ihn ändert (ein Klick auf einen Akkord entfernt nicht mehr), die Zahlen der Prüfung, meine Entscheidungen mit Kosten, Offenes, was vom Entwurf abweicht.
- [ ] **Step 4: Zum Ausprobieren.** Die Kopie der gebauten App mit eigenem Speicherordner und `start.cmd`; die leitende Sitzung startet sie nicht.
- [ ] **Step 5: Tor.** Dem Nutzer sagen, was zu hören und zu lesen ist: die Wörter und Sätze (er korrigiert nach Gehör), der einzelne Anschlag, „In der Folge“ mit Band und mit Akkorden, der geänderte Klick. Nichts wird ohne sein Wort zusammengeführt.
