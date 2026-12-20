# Entwurf: NAM-Manager neu (Reiter, Karten, Klang-Tags, automatische Wahl, Klangprobe)

Stand 2026-12-18: **gebaut** auf `feat/nam-amps` nach dem Plan `docs/superpowers/plans/2026-12-18-nam-manager-v2.md`. Davor geprüft durch einen Bauenden (acht Fragen, alle hier entschieden). Folgt auf `2026-12-18-nam-sammlung-design.md` (Ordner als Sammlung, Gruppen, erster Manager; gebaut auf `feat/nam-amps`). Skizze, vom Nutzer mit „das sieht gut aus“ angenommen: `.superpowers/nam-manager-skizze/index.html` (nicht im Repo). Seine Entscheidungen im Gespräch am 2026-12-18 sind als solche markiert, alles andere ist meine Setzung (Liste am Ende).

## Anlass und Ziel

Der Nutzer (2026-12-18) fand den ersten Manager unübersichtlich: je Profil drei schwere Knöpfe, ein Gruppenwähler je Zeile, umbrechende Namen, kein klarer Aufbau. Wofür er ihn öffnet: **hinzufügen, sortieren, aufräumen**. Dazu ein neuer Wunsch: **Profile bekommen Tags, und die Musikrichtungen wählen damit selbst einen passenden Amp**, „ohne manuelles Anpassen die Vorteile von dem besseren Klang“.

**Ziele**
1. Ein ruhiger Manager mit drei Reitern: **Bibliothek, Hinzufügen, Einstellungen** (seine Vorgabe).
2. In der Bibliothek **eine Karte je Amp, mit Bild wie bei TONE3000** (seine Vorgabe).
3. **Klang-Tags** an jedem Profil; ein Stil wählt je Schicht ein Profil mit dem Tag seines Klangs.
4. **Klangprobe** auf jeder Karte, mit wählbaren Beispielen, Standard eine Mischung (seine Vorgabe).
5. **Einstellungen:** Ablageort und ob A2-Modelle standardmäßig Lite oder Full spielen (seine Vorgabe), dazu die automatische Wahl ein/aus.

**Keine Ziele:** Musikrichtungen als Tags (verworfen, unten); eigene Suche im Katalog von TONE3000 (die freie Stufe hat nur die Auswahlseite); Aufnahmen trockener Gitarren mitliefern; mehrere Ordner; Gruppen im Manager umbenennen oder löschen (Explorer).

**Darf nicht passieren:** ein Profil oder Tag, das nach Umbenennen oder Verschieben verloren ist; eine automatische Wahl, die einen Amp, den der Nutzer von Hand gewählt hat, ohne Stilwechsel überschreibt; ein Song, der nach Neuladen mit derselben Variante anders klingt; eine Klangprobe, die nach dem Schließen des Managers weiterklingt; die Pflichten von TONE3000 verletzt (Ersteller, Lizenz, „Powered by TONE3000“ sichtbar).

## Wege

| Frage | Wege | Entschieden |
|---|---|---|
| Was ist ein Tag? | **A** der Klang (Clean, Crunch, …), passend zu dem, was jeder Stil je Schicht schon wählt; **B** Musikrichtungen, frei | **A, seine Wahl** („Tags als Klang, so wie du vorschlägst“): ein Profil deckt viele Stile ab |
| Mehrere Profile mit demselben Tag | **A** ein Favorit je Tag; **B** jeder neue Song würfelt | **B, seine Wahl**; meine Ergänzung: gewürfelt mit der Variante, dieselbe Variante gibt denselben Amp |
| Klangprobe | **A** feste kurze Probe; **B** vier Takte des aktuellen Songs | **A, seine Wahl**; mehrere Beispiele zur Wahl, Standard „Mischung“ (sein Vorschlag nach dem Vorbild von TONE3000) |
| Wie die Probe entsteht | **A** live mit der Klangerzeugung der App (Noten + das Profil auf der einen Schicht); **B** mitgelieferte Aufnahmen trockener Gitarren durch das Modell | **A, seine Wahl** („mit Live-Probe“): keine Dateien, keine Rechtefrage, Lite/Full hörbar |

## Was die Recherche ergab (2026-12-18, tone3000.com/api, github.com/tone-3000/api, API-Bedingungen)

