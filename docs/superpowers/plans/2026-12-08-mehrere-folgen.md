# Mehrere Folgen je Song, und ein Würfel, der Gesetztes stehen lässt: Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ein Song hat eine bis drei Folgen (A, B, C), jeder Liedteil spielt eine davon, der Nutzer stellt die Anzahl ein, und jeder Würfel lässt stehen, was am Feld als gehalten markiert ist.

**Architecture:** Der Track hält die Takte aller Folgen in der einen Liste `bars`; eine neue Liste nennt je Folge Anfang und Länge, ein Liedteil den Index seiner Folge. Die Sitzung führt je Folge Zahl, Wurf und Merker „gehalten“ je Feld und würfelt nur freie Felder. Die Seite zeigt im Baustein „Folge“ alle Folgen untereinander, ein Schloss an jedem würfelbaren Feld und die Akkordfarbe als LCD-Auswahl.

**Tech Stack:** wie in den Plänen davor: C++20 im Kern (`native/core`), eine Seite aus einfachem JavaScript in der WebView2 (`native/app/ui`), Playwright gegen die echte App (`native/tests/ui`).

**Spec:** [docs/superpowers/specs/2026-12-08-mehrere-folgen-design.md](../specs/2026-12-08-mehrere-folgen-design.md), vom Nutzer am 2026-12-08 freigegeben. Wer einen Task ausführt, liest die Abschnitte, die sein Task nennt. Wo Plan und Spec sich widersprechen, gilt die Spec, und der Widerspruch wird gemeldet. Die Skizze `C:\dev\git\backingtrack-generator\.superpowers\sketch-parts\index.html` (nicht in Git) zeigt das Aussehen; ihr CSS und ihr Markup dürfen übernommen werden.

**Zweig:** `feat/progression-parts` ab `develop` `a2e1757`. Gebaut wird in einem eigenen Arbeitsbaum (der Hauptordner gehört dem Nutzer, der dort die App startet). Nichts wird zusammengeführt oder gepusht.

**Stand:** Erste Fassung (2026-12-08), nicht gegengelesen. Kein Task ist gelaufen.

## Einstieg

Wo was liegt, die Befehle und wie eine Aktion gebaut ist, steht im Plan der Folgen ([2026-12-06-folgen-bausteine.md](2026-12-06-folgen-bausteine.md), „Einstieg für jemanden ohne Vorwissen“, Zeilen 19 bis 59); wie die Seite sich zeichnet und wie Oberflächen-Tests laufen, im Plan der Panels ([2026-12-07-panels.md](2026-12-07-panels.md), „Einstieg“). Dazu für diesen Plan:

- **Takt zu Akkord** rechnen genau zwei Stellen: `chordIndex(const Track&, int)` in `native/core/src/generator.cpp` (173) und die Klasse `ChordIndex` in `harmony.h` (30) und `harmony.cpp` (139), gebaut aus `(bars, form)` an vier Stellen (`chordTimeline`, `progressionRoles`, `lanes.cpp` 19, `Session::position`). Der Generator benutzt die Zahl der Takte sonst nirgends als Länge einer Folge.
- **Die Folge in der Sitzung** (`session.cpp` 176 bis 225): `progressionOf`, `derivedBars`, `untouched`, `rollsAlong`, `progressionCode`, `rebuildBars`, `rollBars`, `rollBarsAgain`, `chooseCode`, `setChordColorOf`. Wer sie ruft: `applyStyle` (272), `setMeter` (293), `chooseRoot` (321), `chooseScale` (329), `startState` (399), `setVariant` (493), `surprise` (564), die Aktionen ab 594 (`addChord`, `removeChord`, `rollProgression`, `setProgressionCode`, `enterProgressionCode`, `setRichness`, `setChordColor`).
- **Tests im Kern** (`native/core/tests/test_logic.cpp`): Ein Block ist Code in `main()` mit eigenem Zähler und `fail`, in `try`/`catch`, am Ende in `failed` gezählt (Vorbild „code session“ ab 1621: `Run`, `fresh()`, `act(r, json)`, `state(r)`, `entry(r)`, `bars(r)`, `derivedCode(r)`, `K(r, roll, style, richness)`). Eingefrorene Funktionen stehen in der Tabelle `FUNCTIONS` (502) mit je einer Datei unter `tests/golden/logic/`; `--accept` schreibt nur `sum` (und `derived`) geänderter Fälle neu, `--show <Funktion> <Stelle>` zeigt einen Fall.
- **Musternummern in a-Moll** (die Reihenfolge ist eingefroren): 1 = `i-i-iv-V` (Am Am Dm E), 6 = `i-iv-V-i` (Am Dm E Am), 16 hat geteilte Takte (Am │ Dm G │ Am │ Dm G). Aufteilung 1 = `wide` (breit: `1.1` ist Am Am Am Am Dm Dm E E), 2 = `fast`. Schluss 1 = `turnV`, 2 = `halfV`, 5 = `home`. Würze 1 = `susHome`. Jeweils mit `setChordColor triads` davor.
- **Auf der Seite** gehören `#progression` (die Chips), `#add-btn`, `#add-pop`, `#tuning-message` zu `progression-editor.js`; die vier Auswahlen, die drei Würfel (`#roll-progression`, `#play-code-roll`, `#new-progression`), `#richness`, `#progression-code`, `#play-code`, `#start-code` zu `progression-code.js`; `#chord-color` zu `chord-color.js` (19 Zeilen). `chord-helpers.js` der Tests greift auf `#progression button` und `#add-btn`.
- **Hinweise** hängen an `data-i18n-hint="<Schlüssel>"`; ein Hinweis, der vom Zustand abhängt, wechselt den Schlüssel (Vorbild `hintLocked` in `progression-code.js` 102). Parameter kann ein Hinweis nicht tragen.
- **Meldungen der Sitzung:** `state.notice` ist ein Textschlüssel oder `null`, `state.refusals` zählt hoch, damit dieselbe Meldung noch einmal angesagt wird; `progression-editor.js` 130 schreibt sie nach `#tuning-message`.

## Global Constraints

- Antworten an den Nutzer auf Deutsch; Commit-Nachrichten auf Englisch; Bezeichner und Kommentare im Kern auf Englisch, Kommentare in `native/app/ui` auf Deutsch. Stil der Datei übernehmen.
- Nie nach `develop` zusammenführen, nie pushen. Umsetzer committen nicht; die leitende Sitzung committet nach ihrem Bericht.
- Quelltext mit dem Edit-Werkzeug ändern, nicht mit Skripten über viele Dateien. Keine Änderung an `.github/workflows`.
- Tests und Prüfungen dürfen die App nicht sichtbar starten: nur `npm run test:app`, `npx playwright test -c native/tests/ui` oder `startApp` aus `native/tools/app-window.mjs`; `BTG_SHOW=1` nicht setzen, `native\start.cmd` nicht ausführen.
- Der Kern würfelt nicht selbst und liest keine Uhr: Jede Zufallszahl kommt mit der Aktion oder aus einem gemerkten Wurf.
- **Ein Track ohne `track.progressions` und ohne `progression` an einem Liedteil spielt bitgleich wie vorher:** `parity.json` und die eingefrorenen Werte von `chordTimeline` und `progressionRoles` bleiben ohne `--accept` gleich. Mit einer Folge schreibt die Sitzung keines der beiden Felder in den Track.
- Geänderte eingefrorene Werte der Sitzung werden mit `--accept` angenommen. Der Bericht nennt, welche Felder sich änderten (belegt mit `--show session <Stelle>` vor und nach an zwei Fällen), der Commit ebenso.
- Zahlen der Spec: höchstens 3 Folgen, je Folge höchstens 32 Takte; das Textfeld der Zahl fasst 64 Zeichen; Trennzeichen der Gruppen `-`, eine von Hand geänderte Folge ist die Gruppe `*`; Tabelle der Anzahl einfach `[1, 0, 0]`, mittel `[0.25, 0.75, 0]`, reich `[0, 0.5, 0.5]`; `sameStart` 0,25; `STORED_VERSION` 4; im Baustein acht Takte je Zeile, Felder 44 px hoch, Schrift 13 px.
- Die Seite scrollt nie waagerecht. Die Kopfleiste bleibt von 1280 bis 1600 px eine Zeile. Drei Folgen zu je acht Takten passen bei 1600 px ohne Scrollen in den Baustein; darüber scrollt nur die Liste der Folgen senkrecht.
- Trefferflächen mindestens 24 px, sichtbarer Tastaturfokus, kein Zustand nur über Farbe. Farben nur aus den Variablen der App.
- Jeder feste Text der Seite steht in `i18n/de.js` und `en.js` mit denselben Schlüsseln (`npm test` prüft das). Die deutschen Wortlaute dieses Plans werden wörtlich übernommen.
- Wörter: „halten“, „frei“, „Freigeben“; nie „sperren“ für diese Felder. „Sperren“ bei den Liedteilen bleibt.
- Die Seite für eigene Tracks (`track.html`, `track.js`) bleibt unverändert.
- `native/PROTOKOLL.md` wird mit jedem neuen Feld, jeder neuen Aktion und jedem geänderten Baustein der Seite nachgeführt.

