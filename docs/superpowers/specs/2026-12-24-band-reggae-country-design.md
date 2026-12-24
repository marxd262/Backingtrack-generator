# Entwurf: Die Band spielt zusammen in Reggae und Country

Stand 2026-12-24. **Freigegeben vom Nutzer am 2026-12-24**, mit der cleanen E-Gitarre für Reggae; gebaut am selben Tag, Stand in `native/UEBERGABE.md`. Der Bauplan: [2026-12-24-band-reggae-country.md](../plans/2026-12-24-band-reggae-country.md). Beim Schreiben des Bauplans geändert: siehe „Beim Bauplan geändert“, dort Genanntes gilt vor dem übrigen Text. Zweig `feat/band-plan-reggae-country` ab `develop` `e53dce8`. Baut auf den Plänen für [Funk und Blues](2026-12-23-band-zusammenspiel-design.md) und [Rock, Hard Rock und Pop-Punk](2026-12-24-band-rock-design.md) auf. Was hier nicht steht, gilt wie dort.

Wörter wie dort: **Figur** = was die ganze Band in zwei Takten spielt und dann wiederholt. **Spielart** = eine von mehreren Weisen, einen Stil zu spielen; ein Song hat genau eine. Neu: **Skank** = der kurze Gitarrenakkord im Reggae auf den „Und“ zwischen den Zählzeiten. **Boom-Chick** = tiefer Einzelton auf 1 und 3, Akkord auf 2 und 4. **Zweier** = der Bass spielt nur 1 und 3, meist Grundton und Quinte.

## Warum

Der Plan für Rock, Hard Rock und Pop-Punk ist abgenommen: „sie sind um unbeschreibbar viel besser“ (Nutzer, 2026-12-24). Vereinbart ist als Nächstes Reggae und Country, danach Psychedelic und Dreamy zusammen mit Stufe 2 (E-Piano, Orgel, Synth, Pad). Die Vorgaben bleiben: Regeln müssen für mehrere Songs gelten, und Songs eines Stils sollen sich unterscheiden.

## Was unsere Songs heute spielen

Je 200 Varianten, nur die Noten, Stand `develop`:

**Reggae**
1. **Es gibt keinen Skank.** In nur 2 % der Takte liegen Schläge auf allen vier „Und“. Am häufigsten schlägt die Gitarre auf der Eins (56 %), sonst verstreut wie im Funk.
2. **Der Beat ist halb so schnell wie echter Reggae.** In der Strophe liegt der Rimshot auf der 3, bei 76 BPM. Echte Songs in diesem Tempo haben ihn auf 2 und 4.
3. **Der Bass ist in der Strophe fast leer** (2,3 Töne je Takt, echte Songs 7 bis 9) und trifft nur jede zweite Kick.

**Country**
1. **Kein Boom-Chick, kein Zweier.** Der Bass spielt Achtel, im Refrain dazu Sechzehntel. Die Gitarre schlägt drei Mal je Takt an wechselnden Stellen.
2. **Die Kick stolpert.** In 73 % der Takte spielt sie Sechzehntel, in echten Songs in 6 %.
3. **Die Ride rast im Refrain:** 15 Schläge je Takt, 7,5 je Sekunde. Echte Songs liegen bei 3,8.

**Beide:** Zwei Songs desselben Stils sind sich zu 84 bis 97 % ähnlich (Tabelle unten).

## Was die Auswertung vieler Songs ergibt

Aus derselben Sammlung wie beim Rock (Lakh MIDI, nachgespielte Notendateien). Alle Zahlen: `C:\dev\song-study\results\reggae-country.txt` (nicht im Git). Aus den Songs selbst kommt nichts in die App.

- **Country:** 129 Songs von 24 Künstlern.
- **Reggae:** 32 Songs von 9 Künstlern. Gezählt sind nur Songs, in denen Gitarre oder Tasten den Skank spielen, dazu die von Bob Marley. The Police und Madness zählen nicht mit, sie spielen meist anders. Sechs Songs stehen im doppelten Tempo in den Dateien und sind umgerechnet.

Alle Angaben zählen so, dass die Snare auf 2 und 4 liegt.

