# Entwurf: Die Band spielt zusammen (Funk und Blues)

Stand 2026-12-23. **Vom Nutzer freigegeben am 2026-12-23** („ja, gib den entwurf frei und schreib den bauplan“), gebaut ist noch nichts. Zweig `feat/band-plan` ab `develop` `aab035b`. Bauplan für Stufe 1: [2026-12-23-band-zusammenspiel-stufe-1.md](../plans/2026-12-23-band-zusammenspiel-stufe-1.md).

Wörter: **Figur** = was die ganze Band in zwei Takten spielt und dann wiederholt. **Gemeinsamer Schlag** = eine Stelle der Figur, die Kick, Bass und Akkorde zusammen treffen. **Phrase** = vier Takte. **Spielweise** = wie ein bestimmtes Instrument die Figur spielt. **Akkordspur** = die Schicht mit Gitarre, E-Piano, Orgel oder Synth.

## Warum

Der Nutzer (2026-12-23): „es fühlt sich oft an wie ein mix aus instrumenten die nicht so wirklich zusammen passen, bzw wo die musiker nicht miteinander sprechen oder aufeinander einwirken. jeder macht was er will und es fühlt sich nciht wie ein stimmiges gesammt bild an.“ Und: „wenn also orgel, synth oder gitarre ausgewählt ist spielen sie gefühlt das selbe auch wenns nicht passt, nur der klang ist anders. wenn ein synth spielt, spielt er anders als wenn eine gitarre spielt. andere noten, andere abfolgen usw.“

Beauftragt hat er den Entwurf für den gemeinsamen Plan und die eigene Spielweise je Instrument, „für funk und blues“.

## Was gemessen ist

18 echte Backingtracks (8 Funk, 10 Blues) gegen 11 erzeugte Songs, beide durch dieselbe Spurtrennung. Zahlen, Verfahren und Grenzen: `.superpowers/werkzeug/messungen/band-2026-12-23.md` (nicht im Git). Angehört ist nichts.

| | Funk echt | Funk heute | Blues echt | Blues heute |
|---|---|---|---|---|
| Kick und Bass treffen sich (1 = immer, 0 = Zufall) | 0,38 | 0,17 | 0,43 | 0,00 |
| Kick und Akkorde treffen sich | 0,29 | −0,03 | 0,34 | −0,07 |
| Akkorde ähnlich nach 1 / 2 / 4 Takten | 0,35 / 0,43 / 0,42 | 0,58 / 0,54 / 0,43 | 0,51 / 0,56 / 0,58 | 0,58 / 0,52 / 0,44 |
| Takte mit Drum-Fill | 13 % | 7 % | 14 % | 6 % |
| Akkorde unter dem Drum-Fill, 1 = wie sonst | 1,04 | 0,70 | 1,04 | 0,90 |

Daraus folgt:

1. **Es gibt kein Riff.** In echten Tracks kehrt ein Takt nach zwei und vier Takten am ehesten wieder. Bei uns nimmt die Ähnlichkeit mit jedem Takt ab. In den Noten: Die Akkordspur spielt im Funk nur in 5 % der Takte dasselbe wie im Takt davor, die Kick in 6 %.
2. **Bass und Akkorde hören die Kick nicht.** Jede Schicht hat ihren eigenen Zufall und kennt die anderen nicht.
3. **Beim Fill schweigt bei uns die Gitarre.** Echte Begleiter spielen weiter.
4. **Orgel, Synth und E-Piano spielen zu 100 % dieselben Töne** an denselben Stellen. Mit der Gitarre haben sie 98 % der Anschläge gemeinsam. Das Pad verdoppelt im Funk 64 % seiner Töne mit der Akkordspur.
5. **Funk und Blues haben dieselben Muster.** Beide ziehen aus denselben vier Anschlagmustern und derselben Kick-Tabelle.
6. **Dem Blues fehlt in der Strophe der Backbeat.** Die Snare liegt dort in 137 von 143 Takten nur auf der 3. In 8 von 10 echten Blues-Tracks sind 2 und 4 die stärksten Schläge.

## Wie es heute ist (gelesen am 2026-12-23)

