# Schrille Amps und stumme Synth-Bässe

Stand 2026-12-23, Zweig `fix/harsh-amps-synth-bass`. Auftrag: „ja, setz alle vier um und mach hörpaare“.

## Anlass

Das Hörurteil des Nutzers: „Vieles klingt sehr schrill“, gemeint ist „nicht laut sondern ein hoher aggresiver ton. im funk gefühlt fast kreischend. ich habe dann den drive im amp runter gedreht das hat geholfen“. Und beim Model D: „töne kaum zu hören […] weil sie so kurz waren“.

Gemessen (Skripte und Zahlen in `.superpowers/klang-2026-12-23`, nicht in Git), gegen 29 aus echten Backingtracks getrennte Gitarren:

- Zwei der vier Clean-Profile des Nutzers sind im Funk schärfer als die echten Gitarren (Schärfe 1,31 und 1,32, echt im Mittel 1,13). Das eine (Engelic Clean) verzerrt schon in der Mittelstellung, das andere (Roland JC-120) ist von sich aus so hell.
- Ein NAM-Amp machte die Akkordgitarre 0 bis 12,6 LU lauter als ohne Amp. Der Abgleich maß bei −18 dBFS und ungewichtet, unsere Gitarren kommen aber mit −25 bis −33 dBFS an, und ein verzerrender Amp hebt leise Töne an.
- Hüpf-Bass und Druck-Bass liegen auf kurzen Tönen 12 und 19 LU unter dem Fingerbass: Ihr Filter ist da noch zu oder schon wieder zu. Der Pegelabgleich der Presets sah das nicht, weil er unhörbaren Tiefbass voll mitzählte.

## Wege

1. **Startwerte der Regler je Profil, gemessen beim Einlesen (gewählt).** Der Nutzer sieht, was die App tut, und kann es ändern. Gespeicherte Songs und Regler von Hand bleiben, wie sie sind.
2. **Eine unsichtbare Eichung im Player** (die Mitte bedeutet je Profil etwas anderes). Weniger Code, aber von Hand gestellte Regler und gespeicherte Songs klängen anders.
3. **Ein fester Höhen-Dämpfer für alle Amps.** Einfach, macht aber auch die 27 Profile dumpfer, an denen nichts auszusetzen ist.

## Was gebaut ist

**Drive.** Beim Einlesen eines Profils misst die App mit einem gitarrenähnlichen Prüfsignal den höchsten Drive, bei dem es noch sauber spielt, auch mit den lautesten Gitarren (`namSound`, höchstens −24 dB, in Schritten von 3). „Sauber“ heißt: Was der Amp gegenüber seinem eigenen leisen Klang dazutut, bleibt unter −12 dB. Nur Profile mit dem Klang-Tag „Clean“ starten dort.

**Höhen.** Derselbe Durchlauf misst den Anteil von 4 bis 7 kHz. Liegt er mehr als 3,5 dB über dem Üblichen (−17 dB bei Clean, Warm, Chime und Crunch, −14 dB bei Drive, High Gain und Fuzz), startet der Regler „Höhen“ entsprechend tiefer. Von den 31 Profilen des Nutzers betrifft das zwei: Roland JC-120 (Höhen 14 %) und SD-1 + Big Muff (28 %); beim Drive eines: Engelic Clean (19 %).

**Regler von Hand.** Beim Wechsel des Profils folgen Drive und Höhen nur, solange sie dort stehen, wo sie mit dem Profil davor gestartet sind (`amps[layer].start`, wo das nicht die Mitte ist). Ein von Hand gestellter Regler bleibt über alle Profile. Songs von vorher kennen keinen Startwert, für sie gilt die Mitte: Der Song selbst behält seine Regler, die nächste Variante startet mit den neuen. Der Doppelklick auf den Knopf führt zum Startwert. Der Bass, Profile ohne Klang-Tag und die eingebauten Presets starten immer in der Mitte.

**Lautstärke.** Jeder Amp an Akkorden und Lead spielt die Stimme so laut, wie sie ohne Amp wäre, gehörrichtig gewichtet (K-Kurve, ITU-R BS.1770) und beim Pegel, mit dem gerade diese Stimme am Amp ankommt (`sound.json` `amps.level`). Das gilt für NAM-Profile und Presets und bei jeder Stellung von Drive; bei NAM-Profilen auch für die Höhen.

Der Bass ist ausgenommen, er behält genau den Abgleich von vorher (Effektivwert bei −18 dBFS). In der Grundstellung spielt die Hälfte seines Signals trocken neben dem Amp, und beide löschen sich zum Teil aus. Mit der neuen Rechnung wäre er deshalb 2 bis 5 LU leiser geworden, und er lag gegen das Schlagzeug schon richtig (−3,7 bis +1,2 LU, echte Tracks im Mittel +0,4, 10 bis 90 % von −3,3 bis 4,0).

**Synth-Bässe.** Druck-Bass: Cutoff 1, Contour 8, Filter-Decay 120 ms (vorher −3, 5, 30). Hüpf-Bass: Cutoff 0, Filter-Attack 60 ms, Decay 200 ms, Sustain 3 (vorher −4, 500, 10, 2). Alle acht Bässe sind gehörrichtig auf den Fingerbass abgeglichen, je Stil einzeln gemessen und gemittelt. Die Leads bleiben unverändert.

## Nicht gebaut

- Ein Hinweis in der Oberfläche, warum ein Regler nicht in der Mitte startet.
- Zusammenspiel der Band und eigene Spielweise je Instrument: eigener Entwurf, erst auf sein Wort.
