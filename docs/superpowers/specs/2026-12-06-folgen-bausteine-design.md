# Entwurf: Folgen aus Bausteinen, sprechende Zahl, Spielweise je Stil

Stand 2026-12-06, dritte Fassung: nach der Durchsicht durch einen frischen Reviewer (Abschnitt „Durchsicht“ am Ende) und den Entscheidungen des Nutzers dazu. Ergebnis des Entwurfsgesprächs vom 2026-12-05/06. Nichts davon ist gebaut. Der Umsetzungsplan steht in [docs/superpowers/plans/2026-12-06-folgen-bausteine.md](../plans/2026-12-06-folgen-bausteine.md).

Wörter: **Folge** = Akkordfolge (im Code `bars`, `progression`). **Variante** = die Zahl 1 bis 9999, aus der die App heute alles Zufällige ableitet (`track.seed`). **Stil** = eine der neun Vorgaben in `music.json` `styles` (funk, psych, dreamy, blues, rock, hardrock, reggae, country, poppunk). **Skalenart** = `key.mode` (minor, major, dorian, phrygian, lydian, mixolydian).

## Entschieden vom Nutzer am 2026-12-06 (nach der Durchsicht)

1. **Akkorde außerhalb der Tonart kommen gleich in Phase 1** („die akkorde machen wir direkt mit“). Dafür öffnet Phase 1 zuerst die Gültigkeitsprüfung des Tracks (Abschnitt „Der Track erlaubt Akkorde außerhalb der Tonart“).
2. **Ausgangsstand ist `develop` mit den Amp-Presets.** `feat/amp-presets` ist per Squash nach `develop` gekommen (Commit `0c0897a`, nicht gepusht).

## Warum

Der Nutzer (2026-12-05): Egal, was er an Stil oder anderem ändert, die Tracks klingen alle ähnlich, bei den Akkorden und bei dem, was die Band spielt. „Die Instrumente klingen zwar anders, aber die Band spielt im Grunde dasselbe.“ Das frustriert. Er will nicht nur mehr Zufall, sondern mehr, einfachere und bessere Steuerung, und zugleich soll besser werden, was die App von sich aus erzeugt. Einfache Folgen wie I–IV–V sollen als Einstieg bleiben.

## Wie es heute ist (geprüft am 2026-12-06, Zweig `feat/amp-presets`)

- **Eine Folge je Track.** `track.bars` ist eine Liste von Takten `{ chord: { root, quality }, beats, change?: { at, chord } }`. `change` ist ein zweiter Akkord ab der Takthälfte. Höchstens 12 Takte (`MAX_CHORDS` in `native/core/src/session.cpp`).
- **46 Vorlagen** in `native/core/data/music.json` unter `progressions`, je Skalenart eine Liste (minor 17, major 11, dorian 6, phrygian 4, lydian 4, mixolydian 4). 40 sind 4 Takte lang, 6 sind 12-Takt-Blues. Jede hat einen Namen (`name`), Stufen (`degrees`, Index in `allowedChords(key)`; in Moll ist Index 7 die Dur-Dominante) und Gewichte je Stil (`styles`). Einige enthalten schon geteilte Takte (ein Schritt aus zwei Stufen).
- **Die Wahl** trifft `progressionFor(key, seed, style)` in `native/core/src/harmony.cpp`: ein gewichteter Wurf aus der Variante. Je Stil kommen in Moll 4 bis 12 Vorlagen in Frage. Hardrock zieht zu 43 % dieselbe, Rock zu 30 %, Blues zu 52 % dieselbe 12-Takt-Form. Alle Moll-Vorlagen bestehen aus denselben sechs Stufen.
- **Neue Folge nur mit neuer Variante.** `newVariant` würfelt Folge, Liedform und alles andere zusammen; eine von Hand gebaute Folge geht dabei verloren. Ein Stilwechsel leitet die Folge mit derselben Zufallszahl neu ab und landet oft bei derselben oder einer Nachbarfolge. Der Klick auf „Los“ würfelt nichts.
- **Der Editor** (`native/app/ui/progression-editor.js`) kann hinten anhängen und entfernen. Er bietet nur Akkorde der Tonart an.
- **Ein gültiger Track** hat nur Akkorde der Tonart: Grundton auf einer Stufe von `allowedChords`, Akkordart passend zur Grundart der Stufe (`chords[<art>].on`). `sus2` und `sus4` sitzen auf Dur- und Moll-Stufen, `maj7` und `dom7` nur auf Dur-Stufen.
- **Die Liedform** (`track.form.sections`) lässt jeden Teil dieselbe Folge von vorn beginnen (`ChordIndex` in `harmony.cpp`, `chordIndex` in `generator.cpp`). Teile sind meist 4, 8, 12 oder 16 Takte lang; beim Anpassen an die Ziellänge entstehen auch 10 und 14.
- **Die Akkordfarbe** (`colorProgression`) setzt die Akkordart jedes Akkords nach der Grundart seiner Stufe neu (Farben: triads, sevenths, extended, power, blues, groove). Sie überschreibt dabei jede Akkordart, die vorher da war.
- **Die Band:** Der Stil setzt Instrumente, Verstärker, Tempo und Schlagworte, aber keinen Mustersatz. In 4/4 spielen alle Stile aus `straight` in `native/core/data/grooves.json`: 7 Anschlagmuster der Gitarre mit je 2 bis 3 festen Anschlägen, 5 Zupfmuster, je Stufe 4 bis 5 Bassmuster und 5 bis 6 Bassdrum-Muster. In der Realismus-Messung steht „Gitarre Rhythmusraster“ bei Blues, Rock und Metal am Anschlag (2,0 von 2,0), bei Groove bei 1,6.
- **Die echten Tracks** (35 beschriftete, rund 30 von Elevated Jam Tracks; Auswertung in `C:\dev\samples-raw\study-generator\harmony.txt`): A- und B-Teile mit eigener Folge, 3 bis 8 Akkorde je Teil, Wiederholungen mit anderem Schluss, ungleich lange Akkorde, einzelne Akkorde außerhalb der Tonart (Fm in C-Dur, E7 und D7 in C-Dur).

