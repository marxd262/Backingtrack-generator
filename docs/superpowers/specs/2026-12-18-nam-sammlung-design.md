# Entwurf: NAM-Sammlung (Ordner, Gruppen, Manager)

Stand 2026-12-18: **gebaut** auf `feat/nam-amps` nach dem Plan `docs/superpowers/plans/2026-12-18-nam-sammlung.md` (Abweichung: der gewählte Ordner steht in `nam-folder.json` im Speicherordner, nicht in der Einstellungsdatei des Fensters). Davor geprüft durch einen Bauenden (vier Fragen, alle hier entschieden). Folgt auf `2026-12-18-pegel-und-nam-design.md` (NAM abspielen, laden, TONE3000). Zweig: `feat/nam-amps` (noch nicht in develop). Vom Nutzer im Gespräch freigegeben am 2026-12-18 („passt so, schreib den Entwurf“), dieser Text noch nicht.

## Anlass und Ziel

Der Nutzer (2026-12-18), nachdem er die ersten Profile von TONE3000 geladen hatte: Ein Profil, das er für den Bass geladen hat, soll auch bei den Akkorden wählbar sein („nicht so stark trennen“; seit `06fbb84` gebaut). Dazu will er einen Manager für alle NAM-Profile, in dem er sie sieht, umbenennt, löscht und herunterlädt; einen Speicherort, den er wählt; und Gruppen, weil er Profile auch selbst hinzufügt. Seine Entscheidung: **Der Ordner ist die Sammlung, Unterordner sind die Gruppen** (Weg A unten).

**Ziele**
1. Ein Ort für alle Profile: ein Ordner, den der Nutzer wählt und auch im Explorer pflegen kann.
2. Ein Manager für die ganze App: alle Profile nach Gruppen, umbenennen, in eine Gruppe verschieben, löschen, Gruppe anlegen, aus Datei hinzufügen, bei TONE3000 suchen.
3. Die Amp-Wähler zeigen die Profile nach Gruppen.

**Keine Ziele:** mehrere Ordner zugleich; Ziehen und Ablegen im Manager; eine Suche in der eigenen Sammlung; Gruppen im Manager umbenennen oder löschen (geht im Explorer); eine Dauerüberwachung des Ordners; Bündel von TONE3000.

**Darf nicht passieren:** eine Datei des Nutzers, die ohne seinen Klick verschwindet oder überschrieben wird; ein Song, der nach Umbenennen oder Verschieben eines Profils nicht mehr findet, was er spielt; Angaben von TONE3000 (Ersteller, Lizenz), die nach Umbenennen verloren gehen (Pflicht von TONE3000, sie zu zeigen).

## Wege

| Weg | Was | Für | Gegen |
|---|---|---|---|
| **A (gewählt)** | Der Ordner ist die Sammlung: jede `.nam`-Datei darin ist ein Profil, ihr Name ist der Dateiname, Unterordner sind Gruppen | Explorer und App sehen dasselbe; selbst Hinzufügen ist Ablegen | Die App muss den Ordner lesen; Löschen trifft echte Dateien |
| B | Der Ordner ist nur der Ablageort der App; Namen und Gruppen stehen in einer Liste der App | Nichts im Ordner kann die App überraschen | Ablegen im Explorer reicht nicht; zwei Wahrheiten |

**Technisch (meine Setzung):** Die Hülle besitzt den Ordner (Dateien lesen, umbenennen, verschieben, in den Papierkorb, Unterordner anlegen; JUCE `File`). Die Sitzung im Kern behält, was sie heute hat: die Wahl je Schicht (die id), `derived().nam` und `derived().ampMissing`, und die Herkunft von TONE3000. Gegenweg: den Speicher des Kerns (`Storage`, ein flacher Ordner mit festen Namen) um Pfade, Auflisten und Löschen erweitern. Verworfen, weil die Sitzung dann Dateisystem-Regeln (Papierkorb, Namenskonflikte, Laufwerke) tragen müsste, die sie sonst nirgends hat.

## Verhalten

