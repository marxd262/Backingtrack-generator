# Entwurf: Hall und Echo je Instrument, dazu eine warme, ruhige Balladen-Gitarre

Stand 2026-12-31. **Freigegeben** und am selben Tag gebaut, per Squash in `develop`; was anders kam als hier beschrieben, steht in `native/UEBERGABE.md`. Vorher gab es einen Prototyp in zwei Runden mit Hörpaaren. Urteil zur ersten Runde: Die Gitarre ist noch harscher als im ersten Track, das Ausklingen wirkt unnatürlich. Die Ursache steht unter „Was gemessen ist“. Nach der zweiten Runde hat der Nutzer den Entwurf freigegeben.

**Anteil** = wie viel von einem Instrument in den gemeinsamen Hall oder das gemeinsame Echo geht. **Gelegt** = die Töne eines Akkords kommen einzeln nacheinander, von unten nach oben, und bleiben dann stehen.

## Ziel

Der Nutzer sagt zur erzeugten Ballade: mechanisch, die Gitarre beißend und hoch. An den Vorbildern gefällt ihm „das langsame Anspielen der Akkorde und dann sauber und langsam ausklingen lassen mit dem warmen Hall“. Danach soll gelten:

1. Jedes Instrument hat im Mixer seinen eigenen Hall und sein eigenes Echo.
2. Die Balladen-Gitarre klingt warm, wird langsam angespielt und klingt lange aus.

Kein Ziel: neue Effektarten, andere Stile als die Ballade, das Lautstärkeverhältnis der Instrumente (siehe „Nicht enthalten“).

## Was gemessen ist

Vier Vorbilder des Nutzers (h-Moll 60 bpm, e-Moll 63 bpm, Post-Rock in d-Moll 75 bpm, g-Moll 73 bpm) gegen vier unserer Balladen. Der vierte Track kam später dazu und steckt nur in der Tabelle zum Ausklingen. In den Zeilen „Ballade“ stehen die Werte aller gemessenen Songs als Spanne.

| Gitarre | Vorbilder 1 bis 3 | Ballade heute | Prototyp, erste Runde |
|---|---|---|---|
| Anteil 2–4 kHz (das Beißende) | −17 bis −23 dB | −14 bis −22 dB | −23 bis −28 dB |
| Anteil 0,5–1 kHz (der Körper) | −7 bis −11 dB | −8 bis −14 dB | −8 dB |
| Höhen (3–6 kHz) 0,3 s nach dem Anschlag | −6 bis −10 dB | −15 bis −24 dB | −14 bis −20 dB |
| vom ersten bis zum letzten Ton eines Akkords (Mitte) | 46 bis 134 ms | 12 ms | – |
| Hall gegen die trockene Gitarre | nicht messbar | −25 dB | −6 dB |

- **Die Akkorde werden gelegt, nicht geschlagen.** In zwei der drei Vorbilder liegen die Töne auf denselben Sechzehnteln: 1, 3, 4, 6, 7, 8 (in 82 bis 100 % der Takte), die 5 fehlt in etwa jedem zweiten Takt. In der zweiten Takthälfte wird weniger gespielt (40 bis 43 % der Anschläge), die längste Ruhe im Takt dauert 0,7 bis 0,8 s. Im dritten Vorbild kommen ruhige Viertel. Unsere gezupfte Gitarre spielt gleichmäßig Achtel durch den ganzen Takt, ihre längste Ruhe dauert 0,4 s.
- **Die Ursache für das unnatürliche Ausklingen** steckt in der App: Sie senkt jeden Ton der Akkordgitarre zusätzlich ab, um 60 dB in 3 Sekunden. Aufnahmen, die in einer Schleife laufen, brauchen das, sonst enden sie nie. Die heutige Standard-Gitarre läuft nicht in einer Schleife und klingt von selbst aus. Mit der Absenkung verklingt sie zwei- bis dreimal so schnell wie aufgenommen. Dadurch springt auch jeder Anschlag heraus, und das klingt harsch.

