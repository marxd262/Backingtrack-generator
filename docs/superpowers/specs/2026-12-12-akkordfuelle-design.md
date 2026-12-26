# Entwurf: Regler „Fülle“ für die Rhythmusgitarre

**Seit 2026-12-14 wirkt der Regler auf jede Stimme der Akkordspur**, nicht nur auf Gitarren: [Startwert je Stil](2026-12-13-fuelle-startwert-design.md), Abschnitt „Alle Stimmen der Akkordspur“.

Stand 2026-12-12. Ergebnis des Entwurfsgesprächs vom 2026-12-12. **Vom Nutzer freigegeben am 2026-12-12** („passt, schreib den plan“). Der Umsetzungsplan steht in [2026-12-12-akkordfuelle.md](../plans/2026-12-12-akkordfuelle.md). Gebaut am 2026-12-13; was beim Bau anders wurde: Der Zufall der Einzeltöne hat einen eigenen Zweig (sonst verschöben sich die getriebenen Achtel im Rock), und der Knopf zeigt seinen Wert beim Überfahren und Drehen statt in einer festen Anzeige (sonst bräuchte die Fußzeile eine dritte Zeile). Stand und Offenes: `native/UEBERGABE.md`, Abschnitt „Fülle der Rhythmusgitarre“. Zweig `feat/chord-fullness` ab `develop` `43e421c`.

Wörter: **Anschlag** = ein Schlag der Rhythmusgitarre in einem angeschlagenen Muster. **Voller Anschlag** = alle Saiten des Griffs. **Teilanschlag** = zwei bis drei Saiten des Griffs (heute `Comping` in `native/core/src/generator.cpp`). **Einzelton** = ein Ton des Griffs allein (neu).

## Warum

Die Realismus-Messung (Abschnitt „Generator: echter klingen“ in `native/UEBERGABE.md`; letzter Stand `C:\dev\samples-raw\study-generator\realism\out-starts-6\compare.txt`) zeigt bei der Rhythmusgitarre die größte Lücke zu echten Backingtracks:

| Gruppe | volle Anschläge echt / generiert | Einzeltöne echt / generiert |
|---|---|---|
| Groove | 14 % / 36 % | 63 % / 34 % |
| Blues | 16 % / 39 % | 57 % / 41 % |
| Rock | 13 % / 37 % | 63 % / 35 % |
| Ballade | 10 % / 6 % | 64 % / 76 % |
| Metal | 6 % / 12 % | 69 % / 64 % |

Echte Gitarristen schlagen den ganzen Griff selten an, meist auf der Eins, und spielen dazwischen Teile davon oder einzelne Töne. Der Generator schlägt heute nie einen einzelnen Ton an.

Der Nutzer (2026-12-12): „mach mit punkt 1 weiter. mach die menge an akkorden einen drehregler“. Nach meiner Erklärung, wie der Klang sich ändert (luftiger, mehr Platz für Bass und Lead, die Eins trägt mehr): „ja, mit Einzeltönen links“.

## Vom Nutzer entschieden

1. 2026-12-12: Wie voll die Gitarre anschlägt, stellt ein **Drehregler** ein.
2. 2026-12-12: **Nach links kommen Einzeltöne dazu**, nicht nur weniger volle Griffe.
3. 2026-12-12: Der Regler steht im **Modul „Folge“ neben „Griffe“** (aus drei Plätzen: Akkordmodul, Modul „Rhythmus“, Modul „Folge“).

Alles andere habe ich festgelegt. Es steht unter „Meine Setzungen“.

## Ziele

- Ein Regler „Fülle“, 0 bis 100 %, für den ganzen Song.
- **Mitte (50 %) = heute.** Ein Song ohne gesetzten Regler klingt bitgleich wie vorher.
- Links: weniger volle Anschläge, mehr Einzeltöne. Die Eins (und der Anfang eines Halbtakt-Akkords) bleibt voll wie heute; ganz links ist sie der einzige volle Anschlag.
- Rechts: mehr volle Anschläge. Ganz rechts jeder Anschlag voll.
- Gespeichert mit dem Song und in Profilen, wie die anderen Regler für den ganzen Song.

## Nicht-Ziele

- Kein neuer Rhythmus: Zahl und Platz der Anschläge bleiben, nur wie viele Saiten klingen, ändert sich.
- Gezupfte Muster (Schlagwort `arpeggio`, Anschlag „gezupft“ oder „gemischt“ eines Liedteils), Tasten, Synths und Pad bleiben unberührt.
- Die Vorschau eines einzelnen Akkords (`track.strum`) bleibt der volle Griff.
- Kein Wert je Stil, den der Regler übernimmt; kein Würfel, der ihn ändert.

## Anti-Ziele (wäre ein Fehlschlag, auch wenn es läuft)