- Ein Ton hat `tags` (Liste von `{ id, name }`), frei, ohne beschriebenes Vokabular; Beispiel in der Doku „clean“ und „high-gain“. Ein Feld für Gain oder Klang gibt es nicht. `makes` nennt das Gerät.
- Hörproben liefert die Schnittstelle nicht; Vorhören gibt es nur auf der Auswahlseite von TONE3000 (`preview=true`, schon genutzt).
- Die Bedingungen sagen zu Tags und Vorhören in fremden Apps nichts; Ersteller, Metadaten und Lizenz dürfen nicht versteckt werden.

## Verhalten

### Bibliothek
- **Oben:** Filter „Alle“ und je Gruppe einer, mit Anzahl (eine leere Gruppe mit 0); „+ Gruppe“; ein Suchfeld (Name und Tags); rechts „Probe: [Mischung ▾]“.
- **Karten** in einem Raster, nach Gruppen geordnet („Ohne Gruppe“ zuerst; bei einem Gruppenfilter nur diese). Je Karte:
  - Kopf: das Bild von TONE3000 (`origin.image`), sonst ein schlichtes Amp-Symbol; darauf das T3K-Zeichen (Profil von TONE3000), „A2“ (SlimmableContainer), das „…“-Menü, „▶ Anhören“.
  - Darunter: Name (Dateiname), bei TONE3000 „von <Ersteller> · Lizenz <Lizenz>“, sonst „eigene Datei“; die Tags als farbige Marken (Gitarre türkis, Bass pink); „+ Tag“.
  - Ein Profil, das nicht spielt: Hinweis „Kein spielbares Profil. Löschen oder ersetzen.“, kein Anhören, keine Tags.
- **„…“-Menü:** Umbenennen (Name wird zum Eingabefeld, Enter nimmt, Escape bricht ab), In Gruppe verschieben ▸ (die Gruppen, „Ohne Gruppe“), Auf TONE3000 ansehen ↗ (nur bei Herkunft TONE3000), Löschen … (Rückfrage auf der Karte, dann Papierkorb).
- **Verschieben auch durch Ziehen** einer Karte auf einen Gruppenfilter.
- **„+ Tag“** öffnet eine Auswahl auf der Karte: die Gitarren-Tags und die Bass-Tags zum An- und Abwählen, „Fertig“. Mehrere Tags je Profil.

### Hinzufügen
- Oben „Ziel-Gruppe: [▾]“ mit allen Gruppen und „+ Neue Gruppe …“. Ersetzt das Anklicken einer Gruppe als Ziel.
- Zwei gleich große Felder: **Bei TONE3000 suchen** (wie bisher, Partnerschaftsseite beim ersten Mal) und **Datei hinzufügen** (Ablagefläche für eine oder mehrere `.nam`-Dateien, dazu „Dateien auswählen …“).
- Darunter „Zuletzt hinzugefügt“: die in dieser Sitzung der App hinzugefügten Profile mit Gruppe und Tags.
- Ein Profil, das schon da ist (gleicher Inhalt, gleiche Tone-id), wird nicht doppelt abgelegt; die Liste sagt „schon in der Sammlung als …“.

### Einstellungen
- **Ablageort:** Pfad, „Ändern …“, „Im Explorer öffnen“, der Hinweis zu Unterordnern (wie bisher).
- **Qualität für A2-Modelle:** Lite oder Full als Standard. Gilt für jede Schicht, die ein A2-Profil spielt und nicht im Amp-Fenster eigens umgestellt ist.
- **Wo die Einstellungen liegen:** app-weit im Speicher der Sitzung (bei `nam.json`), nicht im Zustand eines Songs und nicht im Rückgängig; die Seite liest sie aus `derived()`.
- **Qualität je Schicht hat drei Stände:** eigens Full, eigens Lite, nicht eingestellt (dann die Standard-Qualität). Dafür merkt sich `amps[layer]` auch ein ausdrückliches Lite.
- **Automatische Wahl:** „Stile wählen NAM-Profile automatisch“, an oder aus (Standard an), mit einer Zeile, was der jetzige Stil mit der Sammlung spielen würde.
- Diese Einstellungen gelten für die ganze App und bleiben über Neustarts.