- `buildSong` (`native/core/src/generator.cpp`) lässt die Schichten nacheinander spielen, jede mit eigenem Zufallsstrom (`run`). Je Phrase kann jede Schicht ein neues Muster würfeln.
- `playDrums` würfelt **je Takt** eine zusätzliche Kick aus `offbeatKicks`. `playChords` würfelt **je Takt** fünf mögliche Zusatzanschläge aus `offbeatStabs`. Deshalb entsteht kein Riff.
- Tasten, Orgel und Synth spielen immer die Grundstellung ab C3 (`chordTones(chord, 3)`), ohne Stimmführung.
- Eigene Regeln je Instrument gibt es erst danach, bei den Verzierungen (`articulation_harmony.cpp`, `organ.cpp`). Sie ändern vor allem Länge, Stärke und Klang; neue Töne sind nur die gedämpften Schläge der Gitarre und Vorschläge.
- `postProcess` lässt für die „Pausen“ im vierten Takt einer Phrase eine ganze Schicht aussetzen.
- Einzige Bezüge zwischen den Schichten: Der Bass rutscht nur dort in den Ton, wo eine Kick ist, und die Gitarre schweigt unter dem Fill (`chordRules`).
- Von den neun Stilen fällt nur Funk in das Profil `funk` und nur Blues in das Profil `shuffle` (`profileOf`).

## Ziele

1. Kick, Bass und Akkordspur spielen dieselbe Figur und treffen sich auf gemeinsamen Schlägen.
2. Ein Teil des Songs hat ein erkennbares Riff. Kommt der Teil wieder, kommt das Riff wieder.
3. Am Ende einer Phrase füllt **einer**, die anderen halten die Figur.
4. Gitarre, E-Piano, Orgel und Synth spielen verschiedene Noten in verschiedenen Rhythmen, jedes so, wie man es spielt.
5. Das Pad ergänzt die Akkordspur, statt sie zu verdoppeln.
6. Es bleibt Platz für den, der darüber soliert.

## Nicht-Ziele

- Die sieben anderen Stile. Sie folgen, wenn dieser Weg dem Nutzer gefällt.
- Andere Taktarten als 4/4. Funk und Blues in 3/4, 6/8, 12/8 und 5/4 spielen wie bisher.
- Lead und Percussion. Sie spielen wie bisher.
- Vorgezogene Akkordwechsel, neue Klänge, neue Akkordarten.
- Neue Bedienelemente.

## Was nicht passieren darf

- Ein gespeicherter Song klingt anders als vorher.
- Ein Song in einem der sieben anderen Stile ändert auch nur eine Note.
- Die Band wird so gleichförmig, dass zwei Varianten gleich klingen.
- Eine Änderung an einem Teil des Songs würfelt die Figur eines anderen Teils neu.
- Ein Instrument hält Töne über einen Akkordwechsel, die nicht zum neuen Akkord gehören.

## Wege

- **A, nur koppeln:** Die Muster bleiben, das Würfeln je Takt entfällt, Bass und Akkorde bevorzugen die Stellen der Kick. Klein und schnell. Behebt das fehlende Riff, aber alle Instrumente spielen weiter dasselbe.
- **B, Plan und Regeln (gewählt):** Ein Plan legt die Figur fest, bevor jemand spielt. Jedes Instrument baut daraus nach eigenen Regeln seine Stimme. Unbegrenzt viele Songs, und die Regler wirken weiter. Dafür muss jede Regel gehört und nachgestellt werden.
- **C, fertige Arrangements:** Je Stil acht bis zwölf ausgeschriebene Zweitakter für die ganze Band. Klingt am sichersten stimmig. Aber die Songs wiederholen sich bald, jede Instrumentenwahl müsste eigens geschrieben werden, und die Regler griffen kaum.

Gewählt ist B. Es löst beide Kritikpunkte, und bei der Stimmführung der Gitarre hat der Nutzer sich ebenfalls für Regeln statt einer Tabelle entschieden. Die Kick-Muster aus `grooves.json` bleiben das Rohmaterial.

## Der Entwurf

### 1. Der Plan

Der Plan entsteht einmal je Song, nach den Teilen und vor den Schichten, mit eigenem Zufall. Die Schichten lesen ihn nur.