**Ordner**
- Startordner: `Dokumente\Backingtrack Generator\NAM-Profile`, beim ersten Bedarf angelegt. Der gewählte Ordner steht in den Einstellungen der Hülle (dieselbe Datei wie Audio-Gerät und Fensterlage).
- **Umzug beim ersten Start:** Die heutigen Profile (`nam-<id>.nam` im App-Ordner, Namen aus `nam.json`) kommen als `<Name>.nam` in den Startordner, ohne Gruppe. Danach liegen sie nur noch dort. Was im App-Ordner bleibt, ist die Herkunft je id. Eine alte Datei wird erst gelöscht, wenn ihre Kopie im Ordner gelesen wurde und dieselbe id hat; scheitert das (Ordner nicht beschreibbar), bleibt sie liegen und der Umzug versucht es beim nächsten Start wieder. Bis dahin spielt die App sie aus dem App-Ordner.
- **„Ändern …“** wählt einen anderen Ordner (Dialog des Systems). Es wird nichts verschoben. Songs, deren Profil im neuen Ordner fehlt, zeigen „fehlt“ und spielen ihr Preset (wie heute).
- **„Im Explorer öffnen“** zeigt den Ordner.
- Die App liest den Ordner, wenn der Manager oder ein Amp-Fenster aufgeht, und nach jeder eigenen Änderung. Eine laufende Wiedergabe liest ihn nicht neu.

**Profile**
- Ein Profil ist eine `.nam`-Datei im Ordner oder in einem Unterordner. Ihr angezeigter Name ist der Dateiname ohne `.nam`.
- Seine id ist wie heute der Hash des Inhalts (`namModelId`). Songs merken sich die id, nicht den Pfad: Umbenennen und Verschieben ändern nichts an ihnen.
- Eine Datei, die kein spielbares Modell ist, steht im Manager mit dem Hinweis „kein spielbares Profil“ und fehlt in den Amp-Wählern.
- Derselbe Inhalt zweimal (zwei Dateien): beide stehen im Manager; die Amp-Wähler zeigen ihn einmal (die erste in der Reihenfolge der Liste).
- **Umbenennen** benennt die Datei um. Zeichen, die Windows in Dateinamen nicht erlaubt, werden ersetzt. Gibt es den Namen in der Gruppe schon, kommt „ (2)“ dazu.
- **Gruppe ▾** verschiebt die Datei in den Unterordner (oder nach oben: „Ohne Gruppe“), mit derselben Regel bei gleichem Namen.
- **Löschen** fragt einmal nach und legt die Datei in den Papierkorb.
- **Aus Datei hinzufügen** kopiert die gewählte Datei in die gerade gewählte Gruppe des Managers (sonst nach oben). Das bisherige „NAM-Datei laden …“ und Ablegen im Amp-Fenster bleiben und kopieren nach oben, dann wählt das Fenster das Profil für seine Schicht wie heute.
- **Bei TONE3000 suchen** (Ablauf wie heute) speichert in die gewählte Gruppe des Managers, aus dem Amp-Fenster nach oben, unter dem Titel des Tones. Die Herkunft (Ersteller, Lizenz, Bild, Link) merkt sich die App zur id und zeigt sie auch nach Umbenennen und Verschieben.

- **Schon in der Sammlung (meine Setzung):** Hinzufügen aus Datei schreibt nichts, wenn eine Datei mit derselben id schon im Ordner liegt; das Fenster wählt die vorhandene und sagt „schon in der Sammlung als …“. Die Suche bei TONE3000 lädt nichts herunter, wenn ein Profil mit derselben Tone-id (aus der Herkunft) schon da ist, und wählt dieses. Ein vorhandenes Profil ohne Herkunft bekommt die neue; eines mit Herkunft behält seine.
- **Löschen oder Umbenennen eines gewählten Profils:** Die Wahl im Song bleibt. Nach Löschen zeigt das Fenster „fehlt“ und das Preset spielt, sofort, auch während der Wiedergabe (die Hülle vergisst den Text der id, der Player bekommt die Einstellungen neu). Nach Umbenennen zeigen Wähler und Hinweise den Namen aus der Sammlung; der im Song gemerkte Name (`namName`) gilt nur noch, wenn das Profil fehlt.
- **Art** eines Eintrags ist die Architektur des Modells (für „A2“ und den Schalter Qualität). Das Feld `kind` (für welche Schicht geladen) entfällt.

**Gruppen**
- Eine Gruppe ist ein Unterordner. Tiefer liegende Ordner erscheinen als „Bass / Fender“.
- **Neue Gruppe** legt einen Unterordner oben im Ordner an. Leere Gruppen stehen im Manager (als Ziel), nicht in den Amp-Wählern.

