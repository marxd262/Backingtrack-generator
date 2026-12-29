# Entwurf: Stil „Metal“

Stand 2026-12-28. **Freigegeben vom Nutzer am 2026-12-28**, mit Weg B (gedoppelte Rhythmusgitarre); gebaut und nach dem Hören abgenommen am 2026-12-29. Bauplan: [2026-12-28-metal.md](../plans/2026-12-28-metal.md). Vorbilder im Aufbau: [LoFi](2026-12-28-lofi-design.md) und [Rock, Hard Rock, Pop-Punk](2026-12-24-band-rock-design.md).

**Spielart** = eine von mehreren Weisen, einen Stil zu spielen; ein Song hat genau eine. **Grundton des Riffs** = der tiefe, abgedämpfte Ton, der immer wiederkehrt. **Akzent** = ein offener Ton oder Powerchord dazwischen. **Galopp** = eine Achtel und zwei Sechzehntel je Schlag. **Halbes Tempo** = die Snare kommt nur auf der 3.

## Ziel

Ein dreizehnter Stil: enge, abgedämpfte Riffs auf einem tiefen Ton, die Kick fest auf der Gitarre, der Bass spielt dasselbe eine Oktave tiefer. Die Mitte des Klangbilds bleibt frei für die eigene Solo-Gitarre. Der Nutzer muss seine Gitarre dafür nicht umstimmen.

Der Stil muss sich klar von Hard Rock unterscheiden. Dort bewegen sich Akkorde, hier bewegt sich ein Riff über einem Ton, der stehen bleibt.

Kein Ziel: ein fertiger Metal-Song zum Hören. Es bleibt ein Song zum Mitspielen.

## Was gezählt ist

117 Metal-Songs von 18 Künstlern aus Lakh MIDI, verglichen mit 254 Hardrock-Songs von 34 Künstlern. Jeder Künstler zählt gleich viel (Skripte `metal_band.py`, `metal_riff.py`, `metal_more.py` in `C:\dev\song-study`).

**Grenze:** 55 der 117 Songs sind von Metallica, 16 von Korn, die übrigen Künstler haben 1 bis 8. Die Songs stammen aus der Zeit von etwa 1980 bis kurz nach 2000. Moderner Metalcore, Djent und Death Metal fehlen. Dafür stehen unten nur Anleitungen aus dem Netz.

| | Metal | Hard Rock |
|---|---|---|
| Tempo (10/50/90 %) | 92 / 120 / 186 | 82 / 124 / 167 |
| Gitarrenschläge je Takt | 7,0 | 4,4 |
| Nächster Takt auf demselben tiefen Ton | 63 % | 31 % |
| Vier Takte auf einem einzigen tiefen Ton | 42 % | 15 % |
| Takte mit Sechzehnteln in der Gitarre | 28 % | 12 % |
| Songs mit Galopp in mindestens jedem fünften Takt | 21 % | 6 % |
| Songs mit halbem Tempo in mindestens jedem vierten Takt | 19 % | 8 % |
| Bass schlägt mit der Gitarre an | 56 % der Takte, davon 80 % auf demselben Ton | 35 % der Takte |
| Kick auf einem Gitarrenschlag | 71 % | 64 % |
| Kicks je Takt | 4,4 | 3,3 |
| Zweite verzerrte Gitarre mit denselben Schlägen | 67 % der Takte | 34 % |
| Tiefster Gitarrenton unter dem E | rund 50 % der Songs | rund 14 % |
| Songs mit acht Takten Doppel-Bassdrum am Stück | 9 % | 0 % |
| Fills | 3 % der Takte | 3 % |

**Der Riff im Einzelnen:**

- Knapp drei Akzente je Takt (10/90 %: 0,5 und 6). Die Hälfte aller Schläge liegt auf dem Grundton.
- Akzente liegen am häufigsten einen Ganzton (20 %), eine kleine Terz (16 %) oder eine Oktave (16 %) darüber, dann Quinte (11 %), Halbton (10 %), Quarte (9 %) und Tritonus (7 %). Halbton und Tritonus sind das, was Metal von Hard Rock trennt (dort 4 % und 1 %).
- Akzente kommen eher spät im Takt: am häufigsten auf der 4 und auf „4 und“. Von den vier Zählzeiten trägt die 1 am seltensten einen.
- Der Riff wiederholt sich nach vier Takten (49 %) oder nach zwei (38 %), selten nach einem (10 %).
- Selbst in Sechzehnteln schlägt die Gitarre höchstens rund zehnmal je Sekunde an.

**Ganze Songs nach Art der Gitarre:** Figur mit Pausen 33 % (Mitte 140 BPM), Galopp 21 % (124), halbes Tempo 17 % (161), durchgehend Sechzehntel 14 % (96), klingende Akkorde 7 %, durchgehend Achtel 8 % (104). Halbes Tempo bei 161 und Sechzehntel bei 96 fühlen sich fast gleich an: ein schwerer, langsamer Schlag mit schneller Gitarre. Zusammen sind das 31 %.