| | Reggae echt | Reggae heute | Country echt | Country heute |
|---|---|---|---|---|
| Ähnlichkeit zweier Songs, Kick (1 = gleich) | 0,51 | 0,95 | 0,79 | 0,97 |
| Ähnlichkeit zweier Songs, Bass | 0,31 | 0,95 | 0,74 | 0,92 |
| Ähnlichkeit zweier Songs, Gitarre | 0,98 (Skank) | 0,89 | 0,69 | 0,84 |
| Kicks, auf denen der Bass spielt | 75 % | 52 % | 93 % | 80 % |
| Takte mit Sechzehntel-Kick | 40 % | 72 % | 6 % | 73 % |
| Beckenschläge je Sekunde | 4,2 | 2,5 | 3,8 | 3,7, Refrain 7,5 |
| Länge der Basstöne (1 = bis zum nächsten) | 0,62 | 0,99 | 0,73 bis 0,92 | 0,97 |
| Takte mit Drum-Fill | 3 % | 9 % | 5 % | 8 % |
| Tempo, mittlere Hälfte der Songs | 80 bis 98 | 76 | 95 bis 132, geswingt 94 bis 146 | 112 |

### Reggae: die Kick macht den Unterschied

| Kick | Songs, Künstler | jeder Künstler gleich viel |
|---|---|---|
| auf 1 und 3, Snare auf 2 und 4 | 22, 9 | 85 % |
| nur auf 2 und 4, zusammen mit der Snare (One Drop) | 5, 2 | 6 % |
| auf jedem Viertel (Steppers) | 5, 2 | 9 % |

- **Der Bass ist die Melodie.** Er spielt 7 bis 9 Töne je Takt, meist mit Sechzehnteln (29 von 32 Songs) und mindestens einer Achtel Pause je Takt (61 % der Takte). Er beginnt meist auf der Eins, auch beim One Drop. In 4 Songs von 3 Künstlern setzt er erst danach ein.
- **Seine Figur kehrt wieder:** Der Rhythmus stimmt in der Hälfte der Takte genau mit dem vorletzten überein, in drei Vierteln fast.
- **Seine Töne:** knapp die Hälfte Grundton, dann Quinte (17 %), Quarte (9 %) und die übrigen.
- **Der Skank** ist kurz: im Median eine halbe Sechzehntel. Er hat drei Töne, der tiefste liegt um das mittlere C. Einen Doppelschlag spielen 4 Songs.

### Country: fünf Spielarten

Songs ab 90 BPM, jeder Künstler zählt gleich viel (102 Songs, 24 Künstler):

| Spielart | Anteil | alle Songs, Künstler | Woran man sie erkennt |
|---|---|---|---|
| Honky-Tonk, geswingt | 31 % | 35, 15 | Bass als Zweier (16 Songs) oder in Vierteln (14) |
| Country-Rock | 27 % | 21, 13 | Bass in Achteln |
| Mit der Kick | 19 % | 30, 14 | Bass spielt die Kick mit, dazu die 4 oder die 4+ |
| Boom-Chick | 12 % | 24, 10 | Bass als Zweier |
| Zug | 10 % | 16, 6 | derselbe Zweier im doppelten Tempo, die Snare auf den „Und“ |

- **Die Kick** spielt fast nur 1 und 3 (51 % der Takte beim Zweier, 55 % im Honky-Tonk), oft mit der 2+ (`X..XX...`, 17 bis 33 %).
- **Quinte auf der 3:** in 80 % der Honky-Tonk-Songs regelmäßig, beim geraden Zweier in 44 %.
- **Läufe zum nächsten Akkord:** Vor einem Akkordwechsel geht der Bass im Honky-Tonk in 46 % der Fälle schrittweise auf den neuen Ton zu, sonst in 16 bis 26 %. Ohne Wechsel fast nie.

## Was die Recherche ergibt

Lehrartikel, keine Statistik. Sie belegen, was üblich ist, nicht wie oft.

