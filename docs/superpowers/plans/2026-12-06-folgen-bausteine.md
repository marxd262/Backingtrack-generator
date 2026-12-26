# Folgen aus Bausteinen, sprechende Zahl, Spielweise je Stil (Gesamtplan)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Tracks der App unterscheiden sich hörbar, und der Nutzer lenkt das leicht: Folgen aus Bausteinen (auch mit Akkorden außerhalb der Tonart) mit einer teilbaren Zahl, danach eigene Spielmuster je Stil, mehrere Folgen je Song und ein Editor, der zeigt, was passt.

**Architecture:** Alles Musikalische steht als Daten in `native/core/data/*.json`; der Kern in C++ baut daraus Takte (`track.bars`) über eine Kette von Bausteinen und hält den Zustand in der Sitzung; die Seite in der WebView zeigt nur, was die Sitzung meldet, und schickt Aktionen. Der Kern würfelt nicht selbst: Zufallszahlen kommen mit der Aktion von der Seite.

**Tech Stack:** C++20 im Kern (`native/core`, nlohmann/json), JUCE nur in `native/app`, WebView2 mit einer Seite aus einfachem JavaScript ohne Framework (`native/app/ui`), Node 22 und Playwright für Werkzeuge und Oberflächen-Tests, CMake und ctest über `native\build.ps1`.

**Spec:** [docs/superpowers/specs/2026-12-06-folgen-bausteine-design.md](../specs/2026-12-06-folgen-bausteine-design.md). Der Plan setzt sie um; wer einen Task ausführt, liest beide. Wo Plan und Spec sich widersprechen, gilt die Spec, und der Widerspruch wird gemeldet.

**Wie dieser Plan gelesen wird:** Er hat fünf Phasen (0 bis 4), jede mit einer Prüfung am Ende; Phase 0 und 1 teilen sich einen Zweig, die anderen haben je einen eigenen. Phase 0 und 1 sind bis auf Schritte ausgeschrieben. Die übrigen nennen, was feststeht, was vorher mit dem Nutzer zu klären ist, wo im Code angesetzt wird und woran die Phase gemessen wird; ihre Tasks werden beim Start der Phase in einem eigenen Plan ausgeschrieben, weil sie von Entscheidungen des Nutzers und von Messwerten abhängen.

**Stand:** Dritte Fassung (2026-12-06). Ein frischer Reviewer hat die erste gegen den Code geprüft; seine Befunde sind eingearbeitet (Liste am Ende der Spec). Danach hat der Nutzer entschieden: Akkorde außerhalb der Tonart gehören in Phase 1, und `feat/amp-presets` ist nach `develop` gekommen (`0c0897a`). Die Teile, die seit der Durchsicht dazugekommen sind (Task 3, Task 9, die Würz-Arten `approach` und `follow`), hat niemand gegengelesen. Kein Task dieses Plans ist gelaufen.

---

## Einstieg für jemanden ohne Vorwissen

### Wo was liegt

| Pfad | Inhalt |
|---|---|
| `native/core/data/music.json` | Tabellen der Musik: `progressions` (Grundmuster je Skalenart), `styles`, `chordColors`, `modes`, `chords` (je Akkordart `on`: auf welchen Grundarten sie sitzt), `form` … |
| `native/core/data/grooves.json` | Spielmuster je Mustersatz (Schlagzeug, Bass, Akkorde) |
| `native/core/src/harmony.cpp`, `harmony.h` | Folgen und was die Anzeigen daraus lesen (`progressionFor`, `colorProgression`, `colorChord`, `stepBase`, `ChordIndex`, `romanDegree` …) |
| `native/core/src/track.cpp`, `track_internal.h` | Prüfung und Normalisierung eines Tracks (`trackErrors`, `normalizedTrack`, `allowedChords`, `chordOptions`, `chordName`, `spelledNames`) |
| `native/core/src/session.cpp` | die Sitzung: Zustand, Aktionen, `state()`, `derived()`, `tables()`, `position()` |
| `native/core/src/generator.cpp` | macht aus einem Track den Ereignisstrom der Band |
| `native/core/src/form_roll.cpp` | würfelt die Liedform |
| `native/core/src/profiles.cpp` | Profile und gemerkte Sitzung (Teile wie `harmony`, `variant`, `form`; `sessionFields`, `readSession`, `writeSession`) |
| `native/core/tests/test_logic.cpp` | Tests der Logik; eingefrorene Werte unter `native/core/tests/golden/logic/` (der Kopf der Datei erklärt `--accept`) |
| `native/core/tools/session.cpp` | `btg_session.exe`: spielt eine Liste von Aktionen ab und schreibt nach jeder einen Datensatz (`change`, `state`, `track`, bei geändertem Song `events`) |
| `native/app/ui/` | die Seite: `index.html`, `app.js`, Bausteine wie `progression-editor.js`, `chord-color.js`, `rhythm.js`, `lcd-select.js`, `knob.js`, `page-storage.js`; Texte in `i18n/de.js` und `en.js` |
| `native/tests/ui/` | Oberflächen-Tests gegen die echte App (Playwright); `fixture.js` (`answered`, `fromSession`, `chooseLanguage`), `core.js` (spielt Aktionen über `btg_session` ab) |
| `native/tools/` | Prüf- und Messwerkzeuge (Node) |
| `native/PROTOKOLL.md` | Vertrag zwischen Sitzung und Seite: jede Aktion, jedes Feld. Wird mit jeder neuen Aktion nachgeführt. |
| `native/UEBERGABE.md` | Stand und Entscheidungen je Arbeitsblock; am Ende jeder Phase ein neuer Abschnitt |
| `C:\dev\samples-raw\study-generator\` | außerhalb des Repos: Studie der 35 echten Tracks (`harmony.txt`, `rhythm.txt`, `real-rhythm.json`) und die Realismus-Messung (`realism\`) |

### Befehle

| Zweck | Aufruf |
|---|---|
| Kern bauen und Kerntests | `native\build.ps1 -NoApp` (PowerShell) |
| alles bauen und testen | `native\run_tests.cmd` |
| App starten (für den Nutzer) | `native\start.cmd` |
| Unit-Tests der Werkzeuge und Seitenbausteine | `npm test` |
| Oberflächen-Tests | `npm run test:app` (startet die App unsichtbar auf einem eigenen Windows-Desktop) |
| nur die Logiktests | `native\build\core\Release\btg_logic_tests.exe native\core\tests\golden\logic` |
| eingefrorene Logikwerte annehmen | derselbe Aufruf mit `--accept`; danach den Diff der Dateien ansehen und mit der Änderung committen |
| eingefrorenen Klang annehmen | `node native/tools/sound-compare.mjs` (Kopf der Datei erklärt `--freeze`) |
| Aktionen abspielen | `native\build\core\Release\btg_session.exe <steps.json> <out.json>`; `steps.json` ist eine Liste von Aktionstexten |
| Realismus messen | `sh C:/dev/samples-raw/study-generator/realism/run.sh <Ordner mit btg_session.exe und btg_render.exe> <absoluter Zielordner>` (braucht die Demucs- und Basic-Pitch-Umgebungen unter `C:\dev\samples-raw\tools`, läuft lange) |

### Wie eine Aktion gebaut ist

In `session.cpp` steht eine Tabelle von Aktionen. Ein Eintrag hat den Namen, eine Prüfung `(state, action) -> bool`, die Ausführung `(Step&)` und wahlweise eine dritte Funktion „derselbe Wert noch einmal“. `Step` gibt Zugriff auf den Zustand (`x.s`), den Track (`x.t()`), die Aktion (`x.a`) und die Merker (`x.restartIfPlaying(inPlace)`, `x.applyLive(patterns)`). Vorbild für alles Neue: `newVariant`, `addChord`, `setChordColor` und die Hilfen `deriveBars`, `derivedBars`, `applyStyle`, `setChordColorOf`, `setMeter`, `chooseRoot`, `chooseScale`. Eine ungültige Aktion ändert nichts und meldet nichts; die Seite erfährt davon nichts. Soll die Seite eine Ablehnung zeigen, ist die Aktion gültig und setzt `state.notice` (ein Textschlüssel) und zählt `state.refusals` hoch, wie `addChord` bei voller Folge; `progression-editor.js` sagt den Hinweis in `#tuning-message` an.

## Global Constraints

- Antworten an den Nutzer auf Deutsch; Commit-Nachrichten auf Englisch; Bezeichner und Kommentare im Kern auf Englisch, Kommentare in `native/app/ui` auf Deutsch (wie vorhanden).
- Jede Phase auf einem eigenen Zweig. Nie nach `develop` zusammenführen und nie pushen; beides macht der Nutzer oder sagt es an.
- Quelltext mit dem Edit-Werkzeug ändern, nicht mit Skripten, die viele Dateien auf einmal umschreiben. Keine Änderung an `.github/workflows` ohne sein Ja.
- Tests und Prüfungen dürfen die App nicht sichtbar starten: nur über `npm run test:app` oder `startApp` aus `native/tools/app-window.mjs`; `BTG_SHOW=1` nicht setzen.
- Der Kern würfelt nicht und liest keine Uhr: jede Zufallszahl steht in der Aktion.
- Die fünf Bauregeln der Spec gelten in jeder Phase. Listen in den Daten werden nur am Ende erweitert, nie umsortiert.
- Die Seite scrollt nie waagerecht; senkrecht ist in Ordnung. Nichts verkleinern, was Sicht nimmt. Vorhandene Bausteine verwenden (Chips, `createLcdSelect`, die Knöpfe aus `knob.js`, Popover). Jeder feste Text der Seite steht in `i18n/de.js` und `en.js`; Musternamen kommen aus den Daten, und ein Baustein ohne Übersetzung zeigt seine `id`.
- Jede Änderung an der Erzeugung wird mit Zählung und Realismus-Messung vorher und nachher belegt; was die Messung verschlechtert (mehr als 0,05 im Gesamtabstand) oder der Nutzer beim Hören ablehnt, geht zurück.
- Geänderte eingefrorene Werte werden angenommen (`--accept`, `--freeze`) und im Commit benannt: welche Funktionen, welche Fälle, warum.
- Hörpaare liegen unter `.superpowers/audio-ab/<name>/` mit `ab-open.cmd`; nach seiner Abnahme löschen. Subagenten löschen ihre eigenen Render-Ordner vor dem Bericht.
- `native/PROTOKOLL.md` wird mit jeder neuen Aktion und jedem neuen Feld nachgeführt, `native/UEBERGABE.md` am Ende jeder Phase.

