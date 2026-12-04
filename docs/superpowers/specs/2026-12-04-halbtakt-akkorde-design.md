# Entwurf: Akkorde kürzer als ein Takt (Halbtakt-Akkorde)

Stand 2026-12-04, nur Entwurf, nichts umgesetzt. Zum Lesen und Entscheiden.

## Warum

In den 35 echten Backingtracks dauern 19–23 % der Akkorde bei Groove, Rock und Blues einen halben Takt (2 Schläge), bei Metal 12 % einen einzelnen Schlag. Wechsel liegen zu 59–86 % auf der Eins, sonst auf Schlag 3 oder vorgezogen auf Schlag 4. Die Recherche sagt dasselbe von der anderen Seite: Akkorde wechseln etwa alle 2 Sekunden, also bei langsamen Tempi zweimal im Takt, bei schnellen alle zwei Takte. Der Generator kennt heute nur einen Akkord je Takt.

## Wie es heute ist

Ein Track trägt `bars: [{ chord, beats }]`. Jeder Eintrag ist ein ganzer Takt mit den Schlägen der Taktart (die Sitzung setzt `beats` immer so). Takt und Akkord sind dasselbe: die Zeitleiste (`barTimeline`), Schlagzeug, Bass, Akkordspur, Pad, Lead, die Regeln der Artikulation, die Songform (Teile in Takten), die Anzeige „jetzt / als Nächstes“, das Griffbrett, das Akkordrad und der Folgen-Editor lesen „der Akkord dieses Takts“.

## Zwei Wege

**A: Einträge kürzer als ein Takt** (`beats: 2`). Das Datenformat erlaubt es schon. Aber dann ist ein Eintrag kein Takt mehr: das Schlagzeug spielt einen Takt von 2 Schlägen (falsch), die Songform zählt Einträge statt Takte, jede Stelle, die „Takt = Eintrag“ annimmt, bricht. Viel Umbau an vielen Stellen, schwer zu prüfen.

**B: Ein Takt kann einen zweiten Akkord tragen** (`{ chord, beats, change: { at: 2, chord } }`, `at` in Schlägen). Der Takt bleibt der Takt (Schlagzeug, Form, Zeitleiste bleiben, wie sie sind). Nur wer den Akkord eines Zeitpunkts braucht, fragt künftig „Akkord bei Schlag x“ statt „Akkord des Takts“.

**Empfehlung: B.** Ohne `change` bleibt jeder Song bitgleich (die eingefrorenen Werte zeigen es), der Umbau ist schrittweise prüfbar.

## Was B berührt

| Stelle | Änderung |
|---|---|
| Track (`track.cpp`) | Feld `change` prüfen und normalisieren (Schlag 1 bis Taktschläge − 1, Akkord wie sonst) |
| Generator | `Bar` bekommt den Akkord je Schlag; Bass (Grundton ab dem Wechsel, Annäherung vor dem Wechsel), Akkordspur (Anschlag/Arpeggio mit den Tönen des jeweiligen Akkords), Pad (neuer Akkord am Wechsel), Lead (Akkordtöne), Artikulation (Wechsel im Takt) |
| Folgen | Vorlagen in `music.json` können einen Wechsel tragen (z. B. `"degrees": [0, 6, [5, 4], 0]`: zwei Akkorde im dritten Takt); Gewichte je Stil und Tempo (langsam eher, schnell seltener) |
| Zeitleiste und Anzeige | `chordTimeline`, `position()` (jetzt / als Nächstes, Griffbrett, Rad) lesen den Akkord je Schlag |
| Folgen-Editor | einen Takt teilen und wieder zusammenlegen (neue Aktionen `splitBar`, `joinBar`), Anzeige von zwei Akkorden in einem Chip |
| Protokoll, Tests | PROTOKOLL.md, neue Prüfungen; ohne `change` alles gleich |

## Fragen an dich

1. Weg B einverstanden?
2. Sollen die Stile Halbtakt-Akkorde von selbst erzeugen (wie in den echten Tracks, abhängig vom Tempo), oder nur, wenn man sie im Editor setzt?
3. Im Editor: Teilen per Klick auf einen Akkord-Chip („teilen“) oder über das Rad (zweiten Akkord in einen Takt ziehen)?
4. Nur Wechsel auf Schlag 3 (halber Takt), oder jeder Schlag (auch vorgezogen auf 4, wie im Rock 18 % der Wechsel)?

## Aufwand

Groß: etwa so viel wie eine Phase des Generator-Ports (Generator, Sitzung, Oberfläche, Protokoll, Tests). Schritt für Schritt: erst Datenformat und Generator (hörbar, messbar mit der Realismus-Messung), dann Anzeige, dann Editor.
