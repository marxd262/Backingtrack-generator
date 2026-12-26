# Die Panels der Spielseite neu geschnitten: Entwurf

Stand 2026-12-07, **vom Nutzer am 2026-12-07 freigegeben**. Grundlage ist das Gespräch mit dem Nutzer nach dem Ausprobieren von Phase 1 der Folgen aus Bausteinen (`docs/superpowers/specs/2026-12-06-folgen-bausteine-design.md`). Zwei Skizzen gehören dazu und zeigen, was hier beschrieben ist (nicht in Git, sie benutzen das Stylesheet der App):

- `.superpowers/sketch-panels/index.html` (`open.cmd`): der ganze Aufbau, das Display läuft, Hinweise und Liste lassen sich ausprobieren.
- `.superpowers/sketch-panels/liste.html` (`open-liste.cmd`): die Liste mit Erklärung, oben links die gewählte Fassung.

Wo dieser Text und eine Skizze sich widersprechen, gilt der Text.

## Worum es geht und warum

Der Nutzer hat die gebaute Bedienung ausprobiert und nicht abgenommen. Seine Gründe:

- Es wird nicht klar, was zusammengehört. Für ihn ist „Harmonie“ nur Tonart und Skala. Die Akkorde der Folge und die Akkordfarbe gehören zur Folge, stehen aber im Baustein „Harmonie“, während Muster, Aufteilung, Schluss und Würze in einem zweiten Baustein „Folge“ stehen.
- Viele Begriffe setzen Vorwissen voraus (Aufteilung, Schluss, Würze, die Stufen im Namen eines Musters), und was ausgegraut ist, sagt nicht, warum.
- Das Akkordrad oben rechts war als schöne Anzeige gedacht. Er hat nie hingeschaut, und es nimmt Platz weg. Beim Spielen schaut er auf das Griffbrett, schielt auf die Folge (was klingt, was kommt) und unten auf die Form.
- Die Zahl der Folge steht auf der Startseite, auf der Spielseite oben nicht.

Er will erst ein stimmiges Gesamtbild und dann Code.

## Ziele

1. Jedes Panel hält, was zusammengehört: Tonart und Skala hier, alles zur Folge dort, als Anzeige oben und als Bedienung im Rack unter demselben Namen.
2. Oben rechts steht auf einen Blick, welcher Akkord klingt, welcher kommt und wie lange der klingende noch bleibt.
3. Wer einen Begriff nicht kennt, erfährt an Ort und Stelle, was er bewirkt. Wer etwas Ausgegrautes sieht, erfährt den Grund.
4. Die Liste mit Erklärung ist ein Bedienelement, das jede Auswahl der App später übernehmen kann.

## Nicht-Ziele

- Die anderen Panels (Rhythmus, Charakter, Form & Spuren, Instrumente, Mixer, Gesamtklang) werden nicht umgeräumt: Ihre Gruppen sind stimmig. Sie haben dieselben zwei Schwächen (Begriffe, Ausgegrautes); ihre Erklärtexte sind eine eigene Runde danach, die nur Texte braucht.
- Die Seite für eigene Tracks (`track.html`) bleibt, wie sie ist, samt ihrem Akkordrad.
- Die Startseite bleibt, wie sie ist.
- Was die Bausteine musikalisch tun, was gewürfelt wird und was die Zahl bedeutet, ändert sich nicht. Die Phasen 2 bis 4 des Plans der Folgen sind nicht berührt.

## Was nicht passieren darf

- Waagerechtes Scrollen, oder ein Griffbrett, das kleiner wird als heute.
- Ein Rack-Baustein, der im Ausgangszustand in sich scrollt (geprüft mit Folgen von acht und zwölf Takten bei 1600 und 1280 px Breite).
- Etwas, das sich beim Spielen in Zahlen bewegt: keine Sekunden, kein Zähler der Schläge neben dem nächsten Akkord.
- Ein Hinweis, der sofort beim Überfahren aufspringt.
- Zwei Arten von Erklärung nebeneinander, die verschieden aussehen oder sich verschieden verhalten.

## Was der Nutzer entschieden hat