## Review Focus

1. **Altes Gespeichertes:** Ein Profil und eine gemerkte Sitzung aus Version 3 (ein Eintrag `{ code, roll, chosen }`, auch mit von Hand geänderten Takten) laden ohne Verlust; `chosen: true` wird zu vier gehaltenen Stellen. Test in Task 2.
2. **Eine gehaltene Stelle, die nicht mehr greift** (gehaltener Schluss `halfV`, dann 3/4; alle vier Stellen gehalten und der Würfel gedrückt): Der Track bleibt gültig, die Stelle bleibt und steht durchgestrichen, der Würfel meldet „Alles gehalten“. Tests in Task 2 und Task 4.
3. **Die Anzahl sinkt, während die entfernte Folge gewählt ist oder klingt:** Die Seite wählt A, der Liedteil spielt A, nichts greift ins Leere, die Wiedergabe läuft weiter. Tests in Task 7 und Task 8.
4. **Neuer Grundton bei von Hand geänderten Akkorden** mit einem Akkord außerhalb der Tonart und einem geteilten Takt: Jeder Name ist nach dem Wechsel ein gültiger Ton in der Schreibweise der neuen Tonart, der Track ist gültig. Test in Task 3.
5. **Lange Namen und volle Liste im Baustein** (C♯m7♭5, ein geteilter Takt „G E7“, drei Folgen, eine davon 32 Takte von Hand, 1280 px): Namen brechen im Feld um, nur die Liste scrollt senkrecht, nichts scrollt waagerecht, die Zahl zeigt `*`. Test in Task 8.

## Modellwahl

| Arbeit | Modell | Warum |
|---|---|---|
| Tasks 1, 2, 3, 5, 6, 7 (Kern, eingefrorene Werte) und ihre Durchsicht | Opus | festgelegtes Verhalten in C++, genaues Lesen |
| Tasks 4, 8, 9 (Seite nach Skizze; in Task 9 ein Stück C++ der Hülle) | Sonnet; Durchsicht Sonnet, bei Task 8 Opus | klar umrissen; Task 8 trägt die meiste neue Bedienung |
| Läufe, Messung, Hörpaare, Bilder (Task 10) | leitende Sitzung, Läufe als Hintergrundbefehl | kein Code |
| Schlussdurchsicht über den Zweig ab `a2e1757` | Fable | wie bisher |

## Tor und Zwischenstand

| Wann | Was |
|---|---|
| nach Task 4 | **Zwischenstand, kein Tor:** dem Nutzer melden, dass „Halten“ mit einer Folge an der echten App zu sehen ist (`.superpowers\try-parts\start.cmd`). Die Arbeit läuft weiter. |
| nach Task 10 | **Tor G6:** Abnahme an der echten App, an den Hörpaaren und an den Zahlen. Danach sein Wort zum Zusammenführen. |

---

### Task 1: Der Track trägt mehrere Folgen

Spec: Abschnitt 1; Ziel 7.

**Files:**
- Modify: `native/core/src/track.cpp` (`SECTION_KEYS` 244, `validateTrackValue` 366), `native/core/src/track_internal.h`, `native/core/src/harmony.h` (30), `native/core/src/harmony.cpp` (`ChordIndex` 139, `chordTimeline` 559, `progressionRoles` 669), `native/core/src/lanes.cpp` (19), `native/core/src/session.cpp` (1643), `native/core/src/generator_internal.h` (`Part` 60, `Track` 69), `native/core/src/generator.cpp` (`parseTrack` 120, `chordIndex` 173), `native/core/include/btg/track.h` (Kommentar der Fehlercodes)
- Modify: `native/app/ui/i18n/de.js`, `en.js` (ein Schlüssel), `native/PROTOKOLL.md` (Track, Liedteil)
- Test: `native/core/tests/test_logic.cpp` (neuer Block „track progressions“)

**Interfaces:**
- Produces:
  - `track.progressions`: Liste `{ "start": n, "length": n }`, in Einträgen von `track.bars`. Fehlt sie, gibt es eine Folge über alle Takte.
  - `section.progression`: ganze Zahl ab 0 in `track.form.sections[i]`; fehlt sie, gilt 0; ein Index ohne Folge spielt Folge 0. `normalizeForm` behält das Feld.
  - Fehlercode `badProgressions` (ohne Parameter) aus `validateTrackValue`: keine Liste, 0 oder mehr als 3 Einträge, ein Eintrag ohne ganze Zahlen, `start` nicht lückenlos ab 0, eine `length` unter 1 oder über 32, die Summe ungleich der Zahl der Takte. Text `err.badProgressions`: „Die Folgen des Songs passen nicht zu seinen Takten.“
  - `Json progressionSpans(const Json& track)` in `track_internal.h`: die Liste des Tracks, oder `[{ start: 0, length: bars.size() }]`.
  - `ChordIndex(const Json& bars, const Json& form, const Json& progressions)`; `progressions` darf `null` sein. `operator()` gibt weiter den Eintrag in `bars`.
  - Generator: `Part::progression` (`int`, 0), `Track::spans` (`std::vector<std::pair<int, int>>`, leer = eine Folge über alles).

- [ ] **Step 1: Tests schreiben** (Block „track progressions“; ein Track mit `bars` = Am Am Dm E, F G Am Am, Dm Am E Am; `progressions` = `[{0,4},{4,4},{8,4}]`; `I(bar)` = `ChordIndex(bars, form, progressions)(bar)`):
  - Ohne Liedform läuft nur Folge 0: `I(0..9)` = 0 1 2 3 0 1 2 3 0 1.
  - Form Strophe 8 (ohne Feld), Refrain 8 (`progression` 1), Bridge 4 (`progression` 2): `I(0..7)` = 0 1 2 3 0 1 2 3; `I(8..15)` = 4 5 6 7 4 5 6 7; `I(16..19)` = 8 9 10 11; `I(20)` = 0 (die Form beginnt von vorn).
  - Ein Teil kürzer als seine Folge (Refrain 2 Takte): `I` = 4 5, der nächste Teil beginnt seine Folge bei ihrem ersten Takt. Ein Teil von 6 Takten: 4 5 6 7 4 5.
  - Ein Index ohne Folge (`progression` 5) spielt Folge 0.
  - `progressionRoles` an Takt 7 dieser Form: „now“ liegt auf Eintrag 3, „next“ auf Eintrag 4 (der erste Takt von B).
  - Der Generator stimmt überein: Für jeden Takt eines Durchlaufs gleicht der Akkord des `chord`-Ereignisses dieses Takts (aus `eventsJson`, wie die vorhandenen Blöcke es lesen) dem Eintrag `I(bar)`.
  - Gültigkeit: Jeder der Fälle unter `badProgressions` oben ergibt genau diesen Code; die gültige Liste ergibt keinen Fehler; ein Track ohne Liste ist gültig wie heute.
  - `normalizeForm` behält `progression` und wirft ein unbekanntes Feld daneben weiter weg.
- [ ] **Step 2:** `native\build.ps1 -NoApp`. Erwartet: der neue Block scheitert (dritter Parameter fehlt, das Feld wird verworfen).
- [ ] **Step 3: Umsetzen.** Mit Liedform: `start + (Takt − Anfang des Teils) mod length` der Folge des Teils. Ohne: `Takt mod length` der Folge 0. Die vier Stellen, die `ChordIndex` bauen, reichen `track.progressions` durch (`chordTimeline` liest es aus seiner Eingabe). `parseTrack` liest Liste und Feld.
- [ ] **Step 4:** `native\build.ps1 -NoApp`: der Block ist grün, `ctest` ganz grün, und **kein** eingefrorener Wert hat sich geändert (`btg_logic_tests` und `btg_parity_tests` ohne `--accept`). `npm test` (gleiche Schlüssel in beiden Sprachen).
- [ ] **Step 5:** `PROTOKOLL.md` nachführen. **Commit** `feat(core): a track holds several progressions in its bars, and a part of the form names the one it plays`.

