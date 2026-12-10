# Entwurf: geführte Akkordauswahl mit Anhören

Stand 2026-12-09, zweite Fassung: nach dem Gegenlesen durch einen frischen Prüfer (Abschnitt „Gegenlesen“ am Ende). **Vom Nutzer freigegeben am 2026-12-09** („passt, schreib den plan“). Der Umsetzungsplan steht in [2026-12-09-akkordauswahl.md](../plans/2026-12-09-akkordauswahl.md). Ergebnis des Entwurfsgesprächs vom 2026-12-09 (Phase 4 des Plans [2026-12-06-folgen-bausteine.md](../plans/2026-12-06-folgen-bausteine.md); dessen Abschnitt „Phase 4“ ist durch diesen Entwurf überholt). Nichts davon ist gebaut. Zweig `feat/progression-editor` ab `develop` `9c21538`.

Bedienung und Wortlaute hat der Nutzer an einer Skizze zum Anklicken gesehen: `.superpowers/sketch-editor/index.html` (nicht in Git; Start mit `open.cmd` daneben; sie benutzt das echte `native/app/ui/app.css`). Ihre Regeln stehen als laufender Code in `engine.js` daneben; eine Kopie liegt als Anhang bei diesem Entwurf: [2026-12-09-akkordauswahl-regeln.js](2026-12-09-akkordauswahl-regeln.js). Sie ist die Vorlage für die Tabellen dieses Entwurfs und enthält alle deutschen Sätze im Wortlaut. Wo Skizze oder Anhang und dieser Text sich widersprechen, gilt der Text. Die Töne der Skizze sind ein Platzhalter aus dem Browser und keine Vorlage für den Klang.

Wörter: **Folge** = Akkordfolge (im Code `bars`, `progression`); ein Song hat eine bis drei (A, B, C). **Stelle** = wohin ein Akkord soll: hinter den letzten Takt der Folge (anfügen) oder an den Platz eines vorhandenen Akkords (ändern). **Kandidat** = ein Akkord, den die Liste für eine Stelle anbietet. **Grundakkord** = der Dreiklang eines Kandidaten (Dur, Moll, vermindert). **Akkordart** = `quality` (7, sus4, add9 …). **Gruppe** = was ein Kandidat bewirkt: *kommt an*, *führt weiter*, *Spannung*, *von außerhalb*. **Davor / Danach** = die Nachbarn der Stelle; eine Folge läuft im Kreis, nach ihrem letzten Akkord kommt wieder ihr erster. **Anhören** = die Vorschau dieses Entwurfs (die dritte Seite der App heißt schon „Hörprobe“ und hat damit nichts zu tun). **Skalenart** = `key.mode` (minor, major, dorian, phrygian, lydian, mixolydian). **Akkordfarbe** = die Wahl des Songs, mit welchen Akkordarten gewürfelte Folgen klingen (`state.chordColor`).

## Warum

Der Nutzer will beim Bauen einer Folge geführt werden. Seine Worte (2026-12-09): „Mein Ziel ist es, beim Hinzufügen eines neuen Akkordes nicht nur eine Liste aller möglichen zu sehen, sondern etwas geguided zu werden, basierend auf Musiktheorie, welche Akkorde gut passen, weswegen sie stimmig sind und so weiter. Das heißt für mich eine Liste der Akkorde mit farblicher Untermalung und einem Erklärtext beim Hovern.“ Schon am 2026-12-05 hatte er „Markierungen, welche Akkorde zum letzten und zur Folge passen, mit Wirkung (Spannung, passt, traurig)“ genannt, und dass viele Begriffe der App Vorwissen voraussetzen.

Dazu kam im Gespräch das Hören: „Aktuell gibt es keine Möglichkeit abzuschätzen, wie der Akkord sowohl einzeln als auch in Folge mit den anderen klingt. Für beides muss es Hörprobemöglichkeiten geben.“

## Vom Nutzer entschieden

1. 2026-12-09: das Ziel oben. Die Führung kommt aus der Musiktheorie; eine Zählung aus echten Tracks hat er nicht verlangt, sie entfällt.
2. 2026-12-09, er wählte „1“: Die **Farbe sagt, was der Akkord bewirkt** (kommt an, führt weiter, Spannung, von außerhalb), nicht wie gut er passt. Wie nahe ein Akkord liegt, sagt die Reihenfolge der Liste.
3. 2026-12-09: Es muss sich **anhören** lassen, wie ein Akkord einzeln und wie er in der Folge klingt.
4. 2026-12-09: Die Akkorde der Folge sollen sich anhören lassen, „ohne den wieder zu öffnen und wieder auszuwählen“.
5. 2026-12-09, aus drei Wegen an der Skizze: „Doppelklick und Del-Taste finde ich gut. Bei Doppelklick sollte der Sound nicht doppelt spielen.“ Ein Klick auf einen Akkord der Folge spielt ihn an, ein Doppelklick öffnet die Liste zum Ändern, die Taste Entf entfernt ihn. Eine Leiste am Akkord gibt es nicht („zwei Klicks … sperrig und nervig“).
6. 2026-12-09, nach dem Vergleich dreier Größen: Die Akkordfelder bleiben **so groß wie heute** (49 × 44 px).
7. 2026-12-09: Die Liste ist **dunkel** wie die Displays.
8. 2026-12-09: Ob „In der Folge“ die ganze Band spielt oder nur das Akkordinstrument, wählt **ein kleiner Schalter**.
9. 2026-12-09, zur Skizze mit Liste, Hinweisen an den Akkordarten und Anhören: „Das wirkt soweit erstmal gut.“

Alles andere in diesem Entwurf habe ich festgelegt. Die Liste steht unter „Meine Setzungen“.

## Wie es heute ist (gelesen am 2026-12-09, `develop` `9c21538`)