- „Harmonie“ ist nur Tonart und Skala; die Akkorde der Folge und die Akkordfarbe wandern zur Folge.
- Begriffe und Ausgegrautes bekommen eine Erklärung: ein Hinweistext beim Überfahren, nicht sofort, sondern nach kurzer Verzögerung „entsprechend aktueller Standards“. Die Erklärtexte aus der Skizze zu Phase 1 werden wiederverwendet.
- Die Zahl der Folge steht auch in der Kopfleiste der Spielseite.
- Die Panels links und rechts vom Griffbrett bleiben als Idee: Sie übermitteln Information und stehen auch im Fokus. Das Akkordrad geht.
- Rechts ein einzelnes Display: der klingende Akkord größer und grün, der nächste kleiner und blau, auf der Drittel- und der Zweidrittellinie; darunter im Display ein Balken, der von links nach rechts voll läuft, solange der klingende Akkord bleibt. Eine Sekundenanzeige ist ihm zu ablenkend.
- Die Auswahlen erklären ihre Einträge in einer eigenen Liste (Weg A), mit den Akkorden als Zusatzzeile. Der Anstrich ist dunkel wie ein Display: „weil ich glaube, dass es besser zu den aktuell restlichen Feldern passt. Anpassen kann man später immer noch.“ Die helle Fassung hat er sich vorher erklären lassen.
- Die Liste soll ein wiederverwendbares Bedienelement sein.
- Die Skizze des ganzen Aufbaus nannte er „erstmal gut“.

## Wege

**Wie die Einträge einer Auswahl erklärt werden.**

- *A, gewählt: eigene Liste.* Die Auswahl klappt als Liste der App auf, jeder Eintrag steht mit seiner Erklärung da, ein gesperrter mit dem Grund. Man liest, bevor man wählt. Kostet ein eigenes Bedienelement samt Tastatur und Vorleser.
- *B: Erklärzeile.* Die Listen des Systems bleiben, eine Zeile darunter erklärt die Auswahl, auf der man steht, und zählt die gesperrten Einträge auf. Billig, aber was ein Eintrag bewirkt, erfährt man erst, wenn man ihn wählt.
- *Nur Hinweise beim Überfahren* scheidet aus: In der aufgeklappten Liste des Systems kann die Seite über einem Eintrag nichts anzeigen.

**Wie die Liste aussieht.** Fünf Fassungen lagen als Skizze vor (untereinander, Karten, Display-Liste, in einer Zeile, untereinander mit Akkorden). Die erste Skizze mit Namen und Erklärung in zwei Spalten fand der Nutzer schwer lesbar: Die Erklärung stand zu weit vom Namen. In allen Fassungen steht sie deshalb direkt beim Namen. Gewählt: die Display-Liste mit Akkorden. Für die helle Fassung sprachen die Lesbarkeit ganzer Sätze und die Nähe zu den anderen Fenstern der App; für die dunkle, dass sie zu den Displays der Auswahlen passt.

**Wo die Bedienung der Folge steht.**

- *Gewählt: ein schmaler Baustein „Tonart“ und ein breiter Baustein „Folge“.* Alles zur Folge an einem Ort, die Akkorde links, ihr Bauplan rechts.
- *Wie gebaut (Variante A der Skizze zu Phase 1): „Harmonie“ mit Akkorden und Farbe, daneben „Folge“ mit den Bausteinen.* Vom Nutzer verworfen: Es wird nicht klar, was zusammengehört.
- *Alles in „Harmonie“ (Variante B damals).* Der Baustein scrollt in sich; schon damals verworfen.

## Der Aufbau

### 1. Oben, auch im Fokus: Tonart · Griffbrett · Folge

**Rechts, das Panel „Folge“** (heute „Akkorde“ mit dem Rad, `#mod-wheel`):

