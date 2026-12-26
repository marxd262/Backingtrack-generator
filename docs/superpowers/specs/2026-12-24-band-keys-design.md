# Entwurf: Eigene Spielweisen für E-Piano, Orgel, Synth und Pad, dazu Psychedelic und Dreamy (Stufe 2)

Stand 2026-12-24. **Freigegeben vom Nutzer am 2026-12-24**, mit zwei Runden und der Richtung MGMT und Arctic Monkeys für Psychedelic. Bauplan für Runde 1: [2026-12-24-band-keys.md](../plans/2026-12-24-band-keys.md), gebaut ist noch nichts. Was sich dabei geändert hat, steht unter „Beim Bauplan geändert“ und geht den Abschnitten 1 bis 6 vor. Zweig `feat/band-plan-keys` ab `develop` `d53d651`. Baut auf den Plänen für [Funk und Blues](2026-12-23-band-zusammenspiel-design.md), [Rock, Hard Rock und Pop-Punk](2026-12-24-band-rock-design.md) und [Reggae und Country](2026-12-24-band-reggae-country-design.md) auf. Was hier nicht steht, gilt wie dort. Die Spielweisen in Abschnitt 3 des ersten Entwurfs ersetzt dieser hier, weil inzwischen Zahlen aus echten Songs vorliegen.

Wörter: **Figur** = was die ganze Band in zwei Takten spielt und dann wiederholt. **Spielart** = eine von mehreren Weisen, einen Stil zu spielen. Neu: **Spielweise** = wie ein bestimmtes Instrument die Figur spielt. **Tasten** = E-Piano, Orgel und Synth in der Akkordspur. **Liegen** = einen Akkord halten, bis er wechselt. **Bubble** = die Orgelfigur im Reggae.

## Warum

Der Nutzer am 2026-12-23: „wenn also orgel, synth oder gitarre ausgewählt ist spielen sie gefühlt das selbe auch wenns nicht passt, nur der klang ist anders. wenn ein synth spielt, spielt er anders als wenn eine gitarre spielt. andere noten, andere abfolgen usw.“ Das ist der letzte offene Punkt seiner Klangkritik. Vereinbart ist, ihn zusammen mit Psychedelic und Dreamy anzugehen, den zwei Stilen, die noch ohne gemeinsamen Plan spielen.

## Was unsere Songs heute spielen

Je Stil und Instrument 16 Varianten, Psychedelic und Dreamy 80, nur die Noten, Stand `develop`:

1. **Orgel und Synth spielen dasselbe wie das E-Piano:** in jedem Stil zu 100 % dieselben Schläge und zu 98 bis 100 % dieselben Töne. Unter den Tasten ändert die Wahl also nur den Klang.
2. **Mit der Gitarre teilen sie 67 bis 100 % der Schläge.** Die Töne sind verschieden (0 bis 63 % gleich), weil die Gitarre eigene Griffe hat.
3. **Die Orgel liegt zu tief.** Sie spielt um A3 bis D4, echte Orgeln rund eine Oktave höher. Alle vier Orgelklänge haben das 16′-Register voll gezogen, sie klingen also zusätzlich eine Oktave tiefer als gegriffen.
4. **Das Pad verdoppelt die Akkorde:** 35 bis 89 % seiner Töne spielt die Akkordspur im selben Takt auch.
5. **Jeder Psychedelic-Song hat dieselbe Akkordspur:** durchgehend gezupfte Achtel (Ähnlichkeit zweier Songs 1,00). Im Refrain spielt die Hi-Hat 14,7 Schläge je Takt, das sind 6,9 je Sekunde. Echte Songs liegen in der Mitte bei 3,0.
6. **In beiden Stilen stolpert die Kick:** Sechzehntel in rund 70 % der Takte, jeden Takt neu gewürfelt.

## Was die Auswertung vieler Songs ergibt