### Task 2: Die Sitzung hält, was gesetzt ist (mit einer Folge)

Spec: Abschnitt 2 ohne Anzahl und weitere Folgen; Abschnitt 7; „Entschieden: Überraschung“; Setzungen 8, 9, 11, 17, 18, 21.

**Files:**
- Modify: `native/core/src/harmony.h`, `harmony.cpp` (`rollCode` 403), `native/core/src/session.cpp` (176 bis 225, `applyStyle` 272, `startState` 379, `setVariant` 493, `surprise` 564, die Aktionen 594 bis 647), `native/core/src/profiles.cpp` (`harmony` 294, `applyParts` 726, `writeSession` 979), `native/core/src/profiles.h` (`STORED_VERSION` 130)
- Modify: `native/PROTOKOLL.md` (`state()` Zeilen 239 bis 255, Aktionen 74 bis 84, `derived().code` 316, Speicher 3a), `native/app/ui/i18n/de.js`, `en.js` (der Schlüssel `ui.allHeld`, Wortlaut in Task 4)
- Modify, damit die Oberflächen-Suite grün bleibt: die Specs, die `chosen` lesen oder erwarten, dass ein Stilwechsel die gewählte Akkordfarbe ersetzt (`native/tests/ui/progression-code.spec.js`, `now-display.spec.js`, `lcd-list.spec.js`, `audition.spec.js`, `chord-color.spec.js`), und die Werkzeuge `native/tools/richness-ab.mjs` (96) und `progression-stats.mjs`
- Test: `native/core/tests/test_logic.cpp` (neuer Block „holds“; die Blöcke „code session“ und „code storage“ lesen `held` statt `chosen`); eingefroren: `tests/golden/logic/session.json` und die Dateien der Profile

**Interfaces:**
- Produces:
  - `state().progressions[0] = { code, roll, held: { pattern, layout, ending, spice, chords } }` (fünf Wahrheitswerte, immer da). `chosen` gibt es nicht mehr.
  - `state().held = { count }` (in diesem Task immer `false`; Task 7 benutzt es).
  - `rollCode(key, beats, color, roll, style, richness, keep)`: `keep` ist `null` oder eine Liste von vier Einträgen, je `null` (frei) oder die Nummer, die an der Stelle bleibt. Mit `keep` `null` ist das Ergebnis das heutige.
  - Aktionen: `toggleHold { field }` mit `field` aus `color`, `pattern`, `layout`, `ending`, `spice`, `chords`; `releaseHolds {}`.
  - `derived().code.held`: wahr, wenn im Baustein irgendetwas gehalten ist (eine Stelle, die Akkorde, die Akkordfarbe, die Anzahl).
  - Meldung `ui.allHeld`.
  - Profile: Der Teil „harmony“ nimmt `progressions[0] = { code, roll, held }` an und liest einen alten Eintrag `{ code, roll, chosen }`; dazu `held: { count }`. `STORED_VERSION = 4`.

- [ ] **Step 1: Tests schreiben** (Block „holds“; a-Moll, `triads`, 4/4; `H(r)` = `entry(r).held`):
  - Start: alle fünf Merker falsch, `state.held.count` falsch, `derived.code.held` falsch.
  - `setProgressionCode [1,1,0,0]` auf einer Folge mit Zahl `1.0.0.0`: nur `layout` ist gehalten. Ein zweites Mal mit `[6,1,0,0]`: `pattern` und `layout`.
  - `enterProgressionCode "6.1"`: alle vier Stellen gehalten.
  - `rollProgression` mit 50 verschiedenen Würfen bei gehaltenem `pattern` 6: Die Zahl beginnt immer mit 6, die anderen Stellen nehmen mehr als einen Wert an (Schalter „Würfel“ auf 100). Mit gehaltenem `ending` 1 bleibt Stelle 3 immer 1.
  - `rollCode(..., keep = null)` gleicht für 200 Würfe dem Ergebnis des heutigen Aufrufs (derselbe Wurf, dieselbe Zahl).
  - Alle vier Stellen gehalten: `rollProgression` ändert Zahl und Takte nicht, `notice` ist `ui.allHeld`, `refusals` ist um eins gestiegen.
  - `addChord` und `removeChord` setzen `chords`; danach lässt `rollProgression` die Takte stehen und meldet `ui.allHeld`. `toggleHold chords` (aus) ändert die Takte nicht; der nächste `rollProgression` ersetzt sie durch die Takte einer Zahl.
  - Auf einer von Hand geänderten Folge `setProgressionCode [6]`: die Takte sind die der Zahl `6.0.0.0`, `chords` ist aus, `pattern` an, die anderen drei aus.
  - `toggleHold` an und aus für jedes Feld; `toggleHold color` schaltet `chordColorFromStyle` um. `releaseHolds`: alles frei, `chordColorFromStyle` wahr, Zahl, Takte und Akkordfarbe unverändert.
  - `setChordColor sevenths`, dann `setStyle rock`: die Akkordfarbe bleibt `sevenths`, `chordColorFromStyle` bleibt falsch. Ohne gehaltene Farbe folgt sie dem Stil wie heute.
  - `setStyle`, `setRichness` und `setVariant` lassen jede gehaltene Stelle stehen und würfeln die freien (je ein Fall mit gehaltenem `layout`).
  - Hin und zurück: `setRichness 0`, `100`, wieder der Ausgangswert ergibt die Ausgangszahl; `setStyle rock`, zurück zum Ausgangsstil ebenso.
  - Eine gehaltene Stelle, die nicht greift: `enterProgressionCode "1.0.2"` (Schluss `halfV`), `setMeter 3/4`: die Zahl behält die 2, `derived.code.options.ending` nennt am Eintrag 2 den Grund `needsHalf`, der Track ist gültig.
  - „Überraschung“ mit neuer Variante bei gehaltenem `pattern`, gehaltener Farbe und von Hand geänderten Akkorden: alles ist neu gewürfelt, alle Merker sind falsch, `chordColorFromStyle` ist wahr. Mit auf der Startseite gesetzter Variante und derselben Skalenart bleiben Folge und Merker stehen.
  - Speichern: Ein Profil mit gehaltenem `layout` kommt mit dem Merker zurück; „Weitermachen“ ebenso. Ein Profilteil der Version 3 mit `chosen: true` lädt mit vier gehaltenen Stellen, mit `chosen: false` ohne; einer, dessen Takte nicht die seiner Zahl sind, dazu mit `chords`. Ein Eintrag ohne `held` und ohne `chosen` macht den Teil fehlerhaft wie heute. Der gespeicherte Baum trägt Version 4.
- [ ] **Step 2:** `native\build.ps1 -NoApp`. Erwartet: der Block scheitert.
- [ ] **Step 3: Umsetzen.** `rollsAlong` entfällt; an seine Stelle tritt „würfle die freien Stellen“: `applyStyle` und `setRichness` mit dem gemerkten Wurf, `setVariant` mit der Variante, `rollProgression` mit dem Wurf der Aktion. `applyStyle` setzt `chordColorFromStyle` nicht mehr. Eine gehaltene Stelle bleibt, auch wenn sie nicht greift. Ein Eintrag mit `chords` wird von keinem Würfel angefasst. `setProgressionCode` hält die Stellen, die sich gegenüber der bisherigen Zahl ändern; auf einer von Hand geänderten Folge nur das Muster.
- [ ] **Step 4:** bauen; „holds“, „code session“ und „code storage“ sind grün. `native\build.ps1`, `npm test`, die ganze Oberflächen-Suite: grün mit den umgestellten Specs.
- [ ] **Step 5:** eingefrorene Werte annehmen und belegen (geändert haben sich der Eintrag in `progressions`, `held`, `derived.code.held`; **nicht** der Track und die Ereignisse der Fälle ohne Stilwechsel nach einer Farbwahl). Weicht ein Track ab, den der Plan nicht erklärt, melden statt annehmen. `PROTOKOLL.md` nachführen.
- [ ] **Step 6: Commit** `feat(core): every field of the progression can be held, and every dice rolls only the free ones`.

### Task 3: Tonart und gehaltene Folgen

Spec: Abschnitt 2, Tabelle, Zeilen „Grundton“ und „Skala“; Setzungen 10 und 19.

**Files:**
- Modify: `native/core/src/session.cpp` (`chooseRoot` 321, `chooseScale` 329), `native/core/src/harmony.h`, `harmony.cpp`
- Modify: `native/app/ui/i18n/de.js`, `en.js`, `native/PROTOKOLL.md`
- Test: `native/core/tests/test_logic.cpp` (Block „holds“, Abschnitt „key“)