- Oben ein Display über die Breite des Panels. Der klingende Akkord steht in der Display-Schrift, groß und im Grün der Displays (`--lcd-ink`), mittig auf der Drittellinie. Der nächste Akkord steht kleiner im Blau der Displays (`--lcd-ink-2`), mittig auf der Zweidrittellinie, auf derselben Grundlinie. Darunter läuft im Display ein schmaler Balken über die Breite: leer, wenn der klingende Akkord beginnt, voll, wenn der nächste andere Akkord einsetzt. Keine Zahlen, keine Wörter.
- „Der nächste“ ist wie heute der nächste Akkord, der anders ist als der klingende; gleiche Akkorde in Folge zählen als einer, auch über Taktgrenzen. Der Balken läuft über diese ganze Zeit.
- Ohne Wiedergabe steht gedämpft der Akkord da, an dem der Cursor steht (am Anfang der erste der Folge), daneben der, der nach ihm kommt; der Balken ist leer. Heute zeigt die stehende Anzeige immer den ersten Akkord, auch wenn der Cursor woanders steht. Hat die Folge nur einen Akkord, bleibt der Platz des nächsten leer und der Balken leer.
- Der Balken läuft gleichmäßig, nicht in Sprüngen je Schlag. Wer weniger Bewegung eingestellt hat (`prefers-reduced-motion`), sieht ihn je Schlag springen.
- Lange Namen (etwa F♯m7♭5 neben C♯dim) dürfen sich nicht berühren: Die Schrift wird stufenweise kleiner, der klingende bleibt größer als der nächste.
- Im Fokus wächst das Display mit, wie es das Panel „Tonart“ heute tut.
- Unter dem Display steht die ganze Folge als Takte, vier je Reihe, nur Anzeige: der spielende Takt, ein gehaltener, der nächste Wechsel und die übrigen in den Farben, die die Chips heute haben, darunter die Stufe. Passt die Folge nicht in das Panel, scrollt dieser Teil senkrecht in sich, und der spielende Takt bleibt im Bild (das kann die heutige Anzeige unter dem Rad schon). Die Grenze von zwei Reihen entfällt.
- Für Vorleser hat das Display einen Namen aus beiden Akkorden („jetzt Am7, als nächstes Dm7“); es ist keine Live-Region. Der Balken ist nur Bild.
- Das Akkordrad und der Klick auf einen seiner Knoten (fügt heute einen Akkord an) entfallen auf dieser Seite. Akkorde fügt man über „+“ an.
- Das Panel ist ein neues Element mit eigener Kennung. Die Kennungen und Regeln des Rads (`#mod-wheel`, `.wheel`) bleiben für die Seite für eigene Tracks, die sie weiter benutzt.

**Links, das Panel „Tonart“:**

- Groß der Grundton allein („A“), darunter der Name der Skala („Moll-Pentatonik“). Heute steht dort „Am“, was sich wie ein Akkord liest.
- Unter einer Punktlinie Tempo und Stil als zwei kleine Displays mit ihrem Namen davor. Beides steht im Fokus heute nirgends.
- „Nächster“ und der Zähler der Schläge entfallen hier; der nächste Akkord steht rechts.

Das Griffbrett und „Form & Spuren“ bleiben unverändert.

### 2. Kopfleiste

- Neben der Variante steht die Folge: das Wort „Folge“, ein Display mit ihrer Zahl und eine Würfel-Taste, die nur die Folge neu würfelt (dieselbe Aktion wie der Würfel im Baustein).
- Ist die Folge von Hand geändert oder hat sie keine Zahl, steht im Display „bearbeitet“.
- Die Anzeige des klingenden Akkords verlässt die Kopfleiste; er steht rechts im Display groß.
- Die Kopfleiste bleibt bei 1280 px Breite eine Zeile. Reicht der Platz nicht, weicht zuerst das Wort „Folge“ (der Hinweis sitzt dann am Display), danach wird das Display des Teils schmaler.

### 3. Rack, Reihe „Lied“

Vier Bausteine: „Tonart“, „Folge“, „Rhythmus“, „Charakter“. Die Namen oben und im Rack entsprechen sich: „Tonart“ zeigt oben und stellt unten ein, „Folge“ ebenso.

**„Tonart“** (heute „Harmonie“), schmal: die Auswahlen Tonart und Skala. Der Rest des Bausteins bleibt leer.

**„Folge“**, breit, zwei Spalten mit einer Punktlinie dazwischen:

- Links, was klingt: unter „Akkorde“ die Chips der Folge mit „+“ (samt dem Fenster zum Anfügen und der Meldezeile), darunter „Akkordfarbe“ mit den sechs Tasten wie heute.
- Rechts, woraus es gebaut ist: Muster mit der Würfel-Taste; Aufteilung und Schluss nebeneinander; Würze und der Schalter „Würfel“ nebeneinander; die Zahl. Der Satz neben der Zahl („Einfügen und Enter …“) wird ihr Hinweistext.
- Drei Reihen Chips haben bei 1600 px Platz, ohne dass der Baustein in sich scrollt, zwei bei 1280 px.
- Im schmalen Layout (unter 768 px) stehen die Spalten untereinander, erst die Akkorde.

Bei 1600 px stehen alle vier Bausteine in einer Reihe. Bei 1280 px brechen sie in zwei Reihen um, wie heute.

