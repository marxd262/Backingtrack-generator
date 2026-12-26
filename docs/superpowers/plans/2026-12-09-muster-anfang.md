# Muster, die nicht zu Hause beginnen: Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 22 neue Muster, die nicht auf der Tonika beginnen, damit Refrain (B) und Bridge (C) meistens anders anfangen als die Strophe (A), ohne dass eine geteilte Zahl von heute eine andere Folge ergibt.

**Architecture:** Nur Daten und Prüfungen. Die Muster kommen ans Ende der Listen in `music.json`; der Würfel, die Auswahl im Baustein, die Zahl und die Regel `sameStart` kennen sie von selbst. Vorher wird der Schutz der Reihenfolge geschlossen (die eingefrorene Liste gleicht der Datenliste, je Eintrag eine Prüfsumme). Die Gewichte je Stil und `sameStart` werden auf zwei Zielwerte eingestellt, die ein Test im Kern festhält und das Zählwerkzeug an Songs misst.

**Tech Stack:** wie in den Plänen davor: C++20 im Kern (`native/core`), eine Seite aus einfachem JavaScript in der WebView2 (`native/app/ui`), Playwright gegen die echte App (`native/tests/ui`), Werkzeuge in Node (`native/tools`).

**Spec:** [docs/superpowers/specs/2026-12-09-muster-anfang-design.md](../specs/2026-12-09-muster-anfang-design.md), vom Nutzer am 2026-12-09 freigegeben. Wo Plan und Spec sich widersprechen, gilt die Spec, und der Widerspruch wird gemeldet.

**Zweig:** `feat/progression-starts` ab `develop` `754bdce`. Gebaut wird in einem eigenen Arbeitsbaum (der Hauptordner gehört dem Nutzer, der dort die App startet). Nichts wird zusammengeführt oder gepusht.

**Stand:** Erste Fassung (2026-12-09), nicht gegengelesen. Kein Task ist gelaufen.

## Einstieg

Wo was liegt, die Befehle und wie Tests im Kern gebaut sind, steht in den Plänen davor: [2026-12-06-folgen-bausteine.md](2026-12-06-folgen-bausteine.md) („Einstieg für jemanden ohne Vorwissen“) und [2026-12-08-mehrere-folgen.md](2026-12-08-mehrere-folgen.md) („Einstieg“). Zeilennummern dort sind älter; nach Namen suchen. Dazu für diesen Plan:

- **Ein Muster** ist ein Eintrag `{ "name", "degrees", "styles"? }` in `native/core/data/music.json` unter `progressions.<Skalenart>`. `degrees` sind Plätze in den Akkorden der Tonart (`allowedChords`): 0 bis 6 die sieben Stufen der Skalenart, in Moll zusätzlich 7 für die Dur-Dominante. Ein Schritt aus zwei Plätzen (`[5, 6]`) ist ein in der Mitte geteilter Takt. Die Nummer eines Musters in der Zahl ist sein Platz in der Liste, ab 1.
- **Gewichte:** `styles` nennt je Stil ein Gewicht; `"*"` gilt für alle nicht genannten Stile und für den Zug ohne Stil; ohne `styles` ist das Gewicht überall 1. Gelesen in `native/core/src/harmony.cpp` (`data()`, `patternFor`); Gewichte sind Kommazahlen.
- **Der Zug:** `patternFor(mode, seed, style, others)` zieht das Muster; mit `others` (die Folgen davor) scheiden deren Muster aus, und ein Muster mit demselben ersten Platz wie das Muster der ersten Folge zählt `blocks.sameStart`-fach. `rollCode(key, beats, color, roll, style, richness, keep, others)` in `harmony.h` ruft ihn; das Muster hängt nicht an `richness`.
- **Der Zug ohne Stil** (`progressionFor(key, seed)`) hat eingefrorene Werte (`native/core/tests/golden/logic/progressionFor.json`).
- **Der Schutz der Reihenfolge:** Block „blocks order“ in `native/core/tests/test_logic.cpp` gegen `native/core/tests/golden/blocks-order.json` (heute: nur Namen, nur „die eingefrorene Liste ist der Anfang der Datenliste“).
- **Zählwerkzeug:** `native/tools/progression-stats.mjs` (`songOf(track)`, `countsOf(songs)`, Selbsttest mit `--self-test`). Programme des Stands vor diesem Zweig: `C:\dev\samples-raw\study-generator\bin-parts`.