- **Der Editor** (`native/app/ui/progression-editor.js`, `index.html` ab `#mod-progression`): je Folge eine Zeile, acht Takte je Rasterzeile. Ein Klick auf einen Akkord **entfernt** ihn. „+“ hinter dem letzten Takt der gewählten Folge öffnet ein Fenster (`#add-pop`) mit zwei Schritten: erst einer der sieben Grundtöne der Tonart, dann eine Akkordart; „½ Takt“ legt den nächsten Akkord in die zweite Hälfte des letzten Takts. Ersetzen, Einfügen und Verschieben gibt es nicht: Wer den zweiten von vier Akkorden ändern will, löscht drei und baut sie neu.
- **Die Regeln** stehen in der Sitzung (`native/core/src/session.cpp`): `addChord` (nimmt nur, was `chordOptions` der Tonart anbietet, also die Stufenakkorde und in Moll die Dur-Dominante), `removeChord` (ein geteilter Takt verliert seinen zweiten Akkord, sonst geht der Takt; der einzige Takt bleibt). Beide setzen `held.chords` der Folge; ihre Zahl zeigt dann `*`.
- **Der Track** erlaubt seit Phase 1 jeden Akkord, auch außerhalb der Tonart (über die Bausteine). Der Editor bietet keinen an.
- **Die Farben der Akkordfelder** (`role-now`, `role-next`, `role-later`) sagen, was klingt und was kommt, nichts über Harmonie.
- **Hinweise** (`hints.js`): ein Kasten nach 500 ms beim Überfahren, sofort mit dem Tastaturfokus, über oder unter dem Element; ein Text je Element (`data-i18n-hint` oder `data-hint-text`).
- **Die Liste mit Erklärung** (`lcd-list.js`, dunkel, `.lcd-list` in `app.css`) hängt an einer Auswahl (`select`) und zeigt je Eintrag Name, Erklärung, Zusatz.
- **Spielen:** Die Hülle gibt der Engine den Track der Sitzung (`BackingtrackProcessor::everything`, `engine.setTrack`) und startet die Uhr (`playFrom`, `transport.play`, 0,15 s Vorlauf). Die Engine baut aus jedem gültigen Track den Song (`btg::buildSong`). Anhören lässt sich nur der ganze Song. Die Nachricht `note` spielt einen festen Ton je Schicht (für die Seite „Hörprobe“).
- **Das Akkordinstrument** (`playChords` in `generator.cpp`) schlägt nach dem Muster des Stils an. Einen einzelnen, ausklingenden Anschlag des ganzen Akkords gibt es nur im Anschlag „mix“ auf der Eins, einen Schlag lang.
- **Die Akkordfarbe:** `colorChord(chord, color, key)` im Kern gibt zu einem Grundakkord die Akkordart, die die Farbe des Songs verlangt.

## Ziele

1. Beim Anfügen und beim Ändern eines Akkords führt eine Liste: Jeder Kandidat zeigt seine Gruppe als Farbe, ein kurzes Wort zur Wirkung und, beim Überfahren, warum er an dieser Stelle stimmig ist. Oben steht, was nach dem Akkord davor am nächsten liegt.
2. Die Liste bietet auch Akkorde von außerhalb der Tonart an, als eigene Gruppe mit eigener Erklärung.
3. Auch die Akkordarten sind erklärt; eine Art, die einen Ton von außerhalb der Tonleiter mitbringt, ist als solche zu erkennen, ohne dass man sie überfährt.
4. Anhören: ein Kandidat einzeln und in der Folge, bevor er übernommen wird; jeder Akkord der Folge und die ganze Folge, ohne die Liste zu öffnen.
5. Ein Akkord lässt sich an seiner Stelle ändern.
6. Alles gilt für jede Tonart, alle sechs Skalenarten, jede der bis zu drei Folgen und für geteilte Takte.

## Nicht-Ziele

- Kein Einfügen in der Mitte, kein Verschieben (erst, wenn es dem Nutzer fehlt).
- Keine Zählung aus echten Tracks, keine Führung je Stil.
- Der Würfel und die Bausteine benutzen die Regeln nicht.
- Keine Markierungen am Griffbrett oder am Akkordrad, keine Griffbilder.
- Die Seite für eigene Tracks bekommt die Liste nicht (sie ist aber so gebaut, dass sie es später kann).
- Keine neuen Akkordarten, keine neuen Stimmen.

## Anti-Ziele (wäre ein Fehlschlag, auch wenn es technisch läuft)

- Eine Ampel, die urteilt und meist grün ist: Sie lenkt alle zu denselben sicheren Folgen, und genau das hat den Nutzer gestört.
- Erklärungen, die Vorwissen voraussetzen. Ein Fachwort darf vorkommen, aber der Satz muss ohne es verständlich sein.
- Anhören ändert etwas: den Song, die Folge, ein Schloss, ein Profil, die Stelle, an der „Los“ beginnt.
- Ein Klick auf einen Akkord der Folge öffnet ein Fenster.
- Ein Doppelklick spielt den Akkord zweimal.
- Die Liste scrollt waagerecht, oder ein ausgegrautes Bedienelement sagt nicht, warum.

## Wege

**Woher Gruppe und Gründe kommen.** (A) Regeln im Kern, die Seite setzt die Sätze aus Textbausteinen in zwei Sprachen zusammen. Gilt für jede Tonart und jeden Akkord davor; der Nutzer prüft rund 80 kurze Bausteine. Preis: zusammengesetzte Sätze lesen sich nüchterner. (B) Eine von Hand geschriebene Tabelle „von Stufe zu Stufe“: liest sich am besten, wären aber rund 500 Texte je Sprache, und für einen fremden Akkord davor gäbe es keinen Eintrag. (C) Rechnen in der Seite: Die Seite ist in dieser App nur Anzeige, Regeln und ihre eingefrorenen Tests liegen im Kern. **Gewählt: A.**