### 4. Die Liste mit Erklärung

Ein Bedienelement für jede Auswahl der App, die heute ein Display mit den Tasten ‹ und › ist (`createLcdSelect`). Es ist je Auswahl zuschaltbar. In dieser Runde bekommen es Muster, Aufteilung, Schluss und Würze.

- **Öffnen:** ein Klick auf das Display, oder Enter, Leertaste oder Alt+Pfeil-ab auf der Auswahl. Die Tasten ‹ und › schalten weiter wie heute, ohne die Liste zu öffnen; die Pfeiltasten auf der geschlossenen Auswahl ebenso.
- **Ort:** Die Liste hängt an der Auswahl und klappt dorthin auf, wo Platz ist, im Rack also nach oben (wie das Fenster von „+“). Sie ist höchstens so hoch wie der freie Platz und scrollt sonst in sich, der gewählte Eintrag ist beim Öffnen im Bild.
- **Ein Eintrag** hat bis zu vier Zeilen, alle am selben linken Rand: den Namen in der Display-Schrift; die Erklärung in der Schrift der Seite; eine Zusatzzeile in der Display-Schrift, klein (hier: die Akkorde, die der Eintrag ergäbe, Takte durch „│“ getrennt); bei einem gesperrten Eintrag statt der Zusatzzeile den Grund, eingeleitet mit „Passt gerade nicht:“. Vor dem Namen zeigt ein Punkt den gewählten Eintrag. Der Name eines gesperrten Eintrags ist gedämpft und durchgestrichen.
- **Anstrich:** dunkel wie ein aufgeklapptes Display (vom Nutzer gewählt): der Punkt grün wie am Schalter „Würfel“, der Grund eines gesperrten Eintrags im Blau der Displays, die Erklärzeile heller als in der Skizze, damit ganze Sätze gut lesbar sind. Die Farben stehen an einer Stelle, sodass eine helle Fassung später nur ein anderer Anstrich wäre.
- **Was ein Eintrag als Akkorde zeigt:** die Folge, die entstünde, wenn man ihn wählt, also die heutige Zahl mit dieser einen Stelle ersetzt. Ist die Folge von Hand geändert oder hat sie keine Zahl, zeigt ein Muster die Folge des Musters allein. Eine lange Zeile bricht um; gekürzt wird nicht.
- **Gesperrte Auswahl:** Sind Aufteilung, Schluss und Würze gesperrt (Folge von Hand geändert oder ohne Zahl), öffnet sich ihre Liste nicht; der Hinweis an ihnen sagt, warum. Das Muster bleibt wählbar.
- **Gewählt, aber ohne Wirkung:** Ein gewählter Eintrag, der nach einem Wechsel von Akkordfarbe, Taktart oder Aufteilung nicht mehr passt, bleibt gewählt. Im geschlossenen Display steht sein Name dann gedämpft und durchgestrichen, und in der Liste trägt er seinen Grund.
- **Tastatur:** Pfeil auf und ab, Pos1 und Ende wandern; Enter oder Leertaste wählt und schließt; Esc schließt ohne Wahl; Tab schließt. Der Fokus kehrt zur Auswahl zurück. Ein gesperrter Eintrag lässt sich mit der Tastatur erreichen (damit man seinen Grund lesen kann), aber nicht wählen.
- **Vorleser:** eine Liste mit Einträgen, benannt wie die Auswahl; der gewählte und die gesperrten sind als solche ausgezeichnet; Erklärung und Grund gehören zur Beschreibung des Eintrags.
- **Unter der Haube** bleibt die Auswahl des Systems die Quelle: Eine Wahl in der Liste setzt ihren Wert und meldet sie wie eine Wahl von Hand, sodass alles, was heute auf die Auswahl hört, unverändert weiterläuft.
- **Texte** kommen aus den Sprachdateien nach einem festen Schema je Art und Eintrag. Fehlt der Text zu einem Eintrag, hat er keine Erklärzeile; ein Eintrag, der später nur in den Daten dazukommt, funktioniert also ohne Code.
- Beim Muster ist der Name die Reihe der Stufen; seine Erklärung sind die Akkorde in der Tonart. Einen Satz gibt es dort nicht.

### 5. Hinweise

Ein Mechanismus für alle Hinweise der Seite.

