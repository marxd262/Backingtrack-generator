# Entwurf: mehrere Folgen je Song, und ein Würfel, der Gesetztes stehen lässt

Stand 2026-12-08, zweite Fassung: nach dem Gegenlesen durch einen frischen Prüfer (Abschnitt „Gegenlesen“ am Ende). **Vom Nutzer freigegeben am 2026-12-08** („passt, schreib den plan“), samt der Empfehlung zu „Überraschung“. Der Umsetzungsplan steht in [2026-12-08-mehrere-folgen.md](../plans/2026-12-08-mehrere-folgen.md). Ergebnis des Entwurfsgesprächs vom 2026-12-07/08 (Phase 3 des Plans [2026-12-06-folgen-bausteine.md](../plans/2026-12-06-folgen-bausteine.md)). Nichts davon ist gebaut. Zweig `feat/progression-parts` ab `develop` `a2e1757`.

Die Darstellung hat der Nutzer an einer Skizze zum Anklicken abgenommen: `.superpowers/sketch-parts/index.html` (nicht in Git; Start mit `open.cmd` daneben; sie benutzt das echte `native/app/ui/app.css`). Wo Skizze und dieser Text sich widersprechen, gilt der Text.

Wörter: **Folge** = Akkordfolge (im Code `bars`, `progression`); ein Song hat künftig eine bis drei, sie heißen A, B, C. **Liedteil** = ein Abschnitt der Liedform (`track.form.sections[i]`: Intro, Strophe, Aufbau, Refrain, Break, Bridge, Outro). **Stelle** = eine der vier Stellen der Zahl einer Folge (Muster, Aufteilung, Schluss, Würze). **Halten** = ein Feld ist vom Würfel ausgenommen; das Gegenteil ist **frei**. **Zahl** = der Text zum Teilen (heute `7.3.1.2`). **Variante** = `track.seed`. **Skalenart** = `key.mode` (minor, major, dorian, phrygian, lydian, mixolydian); mehrere Skalen können dieselbe Skalenart haben (`scaleModes` in `music.json`). **Wurf** = die Zufallszahl, aus der eine Folge gezogen ist (`roll` am Eintrag).

## Warum

Der Nutzer will, dass sich Tracks hörbar unterscheiden, und nannte dafür von Anfang an mehrere Folgen je Song „wie die A-/B-Teile bei Elevated Jam Tracks“ (2026-12-05). Heute spielt jeder Liedteil dieselbe Folge; Strophe und Refrain unterscheiden sich nur in Lautstärke, Dichte, Anschlag und Übergang.

Im Gespräch kam ein zweiter Wunsch dazu: Der Würfel der Folge kennt heute nur alles oder nichts. Der Nutzer will, dass er nur noch ändert, was man nicht selbst gesetzt hat, und dass man das an den Feldern sieht.

## Vom Nutzer entschieden

1. 2026-12-07: Phase 2 (Spielweise je Stil) ist zurückgestellt; weiter mit Phase 3.
2. 2026-12-08, zum Abschneiden einer Folge am Ende eines Liedteils: „ich glaube abschneiden ist ok“. Die Liedform wird also nicht umgebaut, damit Teil- und Folgenlänge zusammenpassen.
3. 2026-12-08: Der Nutzer stellt die Anzahl der Folgen ein. Die Vorgabe darf mehrere sein; stellt er eine ein, liefert der Würfel nur noch eine.
4. 2026-12-08: Der Würfel ändert nur, was der Nutzer nicht von Hand angepasst hat. Ein weiterer Knopf gibt die Felder wieder frei. An den Feldern ist kenntlich, welche von Hand gesetzt und damit gehalten sind.
5. 2026-12-08: „würfel je reiter, marke zusätzlich klickbar“: Der Würfel im Baustein würfelt nur die Folge, die gewählt ist; ein Klick auf die Marke hält ein Feld auch ohne Änderung oder gibt es frei.
6. 2026-12-08, zur ersten Skizze: Die Folgen stehen untereinander (A, B, C) statt hinter Reitern. Die Auswahl der Akkordfarbe soll dasselbe Bedienelement sein wie die anderen Auswahlen.
7. 2026-12-08, zur zweiten Skizze: „passt, schreib den entwurf“.
8. 2026-12-07: Die zweite Trennebene der Zahl ist „-“ (seine Tendenz), also `7.3.1.2-4.0.2.0`.
9. 2026-12-08: Dieser Entwurf ist freigegeben. Damit gilt für „Überraschung“ die Empfehlung: Sie heißt neuer Song, würfelt alle Folgen neu und löst die Schlösser des Bausteins (Abschnitt „Entschieden: Überraschung“).

Alles andere in diesem Entwurf habe ich festgelegt. Die Liste steht unter „Meine Setzungen“.

## Wie es heute ist (gelesen am 2026-12-08, `develop` `a2e1757`)

