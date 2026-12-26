# Entwurf: Die Band spielt zusammen in Rock, Hard Rock und Pop-Punk

Stand 2026-12-24. **Freigegeben vom Nutzer am 2026-12-24**, gebaut ist nichts. Der Bauplan: [2026-12-24-band-rock.md](../plans/2026-12-24-band-rock.md). Beim Schreiben des Bauplans geändert: siehe „Beim Bauplan geändert“. Zweig `feat/band-plan-rock` ab `develop` `f2e5563`. Baut auf dem Plan für Funk und Blues auf: [2026-12-23-band-zusammenspiel-design.md](2026-12-23-band-zusammenspiel-design.md). Was hier nicht steht, gilt wie dort.

Wörter wie dort: **Figur** = was die ganze Band in zwei Takten spielt und dann wiederholt. **Gemeinsamer Schlag** = eine Stelle, die Kick, Bass und Gitarre zusammen treffen. **Phrase** = vier Takte. Neu: **Spielart** = eine von mehreren Weisen, einen Stil zu spielen; ein Song hat genau eine. **Gedämpft** = die Hand liegt auf den Saiten, der Ton ist kurz und dumpf (Palm Mute). **Offen** = die Saiten klingen aus.

## Warum

Der Nutzer (2026-12-23): „jeder macht was er will und es fühlt sich nciht wie ein stimmiges gesammt bild an.“ Den Plan für Funk und Blues hat er abgenommen: „die hörpaare klingen jetzt viel besser!“ (2026-12-24). Seine Frage danach war, ob die anderen Musikrichtungen vor Stufe 2 (Tasten, Orgel, Synth, Pad) kommen sollen. Vereinbart ist: zuerst Rock, Hard Rock und Pop-Punk, dann Reggae und Country, dann Psychedelic und Dreamy zusammen mit Stufe 2.

## Überarbeitet am 2026-12-24

Der Nutzer hat nach dem ersten Entwurf gefragt, ob sich die Unterschiede der Stile auch online so finden, und ob jeder Song einer Richtung denselben Regeln folgt: „musik ist divers und kann sich unterscheiden.“ Die Recherche und eine zweite Messung haben den Entwurf geändert: Jeder Stil bekommt drei Spielarten statt einer.

Danach hat er eine Auswertung vieler Songs gewünscht: „wichtig ist mir das die regeln nicht nur für ein song gelten sondern für mehrere.“ Gezählt sind 907 Songs von 112 Künstlern. Das hat den Entwurf noch einmal geändert:

- **Rock:** „Schwer“ in halbem Tempo entfällt. Halbes Tempo kommt nur in 39 von 621 Rock-Songs vor. An seine Stelle tritt „Gemeinsame Figur“ (79 Songs, 43 Künstler).
- **Die Spielarten sind verschieden häufig**, so wie in echten Songs, statt je ein Drittel.
- **Das Becken spielt im Refrain seltener statt schneller**, höchstens sechs statt sieben Schläge je Sekunde.
- **Der Bass klingt überall aus**, auch in der Strophe.
- **Die Kick spielt nie jeden Schlag des Riffs**, sondern drei bis vier davon.
- **Die Bridge in halbem Tempo im Pop-Punk entfällt** (6 von 80 Songs statt „etwa jeder zweite“).
- **Die Tempospannen** enden dort, wo echte Songs auf Sechzehntel wechseln.

## Was gemessen ist

12 echte Backingtracks (10 Rock, 2 hart) gegen 15 erzeugte Songs (je 5), beide durch dieselbe Spurtrennung. Verfahren und Zahlen: `.superpowers/werkzeug/messungen/rock-2026-12-24.md` (nicht im Git). Angehört ist nichts.

| | Rock echt | Hart echt | Rock heute | Hard Rock heute | Pop-Punk heute |
|---|---|---|---|---|---|
| Kick und Bass treffen sich (1 = immer, 0 = Zufall) | 0,28 | 0,25 | −0,03 | 0,02 | 0,16 |
| Kick und Gitarre treffen sich | 0,19 | 0,19 | 0,04 | 0,03 | 0,14 |
| Bass und Gitarre werden zusammen dichter (1 = immer, −1 = umgekehrt) | 0,50 | 0,59 | −0,04 | 0,15 | −0,44 |
| So viel der Zeit klingt der Bass | 86 % | 94 % | 59 % | 66 % | 45 % |
| Takte mit Drum-Fill | 15 % | 5 % | 5 % | 6 % | 3 % |
| Gitarre unter dem Drum-Fill, 1 = wie sonst | 1,14 | 1,05 | 0,67 | – | 0,72 |

