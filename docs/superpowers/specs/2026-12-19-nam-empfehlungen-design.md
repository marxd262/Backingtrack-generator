# Entwurf: Empfohlene Amps (Reiter „Empfohlen“ im NAM-Manager)

Stand 2026-12-19: **gebaut** auf `feat/nam-amps` nach dem Plan `docs/superpowers/plans/2026-12-19-nam-empfehlungen.md`. Davor geprüft durch einen Bauenden. Folgt auf `2026-12-18-nam-manager-v2-design.md` (Manager mit Reitern, Karten, Klang-Tags, automatische Wahl) und Teil 4 von `2026-12-18-pegel-und-nam-design.md` (Empfehlungen, damals zurückgestellt). Zweig: `feat/nam-amps`. Kandidaten der Recherche: `2026-12-19-nam-empfehlungen-kandidaten.md`; die Auswahl des Nutzers unten.

## Anlass und Ziel

Der Nutzer (2026-12-19): ein Startset ohne Suchen. „Wir bauen eine Seite für die empfohlenen Amps, ähnliche Seite wie die Bibliothek. Ich will am Ende mehrere empfohlene Amps haben pro Klang“, auch Aufnahmen mit Zusatzeffekten wie Fuzz. Seine Wahl: die Karten zeigen Angaben aus unserer Liste (Weg A unten). Die Liste hat er auf einer Auswahlseite aus 55 Kandidaten gewählt.

**Ziele**
1. Ein Reiter **„Empfohlen“** im Manager, aufgebaut wie die Bibliothek: Karten, Filter nach Klang, Suche.
2. Je Klang mehrere Empfehlungen; Aufnahmen mit Pedal als solche erkennbar.
3. **Holen** mit einem Klick (nach der einmaligen Anmeldung bei TONE3000); das Profil kommt mit seinen Tags in die Sammlung, die Stile wählen es danach automatisch.

**Keine Ziele:** „Alle holen“ (Laden in Mengen: Bedingungen von TONE3000); Vorhören vor dem Holen in der App (unsere Probe braucht die Datei; vorgehört wird auf TONE3000); eine Liste aus dem Netz (sie kommt mit der App); eigene Suche im Katalog.

**Darf nicht passieren:** ein Profil, das doppelt geholt wird; eine Karte ohne Ersteller und Lizenz (Pflicht von TONE3000); ein Holen ohne Klick des Nutzers.

## Wege

| Frage | Wege | Entschieden |
|---|---|---|
| Was eine Empfehlung vor dem Holen zeigt | **A** Angaben aus unserer Liste (Titel, Ersteller, Lizenz, Bildadresse, Tags, Pedal); **B** nur Tone-ID und unser Klang-Tag, der Rest erst nach dem Holen | **A, seine Wahl**: die Seite wirkt wie die Bibliothek. Kosten: die Liste muss gepflegt werden; ob eine kleine, von Hand gewählte Liste als „Spiegeln des Katalogs“ zählt, ist nicht bestätigt (meine Einschätzung: nein) |
| Wo die Liste liegt | in der App (`sound.json`) oder aus dem Netz | in der App (meine Setzung): kein Server, keine Anfrage ohne Klick |
| Wie geholt wird | `prompt=load_tone&tone_id=…` (für Apps, die Tone-IDs speichern) oder die Auswahlseite | `load_tone` (meine Setzung): dokumentierter Zweck, kein Suchen nötig |

## Die Liste (Auswahl des Nutzers, 2026-12-19)