## Review Focus

1. **Altes Profil ohne Zahl:** Ein Profil oder eine gemerkte Sitzung von vor Phase 1 lädt wie bisher; die Folge zeigt „bearbeitet“ statt einer Zahl; Würfel, Musterwahl und ein Wechsel des Grundtons funktionieren danach. Test in Task 7.
2. **Taktart ohne Takthälfte (3/4, 5/4, 6/8):** Bausteine mit geteilten Takten stehen nicht zur Wahl und haben von Hand gesetzt keine Wirkung; kein Absturz, die Zahl bleibt. Test in Task 5.
3. **Wechsel der Skalenart mit einer Musternummer, die es dort nicht gibt** (über `setScale` oder „Überrasch mich“): die Sitzung würfelt neu und hält nie eine ungültige Zahl. Test in Task 6.
4. **Eingefügte Zahl, die keine ist** („12.“, „0.0.0.0“, „99“, Buchstaben, leer): die Seite zeigt eine Meldung, die Folge bleibt. Tests in Task 5 (Lesen), Task 6 (Hinweis) und Task 8 (Feld).
5. **Lange Folge in der Anzeige (von Hand bis 32 Takte):** die Reihe der Chips bricht um, nichts scrollt waagerecht, der spielende Takt ist auch jenseits von Takt 12 markiert. Test in Task 8.

## Modellwahl

Preise der API als Anhalt (Liste im Skill `claude-api`, Stand 2026-11-03, je Million Token Eingabe/Ausgabe): Fable 5.2 8 $/40 $, Opus 5.5 4 $/20 $, Sonnet 5.5 2 $/10 $, Haiku 5.5 0,10 $/0,50 $. Im Verhältnis 80 : 40 : 20 : 1. Wie der Tarif des Nutzers zählt, steht dort nicht; das Verhältnis bleibt der Anhalt.

| Arbeit | Modell | Warum |
|---|---|---|
| Gespräche mit dem Nutzer, Entwürfe der Phasen 2 bis 4, die Tore | Fable | Entscheidungen mit Folgen quer durch die App; hier zahlt sich das stärkste Modell aus |
| Durchsicht jeder Phase vor der Übergabe; Messung deuten und Gewichte nachziehen | Fable, ersatzweise Opus | wenig Token, großer Hebel |
| Fakten eines Plans am Code nachprüfen; Diff der eingefrorenen Werte lesen | Opus | genaues Lesen großer Dateien; die Durchsicht dieses Plans lief so und fand drei Blocker |
| Kern in C++ mit festgelegtem Verhalten (Tasks 3, 5, 6, 7; `ChordIndex` in Phase 3) | Opus | die Spec nimmt die Entscheidungen ab, Fable bringt hier wenig mehr |
| Werkzeuge, Daten nach Tabelle eintragen, Seite nach vorhandenen Bausteinen verdrahten, Oberflächen-Tests nach vorhandenen Specs, Texte, Doku nachführen (Tasks 0, 1, 4, 8, 9, Teile von 10) | Sonnet | klar umrissene Arbeit nach Vorbild |
| Messläufe starten und Zahlen berichten, Hörpaare rendern, Zählungen abschreiben, Fundstellen sammeln | Haiku | reine Fleißarbeit; hier ist jedes größere Modell verschenkt |

Leitende Sitzung: Mit diesem Plan kann sie auf Opus laufen und Fable nur für die Tore und die Durchsicht holen. Subagenten über das Agent-Werkzeug mit `model: "opus" | "sonnet" | "haiku"`. Früh einen Aufruf probieren: Am 2026-11-18 lehnte die Rechteprüfung Implementierer-Subagenten ab, bis der Nutzer seine Einstellungen anpasste. Wird ein Aufruf abgelehnt, nicht mit Varianten weiterprobieren, sondern in der Hauptsitzung arbeiten und es ihm sagen. In jeden Auftrag gehören: Änderungen bleiben uncommittet (die leitende Sitzung prüft und committet), kein Push, keine CI-Dateien, Tests unsichtbar, eigene Render-Ordner löschen.

## Tore (Entscheidungen des Nutzers)

| Tor | Wann | Was er entscheidet |
|---|---|---|
| G0 | entschieden am 2026-12-06 | Ausgangsstand `develop` mit den Amp-Presets; Akkorde außerhalb der Tonart in Phase 1 |
| G1 | vor Task 8 | Skizze der Bedienung für Phase 1 (Vorschlag in der Spec, Abschnitt „Die Oberfläche“). Als Bild oder klickbare Seite zeigen, nicht nur beschreiben. |
| G2 | Ende Phase 1 | Hörurteil zu den Paaren `richness` 0 / 50 / 100; Vorgabewert; ob die Startlisten bleiben. Danach Zusammenführen auf seine Ansage. |
| G3 | Start Phase 2 | Entwurf der Spielweise (Fragen in Phase 2). |
| G4 | Start Phase 3 und Phase 4 | Darstellung mehrerer Folgen; Aussehen und Wörter der Markierungen. |

---

# Phase 0: Arbeitsbaum und Ausgangswerte

Zweig `feat/progression-blocks` ab `develop` (Stand `0c0897a` oder neuer), in einem eigenen Arbeitsbaum (wie `C:\dev\git\backingtrack-generator-ui`), damit der Hauptordner auf seinem Zweig bleibt. Spec und Plan liegen noch uncommittet im Hauptordner; sie sind der erste Commit des neuen Zweigs.

### Task 0: Arbeitsbaum, Schalter für `btg_session`, Ausgangsprogramme

**Modell:** Sonnet (oder die leitende Sitzung).

**Files:**
- Modify: `native/core/tools/session.cpp`

**Interfaces:**
- Produces: `btg_session <steps.json> <out.json> [--no-events]`. Mit dem Schalter trägt kein Datensatz `events`. Ohne ihn ist die Ausgabe Byte für Byte wie heute. Grund: Jeder Schritt, der den Song ändert, schreibt sonst den ganzen Ereignisstrom (gemessen: 60 Varianten zu je 3 Schritten ergeben 124 MB).

