# Eigene Songs schneller öffnen: Entwurf und Plan

> Ausgeführt mit superpowers:executing-plans in einer Sitzung. Freigabe: Arbeitsliste für die Nacht, Punkt 9 (2026-12-25); weitere Entwürfe gibt die Sitzung selbst frei. Fund `shell-8` der Durchsicht vom 2026-12-22.

**Ziel:** Wer jeden Tag am selben Song übt, öffnet ihn mit zwei Klicks oder zieht die Datei ins Fenster.

## Was er sieht

1. **Zuletzt geöffnet:** Neben „Datei laden …“ steht auf der Seite „Eigener Track“ eine Taste „Zuletzt geöffnet“. Sie öffnet eine Liste der letzten zehn Songs, der neueste oben, mit Dateiname und Ordner. Ein Klick lädt. Ohne einen Song darin gibt es die Taste nicht. Dateien, die gerade nicht da sind (USB-Stick), fehlen in der Liste und kommen wieder, wenn sie wieder da sind.
2. **Ins Fenster ziehen:** Eine Ton- oder Videodatei irgendwo im Fenster ablegen lädt sie. Steht gerade eine andere Seite da, wechselt die App zu „Eigener Track“. Andere Dateien bewirken nichts.
3. Der Dateidialog zeigt auch `.avi` und `.wmv`, die der Lader schon kennt.

## Aufbau

- **Merken:** `recent.json` im Speicherordner, eine Liste von Pfaden, höchstens zehn. Der Processor schreibt sie, wenn ein Song geladen und analysiert ist; ein gescheitertes Laden zählt nicht.
- **Anzeigen:** Ereignis `recent` (`files`: `name`, `folder`, `path`) nach `hello` und nach jedem geladenen Song. Ob es die Dateien gibt, prüft ein eigener Thread: Ein Netzlaufwerk, das nicht antwortet, hält weder die Oberfläche noch die Schlange der Wiedergabe an. Ein Klick schickt das vorhandene `loadFile`.
- **Ziehen:** Das WebView deckt das Fenster ab und will eine abgelegte Datei selbst öffnen (Navigation oder neues Fenster zu `file://…`). Die Hülle lehnt solche Adressen schon ab; jetzt liest sie den Pfad daraus. Die Seite braucht dafür nichts, und sie erführe den Pfad auch nicht.

## Aufgaben

1. Test in `track-page.spec.js`: zwei Songs laden, Liste mit dem neueren oben, Neustart der App, Klick lädt; eine gelöschte Datei fehlt; ein gescheitertes Laden steht nicht darin; beschädigte `recent.json` stört nicht.
2. Test in `track-page.spec.js`: Datei auf der Generator-Seite ablegen (`Input.dispatchDragEvent`), Eigener Track lädt sie; eine `.txt` ändert nichts.
3. Protokoll, Übergabe, Durchsicht, voller Lauf.

## Review Focus

- Umlaute, Leerzeichen, `#` und `%` im Pfad; Netzpfade.
- Ablegen, während ein Song der Sitzung spielt, ein anderer lädt oder ein Fenster offen ist.
- Dieselbe Datei zweimal, zwei gleich benannte Dateien in verschiedenen Ordnern.

**Nicht dabei:** Einträge einzeln entfernen; mehrere Dateien auf einmal.