**Interfaces:**
- Consumes: Task 2 (`held`).
- Produces:
  - `Json transposeBars(const Json& bars, const Json& fromKey, const Json& toKey)` in `harmony.h`: jeder Akkord, auch der zweite eines geteilten Takts, um den Abstand der Grundtöne verschoben, die Akkordart bleibt, der Name in der Schreibweise von `toKey` (`spelledNames(toKey)`, `noteToPcOf`).
  - Meldung `ui.modeRerolled`: „Neue Skalenart: Das Muster ist neu gewürfelt, sein Schloss ist gelöst.“

- [ ] **Step 1: Tests schreiben:**
  - `transposeBars` von a-Moll nach c-Moll: Am F C G wird Cm A♭ E♭ B♭ (so geschrieben, wie `spelledNames` es für c-Moll gibt); ein geteilter Takt „G E7“ wird „B♭ G7“; ein Akkord außerhalb der Tonart (E-Dur in a-Moll) wird G-Dur. Hin und zurück ergibt die Ausgangstakte. Für jeden der zwölf Grundtöne und jede Skalenart ist der Track danach gültig.
  - `setRoot C` auf einer Folge mit Zahl und ohne Änderung von Hand: die Takte sind die der Zahl in c-Moll (wie heute), die Merker bleiben.
  - `setRoot C` auf einer von Hand geänderten Folge: die Takte sind die verschobenen, `chords` bleibt gehalten, `notice` ist `null`. Ebenso bei einer Folge ohne Zahl (ein Profil brachte die Takte): verschoben, nicht neu gewürfelt.
  - `setScale` auf eine andere Skala derselben Skalenart (`minorPentatonic` nach `blues`): nichts ändert sich.
  - `setScale major` bei gehaltenem `pattern` und `layout`: das Muster ist eines der Dur-Liste aus dem gemerkten Wurf, `pattern` ist frei, `layout` bleibt gehalten und behält seine Nummer, `notice` ist `ui.modeRerolled`. Bei von Hand geänderten Akkorden: die Takte sind die der neuen Zahl, `chords` ist frei, dieselbe Meldung. War nichts gehalten und nichts von Hand geändert: keine Meldung, das Ergebnis ist das heutige.
- [ ] **Step 2:** bauen; rot.
- [ ] **Step 3: Umsetzen.**
- [ ] **Step 4:** bauen; grün. Eingefrorene Werte: Es ändern sich nur Fälle, die den Grundton einer von Hand geänderten Folge oder einer Folge ohne Zahl wechseln; annehmen und belegen. `npm test`. `PROTOKOLL.md`.
- [ ] **Step 5: Commit** `feat(core): chords edited by hand move with a new root, and another mode releases the pattern's hold`.

### Task 4: Schlösser, „Freigeben“ und die Akkordfarbe als Auswahl

Spec: Abschnitt 6 (ohne mehrere Folgen); Entscheidungen 4 bis 6.

**Files:**
- Create: `native/app/ui/hold.js`, `native/tests/ui/holds.spec.js`
- Modify: `native/app/ui/index.html` (303 bis 370), `native/app/ui/app.css`, `native/app/ui/progression-code.js`, `native/app/ui/progression-editor.js`, `native/app/ui/chord-color.js`, `native/app/ui/i18n/de.js`, `en.js`, `native/PROTOKOLL.md` (Abschnitt 5)
- Modify: `native/tests/ui/chord-color.spec.js`, `layout.spec.js` und was sonst `#chord-color button` oder die Lage der Chips prüft, `native/tools/page-check.mjs`, `ui-check.mjs`, soweit sie die Farbtasten nennen

**Interfaces:**
- Consumes: Task 2 (`held`, `toggleHold`, `releaseHolds`, `derived().code.held`, `ui.allHeld`), Task 3 (`ui.modeRerolled`).
- Produces:
  - `hold.js`: `initHolds(root)` (ein Klick auf eine Taste `.hold` in `root` schickt `toggleHold` mit `field` aus `data-hold` und, wenn vorhanden, `progression` aus `data-progression`) und `syncHold(button, held, name)` (füllt einmal das Bild des Schlosses, setzt `aria-pressed`, den Namen `t('ui.holdField', { name })` und `data-i18n-hint` auf `hint.holdOn` oder `hint.holdOff`).
  - Markup links im Baustein, schon in der Form für mehrere Folgen: `#progression-list` (`role="radiogroup"`) mit einer Zeile `.prog-line[data-progression="0"]`; darin `.prog-head` mit der Taste `.hold[data-hold="chords"]` und `.prog-grid` (Raster mit acht Spalten). Im Raster liegt `#progression` mit `display: contents` (die Chips, wie heute von `progression-editor.js` gebaut) und dahinter `#add-btn` als Feld „+“. `#progression button` trifft so weiter nur die Chips.
  - `#color-select` (LCD-Auswahl mit Liste) statt der Tasten in `#chord-color`; `initChordColor()` behält seinen Namen.
  - `.lbl-row` (Name und Schloss) an Muster, Aufteilung, Schluss, Würze, Akkordfarbe; `#release-holds` (Taste „Freigeben“) neben `#progression-code`.
  - Textschlüssel: `ui.holdField` „{name} halten“; `hint.holdOn` „Gehalten: Der Würfel lässt dieses Feld stehen. Ein Klick gibt es frei.“; `hint.holdOff` „Frei: Der Würfel darf dieses Feld ändern. Ein Klick hält es fest.“; `ui.release` „Freigeben“; `hint.release` „Gibt alle gehaltenen Felder der Folge wieder frei. Es ändert sich erst etwas, wenn du wieder würfelst.“; `ui.allHeld` „Alles gehalten. Der Würfel hat nichts zu ändern.“ (der Schlüssel entsteht in Task 2 mit diesem Wortlaut); `ui.modeRerolled` (Task 3); `hint.roll` neu „Würfelt die freien Felder der Folge neu. Gehaltenes, Variante und Liedform bleiben.“; `chordColor.<id>.hint` für die sechs Farben.

- [ ] **Step 1: Tests schreiben** (`holds.spec.js`; Ausgang: Feintuning offen, Zahl `1`, a-Moll, `triads`):
  - Jedes der sechs Felder hat hinter seinem Namen eine Taste `.hold` mit `aria-pressed="false"` und dem Namen „<Feld> halten“; ihr Hinweis ist der Text von `hint.holdOff`.
  - „Aufteilung“ auf „breit“ wählen: ihr Schloss ist an (`aria-pressed="true"`, Hinweis `hint.holdOn`), die anderen aus; die Zahl ist `1.1.0.0`.
  - Zwanzigmal `#roll-progression`: Die Aufteilung bleibt „breit“, das Muster wechselt mindestens einmal.
  - Klick auf das Schloss des Musters hält es, ohne dass sich Zahl oder Takte ändern; ein zweiter Klick gibt es frei.
  - Alle vier gehalten, Würfel: `#tuning-message` sagt den Text von `ui.allHeld`.
  - Ein Chip entfernt: das Schloss der Akkorde ist an; die Auswahlen von Aufteilung, Schluss und Würze sind gesperrt wie heute.
  - `#release-holds` ist ohne Gehaltenes gesperrt; mit Gehaltenem löst ein Klick alle Schlösser, und Zahl, Takte und Akkordfarbe bleiben.
  - Akkordfarbe: `#color-select` hat sechs Einträge mit den Namen aus `de.js`; seine Liste zeigt je Eintrag den Text von `chordColor.<id>.hint`; eine Wahl ändert die Takte (Am wird Am7) und hält die Farbe; nach einem Stilwechsel steht sie noch.
  - Ein Schloss, das nicht greift: Zahl `1.0.2`, 3/4: die Auswahl „Schluss“ trägt `void`, ihr Schloss ist an.
  - Tastatur: Jedes Schloss ist mit Tab erreichbar, Leertaste und Enter schalten es, der Fokus bleibt. Trefferfläche mindestens 24 × 24 px.
  - Die Reihe des Bausteins: `#progression` hat für die Zahl `1.1` acht Chips in einer Zeile; „+“ steht als neuntes Feld in der zweiten. Kein Rack-Baustein scrollt in sich (1600 und 1280 px, acht und zwölf Takte); kein waagerechtes Scrollen bei 360 px.
  - Bei laufender Wiedergabe bleibt ein sichtbarer Hinweis an einem Schloss über drei Schläge stehen. Englisch: kein Text ist ein roher Schlüssel.