Aus derselben Sammlung wie zuvor (Lakh MIDI, nachgespielte Notendateien), diesmal alle Tastenspuren: 2.942 Songs, 6.105 Spuren. Zahlen: `C:\dev\song-study\results\keys*.txt` und `soft-*.txt` (nicht im Git). Aus den Songs selbst kommt nichts in die App. Jeder Künstler zählt gleich viel.

### Jedes Instrument hat seine eigene Weise

Songs aus den neun Stilen der App und Soul, in denen das Instrument mindestens 40 % der Takte spielt:

| | Klavier und E-Piano | Orgel | Synth | Pad und Streicher |
|---|---|---|---|---|
| Was es meist tut | Figur aus Akkorden (62 bis 70 %) | Figur (45 bis 53 %) oder Liegen und einzelne Schläge (42 bis 48 %) | einstimmige Linie (69 bis 75 %), gut die Hälfte davon gebrochene Akkorde | Liegen |
| Schläge je Takt | 3,3 bis 4,6 | 2,4 | 3,9 | höchstens 1 |
| Töne je Schlag | 2 bis 3 | 3 | 1 | 1 bis 3 |
| Übliche Lage | A3 bis F4 | A♭4 bis F♯5 | E4 bis E♭5 | D4 bis A♭4 |

- **Das gilt auch ohne Gitarre.** Bei uns spielt immer nur ein Akkordinstrument. Deshalb habe ich Songs ohne Rhythmusgitarre getrennt gezählt (95 mit Klavier, 30 mit E-Piano, 44 mit Orgel, 61 mit Synth): Die Verteilung ist fast dieselbe, auch dort liegt die Orgel in 42 % der Songs oder spielt nur ein bis zwei Schläge.
- **Zwei Akkordinstrumente im selben Song** teilen je nach Paar 36 bis 58 % ihrer Schläge, nicht 100.
- **Das Pad teilt 44 bis 49 % seiner Töne** mit Klavier, E-Piano oder Synth, mit der höher liegenden Orgel nur 19 %. Mein altes Ziel (höchstens 25 %) war strenger als echte Songs.
- **Das E-Piano im Funk** lässt den Grundton oft weg: In der Mitte der Songs fehlt der Ton des Basses in 36 % der Schläge, in den anderen Stilen der App in 12 bis 30 %.

### Wie oft welche Spielweise vorkommt

| | Orgel liegt oder schlägt höchstens zweimal | Orgel spielt eine Figur | Songs, Künstler |
|---|---|---|---|
| Funk | 33 % | 51 % | 37, 11 |
| Blues | 41 % | 33 % | 28, 8 |
| Rock | 45 % | 32 % | 149, 51 |
| Hard Rock | 47 % | 39 % | 50, 16 |
| Pop-Punk | 52 % | 11 % | 9, 5 |
| Reggae | 24 % | 75 %, ein Drittel davon nur auf den „Und“ | 24, 9 |
| Country | 62 % | 24 % | 24, 11 |

Der Rest sind einstimmige Linien. Das Klavier schlägt im Pop-Punk in 48 % der Songs alle Achtel (5 Songs von 4 Künstlern), in Rock, Hard Rock und Blues in 16 bis 19 %.

### Psychedelic und Dreamy

| | Psychedelic echt | heute | Dreamy echt | heute |
|---|---|---|---|---|
| Songs, Künstler | 140, 22 | | 159, 23 | |
| Snare auf 2 und 4 | 60 % | immer | 64 % | im Refrain |
| Halbes Tempo (Snare auf der 3) | 2 % | nie | 8 % | in der Strophe |
| Kick auf jedem Viertel | 16 % | – | 3 % | – |
| Bass spielt eine eigene Linie | 57 % | – | 42 % | – |
| Beckenschläge je Sekunde, Mitte und obere 10 % | 3,0 / 4,4 | Refrain 6,9 | 2,8 / 5,5 | bis 2,6 |
| Takte mit Sechzehntel-Kick, Mitte der Songs | 1 % | 71 % | 36 % | 68 % |
| Ähnlichkeit zweier Songs: Kick, Bass, Akkorde | 0,61 / 0,69 / 0,64 | 0,96 / 0,94 / 1,00 | 0,47 / 0,49 / 0,30 | 0,95 / 0,96 / 0,88 |
| Tempo, mittlere Hälfte | 100 bis 132 | 112 | 85 bis 109 | 80 |
| Häufigste Tasten | Orgel (52 % der Songs) | – | Pad und Streicher (68 %) | – |