## Ziele

1. Tracks unterscheiden sich hörbar: die App erzeugt von sich aus abwechslungsreichere Folgen, die näher an den echten Tracks liegen.
2. Der Nutzer lenkt das leicht: eine Folge allein neu würfeln, ein Muster mit Namen wählen, von einfach bis reich einstellen.
3. Einfache Folgen bleiben erreichbar (reines Grundmuster, etwa I–IV–V).
4. Eine technische Zahl beschreibt die Folge und lässt sich teilen und wiederfinden.
5. Ein Song kann mehrere Folgen haben (A, B, C und weitere).
6. Der Editor zeigt, welche Akkorde passen und was sie bewirken.
7. Die Band spielt je Stil anders.
8. Alles ist so gebaut, dass Erweiterungen leicht sind (Nutzer, 2026-12-06).

## Nicht-Ziele

- Kein Plugin-System, keine vom Nutzer definierbaren Bausteine, kein Editor für die Listen.
- Keine Akkordwechsel außerhalb von Eins und Takthälfte.
- Kein Würfeln Akkord für Akkord nach Statistik (verworfen, siehe Wege).
- Alte Variantennummern müssen nicht dieselben Tracks ergeben wie vorher.
- Die Liedform wird in Phase 1 nicht umgebaut.

## Anti-Ziele (wäre ein Fehlschlag, auch wenn es technisch läuft)

- Die Standardeinstellung klingt weiter wie heute, und Abwechslung gibt es nur für den, der Regler sucht.
- Reichere Folgen klingen beliebig oder falsch. Jede Erweiterung der Erzeugung wird gemessen und per Hörpaar abgenommen.
- Die Steuerung wird ein Zahlenpult. Die Zahl ist technisch; gesteuert wird über Bedienelemente mit Namen.

## Bauregeln (gelten für alle Phasen)

1. **Listen statt feste Plätze.** Die Folgen eines Songs sind eine Liste; ein Liedteil zeigt auf einen Eintrag. A und B sind keine Sonderfälle.
2. **Inhalte sind Daten.** Grundmuster, Aufteilungen, Schlüsse, Würzen, die Tabelle der Schritte und die Spielmuster stehen in `native/core/data/*.json`. Ein neuer Eintrag einer vorhandenen Art braucht keinen Code; er erscheint mit seiner `id`, bis eine Übersetzung dazukommt.
3. **Bausteine sind eine Kette.** Jeder Baustein nimmt eine Folge und gibt eine Folge zurück. Eine neue Art von Baustein ist ein Schritt mehr in der Kette, eine Liste mehr in den Daten und eine Stelle mehr am Ende der Zahl.
4. **Die Zahl wächst nur hinten.** Stellen und Gruppen werden angehängt, Listen nur am Ende erweitert. Eine fehlende Stelle zählt als 0; eine kürzere Zahl wird beim Lesen mit Nullen aufgefüllt. 0 heißt „aus“.
5. **Eine Stelle weiß, welcher Akkord in welchem Takt klingt.** Alle Instrumente und Anzeigen fragen `ChordIndex` (JSON) beziehungsweise `chordIndex` (Generator).

## Wege

**Erzeugung.** A: mehr Vorlagen eintippen (46 auf etwa 120). Kleinste Änderung, aber die Vielfalt wächst nur um das Getippte. B: Folgen aus Bausteinen. Mehr Code, dafür ein Vielfaches an Folgen, jede benennbar, jeder Griff zum Steuern ist ein Baustein. C: Akkord für Akkord nach den Zählungen der echten Tracks würfeln; verworfen, weil 35 Tracks zu wenig sind (Jazz und Metal je zwei) und es weder Muster mit Namen noch ein „einfach“ gäbe. **Gewählt: B** (Nutzer, 2026-12-06, über die Wahl der sprechenden Zahl).