- **Jeder Liedteil beginnt die eine Folge von vorn** und schneidet sie an seinem Ende ab: `chordIndex` in `native/core/src/generator.cpp` und `ChordIndex` in `native/core/src/harmony.cpp` rechnen `(Takt − Anfang des Teils) % Länge der Folge`. Ohne Liedform läuft die Folge über den ganzen Song. Nur diese zwei Stellen ordnen einem Takt seinen Akkord zu; alle anderen (`chordTimeline`, `progressionRoles`, `lanes.cpp`, `position()`, `barTimeline`) fragen sie.
- **Der Schluss ist in die Takte eingebaut:** `chainOf` baut Durchgang 1 und danach Durchgang 2 mit geändertem Ende. Eine Folge mit Schluss ist doppelt so lang.
- **Die Liedform weiß nichts von der Folge.** `form_roll.cpp` liest sie nicht. Ein Liedteil darf nur die Felder aus `SECTION_KEYS` (`track.cpp`) tragen; `normalizeForm` wirft jedes andere Feld weg. `form_edit.cpp` hat mit `EDITABLE` eine zweite Liste derselben Felder, der Generator eine dritte Fassung in seiner Struktur `Part`.
- **Die Sitzung kennt genau eine Folge:** `state.progressions` ist eine Liste mit einem Eintrag `{ code, roll, chosen }`; `progressionOf` liest Eintrag 0, `rollBars` ersetzt die ganze Liste. `chosen` heißt: Der Nutzer hat die Zahl gesetzt, Variante, Stil und der Schalter „Würfel“ lassen die Folge dann stehen. Eine von Hand geänderte Folge (`!untouched`) bleibt ebenso stehen. Der Würfel der Folge (`rollProgression`) würfelt dagegen immer alle vier Stellen neu und überschreibt auch Gewähltes und von Hand Geändertes.
- **Zwei Vorbilder für „halten“ gibt es schon:** Liedteile lassen sich sperren (`toggleLock`, beim Würfeln der Form bleiben sie stehen), und die Akkordfarbe folgt der Variante nur, solange `state.chordColorFromStyle` wahr ist. Jeder Stilwechsel setzt diesen Merker aber wieder auf wahr (`applyStyle`), auch der von „Überraschung“.
- **Tonart und Folge:** Ein neuer Grundton baut die Takte aus der Zahl neu; von Hand geänderte Takte gehen dabei verloren, und eine Folge ohne Zahl wird neu gewürfelt (`chooseRoot`). Eine andere Skalenart würfelt die Folge mit ihrem gemerkten Wurf neu, auch eine gewählte oder von Hand geänderte (`chooseScale`); eine andere Skala derselben Skalenart ändert nichts.
- **Stilwechsel und der Schalter „Würfel“** würfeln mit dem gemerkten Wurf (`rollBarsAgain`): Von „einfach“ nach „reich“ und zurück kommt dieselbe Folge wieder. Der Würfel der Folge und die Variante ziehen einen neuen Wurf.
- **Reihenfolge beim Würfeln:** erst die Folge, dann die Liedform (`startState`, `setVariant`, `surprise`).
- **Weitere Stellen, die die Folge zeigen:** das Bild des Video-Exports (`ExportFrame.cpp` zeichnet `position().progression` als eine Reihe), die Akkordzeile der Startseite (`app.js`) und dort der Knopf „andere Folge“ (`new-progression`, sendet `rollProgression`).
- **Die Seite** zeigt die Folge an vier Stellen: Baustein „Folge“ im Rack (`progression-code.js`, `progression-editor.js`, Akkordfarbe als sechs LED-Tasten), das Display „Folge“ über dem Rack (`now-display.js`), die Zahl in der Kopfleiste und auf der Startseite. Alle lesen `position().progression` (jeder Eintrag von `track.bars`) und `state.progressions[0]`.
- **Profile** nehmen im Teil „harmony“ genau einen Eintrag in `progressions` an, sonst gilt der Teil als fehlerhaft (`profiles.cpp`). `profiles.json` trägt `STORED_VERSION` 3.
- **Die Zahl** hat eine Trennebene: Punkte zwischen höchstens vier Stellen, das Textfeld fasst 32 Zeichen.
- **Jede Formvorlage hat Strophen, fast jede gewürfelte Form einen Refrain.** Sicher ist der Refrain nicht: „Blues“ würfelt ihn nicht immer, das Anpassen an die Zielgröße kann Teile streichen, und der Nutzer kann Teilarten ändern. Eine Bridge kommt nur in „Pop“ (Wahrscheinlichkeit 0,35) und „Rock“ (0,3) vor.

## Ziele

1. Ein Song kann bis zu drei Folgen haben; jeder Liedteil spielt eine davon.
2. Ohne Zutun unterscheiden sich Tracks stärker: Der Würfel liefert in der Stellung „mittel“ meistens zwei Folgen.
3. Der Nutzer bestimmt die Anzahl. Eine Folge bleibt der schlichte Einstieg.
4. Jeder Würfel lässt stehen, was gehalten ist. Was gehalten ist, sieht man am Feld, und man kann es am Feld ändern.
5. Der Baustein „Folge“ zeigt alle Folgen des Songs auf einmal.
6. Die Zahl beschreibt alle Folgen und lässt sich weiter teilen.
7. Ein Track ohne die neuen Felder spielt bitgleich wie vorher.

