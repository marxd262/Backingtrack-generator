# Entwurf: Stil „Jazz“

Stand 2026-12-29. **Freigegeben vom Nutzer am 2026-12-29**, mit Weg B (echtes Jazz-Kit); gebaut am 2026-12-29, abgenommen und in `develop` seit 2026-12-30. Nach dem ersten Hören ist das Jazz-Kit wieder draußen (zu hallig), Jazz spielt das Standard-Kit, und das Klavier im Bebop hat neue Regeln (native/UEBERGABE.md, „Stil „Jazz““). Bauplan: [2026-12-29-jazz.md](../plans/2026-12-29-jazz.md). Vorbilder im Aufbau: [Metal](2026-12-28-metal-design.md) und [LoFi](2026-12-28-lofi-design.md).

**Spielart** = eine von mehreren Weisen, einen Stil zu spielen; ein Song hat genau eine. **Walking Bass** = der Bass spielt auf jedem Schlag einen neuen Ton und läuft so von Akkord zu Akkord. **Ride** = das große Becken, auf dem im Jazz die Zeit läuft. **Begleiten** (Comping) = kurze, unregelmäßige Akkordschläge hinter dem Solo. **ii–V–I** = die häufigste Akkordfolge im Jazz, zum Beispiel Dm7–G7–Cmaj7. **In zwei** = der Bass spielt nur auf 1 und 3.

## Ziel

Ein vierzehnter Stil zum Improvisieren: ein laufender Bass, die Zeit auf dem Ride, wenige Akkorde dazwischen und viel Platz für die eigene Gitarre. Die Folgen sind die, über die man Jazz übt.

Der Stil muss sich klar vom Shuffle im Blues und von der jazzigen Spielart in LoFi unterscheiden. Dort wiederholt sich eine Figur. Hier wiederholt sich fast nichts: Der Bass sucht seinen Weg durch die Akkorde, und die Begleitung antwortet.

Kein Ziel: Melodien, Bläser und Soli. Die spielt der Nutzer.

## Was gezählt ist

188 Songs von 35 Künstlern aus Lakh MIDI, jeder Künstler zählt gleich viel (Skripte `jazz_extract.py`, `jazz_band.py`, `jazz_more.py` in `C:\dev\song-study`). Dazu 26 Aufnahmen von fünf echten Schlagzeugern aus Groove MIDI (`jazz_groove.py`).

**Grenze:** Es sind Dateien von Hobbyisten, meist Swing und gesungene Standards. 49 Songs sind von Sinatra, je 21 von Basie und Ellington. Moderner Jazz ist kaum dabei, Bossa nur mit 10 Songs von 3 Künstlern. Für Bossa stützen sich die Regeln deshalb vor allem auf Anleitungen.

**Wie die Songs gespielt sind:** laufender Bass 60 %, in zwei 15 %, Bossa 2 %, anderes 23 %. Das Tempo liegt zwischen 69 und 170 BPM, in der Mitte bei 120.

**Der laufende Bass** (92 Songs, 21 Künstler):

- Vier Viertel je Takt, fast voll ausgehalten, meist zwischen A1 und C3.
- 42 % der Schritte sind ein Halbton oder Ganzton. Nach im Schnitt zwei Schritten dreht die Linie um.
- In die nächste 1 geht es in 38 % der Fälle mit einem Halbton, in 17 % mit einem Ganzton, in 18 % mit einer Quarte nach oben oder einer Quinte nach unten.
- In 43 % der Takte steht eine zusätzliche Achtel als Verzierung.

**Schlagzeug, Akkorde, Harmonie** in denselben 92 Songs:

| | gezählt |
|---|---|
| Wer die Zeit spielt | Ride 79 %, Hi-Hat 18 % |
| Häufigste Ride-Figur | Viertel, dazu eine kurze Note vor der 1 und vor der 3 |
| Getretene Hi-Hat auf 2 und 4 | 81 % |
| Kick | rund zweimal je Takt und leise, in 32 % der Takte gar nicht |
| Snare | rund einmal je Takt, durchgehend auf 2 und 4 nur in rund einem Drittel |
| Fills | 2 % der Takte |
| Akkordschläge je Takt | 2,2 (über 180 BPM: 1,9), 12 % der Takte leer |
| Ein Takt begleitet wie der davor | nur 22 % |
| Alle vier Schläge durch | rund 10 % der Songs |
| Akkordarten | 7, 6, maj7 und m7 zusammen rund 70 % |
| Akkorde je Takt | rund einer |
| Häufigster Schritt der Grundtöne | eine Quarte nach oben, 27 % |
| Songs mit Swing, die in zwei beginnen und dann laufen | 18 % |