**Zahl.** 1: sprechende Zahl nach dem Vorbild des FuzzBillion (elf Schalter, jede Ziffer ein Teil der Schaltung), jede Stelle ein Baustein. 2: die Variante bleibt Zufallsstart, dazu Würfel mit Zählern je Teil. **Gewählt: 1**, geschrieben mit Punkten, ohne feste Länge (Nutzer, 2026-12-06: „erstmal nur eine technische Zahl, die man teilen kann; die Punkte sind ok“).

## Gesamtbild

| Phase | Inhalt | Entwurf |
|---|---|---|
| 1 | Der Track erlaubt Akkorde außerhalb der Tonart; Folgen aus Bausteinen, Würfel nur für die Folge, Musterwahl, Regler einfach ↔ reich, die Zahl | dieser Text, Abschnitt „Phase 1“ |
| 2 | Spielweise: eigene Spielmuster je Stil | Skizze; eigenes Gespräch mit dem Nutzer nötig |
| 3 | Mehrere Teile je Song (A, B, C …) | Skizze; Oberfläche mit dem Nutzer klären |
| 4 | Editor: ersetzen, einfügen, verschieben, Markierungen mit Wirkung | Skizze; Oberfläche mit dem Nutzer klären |

Die Reihenfolge ist ein Vorschlag von Claude; der Nutzer hat ihr nicht widersprochen („wir gehen erstmal mit dem Plan und den Regeln ans Werk“).

## Phase 1 im Einzelnen

### Der Track erlaubt Akkorde außerhalb der Tonart

Heute meldet `trackErrors` für jeden Akkord außerhalb der Tonart `chordNotInKey` (für den zweiten Akkord eines geteilten Takts `badChange`; `native/core/src/track.cpp`, Zeile 427 bis 448). Daran hängen `state().errors` und die Meldung der Seite, das Speichern eines Profils (`cleanHarmonyCore` verwirft den Teil `harmony`), „Weitermachen“ (`loadLast` gibt ohne `harmony` nichts) und `applyParts`.

- **Neu:** Ein Akkord ist gültig, wenn sein Grundton ein Notenname ist und seine Akkordart im Register steht. `chordNotInKey` entfällt, mit seinem Text in beiden Sprachdateien; `badChange` prüft nur noch Lage und Form des zweiten Akkords. Der Vertrag in `docs/interface.md` (Zeile 65 und 380) folgt.
- **Farbe:** `colorChord` lässt einen Akkord unverändert, der nach der alten Regel nicht zur Tonart gehört (Grundton auf keiner Stufe, oder die Akkordart sitzt laut `chords[<art>].on` nicht auf der Grundart der Stufe). Heute färbt es etwa ein E-Dur in a-Dorisch zu `Emaj7` und ein `E7` in C-Dur zu `Emaj7`. Die Dur-Dominante in Moll gehört zur Tonart und wird gefärbt wie bisher.
- **Der Editor** bietet weiter nur Akkorde der Tonart an (`chordOptions`); fremde Akkorde kommen in Phase 1 über die Bausteine. Entfernen und Anhängen funktionieren mit ihnen wie mit jedem Akkord.
- **Profile:** `PROFILE_VERSION` bleibt 2. Eine ältere App verwirft den Teil `harmony` eines Profils mit fremdem Akkord, ohne zu sagen warum; das wird hingenommen, solange es nur diese eine App gibt.

### Die Bausteine

Eine Folge entsteht in dieser Reihenfolge. Alle Listen sind Daten in `music.json`.