- **Wann:** beim Überfahren nach 500 ms; mit dem Tastaturfokus sofort.
- **Weg:** beim Verlassen, beim Verlust des Fokus, mit Esc, beim Drücken und beim Scrollen. Wer mit dem Zeiger auf den Hinweis selbst fährt, hält ihn offen. Es ist immer nur einer zu sehen, und keiner, solange die Liste derselben Auswahl offen ist.
- **Wo:** über dem Element, darunter, wenn oben kein Platz ist; nie über den Fensterrand; höchstens etwa 17 rem breit. Ein Hinweis liegt auch über einem offenen Fenster der App (die Taste „½ Takt“ im Fenster von „+“ hat einen).
- **Bestand:** Die Seite zeichnet sich bei laufender Wiedergabe etwa je Schlag neu. Ein sichtbarer Hinweis bleibt dabei stehen und flackert nicht.
- **Aussehen:** ein dunkler Kasten in der Farbe der Tasten mit kleiner heller Schrift (wie in der Skizze). Ein Wort, das einen Hinweis hat, ist punktiert unterstrichen.
- **Woran:** an allen Namen in „Tonart“ und „Folge“, am Display oben rechts, an „Folge“ und ihrem Würfel in der Kopfleiste, an der Würfel-Taste und dem Schalter „Würfel“, an „+“. Sind die drei Bausteine gesperrt, weil die Folge von Hand geändert ist, sagt der Hinweis an ihnen das und was zu tun ist. Ein Hinweis muss auch an einem gesperrten Bedienelement erscheinen; er hängt dafür am umgebenden Feld, weil ein gesperrtes Element selbst nichts meldet.
- **Was es ersetzt:** Die drei Hinweise, die heute als Tooltip des Systems erscheinen (`data-i18n-hint`: der Name der App in der Kopfleiste, „½ Takt“, der Schalter „Würfel“), gehen über den neuen Mechanismus; jedes Element mit diesem Attribut bekommt ihn. Für Vorleser bleibt die Beschreibung am Element.
- **Was bleibt:** die Tooltips des Systems, die Code an einzelnen Stellen setzt (`title` in `tuning.js`, `amp-panel.js`, `progression-editor.js`, `voices-panel.js`, `form-strip.js`): Die meisten zeigen nur den vollen Text eines abgeschnittenen Namens, und die erklärenden gehören zu Panels der nächsten Runde. Ebenso bleiben die Wertanzeige über einem Drehknopf (sofort, in Display-Schrift; sie zeigt einen Wert und erklärt nichts) und die Erklärfläche im Fenster der Schlagworte.

### 6. Was der Kern dazu liefert

Keine neue Aktion. Drei Ergänzungen an dem, was der Kern meldet:

1. **Warum ein Eintrag nicht passt.** `derived().code.options` nennt heute je Eintrag nur `applies`. Dazu kommt `why`: leer, wenn er passt, sonst einer dieser Gründe. Gemeldet wird der erste, an dem die Kette scheitert. Hat die Folge keine Zahl, passt wie heute kein Eintrag und `why` bleibt leer; die Seite sperrt die Auswahl dann ganz.

   | Grund | gilt für | Bedeutung |
   |---|---|---|
   | `mode` | Schluss, Würze | für die Skalenart der Tonart gibt es den Eintrag nicht |
   | `steps` | Aufteilung | das Muster hat nicht vier Schritte |
   | `patternSplit` | Aufteilung | das Muster teilt selbst schon einen Takt |
   | `needsHalf` | alle | der Eintrag teilt einen Takt, und die Taktart hat keinen halben Takt |
   | `same` | alle | das Ergebnis wäre dasselbe wie ohne den Eintrag (bei einer Würze: keine passende Stelle, oder die Akkordfarbe gibt den Klang schon) |
   | `tooLong` | alle | die Folge würde länger als 32 Takte |

2. **Die Akkorde, die ein Eintrag ergäbe.** Je Eintrag, der passt, die Namen der Takte, wie die Folge sie zeigt (ein geteilter Takt als „G E7“); auch für jedes Muster (die heutige Zahl mit diesem Muster; ohne Zahl das Muster allein). Der Kern baut die Folge je Eintrag heute schon, um `applies` zu bestimmen; `codeOptions` läuft weiter höchstens einmal je Aktion und nie in `position()`.