**Manager**
- Knopf „NAM-Profile“ in der Kopfleiste der Startseite (appweit, wie Sprache und Credits) und „Verwalten …“ im Amp-Fenster.
- Ein Fenster (Dialog) mit: Ordner (Pfad, „Ändern …“, „Im Explorer öffnen“); „Bei TONE3000 suchen“, „Datei hinzufügen …“, „Neue Gruppe“; die Gruppen (zuerst „Ohne Gruppe“, dann nach Namen) mit ihren Profilen. Je Profil: Name, T3K-Zeichen bei Herkunft TONE3000, A2 ja/nein, Umbenennen, Gruppe ▾, Löschen. Eine Gruppe lässt sich anklicken und ist dann das Ziel für Hinzufügen und Suchen.
- Skizze (vom Nutzer gesehen und mit „passt so“ angenommen):

```
┌ NAM-Profile ──────────────────────────────────────────────── ✕ ┐
│ Ordner: …\Dokumente\Backingtrack Generator\NAM-Profile          │
│         [Ändern …]  [Im Explorer öffnen]                        │
│ [Bei TONE3000 suchen]  [Datei hinzufügen …]  [Neue Gruppe]      │
│ ▾ Ohne Gruppe                                                   │
│    Fender Super Reverb 1965 – Edge  T3K  [Umbenennen][Gruppe ▾][Löschen] │
│ ▾ Bass                                                          │
│    Fender Tweed Bassman 5F6A        T3K  [Umbenennen][Gruppe ▾][Löschen] │
└─────────────────────────────────────────────────────────────────┘
```

**Amp-Fenster:** Unter den Presets je Gruppe ein Abschnitt (`optgroup`) mit ihren Profilen, „Ohne Gruppe“ zuerst. Der Kasten von TONE3000 bleibt wie heute.

## Was sich an den Schnittstellen ändert (Richtung, die Namen legt der Plan fest)

- **Seite ↔ Hülle:** neue Nachrichten für Liste, Hinzufügen, Umbenennen, Verschieben, Löschen, Gruppe anlegen, Ordner wählen und zeigen; die Hülle antwortet mit dem Stand der Sammlung (Ordner, Gruppen, Einträge mit id, Name, Gruppe, Art, spielbar) und mit Fehlern (Datei belegt, kein Zugriff).
- **Hülle → Sitzung:** Die Hülle gibt der Sitzung nach jedem Lesen die Einträge (id, Name, Gruppe, Art). `derived().nam` und `ampMissing` rechnet die Sitzung daraus wie heute aus `nam.json`. `addNam` mit Text, `removeNam` und das Schreiben von `nam-<id>.nam` entfallen; die Herkunft je id bleibt in der Sitzung (gespeichert wie heute im App-Ordner).
- **Klang:** `namsOf` holt die Texte über die Pfade der letzten Lesung statt aus dem Speicher der Sitzung.
- Tests: die Hülle mit einem Ordner aus der Umgebung (wie `BTG_STORAGE_DIR`), ohne Dialoge und ohne den echten Papierkorb zu füllen.

## Meine Setzungen (Kosten, falls falsch)

1. Der Startordner unter „Dokumente“ (falls er lieber den App-Ordner will: eine Zeile).
2. Umzug der bestehenden Profile beim ersten Start, danach nur noch im Ordner (falls er sie im App-Ordner behalten will: der Umzug entfällt, ein zweiter Ort bleibt).
3. Ordnerwechsel verschiebt nichts (falls er Mitnehmen will: ein Kopieren mit Konfliktregel).
4. Kein Dauerbeobachten; neu gelesen beim Öffnen (falls er Änderungen im Explorer sofort sehen will: ein Beobachter in der Hülle).
5. Gruppen im Manager nur anlegen, nicht umbenennen oder löschen.
6. Löschen in den Papierkorb, mit einer Rückfrage.
7. Die Hülle besitzt den Ordner, die Sitzung die Wahl und die Herkunft.
8. Gleicher Inhalt oder gleicher Tone wird nicht noch einmal geschrieben oder geladen, sondern gewählt.
9. Löschen lässt die Wahl im Song stehen („fehlt“, das Preset spielt sofort), wie im ersten NAM-Entwurf für fehlende Profile.
10. Angezeigt wird immer der Name aus der Sammlung; `namName` nur, wenn das Profil fehlt.
11. `kind` entfällt; „Art“ ist die Architektur.
12. Der Umzug löscht eine alte Datei erst nach geprüfter Kopie.

## Für den Bau offen

Namen der Nachrichten und Felder; wo die Liste zwischengespeichert wird (Pfad, Größe, Änderungszeit → id); Aussehen des Managers im Stil der übrigen Fenster (Popover oder Dialog wie die Partnerschaftsseite); Texte deutsch und englisch.