| Gitarre allein, gelegte Akkorde bei 60 bpm (Vorbild 4: 73 bpm) | Vorbild 1 | Vorbild 4 | Prototyp, erste Runde | ohne Absenkung |
|---|---|---|---|---|
| Pegel am Taktende gegen die lauteste Stelle im Takt | −8 dB | −8 bis −10 dB | −27 bis −28 dB | −14 bis −15 dB |
| dasselbe eine Viertelnote nach dem Taktanfang | −2 dB | −3 dB | −8 bis −9 dB | −5 dB |
| Höhen im Anschlag (1,5–6 kHz gegen den Ton danach) | −29 dB | −19 bis −34 dB | −23 bis −25 dB | −27 bis −36 dB |

- **Der warme Amp war ein Fehler der ersten Runde.** Für „warm“ nimmt die automatische Wahl Verstärker, die kurz vor dem Verzerren stehen („Edge of Breakup“). Ihre Anschläge sind heller als die der sauberen Verstärker, die der Stil heute schon wählt.
- **Das Schlagwort „Chorus“** macht die Ballade zusätzlich hell. „Weich“ ersetzt es.
- **Der Hall ist heute praktisch unhörbar** und außerdem hell und kurz: 2 Sekunden Rauschen ohne Höhendämpfung.
- **Berichtigung:** Am 31.12. morgens hieß es, der alte Akkord klinge im Vorbild viel länger nach (−7 gegen −19 dB). Das galt nur für einen unserer Songs. Zwei andere liegen in diesem Wert gleichauf mit den Vorbildern. Belastbar ist die Zeile mit den Höhen.

Grenzen: drei Songs sind wenig. In 163 ausgezählten echten Balladen (68 Künstler) ist gleichmäßiges Zupfen die häufigste Art gebrochener Akkorde. Die neue Spielweise kommt darum **dazu** und ersetzt nichts.

## 1. Hall und Echo je Instrument

### Drei Wege

| | was | Vorteil | Nachteil |
|---|---|---|---|
| **A** | zwei Knöpfe je Kanal im Mixer, alle speisen den einen Hall und das eine Echo | wie an einem echten Pult, kostet fast keine Rechenzeit | alle teilen sich dieselbe Hallart |
| B | die Knöpfe in den Instrument-Modulen | beim übrigen Klang des Instruments | beim Pad ist kein Platz mehr frei, die Module würden höher |
| C | ein eigener Hall je Instrument | jedes Instrument in einem anderen Raum | bis zu sechsmal die Rechenzeit des Halls, viel mehr Knöpfe |

**Empfehlung: A.**

### Der Mixer

```
  Akkorde
   ┃ ▒
   ┃ ▒
   ╋ ▒      Regler und Pegel wie bisher
   ┃ ▒
  100 %
   (o)
   Pan
 (o)  (o)   neu
 Hall Echo
    •
  Stumm
```

- Bass, Akkorde, Pad und Lead bekommen je „Hall“ und „Echo“, 0 bis 100 %.
- **Hall:** 0 % ist keiner, 50 % ist genau der heutige Stand, 100 % ist etwa so laut wie das Instrument selbst (24 dB mehr als heute).
- **Echo:** Akkorde, Pad und Lead stehen auf 50 % (heutiger Stand), der Bass auf 0 % (er hat heute keins). 100 % sind 12 dB mehr.
- Schlagzeug und Percussion behalten ihren Knopf „Raum“. Er regelt schon heute ihren Anteil am selben Hall. Zwei Knöpfe für dasselbe würden verwirren.
- „Hall“ und „Echo“ im Gesamtklang bleiben und regeln weiter alles zusammen.
- Die Werte gehören zum Song wie die übrigen Klangknöpfe: Profile, Rückgängig und „Zurücksetzen“ des Instruments gelten auch für sie.

**Alte Songs klingen unverändert**, weil 50 % der heutige Stand ist.

### Neues Schlagwort „hallig“

Beim Klang der Akkorde, neben „weich“ und „Chorus“. Es dreht den Hall der Akkorde auf 73 % (−6 dB). So gibt ein Stil Hall vor, und man kann es in jedem Stil anklicken.

## 2. Die Ballade