Daraus und aus den Noten folgt:

1. **Die drei Stile sind fast derselbe Song.** Dieselbe Variante hat in Rock und Hard Rock dieselben Anschläge bei Kick, Snare, Hi-Hat und Gitarre, zu 100 %. Beim Bass sind es 80 bis 92 %. Verschieden sind Tempo, Klang und Akkordfolge.
2. **Strophe und Refrain sind bei der Gitarre gleich.** Sie spielt überall gerade Achtel, die Muster stimmen zu 94 % überein.
3. **Bass und Kick hören sich nicht.** Wie in Funk und Blues vor dem Plan.
4. **Der Bass klingt abgehackt.** Im Pop-Punk-Refrain spielt er synkopierte Sechzehntel wie im Funk, rund 44 ms je Ton.
5. **Die Becken sind hektisch.** Im Refrain spielen alle drei Stile Sechzehntel: 8, 10 und 11 Schläge je Sekunde. In der Strophe sind es 4 bis 6. Das trägt vermutlich zum hohen, aggressiven Klang bei, den der Nutzer bemängelt hat.
6. **Hard Rock und Pop-Punk können kaum offen klingen.** Ihr Stil wählt „[legacy] Gedämpfte Gitarre“. Deren Aufnahmen sind höchstens 0,9 s lang und nach einer halben Sekunde 16 dB leiser. Bei „E-Gitarre clean (Emilyguitar)“ sind es 3 s und 8,5 dB.
7. **Die Songs eines Stils sind sich zu ähnlich.** Alle 30 geprüften Rock-Songs haben 124 BPM, dieselben Instrumente und dieselbe Hi-Hat. Die Gitarre spielt in jedem sieben bis acht Schläge je Takt. Verschieden sind Akkordfolge, Aufbau und die genauen Stellen von Kick und Bass. Echte Rock-Tracks unterscheiden sich viel stärker:

| Ähnlichkeit zweier Songs desselben Stils (1 = gleiches Muster) | echter Rock (10) | Rock heute (5) | Hard Rock heute (5) | Pop-Punk heute (5) |
|---|---|---|---|---|
| Gitarre | 0,44 | 0,96 | 0,98 | 0,99 |
| Kick | 0,53 | 0,94 | 0,93 | 0,92 |
| Bass | 0,64 | 0,77 | 0,84 | 0,76 |
| Tempo | 74 bis 171 BPM | 124 | 148 | 172 |

Ein Teil des Abstands kommt von den Aufnahmen: Echte Tracks haben verschiedene Klänge, unsere immer dieselben. Funk und Blues mit Plan haben dasselbe Problem in kleinerem Maß: Im Funk spielt die Strophe in allen 100 geprüften Varianten im Mittel fünf Basstöne und vier Gitarrenschläge je Takt, nur an anderen Stellen. Im Blues gibt es in 100 Varianten nur 22 Gitarrenfiguren für die Strophe und 8 für den Refrain.

## Was die Auswertung vieler Songs ergibt

621 Rock-Songs von 73 Künstlern, 206 Hard-Rock-Songs von 30 und 80 Pop-Punk-Songs von 9, aus nachgespielten Notendateien (Lakh MIDI), dazu Aufnahmen echter Trommler (Groove MIDI). Jeder Künstler zählt gleich viel. Alle Zahlen und Grenzen: `C:\dev\song-study\results\auswertung.md` (nicht im Git, dort liegen auch die Daten). Aus den Songs selbst kommt nichts in die App.

| Ab 105 BPM spielen so viele Songs … | Rock | Hard Rock | Pop-Punk |
|---|---|---|---|
| Gitarre Figur oder Akkorde, Bass mit der Kick oder eigen | 31 % (49 Künstler) | 15 % (15) | 1 % (1) |
| Gitarre in durchgehenden Achteln, Bass meist auch | 23 % (47) | 15 % (13) | 40 % (6) |
| Bass und Gitarre mit derselben Figur | 22 % (43) | 21 % (14) | 46 % (6) |
| Bass in Achteln, Gitarre Figur oder Akkorde | 8 % (24) | 28 % (17) | 2 % (2) |
| Sechzehntel in der Gitarre | 17 % (35) | 20 % (13) | 12 % (4) |

Unsere Songs heute, mit demselben Verfahren gezählt (je 40 Varianten):

