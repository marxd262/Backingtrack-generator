# Entwurf: Mehrstimmiger Model D für Akkorde und Pad, dazu drei Spielweisen des Pads

Stand 2026-12-25. **Freigegeben vom Nutzer am 2026-12-25**, gebaut ist noch nichts. Zweig `feat/poly-synth-drone` ab `develop` `63a74f1`. Baut auf dem [Synth nach Model-D-Art](2026-12-20-synth-model-d-design.md) auf, der bisher nur Bass und Lead spielt und dort „mehrere Stimmen gleichzeitig“ als eigenen Schritt danach nennt, und auf den [Spielweisen der Tasten](2026-12-24-band-keys-design.md).

Wörter: **Fläche** = das Pad hält wechselnde Akkordtöne, wie heute. **Drohne** = ein langer tiefer Ton. **Reiben** = zwei Töne im Abstand eines Halbtons (auch über Oktaven). **Legato** = ein Ton geht in den nächsten über, ohne neu anzuschlagen. **Glide** = die Tonhöhe gleitet dabei hinüber.

## Warum

Der Nutzer am 2026-12-25: „hatte es einen grund das es den model d nicht bei chords gibt?“, dann zum Behringer Poly D: „wäre sowas sinnig/nutzbar? eine variante mit drohnen und co haben wir noch garnicht“, und zum Weg: „es gibt ja auch die möglichkeit drohnen im hintergrund zu haben (pad) und dann bas und chords drüber zu legen. und somit andere synth sounds zu ermöglichen“. Zur Art der Drohne: „wenn ich mir online synth folgen anhöre haben die auch häufig eine drohne die den akkorden folgt aber ein oder zwei oktaven tiefer“.

Er will also Synth-Songs, in denen jede Schicht ihren eigenen Synth-Klang hat, mit einer Drohne darunter, über die man improvisieren kann.

## Was heute ist

1. **Der Model D spielt einen Ton.** Deshalb gibt es ihn nur für Bass und Lead.
2. **Das Pad hat eine einzige aktuelle Stimme**, den klassischen Synth. Streicher und warmes Pad sind als `[legacy]` markiert.
3. **Das Pad schweigt in der Strophe.** Es spielt in Intro, Aufbau, Refrain, Bridge, Break und Outro.
4. **Es gibt keine liegenden Grundtöne**, in keiner Schicht.
5. **Der Model D kostet mehr als angenommen:** gemessen 2,8 % eines Prozessorkerns je Synth. Der alte Entwurf schätzte unter 1 %.
6. **Eine liegende Drohne passt gut zu unseren Songs.** Gezählt an 360 gewürfelten Songs (40 je Stil, alle in Moll, 4.573 Akkorde):

| Liegender Ton | Harte Reibung: ein Akkordton liegt einen Halbton darüber | Weiche Reibung: ein Akkordton liegt einen Halbton darunter |
|---|---|---|
| Grundton der Tonart | 0 % der Akkorde | 9,5 % (59 % der Songs, meist die V. Stufe) |
| Quinte der Tonart | 25 % | 0 % |

## Ziele

- Akkorde und Pad können den Model D spielen, mit eigenen Presets, Fenster, Schnellreglern und eigenen gespeicherten Klängen wie Bass und Lead.
- Das Pad hat drei Spielweisen zur Wahl, in allen neun Stilen und mit jeder Pad-Stimme.
- Bass, Akkorde und Drohne bleiben getrennt hörbar, und in den Mitten bleibt Platz für ein Solo.

## Nicht-Ziele

- **Kein Sequencer und kein Arpeggiator in diesem Plan.** Arpeggio und Sequenz kommen auf Wunsch des Nutzers als eigener Schritt danach.
- **Kein eigener Stil „Drone“.** Erst hören, ob die Drohne im Pad reicht.
- **Keine Verzerrung wie am Poly D.** Der Mischer hat einen Drive.
- **Kein Nachbau der Poly-D-Front** und kein Markenname. Der Synth heißt weiter „Synth (Model D)“.
- Keine Änderung an Bass, Schlagzeug, Lead und Akkordfiguren.

## Was nicht passieren darf

- Gespeicherte Songs klingen anders.
- Bass oder Lead mit Model D klingen anders als vorher.
- Es wird unten matschig, oder die Drohne deckt die Gitarre des Spielers zu.
- Die Drohne reißt Löcher, wo sie tragen soll.

## Wege

| Weg | Rechenzeit je Schicht | Für | Gegen |
|---|---|---|---|
| **A. Vier Töne durch einen Filter**, wie am Poly D (empfohlen) | 4,1 % | klingt als ein Instrument, billig | der Filter bewegt sich für alle Töne zusammen |
| B. Vier ganze Model D | 11,3 % | jeder Ton völlig frei | Akkorde und Pad zusammen 23 % eines Kerns, dazu Bass und Lead |
| C. Den klassischen Synth ausbauen | nicht gemessen | kein neuer Baustein | kein Leiterfilter, also nicht der gewünschte Klang |