| | heute | neu |
|---|---|---|
| Schlagworte der Akkorde | Chorus | weich, lang ausklingend, hallig |
| Amp der Akkordgitarre | sauber (aus der NAM-Sammlung wie sonst auch) | bleibt |
| künstliche Absenkung der Gitarrentöne | 60 dB in 3 s | aus, die Aufnahme klingt selbst aus |
| Pegel der Akkordgitarre | – | so weit gesenkt, dass sie so laut bleibt wie vorher (ohne Absenkung wird sie sonst 4 bis 5 dB lauter) |
| Hall | 2 s, hell | 4 s, über 2,5 kHz gedämpft; für die anderen Instrumente so laut wie heute |
| ganze Akkorde | 6 ms von Saite zu Saite | 30 ms |
| Spielarten | gezupft 40 %, geschlagen 30 %, groß 30 % | **gelegt 40 %**, gezupft, geschlagen, groß je 20 % |

**Geändert beim Bauplan:** „Weich“ entfällt. Es macht die Gitarre in fünf von acht Songs zu dunkel. Die Wärme kommt aus der Klangregelung der Gitarre, die Messung steht im [Bauplan](../plans/2026-12-31-hall-je-instrument.md).

**Gelegt** (nur die Gitarre; Klavier und andere Tasten spielen in diesen Songs wie bei „gezupft“):

- Töne auf den Sechzehnteln 1, 3, 4, 6, 7, 8, der tiefste zuerst. Dann steht der Akkord bis zum Taktende.
- Jeder vierte Takt lässt in der Mitte einen Ton weg und bekommt einen Auftakt auf 13 und 15. Die Vorbilder spielen in der zweiten Takthälfte etwas mehr. Ich lasse mehr stehen, weil dem Nutzer gerade das Ausklingen gefällt.
- Wechselt der Akkord im Takt, wird der neue ab dem Wechsel gelegt.
- Strophe und Refrain gleich. Größer wird der Refrain durch Schlagzeug und Bass, so ist es im ersten Vorbild gemessen.

**Gespeicherte Balladen** behalten ihre Spielregeln, Schlagworte und Amps. Der längere Hall, das langsamere Streichen und das natürliche Ausklingen gelten auch für sie. Ältere Variantennummern der Ballade klingen neu gewürfelt anders als bisher.

## Rechenzeit

Gemessen im Prototyp: Der längere Hall kostet 0,3 Prozentpunkte eines Prozessorkerns (4,1 → 4,4 % für den ganzen Song). Sein Aufbau dauert 10 statt 5 ms beim Wechsel zur Ballade. Die Anteile selbst sind je Instrument eine Multiplikation. Der Stilwechsel darf nicht messbar langsamer werden.

## Woran man sieht, dass es stimmt

- Alle Stile außer der Ballade klingen Sample für Sample wie vorher, solange kein neuer Knopf bewegt wird.
- Der Hall-Knopf trifft die Pegel: 0 % keiner, 50 % wie heute, 100 % 24 dB mehr.
- Die Gitarre von mindestens acht neuen Balladen liegt bei 2–4 kHz zwischen −17 und −31 dB. Im Prototyp verfehlt das ein Song mit geschlagenen Akkorden (−41 dB, zu dunkel). „Weich“ muss für ihn schwächer wirken.
- Ein gelegter Akkord liegt am Taktende höchstens 16 dB unter seiner lautesten Stelle (60 bpm, Gitarre allein).
- Die Ballade ist so laut wie die anderen Stile.
- Der Nutzer hört Paare und urteilt.

## Nicht enthalten

- **Lautstärkeverhältnis:** In den Vorbildern liegt das Schlagzeug 3 bis 17 dB unter der Gitarre, bei uns gleichauf. Das wäre der nächste Kandidat, wenn die Ballade noch nicht ruhig genug ist.
- Knöpfe für Länge und Wärme des Halls, eigene Echozeiten, Echo auf dem Schlagzeug.
- **Die künstliche Absenkung in den anderen Stilen.** Sie wirkt dort genauso, aber dieser Klang ist abgenommen. Ein eigener Schritt mit eigenen Hörpaaren.
- **Die eingebauten Amps ohne NAM-Sammlung.** Der Anschlag des sauberen Amps ist dort 14 bis 22 dB heller als mit NAM-Profil. Der Nutzer hört das nicht, weil er eine Sammlung hat.
- Längere Gitarren-Aufnahmen. Sie sind auf 3 s gekürzt, das macht bei 60 bpm höchstens 1 dB aus. Erst bei deutlich langsameren Songs lohnt es sich.
- Der lange, warme Hall für Dreamy und Psychedelic. Er würde dort vermutlich auch passen, ist aber nicht gemessen.