## Global Constraints

- Antworten an den Nutzer auf Deutsch; Commit-Nachrichten auf Englisch; Bezeichner und Kommentare im Kern und in den Werkzeugen auf Englisch, Kommentare in `native/app/ui` auf Deutsch. Stil der Datei übernehmen.
- Nie nach `develop` zusammenführen, nie pushen. Umsetzer committen nicht; die leitende Sitzung committet nach ihrem Bericht.
- Quelltext mit dem Edit-Werkzeug ändern, nicht mit Skripten. Keine Änderung an `.github/workflows`. Kein `npm install` im Arbeitsbaum.
- Tests und Prüfungen dürfen die App nicht sichtbar starten: nur `native\build.ps1`, `npm run test:app`, `npx playwright test -c native/tests/ui <Datei>` und die Werkzeuge unter `native/tools`; `BTG_SHOW=1` nicht setzen, `native\start.cmd` nicht ausführen.
- **Nur anhängen:** Kein vorhandener Eintrag der Listen (Muster, Aufteilungen, Schlüsse, Würzen) wird verschoben, umbenannt oder in dem geändert, was seine Takte bestimmt. Gewichte vorhandener Einträge bleiben, wie sie sind.
- **Jedes neue Muster trägt `"*": 0`** und nennt seine Stile ausdrücklich. Damit bleiben der Zug ohne Stil (`progressionFor.json` ohne `--accept` gleich) und der Stil Blues, wie sie sind.
- **Jede Zahl von heute ergibt dieselben Takte wie heute.** `parity.json`, `progressionFor.json`, `chordTimeline.json`, `progressionRoles.json` und die eingefrorenen Klangwerte (`native/core/tests/golden/sound`) bleiben ohne `--accept` gleich.
- Geänderte eingefrorene Werte (alles, was eine Sitzung würfelt) werden mit `--accept` angenommen. Der Bericht nennt jede geänderte Datei mit Grund und belegt an zwei Fällen mit `--show session <Stelle>` vorher und nachher, dass sich nur ändert, was am Würfel hängt; der Commit nennt die Dateien.
- Zielwerte der Spec: A beginnt in 70 bis 80 % auf der Tonika (Blues 100 %); B beginnt in mindestens 75 % auf einem anderen Akkord als A (Blues ausgenommen).
- Die Namen der neuen Muster wörtlich wie in Task 3 (sie stehen in der Auswahl der Seite).

## Review Focus

1. **Eine geteilte Zahl von heute** (`7.3.1.2-4.0.2.0`, alle Nummern bis 17 in Moll, 11 in Dur) ergibt dieselben Takte. Gehalten durch die Prüfsummen aus Task 1 und die von Hand nachgerechneten Folgen im Block „blocks“; Task 3 darf beide nicht anfassen.
2. **Ein gespeichertes Profil von vorher** lädt mit denselben Takten (seine Zahl gilt weiter). Sein gemerkter Wurf würfelt bei einem späteren Stilwechsel aus dem größeren Topf, also anders als vor der Änderung: gewollt, steht in der Übergabe. Test in Task 3 (die vorhandenen Prüfungen in „code storage“ bleiben unverändert grün).
3. **Ein neues Muster von Hand gewählt, in einem Stil ohne Gewicht dafür** (Moll 20 im Funk): Die Auswahl bietet es an, die Takte stimmen, die Zahl ist `20.0.0.0`, und der Würfel der Folge mit gehaltenem Muster lässt es stehen. Test in Task 3 (Seite).
4. **Bausteine auf einem Muster, das nicht zu Hause beginnt** (Schluss „nach Hause“, Würze „sus2 zu Hause“, Aufteilung „breit“, Taktart 3/4, jede Akkordfarbe): Jede Kombination ergibt einen gültigen Track. Der Block „blocks“ läuft über alle Zahlen der Daten; Task 3 prüft, dass er die neuen Nummern einschließt.
5. **Eine Zahl mit einer Nummer hinter der Liste** (Moll 25) wird abgelehnt wie bisher eine zu hohe. Test in Task 3; ein vorhandener Test, der 18 als „zu hoch“ benutzt, zieht auf die neue Grenze um.