- [ ] **Step 2:** `native\build.ps1 -NoTests`, `npx playwright test -c native/tests/ui holds`. Erwartet: rot.
- [ ] **Step 3: Umsetzen** nach der Skizze (`.lbl-row`, `.hold`, `.prog-list`, `.prog-line`, `.prog-head`, `.prog-grid`, `.code-row`, `.free-btn`; die Fassung mit einer Folge ist die Skizze mit „Folgen“ auf 1, ohne den Schalter „Folgen“). Die Texte der sechs Farben schreibt der Umsetzer aus `music.json` `chordColors.table` (was die Farbe aus jeder Grundart macht), je ein Satz, und legt die deutschen Wortlaute im Bericht zur Abnahme vor.
- [ ] **Step 4:** bauen; der Spec ist grün; `npm test`; die ganze Oberflächen-Suite (`npm run test:app`); `node native/tools/ui-check.mjs`.
- [ ] **Step 5: Commit** `feat(ui): a lock at every field the dice can change, a button to release them, and the chord colour as a select with its list`.
- [ ] **Step 6: Zwischenstand.** Die leitende Sitzung legt `.superpowers\try-parts\start.cmd` an (eigener Speicherordner, wie zuvor `try-blocks`) und meldet dem Nutzer den Stand und die Texte der sechs Farben. Sie wartet nicht auf Antwort.

### Task 5: Die Sitzung führt eine Liste von Folgen

Spec: Abschnitte 2, 4, 5 und 7, soweit sie die Liste betreffen; Setzungen 13 und 16. Die Anzahl entsteht in diesem Task nur über eine eingegebene Zahl oder ein Profil.

**Files:**
- Modify: `native/core/src/harmony.h`, `harmony.cpp` (`codeText` 471, `parseCode` 477), `native/core/src/session.cpp` (176 bis 225, `setMeter`, `chooseRoot`, `chooseScale`, `addChord` 336, die Aktionen 594 bis 647, `derived` 1510, `position` 1635, `tables` 1620), `native/core/src/profiles.cpp` (`harmony` 294, `captureParts` 626, `applyParts` 683, `writeSession` 956)
- Modify: `native/PROTOKOLL.md` (`state()`, `position()`, `derived()`, Aktionen, Speicher)
- Modify, damit Seite und Video weiterlaufen (nur die neuen Felder lesen, kein neues Bedienelement): `native/app/ui/progression-code.js` (27, 74, 118: `derived.code.progressions[0]` statt `derived.code`), `progression-editor.js` (62: die Takte der Folge 0), `now-display.js` (31: die Takte der klingenden Folge), `app.js` (381), `native/app/ExportFrame.cpp` (220) und `ExportTests.cpp` (153), und die Specs, die `position.progression` oder `derived.code.options` lesen
- Test: `native/core/tests/test_logic.cpp` (neuer Block „progression list“); eingefroren: `session.json`

**Interfaces:**
- Consumes: Task 1 (`track.progressions`, `progressionSpans`), Task 2 (`held`, `rollCode` mit `keep`), Task 3 (`transposeBars`).
- Produces:
  - `state().progressions`: eine bis drei Einträge der Form aus Task 2. `track.bars` hält ihre Takte hintereinander; `track.progressions` steht nur bei mehr als einer Folge im Track.
  - Zahl als Text: Die Gruppen (je `codeText` einer Zahl wie heute) sind mit `-` verbunden; für eine von Hand geänderte Folge oder eine ohne Zahl schreibt die Sitzung die Gruppe `*`. `parseCode(text)` gibt eine Liste von einer bis drei Zahlen oder `null`; `*` ist ungültig.
  - Aktionen mit dem Feld `progression` (Index, fehlt = 0): `rollProgression { roll, progression }` (die freien Stellen dieser Folge), `setProgressionCode`, `toggleHold` (für `pattern`, `layout`, `ending`, `spice`, `chords`), `addChord`, `removeChord` (dort ist `index` der Takt innerhalb der Folge). `enterProgressionCode { text }` nimmt bis 64 Zeichen, setzt so viele Folgen, wie der Text Gruppen hat, und hält alle ihre Stellen und die Anzahl (`state.held.count`).
  - `derived().code = { text, held, progressions: [{ text, edited, options, sounds }] }`: `text` die ganze Zahl, je Folge ihre Gruppe, `edited`, `options` wie heute für die eine, `sounds` (in diesem Task: wahr für Folge 0, falsch sonst).
  - `position()`: statt `progression` nun `progressions` (je Folge die Liste `{ name, degree, role }`), `playing` (Index der klingenden Folge), `upcoming` (Index der Folge des nächsten Akkords, wenn es eine andere ist, sonst `null`), `index` (der klingende Takt innerhalb der klingenden Folge).
  - `tables().MAX_PROGRESSIONS` = 3; `MAX_CHORDS` (32) gilt je Folge.
  - Profile: Der Teil „harmony“ nimmt eine bis drei Folgen an und dazu `lengths` (die Zahl der Takte je Folge; fehlt die Liste, ist es eine Folge).

- [ ] **Step 1: Tests schreiben** (Block „progression list“; a-Moll, `triads`):
  - Text und `parseCode`: Die Folgen `[7,3,1,2]` und `[4,0,2,0]` ergeben `derived.code.text` `"7.3.1.2-4.0.2.0"`, und `parseCode` liest ihn zurück; `"1-6"` ist `[[1],[6]]`; vier Gruppen, eine leere Gruppe, `"1-*"`, `"1--6"` sind `null`. Ein Text von 59 Zeichen mit drei vollen Gruppen wird gelesen.
  - `enterProgressionCode "1-6"`: zwei Einträge, `track.bars` ist Am Am Dm E Am Dm E Am, `track.progressions` ist `[{0,4},{4,4}]`, alle Stellen beider Folgen und die Anzahl sind gehalten, `derived.code.text` ist `"1.0.0.0-6.0.0.0"`. Danach `"1"`: ein Eintrag, der Track trägt kein `progressions` mehr.
  - `setProgressionCode { code: [6,1,0,0], progression: 1 }`: nur Folge B ändert sich, A behält Zahl, Takte und Merker; `track.progressions` ist `[{0,4},{4,8}]`.
  - `rollProgression { roll, progression: 1 }` nach `toggleHold` (alles frei): A bleibt, B wechselt bei 50 Würfen mindestens einmal.
  - `removeChord { index: 0, progression: 1 }`: B hat drei Takte, `held.chords` von B ist an, `derived.code.text` ist `"1.0.0.0-*"`, `derived.code.progressions[1].edited` ist wahr, A ist unberührt. `addChord` mit `progression: 1` hängt an B an; bei 32 Takten in B die Meldung `ui.progressionFull`, während A noch wachsen kann.
  - `setChordColor sevenths`: Die Takte der Folgen mit Zahl sind die ihrer Zahl in der Farbe, die von Hand geänderte ist umgefärbt wie heute.
  - `setMeter`, `setRoot`, `setScale major` wirken je Folge nach den Regeln aus Task 2 und 3 (je ein Fall mit einer Folge mit Zahl und einer von Hand geänderten).
  - `position` mit einer Form, deren Refrain `progression` 1 trägt (in diesem Task über ein Profil, dessen Teil „form“ das Feld trägt; die Regel dafür kommt in Task 6): im Refrain ist `playing` 1, `index` zählt in B, `progressions[1]` trägt „now“; im letzten Takt der Strophe davor ist `upcoming` 1 und „next“ liegt auf `progressions[1][0]`; sonst ist `upcoming` `null`. Ohne Liedform ist `playing` immer 0.
  - Eine Folge allein: `derived.code` und `position` tragen dieselben Inhalte wie vor diesem Task, nur in der neuen Form (`progressions` mit einem Eintrag, `playing` 0).
  - Profile und „Weitermachen“ mit zwei Folgen, eine davon von Hand geändert: Zahl, Takte, Längen und Merker kommen zurück. Ein Teil mit vier Folgen, mit `lengths`, die nicht zu den Takten passen, oder mit einer Folge über 32 Takten ist fehlerhaft.
- [ ] **Step 2:** bauen; rot.
- [ ] **Step 3: Umsetzen.** `progressionOf(s)` bekommt den Index; „unberührt“ gilt je Folge für ihren Abschnitt der Takte. Die Takte werden an einer Stelle zusammengesetzt (Folgen mit Zahl aus der Zahl, von Hand geänderte behalten ihren Abschnitt), die `track.bars` und `track.progressions` schreibt.
- [ ] **Step 4:** bauen; grün. Eingefrorene Werte annehmen und belegen (geändert haben sich die Form von `derived.code` und `position`; **nicht** `track` und die Ereignisse). `native\build.ps1` (mit der App), `npm test`, die ganze Oberflächen-Suite: grün; die Seite zeigt mit einer Folge dasselbe wie vorher. `PROTOKOLL.md`.
- [ ] **Step 5: Commit** `feat(core): the session keeps a list of progressions, each with its code, its roll and its holds`.