**Wie das Anhören klingt.** (A) Die Sitzung baut einen kurzen Vorschau-Track, und derselbe Weg wie beim Song spielt ihn: Erzeugung, Engine, Stimmen, Klang, Mischpult. Es klingt wie im Song, und es entsteht keine zweite Klangerzeugung. (B) Die Nachricht `note` zu einem Akkordspieler ausbauen: Die Saitenstimmen rechnen ihren einen Ton im Voraus, ein beliebiger Akkord passt dort nicht hinein. (C) Töne aus dem Browser wie in der Skizze: klingt anders als der Song. **Gewählt: A.**

**Was die Farbe bedeutet** und **wie man ändert und entfernt** hat der Nutzer entschieden (Entscheidungen 2 und 5).

## Der Entwurf

### 1. Die Regeln

Sie stehen im Kern, ihre Tabellen in `native/core/data/music.json` (neuer Abschnitt, hier `guide` genannt). Die Vorlage ist der Anhang (`engine.js` der Skizze); die folgenden Tabellen sind daraus.

**Die Kandidaten einer Tonart:** die sieben Stufenakkorde mit ihrem Grundakkord (`modes.<Skalenart>.qualities`), in Moll dazu die Dur-Dominante (wie heute bei `allowedChords`; sie zählt zur Tonart), und die geliehenen Akkorde der Skalenart als Gruppe „von außerhalb“.

**Die Gruppe je Stufe** (an = kommt an, weiter = führt weiter, Sp = Spannung). Ein verminderter Grundakkord ist immer Spannung und heißt „sperrig“. „Prägend“ ist die Stufe, die den Ton enthält, der die Skalenart von Dur oder Moll unterscheidet.