**Bestätigt:**
- One Drop: Die Eins bleibt leer, Kick und Snare fallen zusammen, meist als Rimshot ([Wikipedia](https://en.wikipedia.org/wiki/One_drop_rhythm)). Steppers: Kick auf jedem Schlag ([Modern Drummer](https://www.moderndrummer.com/article/february-2019-reggae-101-the-steppers-beat/)). Die Namen der Varianten benutzen die Quellen uneinheitlich. Die häufigste Kick der Reggae-Aufnahmen echter Trommler ist ebenfalls der One Drop (Groove MIDI, 2 Trommler).
- Skank: auf den hohen Saiten, kurz, die Hand löst sich sofort ([Guitar World](https://guitarworld.com/lessons/reggae-guitar-lessons-beginner-reggae-strumming-patterns), [MusicRadar](https://www.musicradar.com/how-to/guitar-basics-getting-started-with-offbeats)).
- Reggae-Bass: kurze Töne, viel Luft, Synkopen ([Dummies](https://www.dummies.com/article/academics-the-arts/music/instruments/bass-guitar/how-to-play-reggae-style-grooves-on-the-bass-guitar-154658)). Figuren kehren fast unverändert wieder ([Bonedo](https://www.bonedo.de/artikel/6-tipps-fuer-reggae-basslines/)).
- Country: Grundton und Quinte im Wechsel ([No Treble](https://www.notreble.com/buzz/2026/01/14/country-bass-lesson-how-to-use-transitions-and-dead-notes-to-connect-a-1-4-5-groove/)), Boom-Chick auf der akustischen Gitarre ([Acoustic Guitar](https://acousticguitar.com/how-to-boomchuck/)).
- Zug: Sechzehntel auf der Snare mit Betonung auf den „Und“, Kick in Vierteln ([Bonedo](https://www.bonedo.de/artikel/10-basis-drum-grooves-5-country-train-beat/), [Drumeo](https://drumeo.com/beat/?p=25571)), auch mit Besen ([PAS](https://pas.org/?p=29221)).
- Honky-Tonk: geswingter Vierer mit laufendem Bass, seit Ray Prices „Crazy Arms“ von 1956 ([Rocksmith](https://www.ubisoft.com/en-us/game/rocksmith/plus/news-updates/5ftNl2C23a07l76E6asVZI/the-creation-of-ray-prices-texas-shuffle)).

**Widerspruch zu den gezählten Songs:**
- Der One Drop gilt als der Grundbeat des Reggae. In den Songs spielen ihn nur 5 von 32. Ein Grund ist die Auswahl: 9 der 32 sind Pop-Reggae von UB40. Deshalb setze ich seinen Anteil höher als gezählt.
- Der Bass lässt laut zwei Quellen die Eins gern weg. In den Songs tun das nur 4 von 32. Ich nehme jeden vierten Song.

**Für Stufe 2:** Die Orgel spielt im Reggae den „Bubble“, leise tiefe Töne der linken Hand zwischen den Schlägen, dazu mit der rechten den Skank ([Berklee](https://www.berklee.edu/news/bubblin)).

## Ziele

1. Reggae klingt nach Reggae: Skank, richtiger Beat, ein Bass mit wiederkehrender Figur.
2. Country klingt nach Country: Boom-Chick, Zweier und Shuffle, statt verstreuter Schläge.
3. Zwei Songs desselben Stils klingen wie zwei Songs.
4. Kick und Bass hören aufeinander.
5. Kick und Becken im Country werden ruhiger.

## Nicht-Ziele

- Der Orgel-Bubble und eigene Spielweisen für E-Piano, Synth und Pad (Stufe 2). Bis dahin spielen sie im Reggae den Skank mit, was in echten Bands üblich ist, und im Country nur die Akkorde ohne die tiefen Einzeltöne.
- Balladen. 27 Country-Songs liegen unter 90 BPM; sie gehören zum vorgeschlagenen Stil „Ballade“.
- Geswingter Reggae (3 von 32 Songs), Ska, Dub-Echos, Banjo, Pedal Steel und Fiddle.
- Eine Auswahl der Spielart in der Oberfläche, andere Taktarten als 4/4, neue Aufnahmen.

## Was nicht passieren darf

- Ein gespeicherter Song klingt anders als vorher.
- Ein Song in einem der sieben anderen Stile ändert eine Note.
- Zwei Varianten eines Stils klingen gleich.
- Der Klang wird schriller als heute.

## Wege

- **A, nur die groben Fehler beheben:** Skank, Rimshot auf 2 und 4, Zweier im Country. Klein, aber jeder Song eines Stils bliebe derselbe.
- **B, gemeinsamer Plan mit mehreren Spielarten je Stil (gewählt):** wie in Rock. Der Plan, seine Tabellen und seine Prüfungen sind da, neu sind acht Zeilen und vier Bausteine: Skank, Boom-Chick, die Snare des Zugs und der Swing.
- **C, ausgeschriebene Bassläufe je Stil:** gerade im Reggae trägt der Bass den Song, fertige Läufe klängen am sichersten. Sie wiederholen sich aber bald, und bekannte Läufe dürften wir nicht übernehmen.

## Der Entwurf

### 1. Reggae: drei Spielarten

| Spielart | Anteil | Kick | Bass |
|---|---|---|---|
| **Mit der Eins** | 50 % | 1 und 3, in jedem zweiten Song dazu die 2+ oder 4+ | trifft die 1 und die 3 |
| **One Drop** | 30 % | nur 2 und 4, mit dem Rimshot | trifft die 4, spielt meist auch die 1 |
| **Steppers** | 20 % | auf jedem Viertel | trifft die 1 und die 3 |

Für alle drei:
- **Gitarre:** ein kurzer Akkord auf jedem „Und“, drei hohe Saiten, etwa eine halbe Sechzehntel lang. Sonst schweigt sie. In jedem sechsten Song schlägt sie im Refrain doppelt.
- **Bass:** eine Figur über zwei Takte mit fünf bis acht Tönen je Takt, Sechzehntel erlaubt. In jedem Takt bleibt mindestens eine Achtel frei. Rund die Hälfte der Töne ist der Grundton, dann Quinte, Quarte und Akkordtöne. Jeder Ton klingt etwa zwei Drittel bis zum nächsten. In jedem vierten Song beginnt die Figur erst nach der Eins.
- **Schlagzeug:** Rimshot auf 2 und 4, in Strophe und Refrain. Die Hi-Hat spielt Achtel, in jedem dritten Song einzelne Sechzehntel dazu.
- **Refrain gegen Strophe:** eigene Bassfigur, dichtere Hi-Hat. Der Skank läuft durch.

Beispiele, ein Takt in Sechzehnteln (`X` Kick und Bass gemeinsam, `x` Schlag, `-` klingt weiter, `.` Pause):

```
          Mit der Eins        One Drop            Steppers
          1   2   3   4       1   2   3   4       1   2   3   4
Kick      X.......X.....x.    ....x.......X...    X...x...X...x...
Rimshot   ....x.......x...    ....x.......x...    ....x.......x...
Bass      X-..x-x-X-.x..x.    x-.x-...x-x.X-..    X-.x..x-X-..x-..
Gitarre   ..x...x...x...x.    ..x...x...x...x.    ..x...x...x...x.
```

### 2. Country: fünf Spielarten

| Spielart | Anteil | Kick | Bass | Gitarre, Strophe | Gitarre, Refrain |
|---|---|---|---|---|---|
| **Honky-Tonk** (geswingt) | 30 % | 1 und 3 | Strophe Zweier mit Quinte, Refrain laufende Viertel | Boom-Chick | Akkorde in Vierteln, 2 und 4 betont |
| **Country-Rock** | 25 % | 1 und 3, dazu 2+ oder 3+ | Achtel auf dem Grundton | fünf bis sechs Akkordschläge je Takt | alle Achtel, 2 und 4 betont |
| **Mit der Kick** | 20 % | 1, 2+ und 3 | dieselben Schläge, dazu die 4 oder 4+ | ein Akkord auf der Eins klingt aus, dazu ein bis zwei leichte Schläge | alle Achtel, 2 und 4 betont |
| **Boom-Chick** | 15 % | 1 und 3, manchmal 2+ | Zweier, die Quinte in jedem zweiten Song | Boom-Chick | Boom-Chick mit leichten Schlägen auf 2+ und 4+ |
| **Zug** | 10 % | auf jedem Viertel | Viertel, Grundton und Quinte im Wechsel | tiefer Ton auf jedem Viertel, Akkord auf jedem „Und“ | dasselbe, Akkorde voller |

Beispiele für die Strophe, ein Takt in Achteln (`G` Grundton, `Q` Quinte, `t` tiefer Einzelton, `a` Akkord):

```
          Honky-Tonk        Country-Rock      Mit der Kick      Boom-Chick        Zug
          1 + 2 + 3 + 4 +   1 + 2 + 3 + 4 +   1 + 2 + 3 + 4 +   1 + 2 + 3 + 4 +   1 + 2 + 3 + 4 +
Kick      x . . . x . . .   x . . x x . . .   x . . x x . . .   x . . . x . . .   x . x . x . x .
Snare     . . x . . . x .   . . x . . . x .   . . x . . . x .   . . x . . . x .   . x . x . x . x
Bass      G - - - Q - - -   G G G G G G G G   G - - G G - G -   G - - - Q - - -   G - Q - G - Q -
Gitarre   t . a . t . a .   a . a a . a a .   a - - - a - - a   t . a . t . a .   t a t a t a t a
```

- **Snare:** auf 2 und 4 wie heute (Rimshot oder Snare). Beim Zug spielt sie leise Sechzehntel und betont jedes „Und“, die Becken schweigen dabei.
- **Becken:** Achtel, im Refrain auf der Ride. Keine durchgehenden Sechzehntel mehr.
- **Kick, Bass und Gitarre** spielen nur Achtel, im Honky-Tonk geswingte.
- **Läufe:** Vor einem Akkordwechsel geht der Bass schrittweise auf den neuen Grundton zu, im Honky-Tonk vor jedem zweiten Wechsel (zwei Viertel), sonst vor jedem fünften.
- **Basstöne** klingen fast bis zum nächsten, beim Country-Rock zu drei Vierteln.

### 3. Der Swing hängt am Schlagwort

Der Stil Country setzt heute das Schlagwort „gerade“. Eine geswingte Spielart daneben wäre ein Widerspruch. Deshalb:

- Neu gewählter Country hat **kein** Rhythmus-Schlagwort. Dann entscheidet die Variante über alle fünf Spielarten.
- Mit **„gerade“** kommen nur die vier geraden infrage, im selben Verhältnis zueinander.
- Mit **„Swing“** spielt der Song immer Honky-Tonk. Heute wird Country mit „Swing“ zum Blues-Shuffle.

### 4. Der Plan

Wie in Rock: zwei Takte je Figur, eigene Figuren für Strophe, Refrain und Bridge, die Spielart folgt allein aus der Nummer der Variante. Bei einem Akkordwechsel in der Taktmitte schlägt der Bass den neuen Akkord immer an.

**Phrasenende:** Beide Stile füllen seltener als Rock. Das Schlagzeug spielt nur am Ende eines Liedteils einen Fill. Innerhalb eines Teils beendet im Reggae abwechselnd der Bass oder eine Pause der Gitarre die Phrase, im Country der Lauf des Bass oder niemand.

**Regler:** wie in Rock. „Komplexität“ bestimmt die Zahl der Basstöne im Reggae und der leichten Gitarrenschläge im Country. Skank, Zweier und Boom-Chick bleiben immer.

### 5. Gitarre im Reggae

Neu gewählter Reggae bekommt **„E-Gitarre clean (Emilyguitar)“** mit seinem bisherigen Clean-Amp, statt „[legacy] Gedämpfte Gitarre“. Ein Skank ist ein klar gegriffener, kurz gestoppter Akkord, kein gedämpfter. In den Songs spielt ihn am häufigsten eine cleane Gitarre (11 von 25 Gitarrenspuren, gedämpft 6). Die alte Gitarre bleibt wählbar. Country behält seine Stahlsaiten-Gitarre und den Kontrabass.

### 6. Welche Songs den Plan bekommen

Wie bisher: neu gewählter Stil, neu gewürfelte Variante und „Überrasch mich“. Gespeicherte Songs behalten ihre Noten. Wer in einem alten Country-Song neu würfelt, behält „gerade“ und bekommt eine der vier geraden Spielarten. Ein alter Reggae-Song behält dabei die gedämpfte Gitarre.

**Tempo:** Das feste Tempo bleibt, Reggae 76, Country 112. „Überrasch mich“ streut künftig zwischen 72 und 104 im Reggae und zwischen 95 und 140 im Country. Weil der Rimshot von der 3 auf 2 und 4 rückt, wirkt Reggae bei gleichem Tempo doppelt so schnell wie heute. Das ist gewollt.

**Das Feld `band`** bekommt die `3`: die Regeln von `2`, dazu Reggae und Country. Nur diese beiden Stile setzen sie. Stufe 2 bekommt eine höhere Zahl.

**Welcher Stil gilt**, folgt bei `band` = 3 aus den Schlagworten: „Halbzeit“ mit „synkopiert“ ist Reggae wie heute. Country ist ein Song mit „nachklingend“ beim Akkordklang oder „zupfend“ beim Bassklang, ohne „treibend“ beim Schlagzeug. Heute verlässt ein Song den Country schon, wenn man eines der beiden Klang-Schlagworte ausschaltet. Künftig braucht es dafür beide.

## Woran wir merken, dass es stimmt

Zuerst am Urteil des Nutzers: acht Hörpaare, eines je Spielart, mit seinen NAM-Profilen, vorher auf Knackser gemessen und gleich laut. Vorher müssen diese Zahlen stimmen, aus den Noten von je 200 Varianten:

| | Reggae heute | Ziel | Country heute | Ziel |
|---|---|---|---|---|
| Takte der Gitarre mit Skank auf allen vier „Und“ | 2 % | mindestens 90 % | – | – |
| Snare oder Rimshot auf 2 und 4 | nur im Refrain | mindestens 90 % | ja | mindestens 90 %, ohne Zug |
| Kicks, auf denen der Bass spielt | 52 % | mindestens 65 % | 80 % | mindestens 90 % |
| Basstöne je Takt, Strophe | 2,3 | 5 bis 8 | – | – |
| Länge der Basstöne | 0,99 | 0,55 bis 0,75 | 0,97 | mindestens 0,7 |
| Takte mit Sechzehntel-Kick | 72 % | keine | 73 % | keine |
| Ähnlichkeit zweier Songs, Kick | 0,95 | höchstens 0,65 | 0,97 | höchstens 0,88 |
| Ähnlichkeit zweier Songs, Bass | 0,95 | höchstens 0,60 | 0,92 | höchstens 0,82 |
| Ähnlichkeit zweier Songs, Gitarre | 0,89 | keine Vorgabe | 0,84 | höchstens 0,80 |
| Beckenschläge je Sekunde | 2,5 | nie über 6 | Refrain 7,5 | nie über 6 |
| Takte mit Drum-Fill | 9 % | 3 bis 8 % | 8 % | 3 bis 8 % |
| Pegel über 2 kHz im Refrain | – | höchstens 0,5 dB mehr | – | höchstens 0,5 dB mehr |

Die Zielwerte rechne ich beim Bauplan mit dem echten Zufallsgenerator nach, wie beim Rock. Was nicht erreichbar ist, steht dann dort.

**Tests:** Songs ohne `band` und mit `band` = 1 oder 2 ergeben dieselben Noten wie vorher, geprüft an zufälligen Songs mit Schlagworten aller Stile. Der Skank liegt auf jedem „Und“ und auf keiner Zählzeit. Mit „gerade“ swingt kein Country-Song, mit „Swing“ jeder. Kein Basston klingt über einen Akkordwechsel. Der Anteil jeder Spielart liegt in 200 Varianten höchstens acht Punkte neben der Tabelle, und eine Variante hat bei jedem Tempo dieselbe. Jede Änderung, die der Plan liest (Schlagworte, Tempo, Spuren), erneuert die Noten sofort und nicht erst beim nächsten Start.

## Meine Setzungen

Aus gezählten Songs kommen die Spielarten im Country mit ihren Anteilen, die Kick-Muster, die Tempospannen sowie Dichte, Länge und Töne des Bass. Diese Punkte habe ich festgelegt:

- **Die Anteile im Reggae** (50, 30, 20). Gezählt wären es 85, 6 und 9, aber aus wenigen Songs mit viel UB40.
- **Dass der Reggae-Bass in jedem vierten Song die Eins auslässt**, zwischen Zählung (4 von 32) und Lehrquellen.
- **Keine Sechzehntel in der Reggae-Kick**, obwohl echte Songs sie in 40 % der Takte haben. Der Bass spielt dort schon Sechzehntel, und die heutige Kick stolpert gerade dadurch.
- **Was Strophe und Refrain unterscheidet.** In den Dateien steht nicht, welcher Teil was ist.
- **Boom-Chick auf der Gitarre.** Die Quellen nennen es das Kennzeichen des Country. In den Dateien spielt es nur in 15 von 129 Songs eine einzelne Gitarre, oft fehlt dort die Rhythmusgitarre.
- Der Doppelschlag des Skanks in jedem sechsten Song, wer eine Phrase beendet, die Zuordnung über Schlagworte und die Zielwerte.

Dem Bau überlassen: die Gewichte der einzelnen Stellen und die Aufteilung auf Dateien.

## Beim Bauplan geändert

Die Regeln sind vor dem Bau mit dem echten Zufallsgenerator an 200 Varianten je Stil durchgerechnet, dazu ist der Bass der Songs noch einmal genauer ausgezählt. Der Nutzer entscheidet über diese Punkte mit dem Bauplan.

1. **Der Reggae-Bass besteht aus gezählten Bausteinen (neu).** Statt einzelne Schläge zu würfeln, setzt der Plan jeden Takt aus zwei halben Takten zusammen, die in den Songs vorkommen, jeder bei mindestens zwei Künstlern (17 Bausteine). Das senkt das Risiko, dass die Figuren beliebig klingen.
2. **Keine Quarte im Reggae-Bass.** Gegen den Akkord gezählt sind 52 % der Töne der Grundton, 18 % die Quinte, 8 % die Terz und nur 4 % die Quarte. Die 9 % oben zählen gegen den ersten Ton des Takts. An ihre Stelle treten Terz und Sexte, im Moll-Akkord die Septime.
3. **Reggae-Töne klingen höchstens eine Achtel.** Zwei Drittel bis zum nächsten Ton gelten weiter, nach einem langen Abstand bleibt aber Luft, wie in den Songs.
4. **Die Country-Gitarre hat je Song ihr eigenes Schlagmuster.** Mit allen Achteln in jedem Refrain wären sich zwei Songs zu ähnlich (gerechnet 0,85 bis 0,87). Country-Rock und „Mit der Kick“ spielen im Refrain deshalb sechs bis acht Schläge, meist in beiden Takten dasselbe Muster. Echte Gitarren spielen dort im Median sechs. Honky-Tonk und Boom-Chick bekommen dazu gewürfelte leichte Schläge.
5. **Drei Ziele gelockert.** Ähnlichkeit der Kick im Reggae höchstens 0,70 statt 0,65 (gerechnet 0,65), Ähnlichkeit der Gitarre im Country höchstens 0,85 statt 0,80 (gerechnet 0,80), Takte mit Drum-Fill höchstens 10 statt 8 % (gerechnet 9,1 und 7,6). Der Fill steht am Ende der Teile, bei denen die Liedform „Fill“ sagt; weniger ginge nur gegen diese Einstellung.

## Risiken

- **Die Reggae-Zahlen stehen auf schmaler Basis:** 32 Songs, davon je 9 von UB40 und Bob Marley. Für One Drop und Steppers sind es je 5 Songs von 2 Künstlern. Dort zählen die Lehrquellen mehr als die Statistik.
- **Der Reggae-Bass ist der schwierigste Teil.** Er ist fast eine Melodie, und gewürfelte Figuren können beliebig klingen. Wenn das so ist, wäre Weg C für den Bass die Ausweichlösung.
- **Der Skank kann mit manchem NAM-Profil zu dünn oder zu hell werden.** Das entscheidet sich beim Hören.
- **Die Stahlsaiten-Gitarre im Country ist eine ältere Aufnahme.** Mehr Schläge machen ihre Schwächen eher hörbar. Eine neue Aufnahme wäre ein eigener Auftrag.
- **Eingefrorene Werte** beider Stile ändern sich und müssen einmal bewusst angenommen werden.