1. **Grundmuster** (`progressions[<Skalenart>]`, vorhanden). Nummer = Platz in der Liste, ab 1. Die 46 heutigen bleiben an ihren Plätzen.
2. **Aufteilung** (`blocks.layouts`, neu): verteilt die Akkorde des Musters neu auf Takte. Ein Eintrag hat `id`, `steps` (für Muster mit genau so vielen Schritten, von denen keiner geteilt ist) und `bars`: je Takt eine Liste von Schritt-Indizes, zwei Indizes sind ein geteilter Takt.
3. **Schluss** (`blocks.endings`, neu): die Folge läuft zweimal, im zweiten Durchgang ist der letzte Takt geändert. `last` ist eine Liste mit einem Eintrag (der ganze Takt wird ersetzt, auch wenn er geteilt war) oder zwei (erste und zweite Takthälfte; `null` behält, was der Takt in dieser Hälfte hat). Ein Eintrag ist ein Akkord (siehe unten) oder `"hold"` (der Akkord, der im Takt davor zuletzt klingt). Gilt ein Schluss nur in manchen Skalenarten oder braucht er je Skalenart einen anderen Akkord, steht statt `last` ein `byMode: { "<Skalenart>": [...] }`; er gilt dann nur in den genannten.
4. **Akkordfarbe** (vorhanden, `colorProgression`). Akkorde außerhalb der Tonart bleiben, wie sie sind.
5. **Würze** (`blocks.spices`, neu), nach der Farbe, weil die Farbe sonst ihre Akkordart überschriebe. Drei Arten (`kind`), jede eine Funktion im Code:
   - `quality`: die Akkordart aller Akkorde auf einer Stufe ändern (`on`, `to`).
   - `approach`: vor einem Wechsel einen Akkord einschieben, dessen Grundton relativ zum **nächsten** Akkord steht (`semis` über dessen Grundton, `quality`). Gesucht wird der erste ungeteilte Takt, dessen Folgetakt mit einem anderen Akkord beginnt, der die Grundart `target` hat und nicht der Grundakkord ist; dieser Takt und jeder weitere mit demselben Wechsel wird geteilt, der neue Akkord kommt in die zweite Hälfte.
   - `follow`: jeden ungeteilten Takt mit dem Akkord `on` teilen und `add` in die zweite Hälfte setzen, wenn der nächste Takt mit dem Akkord `before` beginnt. Der letzte Takt gilt als gefolgt vom ersten (die Folge läuft im Kreis).

   Verglichen wird über Grundton und Grundart (`stepBase`), nicht über die Akkordart nach der Farbe. Eine Würze gilt in beiden Durchgängen.

Ein **Akkord** in `endings` und `spices` ist `{ "degree": n }` (Index in `allowedChords(key)`, wie in den Mustern) oder `{ "semis": n, "quality": q }` (Halbtöne über dem Grundton der Tonart, bei `approach` über dem des nächsten Akkords; geschrieben in der Schreibweise der Tonart, `spelledNames`). Die zweite Form reicht aus der Tonart hinaus.

Jeder Eintrag kann Gewichte je Stil tragen (`styles`, wie die Muster; `"*"` ist die Vorgabe, 0 schließt aus) und mit `modes` auf Skalenarten beschränkt sein.

**Regeln, die für jeden Baustein gelten:**
- Ein geteilter Takt mit zwei gleichen Akkorden wird ein ungeteilter.
- Ein Baustein, dessen Ergebnis der Folge davor gleicht, **passt nicht** und hat keine Wirkung (ein Schluss, der denselben Akkord einsetzt, verdoppelt die Folge also nicht).
- In einer Taktart ohne Takthälfte (3/4, 5/4, 6/8) passt kein Baustein, dessen Ergebnis einen geteilten Takt enthält. Enthält das Grundmuster selbst geteilte Takte, bleibt wie heute der erste Akkord.
- Ein Ergebnis über 32 Takte passt nicht.

**Startlisten** (Vorschlag von Claude, per Messung und Hörpaar zu prüfen; Beispiele für a-Moll mit Muster 7, i–bVI–bVII–i = Am F G Am, Farbe `triads`):

| Nr. | Aufteilung `id` | `bars` | Ergebnis |
|---|---|---|---|
| 1 | `wide` | `[[0],[0],[1],[1],[2],[2],[3],[3]]` | jeder Akkord zwei Takte |
| 2 | `fast` | `[[0,1],[2,3]]` | `Am F │ G Am` |
| 3 | `longStart` | `[[0],[0],[1],[2,3]]` | `Am │ Am │ F │ G Am` |
| 4 | `longEnd` | `[[0,1],[2],[3],[3]]` | `Am F │ G │ Am │ Am` |
| 5 | `home` | `[[0],[0],[0],[0],[1],[1],[2],[3]]` | vier Takte Grundakkord, dann die anderen |
| 6 | `pendulum` | `[[0],[1],[0],[1],[2],[3],[2],[3]]` | je zwei Akkorde pendeln |
| 7 | `pushPull` | `[[0,1],[2],[0,1],[3]]` | `Am F │ G │ Am F │ Am` |
| 8 | `lateChange` | `[[0],[0,1],[2],[2,3]]` | Akkorde zu 6 und 2 Schlägen |

Alle mit `steps: 4`.

| Nr. | Schluss `id` | Daten | Ergebnis (zweiter Durchgang, letzter Takt) |
|---|---|---|---|
| 1 | `turnV` | `byMode: { minor: [{degree:7}], major: [{degree:4}], lydian: [{degree:4}], dorian: [{semis:7, quality:"maj"}] }` | `E` statt `Am`; in a-Dorisch ein E-Dur außerhalb der Tonart |
| 2 | `halfV` | wie 1, je mit `null` davor: `[null, {degree:7}]` … | `Am E` |
| 3 | `halfFlatSeven` | `byMode: { minor: [null,{degree:6}], dorian: [null,{degree:6}], mixolydian: [null,{degree:6}] }` | `Am G` |
| 4 | `hold` | `last: ["hold"]` | der Akkord davor bleibt liegen: `G` |
| 5 | `home` | `last: [{degree:0}]` | der Grundakkord (passt nur, wenn die Folge nicht auf ihm endet) |