- [ ] **Step 1:** `git worktree add ../backingtrack-generator-blocks -b feat/progression-blocks develop`; die beiden Dateien `docs/superpowers/specs/2026-12-06-folgen-bausteine-design.md` und `docs/superpowers/plans/2026-12-06-folgen-bausteine.md` dorthin verschieben und committen (`docs: design and plan for progressions from blocks`).
- [ ] **Step 2:** Im Arbeitsbaum `native\build.ps1 -NoApp`. Erwartet: alle Kerntests grün.
- [ ] **Step 3:** Schalter einbauen. Prüfen: eine Schrittliste mit `start { variant: 1 }` und `newVariant { variant: 2 }` einmal ohne und einmal mit `--no-events` abspielen; ohne ist die Datei wie vor der Änderung (Vergleich mit einer Ausgabe des Programms von Step 2), mit dem Schalter kommt `"events"` in der Datei nicht vor und `state` und `track` sind gleich.
- [ ] **Step 4: Commit** `feat(tools): btg_session can leave the events out of its records`.
- [ ] **Step 5:** `btg_session.exe` und `btg_render.exe` aus `native\build\core\Release\` nach `C:\dev\samples-raw\study-generator\bin-before-blocks\` kopieren (die Programme „vorher“).

### Task 1: Zählwerkzeug `progression-stats.mjs`

**Modell:** Sonnet.

**Files:**
- Create: `native/tools/progression-stats.mjs`
- Vorbild: `native/tools/style-ab.mjs` und `C:\dev\samples-raw\study-generator\realism\make.mjs` (Aufruf von `btg_session.exe`)

**Interfaces:**
- Produces: `node native/tools/progression-stats.mjs <Ordner mit btg_session.exe> [--n 500] [--richness <0..100>] [--out <datei.json>]`. Je Stil und Skalenart (a-Moll mit Skala `minor`, A-Dur mit Skala `major`) eine Zeile: `shapes` (Zahl verschiedener Gestalten), `top` (Anteil der häufigsten Gestalt, Prozent), `bars` (Häufigkeit je Taktzahl), `split` (Anteil geteilter Takte), `outside` (Anteil der Akkorde außerhalb der Tonart). Die **Gestalt** einer Folge ist die Liste ihrer Akkorde als Grundton mit Dauer in Schlägen, ohne Akkordart. „Außerhalb der Tonart“ nach der Regel von `chordNotInKey` (`track.cpp` Zeile 427 bis 434): der Grundton ist keine Stufe von `allowedChords`, oder die Akkordart sitzt nach `music.json` `chords[<art>].on` nicht auf der Grundart dieser Stufe. `--self-test` prüft die Rechenfunktionen ohne Programm.

- [ ] **Step 1: Selbsttest schreiben.** Reine Funktionen `shapeOf(bars)` und `summarize(listOfBars, allowed, chordsTable)`; im Selbsttest: `Am F G Am` und `Am7 Fmaj7 G7 Am7` haben dieselbe Gestalt; zwei gleiche Gestalten und eine andere ergeben `shapes 2`, `top 67`; ein Takt mit `change` unter vier Takten ergibt `split 25`; `E7` in C-Dur und `Fm` in C-Dur zählen als außerhalb, `E` in a-Moll und `Asus2` in a-Moll nicht.
- [ ] **Step 2:** `node native/tools/progression-stats.mjs --self-test` schlägt fehl (Funktionen fehlen).
- [ ] **Step 3: Werkzeug schreiben.** Je Stil und Skalenart in Stapeln von 100 Varianten je Lauf von `btg_session.exe --no-events`: für `n` der Reihe nach `start { variant: n }`, `setStyle { style, from: "start" }`, `setRoot { root: "A", from: "start" }`, `setScale { scale, from: "start" }`, wenn `--richness` gegeben `setRichness { value }` (vor Phase 1 ungültig und damit wirkungslos). Gelesen wird `state.track.bars` nach dem letzten Schritt jeder Gruppe. Stile aus `music.json` `styles`.
- [ ] **Step 4:** Selbsttest grün; `node native/tools/progression-stats.mjs C:/dev/samples-raw/study-generator/bin-before-blocks --out C:/dev/samples-raw/study-generator/stats-before.json`. Erwartet (Stand vorher): in Moll je Stil höchstens 12 Gestalten, `outside` 0. Die Zahlen sind der Maßstab für Task 10.
- [ ] **Step 5: Commit** `feat(tools): count how varied the generated progressions are per style`.

### Task 2: Realismus-Messung vorher

**Modell:** Haiku (starten, warten, Zahlen berichten).

- [ ] **Step 1:** `sh C:/dev/samples-raw/study-generator/realism/run.sh C:/dev/samples-raw/study-generator/bin-before-blocks C:/dev/samples-raw/study-generator/realism/out-before-blocks`
- [ ] **Step 2:** Aus `out-before-blocks/compare.txt` berichten: die Kopfzeile (Gesamtabstand, „ohne Akkordlänge“) und je Stilgruppe die Zeilen „Abstand“ und „Akkorde höchstens halber Takt“. Diese Zahlen sind der Maßstab für Task 10.

---

# Phase 1: Folgen aus Bausteinen

Zweig `feat/progression-blocks`. Ergebnis: Ein Track darf Akkorde außerhalb der Tonart tragen. Die App würfelt Folgen aus Grundmuster, Aufteilung, Schluss und Würze; die Folge lässt sich allein neu würfeln, ein Muster wählen, zwischen einfach und reich stellen; die Zahl ist sichtbar und einfügbar.

## Dateien der Phase

| Datei | Aufgabe |
|---|---|
| `native/core/src/track.cpp`, `docs/interface.md` | die Prüfung des Tracks lässt Akkorde außerhalb der Tonart zu |
| `native/core/data/music.json` | neu: `blocks` (`chance`, `rollMaxBars`, `layouts`, `endings`, `spices`) |
| `native/core/src/harmony.h`, `harmony.cpp` | `colorChord` lässt fremde Akkorde stehen; neu: `patternFor`, `normalizeCode`, `barsFor`, `rollCode`, `codeOptions`, `codeText`, `parseCode`; `progressionFor` ruft `patternFor` |
| `native/core/src/session.cpp` | Zustand `progressions`, `richness`; Aktionen `rollProgression`, `setProgressionCode`, `enterProgressionCode`, `setRichness`; geänderte Regeln; `derived().code`; `MAX_CHORDS` 32 |
| `native/core/src/profiles.cpp` | `sessionFields`; der Teil `harmony` trägt `progressions` |
| `native/core/tests/test_logic.cpp` | Blöcke „outside track“, „blocks order“, „blocks“, „code session“, „code storage“, „outside chords“; die vorhandene Prüfung des Stilwechsels (um Zeile 1053) |
| `native/core/tests/golden/blocks-order.json` | eingefrorene Reihenfolge aller Listen |
| `native/app/ui/progression-code.js` | neuer Baustein der Seite: Würfel, Auswahlen, Regler, Zahl |
| `native/app/ui/index.html`, `app.js`, `app.css`, `page-storage.js`, `i18n/de.js`, `i18n/en.js` | Einbau |
| `native/tests/ui/progression-code.spec.js`, betroffene vorhandene Specs | Oberflächen-Tests |
| `native/tools/page-check.mjs` | liest die Grenze der Folge aus `tables().MAX_CHORDS` statt fest 8 |
| `native/tools/richness-ab.mjs` | Hörpaare je Stil bei `richness` 0, 50, 100 |
| `native/PROTOKOLL.md`, `native/UEBERGABE.md` | Vertrag und Stand |

### Task 3: Der Track erlaubt Akkorde außerhalb der Tonart

**Modell:** Opus.

**Files:**
- Modify: `native/core/src/track.cpp` (`trackErrors`, Zeile 407 bis 449: die Liste `steps` und die beiden Prüfungen `inKey`), `native/core/src/harmony.cpp` (`colorChord`, Zeile 220)
- Modify: `native/app/ui/i18n/de.js`, `en.js` (Schlüssel `err.chordNotInKey` entfällt; `err.badChange` ohne den Satzteil zur Tonart), `native/tests/unit/i18n.test.js` (Zeile 35 bis 38 prüfen das Einsetzen von `{chord}` und `{bar}` an `err.chordNotInKey`; sie nehmen stattdessen `err.unknownQuality`, das dieselben Platzhalter hat)
- Modify: `docs/interface.md` (Zeile 65: die Regel „jeder Akkord muss zur Tonart gehören“; Zeile 380: die Liste der Fehler von `validateTrack`), `native/PROTOKOLL.md`, wo es die Regel nennt
- Test: `native/core/tests/test_logic.cpp` (Block „outside track“), eingefrorene Sätze unter `native/core/tests/golden/logic/`

**Interfaces:**
- Produces: `trackErrors` meldet für einen Akkord nur noch `badBar` (kein Text als Grundton), `unknownQuality` (Akkordart nicht im Register) und `badBeats`; für den zweiten Akkord eines geteilten Takts `badChange`, wenn `at` nicht zwischen 1 und `beats` − 1 liegt, der Grundton kein Notenname ist oder die Akkordart fehlt. `chordNotInKey` gibt es nicht mehr.
- Produces: `colorChord(chord, color, key)` gibt den Akkord unverändert zurück (ein neues Objekt, wie bei einem Grundton ohne Stufe), wenn auf keiner Stufe von `allowedChords(key)` mit seinem Grundton die Akkordart laut `chords[<art>].on` sitzen darf. Für Akkorde der Tonart bleibt alles wie heute.

- [ ] **Step 1: Tests schreiben** (`cmaj` = C-Dur, `am` = a-Moll, `ador` = a-Dorisch):
  - `trackErrors` eines Tracks mit den Takten C, `E7`, Am, `Fm` in C-Dur ist leer; ebenso mit einem geteilten Takt `C│E7`. Ein Akkord mit der Art `"nope"` meldet weiter `unknownQuality`, ein zweiter Akkord mit `at` gleich `beats` weiter `badChange`.
  - `colorChord({E, dom7}, "sevenths", cmaj)` gibt `E7` (heute `Emaj7`); `colorChord({F, min}, "power", cmaj)` gibt `Fm`; `colorChord({E, maj}, "sevenths", ador)` gibt `E`.
  - Unverändert: `colorChord({E, maj}, "sevenths", am)` gibt `E7` (die Dur-Dominante in Moll gehört zur Tonart); `colorChord({A, min}, "sevenths", am)` gibt `Am7`; `colorChord({A, sus2}, "sevenths", am)` gibt `Am7` (sus2 sitzt auf der Moll-Stufe; die Farbe überschreibt die Akkordart wie heute).
  - Sitzung: ein Profiltext, dessen Teil `harmony` in C-Dur einen Takt `E7` enthält, lädt mit diesem Takt (heute wird der Teil verworfen); `state().errors` ist danach leer.
- [ ] **Step 2:** Bauen und laufen lassen. Erwartet: die neuen Fälle scheitern.
- [ ] **Step 3: Umsetzen.** In `trackErrors` die Prüfung gegen `steps` entfernen (`steps` und `keyOk` an dieser Stelle fallen weg, wenn sonst niemand sie liest). In `colorChord` vor dem Färben die Zugehörigkeit prüfen. Die Sprachdateien, den Sprachtest und die beiden Stellen in `docs/interface.md` anpassen.
- [ ] **Step 4:** `native\build.ps1 -NoApp` und `npm test`. Die eingefrorenen Sätze, die sich ändern dürfen: die der Track-Prüfung (`validateTrack`, `trackErrors` und was Profile reinigt oder anwendet, soweit ihre Fälle einen Akkord außerhalb der Tonart enthalten) und `colorChord.json`, `colorProgression.json` in genau den Fällen, deren Eingabe einen solchen Akkord hat. Mit `--show <function> <place>` (Kopf von `test_logic.cpp`) je geändertem Fall nachsehen, dass die Eingabe einen fremden Akkord hat; dann `--accept`. Jeder andere geänderte Fall ist ein Fehler.
- [ ] **Step 5:** `npm run test:app`. Erwartet: grün (kein Spec erwartet die alte Meldung; wenn doch, dort nachziehen).
- [ ] **Step 6: Commit** `feat(track): a chord outside the key is a valid chord; chord colours leave it as it is` mit der Liste der neu eingefrorenen Fälle im Text.

### Task 4: Daten der Bausteine und Schutz der Reihenfolge

**Modell:** Sonnet.

**Files:**
- Modify: `native/core/data/music.json` (neuer Schlüssel `blocks` nach `progressions`)
- Create: `native/core/tests/golden/blocks-order.json`
- Modify: `native/core/tests/test_logic.cpp` (Block „blocks order“), `native/core/CMakeLists.txt` nur, falls der Test den Pfad der neuen Datei als Argument braucht

**Interfaces:**
- Produces: `music.json` `blocks = { "chance": { "layout": 0.8, "ending": 0.7, "spice": 0.5 }, "rollMaxBars": 8, "layouts": [...], "endings": [...], "spices": [...] }` mit genau den Einträgen und der Reihenfolge der drei Tabellen „Startlisten“ in der Spec (8 Aufteilungen, 5 Schlüsse, 4 Würzen). Felder: Aufteilung `{ id, steps, bars, styles? }`; Schluss `{ id, last | byMode, styles? }`; Würze `{ id, kind, …, modes?, styles? }` mit den Feldern ihrer Art: `quality` hat `on`, `to`; `approach` hat `semis`, `quality`, `target`; `follow` hat `on`, `add`, `before`. Ein Akkord ist `{ "degree": n }` oder `{ "semis": n, "quality": q }`. Gewichte nach der Spec: jeder Schluss, die Aufteilungen `wide`, `home`, `pendulum` und `susHome` mit `"blues": 0`; `fast` mit `"dreamy": 0`; alle vier Würzen mit `"hardrock": 0, "poppunk": 0`.
- Produces: `blocks-order.json = { "layouts": [ids], "endings": [ids], "spices": [ids], "progressions": { "<Skalenart>": [names] } }`, der Stand von heute.

- [ ] **Step 1: Test schreiben** in `test_logic.cpp`: liest `blocks-order.json`; für jede der Listen gilt: die eingefrorene Liste ist ein Anfangsstück der Liste in `music.json` (gleiche Einträge an gleichen Plätzen; am Ende darf mehr stehen). Meldung bei Verstoß: `FAIL: <liste> was reordered or shortened at place <i>: frozen <a>, now <b>`.
- [ ] **Step 2:** Bauen und `btg_logic_tests` laufen lassen. Erwartet: FAIL, weil `blocks` fehlt.
- [ ] **Step 3:** `blocks` in `music.json` eintragen (von Hand mit Edit, Einrückung wie die Datei) und `blocks-order.json` anlegen.
- [ ] **Step 4:** Test grün. Gegenprobe: zwei Einträge in `layouts` tauschen, Test muss scheitern; zurücktauschen.
- [ ] **Step 5: Commit** `feat(data): layouts, endings and spices for progressions, their order frozen`.

### Task 5: Die Kette im Kern

**Modell:** Opus.

**Files:**
- Modify: `native/core/src/harmony.h`, `native/core/src/harmony.cpp` (bei `progressionFor`; `Data` bekommt die Listen aus `blocks`)
- Test: `native/core/tests/test_logic.cpp` (Block „blocks“, nach dem Block „style“)

**Interfaces (alle in `namespace btg::detail`, deklariert in `harmony.h`):**
- Consumes: Task 3 (`colorChord` lässt fremde Akkorde stehen, `trackErrors` lässt sie zu), `allowedChords(key)`, `spelledNames(key)`, `colorProgression(bars, color, key)`, `stepBase`, `trackErrors`, `normalizedTrack`, `Rng` (`generator_internal.h`: `next()`, `pick()`, `fork(label)`), `seedBase`.
- Produces:
  - `int patternFor(const std::string& mode, uint32_t seed, const std::string& style);` Platz (ab 0) in `progressions[mode]`; derselbe gewichtete Wurf wie heute in `progressionFor` (bei gleichen Gewichten `rng.pick`, sonst `rng.next() * total`); wirft `std::invalid_argument` für eine Skalenart ohne Muster.
  - `Json normalizeCode(const Json& code, const Json& key);` aus einer Liste von 1 bis 4 ganzen Zahlen die volle Zahl mit vier Stellen (fehlende sind 0), wenn Stelle 0 in 1 bis Zahl der Muster der Skalenart liegt und die Stellen 1 bis 3 in 0 bis Länge von `layouts`, `endings`, `spices`; sonst `null`.
  - `Json barsFor(const Json& code, const Json& key, const Json& beats, const Json& color);` die Takte eines Tracks; wirft `std::invalid_argument`, wenn `normalizeCode` `null` gibt.
  - `Json rollCode(const Json& key, const Json& beats, const Json& color, double roll, const Json& style, double richness);` die Zahl nach Spec, Abschnitt „Würfeln“. `style` darf `null` sein (wie bei `progressionFor`).
  - `Json codeOptions(const Json& code, const Json& key, const Json& beats, const Json& color);` `{ "pattern": [{ "n", "name" }], "layout": [{ "n", "id", "applies" }], "ending": […], "spice": […] }`; die Listen der Stellen 1 bis 3 beginnen mit `{ "n": 0, "id": "plain", "applies": true }`. `applies` sagt, ob der Eintrag passt, wenn man nur diese Stelle auf ihn setzt (Regeln der Spec: ändert etwas, kein geteilter Takt in einer Taktart ohne Hälfte, höchstens 32 Takte). Mit `code` `null`: `pattern` vollständig, in den anderen Listen überall `applies` false.
  - `std::string codeText(const Json& code);` `[7,3,1,2]` wird `"7.3.1.2"`.
  - `Json parseCode(const std::string& text);` Leerraum außen weg; 1 bis 4 Gruppen aus 1 bis 4 Ziffern, getrennt durch Punkte, als Liste dieser Zahlen (nicht aufgefüllt); sonst `null`.

- [ ] **Step 1: Tests schreiben.** Stil der Datei: Zähler `blocksWrong`, je Fehler `std::printf("FAIL: …")`, am Ende `std::printf("blocks: %d checks wrong\n", …)` und Aufnahme in das Gesamtergebnis wie bei `styleWrong`. Hilfe im Test: `names(bars)` gibt die Akkordnamen je Takt als Text, ein geteilter Takt als `"Am|F"`. `am` = a-Moll, `cmaj` = C-Dur, `ador` = a-Dorisch; `beats` 4, Farbe `"triads"`, wenn nicht anders gesagt. In Moll: Muster 7 ist i–bVI–bVII–i (Am F G Am), Muster 1 ist i–i–iv–V (Am Am Dm E), Muster 12 ist ein 12-Takt-Blues, Muster 15 enthält einen geteilten Takt. In Dur: Muster 1 ist I–V–vi–IV (C G Am F), Muster 3 ist I–vi–IV–V (C Am F G). In Dorisch: Muster 1 ist i–IV–i–VII (Am D Am G).

```cpp
expect(names(barsFor({7,0,0,0}, am)), "Am F G Am");
expect(names(barsFor({7,1,0,0}, am)), "Am Am F F G G Am Am");       // wide
expect(names(barsFor({7,2,0,0}, am)), "Am|F G|Am");                 // fast, change.at == 2
expect(names(barsFor({7,3,0,0}, am)), "Am Am F G|Am");              // longStart
expect(names(barsFor({7,8,0,0}, am)), "Am Am|F G G|Am");            // lateChange
expect(names(barsFor({7,0,1,0}, am)), "Am F G Am Am F G E");        // turnV
expect(names(barsFor({7,0,2,0}, am)), "Am F G Am Am F G Am|E");     // halfV
expect(names(barsFor({7,0,3,0}, am)), "Am F G Am Am F G Am|G");     // halfFlatSeven
expect(names(barsFor({7,0,4,0}, am)), "Am F G Am Am F G G");        // hold
expect(names(barsFor({7,0,5,0}, am)), "Am F G Am");                 // home: ends on it already, does not fit
expect(names(barsFor({7,2,1,0}, am)), "Am|F G|Am Am|F E");          // one entry replaces the whole last bar
expect(names(barsFor({7,2,2,0}, am)), "Am|F G|Am Am|F G|E");        // two entries: null keeps that half
expect(names(barsFor({7,0,0,1}, am)), "Asus2 F G Asus2");           // susHome
expect(names(barsFor({7,0,0,2}, am)), "Am Fmaj7 G Am");             // majorSevenSix
expect(names(barsFor({7,0,1,1}, am)), "Asus2 F G Asus2 Asus2 F G E"); // spice in both passes
expect(names(barsFor({1,2,0,0}, am)), "Am Dm|E");                   // equal halves become one bar
expect(names(barsFor({1,0,1,0}, ador)), "Am D Am G Am D Am E");     // turnV in dorian: E major, outside the key
expect(names(barsFor({3,0,0,3}, cmaj)), "C|E7 Am F G");             // secondaryDominant
expect(names(barsFor({1,0,0,3}, am)), "Am Am|A7 Dm E");             // the first change to a minor chord that is not the home chord
expect(names(barsFor({3,0,4,3}, cmaj)), "C|E7 Am F G C|E7 Am F F"); // hold, then the spice at the same change in both passes
expect(names(barsFor({1,0,0,4}, cmaj)), "C G Am F|Fm");             // minorFour: the last bar is followed by the first
```

  Weitere Fälle:
  - Bausteine ohne Wirkung: `barsFor({1,0,1,0}, am)` und `barsFor({1,0,2,0}, am)` gleichen `barsFor({1,0,0,0}, am)` (die Folge endet schon auf E); `barsFor({3,0,3,0}, cmaj)` gleicht `barsFor({3,0,0,0}, cmaj)` (`halfFlatSeven` gilt nicht in Dur); `barsFor({7,0,0,3}, am)` gleicht `barsFor({7,0,0,0}, am)` (kein Wechsel zu einem Moll-Akkord außer dem Grundakkord); `barsFor({3,0,0,4}, cmaj)` gleicht `barsFor({3,0,0,0}, cmaj)` (nach F kommt G); `barsFor({7,0,0,4}, am)` gleicht `barsFor({7,0,0,0}, am)` (`minorFour` gilt nur in Dur); `barsFor({12,1,0,0}, am)` gleicht `barsFor({12,0,0,0}, am)` (keine Aufteilung für 12 Schritte); `barsFor({15,2,0,0}, am)` gleicht `barsFor({15,0,0,0}, am)` (Muster mit geteiltem Takt).
  - Taktarten ohne Hälfte (`beats` 3 und `beats` 2): `barsFor({7,2,0,0}, am, 3)`, `barsFor({7,0,2,0}, am, 3)` und `barsFor({3,0,0,3}, cmaj, 3)` gleichen jeweils der Folge ohne den Baustein; `barsFor({7,0,1,0}, am, 3)` hat 8 Takte; kein Takt irgendeines Ergebnisses hat dort `change` (auch nicht bei Muster 15).
  - Farbe: `barsFor({7,0,0,0}, am, 4, "sevenths")` gleicht `colorProgression(barsFor({7,0,0,0}, am, 4, "triads"), "sevenths", am)`; bei `{7,0,1,0}` mit `"sevenths"` ist der letzte Akkord `E7`; bei `{7,0,0,1}` mit `"sevenths"` ist der Grundakkord `Asus2`; `barsFor({7,0,0,2}, am, 4, "sevenths")` gleicht `barsFor({7,0,0,0}, am, 4, "sevenths")` (F ist dort schon `maj7`); bei `barsFor({1,0,1,0}, ador, 4, "sevenths")` ist der letzte Akkord `E` (außerhalb der Tonart, ungefärbt) und der erste `Am7`; bei `barsFor({3,0,0,3}, cmaj, 4, "sevenths")` ist der erste Takt `Cmaj7|E7`.
  - Jeder Takt jedes Ergebnisses hat `beats` gleich dem übergebenen Wert; `change.at` ist `beats / 2`.
  - Alles zusammen: für jede Skalenart, jedes Muster, jede Aufteilung, jeden Schluss, jede Würze, `beats` 4 und 3, die Farben `triads`, `sevenths`, `power`: `barsFor` wirft nicht, das Ergebnis hat höchstens 32 Takte, und `trackErrors(normalizedTrack({ key, bars, meter, bpm: 100 }))` ist leer (ein gültiger Track).
  - `normalizeCode`: `{7}` gibt `{7,0,0,0}`, `{7,1}` gibt `{7,1,0,0}`, `{17,8,5,4}` sich selbst; `null` für `{0,0,0,0}`, `{18}` in Moll, `{7,9}`, `{7,0,6}`, `{7,0,0,5}`, `{7,0,0,0,0}`, `{}`, `{7,0.5}`, `{-1}`, den Text `"7.1"`. `barsFor` mit einem solchen Code wirft.
  - `rollCode` (`am`, `beats` 4, `"triads"`), für `roll` 1 bis 200:
    - Stil `"funk"`: bei `richness` 0 sind die Stellen 1 bis 3 immer 0; zweimal derselbe Aufruf gibt dasselbe; das Grundmuster ist bei 0, 0,5 und 1 dasselbe; die Aufteilung bei 0,5 ist 0 oder gleich der bei 1,0; jedes Ergebnis besteht `normalizeCode`; `barsFor` des Ergebnisses hat höchstens 8 Takte oder so viele wie das reine Grundmuster.
    - `"funk"` und `"rock"` geben in mindestens 100 von 200 Fällen verschiedene Zahlen.
    - ohne Stil (`null`; dort stehen nur die vier schlichten Muster zur Wahl): bei `richness` 1 haben mindestens 130 von 200 eine Aufteilung ungleich 0.
    - `"blues"` bei `richness` 1: der Schluss ist immer 0, die Aufteilung nie 1, 5 oder 6, die Würze nie 1.
    - `"hardrock"` bei `richness` 1: die Würze ist immer 0.
    - `beats` 3, Stil `"rock"`, `richness` 1: die Aufteilung ist immer 0, 1, 5 oder 6, der Schluss immer 0, 1, 4 oder 5.
  - `codeText({7,3,1,2})` ist `"7.3.1.2"`. `parseCode`: `"12.3"` gibt `{12,3}`, `" 7.1 "` gibt `{7,1}`, `"7"` gibt `{7}`; `""`, `"12."`, `".3"`, `"a.b"`, `"1.2.3.4.5"`, `"12345"`, `"1,2"` geben `null`.
  - `codeOptions({7,0,0,0}, am, 4, "triads")`: `pattern` hat 17 Einträge, der siebte heißt `"i-bVI-bVII-i"`; `layout` hat 9 Einträge, alle `applies`; in `ending` ist `home` nicht `applies`, `turnV` schon; in `spice` sind `susHome` und `majorSevenSix` `applies`, `secondaryDominant` und `minorFour` nicht. Mit `"sevenths"` ist `majorSevenSix` nicht `applies`. `codeOptions({3,0,0,0}, cmaj, 4, "triads")`: `secondaryDominant` ist `applies`, mit `beats` 3 nicht. Mit `beats` 3 ist `fast` nicht `applies`, `wide` schon. `codeOptions(null, am, 4, "triads")`: `pattern` hat 17 Einträge, in den anderen Listen ist `applies` überall false.
  - `progressionFor` unverändert: der vorhandene eingefrorene Satz `progressionFor.json` läuft ohne `--accept` grün.
- [ ] **Step 2:** Bauen. Erwartet: Übersetzungsfehler, die Funktionen fehlen.
- [ ] **Step 3: Umsetzen.** `patternFor` aus `progressionFor` herauslösen (gleiche Würfe in gleicher Reihenfolge). `barsFor` als Kette: Muster zu Schritten, Aufteilung, Schluss, Takte mit `beats`, `colorProgression`, Würze. Nach jedem Schritt: geteilte Takte mit zwei gleichen Akkorden zusammenlegen; passt der Schritt nach den Regeln der Spec nicht, gilt die Folge davor. Ein Schluss mit zwei Einträgen: der erste ist die erste Takthälfte, der zweite die zweite; `null` behält, was der Takt in dieser Hälfte hat; `"hold"` ist der Akkord, der im Takt davor zuletzt klingt. Die Zuordnung `kind` zu Funktion ist die eine Stelle, an der eine neue Würz-Art dazukommt. `rollCode` genau nach Spec; aus einem `Rng` wird die Saat für `patternFor` mit `static_cast<uint32_t>(rng.next() * 4294967296.0)`.
- [ ] **Step 4:** `native\build.ps1 -NoApp`. Erwartet: `blocks: 0 checks wrong`, alle anderen Tests wie vorher grün, nichts mit `--accept` angenommen.
- [ ] **Step 5: Commit** `feat(core): progressions built from pattern, layout, ending and spice; a code names one`.

### Task 6: Die Sitzung

**Modell:** Opus für den Kern, Sonnet für das Nachziehen der Oberflächen-Tests und von `page-check.mjs`; der Diff der eingefrorenen Werte wird von der leitenden Sitzung gelesen.

**Files:**
- Modify: `native/core/src/session.cpp` (`deriveBars`, `derivedBars`, `applyStyle`, `setChordColorOf`, `setMeter`, `chooseRoot`, `chooseScale`, `startState`, `setVariant`, die Aktion `surprise`, die Aktionstabelle, `derived()`, `tables()`, `MAX_CHORDS`)
- Modify: `native/core/tests/test_logic.cpp` (Block „code session“; die vorhandene Prüfung um Zeile 1053 bis 1067, die für Blues 12 und für Rock 4 Takte erwartet), eingefrorene Sätze unter `native/core/tests/golden/logic/`
- Modify: `native/tools/page-check.mjs` (um Zeile 520: füllt fest bis 8 Akkorde; stattdessen bis `tables().MAX_CHORDS`), vorhandene Specs unter `native/tests/ui/`, die die Startfolge oder die Grenze annehmen (bekannt: `tuning.spec.js` um Zeile 357 und 493, `play-page.spec.js` um 395, `chord-picker.spec.js` um 88)
- Modify: `native/PROTOKOLL.md`

**Interfaces:**
- Consumes: Task 5.
- Produces (Zustand): `state().progressions = [{ "code": [p,l,e,s] | null, "roll": <Zahl>, "chosen": <bool> }]`, `state().richness` (0 bis 1, Start 0.5).
- Produces (Aktionen), jede nach der Tabelle der Spec, Abschnitt „Die Sitzung“:
  - `rollProgression { roll }`: ganze Zahl 1 bis 9999. Merker `restart`, `inPlace`.
  - `setProgressionCode { code }`: gültig, wenn `normalizeCode(code, track.key)` nicht `null` ist. Merker `restart`, `inPlace`. Dieselbe Zahl noch einmal bei unberührter Folge: nichts.
  - `enterProgressionCode { text }`: gültig für jeden Text bis 32 Zeichen. Gibt `parseCode` und dann `normalizeCode` eine Zahl: wie `setProgressionCode`, `notice = null`. Sonst: `notice = "ui.codeInvalid"`, `refusals` + 1, keine Merker, sonst nichts geändert.
  - `setRichness { value }`: ganze Zahl 0 bis 100. Würfelt sie neu: `restart`, `inPlace`. Bei gewählter oder bearbeiteter Folge: nur der Wert, keine Merker. Derselbe Wert: nichts.
- Produces (`derived()`): `code = { "text": "7.1.0.0" | null, "edited": <bool>, "options": codeOptions(code, key, beats, chordColor) }`. `text` ist `null`, wenn `code` `null` ist; `edited` ist dann true.
- Produces (`tables()`): `MAX_CHORDS` 32.

- [ ] **Step 1: Tests schreiben** (Vorbild: der Sitzungsteil im Block „style“, mit einem Speicher im Arbeitsspeicher). **Jeder Punkt beginnt mit einer frischen Sitzung und `start { variant: 5 }`** (a-Moll, funk, Farbe des Stils), wenn er nicht mit „danach“ an den vorigen anschließt. `K` steht für `rollCode(key, beats, chordColor, …)` mit den Werten des Zustands.
  - Nach dem Start: ein Eintrag mit `roll` 5, `chosen` false, `code` gleich `K(5, "funk", 0.5)`; `track.bars` gleich `barsFor(code, key, 4, chordColor)`; `derived().code.edited` false; `state().errors` leer.
  - `rollProgression { roll: 77 }`: `code` gleich `K(77, "funk", 0.5)`; `track.seed` bleibt 5; `track.form` ist Byte für Byte wie davor; Merker `restart` und `inPlace`.
  - `setProgressionCode { code: [7,1] }`: `code` ist `[7,1,0,0]`, 8 Takte, `chosen` true, `derived().code.text` ist `"7.1.0.0"`. Danach `setStyle { style: "rock", from: "play" }`: `code` bleibt. Danach `newVariant { variant: 9 }`: `code` bleibt, `track.seed` ist 9. Danach `rollProgression { roll: 3 }`: `code` gleich `K(3, "rock", 0.5)`, `chosen` false.
  - Ohne eigene Wahl: `setStyle rock`: `code` gleich `K(5, "rock", 0.5)` mit der Farbe nach dem Wechsel. `newVariant { variant: 9 }`: `roll` 9, `code` gleich `K(9, …)`.
  - `setRichness { value: 0 }`: Stellen 1 bis 3 sind 0, Stelle 0 unverändert, Merker `restart`. Danach `{ value: 100 }`: `code` gleich `K(5, style, 1)`. Danach `{ value: 100 }` noch einmal: alle Merker false.
  - `setRoot { root: "E", from: "play" }`: `code` unverändert, der erste Akkord hat den Grundton E.
  - `setScale` auf `"major"`: `normalizeCode(code, key)` gibt die Zahl selbst, `chosen` false. `setScale` auf eine andere Skala derselben Skalenart: `code` unverändert.
  - `setProgressionCode { code: [17] }`, danach `setScale major` (11 Muster): die Zahl ist gültig (neu gewürfelt). Dasselbe über `surprise` mit einer Skala anderer Skalenart: keine Ausnahme, `state()` zeigt die neue Tonart, die Zahl ist gültig.
  - `surprise` mit neuer Variante nach `setProgressionCode`: `roll` gleich der neuen Variante, `chosen` false.
  - `addChord`: `derived().code.edited` true. Danach `setRichness { value: 10 }`: Takte unverändert, alle Merker false, `richness` 0.1. Danach `newVariant { variant: 9 }`: Takte unverändert.
  - `setProgressionCode { code: [7,2,0,1] }`, danach `setMeter { meter: "3/4" }`: `code` unverändert, kein Takt hat `change`, `derived().code.options.layout` zeigt `fast` als nicht passend. Danach `"4/4"`: die geteilten Takte sind wieder da.
  - `setProgressionCode { code: [7,0,0,1] }`, danach `setChordColor { color: "sevenths" }`: der Grundakkord bleibt `sus2`, `derived().code.edited` false.
  - Akkord außerhalb der Tonart: in C-Dur (`setRoot C`, `setScale major`) `setProgressionCode { code: [3,0,0,3] }`: der zweite Akkord des ersten Takts ist `E7`, `state().errors` ist leer. Danach `addChord` (die Folge ist bearbeitet) und `setChordColor { color: "power" }`: der `E7` steht noch. Danach `setStyle { style: "rock", from: "play" }`: der `E7` steht noch.
  - `enterProgressionCode { text: "7.0.1" }`: 8 Takte, `notice` `null`. `{ text: "99" }`, `{ text: "abc" }`, `{ text: "" }`: Takte und `code` unverändert, `notice` `"ui.codeInvalid"`, `refusals` je um 1 höher, alle Merker false.
  - Ungültig und ohne Wirkung (alle Merker false, `state()` gleich): `setProgressionCode { code: [0] }`, `{ code: "7.1" }`, `{ code: [7,0,0,0,0] }`, `rollProgression { roll: 0 }`, `{ roll: 10000 }`, `setRichness { value: 101 }`, `{ value: 0.5 }`, `enterProgressionCode { text: <33 Zeichen> }`.
  - `tables().MAX_CHORDS` ist 32; der 33. Akkord wird abgelehnt (`notice` `ui.progressionFull`).
  - Die vorhandene Prüfung um Zeile 1053 bis 1067 neu fassen: mit `setRichness { value: 0 }` vor den Stilwechseln hat ein Blues in a-Moll bei Variante 3 zwölf Takte und Rock danach vier.
- [ ] **Step 2:** Bauen und laufen lassen. Erwartet: die neuen Fälle scheitern.
- [ ] **Step 3: Umsetzen.** Zwei Hilfen ersetzen `deriveBars`: „neu würfeln“ (`rollBars(s, roll)`: setzt den Eintrag auf `{ rollCode(...), roll, false }` und baut die Takte) und „neu bauen“ (`rebuildBars(s)`: Takte aus der vorhandenen Zahl). Jede heutige Aufrufstelle von `deriveBars` und jeder Vergleich mit `derivedBars` bekommt die Regel aus der Tabelle der Spec; `chooseRoot` und `chooseScale` vergleichen die Skalenart vor und nach dem Wechsel (auch `surprise` setzt die Skala und ruft dann `chooseRoot`). `derivedBars` wird `barsFor` mit der Zahl des Eintrags; `progressionFor` ruft die Sitzung nicht mehr. Reihenfolge in `setVariant` und `startState`: erst die Folge, dann die Form.
- [ ] **Step 4:** Bauen, `btg_logic_tests` ohne `--accept`: die neuen Fälle grün; die eingefrorenen Sitzungsfälle scheitern (andere Takte, neue Felder). Dann `--accept` und den Diff der Dateien unter `golden/logic/` ansehen. Ändern dürfen sich: Sätze, die den Zustand einer Sitzung, `track()`, `derived()`, Profile oder die Events einer Sitzung einfrieren, und `tables.json` (`MAX_CHORDS`). Unverändert bleiben `progressionFor.json`, `colorProgression.json`, `chordName.json`, `rollForm.json` und alle anderen reinen Funktionen. Was sich sonst ändert, ist ein Fehler.
- [ ] **Step 5:** `node native/tools/sound-compare.mjs`. Ändern sich Fälle, dann nur solche, deren Track über eine Sitzung mit Variante entsteht: nach dem Kopf der Datei annehmen und die Fälle im Commit nennen. Ändert sich ein Fall mit festem Track, ist das ein Fehler.
- [ ] **Step 6:** `page-check.mjs` und die betroffenen Specs nachziehen: Wer eine schlichte Folge von vier Akkorden braucht, schickt am Anfang `setRichness { value: 0 }` (nach einem frischen Start würfelt das immer neu und meldet Merker; `core()` in `native/tests/ui/core.js` wertet eine Aktion ohne Merker als abgelehnt). Wer die Grenze braucht, liest `tables().MAX_CHORDS`. Dann `npm test`, `npm run test:app`, `node native/tools/ui-check.mjs`. Erwartet: grün.
- [ ] **Step 7:** `native/PROTOKOLL.md` nachführen: Abschnitt 2 (Startzustand: die Folge der Variante); in Abschnitt 3 vier neue Zeilen in der Tabelle „Schlagworte, Akkordfolge, Rhythmus“ und die geänderten Zeilen `newVariant`, `stepVariant`, `enterVariant`, `surprise`, `setStyle`, `setRoot`, `setScale`, `setChordColor`, `setMeter`, `addChord` (12 wird 32); in Abschnitt 4 `progressions`, `richness`, `derived().code` und die Zeile zu `notice` (heute „12 Akkorde“); in Abschnitt 5 der neue Baustein der Seite, sobald Task 8 ihn hat.
- [ ] **Step 8: Commit** `feat(session): a progression of its own roll, code and richness; a variant no longer decides it alone` mit der Liste der neu eingefrorenen Sätze im Text.

### Task 7: Profile und gemerkte Sitzung

**Modell:** Opus.

**Files:**
- Modify: `native/core/src/profiles.cpp`: `sessionFields` (Zeile 928; `readSession` und `writeSession` kopieren nur diese Felder, und `captureParts` und `applyParts` sehen nur sie), die Reinigung des Teils `harmony` (um Zeile 293), `captureParts` (um 625), `applyParts` (um 683)
- Test: `native/core/tests/test_logic.cpp` (Block „code storage“)

**Interfaces:**
- Consumes: `normalizeCode`.
- Produces: `sessionFields` enthält zusätzlich `progressions`. Fehlt es im Gespeicherten, setzt `writeSession` es auf `[{ code: null, roll: <track.seed>, chosen: false }]`. `richness` gehört nicht dazu (Entscheidung der leitenden Sitzung vom 2026-12-06: die Seite merkt sie sich, Profil laden und „Weitermachen“ lassen sie unberührt).
- Produces: der Teil `harmony` eines Profils trägt wahlweise `progressions` (Liste mit einem Eintrag `{ code, roll, chosen }`; `code` ist nach `normalizeCode` gegen die Tonart des Teils gültig oder `null`; `roll` Zahl 0 bis 4294967295; `chosen` bool). Ein unbrauchbarer Wert wird wie jedes andere wahlweise Feld verworfen (`bad()`). `richness` steht in keinem Profil. `PROFILE_VERSION` bleibt 2.

- [ ] **Step 1: Tests schreiben.**
  - (a) Sitzung mit `setProgressionCode [7,1]` und `setRichness 80`, als Profil speichern, `start { variant: 3 }`, `setRichness 20`, Profil laden: `code`, `chosen` und `track.bars` sind wie beim Speichern, `derived().code.edited` false, `richness` ist 0.2 (das Profil trägt sie nicht).
  - (b) Ein Profiltext von heute (ohne `progressions`) lädt: Takte wie im Profil, `progressions[0].code` ist `null`, `derived().code.text` `null`, `derived().code.options.pattern` hat die Muster der Skalenart. Danach `setProgressionCode { code: [3] }`: gültig. Statt dessen `rollProgression { roll: 4 }`: gültige Zahl. Statt dessen `setRoot { root: "E", from: "play" }`: eine gültige Zahl, die Takte in E.
  - (c) Ein Profil mit `progressions: [{ "code": [99,0,0,0], "roll": 1, "chosen": true }]` lädt die Takte und verwirft die Zahl (`code` `null`).
  - (e) Akkord außerhalb der Tonart: eine Sitzung in C-Dur mit `[3,0,0,3]` (E7) als Profil speichern und laden: der Takt `C│E7` ist da, die Zahl auch. Dieselbe Sitzung als gemerkte Sitzung: `resume` bringt sie zurück (ohne Task 3 gäbe `loadLast` nichts).
  - (d) Die gemerkte Sitzung (`resume`) bringt Zahl und `chosen` zurück, `richness` bleibt, wie sie vor dem `resume` war; eine gemerkte Sitzung von heute (ohne das Feld) lädt mit `code` `null`.
- [ ] **Step 2:** Laufen lassen, scheitert.
- [ ] **Step 3: Umsetzen.**
- [ ] **Step 4:** Grün; eingefrorene Sätze der Profilfunktionen (`captureParts`, `applyParts`, `factoryParts`, `loadLast` …) mit `--accept` annehmen und den Diff prüfen wie in Task 6.
- [ ] **Step 5: Commit** `feat(profiles): a profile keeps the progression's code; one without it loads as before`.

