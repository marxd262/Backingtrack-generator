# Entwurf: Eigene Songs – Akkorde, Stimmung, Lautstärke, Wiederholen

Stand 2026-12-30. **Freigegeben vom Nutzer am 2026-12-30**, mit Weg A (eigenes Akkordfenster). Gebaut am selben Tag, per Squash in `develop`; was dabei anders wurde, steht in `native/UEBERGABE.md`, Abschnitt „Eigene Songs richtigstellen“. Bauplan: [2026-12-30-eigene-songs.md](../plans/2026-12-30-eigene-songs.md).

**Takt am Zeiger** = der Takt, in dem die Abspielstelle steht. **Hälfte** = die erste oder zweite Hälfte eines Takts. **Muster** = eine Folge von Takten, die sich im Song wiederholt (A, B, C …). **Teil** = ein Abschnitt des Songs, in dem ein Muster läuft. **Durchgang** = einmal das Muster. **Cent** = ein Hundertstel eines Halbtons.

## Ziel

Die Seite für eigene Songs erkennt Akkorde, Tonart und Teile und spielt den Song mit Griffbrett dazu ab. Zwei Dinge stören beim Üben: Eine falsche Erkennung lässt sich nur grob richtigstellen, und einfache Handgriffe fehlen. Danach soll gelten:

1. Jeder Takt lässt sich auf das setzen, was wirklich gespielt wird.
2. Man sieht, ob der Song neben der normalen Stimmung liegt.
3. Der Song hat seine eigene Lautstärke.
4. Einen Teil oder Durchgang wiederholt man mit einem Klick.

Kein Ziel: eine bessere Erkennung, getrennte Spuren, ein Tempo-Trainer, die Übernahme der Akkorde in den Generator.

## Was heute da ist

| | heute | fehlt |
|---|---|---|
| Akkord ändern | Auswahl mit 24 Namen (Dur und Moll) für den Takt am Zeiger, dazu ein Klick ins Akkordrad | andere Akkordarten, zwei Akkorde je Takt, „kein Akkord“, eine einzelne Korrektur zurücknehmen |
| Stimmung | wird bei jeder Analyse gemessen | die Anzeige |
| Lautstärke | hängt am Regler „Gesamt“ des Generators | ein Regler auf der Seite |
| Wiederholen | in der Spur ziehen setzt eine Schleife, sie rastet auf Schläge ein | der Weg ohne genaues Ziehen, auch für die Tastatur |

**Berichtigung:** Ich hatte das Wiederholen einer Stelle als fehlend genannt. Es geht schon durch Ziehen. Es fehlt nur der einfache Weg.

**Gemessen** an 96 gespeicherten Analysen echter Songs (10 974 Takte):

- 36 % der Takte haben etwas anderes als einen einzelnen Dur- oder Mollakkord. Keinen davon kann man heute von Hand eintragen.
- 10 % der Takte haben zwei Akkorde, kein Takt hat mehr. Der Wechsel liegt in 99,8 % der Fälle genau in der Taktmitte. Zwei Hälften reichen also.
- Die häufigsten Arten: Dur 47 %, m 23 %, m7 12 %, 7 9 %, maj7 5 %. Alle übrigen zusammen rund 5 %.
- 7 von 96 Songs liegen 10 Cent oder mehr neben 440 Hz, 5 davon 20 Cent oder mehr. Der weiteste liegt 48 Cent daneben.

Es sind die erkannten Akkorde, nicht die wahren. Die Zahlen sagen, was vorkommt, nicht, wie oft die Erkennung irrt.

## 1. Akkorde korrigieren

### Drei Wege für die Auswahl

| | was | Vorteil | Nachteil |
|---|---|---|---|
| **A** | ein kleines Fenster mit Grundton, Art und Hälfte | zwei Klicks bis zu jedem Akkord, alles auf einen Blick | ein neuer Baustein |
| B | die geführte Akkordliste des Generators | schon gebaut, gleicher Baustein auf beiden Seiten | sie erklärt, welcher Akkord *passen würde*. Hier geht es darum, was *gespielt wird*. Man sucht länger, und ungewöhnliche Akkorde stehen gar nicht darin |
| C | ein Textfeld: „Am7“ tippen | am schnellsten, wenn man die Namen kennt | man muss die Schreibweise kennen, und die Hand geht von der Maus zur Tastatur |