| Klang | Tone-IDs |
|---|---|
| Clean | 69174 Fender Deluxe Reverb Reissue Iconic Clean A2 · 104093 Two-Rock SSS Ultimate Clean · 10912 Roland JC 120B Jazz Chorus · 68983 Engelic Clean |
| Warm | 88775 Fender Super Reverb 1965 Edge of Breakup A2 · 101934 Tone King Imperial MKII Edge of Breakup A2 · 110434 Matchless HC-30 EF86 Edge of Breakup |
| Chime | 82521 1964 VOX AC30 Top Boost Super Twin Edge of Breakup A2 · 2696 VOX AC30 Top Boost Greenback |
| Crunch | 90842 Fender Tweed Deluxe 5E3 1957 Crunch A2 · 80590 1967 Marshall Super Bass „REX“ Crunch A2 · 110434 (wie bei Warm) |
| Drive | 98643 Marshall JMP-100 2203/JCM800 1975 Drive A2 · 117833 Friedman BE-100 Deluxe BE Channel Drive · 108393 Soldano SLO-100 Drive · 86614 Two-Rock CRS + Bad Cat Era 30 mit Silver Klon (Pedal: Klon) |
| High Gain | 106343 Mesa Boogie Dual Rectifier Rev F Red + OD808 (Pedal: Maxon OD808) · 115002 Peavey 5150 Block Letter Boosted (Pedal: TS9) · 89509 Diezel VH4 Channel III A2 · 87866 Mesa 90s Dual Rectifier RI Red Modern Full Rig |
| Fuzz | 47240 British Stoner Doom Essentials (Pedale: Fuzz Face, Big Muff, Green Russian) · 28676 Marshall JTM45 with Fuzz Pedals (Pedal: Tone Bender) |
| Bass Warm | 28202 Ampeg SVT Classic with 6x10 · 26828 Ampeg B-15 Fliptop · 5865 Ampeg BA-210 V2 |
| Bass Growl | 29376 Ampeg SVT 4 Pro (Modell „Dirt – Full Rig“) · 30750 Acoustic 320 with Ampeg Cab |
| Bass Drive | 27698 Darkglass B7K Ultra (Pedal: B7K) · 21 Pultec EQ – SansAmp Drive – Ampeg SVT (Pedal: SansAmp) · 5832 Agressive Metal Bass Full Rig |

Ein Ton, der bei zwei Klängen steht (110434), ist **ein** Eintrag mit beiden Tags. Je Eintrag: Tone-ID, Titel, Ersteller, Lizenz, Link, Bildadresse (die von der Seite des Tones; fehlt sie, das Amp-Symbol), Tags, Pedal (Text oder keines), wahlweise der Name des Modells.

## Verhalten

- **Reiter:** Bibliothek · **Empfohlen** · Hinzufügen · Einstellungen.
- **Oben:** Filter nach Klang mit Anzahl („Alle“, Clean … Bass Drive, nur Klänge mit Empfehlungen), Suche (Titel, Ersteller, Pedal, Tags).
- **Karte:** Bild, T3K-Zeichen, Titel, „von <Ersteller> · Lizenz: <Lizenz>“, die Tags, bei Pedal „mit Pedal: <Pedal>“; Knöpfe **„Holen“** und **„Auf TONE3000 anhören ↗“** (öffnet die Seite des Tones im Browser des Systems).
- **Schon in der Sammlung** (ein Profil mit dieser Tone-ID in der Herkunft): statt „Holen“ „✓ In der Sammlung“ (nicht klickbar). Kein zweites Holen.
- **Holen:** beim allerersten Mal die Partnerschaftsseite (wie bisher), dann das Fenster von TONE3000 mit `load_tone` für diese Tone-ID (Anmeldung beim ersten Mal; danach bestätigt man dort nur). Das Modell: das in der Liste genannte, sonst wie heute (A2 zuerst). Das Profil kommt in die Gruppe mit dem Namen seines ersten Klangs („Clean“, „Bass Drive“ …), mit genau den Tags der Liste und der Herkunft von TONE3000. Während des Holens zeigt die Karte „wird geholt …“; ein Abbruch oder Fehler steht als Meldung oben (wie bei der Suche).
- Ein geholtes Profil wählt die automatische Wahl ab dem nächsten Stil oder Song (wie jedes andere).

### Das Fenster von TONE3000 bleibt offen (Wunsch des Nutzers, 2026-12-19)

„Wenn ich über den Manager auf TONE3000 zugreife, will ich nicht, dass sich TONE3000 nach jedem Download schließt … dass es beim Manager offen bleibt, bis man es bewusst schließt.“

- Gilt für alles, was der Manager öffnet: „Bei TONE3000 suchen“ (Reiter Hinzufügen) und „Holen“ (Reiter Empfohlen). Aus dem Amp-Fenster einer Schicht bleibt es wie heute (ein Profil für diese Schicht, dann zu).
- Nach einer Wahl lädt die App das Profil im Hintergrund und zeigt im selben Fenster wieder die Auswahl von TONE3000 (die Anmeldung bleibt). Man kann gleich den nächsten Ton wählen.
- „Holen“ auf einer weiteren Karte, während das Fenster offen ist: dasselbe Fenster zeigt diesen Ton.
- Mehrere Wahlen schnell hintereinander werden nacheinander geladen, keine geht verloren.
- Geschlossen wird es nur mit dem Schließen-Knopf des Fensters (oder beim Beenden der App). Der Manager zeigt jedes angekommene Profil unter „Zuletzt hinzugefügt“ bzw. auf seiner Karte („✓ In der Sammlung“).