## Modellwahl

| Arbeit | Modell | Warum |
|---|---|---|
| Task 1 (Prüfung im Kern) und Task 2 (Werkzeug) | Sonnet; Durchsicht Sonnet | klar umrissen, je eine Datei mit Test |
| Task 3 (Daten, Gewichte, eingefrorene Werte, Tests der Seite) | Opus; Durchsicht Opus | Einstellen nach Messung, breite Änderung eingefrorener Werte |
| Task 4 (Läufe, Messung, Hörpaare, Übergabe) | leitende Sitzung, Läufe als Hintergrundbefehl | Werkzeug-Aufrufe und ein kleines Werkzeug |
| Schlussdurchsicht über den Zweig ab `754bdce` | Fable | wie bisher |

---

### Task 1: Der Schutz der Reihenfolge

**Files:**
- Modify: `native/core/tests/test_logic.cpp` (Block „blocks order“), `native/core/tests/golden/blocks-order.json`
- Modify, nur falls nötig: `native/core/src/harmony.h`, `harmony.cpp` (die Arten der Würzen für den Test lesbar machen)

**Interfaces:**
- Produces:
  - `blocks-order.json` in neuer Form: jede Liste hält Einträge `{ "name": <Name oder id>, "sum": "<8 Hex-Stellen>" }` statt bloßer Namen (`layouts`, `endings`, `spices`, `progressions.<Skalenart>`).
  - `sum`: FNV-1a (32 Bit) über den kompakten JSON-Text des Eintrags aus `music.json` ohne das Feld `styles`. Gewichte gehen also nicht ein, alles andere schon.
  - Eine Funktion im Test `orderProblems(const Json& frozen, const Json& music) -> std::vector<std::string>` (leer = in Ordnung), die der Block mit den echten Dateien und mit veränderten Kopien ruft.

- [ ] **Step 1: Tests schreiben** (im Block „blocks order“, mit Kopien der echten Daten im Speicher):
  - die echten Dateien: keine Meldung;
  - ein Muster an die Datenliste angehängt, nicht an die eingefrorene: eine Meldung, die Liste, Platz und die erwartete Zeile `{ "name": …, "sum": … }` nennt;
  - ein eingefrorener Eintrag mehr als in den Daten: Meldung;
  - zwei Muster in den Daten vertauscht: Meldung;
  - `degrees` eines vorhandenen Musters geändert: Meldung (Summe); nur sein `styles` geändert: keine Meldung;
  - ein Feld einer Aufteilung, eines Schlusses und einer Würze geändert, das nicht `styles` ist: je eine Meldung;
  - ein Stil in einem `styles` (Muster und Baustein), den `music.styles` nicht kennt: Meldung; `"*"` ist erlaubt;
  - eine Skalenart in `progressions`, die `music.modes` nicht kennt, und eine Skalenart aus `music.modes` ohne Liste: je eine Meldung;
  - eine Würze mit einer Art (`kind`), die der Kern nicht kennt: Meldung. Die bekannten Arten kommen aus dem Kern, nicht aus einer zweiten Liste im Test.
- [ ] **Step 2:** `native\build.ps1 -NoApp -NoTests`, dann `native\build\core\Release\btg_logic_tests.exe native\core\tests\golden\logic`; erwartet: die neuen Fälle rot (die Prüfung kennt nur Namen und „Anfang der Liste“).
- [ ] **Step 3: Umsetzen.** `orderProblems` schreiben, `blocks-order.json` in die neue Form bringen (alle 46 Muster und alle Bausteine mit ihrer Summe; die Reihenfolge der Datei bleibt). Die Zeile, die der Test am Ende druckt, nennt die neue Regel.
- [ ] **Step 4:** bauen, laufen lassen; erwartet: „blocks order: 0 … wrong“, alle anderen Blöcke unverändert grün, kein eingefrorener Wert geändert.
- [ ] **Step 5: Commit** `test(core): the frozen order of patterns and blocks equals the data, with a checksum per entry and a check of the names`.

### Task 2: Das Zählwerkzeug misst den Anfang

**Files:**
- Modify: `native/tools/progression-stats.mjs`