| Nr. | Würze `id` | Daten | Ergebnis |
|---|---|---|---|
| 1 | `susHome` | `kind: "quality"`, `on: {degree:0}`, `to: "sus2"` | `Asus2` statt `Am` |
| 2 | `majorSevenSix` | `kind: "quality"`, `on: {degree:5}`, `to: "maj7"`, `modes: [minor, phrygian]` | `Fmaj7` statt `F` (passt nicht, wenn die Farbe schon `maj7` gibt) |
| 3 | `secondaryDominant` | `kind: "approach"`, `semis: 7`, `quality: "dom7"`, `target: "min"` | C-Dur, C Am F G: `C E7 │ Am │ F │ G`. a-Moll, Am Am Dm E: `Am │ Am A7 │ Dm │ E`. Mit Muster 7 (Am F G Am) passt sie nicht: kein Wechsel zu einem Moll-Akkord außer dem Grundakkord. |
| 4 | `minorFour` | `kind: "follow"`, `on: {degree:3}`, `add: {semis:5, quality:"min"}`, `before: {degree:0}`, `modes: [major]` | C-Dur, C G Am F: `C │ G │ Am │ F Fm` (danach kommt wieder C). Mit C Am F G passt sie nicht: nach F kommt G. |

Gewichte je Stil zum Start: im Blues alle Schlüsse, die Aufteilungen mit 8 Takten und `susHome` 0 (seine Liedform hat 12-Takt-Teile, und er lebt von der Terz); `fast` für dreamy 0; alle Würzen für hardrock und poppunk 0 (dort spielen Powerchords); alles andere 1.

### Die Zahl

`code = [Grundmuster, Aufteilung, Schluss, Würze]`, geschrieben `7.3.1.2`. Grundmuster ab 1, die anderen ab 0. Als Text: 1 bis 4 Gruppen aus 1 bis 4 Ziffern, getrennt durch Punkte. Eine kürzere Zahl oder Liste wird mit Nullen auf die volle Länge aufgefüllt; gespeichert wird immer die volle Länge. Eine längere ist ungültig, ebenso eine Stelle außerhalb ihrer Liste. Die Zahl gilt zusammen mit Tonart und Skala; in jedem Stil bedeutet sie dasselbe.

Die Variante bleibt in Phase 1 der Zufallsstart für alles, was noch keine Stelle hat (Liedform, Spielmuster, Fills, Timing). Anzeige: `Folge 7.3.1.2 · Variante 4711`.

### Würfeln

`rollCode(key, beats, color, roll, style, richness)` ist rein rechnerisch (der Kern würfelt nicht selbst; die Zufallszahl `roll` kommt wie die Variante von der Seite):

- Grundmuster: der vorhandene gewichtete Wurf über die Muster der Skalenart, mit einem eigenen Zufallsstrom je Stil (`Rng(roll).fork("pattern:" + style)`). So gibt ein Stilwechsel eine wirklich andere Folge. `progressionFor` selbst bleibt unverändert, damit seine eingefrorenen Fälle halten.
- Je Baustein (Aufteilung, Schluss, Würze, in dieser Reihenfolge): Er greift, wenn `fork("on:<art>:<stil>").next() < richness · chance[<art>]`. Dann ein gewichteter Wurf (`fork("pick:<art>:<stil>")`) über die Einträge, die auf die Folge bis dahin passen. Passt keiner, bleibt die Stelle 0.
- **Gewürfelte Folgen sind höchstens 8 Takte lang** (`blocks.rollMaxBars`), außer das Grundmuster ist selbst länger: Ein Eintrag, der die Folge darüber hinaus verlängert, steht beim Würfeln nicht zur Wahl. Von Hand lässt er sich setzen.
- `blocks.chance` zum Start: Aufteilung 0,8, Schluss 0,7, Würze 0,5.
- `richness` 0 ergibt immer `[p, 0, 0, 0]`: das reine Grundmuster. Höhere Werte schalten Bausteine zu, ohne das Grundmuster zu ändern.

Warum 8 Takte: Liedteile sind meist 8 bis 16 Takte lang und beginnen die Folge jeweils von vorn. Eine Folge von 16 Takten käme in einem Teil von 8 Takten nie bei ihrem Schluss an. Die Liedform dafür umzubauen wäre ein eigener, großer Eingriff an vielen Stellen von `form_roll.cpp`; er gehört zu Phase 3.

### Die Sitzung (Zustand und Regeln)