**Die Vergleichssongs passen nur zum Teil.** Der Erklärtext der App nennt für Psychedelic MGMT, Arctic Monkeys, Pixies und Gorillaz, für Dreamy Plini und Look Mum No Computer („Halbzeit-Groove, lange Bassnoten, weiches Pad, zum ruhigen Üben“). Keiner davon ist in der Sammlung. Gezählt sind Pink Floyd, The Doors und späte Beatles, bei Dreamy ruhige Songs (bis 112 BPM) von Genesis, den Cranberries, Radiohead und Sade. Deshalb gilt für beide Stile: Die Richtung kommt aus dem Erklärtext, die Zahlen helfen nur bei Dichte, Becken und Vielfalt.

## Was die Recherche ergibt

- **Orgel:** Begleitet wird im oberen Bereich, mit weniger Tönen als am Klavier, mal lang, mal kurz ([PianoGroove](https://pianogroove.com/blues-piano-lessons/comping-hammond-organ/)). Beim Begleiten dreht das Leslie langsam ([MusicRadar](https://www.musicradar.com/how-to/mike-finnigans-favourite-organ-settings-and-how-to-recreate-them)), das macht die App schon.
- **E-Piano im Funk:** drei bis vier Töne ohne Grundton, etwa zwischen C3 und A4 ([Piano With Jonny](https://pianowithjonny.com/piano-lessons/funk-chords-the-complete-guide/)). Dichte Akkorde klingen schnell matschig, nach der Eins bleibt Platz für die anderen ([MusicRadar](https://www.musicradar.com/how-to/how-to-funk-up-your-keyboard-parts-in-5-easy-steps)).
- **Reggae-Orgel:** Die linke Hand spielt den Bubble leise und tief zwischen den Schlägen, die rechte den Skank wie die Gitarre ([Berklee](https://www.berklee.edu/news/bubblin)). In den Notendateien ist er so nicht zu erkennen, hier zählt die Quelle.

## Ziele

1. Wer das Akkordinstrument wechselt, hört eine andere Begleitung, nicht nur einen anderen Klang.
2. Jedes Instrument spielt so, wie man es spielt, und bleibt trotzdem bei der Figur der Band.
3. Das Pad ergänzt die Akkorde, statt sie zu verdoppeln.
4. Zwei Songs mit derselben Orgel klingen verschieden.
5. Psychedelic und Dreamy spielen nach einem gemeinsamen Plan, mit je drei Spielarten.
6. Es bleibt Platz für den, der darüber soliert.

## Nicht-Ziele

- Ein zweites Akkordinstrument neben dem ersten, zum Beispiel Orgel und Gitarre zusammen. In echten Songs ist das üblich, bei uns wäre es eine neue Spur mit eigenem Regler. Das wäre ein eigener Auftrag danach.
- Neue Klänge und Aufnahmen, neue Bedienelemente, eine Auswahl der Spielweise in der Oberfläche.
- Andere Taktarten als 4/4. Lead und Percussion spielen wie bisher.
- Funk und Blues mit mehreren Spielarten.

## Was nicht passieren darf

- Ein gespeicherter Song klingt anders als vorher.
- Mit Gitarre ändert sich in den sieben fertigen Stilen eine Note von Schlagzeug, Bass oder Gitarre.
- Ein Instrument hält einen Ton über einen Akkordwechsel, der nicht zum neuen Akkord gehört.
- Die höhere Orgel macht den Klang schrill.

## Wege

- **A, fertige Muster je Instrument und Stil:** klingt am sichersten. Aber es wären 27 ausgeschriebene Sätze, die sich bald wiederholen und nicht auf Kick und Bass des Songs hören.
- **B, wenige Spielweisen je Instrument, die den Plan lesen (empfohlen):** Drei bis vier Spielweisen je Instrument und eine Tabelle, wie oft sie in welchem Stil vorkommen. So sind die sieben Stile schon gebaut, und Psychedelic und Dreamy nutzen dieselben Bausteine.
- **C, zweites Akkordinstrument:** käme echten Songs am nächsten, löst aber den Kritikpunkt nicht, weil beide weiter dasselbe spielen würden. Es setzt B voraus.

## Der Entwurf, Runde 1: die Spielweisen

Gilt für die sieben Stile mit Plan. Beispiele, ein Takt in Sechzehnteln (`X` Schlag mit der Kick, `x` Schlag, `-` klingt weiter, `.` Pause):

```
                   1   2   3   4
Kick (Rock)        x.....x.x.......
E-Piano, Figur     X---..X-X-..x-..
E-Piano, Halten    X-----------x---
Orgel, Liegen      X---------------   (bis zum nächsten Akkord, auch über den Takt)
Orgel, Einwürfe    ......X-....x.x.
Synth, Riff        X.x...X.X.......   (einzelne Töne)
Synth, gebrochen   X-x-..X-X-x-..x-   (Akkordtöne nacheinander)
```

### 1. E-Piano

Rhodes, Wurlitzer, CP-80 und das E-Piano-Sample. Lage C3 bis A4, nächstgelegene Umkehrung.

| Spielweise | Was es spielt | Funk | Blues | Rock, Hard Rock | Pop-Punk | Country |
|---|---|---|---|---|---|---|
| **Figur** | zwei bis vier Akkorde je Takt: die gemeinsamen Schläge der Band und ein bis zwei Lücken des Basses | 75 % | 65 % | 60 % | 50 % | 65 % |
| **Halten** | ein Akkord auf der Eins mit Pedal, dazu ein leichter Schlag | 25 % | 10 % | 15 % | – | 15 % |
| **Durchschlagen** | Viertel, im Refrain Achtel mit Betonung auf 2 und 4 | – | 25 % | 25 % | 50 % | 20 % |

- **Funk:** drei Töne ohne Grundton (Terz, Septime und Quinte oder None), kurz. Bei einem Dreiklang bleibt der Grundton drin.
- **Reggae:** immer der Skank, drei Töne, wie heute.

### 2. Orgel

Lage F4 bis G5, also rund eine Oktave höher als heute, drei Töne.

| Spielweise | Was sie spielt | Funk | Blues, Rock, Hard Rock | Pop-Punk | Country |
|---|---|---|---|---|---|
| **Liegen** | Akkorde liegen bis zum Wechsel, gemeinsame Töne werden nicht neu angeschlagen. Im Refrain setzt sie alle zwei Takte neu an | 40 % | 60 % | 80 % | 70 % |
| **Einwürfe** | kurze Akkorde auf den unbetonten gemeinsamen Schlägen, am Ende jeder zweiten Phrase zwei schnelle Schläge | 60 % | 40 % | 20 % | 30 % |

- **Der Schweller** öffnet beim Liegen zum Ende der Phrase und schließt danach.
- **Reggae:** immer der Bubble. Rechts der Skank auf jedem „Und“, dazwischen links leise tiefe Akkordtöne (A3 bis E4) auf den Sechzehnteln davor und danach.

### 3. Synth

Einstimmig, Lage A3 bis A4. Er liegt damit tiefer als in echten Songs (E4 bis E♭5), damit die Lage darüber für das Solo frei bleibt.

| Spielweise | Was er spielt | Funk | Blues | Rock, Hard Rock, Pop-Punk, Country |
|---|---|---|---|---|
| **Riff** | sechs bis zehn Töne in zwei Takten aus dem Akkord, mit Lücken, auf den gemeinsamen Schlägen und in den Pausen des Basses | 60 % | 60 % | 45 % |
| **Gebrochener Akkord** | Akkordtöne nacheinander in Achteln, je Song eine eigene Reihenfolge und ein bis zwei feste Lücken | – | – | 55 % |
| **Akkorde** | Funk: kurze Stöße mit zwei bis drei Tönen. Blues: lange Akkorde, neu nur beim Wechsel | 40 % | 40 % | – |

- Im Funk darf das Riff die kleine Septime spielen, auch wenn der Akkord ein Dreiklang ist. Sonst gibt es nur Akkordtöne, bei Powerchords also nur Grundton, Quinte und Oktave.
- **Reggae:** der Skank mit zwei Tönen, eine Lage über dem E-Piano.

### 4. Pad

Zwei Töne statt des ganzen Akkords, Lage C4 bis C5: Terz und Septime, ohne Septime Terz und Quinte, beim Powerchord Grundton und Quinte. Jeder Ton geht zum nächstgelegenen des neuen Akkords, gemeinsame bleiben liegen. Wo die Akkordspur schon liegt (Orgel, Blues-Synth), spielt das Pad nur einen Ton. Mit „breites Pad“ kommt der höhere Ton eine Oktave darüber dazu. Wann das Pad spielt, bestimmen weiter die Liedteile.

### 5. Für alle Tasten

- **Akkordwechsel:** Jedes Instrument schlägt den neuen Akkord an seinem Anfang an, auch in der Taktmitte. Damit verschwinden zwei bekannte Fehler: In Honky-Tonk-Strophen und im Boom-Chick kommt der Wechsel auf der 3 mit Tasten heute erst auf der 4, und die Vorschau der Folge beginnt im Country einen Schlag zu spät.
- **Strophe gegen Refrain:** eigene Figur wie bei Kick und Bass, im Refrain dichter oder voller. Der Teil bleibt gleich, wenn er wiederkommt.
- **Phrasenende, Stopp, Pausen:** wie im Plan. Liegende Töne enden am Stopp und am Ende des Teils.
- **Welche Spielweise** ein Song hat, folgt allein aus der Nummer der Variante, für jedes Instrument eigens gewürfelt. Ein Wechsel des Instruments ändert an Schlagzeug und Bass nichts.
- **Regler:** „Komplexität“ bestimmt die Zahl der Schläge außerhalb der gemeinsamen. „Fülle“ bestimmt die Töne je Schlag, links bis zu einem, rechts mit verdoppeltem Ton. „Verzierungen“ behält Pedal, Vorschläge und Leslie, ändert aber keine Längen mehr, die der Plan festlegt.
- **Schlagwort „Arpeggio“ und Anschlag „zupfen“:** gehen vor und spielen gebrochene Akkorde wie heute, jedes Instrument in seiner Lage. Psychedelic setzt „Arpeggio“ selbst, dort gilt Abschnitt 7.

### 6. Welche Songs die Spielweisen bekommen

Der Track bekommt ein eigenes Feld `keys` (Zahl, `1` = die Spielweisen und das neue Pad). Es wirkt nur zusammen mit `band`. Die sieben Stile setzen es, wie bisher `band`, beim Wählen des Stils, bei einer neu gewürfelten Variante und bei „Überrasch mich“. Geplant war stattdessen eine höhere Zahl in `band`. Die gälte aber für die ganze Band und könnte bei einem älteren Song mit geänderten Schlagworten auch Schlagzeug und Bass neu zuordnen. Ein eigenes Feld schließt das aus.

**Neu:** Wer in einem Song mit Plan ein anderes Akkordinstrument wählt, bekommt `keys` sofort. Sonst klänge ein Song von gestern mit der Orgel weiter wie mit dem E-Piano, und genau das war die Kritik. Schlagzeug, Bass und Gitarre bleiben dabei gleich, das Pad wechselt mit. Songs ganz ohne Plan bleiben, wie sie sind, bis man neu würfelt.

## Der Entwurf, Runde 2: Psychedelic und Dreamy

### 7. Psychedelic: drei Spielarten

| Spielart | Anteil | Kick | Bass | Akkorde |
|---|---|---|---|---|
| **Treibend** | 40 % | 1 und 3, dazu 2+ oder 4+ | Achtel auf dem Grundton | Strophe gezupft, Refrain offene Akkorde |
| **Kreisend** | 35 % | 1, 2+ und 3 | eigene Figur mit vier bis sechs Tönen, die sich alle zwei Takte wiederholt | Strophe lange Akkorde, Refrain gezupft |
| **Durchlaufend** | 25 % | auf jedem Viertel | Achtel, Grundton und Oktave im Wechsel | gezupft mit festen Lücken |

- **Snare** auf 2 und 4 in allen Teilen. **Becken** in Achteln, im Refrain die Ride oder die offene Hi-Hat in Vierteln, keine Sechzehntel mehr.
- **Gezupft** heißt: je Song eine eigene Reihenfolge der Töne und ein bis zwei feste Lücken je Takt. Echte gezupfte Gitarren schlagen im Mittel 6,3 Mal je Takt, unsere acht Mal.
- **Das Schlagwort „Arpeggio“** gehört zum Stil. In welchen Teilen gezupft wird, bestimmt hier die Spielart. Ohne das Schlagwort zupft niemand. Der Anschlag „zupfen“ eines Teils geht weiter vor.
- **Tasten:** Wo die Tabelle „gezupft“ sagt, spielen sie gebrochene Akkorde. Sonst die Orgel zu 40 % Liegen und zu 60 % Einwürfe, E-Piano und Synth wie im Rock. Das breite Pad bleibt.
- **Der Stil behält** seine zwölfsaitige Gitarre, das Tempo 112 und seine Schlagworte. „Überrasch mich“ streut künftig zwischen 96 und 132.

### 8. Dreamy: drei Spielarten

| Spielart | Anteil | Schlagzeug | Bass |
|---|---|---|---|
| **Halbzeit** | 50 % | Kick auf der 1 und einer weiteren Stelle, Snare auf der 3, auch im Refrain | ein bis zwei lange Töne je Takt |
| **Ruhiger Beat** | 30 % | Kick auf 1 und 3, Snare auf 2 und 4 | mit der Kick, lang |
| **Schwebend** | 20 % | Strophe nur Kick auf der 1 und Becken, Refrain wie Halbzeit | ein langer Ton je Akkord |

- **In jedem zweiten Song** spielt die Kick eine Sechzehntel, aber fest in der Figur. Echte langsame Songs tun das oft, bei uns stört heute nur, dass sie jeden Takt woanders steht.
- **Akkorde:** Das CP-80 des Stils spielt zu 50 % „Halten“, zu 30 % gebrochene Akkorde mit Pedal, zu 20 % die Figur. Die Orgel liegt zu 70 %. Die Gitarre lässt Akkorde ausklingen oder zupft.
- **Tempo:** bleibt 80, „Überrasch mich“ streut künftig zwischen 70 und 100.

### 9. Welche Songs den Plan bekommen

`band` = `4`: die Regeln von `3`, dazu diese beiden Stile. Sie setzen auch `keys`. Die Zuordnung folgt wie bisher aus den Schlagworten: „psychedelisch“ und „verträumt“ bei der Stimmung, mit geradem Takt und ohne „funky“. Weil „düster“ dann zum Plan gehört, erfährt die Engine auch davon. Damit verschwindet der bekannte Fehler, dass „düster“ in Psychedelic einzelne Basstöne erst beim nächsten Start ändert.

## Beim Bauplan geändert

Gerechnet mit dem Zufallsgenerator der App an den echten Plänen von 200 Varianten je Stil:

1. **Liegende Töne klingen höchstens zwei Takte**, dann schlägt die Orgel neu an, auch in der Strophe. Die Engine startet nach einem Sprung im Song keine Töne, die schon vorher begonnen haben. Ohne Grenze bliebe die Orgel dann bis zum nächsten Akkord stumm.
2. **Der Synth spielt eine Leiter aus vier Akkordtönen ab A3**, bei Powerchords ab E3, und reicht damit bis E5 statt A4. Zwischen A3 und A4 hat ein Powerchord nur zwei bis drei Töne, der Synth hätte dort oft denselben Ton gehämmert.
3. **Das Pad liegt über dem Synth eine Terz höher** (E4 bis E5), sonst spielen beide zu oft denselben Ton.
4. **Einwürfe und Riff beginnen nicht immer auf der Eins.** Wechselt der Akkord am Taktanfang, kommt er mit ihrem ersten Schlag. In der Taktmitte schlagen sie ihn immer an. Ohne Schlagzeug und Bass, also in der Vorschau der Folge, beginnt jede Spielweise auf der Eins, außer im Reggae.
5. **Zahl der Schläge:** Die Figur des E-Pianos hat zwei bis vier Schläge je Takt, im Refrain einen mehr, die Einwürfe ein bis drei. „Komplexität“ wählt darin.
6. **„Dichte“ und „Zufall“ wirken auch auf die Tasten**, wie bei Schlagzeug und Bass: bei Figur, Einwürfen und den Stößen des Synths. Riff, gebrochene Akkorde und Liegen bleiben gleich, wenn der Teil wiederkommt.
7. **Die Klangproben der Profile** behalten ihre Noten.

Die Ziele von Runde 1 sind damit erreichbar: Zwei Tasteninstrumente teilen im Mittel 33 % der Schläge (Ziel höchstens 60) und 6 % der Töne (höchstens 30). Das Pad verdoppelt mit Tasten 39 % und mit Gitarre 34 % (höchstens 45). „Dichte“, „Zufall“ und „Fülle“ sind darin noch nicht gerechnet, der Klang auch nicht.

**Nur zum Teil erreichbar ist Ziel 4** (zwei Songs mit derselben Orgel klingen verschieden): In Pop-Punk und Country liegt die Orgel in sieben bis acht von zehn Songs, dort ist ihr Rhythmus fast immer gleich (Ähnlichkeit 0,95 und 0,89). Verschieden sind dann nur die Akkorde.

## In zwei Runden

1. **Runde 1: die Spielweisen** in den sieben Stilen. Acht Hörpaare: E-Piano in Funk und Country, Orgel in Blues, Rock und Reggae, Synth in Funk und Pop-Punk, dazu Rock mit Gitarre und Pad.
2. **Runde 2: Psychedelic und Dreamy.** Sechs Hörpaare, eines je Spielart. Beginnt, wenn Runde 1 gefällt, und bekommt einen eigenen Bauplan.

Runde 1 kommt zuerst, weil sie den offenen Kritikpunkt löst und Dreamy ein E-Piano als Hauptinstrument hat.

Nebenbei in Runde 1: Die Erklärtexte von Reggae („Halbzeit mit lockerem One-Drop“) und Country („Trockener gerader Beat“) stimmen seit dem letzten Umbau nicht mehr und werden angepasst.

## Woran wir merken, dass es stimmt

Zuerst am Urteil des Nutzers. Vorher müssen diese Zahlen stimmen, aus den Noten von je 200 Varianten:

| Runde 1 | heute | Ziel |
|---|---|---|
| Gemeinsame Schläge zweier Tasteninstrumente im selben Song | 100 % | im Mittel höchstens 60 %, Reggae ausgenommen |
| Gemeinsame Töne zweier Tasteninstrumente | 98 bis 100 % | höchstens 30 % |
| Schläge der Orgel beim Liegen, je Takt | 2,7 bis 5,1 | höchstens 1, bei Halbtakt-Akkorden 2 |
| Tiefster Ton der Orgel je Schlag, außer im Bubble | im Mittel G3 bis A3 | nie unter F4 |
| Töne des Pads, die die Akkordspur im selben Takt auch spielt | 35 bis 89 % | im Mittel höchstens 45 % |
| Anteil jeder Spielweise neben der Tabelle | – | höchstens 8 Punkte |
| Pegel über 2 kHz im Refrain, neu gegen alt | – | höchstens 0,5 dB mehr |

| Runde 2 | Psychedelic heute | Ziel | Dreamy heute | Ziel |
|---|---|---|---|---|
| Ähnlichkeit zweier Songs, Kick | 0,96 | höchstens 0,75 | 0,95 | höchstens 0,75 |
| Ähnlichkeit zweier Songs, Bass | 0,94 | höchstens 0,75 | 0,96 | höchstens 0,75 |
| Ähnlichkeit zweier Songs, Akkorde | 1,00 | höchstens 0,80 | 0,88 | höchstens 0,75 |
| Beckenschläge je Sekunde | Refrain 6,9 | nie über 6 | bis 2,6 | nie über 6 |
| Takte, deren Kick dem vorletzten Takt gleicht | 44 % | mindestens 60 % | 30 % | mindestens 60 % |

Die Zielwerte rechne ich beim Bauplan mit dem echten Zufallsgenerator nach, wie bei den letzten beiden. Was nicht erreichbar ist, steht dann dort.

**Tests:** 900 zufällige Songs ohne `keys`, mit und ohne `band`, ergeben dieselben Noten wie vorher. Mit `keys` spielen Schlagzeug, Bass und Gitarre dieselben Noten wie ohne. Jeder Ton gehört zum Akkord, der gerade klingt, auch bei Halbtakt-Akkorden. Kein Ton klingt über einen Stopp oder ein Teilende. Ein Wechsel des Instruments ändert keine Note von Schlagzeug und Bass. Jede Änderung, die der Plan liest, erneuert die Noten sofort.

## Meine Setzungen

Aus gezählten Songs kommen, was jedes Instrument meist tut, die Schläge je Takt, die Lagen von Orgel, E-Piano und Pad und die Anteile von Orgel und E-Piano (gerundet). Diese Punkte habe ich festgelegt:

- **Die Anteile des Synths je Stil.** Je Stil gibt es zu wenige Songs. Die Anteile des E-Pianos folgen der Zählung von Klavier und E-Piano zusammen, gerundet und ohne die einstimmigen Linien.
- **Alles im Pop-Punk.** Dort gibt es nur 5 bis 11 Songs mit Tasten.
- **Die tiefere Lage des Synths** und dass er im Reggae den Skank spielt.
- **Der Bubble** kommt aus einer Lehrquelle, nicht aus der Zählung.
- **Alle Spielarten und Anteile in Psychedelic und Dreamy.** Bei Dreamy weicht „Halbzeit“ mit 50 % bewusst von den gezählten 8 % ab, weil der Stil so beschrieben ist.
- **Die liegende Orgel in Dreamy** (70 %, gezählt 34 %), ebenfalls wegen der Beschreibung.
- **Dass ein neues Instrument sofort neu spielt**, die Zielwerte und die Reihenfolge der Runden.

Dem Bau überlassen: die Gewichte der einzelnen Stellen, die Länge einzelner Töne und die Aufteilung auf Dateien.

## Risiken

- **Die höhere Orgel kann schrill werden**, vor allem „Orgel Gospel“ mit allen Registern. Das messe ich vorher. Hilft es nicht, begrenze ich die Lage nach oben.
- **Eine liegende Orgel ohne Gitarre kann dünn wirken**, weil dann niemand den Rhythmus der Akkorde spielt. Echte Songs machen das, aber dort sind oft mehr Instrumente dabei. Wenn es stört, senke ich den Anteil.
- **Das Synth-Riff ist fast eine Melodie** und kann beliebig klingen oder dem Solo in die Quere kommen.
- **Töne über den Taktstrich** gibt es bisher nicht. Zu prüfen sind Spurenansicht, Stopp, Schleife, Sprung im Song, Pausen und Export.
- **Psychedelic und Dreamy stehen auf schwächerem Boden** als die anderen Stile, weil die Vorbilder aus dem Erklärtext in der Sammlung fehlen.
- **Eingefrorene Werte** ändern sich und müssen einmal bewusst angenommen werden.