## Nicht-Ziele

- Kein Umbau der Liedform, damit Teile und Folgen gleich lang werden (Entscheidung 2).
- Keine eigene Tonart, Akkordfarbe oder Taktart je Folge.
- Keine neuen Arten von Bausteinen, keine neuen Einträge in Muster, Aufteilung, Schluss oder Würze.
- Kein neuer Editor: Ersetzen, Einfügen, Verschieben und Markierungen sind Phase 4.
- „Halten“ nur im Baustein „Folge“. Das Bedienelement wird so gebaut, dass andere Bausteine es später übernehmen können; übernommen wird jetzt nichts.
- Das Wort „Sperren“ bei den Liedteilen bleibt, wie es ist.
- Die Seite für eigene Tracks bleibt unberührt.

## Anti-Ziele (wäre ein Fehlschlag, auch wenn es technisch läuft)

- Die Vorgabe klingt weiter wie heute, und eine zweite Folge bekommt nur, wer sie einschaltet.
- B klingt neben A beliebig oder falsch. Darüber entscheidet das Ohr des Nutzers an Hörpaaren.
- Der Nutzer würfelt, nichts ändert sich, und er sieht nicht, warum.
- Ein Würfel überschreibt etwas, das der Nutzer gesetzt hat.

## Wege

**Wo die Folgen im Track liegen.**
A: `track.bars` hält die Takte aller Folgen hintereinander, eine neue Liste sagt je Folge Anfang und Länge, ein Liedteil trägt den Index seiner Folge. Jeder, der einen Takt liest, liest weiter aus einer Liste; ein Track ohne die neuen Felder ist unverändert gültig.
B: Jeder Liedteil trägt eine Kopie seiner Takte. Das Nachschlagen wäre am einfachsten, aber eine Änderung an A müsste in jeden Teil kopiert werden, und die Folge verlöre ihre Zahl und ihre Schlösser.
C: Eine Liste von Listen neben `track.bars`, das A bleibt. Dann gäbe es für A zwei Quellen.
**Gewählt: A.** So steht es seit 2026-12-06 im Entwurf der Phase 1 (Bauregel „Listen statt feste Plätze“), den der Nutzer freigegeben hat.

**Wie der Würfel weiß, was er lassen soll.**
A: ein Merker je Feld im Zustand der Sitzung. Er lässt sich speichern, anzeigen und von Hand umschalten.
B: aus dem Zustand ableiten, was von Hand gesetzt ist (alles, was nicht dem gemerkten Wurf entspricht). Ohne Merker, aber ein gewürfelter Wert ließe sich nicht festhalten, und eine Wahl, die zufällig dem Wurf gleicht, wäre nicht gehalten.
C: statt Schlössern ein Würfel je Feld. Mehr Knöpfe, und nichts bliebe über „andere Variante“ hinweg stehen.
**Gewählt: A** (Entscheidungen 4 und 5 verlangen es).

**Wie die Seite mehrere Folgen zeigt.** Reiter (erste Skizze) gegen alle Folgen untereinander (zweite Skizze). **Gewählt: untereinander** (Entscheidung 6).

## Der Entwurf

### 1. Der Track

- `track.bars` hält die Takte aller Folgen hintereinander: erst A, dann B, dann C.
- Neu `track.progressions`: eine Liste `{ start, length }` je Folge, in Einträgen von `track.bars`, lückenlos ab 0, zusammen so lang wie `track.bars`, ein bis drei Einträge, jede Folge 1 bis 32 Takte lang. Fehlt die Liste, gibt es eine Folge über alle Takte. Eine Liste, die diese Regeln bricht, macht den Track ungültig (`validateTrackValue`).
- Neu am Liedteil: `progression`, eine ganze Zahl ab 0. Fehlt das Feld, gilt 0. Ein Index, den es nicht gibt, spielt Folge 0 (so bleibt eine Form gültig, wenn die Anzahl sinkt oder ein Profil nur die Form bringt). Das Feld kommt in `SECTION_KEYS`, in `EDITABLE` und in die Struktur `Part` des Generators.
- `ChordIndex` und `chordIndex`: mit Liedform `start + (Takt − Anfang des Teils) % length` der Folge des Teils; ohne Liedform läuft Folge 0 über den Song, die anderen klingen nicht.
- Die Grenze von 32 Takten (`MAX_CHORDS`) gilt je Folge.
- Der Erbauer sucht im Generator und in der Artikulation nach Stellen, die die Zahl der Takte als Länge einer Folge benutzen (Phrasen, Fills, Melodie), und stellt sie auf die Länge der Folge des Teils um.

### 2. Der Zustand der Sitzung

```
state.progressions = [ { code, roll, held: { pattern, layout, ending, spice, chords } }, … ]   // 1 bis 3 Einträge
state.held = { count }                                                                         // die Anzahl
state.chordColorFromStyle                                                                      // falsch = Akkordfarbe gehalten
```