**Empfehlung: A**, im Aussehen der Akkordliste des Generators (dunkles Fenster, dieselben Tasten). C lässt sich später in dasselbe Fenster legen.

### Das Fenster

```
┌ Akkord in Takt 34 ───────────────────────────────┐
│ [ganzer Takt]  [1. Hälfte]  [2. Hälfte]          │
│                                                  │
│ C  Db  D  Eb  E  F  Gb  G  Ab  A  Bb  B          │
│                                                  │
│ Dur  m  7  m7  maj7                              │
│ sus4 sus2 5 6 m6 add9 9 m9 maj9 dim dim7 m7b5 aug│
│                                                  │
│ [kein Akkord]  [wie erkannt: Db]                 │
│ ☐ auch in den 3 anderen Durchgängen mit Db       │
│                      [Abbrechen]  [Dbmaj7 setzen]│
└──────────────────────────────────────────────────┘
```

**Öffnen:** mit der Taste „Takt 34: Db“ in der Werkzeugzeile (sie ersetzt die heutige Auswahl), mit einem Doppelklick auf einen Akkord in der Spur oder mit F2 in der Spur. Doppelklick und F2 öffnen auch im Generator die Akkordliste. Ein einfacher Klick springt weiter nur an die Stelle.

**Regeln:**