**Interfaces:**
- Produces:
  - `songOf(track)` gibt zusätzlich `starts`: je Folge die Tonklasse (0 bis 11, `pitchClass`) des Grundtons ihres ersten Akkords.
  - `countsOf(songs, keyRoot)` gibt zusätzlich `home` (Anteil der Songs, deren `starts[0]` die Tonklasse von `keyRoot` ist, Prozent mit einer Nachkommastelle) und `apart` (unter den Songs mit mehr als einer Folge der Anteil mit `starts[1] !== starts[0]`; ohne solche Songs `null`).
  - Die Tabelle des Werkzeugs bekommt die Spalten `home%` und `apart%`; `--out` schreibt beide mit.

- [ ] **Step 1: Selbsttest erweitern** (`selfTest`): ein Track ohne Liste der Folgen (A beginnt auf A: `starts` `[9]`), einer mit zwei Folgen (Am…, F…: `[9, 5]`), ein geteilter erster Takt zählt mit seinem ersten Akkord; `countsOf` über vier Songs in A (einer beginnt auf F; zwei haben zwei Folgen, davon eine mit anderem Anfang): `home` 75, `apart` 50; ohne Songs mit mehreren Folgen `apart` `null`.
- [ ] **Step 2:** `node native/tools/progression-stats.mjs --self-test`; erwartet: scheitert an den neuen Prüfungen.
- [ ] **Step 3: Umsetzen.**
- [ ] **Step 4:** Selbsttest grün; `npm test` 53 von 53. Dann die Zahlen vorher: `node native/tools/progression-stats.mjs C:/dev/samples-raw/study-generator/bin-parts --n 500 --richness 50`; erwartet in jeder Zeile `home%` 100 und `apart%` 0. Die Tabelle in den Bericht.
- [ ] **Step 5: Commit** `feat(tools): progression-stats counts how often A starts at home and B starts elsewhere`.

### Task 3: Die neuen Muster

**Files:**
- Modify: `native/core/data/music.json` (`progressions`, `blocks.sameStart`), `native/core/tests/golden/blocks-order.json`
- Modify: `native/core/tests/test_logic.cpp` (neuer Block „progression starts“; „rollCode without keep“; im Block „progression count“ der Teil „B passt zu A“)
- Modify: eingefrorene Werte unter `native/core/tests/golden/logic` (nur, was eine Sitzung würfelt)
- Modify: `native/tests/ui/progression-code.spec.js` und die Specs, die sich auf die Folge einer Variante verlassen; `native/PROTOKOLL.md`, wo es die Zahl der Muster oder `sameStart` nennt

**Interfaces:**
- Consumes: Task 1 (jeder neue Eintrag braucht seine Zeile in `blocks-order.json`; die Meldung des Tests nennt sie), Task 2 (`home%`, `apart%`).
- Produces: die 22 Muster unten, in dieser Reihenfolge am Ende ihrer Liste. Die Spalte „Stile“ nennt, welche Stile ein Gewicht bekommen (Startwert 1); die Zahlen stellt dieser Task ein.