A kostet für Akkorde und Pad zusammen rund 8 %. Gemessen mit einem Testprogramm auf dem Rechner des Nutzers bei 48 kHz, A als Hochrechnung mit vierfachem Oszillatorteil.

## Runde 1: der mehrstimmige Synth

**Aufbau.**
- **Je Ton:** drei Oszillatoren, Tonhöhe mit Glide, Anschlagstärke und eine eigene Lautstärke-Hüllkurve.
- **Gemeinsam:** Rauschen, Drive, Filter, Filter-Hüllkurve, Modulation und Lautstärke.

Die eigene Lautstärke je Ton weicht vom Poly D ab. Sonst würde bei gebrochenen Akkorden jeder neue Ton die noch klingenden mit anheben.

**Regeln.**
1. **Höchstens vier Töne.** Hat der Griff mehr, fallen zuerst Oktav-Verdopplungen weg, dann die Quinte. Das regelt der Generator beim Schreiben der Noten.
2. **Filter-Hüllkurve:** Bei Akkorden startet sie mit jedem Anschlag neu. Beim Pad nur, wenn kein Ton liegen bleibt.
3. **Glide:** Jeder Ton gleitet vom nächstgelegenen Ton des alten Akkords, gemeinsame Töne bleiben stehen.
4. **Tastaturverfolgung des Filters:** nach dem tiefsten klingenden Ton.
5. **Chorus:** neuer Wert der Front, 0 bis 10, nur bei Akkorden und Pad. Er nutzt den Chorus, den jede Schicht schon hat. Steht auch der Effektregler der Schicht auf Chorus, zählt der höhere Wert.
6. **Kein Amp** hinter dem Synth, wie bei Klavier und Orgel.

**Was der Synth spielt.** Unter den Akkorden gilt er als „Synth“ und bekommt damit die vorhandenen Synth-Spielweisen der Tasten: Riff, gebrochene Akkorde, Funk-Akkorde, Liegen, im Reggae den Skank. Neue Figuren gibt es nicht.

**Presets** (Namen vorläufig), je fünf:
- **Akkorde:** Blech, Zupf-Akkord, Weiche Tasten, Funk-Stich, Rechteck-Orgel.
- **Pad:** Warme Fläche, Dunkle Fläche, Luftige Fläche, Tiefe Drohne, Wandernde Drohne.

Das wandernde Filter ist ein Preset-Wert: Der LFO des Synths kann das Filter schon bewegen, am langsamsten in 5 Sekunden je Durchgang. Alle Presets werden mit dem vorhandenen Werkzeug auf gleiche Lautheit gestellt.

**Oberfläche.** Das Fenster bekommt zu Bass und Lead die Reiter Akkorde und Pad. Schnellregler im Modul: Akkorde Cutoff, Emphasis, Kontur; Pad Cutoff, Emphasis, Chorus.

**Automatische Wahl durch den Stil** (dieselbe Regel wie bei Bass und Lead, eine Wahl von Hand gilt bis zum nächsten Stil):

| Stil | Akkorde | Pad |
|---|---|---|
| Funk | 10 % | 20 % |
| Psychedelic | 15 % | 35 % |
| Dreamy | 20 % | 35 % |
| alle anderen | 0 % | 0 % |

## Runde 2: die drei Spielweisen des Pads

Die Wahl steht im Modul des Pads, an derselben Stelle wie „Lead-Aufgabe“ und „Percussion-Part“ in ihren Modulen:

1. **Fläche** (Voreinstellung): wie heute, Note für Note.
2. **Drohne, folgt den Akkorden:** der Grundton jedes Akkords, auch bei zwei Akkorden im Takt.
3. **Drohne, bleibt liegen:** Grundton und leiser die Quinte der Tonart.

**Regeln der Drohne.**
1. **Lage:** Mit Bass liegt der tiefste Ton zwischen A2 und G♯3 (geändert 2026-12-26: von E2 an wurde der Mix unter 120 Hz bis zu 4 dB lauter). Ist die Bass-Spur aus, liegt er tiefer, zwischen E1 und D♯2, und übernimmt dessen Rolle. Das gilt für den ganzen Song und ändert sich, wenn man den Bass aus- oder einschaltet.
2. **Durchgehend:** Die Drohne spielt auch in der Strophe, dort 3 dB leiser. Pausen, die der Bandplan dem Pad gibt, spielt sie nicht mit. Ein Stopp der ganzen Band gilt auch für sie.
3. **Übergang:** Mit dem Model D gleitet sie legato zum nächsten Ton. Andere Stimmen schlagen beim Wechsel neu an.
4. **Reibung, nur „bleibt liegen“:** Reibt die Quinte hart, setzt sie für diesen Akkord aus. Der Grundton bleibt immer liegen und wird leiser (6 dB), solange er reibt.
5. **Weites Pad:** Mit den Schlagworten für ein weites Pad kommt bei „folgt den Akkorden“ leise die Oktave darüber dazu.
6. **Springen im Song:** Die Drohne ist spätestens einen Takt nach dem Sprung wieder da.

