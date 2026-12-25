# Entwurf: Mehrere Spielarten in Funk und Blues

Stand 2026-12-25. **Freigegeben vom Nutzer am 2026-12-25**, mit den Anteilen der Tabellen und ohne festes „Swing“ im Blues; gebaut am 2026-12-25. [Bauplan](../plans/2026-12-25-band-funk-blues.md). Zweig `feat/band-plan-funk-blues` ab `develop` `c1caf41`. Baut auf dem ersten Plan für [Funk und Blues](2026-12-23-band-zusammenspiel-design.md) auf und übernimmt die Spielarten aus [Rock](2026-12-24-band-rock-design.md) und [Reggae und Country](2026-12-24-band-reggae-country-design.md). Was hier nicht steht, gilt wie dort.

Wörter: **Figur** = was die ganze Band in zwei Takten spielt und dann wiederholt. **Spielart** = eine von mehreren Weisen, einen Stil zu spielen; ein Song hat genau eine. Neu: **Shuffle** = geswingte Achtel, lang und kurz im Wechsel. **Walking** = der Bass geht in Vierteln durch die Akkordtöne. **Zwölfachtel** = langsamer Blues mit drei gleich langen Schlägen je Viertel. **Boogie** = die Gitarre wechselt zwischen Quinte und Sexte über dem Grundton. **Schrubben** = Sechzehntel auf der Gitarre, zum Teil abgedämpft. **Linie** = gedämpfte Einzeltöne statt Akkorde.

## Warum

Funk und Blues waren die ersten Stile mit gemeinsamem Plan („viel besser“, Nutzer, 2026-12-24) und haben als einzige nur ein Rezept. Die sieben anderen haben drei bis fünf Spielarten. Der Nutzer hat am 2026-12-25 mehrere Spielarten auch hier beauftragt. Die Vorgaben bleiben: Regeln müssen für mehrere Songs gelten, und Songs eines Stils sollen sich unterscheiden.

## Was unsere Songs heute spielen

Je 200 Varianten, nur die Noten, Stand `develop`:

1. **Jeder Blues ist derselbe Shuffle.** Bass und Gitarre zweier Songs sind zu 97 % ähnlich, die Kick zu 91 %.
2. **Der Bass spielt immer gleich dicht:** im Funk 4,9 bis 5,6 Töne je Takt, im Blues 6,0 bis 6,7 (je die mittleren 80 % der Songs). Echte Songs reichen von unter 4 bis über 8.
3. **Kein Funk-Song hat die Kick auf allen vier Vierteln.** In den echten Songs ist es jeder vierte.
4. **Der Blues-Bass liegt zwischen zwei Spielarten:** Viertel mit ein bis zwei Achteln dazwischen. Echte Bassisten spielen entweder alle Achtel oder reine Viertel.

## Was die Auswertung vieler Songs ergibt

Dieselbe Sammlung wie bisher (Lakh MIDI, nachgespielte Notendateien). Alle Zahlen: `C:\dev\song-study\results\funk-blues.txt` (nicht im Git). Aus den Songs selbst kommt nichts in die App.

- **Blues:** 81 Songs von 47 Künstlern bis 145 BPM. Die Künstlerliste allein gab nur 57 brauchbare Songs, 26 davon von Eric Clapton. Deshalb zählt hier jeder Song, der auf der zwölftaktigen Bluesform steht. Darunter ist viel Rock ’n’ Roll (Elvis Presley, Chuck Berry).
- **Funk:** 155 Songs von 56 Künstlern: Funk, Soul und Disco mit Sechzehnteln in Bass oder Gitarre, 84 bis 128 BPM.

| | Funk echt | Funk heute | Blues echt | Blues heute |
|---|---|---|---|---|
| Ähnlichkeit zweier Songs, Kick (1 = gleich) | 0,52 | 0,86 | 0,65 | 0,91 |
| Ähnlichkeit zweier Songs, Bass | 0,40 | 0,75 | 0,68 | 0,97 |
| Ähnlichkeit zweier Songs, Gitarre | 0,13 | 0,43 | 0,56 | 0,97 |

### Blues: fünf Spielarten