Neu im Zustand: `progressions: [{ code, roll, chosen }]` (in Phase 1 genau ein Eintrag; `code` ist `null`, wenn die Takte aus einem alten Profil ohne Zahl kommen; `chosen` heißt, der Nutzer hat die Zahl selbst gesetzt) und `richness` (0 bis 1, Start 0,5). `track.bars` bleibt die eine Liste, die Instrumente und Anzeigen lesen.

„Unberührt“ heißt: `code` ist nicht `null`, und `track.bars` gleicht dem, was die Kette aus `code`, Tonart, Taktart und Akkordfarbe baut. Sonst ist die Folge von Hand bearbeitet.

| Anlass | Was mit der Folge geschieht |
|---|---|
| `start` | neu würfeln mit `roll` = Variante; `chosen = false` |
| `newVariant`, `stepVariant`, `enterVariant` | unberührt und nicht `chosen`: neu würfeln mit `roll` = neue Variante; selbst gewählt oder bearbeitet: bleibt (die Variante ist alles andere) |
| `surprise` | neue Variante: neu würfeln mit `roll` = Variante, auch eine gewählte oder bearbeitete Folge; Variante auf der Startseite festgelegt: es gelten die Zeilen für Stil, Grundton und Skala |
| neue Aktion `rollProgression { roll }` (1 bis 9999) | immer neu würfeln mit `roll`; Liedform und Variante bleiben |
| neue Aktion `setProgressionCode { code }` (Liste aus 1 bis 4 Zahlen) | aufgefüllt übernehmen, `chosen = true`, Takte neu bauen; ungültig, wenn eine Stelle außerhalb ihrer Liste liegt |
| neue Aktion `enterProgressionCode { text }` (Text bis 32 Zeichen, aus dem Textfeld) | lesbar und gültig: wie `setProgressionCode`; sonst nichts ändern außer `notice = "ui.codeInvalid"` und `refusals` + 1 (wie bei „Folge voll“) |
| neue Aktion `setRichness { value }` (0 bis 100) | `richness` setzen; unberührt und nicht `chosen`: neu würfeln mit dem gemerkten `roll` |
| Stilwechsel (auch über ein Werksprofil) | unberührt und nicht `chosen`: neu würfeln mit dem gemerkten `roll` im neuen Stil; unberührt und `chosen`: Takte mit der Farbe des Stils neu bauen; bearbeitet: umfärben wie heute |
| Grundton | mit Zahl: Takte in der neuen Tonart bauen (bearbeitete Takte gehen wie heute verloren); ohne Zahl: neu würfeln mit dem gemerkten `roll` |
| andere Skalenart (über `setScale` oder `surprise`) | immer neu würfeln mit dem gemerkten `roll` (die Musterlisten sind je Skalenart andere); gleiche Skalenart: nichts |
| Akkordfarbe, Taktart | unberührt: Takte neu bauen; bearbeitet: wie heute |
| `addChord`, `removeChord` | wie heute; die Folge gilt danach als bearbeitet |
| eigenes Profil laden, `resume` | Takte und Zahl kommen aus dem Gespeicherten; nichts wird abgeleitet |

Merker: Die neuen Aktionen (`rollProgression`, `setProgressionCode`, `enterProgressionCode`, `setRichness`) melden `restart` und `inPlace`, wenn sie neu würfeln oder neu bauen, auch wenn dieselben Takte herauskommen (PROTOKOLL Abschnitt 1: die Merker folgen dem Aufruf, nicht der Änderung). `setRichness` bei gewählter oder bearbeiteter Folge meldet nichts. Die vorhandenen Aktionen behalten ihre Merker (Grundton, Skala und Akkordfarbe starten wie bisher ab Takt 1).

`MAX_CHORDS` steigt von 12 auf 32. Was die Seite braucht, kommt aus `derived()`: die Zahl als Text, ob die Folge bearbeitet ist, und je Stelle die wählbaren Einträge mit Name und „passt“. Die Liste der Muster gibt es auch ohne Zahl, damit man nach einem alten Profil eines wählen kann.

**Speicher.**
- Der Teil `harmony` eines Profils trägt zusätzlich `progressions`. Ein Profil ohne das Feld lädt wie heute; seine Folge hat dann keine Zahl (`code: null`), bis gewürfelt oder ein Muster gewählt wird. `PROFILE_VERSION` bleibt 2.
- `richness` ist eine Einstellung des Würfels, kein Teil des Songs: Weder ein Profil noch die gemerkte Sitzung („Weitermachen“) trägt sie. Die Seite merkt sie sich wie die Sprache und schickt sie nach dem Start der App; `start` setzt sie im Kern auf 0,5 zurück, Profil laden und „Weitermachen“ lassen sie, wie sie ist.

### Die Oberfläche

