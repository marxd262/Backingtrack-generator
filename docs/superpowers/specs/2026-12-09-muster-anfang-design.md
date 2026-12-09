# Muster, die nicht zu Hause beginnen (Regel für B)

Stand: 2026-12-09, Entwurf zur Freigabe. Kleine Änderung: Daten, ein Test, Messung. Setzt auf `develop` `754bdce` auf (mehrere Folgen je Song).

## Anlass

Seit Phase 3 hat ein Song bis zu drei Folgen; der Refrain spielt B, eine Bridge C. Die Regel „B beginnt selten auf demselben Akkord wie A“ (`blocks.sameStart`) ist gebaut, wirkt aber nicht: Alle 46 Muster aller Skalenarten beginnen auf der Tonika. Strophe und Refrain fangen deshalb immer gleich an.

## Was der Nutzer entschieden hat (2026-12-09)

1. Es geht weiter mit der Regel für B.
2. Die neuen Muster gelten für **alle Folgen**, nicht nur für B und C: Auch eine Strophe darf woanders beginnen. Dass danach jede Variante anders klingt als heute, ist hingenommen.
3. Der Weg: neue Muster als Daten ans Ende der Listen, kein neuer Mechanismus.

## Ziele

- B und C beginnen meistens auf einem anderen Akkord als A.
- Die Strophe bleibt meistens zu Hause: Die vertrauten Muster (i–iv–V, I–V–vi–IV …) behalten die Mehrheit.
- Jede Zahl einer Folge von heute ergibt dieselben Takte wie heute.

## Nicht-Ziele

- Kein neuer Mechanismus: keine berechneten Drehungen, keine Ableitung von B aus A, keine neue Stelle in der Zahl.
- Keine Abhängigkeit vom Schalter „Würfel“ (die Muster hängen heute nicht an ihm).
- Die Tabelle der Anzahl (drei Folgen bei „reich“) bleibt, wie sie ist; das ist eine eigene Entscheidung.
- Der Zwölftakt-Blues bleibt: Seine Formen beginnen ihrer Natur nach auf der I. Im Stil Blues unterscheiden sich A und B weiter nur in der Variante der Form.

## Was scheitern hieße

- Die Strophe fühlt sich in den meisten Songs nicht mehr zu Hause an.
- B klingt neben A beliebig (das war schon in Phase 3 die Sorge). Deshalb stammen die neuen Muster aus den häufigsten Schleifen echter Backingtracks der Studie (`C:\dev\samples-raw\study-generator\harmony.txt`), nicht aus der Theorie.
- Eine geteilte Zahl ergibt nach der Änderung eine andere Folge.

## Wege

1. **Neue Muster als Daten** (gewählt). Einträge am Ende der Liste jeder Skalenart, mit Gewichten je Stil wie die vorhandenen. Würfel, Auswahl im Baustein, Zahl und die Regel `sameStart` kennen sie von selbst.
2. *Drehungen im Code berechnen* (aus Am–F–C–G wird F–C–G–Am). Spart Daten, aber die Nummer des Musters bekäme eine zweite Bedeutung, und geteilte Zahlen änderten ihr Format.
3. *B aus A ableiten* (der Refrain dreht die Akkorde der Strophe). Passt eng zusammen, macht B aber von A abhängig und braucht eine neue Regel im Würfel. Ein eigenes Thema, falls B und A nach dem Hören zu fremd klingen.

## Der Entwurf

### 1. Zuerst: der Schutz der Reihenfolge

Die Nummer eines Musters in der Zahl ist sein Platz in der Liste. Heute prüft `blocks order` (`test_logic.cpp`) nur, dass die eingefrorenen Namen (`native/core/tests/golden/blocks-order.json`) der Anfang der Liste sind. Vor der Datenarbeit wird das geschlossen, für die Muster und für Aufteilungen, Schlüsse und Würzen:

- Die eingefrorene Liste ist **gleich** der Liste in den Daten. Ein neuer Eintrag ohne Eintrag in `blocks-order.json` lässt den Test scheitern.
- Je Eintrag eine Prüfsumme über das, was seine Takte bestimmt (beim Muster die Stufen; bei den Bausteinen ihre bestimmenden Felder, nicht die Gewichte). Wer ein vorhandenes Muster ändert, scheitert.
- Unbekannte Namen scheitern, statt still wegzufallen: ein Stil in `styles`, den es nicht gibt; eine Skalenart ohne Liste; eine unbekannte Art (`kind`) eines Bausteins.

### 2. Die neuen Muster

22 Muster, je am Ende ihrer Liste, in dieser Reihenfolge (die Nummern sind damit fest). Schreibweise der Namen wie bei den jüngeren Einträgen (`bVI`). Beispiele in a-Moll bzw. C-Dur und den Modi auf A bzw. C.

**Moll** (Nummern 18 bis 24)

| Nr. | Name | Beispiel | Herkunft in der Studie | zuerst für |
|---|---|---|---|---|
| 18 | `bVI-bVII-i-i` | F G Am Am | Tracks ohne Stilbezug: ♭VI ♭VII i ist dort die häufigste Schleife | alle außer Blues |
| 19 | `bVI-bIII-bVII-i` | F C G Am | Ballade: Drehung der häufigsten Schleife (i ♭VI ♭III ♭VII) | dreamy, poppunk, psych, reggae |
| 20 | `iv-bVI-i-bVII` | Dm F Am G | Metal: Drehung der häufigsten Schleife (i ♭VII iv ♭VI) | hardrock, rock |
| 21 | `bVII-bVI-V-i` | G F E Am | Groove: Drehung der häufigsten Schleife (i ♭VII ♭VI V) | funk, psych |
| 22 | `bVI-V-i-i` | F E Am Am | Groove und Jazz (♭VI→V→i) | funk, reggae |
| 23 | `iv-V-i-i` | Dm E Am Am | Groove (iv→V→i) | funk, country |
| 24 | `bIII-bVII-i-bVI` | C G Am F | Ballade, Drehung von 19 | dreamy, poppunk, rock |