### Task 6: Jeder Liedteil spielt seine Folge

Spec: Abschnitt 3; Setzungen 3, 12, 20.

**Files:**
- Modify: `native/core/data/music.json` (bei `form`), `native/core/src/form_edit.cpp` (`EDITABLE` 128, `stripBlocks` 226), `native/core/src/session.cpp` (`roll` 233, `editPart` 676, `derived` 1544, `applyParts`-Aufrufe 1022 und 1139, `enterProgressionCode`), `native/core/src/profiles.cpp`
- Modify: `native/PROTOKOLL.md` (Songform)
- Test: `native/core/tests/test_logic.cpp` (neuer Block „part progressions“); eingefroren: `session.json`

**Interfaces:**
- Consumes: Task 1 (`section.progression`), Task 5 (Liste der Folgen).
- Produces:
  - Daten `form.progressionOf`: `{ "chorus": 1, "bridge": 2 }`; jede andere Teilart 0.
  - Die Regel: Ein nicht gesperrter Liedteil bekommt die Folge seiner Art, wenn es sie gibt, sonst 0; bei 0 fehlt das Feld. Ein gesperrter Teil behält seine Folge, solange es sie gibt. Angewandt, wenn die Form gewürfelt wird (die eine Stelle `roll` in `session.cpp` 233), wenn sich die Zahl der Folgen ändert (eingegebene Zahl, Profil, später der Schalter) und wenn ein Teil hinzukommt.
  - `editPart { field: "progression", value: n }` mit `n` von 0 bis Anzahl − 1; `null` setzt zurück auf die Regel.
  - `derived().form.blocks[i].progression` (Index, immer da).
  - `derived().code.progressions[i].sounds`: wahr, wenn ein Liedteil die Folge spielt; ohne Liedform nur für Folge 0.
  - `int progressionCap(const Json& form)` (in `session.cpp` oder `form_edit.cpp`): wie viele Folgen die Regel in dieser Form verwendet: 1 ohne Liedform oder ohne Refrain, 2 mit Refrain, 3 mit Refrain und Bridge. Task 7 benutzt es.

- [ ] **Step 1: Tests schreiben** (Block „part progressions“; `enterProgressionCode "1-6-16"` gibt drei Folgen):
  - Vorlage „Pop“ neu gewürfelt, bis eine Form mit Bridge entsteht (die Variante im Test fest): jede Strophe, jedes Intro, Outro, jeder Aufbau und Break hat kein Feld, jeder Refrain `progression` 1, die Bridge 2; `derived.form.blocks` trägt 0, 1, 2 entsprechend; alle drei `sounds` sind wahr.
  - Zwei Folgen (`"1-6"`): die Bridge spielt 0, `progressionCap` ist für diese Form 3, für eine Form ohne Bridge 2, ohne Refrain 1, ohne Form 1.
  - Von drei auf eine Folge (`"1"`): kein Teil trägt das Feld mehr. Zurück auf zwei: die Refrains tragen 1.
  - `editPart progression 1` an einer Strophe: sie trägt 1 und ist gesperrt (wie jedes von Hand geänderte Feld). `rerollForm`: Sie steht noch mit 1 da, die frei gewürfelten Teile folgen der Regel. Nach `"1"` spielt sie 0.
  - `editPart` mit einem Index ohne Folge ist ungültig (nichts ändert sich). `null` setzt die Folge der Art.
  - `copyPart` nimmt das Feld mit. Die Art eines Teils von Strophe auf Refrain ändern lässt seine Folge.
  - Ohne Liedform (`setFormTemplate off`): `sounds` ist nur für Folge 0 wahr; die Einträge bleiben; mit der Form zurück spielen die Refrains wieder 1.
  - Nur die Form neu würfeln (`rerollForm`, `setFormTemplate`, `setFormTarget`, `releaseStructure`): Zahl der Folgen, Zahlen, Takte und Merker bleiben.
  - Ein Profil, das nur die Harmonie mit zwei Folgen bringt, auf eine Sitzung mit einer: die Refrains tragen danach 1.
  - Mit einer Folge trägt keine gewürfelte Form das Feld (so bleiben die eingefrorenen Formen gleich).
- [ ] **Step 2:** bauen; rot.
- [ ] **Step 3: Umsetzen.**
- [ ] **Step 4:** bauen; grün. Eingefrorene Werte: es ändert sich `derived.form.blocks` (das neue Feld); `rollForm`, `normalizeForm`, `editPart` und die anderen Formfunktionen bleiben ohne `--accept` gleich. `PROTOKOLL.md`.
- [ ] **Step 5: Commit** `feat(core): the chorus plays progression B and a bridge C, and a part can be given another one`.

### Task 7: Die Anzahl, und der Würfel über alle Folgen

Spec: Abschnitt 2 („Die Anzahl“, „Eine weitere Folge würfeln“, Tabelle); Setzungen 2, 4 bis 7.

**Files:**
- Modify: `native/core/data/music.json` (bei `blocks`), `native/core/src/harmony.h`, `harmony.cpp` (`patternFor` 176, `rollCode`), `native/core/src/session.cpp` (`applyStyle`, `startState` 399, `setVariant` 493, `surprise` 564, `rollProgression`, `setRichness`, neue Aktion)
- Modify: `native/PROTOKOLL.md`
- Test: `native/core/tests/test_logic.cpp` (neuer Block „progression count“); eingefroren: `session.json` und alles, was eine gewürfelte Sitzung enthält

**Interfaces:**
- Consumes: Task 5, Task 6 (`progressionCap`, die Regel).
- Produces:
  - Daten `blocks.count`: `{ "simple": [1, 0, 0], "medium": [0.25, 0.75, 0], "rich": [0, 0.5, 0.5] }` (Chancen für 1, 2, 3 Folgen bei Schalter 0, 0,5 und 1; dazwischen geradlinig gemischt; ein Feld `styles` darf je Stil eine eigene Tabelle tragen) und `blocks.sameStart`: 0.25.
  - `rollCode(key, beats, color, roll, style, richness, keep, others)`: `others` ist `null` oder die Liste der Zahlen der Folgen davor. Mit `others` `null` oder leer ist das Ergebnis das von Task 2. Sonst: ein Muster, das eine der anderen Folgen hat, scheidet aus (außer es bliebe keines), und ein Muster mit demselben ersten Schritt wie das Muster von `others[0]` zählt `sameStart`-fach.
  - Aktion `setProgressionCount { count }` (1 bis 3): setzt die Anzahl und hält sie; neue Folgen werden gewürfelt, überzählige von hinten entfernt, auch mit Schlössern.
  - `rollProgression { roll }` ohne `progression`: die freien Stellen aller Folgen und die Anzahl. `toggleHold { field: "count" }`.
  - Reihenfolge überall, wo Form und Folgen zusammen gewürfelt werden (`startState`, `setVariant`, `surprise`, `applyStyle`): erst die Form, dann die Anzahl, dann die Folgen, dann die Regel der Liedteile.

