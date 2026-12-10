# Analyse mit Notenerkennung (Basic Pitch): Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Die Analyse liest zusätzlich zum Spektrum die Noten, die Basic Pitch erkennt, und wird dadurch über eine breite Spanne echter Tracks besser: Akkordart, Dur/Moll bei Powerchords, kurze Akkorde. Ob sie das tut, entscheidet eine Messung an neuen, vorher nicht angesehenen Tracks.

**Architecture:** Basic Pitch läuft wie Beat This über ONNX Runtime im Kern (`note_model.cpp`, Vor- und Nachverarbeitung selbst geschrieben nach der Python-Referenz 0.4.0) und liefert Noten. `analyze()` bekommt die Noten als weitere Eingabe und mischt daraus je Schlag ein Noten-Chroma in die Dur/Moll-Suche und in die Akkordart; neu angeschlagene Grundtöne machen einen Wechsel abseits der Eins billig. Jede Nutzung hängt an einem Messknopf und bleibt nur, wenn sie die Regeln erfüllt; erst danach kommt die App dran.

**Tech Stack:** C++20 ohne JUCE im Kern, ONNX Runtime 1.32.0 (schon eingebunden), Node 26 für Messskripte, ffmpeg, Python 3.12 mit Basic Pitch 0.4.0 nur außerhalb des Repos für die Referenzdaten (`C:\dev\samples-raw\tools\basicpitch-venv`).

**Spec:** [ERKENNUNG_MESSEN.md](../../archiv/native/ERKENNUNG_MESSEN.md) (Messen, Regeln „Akkorde: woran man erkennt, ob eine Änderung gut ist“ A/B und 2–6, Regeln für Takte und Zeitlage 1–7, Ablauf je Versuch), [ERGEBNISSE.md](../../archiv/native/ERGEBNISSE.md) (Abschnitte „Powerchords mit Verzerrung“, „Stems, neu gemessen“, „Probe: Notenerkennung mit Basic Pitch“) und der Auftrag des Nutzers vom 2026-12-03: „plane das basic pitch vorhaben inkl test ob es über die breite spanne hilft“.

## Global Constraints

- Zweig `feat/analysis-notes`, abgezweigt von `fix/analysis-wild-majestic` (`67df97e`). Commits auf Englisch, ein Thema je Commit, nicht pushen.
- Modell: Basic Pitch ICASSP 2022 `nmp.onnx`, 230 444 Byte, SHA-256 `2c3c1d144bfa61ad236e92e169c13535c880469a12a047d4e73451f2c059a0ec`, von `https://raw.githubusercontent.com/spotify/basic-pitch/dfb20ef559dff1792e11e022f3f0c7008c1dee6d/basic_pitch/saved_models/icassp_2022/nmp.onnx`. Code und Gewichte Apache-2.0 (Spotify AB). Nicht im Repo, geholt von `native/tools/get-models.mjs` nach `native/models`, wie `beat_this.onnx`.
- Keine neue Bibliothek im Kern oder in der App. Python nur außerhalb des Repos, nur für Referenzdaten.
- Fehlt das Modell oder scheitert es, analysiert der Kern wie heute (keine Noten); nichts bricht ab.
- Labels werden nicht geändert; Verdacht kommt nach `docs/archiv/native/LABEL-VERDACHT.md`. Die generierten Sätze werden nicht neu erzeugt.
- Ob ein Versuch bleibt, entscheiden nur die Zahlen von `native/tools/analysis-score.mjs` nach den Regeln der Spec (A oder B, dazu 2–6; ein Versuch, der die Lage der Wechsel ändert, zusätzlich 1–7 für die Zeitlage). Gewinne auf `cycle`-Tracks zählen halb.
- Gemessen wird immer: Wild (`C:\dev\samples-raw\analysis-wild`), echt (13), generiert, generiert-2, verstimmt, tempo. Wild ist ein eigener Satz und kein Teil von „echt“.
- Budget: höchstens 30 Versuche, oder aufhören, wenn 6 in Folge verworfen sind. Ein Durchprobieren eines Knopfs mit höchstens 5 Werten ist ein Versuch.
- Neue Knöpfe stehen bis zur Annahme auf „aus“ (die Ausgabe ist dann Zeile für Zeile gleich dem Stand von `67df97e`).
- Rechenzeit: die Analyse eines 10-Minuten-Tracks wird auf dem Rechner des Nutzers um höchstens 8 s länger.
- Die neuen unangetasteten Tracks (Task 1) werden bis Task 6 weder gemessen noch analysiert; das Ablesen der Labels aus dem Video ist erlaubt.
- Tests und Prüfungen lassen die App nicht auf dem Bildschirm des Nutzers aufpoppen (`startApp` aus `native/tools/app-window.mjs`).