### Task 8: Die Bedienung (nach Tor G1)

**Modell:** Sonnet für den Bau, Fable für die Skizze zu G1 und die Durchsicht.

Vor diesem Task steht G1: Die Skizze wird dem Nutzer gezeigt (Bild oder klickbare Seite unter `.superpowers/`), und was er ändert, ersetzt die Angaben unten.

**Files:**
- Create: `native/app/ui/progression-code.js`, `native/tests/ui/progression-code.spec.js`
- Modify: `native/app/ui/index.html` (Modul `#mod-harmony` und die Aktionszeile der Startseite), `native/app/ui/app.js` (Einbau wie `initProgressionEditor`, `initChordColor`), `native/app/ui/app.css`, `native/app/ui/page-storage.js` (die Seite merkt sich `richness` wie die Sprache), `native/app/ui/i18n/de.js`, `native/app/ui/i18n/en.js`
- Vorbilder: `chord-color.js` (kleiner Baustein), `rhythm.js` (Auswahl und Knöpfe), `lcd-select.js`, die Zeile `variant-random` in `app.js`

**Interfaces:**
- Consumes: `session.state.progressions`, `session.state.richness`, `session.state.notice`, `session.derived.code`, die Aktionen aus Task 6.
- Produces: `export function initProgressionCode()` gibt die Zeichenfunktion zurück (wie die anderen Bausteine). Elemente:
  - `#roll-progression`: Chip mit Würfel, schickt `rollProgression` mit einer Zufallszahl 1 bis 9999 wie `rollVariant()`.
  - `#pattern-select`, `#layout-select`, `#ending-select`, `#spice-select`: echte Selects, mit `createLcdSelect` umhüllt; ein Eintrag mit `applies` false ist `disabled`; eine Wahl schickt `setProgressionCode` mit der ganzen Zahl. Muster zeigen ihren Namen aus den Daten; die anderen `t("layout.<id>")` und so weiter, ohne Übersetzung die `id`.
  - `#richness`: Regler 0 bis 100 als Knopf wie `#complexity`; schickt `setRichness` beim Loslassen (`change`), nicht während des Drehens, und merkt den Wert über `page-storage.js`. Nach dem Start der App schickt die Seite den gemerkten Wert, wenn er vom Zustand abweicht.
  - `#progression-code`: Textfeld; Enter schickt `enterProgressionCode { text }`; zeigt `derived.code.text`, bei bearbeiteter Folge `ui.codeEdited`.
  - Startseite: `#new-progression` (Chip) und `#start-code` (die Zahl als Text in der Zeile „Variante · Akkorde“, leer bei bearbeiteter Folge).
  - Texte: `ui.rollProgression`, `ui.pattern`, `ui.layout`, `ui.ending`, `ui.spice`, `ui.richness`, `ui.progressionCode`, `ui.codeEdited`, `ui.codeInvalid`, `block.plain`, `layout.<id>`, `ending.<id>`, `spice.<id>` für jede id der Daten.