### Klang-Tags
- **Gitarre:** Clean, Warm, Chime, Crunch, Drive, High Gain, Fuzz. **Bass:** Bass Warm, Bass Growl, Bass Drive.
- Abbildung der Presets, die die Stile wählen (`music.json` `styles[].amps`): clean, cleanjc → Clean; warm → Warm; chime → Chime; crunch → Crunch; drive → Drive; highgain, metal → High Gain; fuzz → Fuzz; basswarm → Bass Warm; bassgrowl → Bass Growl; bassdrive → Bass Drive. „off“ hat kein Tag (die Schicht bleibt ohne Amp).
- Die Tags hängen an der id des Profils (dem Inhalt), wie die Herkunft: Umbenennen und Verschieben ändern nichts.
- **Gleicher Inhalt** (schon in der Sammlung): Tags und Herkunft des vorhandenen Profils bleiben; eine Herkunft kommt nur dazu, wenn es noch keine hat, Vorschlags-Tags nur, wenn es noch keine hat.
- **Beim Hinzufügen von TONE3000** bekommt ein Profil ohne Tags seine ersten: aus den `tags` des Tones (bekannte Namen, ohne Groß/klein, „-“ und „_“ wie Leerzeichen: clean, warm, chime, crunch, drive/overdrive/distortion, high gain/high-gain/metal, fuzz; „bass“ zusammen mit einem Klang ergibt den Bass-Tag), sonst aus Wörtern des Titels (dieselben, dazu „edge of breakup“ → Clean und Crunch). Eigene Dateien: aus dem Dateinamen nach derselben Regel. Gefundenes ist ein Vorschlag, den der Nutzer auf der Karte ändert.

### Automatische Wahl
- Wenn die Einstellung an ist und ein Stil gewählt wird (auch ein Werksprofil, der erste Song, „Überraschung“ mit neuem Stil): je Schicht nimmt der Stil sein Preset wie bisher; trägt mindestens ein spielbares Profil das Tag dieses Presets, wählt er eines davon für die Schicht. Gibt es keines, bleibt das Preset.
- **Würfeln:** unter den Profilen mit dem Tag (je Inhalt einmal, in der Folge der Sammlung), Platz = aus Variante und Schicht berechnet. Dieselbe Variante und dieselbe Sammlung geben denselben Amp.
- **Ein neuer Song** (neue Variante) würfelt neu, aber nur auf Schichten, deren Amp automatisch gewählt war. Von Hand gewählt (Amp-Fenster: Preset oder Profil) bleibt, bis ein Stil gewählt wird.
- Ändert sich die Sammlung (Tag gesetzt, Profil gelöscht), wählt die App nicht von selbst neu; das nächste Wählen eines Stils oder ein neuer Song nimmt den neuen Stand. Ein automatisch gewähltes Profil, das gelöscht wird, verhält sich wie jedes fehlende („fehlt“, das Preset spielt).
- Im Amp-Fenster ist ein automatisch gewähltes Profil als solches erkennbar (eine kleine Marke „automatisch“).

- **Beim Start der App** ist die Sammlung erst nach dem ersten Lesen des Ordners da. Dieses erste Lesen zählt für automatische Schichten ohne gewähltes Profil wie ein neuer Song: dann wird gewürfelt. Spätere Lesungen ändern die Wahl nicht (oben).
- **Würfeln in fester Folge:** die Kandidaten nach id geordnet, nicht nach der Folge des Ordners (die kann zwischen Starts wechseln).
- **Gespeichert wird die Wahl, nicht die Regel:** ein Song oder Profil merkt sich das gewählte Profil und ob es automatisch gewählt war (`amps[layer]` bekommt dafür ein Feld). Ein eigenes Profil zu laden übernimmt dessen Amps wie heute und würfelt nicht; ein Werksprofil ist ein Stil und würfelt.
- **Welche Schichten:** Akkorde und Lead mit den Gitarren-Tags, der Bass mit den Bass-Tags; eine Schicht, deren Stimme keinen Amp spielt (Orgel, Synth), wird übersprungen. Ein Profil mit Gitarren- und Bass-Tags kann auf beiden gewählt werden.