| Skalenart | 1 | 2 | 3 | 4 | 5 | 6 | 7 | prägend |
|---|---|---|---|---|---|---|---|---|
| Moll | an | Sp (ii°) | an | weiter | Sp | weiter | weiter | – |
| Dur | an | weiter | an | weiter | Sp | an | Sp (vii°) | – |
| Dorisch | an | weiter | an | weiter | Sp | Sp (vi°) | weiter | IV |
| Phrygisch | an | Sp | an | weiter | Sp (v°) | weiter | weiter | bII |
| Lydisch | an | weiter | an | Sp (#iv°) | Sp | an | weiter | II |
| Mixolydisch | an | weiter | Sp (iii°) | weiter | Sp | an | weiter | bVII |

**Von außerhalb** (Stufe, Grundakkord, Gruppe für die Reihenfolge, kurzes Wort):

| Skalenart | Akkorde |
|---|---|
| Moll | IV Dur (weiter, „heller“), bII Dur (Sp, „düster“); die Dur-Dominante V steht bei der Tonart (Sp) |
| Dur | bVII Dur (weiter, „rockig“), iv Moll (weiter, „wehmütig“), bVI Dur (weiter, „dunkel, weit“), II Dur (Sp, „zieht zur V“) |
| Dorisch | V Dur (Sp, „Spannung“), bVI Dur (weiter, „dunkler“) |
| Phrygisch | I Dur (an, „spanisch“), v Moll (Sp, „weicher“) |
| Lydisch | IV Dur (weiter, „vertraut“), ii Moll (weiter, „weicher“) |
| Mixolydisch | V Dur (Sp, „Spannung“), bIII Dur (weiter, „bluesig“) |

**Die Reihenfolge** (innerhalb der Tonart und innerhalb „von außerhalb“ je für sich; mehr Punkte stehen weiter oben, bei Gleichstand die niedrigere Stufe):

- Schritt des Grundtons vom Akkord davor: Quintfall 5; ein Schritt hinauf oder hinab 4; Quintstieg 3; eine Terz 3; derselbe Grundton mit anderem Grundakkord 1; derselbe Akkord 0; Tritonus 0.
- Lauf der Gruppen vom Akkord davor: Spannung → kommt an +3; führt weiter → Spannung +1; kommt an → führt weiter +1; führt weiter → kommt an +1; Spannung → Spannung −1.
- Vermindert −3. Eine Spannung mit Moll-Grundakkord (die weiche Dominante) −0,5.
- Zum Akkord danach: Spannung, die dort ankommt, +1; sonst ein Quintfall dorthin +1.
- Ohne Akkord davor (der einzige Akkord der Folge wird geändert) zählt nur, was ohne ihn zählt.

**Das kurze Wort** (als Schlüssel, die Seite übersetzt): derselbe Akkord wie davor „bleibt“; vermindert „sperrig“; von außerhalb das Wort der Tabelle; sonst nach der Gruppe „kommt an“ (nach einem Akkord mit Spannung „löst auf“), „führt weiter“, „Spannung“. Dazu höchstens ein Zusatz: die prägende Stufe „typisch dorisch“ (phrygisch, lydisch, mixolydisch); sonst ein verwandter Akkord der Gruppe „kommt an“, der nicht der Grundakkord ist, „heller“ (Dur in einer Moll-Skalenart) oder „dunkler“ (Moll in einer Dur-Skalenart); ein Moll-Akkord der Gruppe „führt weiter“ „dunkler“ (Moll-Skalenart) oder „weicher“ (Dur-Skalenart); eine Moll-Spannung „weich“. Moll-Skalenarten sind Moll, Dorisch, Phrygisch; Dur-Skalenarten Dur, Lydisch, Mixolydisch.

**Die Erklärung** hat bis zu drei Teile, je ein Grund mit seinen Werten:

1. *Der Schritt vom Akkord davor* (fehlt ohne Akkord davor): derselbe Akkord; derselbe Grundton; Quintfall; Quintstieg; Schritt hinauf; Schritt hinab; Terz mit zwei gemeinsamen Tönen; Terz mit weniger; Tritonus. Werte: beide Namen, beide Grundtöne, die gemeinsamen Töne.
2. *Die Rolle in der Tonart:* der Grundakkord (nach Spannung: sie löst sich auf); verwandt mit dem Grundakkord (gemeinsame Töne, heller oder dunkler); führt weg, ohne zu drängen; drängt zurück, mit dem Ton einen Halbton unter dem Grundton, mit dem Ton einen Halbton darüber oder sanft ohne solchen Ton; vermindert; dazu bei der prägenden Stufe der prägende Ton. Für die geliehenen Akkorde eigene Gründe (dreizehn; die Dur-Dominante in Moll, Dorisch und Mixolydisch teilt sich einen).
3. *Was danach kommt* (fehlt ohne Akkord danach): beim Anfügen und an der letzten Stelle der Folge „Die Folge läuft im Kreis, danach kommt wieder …“, sonst „Danach kommt …“; dann: derselbe Akkord; Spannung, die sich auflöst; sonst nach dem Schritt des Grundtons.

**Die Akkordarten eines Kandidaten:** alle, die auf seinem Grundakkord stehen dürfen (`chords.<Art>.on`, wie heute). Zu jeder: ihre Töne; welche davon nicht zur Tonleiter gehören und nicht schon im Grundakkord stecken („bringt einen fremden Ton mit“); ob sie die Art ist, die die Akkordfarbe des Songs für diesen Grundakkord gibt (`colorChord`); und die Gründe für den Hinweis: Name und Klang der Art (ein Satz je Art, immer gleich), dann „alle Töne gehören zur Tonleiter“ oder „Ton X gehört nicht zur Tonleiter“ oder, auf einem geliehenen Akkord ohne weiteren fremden Ton, „bringt keinen weiteren fremden Ton mit“; bei Septakkord und Nonenakkord auf der fünften Stufe dazu „verstärkt den Zug zurück zum Grundakkord“. Beim schlichten Grundakkord und beim Powerchord entfällt der Satz zu den Tönen.

### 2. Was die Sitzung der Seite sagt

Eine Frage und ihre Antwort, wie `chordDisplays` der Seite für eigene Tracks (in der Schlange, also nach den Aktionen davor): die Seite fragt nach der Liste für eine Stelle, die Sitzung antwortet. In `derived()` steht die Liste nicht (sie hinge an jeder Stelle jeder Folge).

Die Frage nennt die Folge, die Stelle (`at`: Index des Takts, oder nichts für „anfügen“), bei einem geteilten Takt die Hälfte (`half`: 0 oder 1), und beim Anfügen, ob „½ Takt“ an ist.

Die Antwort: die gefragte Stelle; die Namen des Akkords davor und danach (oder nichts); ob danach der Anfang der Folge ist; und zwei Listen, „Tonart“ und „von außerhalb“, je in ihrer Reihenfolge. Je Kandidat: Grundton, Grundakkord, Name, Stufe (was `romanDegree` gibt, wie an den Akkordfeldern heute; der Anhang schreibt verminderte Stufen mit „°“ und die lydische vierte als „#iv“, das ist nicht maßgeblich), Gruppe, die Schlüssel des kurzen Worts, die Gründe der Erklärung mit ihren Werten, ob er der Akkord ist, der an der Stelle steht, und seine Akkordarten (Art, Name, Töne, fremde Töne, Gründe, ob sie die der Akkordfarbe ist). Namen von Akkorden und Tönen schreibt der Kern, wie überall.

**Die Nachbarn einer Stelle:**

- Anfügen: davor der letzte Akkord der Folge (bei einem geteilten Takt dessen zweiter), danach ihr erster. Mit „½ Takt“: davor der Akkord des letzten Takts, danach der erste.
- Ändern: davor der Akkord vor dem Takt (für den ersten Takt der letzte Akkord der Folge), danach der nach ihm (für den letzten der erste). Hat die Folge nur diesen einen Akkord, gibt es keinen von beiden.
- In einem geteilten Takt: Für die erste Hälfte ist die zweite das Danach, für die zweite die erste das Davor.
- Für die Regeln zählt von einem Nachbarn (und vom Akkord, der an der Stelle steht) sein Grundakkord, nicht seine Art: der Kandidat der Tonart mit demselben Grundton, auf dessen Grundakkord die Art stehen darf (zuerst in der Tonart gesucht, dann von außerhalb). Gemeinsame Töne zählen zwischen Grundakkorden.
- Ein Akkord davor oder danach, den die Regeln der Tonart so nicht kennen (ein Baustein kann ihn gesetzt haben, etwa eine Zwischendominante), zählt als „führt weiter“ von außerhalb; sein Grundakkord ist dann der erste, auf dem seine Art stehen darf, und seine Töne rechnen sich aus Grundton und Grundakkord.

**Steht an der Stelle ein Akkord, den die Regeln nicht kennen,** bekommt die Liste beim Ändern eine Zeile mehr, ganz oben: diesen Akkord, in der Gruppe „von außerhalb“, mit „steht hier“ und einem eigenen Satz („Diesen Akkord hat ein Baustein gesetzt; die Liste bietet ihn sonst nicht an“), ohne Akkordarten. Er ist vorgewählt und lässt sich anhören. Ihn zu „übernehmen“ ändert nichts.

### 3. Die Aktionen der Folge

- **`addChord`** bleibt, nimmt aber jeden Kandidaten der Regeln mit jeder seiner Akkordarten, auch die von außerhalb.
- **`replaceChord`** (neu): Folge, Takt, bei einem geteilten Takt die Hälfte, Grundton, Art. Der Akkord an der Stelle wird ersetzt, der Takt bleibt sonst, wie er ist. Gültig ist, was `addChord` nimmt, und der Akkord, der schon dort steht. Derselbe Akkord wie vorher ändert nichts (kein Schloss, kein Neustart).
- **`removeChord`** bekommt für einen geteilten Takt die Hälfte: Die genannte Hälfte geht, die andere füllt den Takt. Ohne Angabe wie heute (die zweite geht).
- Alle drei setzen wie heute `held.chords` der Folge und starten einen laufenden Song an seiner Stelle neu. `chordOptions` in `derived()` bleibt für die, die es lesen.

### 4. Anhören

**Was klingt:**

- **Ein Akkord einzeln:** Das Akkordinstrument des Songs schlägt ihn einmal an und lässt ihn einen Takt lang klingen; sonst spielt nichts. Einzeln klingt immer genau ein Akkord: Auch die Hälfte eines geteilten Takts und ein Kandidat für „½ Takt“ klingen allein und einen ganzen Takt lang. Einen geteilten Takt als Ganzes hört man in der Folge.
- **Eine Folge:** einmal durch, in ihren echten Takten (auch den geteilten) und im Tempo des Songs, dann Stille. Der Schalter wählt: **Band** (die Schichten, die im Song an sind) oder **Akkorde** (nur das Akkordinstrument, mit seinem Muster des Stils).
- **„Wie im Song“ heißt: wie in dem Liedteil, der die Folge spielt.** Der Vorschau-Track hat immer eine Liedform aus einem einzigen Teil, so lang wie die Folge. Der Teil ist eine Kopie des ersten Teils der Liedform des Songs, der diese Folge spielt und Strophe, Refrain oder Bridge ist (Typ, Pegel, Dichte, Anschlag). Gibt es keinen solchen Teil oder hat der Song keine Liedform, ist es ein Teil des Typs, für den der Buchstabe steht (A Strophe, B Refrain, C Bridge; die Umkehrung von `form.progressionOf`), mit den Werten des Typs. Der Teil hat keinen Übergang und keinen Crash. So spielt die Band der Folge B wie im Refrain, und nie fehlt eine Schicht, weil ein Song ohne Liedform seine Schichten erst nach und nach einsetzt (`buildArrangement` schneidet ihn in Abschnitte von acht Takten, lässt das Pad bis zum letzten weg und beginnt mit dem Schlagwort „baut langsam auf“ mit zwei Schichten).

**Wie:** Die Seite schickt eine Nachricht in der Schlange (hier `preview` genannt; nicht `audition`, so heißt die Seite „Hörprobe“). Sie nennt die Art (Akkord oder Folge), die Folge, die Stelle, bei „Folge“ den Schalter, und einen Kandidaten (Grundton, Art), wenn einer an die Stelle gedacht werden soll; ohne Kandidaten klingt, was in der Folge steht.

Der Kern baut daraus den **Vorschau-Track**: der Track der Sitzung mit Tonart, Tempo, Taktart, Stimmen, Schlagworten, Klang und Variante; als Takte nur die der Folge (mit dem Kandidaten an seiner Stelle) oder der eine Takt mit dem einen Akkord; ohne Liste der Folgen; die Liedform aus einem Teil und die Schichten wie oben. Für den einzelnen Anschlag trägt er ein neues Feld, bei dem das Akkordinstrument auf der Eins den ganzen Akkord anschlägt und bis zum Ende des Takts hält, sonst nichts. Ohne das Feld erzeugt jeder Track dieselben Ereignisse wie heute.

Die Hülle gibt den Vorschau-Track der Engine, mit Klang, Feinwerten und Mischpult wie beim Song (das Akkordinstrument klingt beim Anhören auch, wenn seine Schicht im Song aus ist), spielt ihn einmal von vorn und hält an seinem Ende an.

**Was dabei gilt:**

- Die Vorschau selbst ändert den Zustand der Sitzung nicht: keine Folge, kein Schloss, keine Meldung, kein Speichern, und die Stelle, an der „Los“ beginnt, bleibt.
- Ein laufender Song hält an, bevor die Vorschau spielt, und zwar wie mit „Stopp“: Die App merkt sich dabei wie bei jedem Stopp die Stelle fürs Weitermachen (`stopTransport`, `rememberSession`). Das ist das Einzige, was dann gespeichert wird. Nach der Vorschau läuft nichts weiter. Das nächste „Los“ spielt den Song wie immer (jeder Start gibt der Engine den Track der Sitzung neu).
- Eine neue Vorschau ersetzt eine laufende. „Stopp“, das Schließen der Liste und jede Aktion, die den Track ändert, beenden sie.
- Die Meldungen der Engine sind während einer Vorschau als solche zu erkennen und nennen ihren Takt. Die Anzeigen, die den Ort im Song zeigen (Takt, Display, Griffbrett, Zeiger der Spuren, die Lichter der Schichten je Takt), bewegen sich dabei nicht; die Seite markiert mit den Meldungen den Akkord, der gerade klingt. Die Pegelanzeigen zeigen, was klingt, also auch die Vorschau.

### 5. Die Seite

**Die Folge** (Panel „Folge“, links):

- Ein **Klick** auf einen Akkord spielt ihn einzeln an. Nichts öffnet sich.
- Ein **Doppelklick** oder **F2** öffnet die Liste für diese Stelle. Der zweite Klick des Doppelklicks spielt nicht noch einmal.
- **Entf** entfernt den Akkord (der einzige bleibt); der Fokus bleibt in der Folge.
- Ein **geteilter Takt** hat in seinem Feld zwei Klickflächen, eine je Hälfte, je mit Namen und Stufe; jede lässt sich für sich anhören, ändern und entfernen.
- Der Hinweis am Akkord sagt die drei Wege. Sein zugänglicher Name nennt Akkord und Stufe und dass der Klick ihn anspielt.
- „+“ öffnet die Liste zum Anfügen wie heute.
- Die Akkordfelder behalten Größe und Farben. Während einer Vorschau der Folge ist das Feld, das klingt, markiert wie beim Song.

**In der Fußzeile des Panels** (neben Akkordfarbe und „Folgen“): eine Taste **„▶“**, die die gewählte Folge einmal spielt (bei mehreren Folgen mit ihrem Buchstaben, wie der Würfel der Folge; beim Spielen „■“), und der **Schalter „Band | Akkorde“** (zwei Stellungen, im Aussehen des Schalters „Würfel“). Die Stellung merkt sich die Seite wie Fokus/Einstellen; sie gilt für „▶“ und für „In der Folge“ der Liste.

**Die Liste** ersetzt das Fenster hinter „+“ (ein eigener Baustein der Seite, dunkel wie `.lcd-list`):

```
 Nächster Akkord nach F                      (beim Ändern: „F ersetzen (nach Am)“  [Entfernen])
 ■ kommt an  ■ führt weiter  ■ Spannung  ■ von außerhalb
 Oben steht, was nach F am nächsten liegt.

 ▌E     V      Spannung                 [Art ▸]
 ▌Em    v      Spannung, weich          [Art ▸]
 ▌Am    i      kommt an                 [Art ▸]
 ▌C     bIII   kommt an, heller         [Art ▾]
     [C] [Csus2] [Csus4] [C5] ┆C7┆ [Cmaj7] [C6] [Cadd9] ┆C9┆      ┆ ┆ = bringt einen fremden Ton mit
 ▌G     bVII   führt weiter             [Art ▸]
 …
 ─ von außerhalb der Tonart ─
 ┆Bb    bII    düster                   [Art ▸]
 ┆D     IV     heller                   [Art ▸]
 ──────────────────────────────────────────────  (bleibt beim Scrollen stehen)
 Folge: Am · F · [E7]
 [▶ Akkord] [▶ In der Folge] [Band|Akkorde] [Übernehmen] [½ Takt]
```

- Die Farbe der Gruppe steht als Balken vorn und als Tönung der Zeile; das kurze Wort steht immer da. Die Legende oben nennt die vier Gruppen, jede mit Hinweis.
- Ein **Klick auf eine Zeile** wählt den Kandidaten und spielt ihn einzeln an. Gewählt ist dabei die Art, die zur Akkordfarbe des Songs passt. Übernommen ist er damit nicht.
- **„Art“** klappt die Akkordarten des Kandidaten auf. Ein Klick auf eine Art wählt und spielt sie. Eine Art mit fremdem Ton ist gestrichelt gezeichnet; die der Akkordfarbe ist als solche zu erkennen.
- **Unten** steht die Folge mit dem Kandidaten an seiner Stelle. „▶ Akkord“ spielt ihn noch einmal, „▶ In der Folge“ die Folge mit ihm (beim Spielen „■ Stopp“, der klingende Akkord ist in der Zeile markiert), „Übernehmen“ setzt ihn ein (`addChord` oder `replaceChord`) und schließt die Liste. Ein **Doppelklick** auf eine Zeile oder eine Art übernimmt gleich, mit einem Anschlag. „½ Takt“ steht nur beim Anfügen, mit seiner Regel von heute.
- Ohne gewählten Kandidaten sind die drei Tasten gesperrt und sagen, warum. **Beim Ändern** ist der Akkord, der dort steht, schon gewählt (seine Zeile trägt „steht hier“), und „Entfernen“ steht im Kopf der Liste (gesperrt mit Grund beim einzigen Akkord).
- Tastatur: Pfeile gehen durch die Zeilen, Enter wählt und spielt wie ein Klick, Tab erreicht „Art“, die Arten und die Tasten unten, Esc schließt. Schließen beendet eine laufende Vorschau.
- Die Liste scrollt nur senkrecht; jede Zeile ist mindestens 44 px hoch; bei 360 px Breite scrollt nichts waagerecht.

**Die Erklärung:** Jede Zeile und jede Art trägt ihren Text als Hinweis (`hints.js`: nach 500 ms beim Überfahren, sofort mit dem Tastaturfokus), die Teile als Absätze. In der Liste steht der Kasten neben ihr statt über dem Element, damit die Zeilen frei bleiben, und ist dort breiter (rund 21 rem).

**Die Farben** stehen als Variablen in `app.css`, aus den vorhandenen Werten: kommt an `--lcd-ink`, führt weiter `--lcd-ink-2`, Spannung Pink (für Schrift auf dunklem Grund aufgehellt), von außerhalb `--led-off` mit gestricheltem Balken. Keine Gruppe ist nur an der Farbe zu erkennen: Das Wort steht dabei.

### 6. Texte

Alle Wortlaute sind Textbausteine mit Platzhaltern in `native/app/ui/i18n` (Deutsch und Englisch): die vier Gruppen mit ihrer Beschreibung, die kurzen Wörter und Zusätze, die Sätze der drei Teile, die dreizehn Sätze der geliehenen Akkorde, je Akkordart ein Satz zum Klang, die Sätze zu den Tönen, die Beschriftungen und Hinweise der Bedienelemente. Die deutschen Wortlaute der Regeln stehen im Anhang, die der Bedienelemente in der Skizze.

Seit der Freigabe ist der Anhang für den Plan umgebaut (2026-12-09): Jeder Satz hat einen Schlüssel in seiner Tabelle `TEXTS`, und die Regeln geben Gründe als Schlüssel mit Werten zurück statt als fertigen Text; das ist die Form, in der der Kern der Seite antwortet. Die Sätze sind dieselben (verglichen über alle Tonarten), bis auf zwei: Der Satz zum selben Grundton heißt jetzt „Derselbe Grundton, aber ein anderer Akkord darauf. …“ (vorher „aber Dur und Moll tauschen“, was zwischen einem verminderten und einem Moll-Akkord falsch wäre), und mehrere fremde Töne einer Akkordart stehen mit Komma statt mit „und“. Die Namen der Akkordarten gibt es schon (`chord.<Art>`).

### 7. Speichern

Nichts Neues wird gespeichert. Profile, `session.json` und ihre Versionen bleiben; ein Track mit Akkorden von außerhalb war schon gültig. Die Stellung des Schalters „Band | Akkorde“ liegt im Gedächtnis der Seite.

## Meine Setzungen (nicht vom Nutzer entschieden)

1. Die Tabelle der Gruppen je Stufe, darunter: die dritte Stufe in Dur „kommt an“, bVII in Moll „führt weiter“, bII in Phrygisch „Spannung“.
2. Die Liste der geliehenen Akkorde je Skalenart und ihre Wörter.
3. Die Punkte der Reihenfolge.
4. Die Dur-Dominante in Moll zählt zur Tonart (wie heute) und steht bei „Spannung“; ihr Text sagt, dass ihr Ton geliehen ist.
5. Die kurzen Wörter, alle Sätze und ihre Dreiteilung. Der Nutzer hat sie an der Skizze gesehen und korrigiert nach Gehör, wenn es in der App klingt.
6. Hinweise an den Akkordarten mit Namen, Tönen, Klang und dem Satz zu fremden Tönen; gestrichelt für eine Art mit fremdem Ton. (Er fragte, ob das Sinn macht; an der Skizze: „wirkt soweit erstmal gut“.)
7. Ein Klick auf eine Zeile wählt die Art der Akkordfarbe des Songs. (Zweimal gefragt, nicht beantwortet.)
8. Ein Klick in der Liste wählt und spielt nur; erst „Übernehmen“ oder ein Doppelklick setzt ein.
9. Einzeln klingt immer nur das Akkordinstrument, ein Anschlag, einen Takt lang; der Schalter gilt nur für die Folge.
10. „Band“ heißt: die Schichten, die im Song an sind. Die Folge klingt in ihren echten Takten und im Tempo des Songs, und zwar wie in dem Liedteil, der sie spielt (die Regel mit dem einen Teil in Abschnitt 4: A wie die Strophe, B wie der Refrain, C wie die Bridge).
11. „▶“ steht in der Fußzeile und gilt der gewählten Folge. Vorn bei Buchstabe und Schloss ist kein Platz für eine dritte Taste.
12. Der Schalter steht an „▶“ und in der Liste; seine Stellung merkt sich die Seite, nicht das Profil.
13. Geteilter Takt: zwei Klickflächen; Entf nimmt die Hälfte weg, auf der der Fokus liegt, und die andere füllt den Takt.
14. „Entfernen“ steht zusätzlich im Kopf der Liste (für die Maus), F2 öffnet sie.
15. Anhören hält einen laufenden Song an wie „Stopp“ (samt der gemerkten Stelle fürs Weitermachen), und danach läuft nichts weiter.
16. Die Liste ist eine Frage an die Sitzung, kein Teil von `derived()`.
17. `addChord` und `replaceChord` nehmen genau die Kandidaten der Regeln. Einen Akkord, den die Regeln nicht kennen, zeigt die Liste beim Ändern als eigene Zeile, solange er dort steht; ist er ersetzt, lässt er sich von Hand nicht wiederholen.
18. Das Danach der letzten Stelle ist der erste Akkord derselben Folge, gleich welche Folge im Song danach kommt.
19. Der Hinweis steht neben der Liste.
20. Nur der Generator bekommt die Liste. Englische Texte schreibe ich.
21. Die Nachricht heißt nicht `audition`.
22. Einzeln klingt immer genau ein Akkord, auch bei der Hälfte eines geteilten Takts und bei „½ Takt“.
23. Die Stufen schreibt der Kern wie heute an den Akkordfeldern (`romanDegree`), nicht wie die Skizze.

## Was dem Erbauer bleibt

- Namen: der Abschnitt in `music.json`, die Felder der Frage und der Antwort, die Nachricht der Vorschau, das Feld des Vorschau-Tracks, die Schlüssel der Texte, die Datei des Bausteins der Liste.
- Wo die Regeln im Kern liegen (bei `harmony.cpp` oder in einer eigenen Datei).
- Wie die Hülle am Ende des Vorschau-Tracks anhält, wie lange der letzte Akkord ausklingt, und wie die Meldungen der Engine als Vorschau kenntlich sind.
- Wie das Akkordinstrument beim Anhören klingt, wenn seine Schicht im Song aus ist (seine Stimme muss dafür geladen sein).
- Ob die Typen Strophe, Refrain und Bridge das Akkordinstrument in jedem Fall spielen lassen; wenn nicht, sorgt der Vorschau-Track dafür, dass es bei „Akkorde“ nie stumm bleibt.
- Wie `hints.js` den Platz neben der Liste und die Absätze lernt, ohne die Hinweise der übrigen Seite zu ändern.
- Wie die zwei Klickflächen eines geteilten Takts in das Raster passen.
- Die englischen Wortlaute.
- Der Aufbau der Tests.

## Prüfung

- **Die Regeln gegen den Anhang:** Aus ihm werden einmal die erwarteten Listen erzeugt (alle zwölf Grundtöne, alle sechs Skalenarten, jede Stelle einer festen Auswahl von Folgen, auch mit geliehenem Akkord davor und mit geteiltem Takt) und eingefroren; der Kern muss in Gruppe, Reihenfolge, Wort, Gründen samt Werten und fremden Tönen der Arten damit übereinstimmen. Die Schreibweise von Tönen kommt aus dem Kern (die Skizze schreibt in seltenen Tonarten einfacher); der Vergleich geht dort über die Tonhöhe. Die Stufen sind nicht Teil des Vergleichs.
- **Von Hand nachgerechnet,** mindestens: a-Moll nach F (E vor Em vor Am, C, G, Dm; F „bleibt“; Bdim zuletzt), a-Moll nach Am, C-Dur nach F mit den vier geliehenen, je eine prägende Stufe der vier Modi mit ihrem Ton, ein Nachbar mit Akkordart (Fmaj7 zählt wie F) und ein Nachbar, den die Tonart nicht kennt (das kann die Skizze nicht).
- **Nichts Altes ändert sich:** die eingefrorenen Werte der Logik ohne neues Annehmen außer den neuen Fällen; die Ereignisse jedes Tracks ohne das neue Feld sind dieselben (Paritäts- und Klangvergleich).
- **Aktionen:** `replaceChord` und `removeChord` mit Hälfte in `btg_logic_tests` (Grenzen, geteilter Takt, gehaltene Akkorde, derselbe Akkord ändert nichts, ein Kandidat von außerhalb wird genommen, ein Akkord, den die Regeln nicht kennen, abgelehnt, außer er steht schon dort). Die Liste beim Ändern eines Akkords, den die Regeln nicht kennen (die Zeile mehr, vorgewählt).
- **Vorschau:** Der Vorschau-Track je Art im Logiktest: Takte, Schichten, das Feld, und der eine Teil der Liedform (Kopie des ersten passenden Teils; ohne Liedform und ohne passenden Teil der Typ des Buchstabens; nie Übergang oder Crash). In den Tests der Engine der eine Anschlag (nur das Akkordinstrument, ein Einsatz, gehalten bis zum Ende des Takts) und eine Folge von mehr als acht Takten mit „Akkorde“ und dem Schlagwort „baut langsam auf“ (das Akkordinstrument spielt von Anfang an). In der App: Die Vorschau spielt einmal und hält an; die Stelle von „Los“ bleibt; das nächste „Los“ spielt den Song; das Akkordinstrument klingt auch, wenn seine Schicht aus ist; stand der Song, ist der Zustand der Sitzung vor und nach der Vorschau derselbe und nichts wurde gespeichert; lief er, ist alles wie nach einem „Stopp“.
- **Die Seite** (Oberflächen-Tests gegen die App): Klick spielt an und öffnet nichts; Doppelklick öffnet mit einer Vorschau, nicht zwei; F2; Entf, auch am einzigen Akkord und an beiden Hälften; die Liste beim Anfügen und Ändern (Titel, Reihenfolge, „steht hier“, vorgewählt); wählen, Art wählen, „In der Folge“ mit Markierung und Stopp, Übernehmen, Doppelklick; gesperrte Tasten mit Grund; der Schalter und sein Gedächtnis; die Hinweise mit ihrem Text neben der Liste; Tastatur; beide Sprachen ohne rohen Schlüssel; kein waagerechtes Scrollen bei 360 px; die Tests des alten Fensters (`chord-picker.spec.js`) sind ersetzt, nicht gestrichen.
- **Der Nutzer:** die App zum Ausprobieren mit einem Schritt. Sein Urteil gilt den Wörtern nach Gehör und dem Klang von „einzeln“ und „in der Folge“.

## Bekannte Grenzen

- Die Regeln sind eine Vereinfachung der Harmonielehre und kennen keinen Stil: Ein Schritt wie V → IV, im Blues üblich, steht nicht besonders weit oben. Die Zwölftaktform des Blues bekommt keine eigenen Regeln.
- Auf einem Touch-Bildschirm gibt es kein Überfahren: Die Erklärung ist dort nicht zu erreichen, wie alle Hinweise der App; ändern heißt dort doppelt tippen oder „Entfernen“ in der Liste.
- Eine lange Folge anzuhören dauert so lang, wie sie ist (16 Takte bei 80 bpm: 48 s); „■“ bricht ab.
- Zwischen Klick und Ton liegen der Vorlauf des Starts (0,15 s) und das Bauen des kurzen Tracks.
- Der Würfel kennt die Regeln nicht; eine gewürfelte Folge kann Akkorde enthalten, die die Liste nicht anbietet (eine Zwischendominante aus einer Würze zum Beispiel). So einen Akkord kann man behalten, anhören und ersetzen, aber nach dem Ersetzen von Hand nicht wiederholen.
- In einem Song ohne Liedform klingt die Vorschau der Folge wie eine Strophe. Der Song selbst setzt dort seine Schichten in Abschnitten von acht Takten ein; ganz gleich klingt es also nicht.
- Je Skalenart gibt es zwei bis vier geliehene Akkorde, Zwischendominanten nur die zur V in Dur.

## Gegenlesen

Ein frischer Prüfer (Opus, nur lesend, 2026-12-09) hat den Entwurf als Erbauer gelesen und die Beschreibung des heutigen Stands am Code bestätigt. Seine vier Fragen und zwei Kleinigkeiten sind eingearbeitet, alle als meine Setzungen; keine brauchte den Nutzer:

1. **Welche Anordnung hat der Vorschau-Track?** Ohne Liedform schneidet die Erzeugung in Abschnitte von acht Takten, lässt Schichten weg und setzt Fills; mit Liedform bringt jeder Teil Pegel, Dichte und Anschlag mit. Jetzt: immer ein Teil, nach der Regel in Abschnitt 4.
2. **Ein Stopp des laufenden Songs speichert** (die Stelle fürs Weitermachen). Jetzt: Die Vorschau hält den Song wie „Stopp“ an; sie selbst speichert nichts.
3. **Ein Akkord, den die Regeln nicht kennen, an der Stelle, die geändert wird.** Jetzt: eine eigene Zeile, vorgewählt; `replaceChord` nimmt auch, was schon dort steht.
4. **Geteilter Takt anhören.** Jetzt: Einzeln klingt immer genau ein Akkord, einen Takt lang.
5. Die Stufen schreibt `romanDegree` (ohne „°“, die lydische vierte als „bv“); der Anhang ist darin nicht maßgeblich.
6. „Lichter“ meinte die Anzeigen des Orts im Song; die Pegelanzeigen zeigen die Vorschau.

Nicht gegengelesen ist diese zweite Fassung. Vom Prüfer nicht gelesen: `lcd-list.js`, `app.css`, `index.html` über den Schalter hinaus.