- [ ] **Step 1: Tests schreiben** (Block „progression count“):
  - Die Tabelle: Über die Varianten 1 bis 400 (Stil funk, a-Moll, Vorlage „Pop“) liegt der Anteil mit zwei Folgen bei Schalter 50 zwischen 65 und 85 % der Formen mit Refrain; bei Schalter 0 hat jede genau eine; bei Schalter 100 hat keine eine, und drei haben nur Formen mit Bridge.
  - Nie mehr als die Form spielt: Für jede dieser Varianten ist die Anzahl höchstens `progressionCap(form)`. Ohne Liedform (`setFormTemplate off`, dann `newVariant`) immer eine.
  - Folge A wie heute: Mit derselben Variante und Schalter 0 gleicht die Zahl von A der Zahl, die Task 2 ergab (Stichprobe von 50 Varianten gegen `rollCode` mit `keep` und `others` `null`).
  - B passt zu A: Über 400 Varianten mit zwei Folgen haben A und B nie dasselbe Muster (a-Moll hat genug); der Anteil der Paare mit demselben ersten Schritt liegt unter dem Anteil, den ein Zug ohne `sameStart` ergäbe (beide im Test gezählt).
  - `setProgressionCount 3` aus einer Folge: drei Einträge, B und C frei und gewürfelt, `held.count` wahr; die Refrains tragen 1, eine Bridge 2. `setProgressionCount 1`: ein Eintrag, kein Teil trägt das Feld. Mit gehaltener Anzahl 1 bleibt es über 50 Varianten und über jeden Schalter bei einer.
  - Der Würfel entfernt nichts Gehaltenes: zwei Folgen, an B `layout` gehalten, Anzahl frei, Schalter 0, 50 Würfe über `rollProgression` ohne Index: es bleiben zwei, und B behält seine Aufteilung. Mit freiem B sinkt die Anzahl auf eine.
  - Umfang der Würfel: `rollProgression { progression: 1 }` lässt A und die Anzahl; ohne Index ändert es über 50 Würfe A, B und die Anzahl je mindestens einmal (Schalter 50).
  - Hin und zurück: `setRichness 0`, dann wieder 50, ergibt dieselbe Anzahl und dieselben Zahlen wie vorher (nichts gehalten); `setStyle rock` und zurück ebenso.
  - „Überraschung“ mit neuer Variante: Anzahl und Folgen neu, alle Merker falsch, auch `held.count`.
  - Die Anzahl sinkt, während die Wiedergabe in einem Teil steht, der die entfernte Folge spielte: `position` gibt `playing` 0 und einen gültigen Akkord.
  - Alles frei gewürfelt nennt keine Meldung; alles gehalten (auch die Anzahl) und `rollProgression` ohne Index: `ui.allHeld`.
- [ ] **Step 2:** bauen; rot.
- [ ] **Step 3: Umsetzen.** Der Wurf für die Anzahl und für eine neu hinzukommende Folge wird aus dem Wurf von A abgeleitet (ein eigener Zweig des Zufalls je Zweck), damit dieselbe Lage dasselbe ergibt. Jede Folge merkt sich ihren Wurf.
- [ ] **Step 4:** bauen; grün. Eingefrorene Werte annehmen und belegen: Jetzt ändern sich Tracks und Ereignisse gewürfelter Sitzungen (die Vorgabe hat oft zwei Folgen). Belegen, dass sich in Fällen mit Schalter 0 oder ohne Refrain am Track nichts ändert. `parity.json` bleibt ohne `--accept` gleich. `PROTOKOLL.md`.
- [ ] **Step 5:** `native\build.ps1`, `npm test`, die ganze Oberflächen-Suite. Ab jetzt beginnt eine Sitzung oft mit zwei Folgen: Ein Spec, der eine Folge voraussetzt, stellt sie her (`plainProgression` aus `chord-helpers.js` oder eine eingegebene Zahl), statt seine Erwartung zu lockern. Bis Task 8 zeigt der Baustein nur Folge A; das ist ein Zwischenstand des Zweigs.
- [ ] **Step 6: Commit** `feat(core): the dice gives a song one to three progressions as the form can play them, and the user sets how many`.

### Task 8: Der Baustein „Folge“ mit mehreren Folgen

Spec: Abschnitt 6, „Im Baustein Folge“ und „Kopfleiste und Startseite“; Setzungen 12, 14, 15, 16.

**Files:**
- Create: `native/tests/ui/progression-list.spec.js`
- Modify: `native/app/ui/index.html`, `app.css`, `progression-code.js`, `progression-editor.js`, `hints.js`, `app.js` (381: Akkordzeile der Startseite), `i18n/de.js`, `en.js`, `native/PROTOKOLL.md`
- Modify: `native/tests/ui/chord-helpers.js`, `progression-code.spec.js`, `now-display.spec.js` (409 bis 457: die Kopfleiste mit einer Zahl aus drei Gruppen), `layout.spec.js`, `start.spec.js`, `native/tools/page-check.mjs`

**Interfaces:**
- Consumes: Task 5 (`derived().code.progressions`, `position().progressions`, `playing`, die Aktionen mit `progression`), Task 6 (`sounds`), Task 7 (`setProgressionCount`, `held.count`), Task 4 (`hold.js`, das Markup der Zeile).
- Produces:
  - Je Folge eine Zeile `.prog-line[data-progression]` in `#progression-list`. Die Chips der Folge 0 liegen weiter in `#progression`, die der anderen in `.prog-chips[data-progression]`. Vorn bei mehr als einer Folge die Wahltaste `.prog-letter` (`role="radio"`, Name `t('ui.progressionLetter', { letter })`, Klasse `sounding` an der klingenden), darunter das Schloss der Akkorde.
  - Die gewählte Folge kennt nur die Seite (`selected` in `progression-code.js`, von `progression-editor.js` gelesen über eine exportierte Funktion `selectedProgression()`). Sinkt die Anzahl darunter, ist es 0.
  - `#add-btn` steht hinter dem letzten Chip der gewählten Folge; `addChord` und `removeChord` tragen `progression`.
  - `#count`: Schalter mit drei Stellungen (`name="count"`, Werte 1, 2, 3) mit Schloss, neben `#color-select`. `#roll-progression` trägt in `<b id="roll-letter">` den Buchstaben der gewählten Folge und schickt `progression`; `#play-code-roll` und `#new-progression` schicken keins.
  - `#progression-code` mit `maxlength="64"`; `#play-code` zeigt die ganze Zahl, bei zu wenig Platz am Ende mit „…“ gekürzt.
  - `hints.js`: Ein Element mit `data-hint-text` zeigt diesen Text statt eines Schlüssels (für die ganze Zahl an `#play-code`).
  - Startseite: `#chords` zeigt bei mehr als einer Folge je Folge „A: Am – F – C – G“, die Folgen durch „ · “ getrennt.
  - Textschlüssel: `ui.count` „Folgen“; `hint.count` „Wie viele Folgen der Song hat. Der Refrain spielt B, eine Bridge C, alles andere A. Solange das Feld frei ist, bestimmt der Würfel die Anzahl.“; `ui.progressionLetter` „Folge {letter}“; `hint.pickProgression` „Wählt die Folge, deren Bausteine rechts stehen und die der Würfel im Baustein würfelt.“; `hint.rollOne` „Würfelt die freien Felder dieser Folge neu. Gehaltenes, Variante und Liedform bleiben.“; `hint.roll` „Würfelt die freien Felder aller Folgen und die Anzahl neu. Gehaltenes, Variante und Liedform bleiben.“; `hint.silent` „Diese Folge spielt gerade kein Liedteil. Gib sie einem Teil im Feld „Folge“, oder nimm eine Form mit Refrain oder Bridge.“; `hint.silentNoForm` „Ohne Liedform spielt nur Folge A.“; `hint.release` neu „Gibt alle gehaltenen Felder der Folgen wieder frei. Es ändert sich erst etwas, wenn du wieder würfelst.“

- [ ] **Step 1: Tests schreiben** (`progression-list.spec.js`; Ausgang: Feintuning offen, a-Moll, `triads`, Zahl `1-6`):
  - Zwei Zeilen mit den Buchstaben A und B; A ist gewählt (`aria-checked`); rechts stehen Muster 1 und die Bausteine von A; der Würfel trägt „A“.
  - Klick auf B: rechts stehen die Bausteine von B; eine Wahl in „Aufteilung“ ändert nur B (Zahl `1.0.0.0-6.1.0.0`), das Schloss der Aufteilung ist an, nach einem Klick zurück auf A ist es dort aus.
  - Der Würfel im Baustein bei gewähltem B und freiem B: über 20 Klicks bleibt die Gruppe von A, die von B wechselt. Der Würfel der Kopfleiste ändert über 20 Klicks beide (alles frei).
  - Pfeiltasten in der Gruppe der Buchstaben wechseln die gewählte Folge; ein Klick auf einen Chip von B wählt B und entfernt den Akkord (die Zahl endet auf `-*`, das Schloss der Akkorde von B ist an).
  - „+“ steht hinter dem letzten Chip der gewählten Folge und hängt dort an.
  - Schalter „Folgen“: auf 3 entstehen drei Zeilen, sein Schloss ist an; auf 1 bleibt eine Zeile ohne Buchstaben, und der Würfel trägt keinen; die Zahl hat eine Gruppe. War B gewählt und die Anzahl sinkt auf 1, zeigt die rechte Seite A.
  - Beim Spielen (Form mit Refrain): Der Buchstabe der klingenden Folge trägt `sounding`; im Refrain trägt ein Chip von B die Rolle „now“, im letzten Takt davor ein Chip von B „next“.
  - Eine Folge, die kein Teil spielt (drei Folgen, Form ohne Bridge): die Zeile C ist gedämpft und trägt den Hinweis von `hint.silent`; ohne Liedform tragen B und C `hint.silentNoForm`.
  - Zahl: `#progression-code` zeigt drei Gruppen ganz; eingegeben `7.3.1.2-4.0.2.0-5.1.0.0` ergibt drei Zeilen. Kopfleiste 1280 bis 1600 px, beide Sprachen, mit dieser Zahl: eine Zeile; wo `#play-code` kürzt, endet es auf „…“ und sein Hinweis zeigt die ganze Zahl.
  - Platz: drei Folgen zu je acht Takten (`1.1-6.1-16.1`): bei 1600 px scrollt weder der Baustein noch die Liste; jede Folge steht in einer Zeile. Eine Folge von Hand auf 32 Takte gebracht, 1280 px: nur `#progression-list` scrollt senkrecht, nichts waagerecht. Lange Namen (C♯m7♭5 in passender Tonart, ein geteilter Takt): der Name bleibt in seinem Feld.
  - Startseite: `#chords` zeigt „A: Am – Am – Dm – E · B: Am – Dm – E – Am“; `#new-progression` würfelt alle Folgen.
  - Englisch: kein Text ist ein roher Schlüssel. Bei laufender Wiedergabe bleibt die offene Liste einer Auswahl offen.