3. **Wie lange der klingende Akkord liegt.** `position()` meldet zusätzlich, von welchem bis zu welchem Schlag des Songs der klingende Akkord ohne Unterbrechung liegt: von seinem Einsatz bis zum Einsatz des nächsten anderen. Leer, wenn es keinen nächsten gibt. Die Seite bekommt eine Meldung etwa je Schlag und lässt den Balken dazwischen selbst gleichmäßig laufen (aus Tempo und diesen zwei Werten); der Kern meldet also nicht öfter als heute. Es gilt eine Regel für den nächsten Akkord, den bisherigen Zähler der Schläge und diese Spanne: Gleiche Akkorde in Folge zählen als einer, über Taktgrenzen, über die Naht der Schleife und über die Grenze zweier Liedteile hinweg (mit Liedform beginnt die Folge in jedem Teil neu). Stellt sich beim Bauen heraus, dass der nächste Akkord heute an einer Teilgrenze nicht nach dieser Regel bestimmt wird, wird das an der einen Stelle berichtigt; die eingefrorenen Fälle, die sich dadurch ändern, werden im Commit benannt und dem Nutzer genannt.

Das Rad des Kerns (`derived().wheel`, `position().wheel`) bleibt in dieser Runde, wie es ist, auch wenn die Spielseite es nicht mehr liest: Die Seite für eigene Tracks hat ihr eigenes Rad, und ob es dort bleibt, ist nicht entschieden. `PROTOKOLL.md` wird nachgeführt.

## Texte (deutsch, zur Abnahme durch den Nutzer)

Mit der Abnahme dieses Entwurfs sind diese Texte abgenommen. Sie sind gegen die Daten (`music.json`, `blocks`) und die Regeln der Kette geprüft. Findet der Bauende trotzdem einen Widerspruch, gelten die Daten; der berichtigte Text wird dem Nutzer bei der Abnahme der Arbeit gezeigt und hält den Bau nicht auf. Die englischen Texte schreibt der Bauende unter denselben Schlüsseln.

**Hinweise an den Namen**

| Wo | Text |
|---|---|
| Tonart | Der Grundton des Stücks: Auf ihm kommt die Musik zur Ruhe. |
| Skala | Die Tonleiter, aus der Akkorde und Melodie kommen. Sie färbt die Stimmung. |
| Akkorde | Die Akkorde der Folge, ein Feld je Takt. Ein Klick nimmt einen weg, + fügt einen an. Unter dem Namen steht die Stufe in der Tonart. |
| Akkordfarbe | Wie voll die Akkorde klingen. Dreiklänge sind die einfachste Form, Septakkorde und Erweiterungen fügen Töne hinzu, Powerchords lassen die Terz weg. Blues und Groove sind Mischungen für diese Stile. |
| Muster | Das Grundmuster der Folge als Stufen der Tonart: i ist der Grundakkord. Kleine Ziffern sind Moll-Akkorde, große Dur-Akkorde; ein b davor heißt einen Halbton tiefer. Zwei Stufen ohne Strich dazwischen teilen sich einen Takt. |
| Würfel-Taste (Baustein und Kopfleiste) | Nur die Folge neu würfeln. Variante und Liedform bleiben. |
| Aufteilung | Wie lange jeder Akkord des Musters dauert. |
| Schluss | Was am Ende passiert, bevor die Folge von vorn beginnt. Mit einem Schluss läuft die Folge zweimal durch und endet beim zweiten Mal anders. |
| Würze | Ein einzelner Akkord wird ersetzt oder ergänzt. |
| Würfel (Schalter) | Wie viele Bausteine der Würfel dazunimmt. Eine gewählte oder von Hand geänderte Folge bleibt, wie sie ist. (wie heute) |
| Zahl | Muster, Aufteilung, Schluss und Würze als Zahl. Kopieren zum Teilen; Einfügen und Enter übernimmt eine. In derselben Tonart, Skala, Akkordfarbe und Taktart gibt sie dieselbe Folge. |
| Folge (Kopfleiste) | Die Zahl der Folge. Im Baustein „Folge“ lässt sie sich kopieren und einfügen. |
| Display oben rechts | Groß der Akkord, der gerade klingt, klein der nächste. Der Balken läuft voll, bis der Wechsel kommt. |
| gesperrte Bausteine | Die Folge ist von Hand geändert. Bausteine lassen sich nur auf ein Muster legen: Wähle ein Muster oder würfle, um neu zu bauen; die Akkorde von Hand gehen dabei verloren. |

**Aufteilung**