- Das Fenster bleibt bei dem Takt, für den es aufging, auch wenn der Song weiterläuft.
- Gewählt ist beim Öffnen, was dort steht. Bei einem geteilten Takt ist es die Hälfte, auf die man geklickt hat.
- Erst „setzen“, Enter oder ein Doppelklick auf eine Art ändert etwas. Escape und „Abbrechen“ ändern nichts.
- Hälften gibt es bei gerader Schlagzahl ab vier (4/4, 6/8, 12/8), wie „½ Takt“ im Generator. Sonst sind die beiden Tasten gesperrt und sagen, warum.
- Setzt man eine Hälfte, behält die andere, was dort steht.
- **Kein Akkord** zeigt „N.C.“ in der Spur. Das Griffbrett zeigt dann nur die Tonleiter, das Rad markiert nichts.
- **Wie erkannt** nimmt die Korrektur dieses einen Takts zurück. Heute kann man nur alle auf einmal verwerfen.
- Die Namen folgen wie heute der Tonart (Db oder C#).
- Ein Klick ins Akkordrad setzt weiter den ganzen Takt am Zeiger.

**Auch in den anderen Durchgängen:** Ein falsch gelesener Akkord steht meist in jedem Durchgang falsch. In einem der geprüften Songs läuft Muster A 24-mal. Das Häkchen setzt den Akkord auch an derselben Stelle der anderen Durchgänge dieses Teils, aber nur dort, wo derselbe falsche Akkord steht. Takte, die der Song wirklich anders spielt, bleiben. Es ist nie vorgewählt und fehlt, wo es nichts zu ändern gibt.

**In der Spur** bekommt ein von Hand gesetzter Akkord einen kleinen Strich unter dem Namen. So sieht man, was von einem selbst ist.

**Verschiebt man Takt 1 oder zählt das Tempo halb oder doppelt,** ziehen auch halbe Takte, „kein Akkord“ und „wie erkannt“ mit, wie es ganze Takte heute schon tun. Hin und zurück ergibt genau den alten Stand.

**Speichern:** in derselben Datei wie bisher (`tracks.json`), gespeicherte Korrekturen bleiben gültig. Eine ältere Version der App lädt die Datei weiter, zeigt aber Hälften, „kein Akkord“ und „wie erkannt“ als Text, wie er gespeichert ist („C Am“, „. E“, „=“).

## 2. Stimmung anzeigen

Neben dem Tempo steht ein Feld „Stimmung“:

| gemessen | Anzeige |
|---|---|
| weniger als 10 Cent daneben | `440 Hz` |
| sonst | `433 Hz (−27 Cent)` |

So kann man das Stimmgerät auf diesen Wert stellen.

**Grenzen:**

- Die Messung sieht nur den Abstand zum nächsten Halbton. Ein Song mit einen Halbton tiefer gestimmten Gitarren zeigt „440 Hz“ und steht dann eben in Eb statt in E.
- Ab etwa 40 Cent liegt der Song fast zwischen zwei Halbtönen. Dann können alle Akkordnamen um einen Halbton danebenliegen. Der Hinweis am Feld sagt das.

## 3. Eigene Lautstärke

Neben „Geschwindigkeit“ kommt ein gleicher Regler „Lautstärke“ von 0 bis 100 %.

- Er gilt nur für eigene Songs. „Gesamt“ im Generator wirkt dann nicht mehr auf sie. Fertige Songs sind meist lauter als der Generator. Mit einem gemeinsamen Regler müsste man bei jedem Wechsel nachstellen.
- Beim ersten Mal steht er dort, wo „Gesamt“ steht. So springt nichts.
- Die App merkt ihn sich, einen für alle eigenen Songs.
- Der Einzähler folgt ihm.

## 4. Wiederholen mit einem Klick

In der Werkzeugzeile steht statt „Schleife löschen“ eine Gruppe:

`Wiederholen: [Durchgang] [Teil] [Aus]`

- **Durchgang** wiederholt den Durchgang des Musters am Zeiger, **Teil** den ganzen Teil, **Aus** löscht die Schleife. Die gewählte Taste leuchtet.
- Der Song läuft dabei ohne Sprung weiter, denn die Stelle liegt immer schon darin.
- Ohne Muster ist „Durchgang“ gesperrt.
- Ziehen in der Spur geht wie bisher, für alles andere.

**Dazu ein Fehler, der hier stören würde:** Steht der Song und klickt man auf ein Muster, springt die Zeit, aber die Spur bleibt, wo sie ist. Geprüft: Die Anzeige stand auf 3:58, die Spur auf Takt 1. Künftig zeigt die Spur nach jedem Sprung die neue Stelle.

## Platz auf der Seite

- **Kopfzeile:** „Stimmung“ und „Lautstärke“ kommen dazu. Dafür entfällt „Zum Generator“, denn dieselbe Taste steht schon oben in der Leiste der App. Bei 1536 px soll alles in einer Zeile bleiben, bei 1280 px sind es wie heute zwei.
- **Werkzeugzeile:** Die neue Akkordtaste ist schmaler als die alte Auswahl, die Gruppe „Wiederholen“ breiter als die alte Taste. Bei 1536 und 1280 px soll es eine Zeile bleiben wie heute.
- Griffbrett, Rad und Spur werden nicht kleiner, und nichts scrollt waagerecht außer der Spur selbst.

## Was sich nicht ändert

Die Erkennung, das Muster- und Teileverfahren, der Generator und sein Klang. Alle eingefrorenen Werte für heutige Korrekturen müssen gleich bleiben. Nur neue Fälle kommen dazu.

## Geprüft wird

- **Kern:** jede Akkordart setzen; Hälften in 4/4, 6/8 und 12/8, gesperrt in 3/4 und 5/4; „kein Akkord“ und „wie erkannt“; alles drei nach dem Verschieben und bei halbem und doppeltem Tempo, hin und zurück; das Häkchen ändert nur Takte mit demselben Akkord; alte `tracks.json` ergibt dasselbe wie vorher.
- **Seite:** Öffnen über Taste, Doppelklick und F2; der Takt bleibt beim Weiterlaufen; alles mit der Tastatur; beide Sprachen; Wiederholen samt letztem Teil des Songs; Sprung bei stehendem Song; Breiten 1920, 1536, 1280 und 1100 px.
- **Ton:** die Lautstärke wirkt ohne Knacken und nur auf eigene Songs, der Regler „Gesamt“ nur auf den Generator.

## Nicht dabei, später möglich

- **Song auf 440 Hz ziehen:** technisch machbar, betrifft rund einen von 14 Songs. Der Song liefe dann auch bei 100 % durch die Tonhöhenänderung, und ob das hörbar schadet, müsste man erst hören.
- **Den gewählten Akkord anspielen**, bevor man ihn setzt.
- **Schleife und Geschwindigkeit je Song merken.**
- **Taktart berichtigen** (ein 3/4-Song, der als 12/8 erkannt wurde) und Takt 1 erst ab einer Stelle verschieben.
- **Rückgängig** für Korrekturen über „wie erkannt“ hinaus.