- [ ] **Step 1: Oberflächen-Tests schreiben** (Vorbild `chord-picker.spec.js`: `fixture.js`, `answered(page)`, `fromSession(page, 'state')`). Jeder Test stellt zuerst eine bekannte Folge her (über die Seite: `7` in `#progression-code` und Enter, in a-Moll).
  - Würfel: danach ist `state.progressions[0].chosen` false und `roll` eine Zahl von 1 bis 9999; `#play-variant` und `state.track.form` sind gleich geblieben.
  - Auswahl „Aufteilung“ auf `wide`: `#progression` zeigt 8 Chips; `#progression-code` zeigt `7.1.0.0`.
  - Regler auf 0 nach einem Würfel: die drei Auswahlen stehen auf dem Eintrag 0. Nach einem Neuladen der Seite steht der Regler wieder auf 0.
  - Feld: `7.0.1` und Enter ergibt 8 Chips; `99`, `abc` und leer zeigen den Text von `ui.codeInvalid` in `#tuning-message` und lassen die Chips gleich.
  - Nach einem Akkord von Hand zeigt das Feld den Text von `ui.codeEdited`.
  - Lange Folge: 32 Akkorde (über `#add-btn` aufgefüllt) geben `document.documentElement.scrollWidth <= clientWidth`, und beim Spielen trägt der Chip des spielenden Takts `aria-current`, auch nach Takt 12.
  - In 3/4 ist der Eintrag `fast` in `#layout-select` `disabled`.
  - Sprache: mit Englisch steht in den neuen Elementen kein roher Schlüssel; das Muster dafür ist `RAW_KEY` aus `chord-picker.spec.js`, erweitert um die Präfixe `layout`, `ending`, `spice`, `block`.
  - Startseite: `#new-progression` ändert `state.progressions[0].roll` und lässt `#variant` gleich; `#start-code` zeigt `derived.code.text`.