| Spielart | jeder Künstler gleich viel | alle Songs, Künstler | Tempo, mittlere Hälfte | Bass |
|---|---|---|---|---|
| Shuffle | 23 % | 16, 14 | 120 bis 130 | alle geswingten Achtel (in 14 von 16) |
| Walking | 13 % | 11, 8 | 121 bis 136 | Viertel über mindestens drei Töne |
| Zwölfachtel | 6 % | 5, 4 | 54 bis 71 | meist alle geswingten Achtel, Becken in Triolen |
| Riff, gerade | 36 % | 29, 20 | 113 bis 125 | Figur mit Lücken, 4,9 Töne |
| Boogie, gerade | 18 % | 17, 11 | 125 bis 138 | alle geraden Achtel (in 11 von 17) |

Drei Songs (5 %) passen in keine Zeile.

- **Geswingt oder gerade:** Zwischen 80 und 145 BPM sind 42 % geswingt und 58 % gerade.
- **Kick:** meist 1 und 3 (Shuffle 32 %, Walking 35 % der Takte). Auf jedem Viertel liegt sie in 18 % der Shuffle-Takte. Beim Riff wechselt sie von Song zu Song.
- **Kick und Bass** treffen sich zu 94 bis 99 %, beim Riff nur zu 77 %.
- **Die Gitarre spielt den Riff des Basses mit** in 10 von 29 Riff-Songs (10 Künstler).
- **Basslänge:** Shuffle 0,68 bis zum nächsten Ton, Walking 0,86, Boogie 0,92.

### Funk: Bass und Kick machen den Unterschied

| Kick und Bass | jeder Künstler gleich viel | alle Songs, Künstler | Tempo, mittlere Hälfte | Basstöne je Takt |
|---|---|---|---|---|
| Figur in der Kick, wenig Bass | 7 % | 19, 11 | 94 bis 114 | 3,7 |
| Figur in der Kick, mittlerer Bass | 36 % | 50, 30 | 101 bis 118 | 6,1 |
| Figur in der Kick, dichter Bass | 31 % | 37, 27 | 104 bis 118 | 8,1 |
| Kick auf jedem Viertel | 25 % | 49, 25 | 111 bis 121 | 6,8 |

- **Die Gitarre** wählt ihre Weise unabhängig vom Bass. Von den Songs mit Gitarre haben 39 % viele Sechzehntel, 29 % Einzeltöne und 32 % eine lockere Figur oder wenige Schläge.
- **Einzelton-Gitarren** liegen um A3 und spielen 31 % Grundton, 16 % Quinte, 12 % kleine Septime.
- **Der Bass** beginnt fast immer auf der Eins (94 bis 100 %). Oktavsprünge in jedem vierten Schritt haben 17 Songs von 13 Künstlern.
- **Offene Hi-Hat auf den „Und“:** in 29 % der Songs mit Kick auf jedem Viertel, sonst in 11 %.

## Was die Recherche ergibt

Lehrartikel, keine Statistik. Sie belegen, was üblich ist, nicht wie oft.