| | echt (Rock / Hard Rock / Pop-Punk) | heute |
|---|---|---|
| Ähnlichkeit zweier Songs, Gitarre | 0,62 / 0,61 / 0,80 | 1,00 / 1,00 / 1,00 |
| Ähnlichkeit zweier Songs, Kick | 0,58 / 0,57 / 0,55 | 0,97 / 0,97 / 0,97 |
| Ähnlichkeit zweier Songs, Bass | 0,65 / 0,72 / 0,80 | 0,90 / 0,91 / 0,90 |
| Takte mit Sechzehntel-Kick | 1 / 3 / 2 % | 71 / 71 / 72 % |
| Länge der Basstöne (1 = bis zum nächsten) | 0,91 / 0,94 / 1,00 | 0,42 / 0,42 / 0,35 |
| Beckenschläge je Sekunde | 3,3 / 3,5 / 4,5 | 6,2 / 7,3 / 8,6 |

- **Refrain und Strophe:** Wo Ride, offene Hi-Hat oder Crash führen, spielt das Becken seltener als unter der geschlossenen Hi-Hat, in 52 bis 79 % der Songs. Schneller wird es nur in 4 bis 18 %. Unsere Songs machen es umgekehrt. Die Gitarre spielt etwa gleich viele Schläge, aber andere: Die Muster decken sich zu 64, 59 und 77 %.
- **Sechzehntel** gehören zu langsamen Songs: Unter 105 BPM spielen sie 64 % der Rock- und Hard-Rock-Songs.
- **Nicht gezählt:** ob ein Schlag gedämpft oder offen ist. Das steht in den Dateien nicht.

## Was die Recherche ergibt

Die Quellen sind meist Lehrartikel und Magazine, keine Statistiken. Sie belegen, was üblich ist, nicht wie oft.