**Aus dem Netz:**

- Der Galopp gilt als typisch, auf Gitarre, Bass und Schlagzeug ([Wikipedia](https://www.Wikipedia.com/wiki/Heavy_metal_gallop), [Guitar World](https://www.guitarworld.com/lessons/gallop-rhythms-heavy-metal-guitar-part-1)).
- Thrash-Riffs liegen bei 175 bis 220 BPM, nur mit Abschlägen gespielt ([Premier Guitar](https://www.premierguitar.com/lessons/cram-session-thrash-metal-rhythms)).
- Breakdowns stehen im halben Tempo, Thrash braucht meist die Doppel-Bassdrum ([Drumeo](https://www.drumeo.com/beat/?p=25665)).
- Rhythmusgitarren werden zweimal eingespielt und ganz nach links und rechts gelegt, der Bass bleibt in der Mitte ([Sound on Sound](https://www.soundonsound.com/techniques/mixing-metal), [Nail The Mix](https://www.nailthemix.com/panning)).
- Backingtracks für Metal stehen oft einfach auf einem durchlaufenden tiefen Ton ([LickLibrary](https://www.licklibrary.com/learn/backing-tracks/danny-gill/extremely-heavy-drop-a-metal-guitar-backing-track)).

## Drei Wege

| | was | Vorteil | Nachteil |
|---|---|---|---|
| A | nur Noten: Riffs, Spielarten, vorhandene Klänge, eine Gitarre | klein, keine Änderung am Klang | eine Gitarre in der Mitte klingt dünn und steht der eigenen Gitarre im Weg |
| **B** | A und eine **gedoppelte Rhythmusgitarre**, links und rechts | klingt breit, die Mitte ist frei, geht in jedem Stil | ein weiterer Verstärker rechnet mit |
| C | B und echte Aufnahmen abgedämpfter tiefer Töne | am nächsten am Vorbild | Suche, Lizenz, Einpegeln, größerer Download |

**Empfehlung: B.** Das Abdämpfen rechnet die App heute selbst: Der Ton wird dunkler und klingt schneller aus. Ob das im tiefen Riff reicht, entscheidet das Hören. Für C gibt es eine mögliche Quelle: eine siebensaitige Gitarre, laut ihrer Seite gemeinfrei (CC0), mit abgedämpften Powerchords ([Carbonthief](https://files.renoise.com/forum/downloads/Instruments/Carbonthief-Seven_String_Guitar/description.html)). Umfang, Dateiformat und Qualität sind nicht geprüft.

## Klang

- **Gedoppelte Gitarre:** Dieselben Noten werden ein zweites Mal gespielt, mit der jeweils anderen Aufnahme des Tons (es gibt zwei je Ton und Stärke), wenige Millisekunden versetzt und durch einen eigenen Verstärker. Eine Gitarre links, eine rechts.
- **Schalter „Gedoppelt“** bei der Akkordspur. In Metal steht er an, in allen anderen Stilen aus. Er wirkt nur, wenn dort eine Gitarre spielt. Ist er aus, klingt jeder bisherige Song bitgleich wie heute.
- **Tiefe Lage:** Der Grundton des Riffs liegt zwischen C2 und H2, je nach Tonart. Die tiefste Aufnahme der Gitarre ist das E2; darunter wird sie um höchstens vier Halbtöne heruntergestimmt. Der Bass liegt eine Oktave darunter, bis C1. Beides gilt nur in diesem Stil.
- **Nicht schrill:** Verstärker `metal` für die Gitarre, mit weniger Höhen als sein heutiger Startwert, falls die Messung über Hard Rock liegt. Der Bass läuft über `bassdrive`.
- **Schlagzeug:** das Rock-Kit mit Raum (`muldjord`). **Bass:** mit Plektrum. **Akkordfarbe:** Powerchords. **Pad und Lead aus:** Der Platz gehört dem Nutzer.

## Regeln

`band: 9` ist der Plan dieses Stils, in einer neuen Datei `band_metal.cpp`: in 4/4 mit jedem Schlagwort.

**Der Riff:**

- Der Grundton ist der Grundton des Akkords, abgedämpft. Wechselt der Akkord, wandert der Riff mit.
- Zwei bis drei Akzente je Takt, offen, meist spät im Takt, als Powerchord oder einzelner Ton.
- Akzente nehmen nur Töne aus der Skala des Songs. Griffbrett und Skala in der App stimmen dadurch weiter. Halbton und Tritonus kommen vor, wo die Skala sie enthält, zum Beispiel in Phrygisch.
- Ein Riff ist zwei Takte lang, der zweite Takt antwortet auf den ersten. Er bleibt in allen Strophen gleich.
- Der Bass spielt den Riff eine Oktave tiefer mit.
- Mindestens 70 % der Kicks liegen auf einem Schlag der Gitarre.
- Nie mehr als elf Gitarrenschläge je Sekunde. Ist das Tempo von Hand höher gestellt, werden aus Sechzehnteln Achtel.

**Vier Spielarten:**

| | Riff (30 %) | Groove (30 %) | Galopp (20 %) | Thrash (20 %) |
|---|---|---|---|---|
| Tempo | 136 (112 bis 160) | 160 (136 bis 188), gefühlt die Hälfte | 124 (104 bis 144) | 176 (160 bis 196) |
| Gitarre | Figur aus Achteln und Pausen, einzelne Sechzehntel | schwere Schläge mit Pausen oder durchlaufende Achtel | Achtel und zwei Sechzehntel, Akzente statt einzelner Schläge | durchlaufende Achtel in Abschlägen |
| Snare | 2 und 4 | nur auf der 3 | 2 und 4 | 2 und 4 |
| Kick | auf den Schlägen der Gitarre | auf der Gitarre, rund drei je Takt | mit dem Galopp | Achtel, in manchen Refrains Doppel-Bassdrum |
| Zeit in der Strophe | Hi-Hat, halb offen | Hi-Hat oder Crash in Vierteln | Hi-Hat, geschlossen | Hi-Hat in Achteln |

**Über den Song:**

- **Intro:** die Gitarre allein, dann kommt die Band dazu.
- **Strophe:** der Riff.
- **Refrain:** Powerchords klingen aus und folgen den Akkorden, Crash in Vierteln.
- **Bridge:** in etwa jedem dritten Song ein Breakdown im halben Tempo mit dem Riff (außer bei Groove, der steht schon im halben Tempo).
- Höchstens sechs Beckenschläge je Sekunde. Fills selten, am Ende eines Teils.

**Andere Instrumente:** Wählt der Nutzer Tasten statt Gitarre, spielen sie nur die offenen Schläge und lassen die abgedämpften weg. So machen sie es schon heute.

## Akkorde

- **Neue Folgen**, nur für Metal, die lange auf der I bleiben: in Moll i–i–i–VII, i–i–VI–VII und i–i–III–VII, in Phrygisch i–i–i–II. Dazu die vorhandenen, in denen die i mindestens die Hälfte ausmacht. Andere Stile würfeln wie bisher.
- **Tonart und Skala** werden gewürfelt wie in jedem Stil. Dur ist in Metal selten, aber eine Vorliebe je Stil kennt das Würfeln nicht. In Dur entsteht deshalb ein heller, eher klassischer Metal-Song.

## Nicht dabei

- Blastbeats, Black Metal und Death Metal, krumme Takte.
- Zweistimmige Leadgitarren und Soli.
- Echte Aufnahmen abgedämpfter Töne (Weg C).
- Eigene Regeln für 3/4 und 6/8: Dort spielt das allgemeine Muster mit den Klängen dieses Stils.

Der Hinweistext von Hardrock nennt heute „Black Sabbath und Metallica“. Metallica wandert zu Metal.

## Prüfen

1. **Gespielte Noten, nicht nur der Plan:** Anteile der Spielarten, Grundton und Akzente, Kick und Bass auf der Gitarre, höchstens elf Schläge je Sekunde. Alle Akzente in der Skala, in jeder Skala und allen zwölf Tonarten.
2. **Bisheriges bleibt gleich:** Ohne den Schalter ist der Ton aller zwölf Stile bitgleich, die Notentexte auch (bis auf den Hinweis bei Hardrock).
3. **Nicht schriller als Hard Rock:** Höhenanteil gemessen, je Spielart.
4. **Tempo der App:** Ein Hardrock-Song braucht beim Spielen heute 4,5 % eines Prozessorkerns, beide Verstärker eingerechnet. Metal soll unter 8 % bleiben. Der Stilwechsel darf nicht langsamer werden als heute.
5. **Lautheit** wie die anderen Stile, −14 bis −15,6 LUFS.
6. **Hörpaare**, mit der NAM-Sammlung und gleich laut: je Spielart zwei Songs, dazu einer mit einfacher und gedoppelter Gitarre.
7. Unabhängige Durchsicht am Ende.

**Besonders ansehen:** Riffs bei zwei Akkorden je Takt, Tempo von Hand auf 200, Tasten statt Gitarre, Schlagzeug aus, „Gedoppelt“ umschalten während der Song spielt, Export über zwei Kerne.

## Meine Setzungen

Nicht gezählt, sondern gewählt: der Anteil von Thrash (die Zählung gibt eher 10 % her, die Anleitungen nennen ihn als Kern des Stils; die anderen drei sind nach der Zählung gerundet), dass der Riff zwei statt vier Takte lang ist, der Breakdown in jedem dritten Song, das Intro mit der Gitarre allein, die Folgen und ihre Gewichte, der Versatz der zweiten Gitarre und die Grenze von 8 %. Über den Klang entscheidet das Hören.