| Skalenart | Nr. | `name` | `degrees` | Stile |
|---|---|---|---|---|
| minor | 18 | `bVI-bVII-i-i` | `[5, 6, 0, 0]` | funk, psych, dreamy, rock, hardrock, reggae, country, poppunk |
| minor | 19 | `bVI-bIII-bVII-i` | `[5, 2, 6, 0]` | dreamy, poppunk, psych, reggae |
| minor | 20 | `iv-bVI-i-bVII` | `[3, 5, 0, 6]` | hardrock, rock |
| minor | 21 | `bVII-bVI-V-i` | `[6, 5, 7, 0]` | funk, psych |
| minor | 22 | `bVI-V-i-i` | `[5, 7, 0, 0]` | funk, reggae |
| minor | 23 | `iv-V-i-i` | `[3, 7, 0, 0]` | funk, country |
| minor | 24 | `bIII-bVII-i-bVI` | `[2, 6, 0, 5]` | dreamy, poppunk, rock |
| major | 12 | `IV-I-V-vi` | `[3, 0, 4, 5]` | alle acht (ohne blues) |
| major | 13 | `vi-IV-I-V` | `[5, 3, 0, 4]` | dreamy, poppunk, reggae, psych |
| major | 14 | `IV-V-I-I` | `[3, 4, 0, 0]` | country, poppunk, rock |
| major | 15 | `IV-I-IV-V` | `[3, 0, 3, 4]` | rock, country |
| major | 16 | `V-IV-I-I` | `[4, 3, 0, 0]` | rock, hardrock |
| major | 17 | `ii-V-I-I` | `[1, 4, 0, 0]` | country, reggae, funk |
| dorian | 7 | `IV-i-IV-i` | `[3, 0, 3, 0]` | alle acht |
| dorian | 8 | `bVII-IV-i-i` | `[6, 3, 0, 0]` | alle acht |
| dorian | 9 | `bIII-IV-i-i` | `[2, 3, 0, 0]` | alle acht |
| phrygian | 5 | `bII-i-bII-i` | `[1, 0, 1, 0]` | alle acht |
| phrygian | 6 | `bIII-bII-i-i` | `[2, 1, 0, 0]` | alle acht |
| lydian | 5 | `II-I-II-I` | `[1, 0, 1, 0]` | alle acht |
| lydian | 6 | `vii-II-I-I` | `[6, 1, 0, 0]` | alle acht |
| mixolydian | 5 | `bVII-IV-I-I` | `[6, 3, 0, 0]` | alle acht |
| mixolydian | 6 | `IV-I-bVII-IV` | `[3, 0, 6, 3]` | alle acht |

- [ ] **Step 1: Tests schreiben.**
  - Neuer Block „progression starts“ in `test_logic.cpp`, auf `rollCode` (Tonart A in jeder der sechs Skalenarten, `beats` 4, Farbe `triads`, `richness` 0.5, Würfe 1 bis 500):
    - je Stil außer blues und je Skalenart: Der Anteil der Würfe, deren Muster auf Platz 0 beginnt, liegt zwischen 70 und 80 %;
    - blues: in jeder Skalenart 100 %;
    - je Stil außer blues und je Skalenart: A ist der Wurf `n`, B ist `rollCode(…, roll n + 100000, …, keep null, others [A])`; in mindestens 75 % der Paare beginnt das Muster von B auf einem anderen Platz als das von A; nie haben beide dasselbe Muster;
    - jede neue Nummer der Tabelle ergibt in a-Moll bzw. C-Dur (und den Modi auf A bzw. C) mit `triads` die Akkorde der Spec (`18` in a-Moll: F G Am Am; `12` in C-Dur: F C G Am; `7` dorisch auf A: D Am D Am; `5` mixolydisch auf C: B♭ F C C; die übrigen ebenso aus `degrees`);
    - Moll `25`, Dur `18`, dorisch `10`: als Zahl ungültig.
  - „B passt zu A“ im Block „progression count“: Der Anteil der Paare mit demselben Anfang liegt jetzt wirklich unter dem ohne `sameStart`; die Abkürzung mit ihrem `shortcut:`-Kommentar entfällt.
  - Seite (`progression-code.spec.js`): in a-Moll mit Dreiklängen Muster 20 wählen (Stil Funk, der kein Gewicht dafür hat): Chips Dm F Am G, Zahl `20.0.0.0`; mit gehaltenem Muster lässt der Würfel der Folge es über 10 Klicks stehen. Die Zahl `25` wird abgelehnt.