Zur Probe habe ich die Künstler in zwei Hälften geteilt und jede für sich gezählt. Getretene Hi-Hat (80 und 83 %), leere Takte (21 und 17 %) und Tempo passen zusammen. Die Kick schwankt am stärksten, mit 1,5 gegen 2,5 Schlägen je Takt. Ihre Regel ist deshalb die unsicherste.

**Echte Schlagzeuger:** Bis 130 BPM liegt die kurze Note auf 0,64 bis 0,77 des Schlags, in der Mitte auf 0,69 (11 Aufnahmen mit Swing). Wird es schneller, rückt sie nach vorn und bleibt dabei rund 90 bis 120 ms lang (0,56 bei 290 BPM). Beim Schlagzeuger mit den meisten ruhigen Aufnahmen ist die Kick nur halb so stark angeschlagen wie der Ride, die getretene Hi-Hat stärker als er.

**Aus dem Netz:**

- Swing ist langsam sehr ungleich und wird mit dem Tempo gleichmäßiger ([Friberg und Sundström](https://acoustics.org/pressroom/httpdocs/137th/friberg.html), [Honing und de Haas](https://mcg.uva.nl/mcg-2023/papers/honing-haas-2008.pdf)).
- Walking Bass: Grundton auf der 1, auf der 4 ein Ton, der einen Halbton neben dem nächsten Grundton liegt ([Yamaha](https://hub.yamaha.com/guitars/bass/how-to-construct-walking-basslines), [jazzguitar.be](https://www.jazzguitar.be/blog/walking-bass-lines/)).
- Begleiten auf der Gitarre: vier gleiche Viertel oder die Charleston-Figur, Schlag 1 und „2 und“ ([jazzguitar.be](https://jazzguitar.be/blog/jazz-guitar-chord-rhythms), [Guitar Player](https://www.guitarplayer.com/lessons/jazz-comping-guitar-chords-rhythms)).
- Bossa: 100 bis 160 BPM, gerade Achtel, Schläge auf den Snare-Rand, Kick auf 1, „2 und“, 3 und „4 und“ ([Soundbrenner](https://www.soundbrenner.com/blogs/articles/bossa-nova-rhythm), [MusicRadar](https://www.musicradar.com/how-to/how-to-program-and-transfer-authentic-bossa-nova-beats)).
- Zum Üben gesucht werden ii–V–I in Dur und Moll, „Autumn Leaves“, „Blue Bossa“ und Folgen aus zwei Akkorden ([Jens Larsen](https://jenslarsen.nl/backing-tracks/), [jazzfuel](https://jazzfuel.com/jazz-guitar-songs-for-beginners/)).

## Drei Wege

Das heutige Jazz-Kit der App hat **kein Ride-Becken**. Verlangt ein Stil dort den Ride, klingt eine geschlossene Hi-Hat. Das Kit trägt außerdem schon den Vermerk „[legacy]“.

| | was | Vorteil | Nachteil |
|---|---|---|---|
| A | nur Noten, mit dem Standard-Kit (es hat einen Ride) | klein, kein Download | ein Pop-Kit; die leisen Schläge auf Snare und Kick klingen nicht nach Jazz |
| **B** | A und ein **echtes Jazz-Kit** | der Ride trägt den Stil und klingt dann auch so; das Kit steht allen Stilen offen | rund 12 MB mehr in der App |
| C | B, dazu ein echtes Klavier und ein Besen-Kit | am nächsten am Vorbild; ein Klavier nützt auch Ballade, Blues und Country | drei Pakete statt einem, mehr Einpegeln und Hören |

**Empfehlung: B.** Klavier und Besen lassen sich später einzeln nachlegen, ohne an den Regeln etwas zu ändern.

- **Quelle für B:** [Virtuosity Drums](https://versilian-studios.com/virtuosity-drums/), gemeinfrei (CC0), ein Jazz-Kit mit Stöcken gespielt. Der Ride hat drei Stärken zu je vier Aufnahmen, dazu kommen getretene Hi-Hat, Snare-Rand und leise Snare-Schläge. Das ganze Archiv hat 1,5 GB; in die App kommt nur eine Auswahl.
- **Quellen für C:** ein Klavier (Osiris Piano, CC0) liegt schon auf der Platte, Besen gibt es bei Karoryfer (Swirly Drums, CC0).

Angehört habe ich keine der drei Quellen.

## Klang

- **Schlagzeug:** das neue Jazz-Kit. Eine neue Stimme neben den alten; Blues und LoFi behalten ihr heutiges Kit und klingen bitgleich.
- **Bass:** der Kontrabass (Meatbass), der schon in der App ist, ohne hörbare Verzerrung.
- **Akkorde:** Jazzgitarre bei Swing und Bossa, CP80 bei Bebop, Rhodes bei der Ballade. Ein clean eingestellter Verstärker.
- **Nicht schrill:** Der Ride läuft den ganzen Song. Sein Höhenanteil wird gemessen und bleibt unter dem der Becken in Rock.
- **Akkordfarbe:** Septakkorde, seltener die Farbe „Jazz“ mit Nonen. **Pad und Lead aus:** Der Platz gehört dem Nutzer.

## Regeln

`band: 10` ist der Plan dieses Stils, in einer neuen Datei `band_jazz.cpp`: in 4/4 mit jedem Schlagwort.

**Der laufende Bass** wird für jeden Takt neu gerechnet, aus dem Akkord, dem nächsten Akkord und dem Ton davor:

- Auf der 1 der Grundton. Bleibt der Akkord stehen, darf es auch Terz oder Quinte sein.
- Auf 2 und 3 Töne des Akkords oder der Skala, möglichst in einer Richtung weiter.
- Auf der 4 führt ein Ton in den nächsten Akkord: meist ein Halbton darüber oder darunter, sonst ein Ganzton oder die Quinte.
- Kein Sprung über eine Oktave, Tonumfang E1 bis C3. Der führende Halbton darf außerhalb der Skala liegen, alle anderen Töne nicht.
- Bei zwei Akkorden im Takt: Grundton auf 1 und 3, dazwischen je ein führender Ton.
- In rund jedem dritten Takt eine kurze Verzierung, je nach Komplexität.

**Der Swing** hängt am Tempo: Die kurze Note liegt auf 0,68 des Schlags. Ab etwa 165 BPM bleibt sie rund 115 ms lang und rückt damit nach vorn. Das Schlagwort „straight“ schaltet ihn ab, Bossa ist immer gerade.

**Das Begleiten:** Für jeden Takt wird eine Figur gezogen, zum Beispiel nur die 1, die Charleston-Figur oder zwei Schläge zwischen den Zählzeiten. Rund jeder achte Takt bleibt leer, nie stehen drei gleiche hintereinander. Kommt ein Schlag auf „4 und“, spielt er schon den nächsten Akkord. In jedem zehnten Swing-Song spielt die Gitarre stattdessen alle vier Viertel, kurz und leise.

**Die Band hört sich zu:** Snare-Schläge fallen bevorzugt in die Lücken der Akkorde. Zieht der Akkord auf „4 und“ vor, geht die Kick mit.

**Vier Spielarten:**

| | Swing (40 %) | Bebop (20 %) | Ballade (20 %) | Bossa (20 %) |
|---|---|---|---|---|
| Tempo | 126 (108 bis 160) | 184 (168 bis 200) | 70 (60 bis 84) | 130 (112 bis 150) |
| Bass | läuft in Vierteln | läuft in Vierteln | in zwei, mit Auftakten | Grundton und Quinte auf 1, „2 und“, 3, „4 und“ |
| Zeit | Ride mit kurzen Noten | Ride, öfter nur Viertel | Ride, sehr leise | Hi-Hat in geraden Achteln |
| Getretene Hi-Hat | 2 und 4 | 2 und 4 | 2 und 4 | 2 und 4, leise |
| Snare | leise eingestreut | leise, seltener | kaum | auf dem Rand, Bossa-Figur über zwei Takte |
| Kick | rund zwei je Takt, leise | rund eine | auf 1 und 3, leise | mit dem Bass |
| Akkorde | rund zwei kurze Schläge | knapp zwei, kürzer | ein bis zwei, lang | zwei bis drei, versetzt |

**Über den Song:**

- **Form:** eine neue Vorlage „Jazz“ mit 32 Takten in vier Teilen zu acht, nach dem Muster A A B A. A ist die Strophe, B der Refrain. B spielt damit wie heute die zweite Folge, wenn der Song eine hat. Der Ablauf wiederholt sich bis zur gewünschten Länge.
- **Swing:** In jedem fünften Song läuft der erste Durchgang in zwei, danach in vier.
- **Teil B:** Der Schlagzeuger wechselt das Becken oder spielt dichter.
- **Fills** selten und kurz, nur am Ende eines Teils. Der letzte Akkord klingt aus.

## Akkorde

**Neue Folgen**, nur für Jazz:

- **Dur:** ii–V–I–I–iii–vi–ii–V, I–IV–iii–vi–ii–V–I–I und I vi–ii V–iii vi–ii V mit zwei Akkorden je Takt.
- **Moll:** iv–VII–III–VI–ii–V–i–i (der Quintenzirkel aus „Autumn Leaves“).

Dazu die vorhandenen mit ii–V und der Wechsel aus zwei Akkorden. Andere Stile würfeln wie bisher. Dominanten vor einem Mollakkord, zum Beispiel A7 vor Dm7, kann die App schon; in Jazz kommen sie öfter.

## Nicht dabei

- **Jazz-Blues mit 12 Takten.** Er braucht eine zweite Form und eine andere Akkordfarbe je Stil. Der Stil Blues hat bereits eine Spielart mit laufendem Bass.
- Neue Akkordarten wie 13, 7♭9 und 7♯9. Erst wenn sie beim Hören fehlen.
- Jazzwalzer und andere Takte: In 3/4 und 6/8 spielt das allgemeine Muster mit den Klängen dieses Stils.
- Klavier und Besen (Weg C), Bläser, Soli.
- LoFi: Die jazzige Spielart verlangt ebenfalls einen Ride, den ihr Kit nicht hat. Sie ist so abgenommen und bleibt.

## Prüfen

1. **Gespielte Noten, nicht nur der Plan:** Der Bass spielt vier Viertel, steht auf der 1 richtig, führt auf der 4 in den nächsten Akkord, springt nie über eine Oktave und bleibt im Umfang. Geprüft in allen zwölf Tonarten, jeder Skala und mit zwei Akkorden je Takt. Dazu die Anteile der Spielarten, leere Takte und Kick mit vorgezogenem Akkord.
2. **Bisheriges bleibt gleich:** Ton und Noten aller dreizehn Stile sind bitgleich.
3. **Das neue Kit:** Pegel jeder Trommel und jedes Beckens wie bei den anderen Kits, kein Versatz am Anfang der Aufnahmen.
4. **Nicht schrill:** Höhenanteil je Spielart gegen Rock gemessen.
5. **Tempo der App:** Der Stilwechsel darf nicht langsamer werden als heute zu Metal, dessen Kit ähnlich groß ist.
6. **Lautheit** wie die anderen Stile, −14 bis −15,6 LUFS.
7. **Hörpaare**, mit der NAM-Sammlung und gleich laut: je Spielart zwei Songs, dazu einer mit dem Standard-Kit zum Vergleich.
8. Unabhängige Durchsicht am Ende.

**Besonders ansehen:** Tempo von Hand auf 40 und auf 200, ein Akkord über viele Takte, von Hand eingegebene Akkorde außerhalb der Tonart, Tasten statt Gitarre, Bass oder Schlagzeug aus, das Schlagwort „straight“.

## Meine Setzungen

Nicht gezählt, sondern gewählt: die Anteile der Spielarten (Bossa ist in den Daten viel seltener, wird zum Üben aber oft gesucht), die Klänge je Spielart, die Grenze von 115 ms, die Folgen und ihre Gewichte, A A B A als einzige Form und der Becken-Wechsel in Teil B. Die 12 MB sind aus der Größe der beiden anderen echten Kits geschätzt. Über den Klang entscheidet das Hören.