- [ ] **Step 2:** `npm run test:app -- progression-code` scheitert.
- [ ] **Step 3: Bauen** nach den Global Constraints.
- [ ] **Step 4:** `npm test` (Gleichheit der Sprachdateien), `npm run test:app` ganz, `node native/tools/ui-check.mjs`. Erwartet: alles grün. Abschnitt 5 von `native/PROTOKOLL.md` um den Baustein ergänzen.
- [ ] **Step 5: Commit** `feat(ui): roll the progression alone, choose its pattern and blocks, simple to rich, its code to copy and paste`.

### Task 9: Akkorde außerhalb der Tonart durch Band und Anzeigen

**Modell:** Sonnet.

**Files:**
- Test: `native/core/tests/test_logic.cpp` (Block „outside chords“), `native/tests/ui/progression-code.spec.js`

**Interfaces:**
- Consumes: Tasks 3 bis 8.

- [ ] **Step 1: Tests schreiben.**
  - Kern: Für C-Dur mit den Zahlen `[3,0,0,3]` (E7) und `[1,0,0,4]` (Fm) und a-Dorisch mit `[1,0,1,0]` (E-Dur) baut `buildEvents` den Ereignisstrom ohne Ausnahme für jeden der neun Stile und jede Taktart, in der die Folge den fremden Akkord enthält; in der Takthälfte des fremden Akkords liegt der tiefste Basston auf dessen Grundton; `position()` gibt für jeden Takt Name und Stufe (der Takt mit E7 heißt `"C E7"` mit `"I III"`, der mit Fm `"F Fm"` mit `"IV iv"`); `derived().wheel` und `fretboardNotes` mit dem fremden Akkord als `current` werfen nicht und geben keine leere Liste.
  - Seite: mit `3.0.0.3` in C-Dur zeigt `#progression` den Chip `C E7`, Akkordrad und Griffbrett zeichnen (Canvas nicht leer), `#message` ist leer, „Los“ spielt. Ein Klick auf den Chip `C E7` nimmt den E7 weg (wie bei jedem geteilten Takt).
  - Griffbrett: festhalten, ob es die Töne des fremden Akkords zeigt, die nicht zur Skala gehören (G♯ bei E7 in C-Dur). Zeigt es sie nicht, ist das kein Fehler dieser Phase: in `native/UEBERGABE.md` nennen.