Reihenfolge der Entscheidung: erst eine Skizze, die der Nutzer abnimmt (Tor G1), dann der Bau. Vorschlag für die Skizze:

- Modul Harmonie im Rack, bei „Akkordfolge“: ein Würfel („andere Folge“), eine Auswahl „Muster“ mit den Namen aus den Daten, drei kleine Auswahlen (Aufteilung, Schluss, Würze; Eintrag 0 heißt „schlicht“; was nicht passt, ist ausgegraut), ein Knopf „einfach ↔ reich“ (wirkt beim Loslassen, nicht während des Drehens), die Zahl als Textfeld (zeigt `7.3.1.2`, nimmt eine eingefügte Zahl an; bei bearbeiteter Folge „bearbeitet“).
- Startseite: ein Chip „andere Folge“ neben „andere Variante“; die Zeile „Variante · Akkorde“ zeigt die Zahl mit.

Regeln aus früheren Rückmeldungen des Nutzers: vorhandene Bausteine verwenden (Chips, `createLcdSelect`, die Knöpfe aus `knob.js`, Popover); nichts waagerecht scrollen lassen, senkrecht ist in Ordnung; nichts verkleinern, was Sicht nimmt; Texte in `i18n/de.js` und `en.js`.

### Prüfung

- **Zählung** (neues Werkzeug `native/tools/progression-stats.mjs`): je Stil 500 Folgen in a-Moll und A-Dur, vorher und nachher. Eine Folge zählt nach ihrer **Gestalt**: Grundtöne und Dauern, ohne Akkordart (die Farbe wechselt heute schon mit der Variante und soll die Zählung nicht aufblähen). Gezählt werden verschiedene Gestalten, Anteil der häufigsten, Längen in Takten, Anteil geteilter Takte, Anteil der Akkorde außerhalb der Tonart (nach der Regel von `chordNotInKey`). Zielwerte von Claude: bei `richness` 0,5 je Stil außer Blues mindestens 40 verschiedene Gestalten (heute höchstens 12) und die häufigste höchstens 25 %; bei 0 nur reine Grundmuster; Blues behält mindestens 50 % 12-Takt-Formen; bei `richness` 0 kein Akkord außerhalb der Tonart, sonst wird ihr Anteil berichtet (die echten Tracks haben wenige).
- **Akkorde außerhalb der Tonart durch Band und Anzeigen:** für jeden Stil und jede Taktart baut der Generator den Song, der Bass spielt den Grundton des fremden Akkords, Anzeige, Akkordrad und Griffbrett zeichnen, ein Profil mit einem solchen Akkord lässt sich speichern, laden und per „Weitermachen“ fortsetzen, Stil- und Farbwechsel lassen ihn stehen.
- **Realismus-Messung** (`C:\dev\samples-raw\study-generator\realism`, `sh run.sh <bin> <ziel>`): Gesamtabstand nicht schlechter als vorher plus 0,05 (unter 0,1 ist Rauschen); die Zeile „Akkorde höchstens halber Takt“ je Stilgruppe nicht schlechter.
- **Tests:** `native\build.ps1 -NoApp`, `npm test`, `npm run test:app` grün. Geänderte eingefrorene Werte werden mit `--accept` angenommen und im Commit benannt.
- **Hörpaare** für den Nutzer: je Stil dieselbe Variante bei `richness` 0, 50 und 100, **ohne Liedform** (Vorlage „aus“, 32 Takte), damit jede Folge ganz zu hören ist. Sein Urteil entscheidet über Startlisten und Vorgabewert.

## Phasen 2 bis 4 (Skizzen, kein fertiger Entwurf)

**Phase 2, Spielweise.** Fest: Jeder Stil bekommt einen eigenen Mustersatz (Daten in `grooves.json`), der Stil nennt ihn, die Zahl bekommt eine Gruppe `Band`. Offen und mit dem Nutzer zu klären: welche Stile zuerst, ob er Spielmuster selbst wählen will oder nur der Stil, wie viel Abwechslung innerhalb eines Songs. Grundlage: `C:\dev\samples-raw\study-generator\rhythm.txt` und `real-rhythm.json`, die Liste „Nächste Schritte“ in `native/UEBERGABE.md` (Abschnitt „Generator: echter klingen“). Warnung: eigene Bassmuster für Rock und Metal wurden am 2026-12-04 versucht und zurückgenommen, weil sich die Messung nicht bewegte und drei Engine-Prüfungen brachen.

**Phase 3, mehrere Teile.** Fest: `progressions` bekommt weitere Einträge; `track.bars` hält die Takte aller Folgen hintereinander; ein Liedteil trägt `progression: <Index>` (fehlt es: 0); `ChordIndex` und `chordIndex` rechnen mit Anfang und Länge der Folge des Teils; die Zahl bekommt je Folge eine Gruppe. Hierher gehört auch die Frage, wie Liedteile und Folgenlänge zusammenpassen (ein Schluss am Ende jedes Teils statt nach jedem zweiten Durchgang; längere Folgen). Offen: wie Editor, Akkordrad und Anzeige mehrere Folgen zeigen; welche Teilarten welche Folge bekommen; wie der Würfel B passend zu A wählt.

