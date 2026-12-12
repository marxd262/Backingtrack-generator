# Entwurf: Stimmführung der Rhythmusgitarre

Stand 2026-12-10, zweite Fassung (die Stimmführung ist je Song wählbar, über eine eigene Auswahl an der Akkordspur). Ergebnis des Entwurfsgesprächs vom 2026-12-10. **Vom Nutzer freigegeben am 2026-12-10** („passt, schreib den plan“). Der Umsetzungsplan steht in [2026-12-10-gitarren-stimmfuehrung.md](../plans/2026-12-10-gitarren-stimmfuehrung.md). Nichts davon ist gebaut. Zweig `feat/guitar-voice-leading` ab `develop` `1dbe39f`.

Wörter: **Griff** = was die Rhythmusgitarre für einen Akkord greift, als Bund je Saite. **Lage** = wo auf dem Hals der Griff liegt. **Voller Anschlag** = alle Saiten des Griffs. **Teilanschlag** = nur ein Teil davon (`Comping` in `generator.cpp`). **Geführt** = der Griff ist aus dem vorigen entstanden und liegt ihm so nahe wie möglich.

## Warum

Der Nutzer (2026-12-10): „Ich würde gerne voice leading in das akkord spielen einbauen.“ Und: „für mich sind gitarren am interessantesten.“

Heute springt die Rhythmusgitarre bei jedem Akkordwechsel mit dem ganzen Griff. Ein Gitarrist bleibt in einer Lage, lässt gemeinsame Töne liegen und bewegt die übrigen Finger so wenig wie möglich. Das soll man hören.

## Vom Nutzer entschieden

1. 2026-12-10: Es geht um die Gitarre. Tasten und Synths bleiben, wie sie sind.
2. 2026-12-10: Die Griffe kommen aus einem **Generator**, nicht aus einer Tabelle einzelner Griffe.
3. 2026-12-10: Der Generator hat **Regeln**, die sicherstellen, dass ein Griff greifbar und realistisch ist. Seine Worte: „In meiner Vorstellung würde man dem Generator dann die aktuelle Griffform geben und der würde dann daraus eine greifbare Variante erstellen. Die Regeln könnten dann noch weiter ausgereift werden für zusätzliche Einschränkungen.“
4. 2026-12-10: **Weg A** (unten): die hohen Saiten geführt, der Grundton darunter, wo er erreichbar ist.
5. 2026-12-10: „Das Ganze sollte auswählbar sein.“
6. 2026-12-10, aus zwei Wegen (ein Schlagwort im Rack oder ein eigenes Bedienelement an der Gitarrenstimme, das nur mit einer Gitarre erscheint): „eigener Schalter“.
7. 2026-12-11, nach dem Ausprobieren: „ich finde die änderung gut. Die position des schalters aber nicht so. Ich glaube die sollte teil der progression sein.“ Aus zwei Wegen (eine Wahl für den Song im Modul „Folge“ oder eine je Folge A, B, C): „A, neben der Akkordfarbe“. Damit gilt für den Platz der Abschnitt „Die Wahl“ unten in der geänderten Fassung.

Alles andere habe ich festgelegt. Es steht unter „Meine Setzungen“.

## Wie es heute ist (gelesen am 2026-12-10, `develop` `1dbe39f`)

- **Der Griff** (`guitarChord`, `chordVoicing` in `native/core/src/generator.cpp`): je Akkord genau einer, Barré in E-Form (Grundton auf der E-Saite bis zum 4. Bund) oder sonst in A-Form, als Liste von Tonhöhen von tief nach hoch. Eine Akkordart ohne Eintrag bekommt einen Notbehelf (Grundton, darüber die enge Lage). Mit dem Schlagwort `funky` bleiben nur die vier hohen Saiten.
- **Der Anschlag** (`playChords`, `compingOf`): Der volle Griff klingt auf der Eins und am Anfang eines Halbtakt-Akkords zu 85 %, sonst je nach Stil zu 15 bis 40 %. Die übrigen Anschläge sind Teilanschläge:
  - `high` (Funk, Latin, Ballade, Reggae, Country): die drei höchsten Saiten oder die zwei unter der höchsten.
  - `low` und `chug` (Rock): Grundton und Quinte, bei Powerchords der Grundton allein.
  - `boogie` (Shuffle, Slow Blues): Grundton mit Quinte und Sexte im Wechsel.