**Bestätigt:**
- Grundbeat im Rock: Kick auf 1 und 3, Snare auf 2 und 4, Achtel auf der Hi-Hat ([Open Music Theory](https://human.libretexts.org/Bookshelves/Music/Music_Theory/Open_Music_Theory_2e_(Gotham_et_al.)/07%3A_Popular_Music/7.02%3A_Drumbeats), [Drumeo](https://www.drumeo.com/beat/a-drummers-guide-to-rock/)).
- Die Kick folgt oft dem Bass, im Pop-Punk auch der Gitarre, etwa in „American Idiot“ ([Drumeo](https://www.drumeo.com/beat/?p=17846)).
- Pausen gehören zum Hard-Rock-Riff: „space is your friend“, Akkorde werden nach dem Anschlag gestoppt ([Premier Guitar über Malcolm Young](https://www.premierguitar.com/articles/24111-rhythm-is-king-malcolm-youngs-rock-solid-riffage)).
- Der Punk-Beat hat eine versetzte zweite Kick, einfach oder doppelt, und steht oft neben Teilen in halbem Tempo ([Paste](https://www.pastemagazine.com/music/punk/the-history-of-the-punk-beat-in-10-songs)).

**Korrigiert den ersten Entwurf:**
- Der Bass doppelt das Riff im Hard Rock nur manchmal. Meist stützt er mit eigenen Tönen ([Wikipedia](https://en.wikipedia.org/wiki/Hard_rock)). Bei AC/DC sind es überwiegend Achtel, die der Rhythmusgitarre folgen ([Wikipedia](https://en.wikipedia.org/wiki/Cliff_Williams)).
- Der Bass ist nicht überall gebunden. Ein Lehrartikel rät zu kurzen Tönen in der Strophe und langen im Refrain ([Premier Guitar](https://www.premierguitar.com/tools-of-the-trade-for-bassists-eighth-notes)).
- Halbes Tempo gibt es auch in Rock-Balladen, mit der Snare auf 3 (Drumeo). Die Auswertung zeigt, dass es selten ist. Langsame Rock-Songs (ein Fünftel liegt unter 95 BPM) spielen meist Sechzehntel mit der Snare auf 2 und 4. Sie passen besser in einen eigenen Stil „Ballade“, siehe Nicht-Ziele.
- Im Refrain spielt nicht immer die Ride. Hard Rock nimmt auch Crash in Vierteln (Drumeo).
- Bekannte Pop-Punk-Songs sind schneller als unsere 172 BPM: 180 („My Friends Over You“), 189 („American Idiot“), 200 („Dumpweed“) (Drumeo). Über 80 Songs gezählt liegt die Mitte aber bei 173, unser Tempo passt also.

**Nicht belegt:** eine feste Regel „Strophe gedämpft, Refrain offen“. Der Wechsel zwischen beidem gilt als typisch, die Zuordnung zu den Teilen ist meine Setzung.

## Ziele

1. Kick, Bass und Gitarre spielen in allen drei Stilen eine gemeinsame Figur, die wiederkehrt.
2. Jeder der drei Stile ist erkennbar, nicht nur am Tempo.
3. **Zwei Songs desselben Stils klingen wie zwei Songs**, nicht wie zwei Würfe desselben Musters.
4. Strophe und Refrain unterscheiden sich deutlich: Der Refrain geht auf.
5. Der Bass trägt: Seine Töne sind nicht mehr abgehackt.
6. Die Becken werden ruhiger.

## Nicht-Ziele

- E-Piano, Orgel, Synth und Pad (Stufe 2). Sie spielen bis dahin den Rhythmus der Gitarre.
- Spielarten für Funk und Blues. Sie sind der nächste sinnvolle Schritt, wenn die Spielarten hier gefallen.
- Eine Auswahl der Spielart in der Oberfläche. Eine andere bekommt man mit einer neuen Variante.
- Wechselnde Instrumente innerhalb eines Stils. Jeder Stil behält seine feste Auswahl.
- Melodische Riffs. Die Riffs hier sind Rhythmus auf dem Grundton des Akkords.
- Sechzehntel in Kick, Bass und Gitarre, auch Galopp und Doppelbass-Kick. Damit fehlen gut ein Sechstel der echten Songs in Tempo dieser Stile und die meisten langsamen.
- Neue Stile. Die Auswertung spricht für „Ballade“ und „Metal“; das ist ein eigener Auftrag.
- Andere Taktarten als 4/4, vorgezogene Akkordwechsel, neue Aufnahmen, neue Bedienelemente.

## Was nicht passieren darf

- Ein gespeicherter Song klingt anders als vorher, auch einer in Funk oder Blues mit Plan.
- Ein Song in einem der sechs anderen Stile ändert eine Note. Psychedelic läuft heute über dieselben Regeln wie Rock und muss unverändert bleiben.
- Zwei Varianten eines Stils klingen gleich.
- Der Refrain wird schriller als heute.

## Wege

- **A, eine Rock-Figur für alle drei:** ein Satz Regeln, nur Tempo und Klang verschieden. Am kleinsten, lässt aber Punkt 1 oben bestehen.
- **B1, gemeinsamer Plan, eine Spielart je Stil:** der erste Entwurf. Trennt die Stile, aber jeder Rock-Song folgt weiter denselben Regeln.
- **B2, gemeinsamer Plan, drei Spielarten je Stil (gewählt):** Jede Spielart ist eine Zeile in einer Tabelle und setzt sich aus denselben wenigen Bausteinen für Kick, Bass und Gitarre zusammen. Die drei decken 72 % der gezählten Rock-Songs ab 105 BPM, 67 % im Hard Rock und 79 % im Pop-Punk. Etwas mehr Arbeit als B1, vor allem beim Hören und Nachstellen.
- **C, ausgeschriebene Riffs je Stil:** klingt am sichersten nach Genre, wiederholt sich aber bald. Diesen Weg hat der Nutzer für Funk und Blues schon nicht gewählt.

## Der Entwurf

### 1. Drei Spielarten je Stil

| Stil | Spielart | Anteil | Kick | Bass | Gitarre, Strophe | Gitarre, Refrain |
|---|---|---|---|---|---|---|
| **Rock** | Geradeaus | 40 % | Muster aus der Tabelle unten | Kick und ein bis zwei eigene Achtel | Figur mit Lücken, rund vier Schläge: gemeinsame offen, die übrigen gedämpft | offene Akkorde auf den gemeinsamen Schlägen und einzelnen Vierteln, rund vier Schläge |
| | Treibend | 30 % | Muster aus der Tabelle | durchgehende Achtel | alle Achtel gedämpft, gemeinsame Schläge offen | alle Achtel offen |
| | Gemeinsame Figur | 30 % | drei bis vier Schläge der Figur | dieselbe Figur | vier bis sechs offene Schläge, für beide gleich | andere Figur derselben Dichte, offen |
| **Hard Rock** | Riff mit Stopps | 40 % | Muster aus der Tabelle | durchgehende Achtel | drei bis vier offene Akkorde je Takt, gleich gestoppt, dazwischen Stille | dieselben Akkorde, klingen aus |
| | Gemeinsames Riff | 40 % | drei bis vier Schläge des Riffs | dasselbe Riff | tiefes Riff aus vier bis fünf Achteln, auf der Kick offen, sonst gedämpft | lange offene Akkorde |
| | Treibend | 20 % | Muster aus der Tabelle | durchgehende Achtel | tiefe gedämpfte Achtel, gemeinsame Schläge offen | lange offene Akkorde |
| **Pop-Punk** | Mit dem Riff | 45 % | drei bis vier Schläge der Figur | dieselbe Figur | fünf bis sechs offene Achtel, für beide gleich | alle Achtel offen, Kick wie Punk-Beat |
| | Punk-Beat | 40 % | die Eins und eine versetzte zweite Kick, einfach oder doppelt | durchgehende Achtel | alle Achtel gedämpft, gemeinsame Schläge offen | alle Achtel offen |
| | Viertel-Kick | 15 % | auf jedem Viertel | durchgehende Achtel | ein offener Akkord auf der Eins, danach gedämpfte Achtel | alle Achtel offen |

Die Anteile folgen den gezählten Songs. Die Aufteilung der Pop-Punk-Achtel auf Punk-Beat und Viertel-Kick folgt der Kick: Vier Viertel spielen 11 % der Songs in größerem Umfang.

**Kick-Muster in Achteln** (`X` = Schlag, in Klammern Songs und Künstler, die das Muster in mindestens einem Viertel ihrer Takte spielen):

| Rock | Hard Rock | Pop-Punk |
|---|---|---|
| `X...X...` (111, 41) | `X...X...` (33, 14) | `X...XX.X` (12, 3) |
| `X..XX...` (69, 27) | `X...XX..` (27, 13) | `XX..XX..` (10, 4) |
| `X...XX..` (59, 38) | `X..XX...` (14, 8) | `X...XX..` (5, 4) |
| `X..XX..X` (46, 21) | | |
| `XX..XX..` (39, 22) | | |

Die Kick spielt nie Sechzehntel.

Beispiele für die Strophe, je ein Takt in Achteln (`X` gemeinsamer Schlag, `x` Schlag, `m` gedämpft, `-` klingt weiter, `.` Pause):

```
Rock        Geradeaus         Treibend          Gemeinsame Figur
            1 + 2 + 3 + 4 +   1 + 2 + 3 + 4 +   1 + 2 + 3 + 4 +
  Kick      X . . . x X . .   X . . . x X . .   X . . x X . . .
  Bass      X - - x x X - -   X x x x x X x x   X - x x X - x -
  Gitarre   X . . m . X . m   X m m m m X m m   X - x x X - x -

Hard Rock   Riff mit Stopps   Gemeinsames Riff  Treibend
  Kick      X . . x X . . .   X . . . x X . .   X . . . x X . .
  Bass      X x x x X x x x   X x . . x X x .   X x x x x X x x
  Gitarre   X . . x X . . .   X m . . x X m .   X m m m m X m m

Pop-Punk    Mit dem Riff      Punk-Beat         Viertel-Kick
  Kick      X . . . x X . .   X . . . x X . .   X . x . X . x .
  Bass      X - x - x X x x   X x x x x X x x   X x x x X x x x
  Gitarre   X - x - x X x x   X m m m m X m m   X - m m X m m m
```

**Bridge:** Alle drei Stile spielen eine eigene Figur nach den Regeln der Strophe, Rock dabei alles offen.

**Welche Spielart ein Song hat**, folgt allein aus der Nummer der Variante. Dieselbe Nummer klingt also gleich, auch wenn man das Tempo ändert.

**Welcher Stil gilt**, folgt aus den Schlagworten: Stimmung „düster“ (`dark`) ist Hard Rock, sonst ein hüpfender Bass (`bouncy`) Pop-Punk, sonst Rock.

### 2. Der Plan

Wie in Funk und Blues: zwei Takte je Figur, eigene Figuren für Strophe, Refrain und Bridge, die Eins und eine unbetonte Kick als gemeinsame Schläge (beim Viertel-Kick die 1 und die 3), neben ihnen alles etwa 10 % leiser. Kick, Bass und Gitarre spielen nur Achtel.

- **Gemeinsame Figur, Gemeinsames Riff und Mit dem Riff:** Zuerst entsteht die Figur, die Kick nimmt drei bis vier Schläge daraus. Pausen gehören dazu: Gitarre und Bass schweigen an denselben Stellen.
- **Akkordwechsel in der Taktmitte:** Bass und Gitarre schlagen den neuen Akkord immer an, auch wo die Figur eine Pause hat.
- **Phrasenende:** Es füllt weiter nur einer, reihum. Das Schlagzeug nach der Regel von Funk und Blues. Der Bass läuft mit zwei Achteln zum nächsten Akkord. Die Gitarre schlägt die letzten zwei Achtel offen und betont. Im Hard Rock tritt an die Stelle von Bass- und Gitarrenfüllung ein gemeinsamer Stopp auf der 4, nur das Schlagzeug spielt weiter.
- **Wiederkehr:** Je nach „Zufall“ ändern sich einzelne eigene Stellen, die Kick und die gemeinsamen Schläge bleiben. Wo alle Achtel gespielt werden, gibt es nichts zu verschieben, dort ändern sich nur die Füllungen.

### 3. Schlagzeug

- **Snare** auf 2 und 4.
- **Becken** höchstens sechs Schläge je Sekunde (die oberen 10 % der echten Songs beginnen bei 4,4 bis 5,4). In der Strophe spielt die geschlossene Hi-Hat Achtel, im Hard Rock ab 140 BPM auch Viertel.
- **Im Refrain wechselt das Becken und spielt seltener**, meist Viertel: Rock Ride oder halb offene Hi-Hat, Hard Rock Ride oder Crash, leiser als der Schlag am Teilanfang, Pop-Punk halb offene Hi-Hat in Achteln oder Vierteln. Durchgehende Sechzehntel gibt es nicht mehr. Sie kommen in echtem Rock vor (Drumeo nennt „Tom Sawyer“ und „Everlong“), aber selten, und der Nutzer hat den Klang als schrill beschrieben. Das Becken auf der Eins eines neuen Teils bleibt.
- **Drum-Fills** in 10 bis 15 % der Takte wie in Funk und Blues. Bass und Gitarre halten darunter die Figur.

### 4. Bass

- Trifft mindestens 80 % der Kicks.
- Spielt im Pop-Punk den Grundton, höchstens ein Ton je Figur ist Oktave oder Quinte. In Rock und Hard Rock darf es ein Ton je Takt sein, dort verlassen echte Bässe den Grundton deutlich öfter.
- Jeder Ton klingt bis zum nächsten, in Strophe und Refrain. In den Pausen einer Figur schweigt er. Die Verzierungen kürzen ihn danach nicht mehr.
- Die Annäherung an den nächsten Akkord bleibt wie heute.

### 5. Gitarre

- **Gedämpft oder offen steht im Plan**, Schlag für Schlag. Heute wird es für einen ganzen Takt gewürfelt. Der Regler „Verzierungen“ gilt weiter: ab der Mitte alle gedämpften Schläge, darunter weniger, ganz links keiner.
- **Töne:** Gedämpfte Schläge spielen Grundton oder Grundton und Quinte wie heute. Die offenen gemeinsamen Schläge nehmen den vollen Griff, so wie heute die Eins. Für die übrigen offenen Schläge gilt der Regler „Fülle“.
- **Ausklang:** Offene Akkorde klingen bis zum nächsten Schlag, längstens bis zum Taktende oder Akkordwechsel. Nur bei „Riff mit Stopps“ enden sie in der Strophe nach etwa einem Achtel.
- **Klang in Hard Rock und Pop-Punk:** Neu gewählte Songs bekommen „E-Gitarre clean (Emilyguitar)“, dieselbe Gitarre wie Rock, mit ihrem bisherigen High-Gain-Amp. Das Dämpfen rechnet die App dann selbst, wie heute im Rock. Die alte gedämpfte Gitarre bleibt wählbar. Siehe „Entschieden“.

### 6. Regler

Alle wirken wie in Funk und Blues. „Komplexität“ bestimmt, wie viele eigene Achtel Bass und Gitarre spielen. Wo schon alle Achtel gespielt werden, ändert sie nur die Zahl der Kicks. Gezupfte und gemischte Teile spielen wie heute.

### 7. Welche Songs den Plan bekommen

Wie bisher: neu gewählter Stil, neu gewürfelte Variante und „Überrasch mich“. Gespeicherte Songs und Profile behalten ihre Noten. Wer in einem alten Hard-Rock- oder Pop-Punk-Song eine neue Variante würfelt, bekommt den Plan, behält aber die gedämpfte Gitarre. Offen klingt der Refrain erst, wenn er die Gitarre wechselt oder den Stil neu wählt.

**Tempo:** Wer einen Stil wählt, bekommt wie heute dessen festes Tempo, und eine neue Variante ändert es nicht. „Überrasch mich“ streut heute nur 10 % um dieses Tempo. Für die drei Stile gilt künftig eine Spanne: Rock 105 bis 150, Hard Rock 105 bis 160, Pop-Punk 145 bis 195 BPM. Darunter spielen echte Songs meist Sechzehntel, die es hier nicht gibt. Ein vom Nutzer eingestelltes Tempo bleibt wie bisher.

Das Feld `band` wird vom Schalter zur Zahl: `1` = Regeln von Funk und Blues, `2` = dazu Rock, Hard Rock und Pop-Punk. Die drei Stile setzen `2`, Funk und Blues bleiben bei `1`. So ändert sich auch ein schon gespeicherter Funk-Song nicht, dessen Schlagworte auf Rock umgestellt sind. **Stufe 2 bekommt dadurch eine höhere Zahl** als die bisher vorgesehene `2`. Profile, Prüfung und Generator lassen heute nur `1` zu und müssen die `2` kennen.

## Woran wir merken, dass es stimmt

Zuerst am Urteil des Nutzers: neun Hörpaare, eines je Spielart, mit seinen NAM-Profilen, vorher auf Knackser gemessen. Vorher müssen diese Zahlen stimmen, die mit „Spur“ gekennzeichneten über je sechs Songs, zwei je Spielart, die übrigen aus den Noten von je 200 Varianten (bei 40 schwankt die Ähnlichkeit um 0,05):

| | heute (Rock / Hard Rock / Pop-Punk) | Ziel |
|---|---|---|
| Kick und Bass treffen sich (Spur) | −0,03 / 0,02 / 0,16 | mindestens 0,20 |
| Kick und Gitarre treffen sich (Spur) | 0,04 / 0,03 / 0,14 | mindestens 0,10 |
| Dichte von Bass und Gitarre (Spur) | −0,04 / 0,15 / −0,44 | mindestens 0, Rock mindestens 0,2 |
| Gitarre unter dem Fill (Spur) | 0,67 / – / 0,72 | mindestens 0,9 |
| Kicks, auf denen der Bass spielt | 66 / 65 / 79 % | mindestens 80 % |
| Takte mit Sechzehntel-Kick | 71 / 71 / 72 % | keine |
| Länge der Basstöne | 0,42 / 0,42 / 0,35 | mindestens 0,85 |
| Ähnlichkeit zweier Songs desselben Stils, Gitarre | 1,00 / 1,00 / 1,00 | höchstens 0,80; Pop-Punk nur Strophe, gedämpfte Schläge zu 0,4: 0,85 |
| Ähnlichkeit zweier Songs desselben Stils, Kick | 0,97 / 0,97 / 0,97 | höchstens 0,80, Pop-Punk 0,85 |
| Takte mit Drum-Fill | 8 / 8 / 7 % | 10 bis 15 % |
| Beckenschläge je Sekunde, ganzer Song | 6,2 / 7,3 / 8,6 | im Median höchstens 5, nie über 6 |
| Beckenschläge im Refrain gegen die Strophe | mehr | weniger oder gleich |
| Gleiche Anschläge der Gitarre in Strophe und Refrain | 94 % | im Mittel höchstens 65 %, ohne die Spielarten mit durchgehenden Achteln |
| Gedämpfte Schläge bei durchgehenden Achteln | nicht gemessen | Strophe mindestens 70 %, Refrain keine |
| Gleiche Anschläge der Gitarre in zwei der drei Stile, gleiche Variante | 90 bis 100 % | im Mittel höchstens 70 % |

„Kick und Gitarre“ steht niedriger als bei den echten Tracks (0,19): Funk und Blues erreichen nach dem Umbau 0,09 und 0,06, weil beim Akkord nur die erste Saite genau auf dem Schlag liegt.

**Tests:** Songs ohne `band` und mit `band` = 1 ergeben dieselben Noten wie vorher, geprüft an zufälligen Songs mit Schlagworten aller Stile. Psychedelic ändert keine Note. Bei gemeinsamer Figur und gemeinsamem Riff schweigen Bass und Gitarre in der Strophe an denselben Stellen (außer wo die Gitarre für einen Takt pausiert oder der Bass zum nächsten Akkord führt). Dieselbe Art Teil hat dieselbe Kick und dieselben gemeinsamen Schläge. Kein Bass- oder Gitarrenton klingt über einen Akkordwechsel. Kein Becken liegt bei den Tempi dieser Stile über sechs Schlägen je Sekunde. In 200 Varianten eines Stils liegt der Anteil jeder Spielart höchstens acht Punkte neben der Tabelle, und eine Variante hat bei jedem Tempo dieselbe. Sechs Varianten eines Stils ergeben mindestens fünf verschiedene Figuren.

## Meine Setzungen

Aus gezählten Songs kommen die Spielarten und ihre Anteile, die Kick-Muster, die Tempospannen und die Regeln für Bass und Becken. Diese Punkte habe ich festgelegt, nicht der Nutzer und keine Messung: welcher Schlag gedämpft und welcher offen ist, dass die Variante die Spielart bestimmt, nur Achtel für Kick, Bass und Gitarre, die genaue Grenze von sechs Beckenschlägen, der gemeinsame Stopp im Hard Rock, die Zuordnung über Schlagworte, die Zielwerte, und dass alle drei Stile zusammen gebaut werden.

Dem Bau überlassen: die Gewichte der einzelnen Achtel und die Aufteilung auf Dateien.

## Risiken

- **Pop-Punk stützt sich auf drei Bands:** Green Day, The Offspring und blink-182 stellen 71 der 80 Songs. Ohne Green Day bleibt das Bild gleich.
- **Die Notendateien sind nachgespielt**, einzelne können falsch sein. Deshalb gilt nur, was viele Songs und Künstler zeigen.
- **Die gedämpften Schläge in Hard Rock und Pop-Punk** klingen mit der anderen Gitarre anders als heute. Das entscheidet sich beim Hören.
- **Eintönigkeit bei durchgehenden Achteln:** Sie sind im Genre üblich, können über drei Minuten aber ermüden. Dann bekäme auch dort die Gitarre eine Abweichung.
- **Neun Spielarten müssen gehört werden.** Gefällt eine nicht, lässt sie sich einzeln ändern oder streichen, ohne die anderen anzufassen. Songs, die sie schon spielen, würden sich dann ändern; deshalb kommt nichts vor dem Hörurteil nach `develop`.
- **Eingefrorene Werte** der drei Stile ändern sich und müssen einmal bewusst angenommen werden.

## Entschieden

**Hard Rock und Pop-Punk spielen „E-Gitarre clean (Emilyguitar)“ mit ihrem High-Gain-Amp** (Nutzer, 2026-12-24). Der Refrain kann damit offen klingen, die Strophe wird künstlich gedämpft, wie heute im Rock. Verworfen: die alte gedämpfte Gitarre (der Refrain bliebe abgehackt) und eine Mischung aus beiden (Umbau am Sampler, zwei fremde Gitarren).

## Beim Bauplan geändert

Die Regeln sind vor dem Bau mit dem echten Zufallsgenerator an 200 Varianten je Stil durchgerechnet. Drei Punkte haben sich dadurch geändert. Der Nutzer entscheidet darüber mit dem Bauplan.

1. **Ein Hauptmuster je Song (neu).** Würfelt jede Figur ihre Kick frei, mitteln sich die Muster aus, und zwei Rock-Songs sind sich zu ähnlich (Kick 0,87, Ziel 0,80). Echte Songs spielen ein Kick-Muster in 46 bis 63 % ihrer Takte und zwei in 63 bis 82 %. Deshalb hat jeder Song zwei Muster aus der Tabelle, das erste überwiegt. Außerdem wiederholt der zweite Takt einer Figur oft den ersten (Rock 40 %, Hard Rock 25 %, Pop-Punk 60 %, wie gezählt).
2. **Zwei Ziele im Pop-Punk gelockert.** „Alle Achtel“ ist in jedem Song dasselbe Muster, die Ähnlichkeit der Gitarre bleibt deshalb bei 0,95 statt höchstens 0,85. Gemessen wird sie im Pop-Punk nur in der Strophe, ein gedämpfter Schlag zählt dabei 0,4: gerechnet 0,76, Ziel höchstens 0,85. Bei der Kick teilen sich alle drei gezählten Muster zwei Schläge: gerechnet 0,82, Ziel höchstens 0,85 statt 0,80.
3. **Zwei Lesarten.** Beim Viertel-Kick ist in der Strophe auch die 3 offen, wie im Beispiel (die Tabelle nennt nur die Eins). Keyboards und Synths lassen die gedämpften Schläge weg, so wie im Funk die Chucks; sonst hämmerten sie in jeder Strophe acht volle Akkorde.