**Die Figur** (zwei Takte, 16 Felder je Takt; im Blues liegen die Achtel wie heute im Shuffle):

- **Kick:** Takt 1 und Takt 2 je ein Muster aus der Tabelle des Grooves, dazu höchstens eine Zusatzkick, einmal je Figur gewürfelt. Die Stufe der Tabelle folgt aus dem Stil und der üblichen Dichte der Art des Teils, nicht aus der Dichte des einzelnen Teils. Sie bleibt also, wenn ein Aufbau dichter wird.
- **Gemeinsame Schläge:** immer die Eins von Takt 1, dazu eine unbetonte Stelle der Kick, die der Figur ihr Gesicht gibt. Hier treffen sich alle. Betont werden sie, indem alles andere etwa 10 % leiser ist, denn die Kick spielt schon mit voller Stärke.
- **Snare** auf 2 und 4 in allen Teilen, auch in der Blues-Strophe.
- **Rang:** Jede Stelle außer Kick, Snare und gemeinsamen Schlägen hat einen Rang. Dichte und Komplexität bestimmen, wie viele davon erklingen, die wichtigsten zuerst. Ein dünnerer Teil spielt also dieselbe Figur mit weniger Tönen.

**Welcher Teil welche Figur spielt:** Strophe, Intro, Outro und Aufbau (`verse`, `intro`, `outro`, `build`) teilen sich eine, der Refrain hat eine eigene, Bridge und Break (`bridge`, `break`) teilen sich eine dritte. Der Zufall hängt an der Art des Teils, nicht an seiner Stelle. So bleibt eine Figur, wenn man einen anderen Teil ändert.

**Die Phrase:** Takt 1 bis 3 spielen Figur Takt 1, Takt 2, Takt 1. Takt 4 ist Takt 2 mit einem Ende, das zur nächsten Phrase führt. Dieses Ende spielt **einer** von Schlagzeug, Bass und Akkordspur, reihum und innerhalb eines Teils nie zweimal hintereinander derselbe. Die anderen halten die Figur und spielen nichts dazu. Der Fill am Ende eines Teils bleibt beim Schlagzeug.

**Pausen:** Eine Phrase endet entweder mit einer Füllung oder mit einer Pause, nie mit beidem. Bei einer Pause setzt im vierten Takt Akkordspur oder Pad aus, nie Kick, Snare oder Bass, und niemand füllt.

**Zufall:** Kehrt eine Art Teil wieder, bleiben Kick und gemeinsame Schläge immer gleich. Der Regler „Zufall“ bestimmt nur, wie viele der übrigen Stellen sich beim Wiederkommen ändern: ganz links keine, in der Mitte etwa jede fünfte.

**Zwölftaktiger Blues:** Ist die Folge eines Teils zwölf Takte lang und seine Länge durch zwölf teilbar, sind Takt 11 und 12 jeder Runde der Turnaround: Bass und Akkordspur treffen sich auf den ersten drei Vierteln von Takt 11, Takt 12 führt zurück.

### 2. Schlagzeug und Bass

- **Schlagzeug:** spielt die Kick der Figur ohne neue Würfe je Takt. Ghost Notes stehen je Figur fest. Fills kommen auch innerhalb eines Teils, zusammen in 10 bis 15 % der Takte, die inneren kurz (letzter Schlag).
- **Bass im Funk:** trifft die Eins und jede Kick der Figur. Dazwischen ein bis drei eigene Töne in Lücken, auf 2 und 4 hält er sich zurück. Ziel fünf bis sechs Töne je Takt statt sieben.
- **Bass im Blues:** Viertel und Achtel als feste Figur über Grundton, Terz, Quinte, Sexte und kleine Septime, die jedem Akkord folgt. Auf der Kick betont.
- Farbtöne und Terzen des Basses werden einmal je Figur gewürfelt statt je Takt. Die Annäherung an den nächsten Akkord bleibt wie heute.

### 3. Die Spielweisen der Akkordspur