- [ ] **Step 2:** bauen; rot.
- [ ] **Step 3: Umsetzen** nach der Skizze (zweite Fassung: `.prog-list`, `.tab` wird `.prog-letter`, `.dice b`, der Schalter „Folgen“ neben der Akkordfarbe, „Würfel“ neben „Würze“).
- [ ] **Step 4:** bauen; der Spec ist grün; `npm test`; die ganze Oberflächen-Suite; `node native/tools/ui-check.mjs`.
- [ ] **Step 5: Commit** `feat(ui): the module shows all progressions of the song one below the other, a switch sets how many, and the module's dice rolls the chosen one`.

### Task 9: Display, Liedform und Video zeigen die Folge

Spec: Abschnitt 6, „Außerhalb des Bausteins“; Setzung 22.

**Files:**
- Modify: `native/app/ui/index.html` (154 bis 161, 224 bis 245), `app.css`, `now-display.js`, `form-strip.js`, `i18n/de.js`, `en.js`, `native/PROTOKOLL.md`
- Modify: `native/app/ExportFrame.cpp` (219 bis 254: die Buchstaben; die Takte der klingenden Folge zeichnet es seit Task 5), `native/app/ExportTests.cpp` (153)
- Test: `native/tests/ui/now-display.spec.js`, `form-strip.spec.js`

**Interfaces:**
- Consumes: Task 5 (`position().progressions`, `playing`, `upcoming`, `index`), Task 6 (`derived().form.blocks[i].progression`, `editPart progression`).
- Produces:
  - `#now-letter` und `#next-letter` in `#now-lcd`: der Buchstabe der klingenden Folge, und der der kommenden, solange `upcoming` nicht `null` ist (als „▸ B“). Leer bei einer Folge. `#now-bars` zeigt die Takte von `progressions[playing]`.
  - `.part-letter` in jedem Liedteil des Streifens (nur bei mehr als einer Folge); der Name des Teils für Vorleser nennt die Folge.
  - `#part-prog`: LCD-Auswahl „Folge“ im Inspektor (`form.insp.progression` „Folge“, Hinweis `hint.partProgression` „Welche Folge dieser Teil spielt. Beim Würfeln der Form spielt der Refrain B, eine Bridge C, alles andere A.“), schickt `editPart { field: "progression", value }`; bei einer Folge gesperrt.
  - Das Bild des Exports zeichnet die Takte von `progressions[playing]` und, bei mehr als einer Folge, die Buchstaben wie das Display.

- [ ] **Step 1: Tests schreiben:**
  - `now-display.spec.js` (Zahl `1-6`, eine Form mit Strophe 8 und Refrain 8): in der Strophe steht „A“ in `#now-letter`, `#next-letter` ist leer, `#now-bars` zeigt Am Am Dm E; im letzten Takt der Strophe steht „▸ B“ und `#play-next` nennt den ersten Akkord von B; im Refrain steht „B“, `#now-bars` zeigt Am Dm E Am mit dem klingenden Takt im Bild. Mit einer Folge sind beide Buchstaben leer. Der Name des Displays für Vorleser bleibt `ui.nowNext`.
  - `form-strip.spec.js`: Jeder Teil trägt den Buchstaben seiner Folge; mit einer Folge keinen. `#part-prog` zeigt die Folge des gewählten Teils; eine Wahl ändert den Buchstaben am Teil und sperrt den Teil; mit einer Folge ist die Auswahl gesperrt. Der Inspektor scrollt bei 1280 × 720 nicht waagerecht.
  - `ExportTests.cpp`: Ein `position()` mit zwei Folgen und `playing` 1 zeichnet so viele Felder, wie B Takte hat (die vorhandene Prüfung des Bildes mit dem neuen Feld).
- [ ] **Step 2:** bauen; rot.
- [ ] **Step 3: Umsetzen** nach der Skizze (`.now-letter`, `.next-letter`, `.part-letter`, das Feld „Folge“).
- [ ] **Step 4:** `native\build.ps1` (mit der App, wegen `ExportFrame.cpp`); die Specs sind grün; `npm test`; die ganze Oberflächen-Suite; `node native/tools/ui-check.mjs`; `node native/tools/track-page-check.mjs`.
- [ ] **Step 5: Commit** `feat(ui): the display, the form's strip and the exported video show which progression plays, and a part can be given another one`.

### Task 10: Messung, Hörpaare, Abschluss und Tor G6

Spec: Abschnitt „Prüfung“; Setzung 6.

**Files:**
- Modify: `native/tools/progression-stats.mjs` (zählt je Stil und Schalterstellung die Songs mit einer, zwei, drei Folgen), `native/tools/style-ab.mjs` oder ein neues `native/tools/parts-ab.mjs` (Hörpaare), `native/UEBERGABE.md` (neuer Abschnitt)

- [ ] **Step 1:** auf dem letzten Stand: `native\build.ps1` (ctest), die Logiktests, `npm test`, `npm run test:app` ganz, `node native/tools/ui-check.mjs`, `node native/tools/sound-compare.mjs` (unverändert erwartet).
- [ ] **Step 2: Zählung.** Je Stil und Schalterstellung über die Varianten 1 bis 500: Anteil mit einer, zwei, drei Folgen; Anteil der Songs, in denen eine Folge nicht klingt (muss 0 sein, solange der Würfel die Anzahl bestimmt). In den Bericht.
- [ ] **Step 3: Realismus-Messung** gegen den Stand vor diesem Zweig (`sh C:/dev/samples-raw/study-generator/realism/run.sh …`, lange Laufzeit, als Hintergrundbefehl): Gesamtabstand nicht schlechter als vorher plus 0,05.
- [ ] **Step 4: Hörpaare** für den Nutzer nach `.superpowers/audio-ab/progression-parts` (mit `ab-open.cmd`), mit Liedform: je Stil derselbe Song (dieselbe Variante) mit einer Folge („Vorher“) und mit dem, was der Würfel bei „mittel“ liefert („Nachher“); dazu zwei Songs mit drei Folgen. `LIESMICH.txt` nennt je Paar die Zahlen und die Form mit den Buchstaben.
- [ ] **Step 5:** Bilder der echten App über einen vorübergehenden Spec auf dem unsichtbaren Desktop: Einstellen bei 1600 und 1280 px mit drei Folgen, die offene Liste der Akkordfarbe, ein Hinweis an einem Schloss, der Fokus beim Spielen im Refrain; nach `.superpowers/sketch-parts/app/`.
- [ ] **Step 6:** Schlussdurchsicht über den Zweig ab `a2e1757` (ein frischer Reviewer), eine Korrekturrunde, eine Gegenprüfung.
- [ ] **Step 7:** Abschnitt in `native/UEBERGABE.md`: was gebaut ist, was sich am Verhalten geändert hat (Akkordfarbe bleibt beim Stilwechsel, Akkorde wandern mit dem Grundton, `profiles.json` Version 4), die Zahlen, Entscheidungen ohne den Nutzer mit ihren Kosten, die Texte der sechs Farben, Offenes. Commit `docs: handover of several progressions per song and of holding fields`.
- [ ] **Step 8: Tor G6.** Dem Nutzer berichten: ein Schritt zum Hören (`ab-open.cmd`), ein Schritt zum Ausprobieren (`.superpowers\try-parts\start.cmd`), die Bilder, die Zahlen, die offenen Entscheidungen (Tabelle der Anzahl, Regel für B). Nicht zusammenführen.