- Ein bestehender Song klingt anders, ohne dass jemand den Regler bewegt hat.
- Der Regler verschiebt, was andere Spuren spielen (Bass, Schlagzeug, Lead) oder wo die Gitarre anschlägt.
- Ganz links klingt die Gitarre wie eine Melodiestimme statt wie eine Begleitung: Der Anteil der Einzeltöne bleibt begrenzt (Setzung 3).

## Ansätze (Platz des Reglers)

1. **Im Akkordmodul**, auf der Zeile, die „Griffe“ frei gemacht hat. Bei der Gitarre, die er verändert; aber dort ändern alle anderen Knöpfe den Klang, dieser, was gespielt wird.
2. **Im Modul „Rhythmus“** als fünfter Regler neben Verzierungen. Bei den Reglern für die Spielweise der Band; gilt aber nur für die Gitarre, und die Reihe hat vier Plätze.
3. **Im Modul „Folge“ neben „Griffe“.** Alles zur Spielweise der Gitarre steht zusammen; dort gibt es bisher keine Drehregler.

Ich hatte 1 vorgeschlagen. **Der Nutzer hat 3 gewählt.**

## Was der Regler tut

Heute (`playChords`, Lambda `strike`, nur angeschlagene Muster mit einer gesampelten Gitarre, `Comping.on`): Je Anschlag zieht die Gitarre aus ihrem eigenen Zufall (`own`), ob der Griff voll klingt. Die Wahrscheinlichkeit `p0` ist 0,85 auf der Eins und am Anfang eines Halbtakt-Akkords, sonst `Comping.full` des Stils (Funk 0,15; Rock, Shuffle, Slow Blues 0,2; übrige 0,4). Sonst kommt ein Teilanschlag nach `Comping.part`.

Neu, mit `k` = Fülle von 0 bis 1 (ohne Wert 0,5):

- **Rechts (k > 0,5):** `p = p0 + (1 − p0) · (2k − 1)`. Bei 1 ist jeder Anschlag voll.
- **Links (k < 0,5):** Auf der Eins und am Anfang eines Halbtakt-Akkords bleibt `p = p0` (0,85). Sonst `p = p0 · 2k`, bei 0 also nie voll. Von den Anschlägen, die nicht voll sind, wird ein Anteil `q = 0,6 · (1 − 2k)` zum Einzelton, der Rest bleibt Teilanschlag wie heute. Bei 0 also 60 % Einzeltöne und 40 % Teilanschläge unter den nicht vollen Anschlägen. Gerechnet für einen 4/4-Takt mit etwa acht Anschlägen ergibt das rund 11 % volle Anschläge, nahe an den echten 13 bis 16 %, die ebenfalls meist auf der Eins liegen.
- **Bei k = 0,5** sind `p = p0` und `q = 0`, und der Zufall wird genau so oft gezogen wie heute. Daran hängt, dass bestehende Songs bitgleich bleiben.

**Welcher Einzelton** (nach `Comping.part`):
- `high`: der höchste Ton des Griffs oder der zweithöchste, je zur Hälfte.
- `low` und `boogie`: der Grundton.
- `chug`: schon heute der Grundton allein; dort ändert die linke Hälfte nur, wie oft voll angeschlagen wird. Bei 0 schlägt die Gitarre dann den Powerchord auf der Eins und dazwischen den Grundton allein. Die Grenze von 60 % Einzeltönen gilt dort nicht, weil es keinen Teilanschlag mit mehr Saiten gibt.

Ein Einzelton ist so laut wie ein Teilanschlag (× 0,85). Der Sampler dämpft Anschläge mit mehr als drei Saiten (Faktor 3/n), ein Einzelton klingt deshalb im Verhältnis lauter als ein voller Anschlag; ob er leiser sein muss, entscheiden die Hörpaare. Die getriebenen Achtel im Rock (`Comping.drive`) gehen durch dieselbe Entscheidung und folgen dem Regler mit.

Mit „Griffe: geführt“ arbeitet der Regler auf dem geführten Griff (`tonesAt`), wie die Teilanschläge heute.

## Speichern und Sitzung

- **Track:** neues Feld `fullness`, Zahl von 0 bis 1 oder fehlend/`null` (= 0,5), geprüft wie `ornaments` (`track.cpp`, Fehlercode `badFullness`).
- **Aktion:** `setRhythmKnob` mit `knob: "fullness"`, Wert 0 bis 100, wie Komplexität, Lockerheit und Verzierungen. `derived()` zeigt ihn dort, wo es die anderen drei zeigt.
- **Profile:** im Teil `rhythm`, neben `complexity`, `loose`, `ornaments`, mit denselben Regeln wie diese: Ein gespeichertes Profil schreibt einen nicht gesetzten Regler als `null`, und `null` setzt ihn beim Laden zurück; ein altes Profil ohne das Feld lässt den Wert des Songs, wie er ist.
- **Lanes, Protokoll:** wo die anderen drei Regler stehen, kommt `fullness` dazu (`lanes.cpp` mit `laneKey`, damit die Spuren beim Drehen neu gezeichnet werden; `PROTOKOLL.md`). Dazu der Fehlertext `badFullness` in `de.js` und `en.js` und der Hinweis des Profilteils Rhythmus (`part.rhythm.hint`), falls er die Regler aufzählt.