- Die Akkordfarbe ist gehalten, solange `chordColorFromStyle` falsch ist. Neu: Ein Stilwechsel lässt eine gehaltene Akkordfarbe stehen (heute gibt er sie frei); `applyStyle` setzt den Merker nicht mehr.

- `chosen` entfällt. Ein alter Eintrag mit `chosen: true` wird beim Lesen zu einem Eintrag, dessen vier Stellen gehalten sind; ein alter Eintrag, dessen Takte von Hand geändert sind, bekommt `held.chords`.
- **Eine Stelle halten** (`pattern`, `layout`, `ending`, `spice`): Der Würfel lässt die Nummer dieser Stelle stehen.
- **Die Akkorde halten** (`chords`): Der Würfel lässt die ganze Folge stehen, Zahl und Takte. `addChord` und `removeChord` setzen den Merker. Ist die Folge von Hand geändert, bleiben ihre Bausteine gesperrt wie heute; nur das Muster lässt sich wählen. Das baut sie neu aus den Bausteinen, löst das Schloss der Akkorde und hält das Muster.
- **Freigeben ändert nichts an dem, was klingt.** Eine freigegebene, von Hand geänderte Folge bleibt, wie sie ist, bis ein Würfel sie ersetzt.
- „Unberührt“ und „von Hand geändert“ gelten je Folge: Die Takte ihres Abschnitts sind die, die ihre Zahl baut, oder nicht.

**Was ein Feld von selbst hält:**

| Der Nutzer … | gehalten wird |
|---|---|
| wählt einen Eintrag in Muster, Aufteilung, Schluss oder Würze | diese Stelle dieser Folge |
| tippt oder fügt eine Zahl ein | alle Stellen aller Folgen und die Anzahl |
| wählt eine Akkordfarbe | die Akkordfarbe (wie heute) |
| stellt die Anzahl ein | die Anzahl |
| fügt einen Akkord an oder entfernt einen | die Akkorde dieser Folge |
| klickt ein Schloss | genau dieses Feld, an oder aus |

**Was welcher Würfel würfelt** (immer nur freie Felder):

| Auslöser | Umfang | Wurf |
|---|---|---|
| Würfel im Baustein | die freien Stellen der gewählten Folge | neu, für diese Folge |
| Würfel neben der Zahl in der Kopfleiste; Knopf „andere Folge“ der Startseite | die freien Stellen aller Folgen und die Anzahl | neu |
| Variante (Würfel, vor, zurück, Eingabe) | wie die Kopfleiste, dazu alles, was eine Variante heute würfelt | aus der Variante, wie heute |
| Stilwechsel, Schalter „Würfel“ (einfach, mittel, reich) | wie die Kopfleiste | der gemerkte je Folge, wie heute: hin und zurück ergibt dasselbe |
| „Überraschung“ auf der Startseite | Würfelt sie die Folgen neu (wie heute: bei neuer Variante oder anderer Skalenart), dann alle Stellen aller Folgen und die Anzahl, auch Gehaltenes, und sie löst alle Schlösser des Bausteins. Sonst bleiben die Schlösser stehen; wechselt sie dabei den Stil, gilt für die Folgen die Regel des Stilwechsels (die freien Stellen mit dem gemerkten Wurf), wie heute. | wie heute |
| Taktart | nichts; die Takte werden aus den Zahlen neu gebaut wie heute | |
| Grundton | nichts; die Takte werden aus den Zahlen neu gebaut. Neu: Von Hand geänderte Akkorde und Folgen ohne Zahl wandern mit (jeder Akkord um denselben Abstand wie der Grundton, die Akkordart bleibt), ihr Schloss bleibt. Heute gehen sie verloren. | |
| Skala | Nur wenn sich die Skalenart ändert (die Muster hängen an ihr): Jede Folge bekommt ein neues Muster aus ihrem gemerkten Wurf; das Schloss des Musters und das der Akkorde fallen, von Hand geänderte Akkorde gehen verloren wie heute, ein Hinweis sagt es. Die anderen Schlösser bleiben. Eine andere Skala derselben Skalenart ändert nichts. | der gemerkte |

Jede Folge merkt sich ihren Wurf. Der Wurf für die Anzahl und für eine neu hinzukommende Folge wird aus dem Wurf von A abgeleitet, damit dieselbe Lage dasselbe ergibt.

Findet der Würfel im Baustein oder der neben der Zahl nichts Freies, ändert er nichts und meldet es über den vorhandenen Hinweis der Sitzung (`notice`): „Alles gehalten. Der Würfel hat nichts zu ändern.“

**Die Anzahl, wenn sie frei ist:** Der Würfel zieht sie aus einer Tabelle in den Daten (`music.json`, bei `blocks`) nach der Stellung des Schalters „Würfel“. Startwerte: einfach immer 1; mittel 2 zu 75 %, sonst 1; reich 2 oder 3 zu je 50 %. Zwischen den Stellungen wird geradlinig gemischt. Die Tabelle darf je Stil abweichen (Feld `styles` wie bei den Bausteinen). Zwei Grenzen gelten nur für den Würfel, nicht für den Schalter „Folgen“:

- Er liefert nie mehr Folgen, als die Regel der Liedteile (Abschnitt 3) in der Form verwendet, wie sie gerade ist: mit Refrain und Bridge drei, mit Refrain zwei, ohne Refrain oder ohne Liedform eine. Dafür wird die Liedform künftig vor den Folgen gewürfelt (sie liest die Folge nicht, ihr Ergebnis bleibt gleich): erst die Form, dann die Anzahl, dann die Folgen, dann die Zuordnung.
- Er entfernt nie eine Folge, an der etwas gehalten ist. Der Schalter „Folgen“ entfernt sie.

Wird nur die Form neu gewürfelt oder geändert (Neu würfeln, Vorlage, Zielgröße, Struktur, ein Liedteil von Hand), bleiben Anzahl und Folgen, wie sie sind; nur die Zuordnung wird neu angewandt.

**Eine weitere Folge würfeln (B zu A, C zu A und B):** dieselbe Tonart, Akkordfarbe und Taktart. Das Muster kommt aus der Liste des Stils wie bei A; Muster, die eine frühere Folge schon hat, scheiden aus (außer es bliebe keines), und ein Muster mit demselben ersten Akkord wie A zählt nur zu einem Viertel (Wert `sameStart` in den Daten). Aufteilung, Schluss und Würze werden je Folge unabhängig nach dem Schalter „Würfel“ gezogen. Folge 0 wird gezogen wie heute: Derselbe Wurf ergibt dasselbe A.

**Eine gehaltene Stelle beim Würfeln:** Sie bleibt, auch wenn sie nach dem Wurf der freien Stellen nicht mehr greift. Die Seite zeigt sie dann durchgestrichen, wie heute schon einen gewählten Eintrag ohne Wirkung.

### 3. Welcher Liedteil welche Folge spielt

- Die Regel steht in den Daten (`music.json`, bei `form`): Refrain spielt B, Bridge spielt C, alles andere A. Gibt es die Folge nicht, spielt der Teil A.
- Die Regel wird angewandt, wenn die Form gewürfelt wird, wenn sich die Anzahl ändert (auch durch ein Profil, das nur die Harmonie bringt) und wenn ein Teil hinzukommt. Ein gesperrter Liedteil behält seine Folge, solange es sie gibt. Ein kopierter Teil nimmt sie mit. Ändert der Nutzer die Art eines Teils, bleibt dessen Folge.
- Im Inspektor des Liedteils kommt das Feld „Folge“ dazu (über `editPart`). Wie Länge und Anschlag übersteht eine Wahl von Hand das Neuwürfeln der Form nur an einem gesperrten Teil.
- Eine Folge, die kein Liedteil spielt (keine Bridge in der Form, keine Liedform), bleibt erhalten. Die Seite zeigt sie gedämpft mit einem Hinweis, warum sie nicht klingt.

### 4. Die Zahl

- Je Folge eine Gruppe wie heute, die Gruppen mit „-“ verbunden: `7.3.1.2-4.0.2.0-5.1.0.0`. Die Zahl der Gruppen ist die Anzahl der Folgen.
- Eine von Hand geänderte Folge hat keine Zahl; ihre Gruppe ist `*`. Ein Text mit `*` lässt sich nicht eingeben (abgelehnt mit Hinweis, wie heute ein ungültiger Text).
- Gelesen werden eine bis drei Gruppen; die Regeln je Gruppe bleiben. Das Textfeld fasst 64 Zeichen.
- Nicht in der Zahl: welcher Liedteil welche Folge spielt, die Akkordfarbe, die Schlösser.

### 5. Was die Sitzung der Seite sagt

Der Erbauer legt die Namen fest und schreibt sie in `native/PROTOKOLL.md`. Die Seite braucht:

- je Folge: ihre Gruppe der Zahl, ob sie von Hand geändert ist, ihre Schlösser, ob ein Liedteil sie spielt, und die Auswahlmöglichkeiten ihrer vier Stellen mit Begründung und Akkordnamen (was `derived().code.options` heute für die eine liefert);
- die ganze Zahl als Text, ob die Anzahl und die Akkordfarbe gehalten sind, und ob überhaupt etwas gehalten ist;
- je Folge ihre Takte mit Name, Stufe und Rolle (was `position().progression` heute für die eine liefert). „Als Nächstes“ liegt vor einem Teilwechsel auf dem ersten Takt der Folge des nächsten Teils;
- den Index der klingenden Folge und, wenn der nächste Akkord zu einer anderen Folge gehört, deren Index;
- am Liedteil (`derived().form.blocks`) den Index seiner Folge.

Neue Aktionen: Anzahl setzen, ein Schloss umschalten (Feld und, wo nötig, Folge), alles freigeben. `rollProgression`, `setProgressionCode`, `addChord` und `removeChord` bekommen den Index der Folge. Bei `setProgressionCode` werden die Stellen gehalten, die sich gegenüber der bisherigen Zahl ändern.