- **Der Stil** (`profileOf` in `articulation.cpp`): Ein Track ohne passende Schlagworte ist `rock`. „Pop“ gibt es als Stil nicht.
- **Gezupft** (`notesOf` in `playChords`): die Bass-Saite des Griffs und seine drei hohen.
- **Verzierungen** (`chordRules` in `articulation_harmony.cpp`): Sie arbeiten mit Platz und Zahl der Töne im Anschlag, nicht mit dem Grundton. Ein Aufschlag behält die vier höchsten Töne. Der gedämpfte Anschlag (`chuck`) holt sich den Griff selbst über `chordVoicing`.
- **Das Pad** hat schon Stimmführung (`padRules` in `articulation.cpp`), auf Tonhöhen und ohne Griffe. Es ist das Vorbild für das Verhalten nach einer Pause.
- **Das Griffbrett der App** zeigt Leiter und Akkordtöne, nicht den Griff der Rhythmusgitarre.
- **Die Aufgabe einer Schicht** gibt es schon als fertigen Weg vom Bedienelement bis in den Song: `music.json` `layers.<Schicht>.jobs` nennt die Aufgaben (die erste ist der Standard), die Aktion `setJob` setzt `track.jobs.<Schicht>`, `completeJobs` ergänzt den Standard, Profile speichern sie mit den Stimmen, und `jobs-panel.js` baut für jede Schicht mit Aufgaben eine Auswahl in ihr Instrument-Modul, ohne die Schicht zu kennen. Aufgaben haben heute nur Lead und Percussion. Die Akkordspur hat keine; im Knopfraster ihres Moduls ist die zweite Zeile frei (`knob-slots.js`).
- **Ohne Wirkung:** Einen Knopf, den die gewählte Stimme nicht benutzt, meldet der Kern (`derived().usesTimbreField`), und die Seite graut ihn aus.

## Ziele

1. In den Stilen mit Teilanschlag `high` entsteht jeder Griff aus dem vorigen: gemeinsame Töne bleiben auf ihrer Saite, die anderen gehen den kleinsten Weg.
2. Jeder erzeugte Griff besteht alle Regeln. Die Regeln sind eine Liste, die sich um eine Zeile erweitern lässt.
3. Voller Anschlag, Teilanschlag, gezupfte Töne und gedämpfter Anschlag eines Takts kommen aus demselben Griff.
4. Die Stimmführung ist je Song wählbar und standardmäßig aus. Die Wahl wird mit dem Song und in Profilen gespeichert.

## Nicht-Ziele

- Tasten, Synths und das Pad.
- Rock, Shuffle und Slow Blues: Griffe und Anschläge bleiben, auch ihre gezupften Muster.
- Volle Griffe über alle sechs Saiten aus dem Generator (Weg B).
- Den Griff auf dem Griffbrett zeigen.
- Regeln je Stil oder zur Laufzeit umschalten; eine Regeldatei.

## Was nicht passieren darf

- Ein Song, dessen Wahl auf „Barré“ steht, klingt anders als vorher. Das ist jeder bestehende Song: Eingefrorene Ereignisse und eingefrorener Klang bewegen sich nicht.
- Ein Song mit der Wahl „geführt“, aber ohne Gitarre auf der Akkordspur oder in einem der drei unveränderten Stile, klingt anders als mit „Barré“.
- Die Stimmführung würfelt. Sie zieht keine Zufallszahl, damit alle anderen Entscheidungen des Songs bleiben, wie sie sind.
- Ein Akkord bleibt stumm, weil keine Regel einen Griff durchlässt.

## Wege

- **Tabelle:** je Akkordart und Umkehrung ein Griff von Hand. Rund 100 Einträge bei 17 Akkordarten, jeder einzeln zu prüfen; die Suche nach dem nächsten Griff bräuchte es trotzdem. Verworfen (Entscheidung 2).
- **A, gewählt:** Der Generator baut Griffe auf den vier hohen Saiten. Der volle Anschlag nimmt den Grundton darunter dazu, wenn er in der Spanne liegt. Wenige Regeln reichen. Der volle Anschlag hat vier oder fünf Töne statt fünf oder sechs und klingt dadurch dünner als heute.
- **B:** Der Generator baut auch die vollen sechssaitigen Griffe. Voller im Klang, braucht aber Regeln für Fingerzahl, Barré und stumme Saiten in der Mitte und erzeugt mehr seltsame Griffe. B ist A mit mehr Saiten und mehr Regeln und kann später darauf wachsen.

## Der Entwurf

**Die Wahl.** Die Akkordspur bekommt eine Aufgabe mit zwei Werten: `barre` (Standard, wie heute) und `led`. Sie läuft über den vorhandenen Weg der Aufgaben, also ohne neue Aktion, ohne neues Feld und ohne neues Bedienelement: ein Eintrag in `music.json` und die Wörter in `de.js` und `en.js`. Die Auswahl steht im Modul „Folge“ direkt nach der Akkordfarbe (Entscheidung 7; zuerst stand sie in der zweiten Zeile des Knopfrasters im Modul der Akkordspur):