## Review Focus

- Ein Track kürzer als ein Modellfenster (2 s) oder ganz still: `findNotes` gibt eine leere Liste, die Analyse läuft wie ohne Noten (Test in Task 2).
- Das Modell fehlt oder ist kaputt: leere Liste und ein Grund in `error`, kein Absturz, Analyse wie heute (Test in Task 2).
- Eine Datei in 44,1 oder 48 kHz statt 22,05 kHz: dieselben Noten, Zeiten höchstens einen Frame (11,6 ms) daneben (Test in Task 2).
- Abbruch über `progress` (der Nutzer lädt einen anderen Track): `findNotes` gibt sofort eine leere Liste (Test in Task 2).
- Geänderte Datei mit demselben Namen: Der Zwischenspeicher der Noten gilt nur bei gleicher Größe und gleichem Datum, wie bei den Schlägen (Test in Task 3).

---

### Task 1: Breite Testbasis: Labels aus Videos, neue unangetastete Tracks

**Files:**
- Create: `native/tools/video-labels.mjs`
- Modify: `C:\dev\samples-raw\analysis-tests\LIESMICH-labels.txt` (Abschnitt zum neuen Werkzeug)
- Create (außerhalb des Repos): `C:\dev\samples-raw\analysis-new\<id>.mp3`, `<id>.json`

**Interfaces:**
- Produces: `node native/tools/video-labels.mjs <video> <out.json> [--region x,y,w,h] [--from s] [--to s]` schreibt ein Label im Format von `LIESMICH-labels.txt` (`title`, `source`, `key`, `scale`, `bpm`, `meter`, `chordsFrom`, `chordsUntil`, `chords`) und daneben `<out>.groups/` mit einem Ausschnitt je Buchstabenbild.

Das Werkzeug fasst die Skripte zusammen, mit denen Wild beschriftet wurde (Abschnitt „Powerchords mit Verzerrung“): die Anzeige wird 8-mal je Sekunde gelesen (Region per Default `940,230,260,170` bei 1920×1080, das ist der Akkordkreis von Elevated Jam Tracks), jedes Bild wird binär (Grauwert > 215) auf 64×48 verkleinert und einer Gruppe zugeordnet (XOR durch OR unter 0,15 heißt gleiche Gruppe), Einzelbilder ohne Gruppe zwischen zwei Akkorden sind Überblendungen. Ein Wechsel liegt beim ersten Bild der Überblendung. Die Gruppen benennt ein Mensch oder ein Subagent einmal in `<out>.groups/names.json` (`{"0": "-", "2": "Em", …}`), danach schreibt ein zweiter Aufruf mit `--names` das Label.