### 6. Die Seite

Das Aussehen zeigt die Skizze. Im Baustein „Folge“:

- **Links, was klingt:** die Folgen untereinander, je Folge eine Zeile mit acht Takten (Raster mit acht Spalten, Felder 44 px hoch, Schrift 13 px, lange Namen brechen um). Längere Folgen laufen in weitere Zeilen. Wird die Liste zu hoch, scrollt sie senkrecht in sich, nie waagerecht.
- **Vorn an jeder Zeile** der Buchstabe als Wähler (eine Gruppe von Wahltasten): Die gewählte Folge ist die, deren Bausteine rechts stehen und die der Würfel im Baustein würfelt. Der Buchstabe der klingenden Folge trägt eine Leuchte. Darunter das Schloss der Akkorde dieser Folge. Bei einer Folge entfällt der Buchstabe; der Baustein sieht dann aus wie heute, mit Schlössern.
- **„+“** ist ein Feld hinter dem letzten Akkord der gewählten Folge; das Fenster zum Anfügen hängt daran.
- **Unten links** die Akkordfarbe als LCD-Auswahl mit aufklappender Liste und Erklärung je Eintrag (`createLcdSelect` mit `describe`), daneben der Schalter „Folgen“ mit den Stellungen 1, 2, 3 (das Bedienelement des Schalters „Würfel“).
- **Rechts, woraus die gewählte Folge gebaut ist:** Muster mit dem Würfel (er trägt den Buchstaben der gewählten Folge), Aufteilung und Schluss, Würze mit dem Schalter „Würfel“, die Zahl mit dem Knopf „Freigeben“. „Freigeben“ löst alle Schlösser des Bausteins und ist gesperrt, wenn nichts gehalten ist.
- **Das Schloss** sitzt hinter dem Namen jedes Felds, das der Würfel ändern kann: Muster, Aufteilung, Schluss, Würze, Akkordfarbe, Folgen, und je Folge an ihren Akkorden. Frei: offener Bügel, blass. Gehalten: dunkle Taste mit geschlossenem Bügel. Es ist eine Taste mit zwei Zuständen und dem Namen „<Feld> halten“; ihr Hinweis sagt, was der Zustand bedeutet und was ein Klick tut. Es wird ein eigener kleiner Baustein der Seite, den andere Bausteine später benutzen können.
- **Welche Folge gewählt ist,** merkt sich die Seite selbst (kein Zustand der Sitzung); sinkt die Anzahl darunter, ist A gewählt.

Außerhalb des Bausteins:

- **Display „Folge“:** oben links der Buchstabe der klingenden Folge; gehört der nächste Akkord zu einer anderen Folge, steht oben rechts deren Buchstabe in der Farbe des nächsten Akkords. Die Takte darunter sind die der klingenden Folge. Bei einer Folge stehen keine Buchstaben.
- **Liedform:** Jeder Liedteil trägt oben links den Buchstaben seiner Folge (nur bei mehr als einer Folge). Im Inspektor das Feld „Folge“ als LCD-Auswahl.
- **Startseite:** Die Akkordzeile zeigt alle Folgen, bei mehr als einer mit ihrem Buchstaben davor.
- **Bild des Video-Exports:** die Takte der klingenden Folge wie im Display, mit denselben Buchstaben.
- **Kopfleiste und Startseite** zeigen die ganze Zahl. Passt sie nicht in die Kopfleiste, wird sie am Ende mit „…“ gekürzt und steht ganz im Hinweis; die Kopfleiste bleibt einzeilig (der vorhandene Test über 1280 bis 1600 px, beide Sprachen, wird um eine Zahl mit drei Gruppen erweitert).
- **Wörter:** „halten“, „frei“, „Freigeben“, „Folgen“ (Anzahl), „Folge“ (Feld am Liedteil). Alle neuen Namen bekommen einen Hinweistext (`hints.js`), deutsch und englisch.
- Trefferflächen mindestens 24 px, sichtbarer Tastaturfokus, kein Zustand nur über Farbe.

### 7. Speichern

- Profile: Der Teil „harmony“ nimmt eine bis drei Folgen mit ihren Schlössern an, dazu das Schloss der Anzahl. `STORED_VERSION` steigt auf 4, damit ältere Stände der App den Baum sichern, statt den Teil als fehlerhaft zu verwerfen (dieselbe Entscheidung wie bei Version 3).
- Der Teil „form“ behält `progression` an den Liedteilen.
- „Weitermachen“ speichert dasselbe.
- Ein altes Profil mit einer Folge lädt wie heute.

## Meine Setzungen (nicht vom Nutzer entschieden)