**Bestätigt:**
- Shuffle und 12/8 sind eigene Grooves im Blues, der Shuffle hat viele Unterarten ([Beta Monkey](https://www.betamonkey.com/a-closer-look-at-blues-drumming-styles/)). Im Shuffle stehen laufende Viertel neben Bassfiguren, die der Kick folgen ([Yamaha](https://hub.yamaha.com/guitars/bass/how-to-play-shuffles-on-bass)).
- Die Blues-Gitarre begleitet mit Boogie aus Quinte und Sexte, mit Einzelton-Riffs oder mit Akkorden, und jedes davon geht auch in geraden Achteln ([Guitar Player](https://guitarplayer.com/lessons/blues-comping-101-essential-rhythm-approaches-for-blues-guitar)).
- Funk betont die Eins und lebt von den Lücken zwischen den Tönen ([Wikipedia](https://en.wikipedia.org/wiki/Funk)). Disco hat die Kick auf jedem Schlag ([MasterClass](https://www.masterclass.com/articles/four-on-the-floor-rhythm-explained)).
- Funk-Gitarre: Schrubben mit Akkorden ([Premier Guitar](https://www.premierguitar.com/lessons/rhythm/how-to-play-funk-guitar)) und gedämpfte Einzeltonlinien nach Jimmy Nolen ([Guitar World](https://www.guitarworld.com/lessons/disco-funk-rhythm-guitar)).

**Widerspruch zu den gezählten Songs:** Gezählt ist der Blues mehrheitlich gerade. In den Lehrquellen nimmt der Shuffle den größten Raum ein. Ein Grund ist vermutlich die Auswahl mit viel Rock ’n’ Roll. Ich setze die geswingten Spielarten deshalb höher an als gezählt.

**Dünn belegt:** Langsamer Blues fehlt in der Sammlung fast ganz (5 Songs). In den gelesenen Lehrquellen steht zu keinem Groove eine BPM-Zahl.

## Ziele

1. Zwei Funk- oder Blues-Songs klingen wie zwei Songs.
2. Der Bass ist mal sparsam, mal dicht.
3. Die Gitarre schrubbt, spielt Linien oder setzt Stiche, je nach Song.
4. Das Zusammenspiel bleibt so gut wie abgenommen.

## Nicht-Ziele

- Rumba-Blues, Stop-Time, Half-Time-Funk und geswingter Funk (5 % der Songs), Slap-Bass, eine zweite Gitarre.
- Neue Spielweisen für E-Piano, Orgel, Synth und Pad, auch keine Klavier-Triolen im Zwölfachtel. Sie spielen wie heute in Funk und Blues, passend zur neuen Figur.
- Eine Auswahl der Spielart in der Oberfläche, andere Taktarten als 4/4, neue Aufnahmen.

## Was nicht passieren darf

- Ein gespeicherter Song klingt anders als vorher.
- Ein Song in einem der sieben anderen Stile ändert eine Note.
- Die abgenommene Spielweise geht verloren.
- Der Klang wird schriller als heute.

## Wege

- **A, heutiges Rezept stärker würfeln:** mehr Spielraum bei Kick und Bassdichte. Klein, aber Walking, Zwölfachtel und Disco-Funk entstehen so nicht, und Mischungen klängen beliebig.
- **B, Spielarten wie in den anderen Stilen (gewählt):** Plan, Prüfungen und Tabellenform sind da. Neu sind neun Zeilen, die Einzeltöne der Gitarre und die Triolen auf den Becken.
- **C, ausgeschriebene Figuren je Spielart:** klingt am sichersten, wiederholt sich aber bald, und bekannte Riffs dürften wir nicht übernehmen.

## Der Entwurf

### 1. Funk: vier Spielarten

| Spielart | Anteil | Kick | Bass |
|---|---|---|---|
| **Synkopen** | 35 % | 1 und 3, dazu ein bis zwei versetzte Schläge | 5 bis 6 Töne, trifft die Kick (heutiger Funk) |
| **Dicht** | 25 % | wie Synkopen, bis zu 5 Schläge | 7 bis 9 kurze Töne, viele Sechzehntel |
| **Disco-Funk** | 25 % | jedes Viertel | 6 bis 8 Töne, in jedem dritten Song Oktavsprünge |
| **Lücke** | 15 % | 1 und 3, höchstens ein Schlag dazu | 3 bis 4 längere Töne, danach Pause |

Dazu zieht jeder Song **eine Weise für die Gitarre**, in allen vier Spielarten mit denselben Anteilen:

| Gitarre | Anteil | Was sie spielt |
|---|---|---|
| **Schrubben** | 35 % | 6 bis 8 Akkordschläge in Sechzehnteln, dazwischen gedämpfte |
| **Stiche** | 35 % | 3 bis 5 kurze Akkorde (heutiger Funk) |
| **Linie** | 30 % | 6 bis 7 gedämpfte Einzeltöne um A3: Grundton, Quinte, Septime und Terz des Akkords |

- **Platz lassen:** Die Gitarre schlägt bevorzugt dort, wo der Bass ruht, wie heute.
- **Schlagzeug:** Snare auf 2 und 4, Hi-Hat in Achteln, im Refrain dichter. Im Disco-Funk öffnet sie in jedem dritten Song auf den „Und“.
- **Refrain gegen Strophe:** eigene Figur in derselben Spielart, die Gitarre behält ihre Weise.

Beispiele, ein Takt in Sechzehnteln (`X` gemeinsam mit der Kick, `x` Schlag, `-` klingt weiter, `.` Pause):

```
          Lücke               Synkopen            Dicht               Disco-Funk
          1   2   3   4       1   2   3   4       1   2   3   4       1   2   3   4
Kick      X.......X.......    X......XX.......    X.X.....X.X.....    X...X...X...X...
Snare     ....x.......x...    ....x.......x...    ....x.......x...    ....x.......x...
Bass      X--...x-X--.....    X..x...XX.x...x.    X.Xx..x.X.Xx..x.    X...X.x.X.xxX...
Gitarre   ..xx..x...xx.xx.    X....x.X....x...    X...x.......x...    X.xx..x.X.x...x.
          (Schrubben)         (Stiche)            (Stiche)            (Linie)
```

### 2. Blues: fünf Spielarten

| Spielart | Anteil | Kick | Bass | Gitarre, Strophe | Gitarre, Refrain |
|---|---|---|---|---|---|
| **Shuffle** | 30 % | 1 und 3, in drei von zehn Songs jedes Viertel | alle geswingten Achtel, jeder Ton doppelt | Boogie | Akkorde auf 2 und 4, dazu leichte Schläge |
| **Walking** | 15 % | 1 und 3 | Viertel, fast gebunden | kurze Akkorde auf 2 und 4 | Akkorde in Vierteln |
| **Zwölfachtel** | 15 % | 1 und 3, dazu die „Und“ | geswingte Achtel oder Viertel | lange volle Akkorde | in jedem zweiten Song in Triolen gebrochen, sonst wie Strophe |
| **Riff, gerade** | 25 % | je Song verschieden, 2 bis 4 Schläge | Figur mit Lücken, 4 bis 6 Töne, vor allem Grundton, Quinte und kleine Septime | in jedem dritten Song der Riff eine Oktave höher, sonst 4 bis 5 Akkordschläge | Akkorde dichter, der Bass behält den Riff |
| **Boogie, gerade** | 15 % | 1, 3 und 3+ | alle Achtel über Grundton, Quinte, Sexte und Septime | Boogie in Achteln | Boogie, 2 und 4 betont |

Beispiele für die Strophe (`G` Grundton, `T` Terz, `Q` Quinte, `S` Sexte, `7` kleine Septime, `b` Boogie, `a` Akkord). Bei Shuffle und Walking sind die „Und“ geswingt:

```
          Shuffle           Walking           Riff, gerade      Boogie, gerade
          1 + 2 + 3 + 4 +   1 + 2 + 3 + 4 +   1 + 2 + 3 + 4 +   1 + 2 + 3 + 4 +
Kick      x . . . x . . .   x . . . x . . .   x . . x x . . .   x . . . x x . .
Snare     . . x . . . x .   . . x . . . x .   . . x . . . x .   . . x . . . x .
Bass      G G T T Q Q S S   G - T - Q - S -   G - . 7 G - Q .   G G Q Q S S Q Q
Gitarre   b b b b b b b b   . . a . . . a .   G - . 7 G - Q .   b b b b b b b b

          Zwölfachtel
          1 . . 2 . . 3 . . 4 . .
Kick      x . x . . x x . x . . x
Snare     . . . x . . . . . x . .
Becken    x x x x x x x x x x x x
Bass      G . G T . T Q . Q S . S
Gitarre   a - - - - - a - - - - -
```

- **Schlagzeug:** Snare auf 2 und 4, Becken in Achteln. In Shuffle und Walking spielt in jedem dritten Song von Anfang an die Ride. Im Zwölfachtel spielen die Becken alle Triolen, über 120 BPM nur noch die geswingten Achtel.
- **Turnaround:** In einer zwölftaktigen Folge bleiben Takt 11 und 12 in jeder Spielart der Turnaround.
- **Läufe am Phrasenende:** geswingt in Triolen wie heute, in den geraden Spielarten in Achteln.

### 3. Der Swing hängt am Schlagwort

Der Stil Blues setzt heute „Swing“. Gerade Spielarten daneben wären ein Widerspruch. Deshalb wie im Country:

- Neu gewählter Blues hat **kein** Rhythmus-Schlagwort. Die Variante entscheidet über alle fünf Spielarten.
- Mit **„Swing“** kommen nur Shuffle, Walking und Zwölfachtel infrage, mit **„gerade“** nur Riff und Boogie, jeweils im selben Verhältnis zueinander.

**Welcher Stil gilt**, folgt mit den neuen Regeln so: Blues ist ein Song mit „Swing“ oder mit „sanft“ beim Akkordklang oder „rund“ beim Bassklang, solange weder „funky“, „treibend“, „Halbzeit“, „träumerisch“ noch „psychedelisch“ dabei ist. Blues geht dabei vor Country. Funk bleibt an „funky“ hängen.

### 4. Der Plan

Wie in den anderen Stilen: zwei Takte je Figur, eigene Figuren für Strophe, Refrain und Bridge. Die Spielart und die Weise der Gitarre folgen allein aus der Nummer der Variante und den Schlagworten, nicht aus dem Tempo. Wer eine Phrase beendet, bleibt wie heute.

**Regler:** wie heute. „Komplexität“ bestimmt zusätzlich die Zahl der Töne innerhalb der Spannen oben. Die Kennzeichen einer Spielart bleiben immer, etwa die Kick auf jedem Viertel oder die laufenden Viertel.

### 5. Welche Songs die Spielarten bekommen

Wie bisher: neu gewählter Stil, neu gewürfelte Variante und „Überrasch mich“. Gespeicherte Songs behalten ihre Noten. Wer in einem alten Blues neu würfelt, behält „Swing“ und bekommt eine der drei geswingten Spielarten. Auch der Song, mit dem die App beim ersten Start beginnt, ist ein Funk und spielt danach neu.

**Das Feld `band`** bekommt die `5`: die Regeln von `4`, dazu die Spielarten in Funk und Blues. Nur diese beiden Stile setzen sie.

**Tempo:** Das feste Tempo bleibt, Funk 100, Blues 88. „Überrasch mich“ streut künftig zwischen 92 und 120 im Funk und zwischen 70 und 130 im Blues (heute je zehn Prozent um das feste Tempo).

**Klang:** Instrumente, Verstärker und übrige Schlagworte beider Stile bleiben.

## Woran wir merken, dass es stimmt

Zuerst am Urteil des Nutzers: neun Hörpaare, eines je Spielart, mit seinen NAM-Profilen, vorher auf Knackser gemessen und gleich laut. Vorher müssen diese Zahlen stimmen, aus den Noten von je 200 Varianten:

| | Funk heute | Ziel | Blues heute | Ziel |
|---|---|---|---|---|
| Ähnlichkeit zweier Songs, Kick | 0,86 | höchstens 0,70 | 0,91 | höchstens 0,80 |
| Ähnlichkeit zweier Songs, Bass | 0,75 | höchstens 0,60 | 0,97 | höchstens 0,80 |
| Ähnlichkeit zweier Songs, Gitarre | 0,43 | höchstens 0,40 | 0,97 | höchstens 0,70 |
| Basstöne je Takt, untere und obere 10 % der Songs | 4,9 / 5,6 | höchstens 4 / mindestens 7,5 | 6,0 / 6,7 | höchstens 4,5 / mindestens 7,5 |
| Kicks, auf denen der Bass spielt | 97 % | mindestens 75 % | 93 % | mindestens 90 %, beim Riff 75 % |
| Songs mit Kick auf jedem Viertel | keine | 17 bis 33 % | keine | 5 bis 15 % |
| Snare auf 2 und 4 | ja | mindestens 90 % | ja | mindestens 90 % |
| Beckenschläge je Sekunde | bis 5 | nie über 6 | 2,9 | nie über 6 |
| Pegel über 2 kHz im Refrain | – | höchstens 0,5 dB mehr | – | höchstens 0,5 dB mehr |

Die Zielwerte rechne ich beim Bauplan mit dem echten Zufallsgenerator nach. Was nicht erreichbar ist, steht dann dort.

**Tests:** Songs ohne `band` und mit `band` = 1 bis 4 ergeben dieselben Noten wie vorher, geprüft an zufälligen Songs mit Schlagworten aller Stile. Mit „gerade“ swingt kein Blues, mit „Swing“ jeder. Kein Basston klingt über einen Akkordwechsel. In den geraden Spielarten steht keine Triole. Der Anteil jeder Spielart liegt in 200 Varianten höchstens acht Punkte neben der Tabelle, und eine Variante hat bei jedem Tempo dieselbe. Jede Änderung, die der Plan liest, erneuert die Noten sofort und nicht erst beim nächsten Start.

## Beim Bauplan geändert

Gerechnet mit dem Zufallsgenerator der App an je 200 Varianten, die Werte stehen im [Bauplan](../plans/2026-12-25-band-funk-blues.md):

- **Ziel für die Blues-Gitarre 0,80 statt 0,70.** Gerechnet sind 0,77, eine dritte Begleitweise änderte das nicht.
- **Funk-Refrain:** Der Bass behält im ersten Takt den Rhythmus der Strophe mit eigenen Tönen, der zweite Takt ist neu. Das Becken bleibt auf der Hi-Hat.
- **Mit festem „Swing“** bleibt der Bassrhythmus zweier Songs zu 0,97 ähnlich. Tonfolge, Dichte, Kick und Becken unterscheiden sich.
- **„Swing“ ergibt immer Blues**, wie heute, auch neben „funky“ oder „treibend“. Die Ausnahmen gelten nur für „sanft“ und „rund“.
- **Der gebrochene Zwölfachtel-Refrain** gilt nur, wenn der Teil keinen eigenen Anschlag hat.

## Meine Setzungen

Aus gezählten Songs kommen die neun Spielarten, die Weisen der Funk-Gitarre mit ihren Anteilen (gerundet), Dichte, Länge und Töne des Basses, der mitgespielte Riff und die offene Hi-Hat. Diese Punkte habe ich festgelegt:

- **Die Anteile im Blues:** 60 % geswingt, 40 % gerade. Gezählt sind es 42 zu 58, aber mit viel Rock ’n’ Roll.
- **Zwölfachtel 15 statt 6 %.** Langsamer Blues fehlt in der Sammlung fast ganz und ist für einen Übungsbegleiter wichtig.
- **Lücke 15 statt 7 %, Dicht 25 statt 31 %.** So hört man den sparsamen Funk nicht nur in jedem vierzehnten Song.
- **Ein gemeinsamer Tempobereich für alle Blues-Spielarten.** Echte Songs trennen sich stärker: Zwölfachtel um 60, Boogie um 130. Dann hinge die Spielart aber am Tempo, und am Regler zu drehen gäbe einen anderen Song.
- **Die Gitarre im Zwölfachtel.** Nur 4 der 5 Songs haben überhaupt eine.
- Was Strophe und Refrain unterscheidet, die Erkennung am Schlagwort und die Zielwerte.

Dem Bau überlassen: die Gewichte der einzelnen Stellen und die Aufteilung auf Dateien.

## Risiken

- **Der Zwölfachtel-Blues steht auf fünf Songs.** Er ist die unsicherste Spielart, das Hörpaar entscheidet.
- **Riff und Linie sind fast Melodien** und könnten beliebig klingen, wie beim Synth-Riff. Der Riff bleibt deshalb bei wenigen Tönen und kehrt alle zwei Takte wieder.
- **Einzeltöne können dünn oder schrill klingen**, vor allem mit dem Verstärker im Funk. Das messe ich, bevor der Nutzer etwas anhört.
- **Boogie und Riff liegen nah am Rock.** Sie unterscheiden sich durch Boogie-Griffe, Bluesform und Klang.
- **Die Dateien sind von Hobbymusikern nachgespielt.** Ob eine Gitarre dämpft, steht dort meist nicht.
- **Eingefrorene Werte** beider Stile und des Startsongs ändern sich und müssen einmal bewusst angenommen werden.
