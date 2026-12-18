# Startwert der „Fülle“ je Stil

Stand 2026-12-13. **Vom Nutzer freigegeben am 2026-12-13** („ja, bau die startwerte so ein“), nachdem ihm die Messwerte, die Startwerte und die drei Regeln unten vorlagen. Setzt auf dem Regler „Fülle“ auf ([2026-12-12-akkordfuelle-design.md](2026-12-12-akkordfuelle-design.md)) und hebt dort Setzung 6 auf („Der Würfel und die Stile ändern die Fülle nie“). Zweig `feat/fullness-start` ab `develop` `a69f3a0`.

## Warum

In der Mitte des Reglers schlägt die Gitarre in Funk, Blues und Rock mehr als doppelt so oft volle Akkorde an wie echte Tracks. Ein neuer Song soll von selbst luftiger klingen.

## Messung (2026-12-13)

Realismus-Messung, sechs Songs je Stil (Varianten 17, 42, 77, 5, 23, 61), Anteil voller Akkorde an den Anschlägen der Gitarre:

| | echt | 50 % | 30 % | 15 % | 0 % |
|---|---|---|---|---|---|
| Funk | 14 % | 37 % | 33 % | 28 % | 25 % |
| Blues | 16 % | 38 % | 35 % | 31 % | 28 % |
| Rock | 13 % | 38 % | 33 % | 30 % | 24 % |
| Hardrock | 6 % | 12 % | 10 % | 7 % | 6 % |

Mittlerer Abstand über die vier Gruppen 0,98 · 0,96 · 0,94 · 0,93; das liegt im Rauschen der Messung (etwa 0,1). Die Wahl stützt sich auf den Anteil voller Akkorde, der bei jedem Schritt fällt. Die Gitarre wird nach links leiser: bei 15 % im Funk um 1,4 dB, in Blues und Rock um 0,8 und 0,9 dB.

## Startwerte

| Stil | Wert | Grund |
|---|---|---|
| Funk, Blues, Rock | 15 % | gemessen; lässt nach links Spielraum |
| Country | 30 % | Einschätzung, keine echten Tracks zum Vergleich |
| Reggae | 50 % | Einschätzung: der volle kurze Anschlag auf dem Offbeat gehört zum Stil |
| Hardrock, Pop-Punk | 50 % | spielen schon überwiegend Einzeltöne |
| Ballade | 50 % | das E-Piano spielt wie bisher den ganzen Akkord |
| Psychedelischer Indie | 50 % | gezupft, der Regler ist dort ausgegraut |

Sie stehen in `music.json` je Stil als `fullness`; ein Stil ohne das Feld hat die Mitte, der Track dann kein Feld.

## Regeln

1. **Ein Stil setzt die Fülle,** wie Tempo, Stimmen und Amps: Stilwahl, Werksprofil, „Überraschung“ (wenn sie den Stil würfelt), der erste Start (Funk). Eine eigene Einstellung wird dabei überschrieben. Die Kopie eines Werksprofils bringt den Wert im Teil `rhythm` mit, sonst klänge sie anders als das Werksprofil.
2. **Alte Songs und Profile klingen wie gespeichert.** Ein Teil `rhythm` ohne `fullness` stammt aus der Zeit vor dem Regler und lädt mit der Mitte; bisher ließ er den eingestellten Wert stehen. Ein Profil ohne den Teil `rhythm` lässt die Fülle weiter, wie sie ist.
3. **Der Doppelklick** stellt weiter 50 % ein.

## Alle Stimmen der Akkordspur (2026-12-14)

Der Nutzer, nachdem ihm der Regler bei der Ballade fehlte: „bau das also für alle instrumente ein wo es möglich ist“. Das sind Klavier, E-Pianos, Orgeln und Synthesizer. Sie spielten bisher in jedem Anschlag den ganzen Akkord; das bleibt die Mitte, alte Songs mit Tasten klingen also gleich.

- **Nach links** sinkt der Anteil ganzer Akkorde auf 0 %, nur auf der Eins und am Anfang eines Halbtakt-Akkords bleiben sie immer ganz. Die anderen Anschläge haben zwei Töne (Terz mit Quinte oder Septime) oder, ganz links zu 60 %, einen der zwei höchsten.
- **Nach rechts** verdoppelt ein wachsender Teil der Anschläge, ganz rechts jeder, einen Ton in der Oktave: den tiefsten, der dann über dem Akkord und nicht einen Halbton neben seinem höchsten Ton liegt (im Dreiklang und Dominantseptakkord der Grundton, im großen Septakkord die Terz). Nach unten verdoppeln ginge dem Bass ins Gehege.
- **Bei gezupften Mustern ist der Regler ausgegraut** („ohne Wirkung“), solange kein Teil anschlägt. Ein gezupfter Akkord hat je Anschlag nur einen Ton, da ist nichts zu füllen. `gemischt` zählt als gezupft: dort ist nur die Eins angeschlagen, und die bleibt ganz.
- **Der Startwert des Stils gilt für jede Stimme:** Wer im Funk (15 %) ein E-Piano wählt, hört es dünner als bei 50 %.

## Andere Wege

- **Die Mitte je Stil neu eichen** (50 % = typisch für den Stil): kein neues Verhalten, aber jeder gespeicherte Song klänge anders. Verworfen.