**Dur** (Nummern 12 bis 17)

| Nr. | Name | Beispiel | zuerst für |
|---|---|---|---|
| 12 | `IV-I-V-vi` | F C G Am | alle außer Blues |
| 13 | `vi-IV-I-V` | Am F C G | dreamy, poppunk, reggae, psych |
| 14 | `IV-V-I-I` | F G C C | country, poppunk, rock |
| 15 | `IV-I-IV-V` | F C F G | rock, country (IV→I ist der häufigste Wechsel im Rock) |
| 16 | `V-IV-I-I` | G F C C | rock, hardrock |
| 17 | `ii-V-I-I` | Dm G C C | country, reggae, funk |

**Dorisch** (7 bis 9): `IV-i-IV-i` (D Am D Am; IV ist in den dorischen Tracks der häufigste Akkord), `bVII-IV-i-i` (G D Am Am), `bIII-IV-i-i` (C D Am Am).

**Phrygisch** (5, 6): `bII-i-bII-i` (B♭ Am B♭ Am), `bIII-bII-i-i` (C B♭ Am Am).

**Lydisch** (5, 6): `II-I-II-I` (D C D C), `vii-II-I-I` (Bm D C C).

**Mixolydisch** (5, 6): `bVII-IV-I-I` (B♭ F C C; im Rock die häufigste Schleife), `IV-I-bVII-IV` (F C B♭ F).

Die Spalte „zuerst für“ nennt die Stile, die ein Muster mit Gewicht bekommen; die Zahlen stellt der Erbauer nach den Zielwerten unten ein. Ein Muster ohne Gewicht für einen Stil lässt sich dort weiter von Hand wählen.

### 3. Zielwerte, gemessen über die Varianten 1 bis 500 je Stil

- **Die Strophe zu Hause:** A beginnt in 70 bis 80 % der Songs auf der Tonika (je Stil und Skalenart; Blues bleibt bei 100 %).
- **Der Refrain woanders:** In mindestens 75 % der Songs mit zwei oder drei Folgen beginnt B auf einem anderen Akkord als A (Blues ausgenommen).
- Dafür stellt der Erbauer die Gewichte der neuen Muster und, wenn nötig, den Wert `sameStart` ein (heute 0,25; eine Überschlagsrechnung für Funk in Moll ergibt mit 0,25 rund 70 %, mit etwa 0,12 rund 80 %).
- `native/tools/progression-stats.mjs` bekommt zwei Spalten: Anteil der Songs, deren A auf der Tonika beginnt, und Anteil der Songs mit mehreren Folgen, deren B anders beginnt als A.

### 4. Was sich ändert und was nicht

- **Jede Variante würfelt andere Folgen als heute** (der Topf ist größer). Die eingefrorenen Werte der Sitzung ändern sich deshalb breit und werden mit `--accept` angenommen; der Bericht belegt, dass sich nur ändert, was am Würfel hängt.
- **Zahlen bleiben gültig:** Die eingefrorenen Werte aller Funktionen, die aus einer Zahl Takte bauen, bleiben für die heutigen Nummern gleich; das ist die Prüfung dafür. Die Auswahl „Muster“ im Baustein wird länger (Moll 24 statt 17 Einträge) und scrollt wie bisher.
- **Der Klang** (Klangvergleich) und ein Track ohne Würfel (`parity.json`) bleiben unverändert.
- Oberflächen-Tests, die sich auf die Folge einer bestimmten Variante verlassen, stellen ihre Folge künftig über eine Zahl her.

### 5. Prüfung und Abnahme

- Zählung (Zielwerte oben) und die Kennzahlen der Vielfalt vorher und nachher, je Stellung des Schalters „Würfel“.
- Realismus-Messung gegen den Stand `754bdce` (`C:\dev\samples-raw\study-generator\bin-parts`): Gesamtabstand nicht schlechter als vorher plus 0,05.
- **Hörpaare für den Nutzer**, je Stil: derselbe Song mit derselben Strophe (A über seine Zahl festgehalten), der Refrain einmal wie bisher (beginnt wie A) und einmal vom neuen Würfel. Dazu drei Songs, deren Strophe selbst woanders beginnt. `LIESMICH.txt` nennt Zahlen, Form und Akkorde.
- Sein Hörurteil entscheidet über die Liste, die Gewichte und `sameStart`.

## Was dem Erbauer bleibt

- Die Gewichte je Stil und der Wert `sameStart`, so dass die Zielwerte gelten.
- Die genaue Form der Prüfsummen im Schutz der Reihenfolge.
- Wie die Hörpaare gerendert werden (`native/tools/parts-ab.mjs` erweitern oder ein eigener Aufruf).
- Ein kurzer Abschnitt in `native/UEBERGABE.md`; `native/PROTOKOLL.md` nur, wo es die Muster oder `sameStart` nennt.

## Setzungen von mir (zum Korrigieren)

1. Die Liste der 22 Muster und ihre Reihenfolge.
2. Die zwei Zielwerte (Strophe zu 70 bis 80 % zu Hause; Refrain zu mindestens 75 % woanders).
3. Blues bleibt außen vor.
4. Keine Sonderregel für die Stellung „einfach“.
5. Der Schutz der Reihenfolge wird in derselben Arbeit geschlossen, als erster Schritt.
6. Die Namen der neuen Muster in der Schreibweise mit „b“ (`bVI`), wie sie in der Auswahl stehen.