1. Wörter „halten“, „frei“, „Freigeben“ statt „sperren“, weil ein gehaltenes Feld für den Nutzer änderbar bleibt.
2. Höchstens drei Folgen; die Anzahl ist ein Schalter mit drei Stellungen.
3. Refrain spielt B, Bridge spielt C, alles andere A; je Teil im Inspektor änderbar.
4. Der Würfel liefert nie mehr Folgen, als die Form spielen kann. C kommt deshalb von selbst selten (nur mit Bridge); von Hand lässt sich C jedem Teil geben. Die Form wird dafür vor den Folgen gewürfelt.
5. Der Würfel entfernt keine Folge, an der etwas gehalten ist; der Schalter „Folgen“ schon.
6. Startwerte der Tabelle der Anzahl und der Wert für „derselbe erste Akkord“; darüber entscheiden die Hörpaare.
7. Der Würfel neben der Zahl in der Kopfleiste und der Knopf „andere Folge“ der Startseite würfeln alle Folgen und die Anzahl, der im Baustein nur die gewählte Folge.
8. Auch der Stilwechsel und der Schalter „Würfel“ lassen Gehaltenes stehen. Das gilt neu auch für die Akkordfarbe: Heute gibt jeder Stilwechsel sie wieder frei.
9. Eine eingegebene Zahl hält alle ihre Stellen und die Anzahl.
10. Bei einem Wechsel der Skalenart fallen das Schloss des Musters und das der Akkorde, und von Hand geänderte Akkorde gehen verloren wie heute.
11. „Freigeben“ löst alles im Baustein auf einmal und ändert nichts an dem, was klingt.
12. Ohne Liedform, oder wenn kein Teil sie spielt, bleibt eine Folge erhalten und steht gedämpft mit Hinweis da.
13. Eine von Hand geänderte Folge steht in der Zahl als `*`.
14. Die Zahl in der Kopfleiste wird gekürzt, wenn sie nicht passt.
15. Die Takt-Felder im Baustein sind kleiner als die heutigen Chips (acht je Zeile).
16. Welche Folge gewählt ist, weiß nur die Seite.
17. `profiles.json` bekommt Version 4.
18. Ein Würfel, der nichts Freies findet, meldet das.
19. Bei einem neuen Grundton wandern von Hand geänderte Akkorde mit, statt wie heute verloren zu gehen. Das ist zusätzliche Arbeit (Umrechnen der Akkorde samt Prüfungen) und lässt sich streichen; dann bliebe es wie heute, mit Hinweis und fallendem Schloss.
20. Wird nur die Form neu gewürfelt, bleiben Anzahl und Folgen stehen.
21. Stilwechsel und der Schalter „Würfel“ ziehen weiter mit dem gemerkten Wurf, damit hin und zurück dasselbe ergibt.
22. Das Bild des Video-Exports und die Akkordzeile der Startseite zeigen die Folgen wie das Display und der Baustein.

## Entschieden: Überraschung

**Was tut „Überraschung“ auf der Startseite mit gehaltenen Feldern der Folge?** Heute würfelt sie mit einer neuen Variante die Folge immer neu, auch eine gewählte oder von Hand geänderte. Auf der Startseite sind die Schlösser nicht zu sehen.

- **Gewählt (Nutzer, 2026-12-08, mit der Freigabe):** „Überraschung“ heißt neuer Song. Würfelt sie die Folgen neu (wie heute: bei neuer Variante oder anderer Skalenart), dann alle, und sie löst dabei die Schlösser des Bausteins, auch das der Akkordfarbe und der Anzahl. Was auf der Startseite gesetzt ist (Tonart, Stil, Tempo, Variante), lässt sie stehen wie heute.
- **Verworfen:** Auch „Überraschung“ lässt Gehaltenes stehen. Das wäre einheitlich, aber ein Schloss aus einer früheren Sitzung hielte dann unsichtbar Teile des neuen Songs fest.

## Was dem Erbauer bleibt

- Namen von Funktionen, Aktionen und Feldern der Sitzung, soweit hier nicht genannt; die genaue Form der Ausgaben (Abschnitt 5).
- Wie die Würfe verzweigt werden, solange Folge 0 ohne Schlösser dieselbe Zahl ergibt wie heute.
- Namen und Ort der neuen Werte in `music.json`.
- Aufteilung in Dateien der Seite, Stil im Einzelnen, englische Texte.
- Die Reihenfolge der Arbeit. Mein Vorschlag: erst „Halten“ mit einer Folge samt der neuen Auswahl der Akkordfarbe (für sich lauffähig), dann mehrere Folgen im Kern, dann die Seite dafür, zuletzt Messung und Hörpaare.

## Prüfung