| | Funk | Blues |
|---|---|---|
| **Gitarre** | Hohe Saiten, kurz: gemeinsame Schläge und zwei bis drei feste Stellen in den Lücken des Basses, dazwischen gedämpfte Schläge, fest je Figur und höchstens auf jedem zweiten freien Sechzehntel | Boogie-Figur in der Strophe, im Refrain Akkorde auf 2 und 4 |
| **E-Piano** | Rechts drei Töne ohne Grundton (Terz, Septime und Quinte oder None), kurz, zwei bis drei je Takt; links ein tiefer Ton nur auf den gemeinsamen Schlägen | Rechts auf den unbetonten Achteln, links Quinte und Sexte, wo der Bass lange Töne hat |
| **Orgel** | Zwei bis drei Töne liegen über zwei Takte; dazu ein kurzer Einwurf auf dem unbetonten gemeinsamen Schlag; der Schweller öffnet zum Ende der Phrase | Strophe: liegende Akkorde; Refrain: kurze Akkorde auf jedem unbetonten Achtel |
| **Synth** | Einstimmiges Riff aus Grundton, Quinte, kleiner Septime und Oktave, vier bis acht Töne in zwei Takten, antwortet in den Lücken des Basses | Weite, lange Akkorde, nur beim Akkordwechsel neu angeschlagen |

Für alle Tasteninstrumente gilt:

- **Stimmführung:** Der nächste Akkord nimmt die nächstgelegene Umkehrung. Bei der Orgel bleiben gemeinsame Töne liegen und werden nicht neu angeschlagen.
- **Lage:** nichts unter C3, damit der Bass frei bleibt, und nichts über C5, damit Platz für das Solo bleibt.
- **Liegende Töne** reichen höchstens über zwei Takte und enden immer am Akkordwechsel, am Stopp und am Ende des Teils, außer der Ton gehört auch zum neuen Akkord.

Rhodes, Wurlitzer, CP-80 und das E-Piano-Sample spielen als E-Piano. Das Saitenmodell („E-Gitarre clean“) spielt den Rhythmus der Gitarre, aber wie heute mit engen Akkorden ab C3 und ohne gedämpfte Schläge.

**Längen und Lagen aus dem Plan gelten.** Die Verzierungen ändern sie danach nicht mehr. Heute kürzen oder verlängern `keyRules` die Töne des E-Pianos, und `padRules` faltet das Pad auf C3 bis C5 zurück.

**Das Pad** spielt statt ganzer Akkorde ein bis zwei Töne, Terz und Septime (ohne Septime: Terz und Quinte), eine Lage über der Akkordspur und bis C6. Liegt die Akkordspur schon (Orgel, Synth im Blues), spielt es nur einen Ton. Wann es spielt, bestimmen weiter die Teile.

### 4. Was die Regler tun

| Regler | Wirkung mit Plan |
|---|---|
| Variante | würfelt die Figuren neu |
| Komplexität | mehr unbetonte Stellen in der Figur, mehr eigene Töne in den Lücken |
| Zufall | heute die Chance auf ein neues Muster je Phrase; künftig, wie stark ein wiederkehrender Teil von seiner Figur abweicht. Der Erklärtext am Regler wird angepasst |
| Pausen | wie oft eine Phrase mit einer Pause statt einer Füllung endet |
| Fülle | wie heute bei der Gitarre; bei den anderen die Zahl der Töne je Anschlag |
| Struktur, Dynamik, Lockerheit, Verzierungen, Griffe | unverändert |
| Anschlag eines Teils „zupfen“ oder „gemischt“ | spielt die gezupften Muster wie heute |

### 5. Welche Songs den Plan bekommen

Der Track bekommt ein Feld `band` (Zahl, `1` = spielt nach Plan). Die Stile Funk und Blues setzen es beim Wählen, so wie heute den Startwert der Fülle; jeder andere Stil löscht es. Ein gespeicherter Song und ein Profil ohne das Feld klingen wie bisher. **Eine neu gewürfelte Variante** eines solchen Songs in Funk oder Blues bekommt es. Wer nur eine Nummer vor oder zurück geht oder eine Nummer eintippt, behält den Stand des Songs, damit dieselbe Nummer gleich klingt. Auch der Startzustand der App und der Rhythmus-Teil der Profile tragen das Feld.