| Eintrag | Erklärung |
|---|---|
| schlicht | Jeder Akkord dauert einen Takt. |
| breit | Jeder Akkord dauert zwei Takte. |
| schnell | Zwei Akkorde je Takt. |
| langer Anfang | Der erste Akkord dauert zwei Takte, der zweite einen, die letzten zwei teilen sich einen. |
| langes Ende | Die ersten zwei Akkorde teilen sich einen Takt, der dritte dauert einen, der letzte zwei. |
| zu Hause | Der erste Akkord dauert vier Takte, der zweite zwei, die letzten je einen. |
| Pendel | Erst wechseln sich die ersten zwei Akkorde ab, dann die letzten zwei. |
| Schub | Die ersten zwei Akkorde teilen sich einen Takt, dann kommt der dritte; noch einmal die ersten zwei, dann der vierte. |
| später Wechsel | Der Wechsel kommt spät: Der erste Akkord dauert anderthalb Takte, der zweite einen halben; der dritte und vierte ebenso. |

**Schluss**

| Eintrag | Erklärung |
|---|---|
| schlicht | Die Folge endet, wie das Muster endet. |
| zur V | Der zweite Durchgang endet auf der Dominante, dem Akkord der fünften Stufe. Sie zieht zurück zum Anfang. |
| halb zur V | Im letzten Takt des zweiten Durchgangs kommt nach seinem Akkord noch die Dominante. |
| halb zur ♭VII | Im letzten Takt des zweiten Durchgangs kommt nach seinem Akkord noch die ♭VII. |
| liegen lassen | Im zweiten Durchgang bleibt der vorletzte Akkord bis zum Ende liegen. |
| nach Hause | Der zweite Durchgang endet auf dem Grundakkord. |

**Würze**

| Eintrag | Erklärung |
|---|---|
| schlicht | Kein Akkord wird verändert. |
| sus2 zu Hause | Der Grundakkord wird zum sus2: offen und schwebend. |
| maj7 auf der Sechsten | Der Akkord der sechsten Stufe wird zum maj7: weich und träumerisch. |
| Zwischendominante | Vor einem Moll-Akkord, der nicht der Grundakkord ist, steht einen halben Takt lang dessen Dominante. Das baut Spannung auf, die der Moll-Akkord auflöst. |
| Moll-Vier | Nach dem Akkord der vierten Stufe folgt einen halben Takt lang seine Moll-Fassung, bevor der Grundakkord kommt: wehmütig. |

**Gründe** (nach „Passt gerade nicht:“)

| Grund | Text |
|---|---|
| `mode` | Das gibt es in dieser Skala nicht. |
| `steps` | Das Muster hat nicht vier Schritte. |
| `patternSplit` | Das Muster teilt selbst schon einen Takt. |
| `needsHalf` | Es teilt einen Takt, und diese Taktart hat keinen halben. |
| `same`, Aufteilung | An diesem Muster ändert es nichts. |
| `same`, Schluss | Die Folge endet schon so. |
| `same`, Würze | In dieser Folge ändert es nichts: Es gibt keine passende Stelle, oder die Akkordfarbe gibt den Klang schon. |
| `tooLong` | Die Folge würde länger als 32 Takte. |

## Was sich an Tests und Werkzeugen ändert

- Es entfallen oder werden umgeschrieben: was auf der Spielseite das Rad prüft (Zeichnung, Farben, Klick fügt an: in `tuning.spec.js`, `play-page.spec.js`, `layout.spec.js`, `progression-code.spec.js`, der Helfer `wheelPoint`, in `page-check.mjs`), was den Zähler der Schläge prüft, und was „Harmonie“ beim Namen nennt. Die Prüfungen der Seite für eigene Tracks bleiben.
- Elemente, die bleiben, behalten ihre Kennung (die Chips der Folge, die Akkordfarbe, das Fenster von „+“, die Meldezeile, die Auswahlen, die Anzeigen des klingenden und des nächsten Akkords), damit bestehende Prüfungen weiter greifen.
- Neu geprüft wird: das Display (klingender und nächster Akkord an jedem Takt, auch im geteilten Takt und an der Naht; der Balken wächst und beginnt beim Wechsel neu; ohne Wiedergabe; ein Akkord allein; lange Namen berühren sich nicht), die Liste (öffnen, wählen, Esc, Tastatur, ein gesperrter Eintrag nennt seinen Grund und lässt sich nicht wählen, die Akkorde je Eintrag stimmen mit der Folge überein, die er danach ergibt), die Hinweise (erscheinen nach der Verzögerung und nicht vorher, sofort mit dem Fokus, verschwinden mit Esc), der Zuschnitt (kein Baustein scrollt in sich bei acht und zwölf Takten, 1600 und 1280 px; die Kopfleiste eine Zeile; kein waagerechtes Scrollen bei 360 px), beide Sprachen ohne rohen Schlüssel.
- Im Kern: je Grund ein Fall, der ihn auslöst; die gemeldeten Akkorde je Eintrag gleichen den Takten, die die Zahl mit diesem Eintrag baut; die Spanne des klingenden Akkords über eine Folge mit gleichen Nachbarn, einem geteilten Takt, der Naht, einer Teilgrenze und einem einzelnen Akkord. Eingefrorene Werte ändern sich nur um die neuen Felder, außer wo die Regel für den nächsten Akkord berichtigt wird (Abschnitt 6, Punkt 3); das wird wie bisher mit dem Vergleichsskript belegt und im Commit benannt.