```
FOLGE
 Akkorde   [Am] [F] [C] [G] [+]
 Akkordfarbe [ ◂ Groove ▸ ]   Griffe [ ◂ geführt ▸ ]
 Folgen [1|2|3]   ▶ Anhören: Band | Akkorde
```

Bei 360 px Breite steht „Griffe“ in einer eigenen Zeile unter der Akkordfarbe.

Die Beschriftung ist „Griffe“, die Werte heißen „Barré“ und „geführt“. Die Auswahl erscheint nur, wenn auf der Akkordspur eine Gitarre spielt; das meldet der Kern, wie er heute meldet, welche Knöpfe eine Stimme benutzt. Ihr Hinweistext sagt, dass „geführt“ in Rock, Shuffle und Slow Blues nichts ändert.

**Wo er gilt.** Wahl `led`, Akkordspur mit einer gesampelten Gitarre (`guitarChords`) und Teilanschlag `high`: Funk, Latin, Ballade, Reggae, Country. Sonst bleibt alles beim heutigen Griff.

**Der Griff** ist ein Bund je Saite (E, A, D, G, H, e), eine Saite kann stumm sein. Die Tonhöhen ergeben sich aus Saite und Bund.

**Der Generator** bekommt den vorigen Griff und den nächsten Akkord und gibt den nächsten Griff:

1. Kandidaten: jede Belegung der Saiten D, G, H, e mit je einem Ton des Akkords.
2. Regeln: Ein Kandidat bleibt nur, wenn er alle besteht.
3. Auswahl: Von den übrigen gewinnt der mit dem kleinsten Weg vom vorigen Griff.

**Die Regeln für den Anfang:**

1. Alle vier Saiten klingen, ein Ton je Saite.
2. Der höchste und der tiefste Bund liegen höchstens drei auseinander. Eine leere Saite ist Bund 0 und zählt mit.
3. Kein Bund über dem 12.
4. Jeder Ton des Akkords außer Grundton und reiner Quinte ist enthalten.
5. Mindestens drei verschiedene Töne, bei einem Akkord mit weniger Tönen alle.

**Der Weg** zwischen zwei Griffen ist die Summe der Bundabstände je Saite; die e-Saite zählt doppelt, weil man die oberste Stimme am deutlichsten hört. Bei Gleichstand gewinnt die tiefere Lage (die kleinere Summe der Bünde), danach der Griff mit dem tieferen Bund auf der D-Saite, dann G, H, e.

**Voller Anschlag:** die vier Saiten, dazu der Grundton auf der A-Saite oder, wenn er dort nicht in der Spanne liegt, auf der E-Saite (die A-Saite ist dann stumm). Liegt er auf keiner in der Spanne, klingen nur die vier. Mit `funky` klingen immer nur die vier, wie heute.

**Teilanschlag:** wie heute die drei höchsten Saiten oder die zwei unter der höchsten, jetzt aus dem geführten Griff.

**Gezupft:** wie heute der tiefste Ton des vollen Anschlags und die drei hohen Saiten.

**Gedämpfter Anschlag:** trifft denselben Griff wie der Takt, nicht mehr den Barré-Griff.

**Die Reihenfolge:** Der Griff eines Takts entsteht aus dem des Takts davor, der zweite Akkord eines geteilten Takts aus dem ersten. Am Anfang des Songs und nach jedem Takt, in dem die Akkordspur schweigt, gibt es keinen vorigen Griff: Dann beginnt die Führung in der Lage des heutigen Barré-Griffs.

**Der Ausweg:** Lässt die Regelliste für einen Akkord nichts übrig, klingt der heutige Barré-Griff, und die Führung beginnt danach neu.

## Meine Setzungen

Jede davon kann der Nutzer ändern.

1. Der Geltungsbereich hängt am Teilanschlag `high`, nicht am einzelnen Muster. Gezupfte Muster im Rock bleiben damit beim Barré-Griff.
2. Immer die vier Saiten D, G, H, e und nicht wahlweise drei: So sind die Wege aller Kandidaten vergleichbar.
3. Spanne höchstens drei Bünde Abstand, also vier Bünde breit.
4. Leere Saiten sind erlaubt und zählen in der Spanne mit.
5. Weglassen darf der Griff nur Grundton und reine Quinte.
6. Die e-Saite zählt im Weg doppelt. Eine harte Grenze für ihren Sprung gibt es nicht, weil sie den Ausweg auf den Barré-Griff auslösen könnte, und der springt weiter.
7. Am Übergang vom Ende des Songs zurück zum Anfang wird nicht geführt.
8. Die Regeln sind Funktionen in einer Liste im Code.
9. Der „eigene Schalter“ ist die Auswahl, die Lead und Percussion für ihre Aufgabe schon haben, mit zwei Werten, und kein neuer Kippschalter. Sie ist das Bedienelement des Hauses für „wie spielt diese Schicht“, und ein dritter Wert (Weg B) passt später ohne Umbau hinein.
10. Beschriftung „Griffe“, Werte „Barré“ und „geführt“.
11. Die Auswahl ist ohne Gitarre verborgen. In Rock, Shuffle und Slow Blues bleibt sie sichtbar, obwohl „geführt“ dort nichts ändert; das sagt nur der Hinweistext.
12. Kein Stil und kein gewürfelter Song schaltet „geführt“ von selbst ein.