### Klangprobe
- „▶ Anhören“ auf einer Karte spielt die gewählte Probe einmal durch dieses Profil; ein zweiter Klick oder „▶“ auf einer anderen Karte beendet sie bzw. ersetzt sie; Schließen des Managers beendet sie. Spielt ein Song, hält er an (wie beim Probehören von Akkorden).
- **Proben für Gitarre:** Mischung (Standard, etwa 10 s: Akkorde leise angeschlagen, dieselben kräftig, eine kurze Einzeltonlinie), Akkorde (lockerer Rhythmus über vier Akkorde), Riff (abgedämpfte Powerchords, treibend), Melodie (Einzeltöne mit langen Tönen). **Für Bass:** Mischung, Fingerbass-Linie, Plektrum treibend.
- Ein Profil, das nur Bass-Tags trägt, bekommt die Bassproben, jedes andere die Gitarrenproben.
- Das Profil wird für die Probe erst beim Anhören geladen (das erste Anhören eines A2-Modells kann einen Moment dauern).
- Gespielt mit der Standard-Gitarre bzw. dem Standard-Bass der App, trocken bis auf diesen Amp (Gain, EQ in der Mitte; Mix 1), in der Qualität der Einstellung; die Lautstärke wie die Wiedergabe ohne Mischpult-Änderungen.
- Die gewählte Probe bleibt gemerkt (über Neustarts).

## Was sich an den Schnittstellen ändert (Richtung; die Namen legt der Plan fest)

- **Sitzung:** Tags je id (neben der Herkunft in `nam.json`), eine Aktion zum Setzen; die Einstellungen (Standard-Qualität, automatische Wahl, gewählte Probe) app-weit im Speicher der Sitzung; die automatische Wahl in der Stelle, an der der Stil heute seine Amps setzt, und beim neuen Song; `amps[layer]` merkt, ob automatisch gewählt; `derived().nam` mit `tags`; ein Merkmal „automatisch“ je Schicht für das Amp-Fenster; die Standard-Qualität geht in den Feinwert `full`, wo die Schicht keinen eigenen hat.
- **Hülle:** TONE3000 liefert die `tags` des Tones mit; die Tags beim Hinzufügen (Abbildung oben); die Klangprobe als Vorschau wie die der Akkordauswahl (feste Noten aus den Daten des Kerns, ein Feinwert-Satz nur für die Probe), anhalten beim Schließen.
- **Daten:** die Proben als feste Noten in den Daten des Kerns.
- **Seite:** `nam-manager.js` neu aufgebaut nach der Skizze; Amp-Fenster: Marke „automatisch“.

## Meine Setzungen (Kosten, falls falsch)

1. Die zehn Tags und die Abbildung der Presets (falls er andere will: eine Tabelle).
2. Würfeln mit der Variante, dieselbe Variante denselben Amp (falls er bei jedem Laden neu würfeln will: eine Zeile).
3. Ein neuer Song würfelt nur automatisch gewählte Schichten neu; von Hand Gewähltes bleibt bis zum nächsten Stil.
4. Eine geänderte Sammlung ändert die Wahl nicht sofort, erst beim nächsten Stil oder Song.
5. Tags von TONE3000 und aus dem Titel als Vorschlag, nur für ein Profil ohne Tags.
6. Suchfeld und „Zuletzt hinzugefügt“ (aus der Skizze, nicht von ihm verlangt; beides lässt sich weglassen).
7. Verschieben auch durch Ziehen auf einen Gruppenfilter.
8. Die Proben spielen mit der Standard-Gitarre und dem Standard-Bass der App, nicht mit der Stimme des Songs.
9. Automatische Wahl standardmäßig an.
10. Die Marke „automatisch“ im Amp-Fenster.
11. Das erste Lesen der Sammlung nach dem Start würfelt automatische Schichten ohne Profil; die Kandidaten in der Folge der ids.
12. Ein Song merkt sich die gewählten Profile und ob automatisch; ein eigenes Profil zu laden würfelt nicht, ein Werksprofil schon.
13. Gitarren-Tags für Akkorde und Lead, Bass-Tags für den Bass; Schichten ohne Amp-Stimme übersprungen.
14. Qualität je Schicht mit drei Ständen (Full, Lite, Standard der Einstellung).
15. Die Einstellungen app-weit bei `nam.json`, außerhalb von Zustand und Rückgängig.

## Für den Bau offen

Die Noten der Proben (Akkorde, Rhythmen, Tonarten, Längen) und welche Stimme „Standard-Gitarre“ und „Standard-Bass“ genau ist; die Formel des Würfelns; Namen der Aktionen, Felder und Dateien; das Aussehen im Rack-Stil der App nach der Skizze; Texte deutsch und englisch.