- [ ] **Step 2:** laufen lassen. Was scheitert, ist ein Befund: an der Stelle beheben, an der er entsteht, mit einem eigenen Commit je Befund. Lässt er sich nicht in dieser Phase beheben, den betroffenen Eintrag in den Daten für den Fall ausschließen (`modes`, `styles`) und den Befund in `native/UEBERGABE.md` nennen.
- [ ] **Step 3: Commit** `test: chords outside the key through the band and the displays`.

### Task 10: Messen, abstimmen, Hörpaare, Übergabe

**Modell:** Haiku für die Läufe, Fable (ersatzweise Opus) für Deutung und Gewichte, Sonnet für das Hörpaar-Werkzeug und die Doku.

**Files:**
- Create: `native/tools/richness-ab.mjs`
- Modify: `native/core/data/music.json` (Gewichte, `chance`), `native/UEBERGABE.md`

- [ ] **Step 1: Zählung nachher.** `node native/tools/progression-stats.mjs native/build/core/Release --richness 50 --out C:/dev/samples-raw/study-generator/stats-after.json`, dazu einmal mit `--richness 0` und `--richness 100`. Erwartet: bei 50 je Stil außer Blues `shapes` mindestens 40 und `top` höchstens 25; bei 0 nur Folgen, die ein reines Grundmuster sind; Blues mindestens 50 % mit 12 Takten; `outside` bei 0 überall 0, bei hardrock und poppunk immer 0, sonst berichten; keine gewürfelte Folge über 8 Takte außer den 12-Takt-Mustern.
- [ ] **Step 2: Realismus nachher.** `sh …/realism/run.sh <Arbeitsbaum>/native/build/core/Release C:/dev/samples-raw/study-generator/realism/out-blocks`. Erwartet: Gesamtabstand höchstens der aus Task 2 plus 0,05; „Akkorde höchstens halber Takt“ je Stilgruppe nicht schlechter.
- [ ] **Step 3: Abstimmen.** Verfehlt ein Wert sein Ziel: Gewichte je Stil (`styles`) und `chance` in `music.json` ändern, nicht die Listen. Zielgrößen der echten Tracks aus `C:\dev\samples-raw\study-generator\harmony.txt`, Abschnitt „Harmonischer Rhythmus“ (Anteil der Akkorde mit 2 Schlägen: groove 21 %, rock 23 %, blues 19 %, ballad 0 %; mit 8 Schlägen: ballad 15 %, rock 17 %, blues 16 %). Nach jeder Änderung Step 1 und 2 neu. Höchstens drei Runden; was dann fehlt, steht mit Zahlen in der Übergabe.
- [ ] **Step 4: Hörpaare.** `richness-ab.mjs` nach dem Vorbild von `style-ab.mjs`: je Stil dieselbe Variante (17) bei `richness` 0, 50 und 100, **ohne Liedform** (`setFormTemplate { template: "off" }`, 32 Takte), damit jede Folge ganz zu hören ist; als Seite unter `.superpowers/audio-ab/progression-blocks/` mit `ab-open.cmd` und einer `LIESMICH.txt`, die je Probe die Zahl und die Akkorde nennt.
- [ ] **Step 5: Übergabe.** Neuer Abschnitt in `native/UEBERGABE.md`: was gebaut ist, Zahlen vorher und nachher, Entscheidungen ohne den Nutzer mit ihren Kosten, Offenes. Commit `docs: handover of the progression blocks`.
- [ ] **Step 6: Tor G2.** Dem Nutzer berichten: ein Schritt zum Hören (`ab-open.cmd`), ein Schritt zum Ausprobieren (`native\start.cmd` im Arbeitsbaum), die Zahlen, die offenen Entscheidungen. Nicht zusammenführen.