- `native\build.ps1 -NoApp`, `npm test` und die Oberflächen-Tests (`npm run test:app`, auf dem unsichtbaren Desktop) grün.
- Eingefrorene Werte: `parity.json` und die Werte von `chordTimeline`, `progressionRoles` und `rollCode` bleiben ohne `--accept` gleich, soweit ihre Eingaben die neuen Felder nicht tragen. Werte der Sitzung ändern sich (die Vorgabe hat jetzt oft zwei Folgen); sie werden mit `--accept` angenommen und im Commit benannt.
- Neue Prüfungen im Kern: Takt zu Akkord mit mehreren Folgen (mit und ohne Liedform, ein Teil kürzer und länger als seine Folge, ein Index ohne Folge); jeder Auslöser der Tabelle lässt jedes gehaltene Feld stehen, auch die Akkordfarbe beim Stilwechsel; Stil und Schalter „Würfel“ hin und zurück ergeben dasselbe; Anzahl (Tabelle, Grenze der Form, keine gehaltene Folge entfernt, Form allein neu gewürfelt); die Regel der Liedteile samt gesperrtem Teil; neuer Grundton mit von Hand geänderten Akkorden; andere Skalenart gegen andere Skala derselben Art; die Zahl mit Gruppen hin und zurück; alte Einträge mit `chosen`; Profile und „Weitermachen“.
- Neue Prüfungen der Seite: Liste der Folgen, Schlösser (von selbst, per Klick, Freigeben), Würfel je Folge, Schalter „Folgen“, Akkordfarbe als Auswahl, Buchstaben in Display und Liedform, Feld „Folge“ im Inspektor, Startseite (Akkordzeile, „andere Folge“), Kopfleiste einzeilig, kein waagerechtes Scrollen, drei Folgen zu acht Takten ohne Scrollen im Baustein bei 1600 px. Das Bild des Video-Exports wird an einem Song mit zwei Folgen geprüft.
- Zählung mit `native/tools/progression-stats.mjs`: Anteil der Songs mit einer, zwei, drei Folgen je Stil in den drei Stellungen des Schalters.
- Realismus-Messung nicht schlechter als vorher plus 0,05.
- Hörpaare für den Nutzer, mit Liedform: je Stil derselbe Song mit einer Folge und mit dem, was der Würfel liefert. Sein Urteil entscheidet über die Tabelle der Anzahl und die Regel für B.
- Die App zum Ausprobieren mit einem Schritt, ohne seine echten Profile.

## Bekannte Grenzen

- Eine Folge, die länger ist als ihr Liedteil, wird dort abgeschnitten; ihren Schluss hört man nur in Teilen, die länger sind als ein Durchgang (Entscheidung 2).
- C klingt nur in Formen mit Bridge oder nach Zuweisung von Hand.
- Die Zahl trägt weder die Zuordnung zu den Liedteilen noch Akkordfarbe und Schlösser; eine von Hand geänderte Folge lässt sich nicht als Zahl teilen.
- Alle Folgen eines Songs teilen Tonart, Akkordfarbe und Taktart.
- Melodie und `chordTimeline` folgen in einem geteilten Takt nur dem ersten Akkord (Stand 2026-12-04, unverändert).
- Wie echte Tracks ihr B zum A wählen, ist nicht ausgezählt; die Studie unter `C:\dev\samples-raw\study-generator` hält Akkorde mit Zeiten fest, aber keine Marken für Teile. Die Regel für B stützt sich deshalb auf das Ohr des Nutzers.

## Gegenlesen

2026-12-08: Ein frischer Prüfer (Opus, nur lesend) hat den Entwurf so gelesen, als müsste er daraus den Bau planen, und sechs Fragen gestellt. Eingearbeitet:

1. **Akkordfarbe und Stilwechsel.** Der Entwurf nannte das Schloss der Akkordfarbe „wie heute“; heute gibt aber jeder Stilwechsel sie frei. Jetzt steht ausdrücklich da, dass sie gehalten bleibt (Abschnitt 2, Setzung 8).
2. **Grenze der Anzahl durch die Form.** Ein Refrain ist nicht sicher, und heute wird die Folge vor der Form gewürfelt. Jetzt: die Grenze nach der Form, wie sie ist; Form zuerst; ein Wurf nur der Form lässt Anzahl und Folgen stehen (Abschnitt 2, Setzungen 4 und 20).
3. **Grundton und von Hand geänderte Akkorde.** War nicht geregelt. Jetzt wandern sie mit (Tabelle, Setzung 19).
4. **Welcher Wurf.** Stil und Schalter „Würfel“ behalten den gemerkten Wurf (Tabelle, Setzung 21).
5. **Skala gegen Skalenart.** Nur ein Wechsel der Skalenart würfelt die Muster neu (Wörter, Tabelle).
6. **Stellen, die fehlten.** Video-Export, Akkordzeile und Knopf „andere Folge“ der Startseite (Abschnitt 6, Tabelle, Setzung 22).

Dazu vier kleine Punkte nach seinem Vorschlag: Die Art eines Teils zu ändern, lässt dessen Folge; ein Profil, das nur die Harmonie bringt, wendet die Regel der Liedteile an; ein Muster auf einer von Hand geänderten Folge zu wählen, löst das Schloss ihrer Akkorde; der Schalter „Folgen“ entfernt auch eine Folge mit Schlössern.

Übrig blieb eine Frage, die nur der Nutzer beantworten konnte; er hat sie mit der Freigabe entschieden (Abschnitt „Entschieden: Überraschung“). Die zweite Fassung ist nicht noch einmal gegengelesen.