**Automatische Wahl:** Würfeln Psychedelic oder Dreamy dem Pad den Model D, spielt er in 40 % der Fälle „Drohne, folgt den Akkorden“ mit einem der beiden Drohnen-Presets. Das sind rund 14 % ihrer Songs. „Bleibt liegen“ wählt nur der Nutzer. Wer die Spielweise von Hand wählt, behält sie bis zum nächsten Stil.

**Gespeicherte Songs und Profile** ohne die neue Angabe spielen die Fläche. Ein Profil nimmt die Spielweise wie die anderen Aufgaben im Teil „Stimmen“ mit.

## In zwei Runden

Erst der Synth, dann die Spielweisen, mit Hörpaaren nach jeder Runde. Runde 1 ist für sich nutzbar. Die Hörpaare laufen mit den NAM-Profilen des Nutzers und gleich laut:
- **Runde 1, sechs Paare:** klassischer Synth gegen Model D, je drei für Akkorde und Pad.
- **Runde 2, sechs Paare:** derselbe Song mit Fläche und mit Drohne. Beide Drohnen kommen vor, zwei Paare ohne Bass und eines mit der V. Stufe über dem liegenden Grundton.

## Woran wir merken, dass es stimmt

1. Bass und Lead mit Model D sind Sample für Sample gleich wie vorher, und 900 ältere Songs haben dieselben Noten.
2. Vier Töne gleichzeitig: jeder auf 1 Cent genau, Aliasing nicht stärker als beim einstimmigen Synth, kein Knacken, wenn ein Ton kommt oder geht.
3. Akkorde und Pad zusammen kosten höchstens 10 % eines Kerns.
4. Drohne und Akkorde zusammen sind zwischen 300 Hz und 3 kHz höchstens 1 dB lauter als Fläche und Akkorde.
5. Mit Bass wird es unter 120 Hz durch die Drohne höchstens 1 dB lauter.
6. Die Quinte der Drohne reibt nie hart, und der Grundton reibt nur leise: in 360 gewürfelten Songs, in Dur und in Phrygisch (dort liegt die II. Stufe einen Halbton über dem Grundton).
7. Außer bei Stopps der ganzen Band hat die Drohne keine Lücke.
8. Der Song klingt beim Abspielen und beim Export gleich.

## Meine Setzungen

Nicht vom Nutzer entschieden, bitte beim Lesen prüfen:
- **Der Grundton setzt nie aus.** Angekündigt war, dass jeder reibende Ton aussetzt. Nach der Zählung hätte die Drohne dann in 59 % der Songs Löcher, und ein Grundton unter der V. Stufe ist als Orgelpunkt üblich.
- Die Drohne spielt auch in der Strophe.
- Eigene Lautstärke je Ton statt der gemeinsamen des Poly D.
- Alle Wahrscheinlichkeiten der automatischen Wahl und die Namen der Presets.
- Kein Schalter für die Quinte: „bleibt liegen“ hat sie, „folgt den Akkorden“ nicht.

## Risiken

- **Gebrochene Akkorde durch einen gemeinsamen Filter** können unruhig klingen. Das zeigt erst das Hören. Ausweg: Bei dieser Spielweise startet die Filter-Hüllkurve nur einmal je Takt.
- **Die tiefe Drohne ohne Bass** ist auf kleinen Lautsprechern kaum zu hören, wenn das Preset wenig Obertöne hat.
- **Fünf Sekunden** für einen Durchgang des Filters können für eine Drohne zu schnell sein. Dann bekommt der LFO nach unten mehr Spielraum.
- **Presets entstehen nach Messwerten.** Ob sie gut klingen, entscheidet der Nutzer.

## Was dem Bauenden überlassen bleibt

- Ob der vorhandene Baustein bis zu vier Töne lernt oder ein zweiter daneben entsteht. Bedingung ist Punkt 1 der Prüfliste.
- Wie die Noten der Drohne geschrieben werden, damit Legato und das Springen im Song beide stimmen.
- Die Werte der Presets, die Feldnamen und die Texte der Oberfläche auf Deutsch und Englisch.