---

# Phase 2: Spielweise je Stil

**Zurückgestellt am 2026-12-07** (Empfehlung nach dem Gespräch G3, vom Nutzer bestätigt mit „wir machen weiter mit Phase 3“). Der Grund der Phase war, dass die Band in jedem Stil im Grunde dasselbe spielt. Eine Hörprobe (fünf Paare, je dieselbe Folge, Tonart, Form und dasselbe Tempo in zwei Stilen: Funk/Hardrock, Rock/Country, Pop-Punk/Psych, Reggae/Dreamy, Blues/Funk) ergab sein Urteil: „Die klingen inzwischen alle deutlich anders“, durch die neuen Folgen und die je Stil getrennte Spielweise der Akkorde. Eine Zählung der Anschlagstellen im Takt aus den Events von `btg_session` (Gitarre von Psych, Rock, Hardrock und Pop-Punk zu 97 bis 100 % an denselben Stellen, Dreamy, Blues und Reggae zu 83 bis 91 %, Bass und Bassdrum überall ähnlich) sagte dieses Urteil nicht vorher: Das Wo im Takt ist nicht, woran er eine andere Band hört. Eigene Mustersätze je Stil werden deshalb nicht gebaut, und die Gruppe `Band` in der Zahl entfällt. Übrig bleibt die gemessene Lücke der Gitarre zu echten Aufnahmen (siehe „Grundlagen“); das wäre ein Vorhaben „echter klingen“ und nur aufzunehmen, wenn sie ihn beim Spielen stört. Die Frage nach dem Wechsel der Spielweise innerhalb eines Songs (Strophe gezupft, Refrain angeschlagen) geht in das Gespräch zu Phase 3. Der Rest dieses Abschnitts ist der Stand vor der Entscheidung.

Zweig `feat/style-grooves`. **Vor dem Plan steht ein Gespräch mit dem Nutzer (G3)** und ein eigener Entwurf unter `docs/superpowers/specs/`.

**Was feststeht:** Jeder Stil bekommt einen eigenen Mustersatz. Die Verdrahtung ist klein: `grooves.json` hält schon mehrere Sätze je Taktart (in 4/4 `straight` und `latin`), ein Track kann einen tragen (`track.groove`, Aktion `setGroove`, Auswahl im Modul Rhythmus), `grooveIdFor` in `generator.cpp` wählt ihn. Es fehlt: Der Stil nennt keinen (`applyStyle` in `session.cpp` setzt `groove` nicht), und es gibt zu wenige. Die Zahl bekommt eine Gruppe `Band`.

**Was zu klären ist (G3):** Welche Stile zuerst? Soll er Spielmuster selbst wählen können oder nur über den Stil? Wie viel Wechsel innerhalb eines Songs (Strophe gezupft, Refrain angeschlagen)? Soll „einfach ↔ reich“ auch die Band betreffen?

**Grundlagen:** `C:\dev\samples-raw\study-generator\rhythm.txt` und `real-rhythm.json` (je Stilgruppe: Anschläge je Takt, Verteilung auf die Sechzehntel, Anteil Akkord, Doppelgriff, Einzelton, Swing); die jüngste `compare.txt` unter `…\realism\`; `native/UEBERGABE.md`, Abschnitt „Generator: echter klingen“, Liste „Nächste Schritte“ Punkte 2 und 3. Die echten Gitarren schlagen 8 bis 12 Mal je Takt an, meist Einzeltöne und Doppelgriffe; die Muster der App haben 2 bis 3 feste Anschläge.

**Warnung:** Eigene Bassmuster für Rock und Metal wurden am 2026-12-04 versucht und zurückgenommen (die Messung bewegte sich nicht, drei Engine-Prüfungen brachen). Deshalb: je Stil einzeln, nach jedem die Messung, und die Engine-Tests (`btg_engine_tests`) vorher lesen.

**Grobe Schritte:** (1) `styles[i].groove` in den Daten, `applyStyle` setzt ihn, `setMeter` behält die heutige Regel; (2) je Stil ein Satz, begonnen bei der Gitarre (`chords.stabs`, `extraStabs`, `arps`), aus den Rastern der Studie abgeleitet; (3) Bass und Schlagzeug je Stil; (4) Gruppe `Band` in der Zahl; (5) Messung und Hörpaare je Stil.

**Prüfung:** „Gitarre Rhythmusraster“ und „Gitarre Anschläge je Takt“ je Stilgruppe näher an echt als vorher; Gesamtabstand nicht schlechter; Hörurteil je Stil.

**Modellwahl:** Entwurf und das Ableiten der Muster aus den Rastern Fable; Dateneingabe und Verdrahtung Sonnet; Läufe Haiku; Durchsicht Fable.

# Phase 3: Mehrere Teile je Song

Zweig `feat/progression-parts`. Vorher G4 (Darstellung) und ein eigener Entwurf.

**Was feststeht:** `state().progressions` bekommt weitere Einträge (Phase 1 hat die Liste angelegt). `track.bars` hält die Takte aller Folgen hintereinander, damit jeder, der einen Takt liest, weiter aus einer Liste liest; eine neue Liste im Track sagt je Folge Anfang und Länge. Ein Liedteil trägt `progression: <Index>`; fehlt das Feld, gilt 0. Die Zahl hat je Folge eine Gruppe (`A 7.1.1.0 │ B 5.0.2.0`).

**Wo angesetzt wird:** `ChordIndex` in `harmony.cpp` (Zeile 136 bis 148) und `chordIndex` in `generator.cpp` (Zeile 174) sind die beiden Stellen, die Takt zu Akkord rechnen; `SECTION_KEYS` in `track.cpp` (Zeile 244) ist die Liste der erlaubten Felder eines Teils; `form_roll.cpp` vergibt die Folgen an die Teilarten; `position()` in `session.cpp` baut die Anzeige der Folge; `progressionRoles`, `nextDistinctChord`, `beatsUntilChange` in `harmony.cpp` laufen über die Länge der Folge.

**Liedteile und Länge der Folge gehören hierher:** Längen von Teilen entstehen in `form_roll.cpp` an fünf Stellen (`drawSlot`, `lengthOptions` in `fitInRange`, `fitAnyLength` in Schritten von 2 Takten, `insertBridge`, die Obergrenze `cap`). Wer Folgen über 8 Takte würfeln will, muss dort überall ansetzen oder den Schluss an das Ende jedes Teils legen statt in jeden zweiten Durchgang.

**Was zu klären ist:** Wie zeigen Editor, Akkordrad und die Zeile „jetzt / als Nächstes“ mehrere Folgen (Reiter A/B/C am Editor)? Welche Teilart bekommt welche Folge (Vorschlag: Daten in `form`, etwa Strophe A, Refrain B, Bridge C, mit einer Wahrscheinlichkeit für „nur A“)? Wie wählt der Würfel B passend zu A (Vorschlag: anderes Grundmuster, bevorzugt mit anderem ersten Akkord; Gewichte in den Daten)?

**Prüfung:** ein Track ohne das neue Feld spielt bitgleich wie vorher (eingefrorene Werte ohne `--accept`); Zählung: Anteil der Songs mit mehr als einer Folge je Stil; Hörpaare.

**Modellwahl:** Entwurf Fable; Umbau von `ChordIndex` und Form Opus; Seite Sonnet; Durchsicht Fable.

# Phase 4: Editor mit Markierungen

Zweig `feat/progression-editor`. Vorher G4 (Aussehen und Wörter) und ein eigener Entwurf.

**Was feststeht:** Aktionen zum Ersetzen, Einfügen und Verschieben eines Akkords (heute nur `addChord` hinten und `removeChord`). Der Editor bietet Akkorde außerhalb der Tonart an (der Track erlaubt sie seit Phase 1): eine Liste geliehener Stufen je Skalenart in den Daten erweitert, was `chordOptions` anbietet. Eine Tabelle der Schritte in den Daten: von Stufe zu Stufe die Häufigkeit je Stilgruppe (gezählt mit `C:\dev\samples-raw\study-generator\harmony.mjs`, das die Wechsel schon zählt) und ein Wort für die Wirkung. Der Editor markiert jeden Kandidaten nach dem Schritt vom letzten Akkord und dem Weg zurück zum ersten.

**Was zu klären ist:** Aussehen der Markierung (Punkte, Farbe, Reihenfolge); die Wörter (Vorschlag: löst auf, bleibt offen, Spannung, heller, dunkler, traurig, fremd) und ihre Zuordnung, die der Nutzer nach Gehör prüft; ob die Markierung auch am Akkordrad steht.

**Bezug zu Phase 1:** Die Tabelle der Schritte kann danach auch Schlüsse und Würzen speisen (statt der Startlisten); das ist eine Datenänderung plus eine neue Würz-Art.

**Prüfung:** Oberflächen-Tests der neuen Aktionen; die Zählung der Tabelle stimmt mit `harmony.txt` überein (Stichprobe: rock IV→I 93, groove V→i 102); Urteil des Nutzers zu den Wörtern.

**Modellwahl:** Wörter und Zuordnung Fable mit dem Nutzer; Tabelle aus den Zählungen Sonnet oder Haiku; Aktionen im Kern Opus; Seite Sonnet.