## Oberfläche

```
FOLGE
 Akkordfarbe [ ◂ Groove ▸ ]   Griffe [ ◂ geführt ▸ ]   ( Fülle )
 Folgen [1|2|3]   ▶ Anhören: Band | Akkorde
```

- Ein kleiner Drehregler (`createKnob`, wie im Akkordmodul) mit Name und Prozentanzeige, in der Fußzeile direkt hinter „Griffe“.
- **Sichtbar nur, wenn „Griffe“ sichtbar ist** (gesampelte Gitarre auf der Akkordspur, `derived().usesJob.chords`).
- Erklärtext (`data-i18n-hint`), damit der Abdeckungstest der Erklärtexte besteht.

## Meine Setzungen (Kosten, wenn falsch)

1. **Name „Fülle“ / „Fullness“.** Kosten: zwei Wörter.
2. **Die Formel oben, linear zu beiden Seiten der Mitte.** Kosten: zwei Zeilen; die Grenzen (bei 0 nie voll, bei 1 immer voll, bei 0,5 wie heute) bleiben.
3. **Höchstens 60 % Einzeltöne ganz links.** Die echten Tracks haben 57 bis 69 % Einzeltöne bei 6 bis 16 % vollen Anschlägen; mehr würde zur Melodie. Kosten: eine Zahl.
4. **Gespeichert im Profilteil `rhythm`, gesendet mit `setRhythmKnob`,** obwohl der Regler im Modul „Folge“ steht: Es ist wie die anderen drei ein Regler, wie die Band spielt, und so braucht es keine neue Aktion. Folge: Ein Profil „nur Rhythmus“ bringt die Fülle mit. Kosten: Feld in einen anderen Teil umziehen.
5. **Sichtbar unter derselben Bedingung wie „Griffe“,** auch bei gezupften Mustern, wo er nichts bewirkt; der Erklärtext sagt es. Kosten: eine Bedingung mehr in `derived()`.
6. (Seit 2026-12-13 überholt: [Startwert je Stil](2026-12-13-fuelle-startwert-design.md).) **Der Würfel und die Stile ändern die Fülle nie.** So halten sie es schon mit den anderen drei Reglern. Kosten: eine Regel beim Würfeln.
7. **Die Eins bleibt links voll** (0,85 wie heute), nur die Anschläge dazwischen werden dünner. So hatte ich dem Nutzer den Klang beschrieben („Der volle Griff auf der Eins fällt mehr auf, weil er seltener kommt“), und so spielen die echten Tracks. Ganz links ist die Eins damit der einzige volle Anschlag, nicht „nie voll“. Kosten: eine Bedingung in `strike` und die Prüfung der Enden.

## Prüfungen, die der Bau braucht

- **Bitgleich bei 0,5:** `parity` ohne `--accept`, Klangvergleich ohne Abweichung. In der Logik dürfen sich nur Prüfsummen bewegen, die durch das neue Feld entstehen (wie bei `jobs.chords`).
- **Andere Spuren unberührt:** Für 0, 0,5 und 1 sind alle Ereignisse außer denen der Akkordspur gleich, und die Akkordspur schlägt an denselben Zeiten an.
- **Die Enden:** bei 0 kein voller Anschlag außer auf der Eins und am Anfang eines Halbtakt-Akkords, Einzeltöne vorhanden; bei 1 jeder Anschlag voll; der Anteil voller Anschläge steigt mit dem Regler. Gezählt am Ergebnis von `playChords`, also vor den Verzierungen: `articulation_harmony.cpp` kürzt Aufschläge mit mehr als vier Saiten auf vier.
- **Seite:** Regler in der Fußzeile von „Folge“, sichtbar nur mit Gitarre, sendet `setRhythmKnob`, zeigt den Wert der Sitzung; Profil speichert und lädt ihn; Platz bei 360, 1280 und 1600 px.
- **Hören:** Hörpaare je Stil mit angeschlagenen Mustern bei 0, 50 und 100 %; nach dem Urteil gelöscht.
- **Messung (wenn die Zeit reicht):** die Realismus-Messung bei einer Stellung links, um zu sehen, wo die echten Anteile liegen.

## Dem Bauer überlassen

- Wo genau die zusätzliche Ziehung für den Einzelton im Ablauf von `strike` sitzt, solange bei 0,5 nichts zusätzlich gezogen wird.
- Wie der Regler in der Fußzeile umbricht, solange er bei „Griffe“ bleibt und nichts abgeschnitten wird.
- Der Wortlaut des Erklärtexts.