## Was dem Bauenden überlassen ist

- Wie die Liste an `createLcdSelect` andockt und wie ihre Schnittstelle heißt; wie sie sich verankert (die Fenster der App nutzen `popover` und Anker in CSS).
- Wie die Kette ihre Gründe meldet und wie die Felder im Kern genau heißen.
- Alle Maße, soweit die Bedingungen oben eingehalten sind; die Schriftstufen des Displays.
- Die englischen Texte.
- Die Reihenfolge der Arbeit und der Schnitt in Aufgaben.

## Entscheidungen des Entwurfs, die der Nutzer nicht ausdrücklich getroffen hat

In der Skizze gesehen und „erstmal gut“ genannt, aber von mir vorgeschlagen:

1. Unter dem Display steht die ganze Folge als Takte.
2. Links stehen zusätzlich Tempo und Stil.
3. In der Kopfleiste hat die Folge einen eigenen Würfel, und der klingende Akkord steht dort nicht mehr.
4. Die Akkordfarbe bleibt als sechs Tasten bei den Akkorden.

Nicht in der Skizze:

5. Der Grundton steht links allein („A“ statt „Am“).
6. Der Zähler der Schläge bis zum Wechsel entfällt ganz, nicht nur die Sekunden.
7. Mit dem Rad entfällt auf der Spielseite auch das Anfügen eines Akkords durch Klick auf einen Knoten.
8. Die Seite für eigene Tracks behält ihr Rad; der Kern behält seine Rad-Daten.
9. Hinweise: 500 ms beim Überfahren, sofort mit der Tastatur; die heutigen Tooltips des Systems gehen über denselben Mechanismus.
10. Beim Muster zeigt die Liste nur die Akkorde, keinen Satz.
11. Ein gesperrter Eintrag ist mit der Tastatur erreichbar, damit sein Grund lesbar ist.
12. Die Wortlaute aller Texte oben und die Liste der Gründe.
13. Zuschnitt: Erklärtexte für die übrigen Panels sind eine eigene Runde; die Tooltips des Systems, die Code heute an einzelnen Stellen setzt, bleiben bis dahin.
14. Gebaut wird auf einem eigenen Zweig `feat/panels`, der auf `feat/progression-blocks` aufsetzt. Ob beide zusammen oder nacheinander nach `develop` gehen, entscheidet der Nutzer.

Aus der Gegenprüfung des Entwurfs (ein frischer Leser, der daraus bauen müsste):

15. Der Balken läuft auf der Seite gleichmäßig zwischen den Meldungen des Kerns; der Kern meldet die Spanne des Akkords, nicht dreißigmal je Sekunde einen Anteil.
16. Gleiche Akkorde zählen auch über die Grenze zweier Liedteile als einer: Der Balken läuft dort durch. Bestimmt der Kern den nächsten Akkord dort heute anders, wird das berichtigt.
17. Ohne Wiedergabe zeigt das Display den Akkord am Cursor, nicht immer den ersten.
18. Ein gewählter Eintrag ohne Wirkung steht im geschlossenen Display durchgestrichen; eine gesperrte Auswahl öffnet ihre Liste nicht.
19. Wird die Kopfleiste bei 1280 px zu voll, weicht zuerst das Wort „Folge“.
20. Das neue Panel oben rechts bekommt eine eigene Kennung; die des Rads bleibt der Seite für eigene Tracks.