- [ ] **Step 2:** bauen, laufen lassen; erwartet: „progression starts“ rot (kein Muster beginnt woanders), „B passt zu A“ rot, die neuen Nummern ungültig.
- [ ] **Step 3: Umsetzen.** Die 22 Einträge mit `"*": 0` und Startgewicht 1 für ihre Stile anhängen, ihre Zeilen in `blocks-order.json` ergänzen. Dann die Gewichte je Stil und, wenn nötig, `blocks.sameStart` so einstellen, dass „progression starts“ grün ist (Startwert `sameStart` 0.25; der Überschlag der Spec erwartet einen Wert um 0.12). Eine Stellschraube je Stil und Skalenart reicht meist: das gemeinsame Gewicht seiner neuen Muster.
- [ ] **Step 4:** bauen; „progression starts“, „blocks order“ und „blocks“ grün. Der Block „blocks“ läuft über alle Zahlen der Daten: Seine Zahl der Kombinationen muss gestiegen sein (vorher 86 940); alt und neu in den Bericht. Der Vergleichswert in „rollCode without keep“ ändert sich (der Topf ist größer): neu festhalten und im Bericht alt und neu nennen. Eingefrorene Werte annehmen (`--accept`) und belegen wie in den Global Constraints; ohne `--accept` gleich bleiben müssen `parity.json`, `progressionFor.json`, `chordTimeline.json`, `progressionRoles.json`.
- [ ] **Step 5:** `native\build.ps1` (ctest 11 von 11), `npm test`, die ganze Oberflächen-Suite `npm run test:app` (allein laufen lassen), `node native/tools/ui-check.mjs` (die Zeile zu `credits.html` ist älter als dieser Zweig). Ein Spec, der sich auf die Folge einer Variante verlässt, stellt sie über eine Zahl her, statt seine Erwartung zu lockern.
- [ ] **Step 6: Zählung nachher** mit den gebauten Programmen (`node native/tools/progression-stats.mjs native/build/core/Release --n 500 --richness 0`, `50`, `100`): `home%` und `apart%` je Stil in a-Moll und A-Dur in den Bericht. Weichen sie um mehr als fünf Punkte von den Anteilen des Tests ab, die Ursache nennen (ein Baustein, der den ersten Akkord ändert).
- [ ] **Step 7: Commit** `feat(progression): 22 patterns that do not start at home, weighted so that B mostly starts elsewhere than A`.

### Task 4: Messung, Hörpaare, Abschluss und Tor

Arbeit der leitenden Sitzung.

**Files:**
- Modify: `native/tools/parts-ab.mjs` (Aufruf mit `--before <Ordner der alten Programme>`), `native/UEBERGABE.md`

- [ ] **Step 1:** auf dem letzten Stand: `native\build.ps1`, `npm test`, `npm run test:app` ganz und allein, `node native/tools/ui-check.mjs`, `node native/tools/sound-compare.mjs` (unverändert erwartet).
- [ ] **Step 2: Realismus-Messung.** Programme des Stands nach `C:\dev\samples-raw\study-generator\bin-starts` kopieren; `VARIANTS=17,42,77,5,23,61 sh C:/dev/samples-raw/study-generator/realism/run.sh <bin-starts> <realism/out-starts-6>` als Hintergrundbefehl. Vorher: `realism\out-parts-6` (0,97). Gesamtabstand nicht schlechter als vorher plus 0,05.
- [ ] **Step 3: Hörpaare** nach `.superpowers/audio-ab/progression-starts`. `parts-ab.mjs --before C:/dev/samples-raw/study-generator/bin-parts`: je Stil die erste Variante ab 17, die mit den alten Programmen zwei klingende Folgen hat. „Vorher“ ist dieser Song. „Nachher“ hat dieselbe Strophe (die alten Zahlen eingegeben, dann B freigegeben) und als Refrain den ersten Wurf des Würfels von B, dessen Muster woanders beginnt als A. Dazu drei Songs (dreamy, rock, funk), deren Strophe mit den neuen Programmen woanders beginnt, gegen dieselbe Variante der alten Programme. `LIESMICH.txt` nennt je Probe Zahl, Form und Akkorde und sagt, dass die Häufigkeit in der Zählung steht, nicht in den Paaren. Selbsttest des Werkzeugs erweitern.
- [ ] **Step 4:** Schlussdurchsicht über den Zweig ab `754bdce` (ein frischer Reviewer), eine Korrekturrunde, eine Gegenprüfung.
- [ ] **Step 5:** Abschnitt in `native/UEBERGABE.md`: die Muster, die Zielwerte und die gemessenen Anteile, die eingestellten Gewichte und `sameStart`, was sich für gespeicherte Profile ändert (Review Focus 2), der geschlossene Schutz der Reihenfolge (wie man einen Eintrag anhängt), Entscheidungen ohne den Nutzer mit ihren Kosten, Offenes. Commit `docs: handover of the patterns that do not start at home`.
- [ ] **Step 6: Tor.** Dem Nutzer berichten: ein Schritt zum Hören (`ab-open.cmd`), ein Schritt zum Ausprobieren (eine Kopie der gebauten App mit eigenem Speicherordner), die Zahlen, seine offenen Entscheidungen (die Liste, die Gewichte, `sameStart`). Nicht zusammenführen.