- [ ] **Step 1: Selbsttest schreiben**: `node native/tools/video-labels.mjs --self-test` prüft die Gruppierung und die Wechselzeiten an erfundenen Bildfolgen: `[A,A,-,B,B,B,-,A]` mit 8 Bildern je Sekunde ergibt Wechsel bei 0,25 s (B) und 0,75 s (A); ein einzelnes `-` am Anfang vor einer langen Stille ergibt keinen Wechsel bei 0.
- [ ] **Step 2: Selbsttest laufen lassen**, erwartet: FAIL (Werkzeug fehlt).
- [ ] **Step 3: Werkzeug schreiben**, wie oben beschrieben; `bpm` aus der mittleren Taktlänge der Wechsel, nur wenn das Video keins nennt, mit `bpmFrom`.
- [ ] **Step 4: Selbsttest und Gegenprobe**: Selbsttest PASS; das Werkzeug auf das Wild-Video angewendet ergibt dieselben 220 Wechsel wie `C:\dev\samples-raw\analysis-wild\Z2lxuGLb5Qw.json` (Zeiten gleich auf 0,125 s).
- [ ] **Step 5: Commit** `feat(tools): labels from the chord display of a jam-track video`.
- [ ] **Step 6: Neue Tracks (braucht den Nutzer)**: Der Nutzer legt mindestens sechs Videos mit Akkordanzeige nach `C:\dev\` (Vorschlag für die Spanne: Jazz oder Funk mit Septimen und Nonen, Akustik/Pop mit sus und add9, Blues, Ballade, Soul oder Reggae, Rock oder Metal mit Powerchords; nicht von den Tracks, die schon in einem Satz sind). Für jedes: MP3 mit `ffmpeg -i <video> -vn -c:a libmp3lame -q:a 2`, Label mit dem Werkzeug, `"heldOut": true` im Label, alles nach `C:\dev\samples-raw\analysis-new`. Kommt ein Video ohne den Akkordkreis von Elevated Jam Tracks, gilt für die Region die Option `--region`; lässt sich keine Anzeige lesen, fällt der Track weg und das steht im Bericht.
- [ ] **Step 7: Prüfen**: jedes Label in `analysis-new` hat `"heldOut": true` und `chords` mit mindestens 20 Wechseln (ein `node -e`-Einzeiler über die JSON-Dateien). Nichts davon analysieren oder messen.

### Task 2: Notenerkennung im Kern

**Files:**
- Create: `native/core/include/btg/note_model.h`, `native/core/src/note_model.cpp`, `native/core/src/resample.h`, `native/core/tests/test_notes.cpp`, `native/core/tests/notes-chords.wav`, `native/core/tests/notes-chords.ref.json`, `native/tools/notes-reference.py`
- Modify: `native/core/include/btg/analysis.h` (`struct Note`), `native/core/src/beat_model.cpp` (nimmt `resample` aus `resample.h`), `native/core/CMakeLists.txt` (`note_model.cpp` in `btg_beats`, Test `notes`), `native/tools/get-models.mjs` (zweiter Eintrag), `native/LICENSES.md`

**Interfaces:**
- Produces (in `analysis.h`): `struct Note { double start, end; int pitch; float amplitude; };` (Sekunden im Track, MIDI-Tonhöhe 21–108, Stärke 0–1)
- Produces (in `note_model.h`): `std::vector<Note> findNotes(const float* mono, size_t frames, double sampleRate, const std::string& modelPath, const std::function<bool(double)>& progress = {}, std::string* error = nullptr);`
- Produces (in `resample.h`, Namensraum `btg::detail`): `std::vector<float> resample(const float* in, size_t frames, double rate);` (auf 22 050 Hz; der bisherige Code aus `beat_model.cpp`, unverändert verschoben)

Referenz ist Basic Pitch 0.4.0 mit seinen Defaults, Dateien `basic_pitch/inference.py` und `basic_pitch/note_creation.py` (Apache-2.0; die Portierung nennt sie im Kopf von `note_model.cpp`):
- Eingang mono, 22 050 Hz. Vorne 3 840 Nullen (die Hälfte von 30 überlappenden Frames × 256). Fenster zu 43 844 Samples, Schritt 36 164; das letzte Fenster mit Nullen aufgefüllt. Eingang des Modells `serving_default_input_2:0`, Form `[n, 43844, 1]`.
- Ausgänge: Noten `StatefulPartitionedCall:1` `[n,172,88]`, Anschläge `StatefulPartitionedCall:2` `[n,172,88]`, Kontur `:0` wird nicht gebraucht. Je Fenster vorne und hinten 15 Frames weg, aneinanderhängen, auf die Länge des Tracks in Frames kürzen (`unwrap_output`).
- Noten nach `output_to_notes_polyphonic` mit `onset_thresh` 0,5, `frame_thresh` 0,3, `min_note_len` 11 Frames, `infer_onsets` an (`get_infered_onsets`, `n_diff` 2), `melodia_trick` an, `energy_tol` 11; keine Frequenzgrenzen. Zeiten nach `model_frames_to_time` samt der Korrektur `+0.0018` je Fenster.

- [ ] **Step 1: Referenzdaten erzeugen**: `notes-chords.wav` sind 6 s, 22 050 Hz, mono, 16 Bit, mit ffmpeg aus Sinustönen gebaut (0–2 s A2+C#3+E3, 2–4 s D3+F#3+A3, 4–6 s G2 allein, je −12 dBFS); `python native/tools/notes-reference.py notes-chords.wav notes-chords.ref.json` (in der Basic-Pitch-Umgebung) schreibt `predict(...)[2]` als `[{start, end, pitch, amplitude}]`.
- [ ] **Step 2: Tests schreiben** in `test_notes.cpp`:
  - `same_as_reference`: gleiche Anzahl Noten; je Note gleiche `pitch`, `|Δstart|` und `|Δend|` ≤ 0,012 s, `|Δamplitude|` ≤ 0,02.
  - `chord_pitches`: die Noten mit Start unter 2 s haben genau die Tonhöhen {45, 49, 52}.
  - `other_rate`: `notes-chords-44k.wav` (dieselben Töne, mit ffmpeg in 44 100 Hz erzeugt, liegt mit im Test-Ordner) ergibt dieselben Tonhöhen wie die Referenz, Zeiten ≤ 0,012 s daneben.
  - `short_or_silent`: 1 s Stille und 0,5 s Ton ergeben eine leere Liste, kein Fehler.
  - `missing_model`: falscher Pfad ergibt eine leere Liste und einen nicht leeren `error`.
  - `cancelled`: `progress` gibt `false` zurück, Ergebnis leer.
- [ ] **Step 3: Test laufen lassen**: `native\build.ps1 -NoApp`, erwartet: der Test `notes` scheitert (Funktion fehlt).
- [ ] **Step 4: `findNotes` schreiben**, Fortschritt je Fenster wie `findBeats`; `resample` nach `resample.h` verschieben und in beiden Dateien benutzen; `get-models.mjs` um `nmp.onnx` mit Adresse und Prüfsumme aus den Global Constraints ergänzen; Zeile in `native/LICENSES.md` (Basic Pitch, Apache-2.0, NOTICE von Spotify AB, nicht im Repo, Zustimmung des Nutzers mit Datum).
- [ ] **Step 5: Tests laufen lassen**, erwartet: 8 von 8 grün (die sieben bisherigen und `notes`). Zusätzlich die Laufzeit auf dem Wild-Track messen und im Commit nennen (Erwartung nach der Probe: um 6 s).
- [ ] **Step 6: Commit** `feat(analysis): notes from the Basic Pitch model`.

### Task 3: Noten in `btg_analyze` und `analyze()`, noch ohne Wirkung

**Files:**
- Modify: `native/core/include/btg/analysis.h`, `native/core/src/analysis.cpp`, `native/core/tools/analyze.cpp`, `native/core/tests/test_analysis.cpp`

**Interfaces:**
- Consumes: `Note`, `findNotes` (Task 2)
- Produces: `Analysis analyze(const float* mono, size_t frames, double sampleRate, const std::function<bool(double)>& progress = {}, const Stems& stems = {}, const Grid& grid = {}, const std::vector<Note>& notes = {});`
- Produces: in `btg_analyze` Noten aus dem Modell, außer bei gesetztem `BTG_NO_NOTE_MODEL`; Zwischenspeicher `<BTG_BEATS_CACHE>/<datei>.notes.json` mit `file: [Größe, Datum]` wie bei den Schlägen.

- [ ] **Step 1: Test schreiben** in `test_analysis.cpp`: `notes_change_nothing_yet`: der eingebaute Testtrack (Am F C G) liefert mit erfundenen Noten (je Takt die drei Töne des Akkords) dasselbe JSON wie ohne Noten.
- [ ] **Step 2: Test laufen lassen**, erwartet: Kompilierfehler (Parameter fehlt).
- [ ] **Step 3: Parameter und Werkzeug**: `analyze` nimmt `notes` entgegen und reicht sie noch nirgends hin; `btg_analyze` holt und speichert sie wie die Schläge (gleiche Regel für den Zwischenspeicher).
- [ ] **Step 4: Prüfen**: Tests grün. Messung aller Sätze (Befehle „Messen“ der Spec, dazu Wild): Zeile für Zeile gleich `67df97e`. Zwischenspeicher: zweiter Lauf rechnet das Modell nicht neu (Zeit im Protokoll), nach `touch` einer Datei schon.
- [ ] **Step 5: Commit** `feat(analysis): the analysis takes notes, without effect yet`.

### Task 4: Versuche: Noten-Chroma für Dur/Moll und Akkordart

**Files:**
- Modify: `native/core/src/analysis.cpp`, `docs/archiv/native/ERGEBNISSE.md`

**Interfaces:**
- Consumes: `notes` in `analyze` (Task 3)
- Produces: Knöpfe `NOTES_TRIAD`, `NOTES_KIND`, `NOTES_ONSET` (Default je 0, also aus).

Je Schlag ein Noten-Chroma: jede Note trägt `Überlappung in Sekunden × amplitude` zu ihrer Tonklasse bei; eine Note, die im Schlag beginnt (Start ≥ Schlag − 0,08 s), zählt `1 + NOTES_ONSET`-fach. Normiert wie `beatChroma`. `NOTES_TRIAD` mischt es in `beatTriad` (`normalise((1 − w) · Spektrum + w · Noten)`), `NOTES_KIND` in die Summe, aus der die Akkordart liest. Ohne Noten oder bei Schlägen ohne Noten bleibt das Spektrum allein.

- [ ] **Step 1: Ausgangsstand** mit `native\build.ps1 -NoApp -Tuning` messen; muss gleich Task 3 sein.
- [ ] **Step 2: Versuch je Knopf** (je ein Versuch, Werte 0,25 / 0,5 / 0,75; `NOTES_ONSET` 0 / 1 / 2 mit dem besten der beiden anderen). Vorher als Hypothese notieren, welche Tracks gewinnen sollen (erwartet aus der Probe: Letting Go `Bbsus2`, `Gm11`, Losing Control `B5`, Wild).
- [ ] **Step 3: Werten** nach A oder B und 2–6 der Spec; behalten: Default setzen, `analysisVersion` erst in Task 6; verworfen: Code zurück (`git restore native/core`), Eintrag bleibt.
- [ ] **Step 4: Je Versuch Eintrag** in `docs/archiv/native/ERGEBNISSE.md` (Hypothese, Werte, Zahlen vorher und nachher je Satz, Tracks mit Gewinn und Verlust, Entscheid).
- [ ] **Step 5: Commit** je behaltenem Versuch mit den `==`-Zeilen in der Nachricht, z. B. `feat(analysis): notes help to read major, minor and the chord kind`.

### Task 5: Versuche: kurze Akkorde durch neu angeschlagene Grundtöne

**Files:**
- Modify: `native/core/src/analysis.cpp`, `docs/archiv/native/ERGEBNISSE.md`

**Interfaces:**
- Consumes: Noten-Chroma je Schlag (Task 4, auch wenn Task 4 nichts behalten hat: die Berechnung bleibt dann nur für diesen Knopf)
- Produces: Knopf `NOTES_LEAP` (Kosten eines Wechsels abseits von Eins und Taktmitte, wenn der Wechsel von Noten getragen ist; Default `DEAR`, also aus) und `NOTES_MARGIN` (Default 0,1).

Ein Wechsel in den Akkord `s` auf einem teuren Schlag `b` kostet `NOTES_LEAP` statt `DEAR`, wenn (a) der tiefste Ton, der in `[Schlag − 0,08 s, Schlag + 0,15 s]` beginnt, die Tonklasse des Grundtons von `s` hat und nicht die des bisherigen Akkords, und (b) das Noten-Chroma des Schlags `s` um mindestens `NOTES_MARGIN` besser trifft als den bisherigen Akkord. Verworfen sind schon dieselbe Idee mit Bass und oberen Stimmen aus dem Spektrum (ERGEBNISSE, Versuche 8–10) und billigere Wechsel nach Spektrum-Abstand (Versuch 15); nicht wiederholen.

- [ ] **Step 1: Regel schreiben** wie oben, hinter `NOTES_LEAP`.
- [ ] **Step 2: Versuch** `NOTES_LEAP` 0,2 / 0,4 / 0,6 (ein Versuch), werten nach A oder B, 2–6 und den Regeln 1–7 für die Zeitlage; Erwartung: Wild `missed` sinkt von 16,4 %, Back Door Blues und Letting Go (laufender Bass) bleiben.
- [ ] **Step 3: Nur wenn behalten, Test** in `test_analysis.cpp`: `one_beat_chord_from_notes`: Testtrack Em, auf Schlag 4 jedes zweiten Takts ein G (Töne im Signal und als Noten); mit den neuen Defaults steht das G auf diesen Schlägen, mit leerer Notenliste nicht. Erst FAIL mit `NOTES_LEAP` = `DEAR` zeigen, dann PASS mit dem Default.
- [ ] **Step 4: Eintrag und Commit** wie in Task 4.

### Task 6: Test über die breite Spanne und Entscheid

**Files:**
- Modify: `native/app/PluginProcessor.cpp` (`analysisVersion`), `docs/archiv/native/ERGEBNISSE.md`, `docs/archiv/native/ERKENNUNG_MESSEN.md` (Abschnitt „Stand … (gilt heute)“), `docs/archiv/native/BERICHT.md` (neuer Abschnitt)

- [ ] **Step 1: Robustheit**: Endstand an den Kopien unter `native/build/robust/rate` und `mp3` messen; der Satz „echt“ bewegt sich gegenüber dem Original um höchstens 0,5 Punkte bei `root`, `maj/min`, `kind`, `timing`.
- [ ] **Step 2: Unangetastete Tracks, erst jetzt**: `node native/tools/analysis-score.mjs --held-out C:\dev\samples-raw\analysis-new` zweimal: einmal mit `BTG_NO_NOTE_MODEL=1` (Stand ohne Noten), einmal mit Noten. Keine Änderung am Code nach diesem Schritt.
- [ ] **Step 3: Entscheid nach festen Regeln** (vorher festgelegt, nicht nach den Zahlen anpassen): Die Notenerkennung hilft über die breite Spanne, wenn auf den neuen Tracks (Mittel je Track) `kind` um mindestens 1 Punkt steigt, `root` und `maj/min` um höchstens 0,5 fallen, höchstens ein Track mehr als 3 Punkte `root` verliert, und die Gewinne aus mindestens der Hälfte der Tracks kommen. Trifft das nicht zu, bleibt das Modell aus der App (Task 7 entfällt), der Kern behält die Knöpfe auf „aus“, und der Bericht sagt, warum.
- [ ] **Step 4: Abschluss**: `analysisVersion` auf das Tagesdatum mit Buchstaben hochzählen, `native\build.ps1 -NoApp` grün, Zahlen in `docs/archiv/native/ERKENNUNG_MESSEN.md` und `docs/archiv/native/BERICHT.md`; Laufzeit für 10 Minuten Audio mit und ohne Noten nennen.
- [ ] **Step 5: Durchsicht** durch einen frischen Subagenten über den ganzen Zweig (Messung nachvollziehen, Regeln geprüft, keine Labels geändert); berechtigte Befunde beheben.
- [ ] **Step 6: Commit** `docs(analysis): notes measured on new tracks`.

### Task 7: Die App liest Noten (nur wenn Task 6 „hilft“ ergibt)

**Files:**
- Modify: `native/app/PluginProcessor.cpp`, `native/app/CMakeLists.txt`, `native/app/copy-model.cmake`, `native/tools/package-check.mjs`, Lizenztexte der App (NOTICE von Basic Pitch neben die übrigen Lizenztexte)

**Interfaces:**
- Consumes: `findNotes` (Task 2), `analyze(..., notes)` (Task 3)

- [ ] **Step 1: Prüfung erweitern**: `package-check.mjs` verlangt `models/nmp.onnx` byte-gleich mit `native/models/nmp.onnx` und den NOTICE-Text; erwartet: FAIL.
- [ ] **Step 2: Einbau**: `copy-model.cmake` kopiert beide Modelle; die App ruft `findNotes` nach `findBeats` im selben Analyse-Thread, der Fortschritt teilt sich nach Rechenzeit; fehlt das Modell, analysiert sie ohne Noten.
- [ ] **Step 3: Prüfen**: `package-check.mjs` PASS; App und `btg_analyze` liefern für Letting Go, Wild und `pGi9fs2HhZ0` dasselbe JSON (wie in den früheren Phasen geprüft); `npm run test:app` grün.
- [ ] **Step 4: Commit** `feat(app): the app reads notes for its analysis`.