Der Plan greift nur, wenn `band` gesetzt ist, die Taktart 4/4 ist und das Profil `funk` oder `shuffle` heißt. Sonst spielt der bisherige Weg, der für die anderen Stile ohnehin bleibt.

## In zwei Stufen

1. **Plan, Schlagzeug, Bass und Gitarre** in Funk und Blues. Danach vier Hörpaare. Erst wenn das Zusammenspiel dem Nutzer gefällt, geht es weiter.
2. **E-Piano, Orgel, Synth und Pad.** Danach acht Hörpaare: jedes der drei Instrumente in beiden Stilen und zwei mit Pad.

## Woran wir merken, dass es stimmt

Zuerst am Urteil des Nutzers. Vorher müssen diese Zahlen stimmen, gemessen wie oben über je sechs Songs:

| | heute (Funk / Blues) | Ziel |
|---|---|---|
| Kick und Bass treffen sich | 0,17 / 0,00 | mindestens 0,30 |
| Kick und Akkorde treffen sich (Gitarre) | −0,03 / −0,07 | mindestens 0,15 |
| Akkordspur gleich dem Takt zwei davor (aus den Noten, ohne Verzierungen) | 4 % / 10 % | mindestens 60 % |
| Takte mit Drum-Fill | 7 % / 6 % | 10 bis 15 % |
| Akkorde unter dem Fill, 1 = wie sonst | 0,70 / 0,90 | mindestens 0,9 |
| Gemeinsame Anschläge zweier Instrumente im selben Song | 98 bis 100 % | höchstens 60 % |
| Töne des Pads, die die Akkordspur auch spielt | 64 % (Funk) | höchstens 25 % |

**Tests:** Songs ohne `band` ergeben dieselben Noten wie vorher (die eingefrorenen Werte). Dieselbe Art Teil hat dieselbe Kick und dieselben gemeinsamen Schläge, bei „Zufall“ ganz links die ganze Figur. Eine Änderung an einem Teil lässt die Figuren der anderen stehen. Jeder Ton der Akkordspur und des Pads gehört zum Akkord, auch bei Halbtakt-Akkorden. Ausnahmen sind die Sexte des Boogie, der Synth im Funk (Grundton, Quinte, kleine Septime, Oktave) und die kurzen Vorschläge des E-Pianos. Der Bass darf wie heute Farbtöne und Annäherungen spielen. Je Phrase füllt höchstens einer, und nie zusammen mit einer Pause. Die Snare liegt in jedem Takt ohne Fill auf 2 und 4. Sechs Varianten ergeben mindestens fünf verschiedene Figuren.

## Meine Setzungen

Diese Punkte habe ich festgelegt, nicht der Nutzer: zwei Takte als Länge der Figur, die Aufteilung der Teile auf drei Figuren, die Lagen C3 bis C5, alle Spielweisen in der Tabelle, „Pause statt Füllung“, die Zielwerte und die Reihenfolge der Stufen.

Dem Bau überlassen: die Gewichte der Stellen in der Figur (Rohmaterial sind die Anschlagsraster der echten Tracks in `C:\dev\samples-raw\study-generator\real-rhythm.json`; Songs werden nicht nachgebaut), die Länge einzelner Töne und die Aufteilung auf Dateien.

## Risiken

- **Töne über den Taktstrich** gibt es heute nicht. Zu prüfen sind Spurenansicht, Stopp, Schleife, Sprung im Song, Pausen und der Export.
- **Der Standardsong der App ist Funk.** Seine eingefrorenen Werte in den Sitzungstests ändern sich und müssen einmal bewusst angenommen werden.
- **Die Vergleichstracks** stammen von wenigen Produzenten, und die Spurtrennung ist unsauber. Die Zielwerte sind deshalb Untergrenzen und kein Maß für „gut“.

## Vom Nutzer entschieden (2026-12-23)

Er hat den Entwurf mit allen drei Empfehlungen freigegeben:

1. **Weg B** in zwei Stufen. Die zweite beginnt erst, wenn ihm die erste gefällt.
2. **Gespeicherte Songs** bleiben, wie sie sind. Nur neue Varianten und neu gewählte Stile bekommen den Plan.
3. **Platz für das Solo:** Die Band füllt nur am Ende jedes vierten Takts und hält sonst die Figur.