**Phase 4, Editor.** Fest: Aktionen zum Ersetzen, Einfügen und Verschieben; der Editor bietet auch Akkorde außerhalb der Tonart an (der Track erlaubt sie seit Phase 1); eine Tabelle der Schritte in den Daten (von Stufe zu Stufe: wie häufig je Stil, gezählt aus den echten Tracks; welche Wirkung, geschrieben von Claude, vom Nutzer nach Gehör geprüft), die auch die Erzeugung speisen kann; bewertet wird der Schritt vom letzten Akkord und der Weg zurück zum ersten. Offen: das Aussehen der Markierungen, die Wörter für die Wirkung.

## Bekannte Grenzen

- Die Melodie (`lead`) und `chordTimeline` folgen in einem geteilten Takt nur dem ersten Akkord (Stand 2026-12-04). Phase 1 erzeugt mehr geteilte Takte.
- Eine Folge, die länger ist als ein Liedteil, wird dort abgeschnitten. Das gilt heute schon (12-Takt-Blues außerhalb der Blues-Form, 4 Takte in einem Teil von 10). Gewürfelt wird deshalb höchstens auf 8 Takte; wer von Hand 16 setzt, hört den Schluss nur in Teilen ab 16 Takten.
- Akkordwechsel nur auf Eins und Takthälfte.
- Würzen ändern die Akkordart nach der Farbe und bleiben selbst ungefärbt; ein Akkord außerhalb der Tonart bleibt bei jedem Farbwechsel, wie er ist (ein `Fm` neben `Fmaj7`, ein `E` in a-Dorisch auch bei der Farbe „Septakkorde“).
- Das Griffbrett zeigt die Töne der Skala; Töne eines fremden Akkords außerhalb der Skala zeigt es womöglich nicht. Das wird in Phase 1 geprüft und, wenn es so ist, gemeldet, nicht umgebaut.
- Der Editor bietet fremde Akkorde erst in Phase 4 an.
- Eine ältere App liest ein Profil mit fremdem Akkord nicht (`PROFILE_VERSION` bleibt 2).
- Musternamen kommen aus den Daten und sind nicht übersetzt („minor blues, turnaround“).
- Die Startlisten sind Urteile von Claude, keine Messwerte.

## Entscheidungen von Claude (zu prüfen)

- Die vier Bausteine, ihre Datenform und die Startlisten.
- Wie der Track geöffnet wird: `chordNotInKey` entfällt ganz, die Farbe lässt fremde Akkorde stehen, der Editor bleibt bis Phase 4 bei der Tonart, `PROFILE_VERSION` bleibt 2.
- Die Dur-Dominante als Schluss gibt es außerhalb der Tonart nur in Dorisch (nicht in Phrygisch und Mixolydisch, wo sie den Charakter der Skala nimmt).
- `richness` startet bei 0,5; `chance` 0,8 / 0,7 / 0,5; gewürfelt höchstens 8 Takte.
- Ein Stilwechsel würfelt eine unberührte, nicht selbst gewählte Folge neu.
- Eine selbst gewählte oder bearbeitete Folge übersteht „andere Variante“ (heute geht sie verloren), aber nicht „Überrasch mich“ und nicht den Wechsel der Skalenart.
- `richness` ist eine Einstellung der App, kein Teil des Songs.
- `MAX_CHORDS` 32.
- Bausteine mit geteilten Takten fallen in 3/4, 5/4 und 6/8 weg.
- Reihenfolge der Phasen.

## Durchsicht (2026-12-06)

Ein frischer Reviewer (Subagent, Opus, nur lesend) hat die erste Fassung gegen den Code geprüft. Daraus geändert: Ein Track mit fremdem Akkord ist heute ungültig; der Reviewer empfahl, das vor allem anderen zu entscheiden, und der Nutzer hat entschieden, den Track gleich in Phase 1 zu öffnen; der Umbau der Liedform entfällt zugunsten der Grenze von 8 Takten beim Würfeln; Taktart und Farbe gehen in das Würfeln ein; die Regeln für gleiche Akkorde in einem geteilten Takt und für Bausteine ohne Wirkung; `enterProgressionCode` mit Meldung, weil eine ungültige Aktion sonst nichts meldet; die Zahl wird aufgefüllt statt in fester Länge verlangt; weitere Zeilen in der Tabelle der Sitzung (`surprise`, Werksprofil, Folge ohne Zahl); Gewichte für Blues und Powerchord-Stile. Nachgerechnet und richtig waren die Musternummern und die erwarteten Akkorde der Beispiele.