## Bekannte Grenzen

- Rock ist der Stil jedes Songs ohne passende Schlagworte. In solchen Songs ändert „geführt“ nichts.
- Der volle Anschlag ist dünner als heute (vier oder fünf Töne).
- Über eine lange Folge kann die Lage wandern; begrenzt wird sie nur durch Bund 0 und 12. Wenn das beim Hören stört, ist „zieht zur Ausgangslage zurück“ eine weitere Zeile im Weg.
- Ob ein Griff bequem ist (Fingerzahl, Barré), prüft keine Regel. Auf vier benachbarten Saiten mit vier Bünden Spanne ist jeder Griff mit vier Fingern greifbar.

## Prüfen

1. **Regeln:** Für alle 17 Akkordarten auf allen 12 Grundtönen, aus jeder Lage als vorigem Griff, besteht der erzeugte Griff jede Regel. Einen Griff gibt es für alle außer F5 und F#5 (Powerchords); dort greift der Ausweg.
2. **Führung:** Am – F – C – G ergibt `xx2210`, `xx3211`, `xx2010`, `xx0003`; Em7 – A7 – Dmaj7 – Bm7b5 ergibt `xx0000`, `xx2020`, `xx0222`, `xx0231`.

Die Regeln sind am 2026-12-10 mit einem Wegwerf-Skript durchgerechnet (nicht im Repo), über 480 gewürfelte Folgen aus je acht Stufenakkorden in allen zwölf Dur-Tonarten, gegen die vier hohen Saiten der Barré-Griffe:

| | geführt | Barré |
|---|---|---|
| Bünde Bewegung je Wechsel, Dreiklänge | 4,7 | 10,2 |
| Bünde Bewegung je Wechsel, Septakkorde | 3,3 | 10,3 |
| Sprung der obersten Stimme, Dreiklänge | 1,1 | 2,4 |
| Saiten, die liegen bleiben, Dreiklänge | 1,3 | 0,5 |

Eine Spanne von vier Bünden Abstand gäbe auch F5 und F#5 einen Griff und ändert die Zahlen kaum (4,5 statt 4,7).
3. **Ein Takt, ein Griff:** In einem geführten Track ist jeder Ton der Akkordspur eines Takts (voll, Teil, gezupft, gedämpft) ein Ton des Griffs dieses Takts.
4. **Unverändert:** Kein eingefrorenes Ereignis und kein eingefrorener Klangwert bewegt sich (`btg_parity_tests`, `node native/tools/sound-compare.mjs`), weil kein bestehender Track `led` trägt.
5. **Ohne Wirkung:** Ein Track mit `led` und Tasten, und einer mit `led` im Rock, ergeben dieselben Ereignisse wie mit `barre`.
6. **Eingefrorene Logik:** Die neue Aufgabe erscheint in jedem ergänzten Track (`completeJobs`). Die eingefrorenen Werte der Logik-Funktionen, die Aufgaben ausgeben, bewegen sich deshalb, und nur um diesen einen Eintrag. Vor `--accept` an einer Stichprobe mit `--show` zeigen, im Commit die Funktionen nennen.
7. **Bedienung:** Die Auswahl erscheint mit einer Gitarre und verschwindet mit Tasten; eine Wahl kommt im Song an und übersteht Speichern und Laden eines Profils.
8. **Nach Gehör:** je geführtem Stil ein Hörpaar „Barré“ gegen „geführt“ für den Nutzer. Sein Urteil entscheidet; die Paare werden nach der Abnahme gelöscht.

## Dem Bau überlassen

- Wo der Code steht (bei `guitarChord` oder in einer eigenen Datei) und wie die Griffe eines Songs zu `playChords` und zum gedämpften Anschlag kommen.
- Wie „in der Lage des heutigen Barré-Griffs“ am Anfang genau bestimmt wird.
- Die Namen im Code, auch der des Felds, mit dem der Kern „Gitarre auf der Akkordspur“ meldet.
- Die Einträge in `native/PROTOKOLL.md` und `native/UEBERGABE.md`.