## Was sich ändert (Richtung)

- **Daten:** `sound.json` `amps.recommended` (die Liste); die Seite bekommt sie über `tables()`.
- **Hülle:** `Tone3000` bekommt das Laden einer gegebenen Tone-ID (`load_tone`, wahlweise mit Modellname); das Ergebnis wie heute (`tone3000`-Ereignis mit Text, Name, Herkunft, Gruppe) plus die Tags aus der Liste.
- **Seite:** `nam-manager.js` bekommt den Reiter; das Hinzufügen läuft über `namAdd` mit `group` und `tags`.

## Nach der Prüfung durch einen Bauenden (2026-12-19; sieben Fragen, hier entschieden)

- **`load_tone` laut Dokumentation** (tone3000.com/api, github.com/tone-3000/api, 2026-12-19): dieselbe Anmeldung wie `select_tone` (`code`, `state`, `tone_id` in der Rückleitung, derselbe Tausch gegen den Zugangsschlüssel). Angemeldet und der Ton öffentlich: „redirected straight back“, keine weitere Seite; das Holen ist trotzdem eine Anfrage des Nutzers (sein Klick). Ein gelöschter oder privater Ton: TONE3000 zeigt eine Fehlerseite mit der Möglichkeit, einen Ersatz zu wählen (dann eine andere `tone_id` in der Rückleitung: sie gilt). `architecture=2` wird mitgegeben (sonst laut README nur A1).
- **Offen bleibendes Fenster:** TONE3000 kennt keine Mehrfachwahl; jede Wahl endet mit einer Rückleitung. Die App fängt sie ab und lädt im selben Fenster die Auswahl neu (neuer `state` und neuer Prüfschlüssel; die Anmeldung bleibt in den Cookies des Fensters).
- **Tags:** die Liste gibt `tags` ausdrücklich mit (Wörter aus `amps.tags`); sie gelten für ein neues Profil. Ein Profil, das schon da ist (gleicher Inhalt), behält seine Tags.
- **„In der Sammlung“:** ein Profil mit dieser Tone-ID in der Herkunft. Ein von Hand hinzugefügtes gleiches Profil erkennt die Karte nicht; „Holen“ legt es dann trotzdem nicht doppelt ab (gleicher Inhalt, siehe NAM-Sammlung), es bekommt nur die Herkunft dazu, falls es keine hat.
- **Nach dem Holen** gelten in der Bibliothek die Angaben von TONE3000 (die Herkunft), auf der Empfehlung die der Liste.
- **Modellname:** verglichen ohne Groß/klein, Bindestriche aller Art gleich; fehlt er, das erste A2-Modell (wie heute).
- **Gruppenname:** der Anzeigename des ersten Tags; er ist deutsch und englisch gleich (Clean, Warm, Chime, Crunch, Drive, High Gain, Fuzz, Bass Warm, Bass Growl, Bass Drive); fehlt die Gruppe, wird sie angelegt.
- **Zuordnung der Antwort:** das Ereignis `tone3000` nennt `toneId`; die Karte zeigt „wird geholt …“, bis ein Profil dieser Tone-ID da ist oder eine Meldung kommt.

## Meine Setzungen (Kosten, falls falsch)

1. Der Reiter steht zwischen Bibliothek und Hinzufügen.
2. Geholte Profile kommen in eine Gruppe nach ihrem Klang (falls er „ohne Gruppe“ oder die Ziel-Gruppe des Reiters Hinzufügen will: eine Zeile).
3. Die Tags der Liste ersetzen die geratenen (die Liste weiß es besser).
4. Bei Tönen mit mehreren Modellen das erste A2-Modell, außer die Liste nennt eins (heute nur 29376 „Dirt – Full Rig“, vom Nutzer so gewählt).
5. Die Liste kommt mit der App; Änderungen bei TONE3000 holen wir mit dem nächsten Update nach.

## Ungeprüft

`load_tone` mit dem öffentlichen Schlüssel einer freien App (dokumentiert, nicht ausprobiert); die Bildadressen (aus den öffentlichen Seiten gelesen, mit dem Größen-Zusatz von TONE3000); ob die zweite Zahl auf den Seiten Favoriten oder Kommentare sind (für die Liste ohne Bedeutung).
