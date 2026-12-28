# Entwurf: Stil „LoFi“

Stand 2026-12-28. **Freigegeben vom Nutzer am 2026-12-28**, mit Weg B (Knöpfe „Band“ und „Knistern“); gebaut und nach dem Hören abgenommen am selben Tag. Bauplan: [2026-12-28-lofi.md](../plans/2026-12-28-lofi.md). Vorbilder im Aufbau: [Synthwave](../plans/2026-12-26-synthwave.md) und [Ballade](../plans/2026-12-26-ballad.md).

**Spielart** = eine von mehreren Weisen, einen Stil zu spielen; ein Song hat genau eine. **Swing 0,63** = der zweite von zwei Sechzehnteln kommt nach 63 % der Achtel (0,5 = gerade, 0,67 = triolisch).

## Ziel

Ein zwölfter Stil: langsamer Hip-Hop-Beat, der hinkt und schleppt, mit weichen Jazz-Akkorden und dem Klang einer alten Kassette. Er soll lange laufen können, ohne zu stören, und viel Platz für die eigene Gitarre lassen.

Kein Ziel: ein fertiger LoFi-Track zum Hören. Es bleibt ein Song zum Mitspielen.

## Was gezählt ist

LoFi selbst steht in keiner unserer beiden Sammlungen. Deshalb drei Quellen, die sich ergänzen (Skripte `lofi_band.py`, `lofi_audio.py`, `lofi_chords.py` in `C:\dev\song-study`):

| Quelle | Umfang | wofür |
|---|---|---|
| Lo-Fi Drums und Lo-Fi Chords von WaivOps ([1](https://zenodo.org/records/15493892), [2](https://zenodo.org/records/17819350), CC BY 4.0) | 120 Schlagzeug-Schleifen und 55 Akkord-Schleifen, am Ton gemessen; 36 der 55 konnte unsere Erkennung lesen | der Stil selbst |
| Groove MIDI, Hip-Hop | 31 Aufnahmen von 5 Trommlern | wie Menschen das spielen |
| Lakh, langsamer Hip-Hop und Soul (bis 110 und 95 BPM) | 65 Songs von 28 Künstlern | Bass |

**Grenze:** Die LoFi-Schleifen kommen von einem einzigen Anbieter und sind aus Mustern zusammengesetzt. Sie sagen, wie LoFi klingen soll, nicht, was viele Künstler tun. Wo es ging, habe ich sie mit den beiden anderen Quellen abgeglichen. Die Akkorde hat unsere eigene Erkennung gelesen, mit deren Fehlern.

| | gemessen |
|---|---|
| Tempo | Schleifen 56 / 75 / 88 (10/50/90 %); Anleitungen nennen 60 bis 90 |
| Swing der Sechzehntel | Schleifen 0,58 / **0,63** / 0,68, nur 4 % gerade (51 Schleifen mit genug Sechzehnteln). Trommler: 7 von 29 Aufnahmen über 0,55, der Rest gerade |
| Snare | auf 2 und 4 in über 90 % der Takte. Halbes Tempo kommt nicht vor |
| Snare und Hi-Hat hinter der Kick | in den 7 geswingten Aufnahmen 5 bis 20 ms (Mitte 8) und 4 bis 43 ms (Mitte 12). In den Schleifen nicht verlässlich messbar |
| Kick | 2 / 3,8 / 5,5 Schläge je Takt, in 78 % der Schleifen auch auf Sechzehnteln dazwischen. Die 1 fast immer, dann „3 und“ (50 %), 3 (40 %), das Sechzehntel vor der 3 (30 %) |
| Häufigste Kick | 1 und „3 und“ (8 Schleifen), danach viele gleich selten: 79 verschiedene in 120 |
| Hi-Hat | 7,5 Schläge je Takt, meist Achtel |
| Fills | Hip-Hop 0 %, Soul 2 % der Takte |
| Bass | knapp 5 Töne je Takt, auf 66 bis 81 % der Kicks, klingt fast bis zum nächsten |
| Akkorde | am häufigsten einer je Takt, danach zwei. Moll 16, dorisch 10, Dur 10 von 36. Gut die Hälfte der Zeit Septimen und mehr |
| Schritte | am häufigsten eine Quarte aufwärts (21 %), der Schritt von ii nach V nach I |

Anleitungen aus dem Netz nennen dieselben Akkorde: ii–V–I, I–vi–ii–V, vi–ii–V–I und Schleifen aus nur zwei Akkorden ([Splice](https://splice.com/blog/lo-fi-chord-progressions/), [Orphiq](https://orphiq.com/resources/lofi-chord-progressions), [ArtisTrack](https://artistrack.com/how-to-make-lo-fi-hip-hop-beats/)).

## Drei Wege

| | was | Vorteil | Nachteil |
|---|---|---|---|
| A | nur Noten: Swing, Akkorde, Spielarten, vorhandene Klänge | klein, kein neuer Effekt | klingt nach ruhigem Soul, nicht nach LoFi |
| **B** | A und zwei neue Knöpfe im „Gesamtklang“: **Band** und **Knistern** | klingt nach LoFi, die Knöpfe gehen in jedem Stil | neuer Effekt auf der Summe |
| C | B und ein eigenes staubiges Schlagzeug aus freien Samples | am nächsten am Vorbild | Suche, Lizenz, Einpegeln, größerer Download |

**Empfehlung: B.** C lässt sich nach dem Hören nachholen, wenn das Schlagzeug zu sauber klingt.

## Klang: Band und Knistern

- **Band** (`master.tape`): eine alte Kassette. Ein Knopf steuert drei Dinge zusammen: Die Tonhöhe leiert langsam, die Höhen werden runder, laute Stellen werden weich gestaucht.
- **Knistern** (`master.crackle`): eine alte Schallplatte. Leises Rauschen und einzelne Knackser, die sich nicht erkennbar wiederholen. Nur solange der Song spielt.
- Beide stehen auf 0. Dann läuft der Effekt nicht mit, und jeder bisherige Song klingt bitgleich wie heute.
- **Die Grenze beim Leiern:** Die Gitarre des Nutzers leiert nicht mit. In der Grundstellung des Stils schwankt der Song deshalb höchstens 6 Cent, ganz aufgedreht 25. Zum Vergleich: Ab etwa 10 Cent klingt ein liegender Ton neben der eigenen Gitarre verstimmt (Erfahrungswert, nicht gemessen).
- **Neues Schlagwort „staubig“** (`dusty`, Gruppe Stimmung) stellt beide Knöpfe. LoFi hat es von Haus aus. So lässt sich auch eine Ballade oder ein Blues mit einem Klick staubig machen.
- Der Effekt zählt vom Start der Wiedergabe an. Export und Wiedergabe von vorn klingen deshalb gleich, und an einer Wiederholung springt nichts (beim Bauplan geändert: Hinge er an der Stelle im Song, spränge das Leiern dort hörbar).
- Im Modul „Gesamtklang“ sind in der dritten Reihe zwei Plätze frei. Es wird nicht höher.

## Regeln

`band: 8` ist der Plan dieses Stils, wie 6 bei Synthwave und 7 bei der Ballade: in 4/4 mit jedem Schlagwort. Eine neue Datei `band_lofi.cpp`.

**Drei Spielarten:**

| | staubig (`dusty`, 40 %) | verschlafen (`sleepy`, 30 %) | jazzig (`jazzy`, 30 %) |
|---|---|---|---|
| Tempo | 82 (76 bis 90) | 70 (62 bis 76) | 78 (72 bis 86) |
| Kick, je Song | {1, 3und} 8, {1, vor 3, 3, 3und} 4, {1, vor 3, 3} 3, {1, 3, 3und} 3, {1, 3und, vor 1} 3 | {1, 3} 3, {1, 3und} 3, nur 1 1 | {1, 3und} 3, {1, vor 3, 3und} 2, {1, 3} 2 |
| Snare | 2 und 4 | 2 und 4, in der Strophe der Rimshot-Stock | 2 und 4, leise Geisterschläge |
| Zeit | Hi-Hat in Achteln, in jedem dritten Song ein bis zwei Sechzehntel dazu | Hi-Hat in Achteln oder Vierteln | Ride in Achteln, in der Strophe Hi-Hat |
| Schlagzeug | Studio | Studio | Besen |
| Bass | auf der Kick, dazu ein bis zwei eigene Töne, rund | nur 1 und ein Ton in der zweiten Takthälfte, lang | Kontrabass, 1 und 3, vor dem Wechsel ein Ton Annäherung |
| Akkorde | E-Piano: auf der 1, dann ein zweiter Schlag auf einem Sechzehntel davor oder danach | E-Piano: ein Akkord je Takt, langsam aufgerollt, klingt aus | Jazz-Gitarre: zwei bis drei weiche Schläge, einer zwischen den Zählzeiten |

- **Swing:** Jeder Song hat einen festen Wert zwischen 0,58 und 0,66, für alle Instrumente derselbe. Das Schlagwort „gerade“ schaltet ihn aus.
- **Schleppen:** In der Mitte des Reglers „Locker“ kommt die Snare rund 10 ms nach der Kick, Hi-Hat und Akkorde rund 8 ms. Der Regler macht daraus mehr oder weniger.
- **Kein Fill** am Ende einer Phrase. Am Ende eines Teils setzt das Schlagzeug für einen Schlag aus oder spielt höchstens zwei Schläge.
- **Aufbau:** die Vorlage `jam`, mit mehr Unterbrechungen als sonst (Schlagwort `withBreakouts`). In der Unterbrechung spielen nur Akkorde und Pad, im Intro dazu der Bass. So ist es heute schon in jedem Stil.
- **Klänge je Spielart:** `styles[].ways.<Spielart>` kennt bisher nur Tempo. Neu dazu `voices`. Eine neue Variante bringt die Klänge ihrer Spielart mit, solange sie vom Stil kommen. Von Hand gewählte Instrumente bleiben. Beim Tempo gibt es diese Unterscheidung schon (`tempoFromStyle`), für die Klänge kommt sie dazu.
- **Tasten und Gitarre getauscht:** Wählt der Nutzer ein anderes Akkordinstrument, spielt es seine eigene Weise: Klavier und E-Piano Schläge, Orgel und Synth liegend, Gitarre weiche Schläge.
- **Pad** leise und dunkel, Model D zu 40 %. Lead aus: Der Platz gehört dem Nutzer.

## Akkorde

- **Farbe:** „Jazz 7“ (maj7, m7, m7b5, 7), beim Bau dazugekommen: wie „Septakkorde“, nur klingt in Moll auch die VII. Stufe als 7 (G7 statt Gmaj7 in a-Moll). „Septakkorde“ selbst bleibt, weil eine geteilte Folgen-Nummer immer dieselben Akkorde baut. In jedem vierten Song die neue Farbe **„Jazz“**: maj9, m9, m7b5, 9.
- **maj9 ist ein neuer Akkordtyp.** Heute macht „Erweitert“ aus Dur ein add9 ohne große Septime, der typische Klang fehlt also. Er erscheint auch in der Akkordauswahl.
- **Neue Folgen**, nur für LoFi: in Dur ii–V–I–vi, I–vi–ii–V, vi–ii–V–I, IV–iii–ii–I, I–IV im Wechsel. In Moll i–iv im Wechsel, ii–V–i–i, iv–VII–III–VI. Dazu die vorhandenen dorischen Folgen (i–IV) und ii–V–I–I. Andere Stile würfeln wie bisher.
- **Tonart und Skala** werden gewürfelt wie in jedem Stil. Eine Vorliebe für Moll und Dorisch, wie in den Schleifen, bekommt LoFi nicht: Das Würfeln kennt keine Gewichte je Stil.

## Nicht dabei

- Sprach-Schnipsel, Regen, Straßengeräusche, zerhackte Ausschnitte echter Platten.
- Ein eigenes Schlagzeug aus Samples (Weg C).
- Kick, die alles andere kurz wegdrückt (Sidechain).
- Eigene Regeln für 3/4 und 6/8: Dort spielt das allgemeine Muster, mit Band und Knistern.

## Prüfen

1. **Plan:** Anteile der Spielarten, Kick, Snare, Zeit, Bass auf der Kick, Swing in den vereinbarten Grenzen, für alle Instrumente derselbe. Verglichen werden die gespielten Noten, nicht nur der Plan.
2. **Bisheriges bleibt gleich:** Mit beiden Knöpfen auf 0 ist der Ton aller elf Stile bitgleich, die Notentexte auch.
3. **Effekt:** Tonhöhe in Cent gemessen, kein Knacken beim Drehen, beim Start und beim Stilwechsel, Export gleich Wiedergabe.
4. **Tempo der App:** Rechenlast der Effekte auf einem Kern gemessen, Stilwechsel nicht langsamer als heute.
5. **Lautheit** wie die anderen Stile, −14 bis −15,6 LUFS.
6. **Hörpaare**, mit der NAM-Sammlung und gleich laut: je Spielart zwei Songs, dazu einer ohne und mit Band und Knistern.
7. Unabhängige Durchsicht am Ende.

**Besonders ansehen:** Swing mit Halbtakt-Akkorden, Tempo von Hand auf 140, Drehen an „Band“ während der Song spielt, ein Profil aus LoFi in einem anderen Stil, Export über zwei Kerne.

## Meine Setzungen

Nicht gezählt, sondern gewählt: die Anteile der drei Spielarten, der Rhythmus der Akkorde (die Schleifen halten sie nur aus), der Rimshot-Stock in „verschlafen“, die Klänge je Spielart, die Gewichte der Folgen, die Stärke von Leiern und Knistern. Über sie entscheidet das Hören.
