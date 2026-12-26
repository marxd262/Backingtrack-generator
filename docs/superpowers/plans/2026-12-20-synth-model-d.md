# Synth nach Model-D-Art – Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Eine neue Stimme „Synth (Model D)“ für Bass und Lead: Klangerzeugung im Kern, Werk- und eigene Presets, ein Fenster mit der ganzen Front, Schnellregler im Modul, Wahl durch den Stil.

**Architecture:** Der Klang ist ein eigener Baustein im Kern (`ModelD`), den eine neue Stimme wie die Orgel in einem eigenen Platz in `Tones` hält. Die Sitzung hält je Schicht eine Kopie aller Werte (`state.synths`) und gibt sie dem Spieler über `tuning()` als **Zahlen** (`synth/<schicht>`); die Stimme übernimmt neue Werte ohne Neustart über einen eigenen Haken, den der Audio-Thread beim Übernehmen eines neuen Setups ruft. Eigene Presets liegen app-weit in `synth.json`. Die Seite bekommt ein Fenster (`synth-panel.js`) nach der Skizze und drei Schnellregler im Modul.

**Tech Stack:** C++20 (Kern, keine neue Abhängigkeit), nlohmann::json, JUCE-Hülle (nur Durchreichen), Vanilla-JS-Seite im WebView2, Playwright-Tests gegen die echte App, Node-Tests.

**Spec:** `docs/superpowers/specs/2026-12-20-synth-model-d-design.md`. Skizzen: `.superpowers/synth-skizze/index.html`, `.superpowers/synth-skizze/b2.html` (die Vorlage für das Fenster, vom Nutzer gewählt; `varianten.html` zeigt die verworfenen Stufen); abgelesene Patch Sheets: `.superpowers/synth-skizze/patches.json` (nicht in Git, im Hauptordner).

**Durchsicht:** Der Plan wurde vor dem Bau von einem Prüfer gelesen (2026-12-20); seine Befunde sind eingearbeitet (Tuning nur Zahlen, Haken für Werte ohne Neustart, Notenschnittstelle, Stopp/Sprung/Stille, Würfeln vor `pickAmps`, Testschwellen, Golden-Änderungen, Modul-Platz, Lautheitsbezug, Knopfkurven, Profile).

## Global Constraints

- App unter MIT: **kein Code aus GPL-Projekten** (CA-72, OpenMini). Filter selbst nach Huovilainen bzw. D'Angelo/Välimäki, oder MoogLadders-Dateien nur mit freier Lizenz, in `native/LICENSES.md` genannt.
- Audio-Thread: keine Allokation, kein Lock, kein Throw (wie `patch.h`, `organ_chain.h`).
- **Gespeicherte Songs klingen wie vorher.** Eingefrorene Werte ändern sich nur, wo ein Task es sagt; vor `--accept` prüfen, dass nur die dort genannten Funktionen abweichen, und die Abweichung ansehen.
- Kommentare: Englisch in Kern und Hülle, Deutsch in `native/app/ui` und den UI-Tests. Jeder neue Begriff der Oberfläche bekommt einen Hinweistext (`hints.spec.js`).
- Tests dürfen die App nicht auf dem Bildschirm zeigen: nie `BTG_SHOW=1`, nie `start.cmd`.
- Oberfläche: Optik der App, kein waagerechtes Scrollen bei 1280 × 720; die vorhandenen Bausteine (`knob.js`, `lcd-select.js`, LED-Schalter).
- Namen: Stimme „Synth (Model D)“; Presets mit eigenen Namen, nicht „Moog“, „Minimoog“ oder Moogs Patch-Namen.
- Commit-Nachrichten Englisch, Ende `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Nicht pushen.

## Review Focus

1. **Hohe Töne im Lead mit Sättigung** (2', Oszillator 2/3 +7, Drive, Cutoff offen) bei 44,1 und 96 kHz: kein hörbares Aliasing, Filter stabil. → Task 1 (`aliasingDriven`).
2. **Cutoff weit über Nyquist** (Kontur 10, Tastatur voll, Modulation voll, hohe Note): begrenzt, kein NaN, NaN-Schutz am Ausgang. → Task 1 (`extremes`).
3. **Angrenzende Noten bei verschiedenen Blockgrößen** (Bass-Legato endet genau auf dem nächsten Anfang): dieselbe Entscheidung Legato/Neustart bei 1, 64, 256 Frames. → Task 1, Task 3.
4. **Stopp, Sprung, Stille:** nach Stopp in 100 ms still, nach einem Sprung keine hängende Note, der Spieler wird still, wenn nichts klingt. → Task 3.
5. **Ein Song oder Profil nennt ein Preset, das es nicht gibt**, oder bringt die Stimme ohne Werte: spielt die Kopie bzw. Standardwerte, zeigt „(gelöscht)“, „Zurücksetzen“ aus. → Task 4.

---

### Task 1: Der Klangbaustein `ModelD` im Kern

**Files:**
- Create: `native/core/src/modeld.h`, `native/core/src/modeld.cpp`, `native/core/tests/test_modeld.cpp`
- Modify: `native/core/CMakeLists.txt` (Quelle in `btg_core`, Ziel `btg_modeld_tests`, `add_test(NAME modeld …)`), `native/LICENSES.md` nur bei übernommenem freiem Filtercode

**Interfaces:**
- Produces:
  - `struct btg::detail::ModelDParams` in DSP-Einheiten: `tuneSemi`, `octave` (int), `glideSec`, `glideOn`, `modMix` (0..1), `modLeft` (`Osc3`/`FilterEg`), `modRight` (`Noise`/`Lfo`), `lfoHz`, `lfoSquare`, `modAmount` (0..1), `oscMod`, `filterMod`, `osc[3]` je `{ footage (-1 = LO, 32, 16, 8, 4, 2), wave, semi, level (0..1), on }` (Wellen je Oszillator: 1 und 2 `Tri, TriSaw, Saw, Square, Wide, Narrow`; 3 `Tri, RevSaw, Saw, Square, Wide, Narrow`), `osc3Kbd`, `noiseLevel`, `noiseOn`, `noisePink`, `drive` (0..1), `driveOn`, `cutoffHz`, `emphasis` (0..1), `contourOct` (0..4), `kbd1`, `kbd2`, `fA/fD/fS`, `aA/aD/aS`, `releaseIsDecay`, `volume` (0..1).
  - `struct btg::detail::ModelDNote { int startFrame; double midi; double vel; int durFrames; double vibSemi, vibHz; int vibStartFrames; }`.
  - `class btg::detail::ModelD`: `prepare(double sampleRate)` (Kontrollthread), `set(const ModelDParams&)` (stetige Werte geglättet; bei Wechsel von Welle, Lage, An/Aus ein kurzes Überblenden von etwa 5 ms), `note(const ModelDNote&)` (Ereignis mit Frame relativ zum nächsten `render`; die Stimme zählt intern Start- und Endframes herunter, auch über viele Blöcke), `choke()` (in etwa 5 ms auf 0), `cancelPending()` (wartende Noten verwerfen), `render(float* out, int count)` (mono, schreibt), `bool busy() const`, `reset()`.
  - **Regeln:** Ein Ton auf einmal, der jüngste gilt; das Ende einer älteren Note lässt eine jüngere nie los. **Legato** nur, wenn das Gate der alten Note mindestens 1 ms nach dem Start der neuen endet; sonst Neustart der Hüllkurven. **Glide** bei jedem Tonwechsel, wenn `glideOn`; die erste Note nach `reset`/`prepare` gleitet nicht. Oszillatoren laufen frei (kein Phasen-Reset je Note). `octave` verschiebt die Tonhöhe, nicht den Drehpunkt der Tastaturverfolgung; Drehpunkt ist die gespielte Note gegen C4 (MIDI 60).
  - **Klang:** Oszillatoren **im überabgetasteten Pfad** (mindestens 2-fach, mit PolyBLEP/PolyBLAMP); Drive: Pegel der Summe in eine weiche Sättigung, deren Knie bei Summe der Pegel ≈ 1 liegt, dazu eine Anhebung um 80 Hz von bis zu +3 dB bei vollem Drive (die „Bass-Anhebung“ des Rückkopplungs-Tricks); Leiterfilter nichtlinear (4 Pole), Cutoff vor dem Filter auf 0,45 · fs (überabgetastet) begrenzt; kleines Rauschen (−120 dB) im Rückkopplungspfad, damit die Selbstschwingung aus der Stille anläuft; NaN/Inf-Schutz am Ausgang (setzt den Zustand zurück); nicht `busy` → Ausgabe exakt 0 und Zustand zurückgesetzt (keine Denormals, auch ohne Flush der Hülle).

- [ ] **Step 1: Tests** (`test_modeld.cpp`, kleines Prüfgerüst wie `test_fx.cpp`):
  - `pitch`: jede Lage (LO, 32', 16', 8', 4', 2') und jede Welle, Oszillator 1 allein, Filter offen: Grundfrequenz auf ±0,5 Cent; `octave = +2` hebt um 4:1; Oszillator 2 `semi = 7` liegt 7 Halbtöne über 1.
  - `aliasing`: Säge auf C7 bei 44100 und 96000 Hz: nicht harmonische Linien unter 10 kHz mindestens 60 dB, bis 16 kHz mindestens 45 dB unter dem Grundton.
  - `aliasingDriven`: höchste Lead-Note (Oszillator 2' + 7, Drive voll, Cutoff offen) bei 44100: gleiche Schwellen.
  - `filter`: Rauschen, Cutoff 1 kHz, Emphasis 0: bei 4 kHz mindestens 40 dB unter 250 Hz; bei 1 kHz zwischen −6 und −15 dB gegenüber 250 Hz.
  - `selfOsc`: Mischer aus, Emphasis 1, `kbd1 && kbd2`: aus `reset` in 20 ms hörbar (über −40 dBFS); über den Lead-Bereich (MIDI 55–84) folgt die Tonhöhe auf ±10 Cent.
  - `envelopes`: Angriff 0,2 s auf 90 % in 0,2 s ±15 %; `releaseIsDecay` an: Ausklang mit der Abfallzeit; aus: unter −60 dB nach 30 ms; Neustart während des Ausklangs ohne Sprung.
  - `glide`: A2 → A3, `glideSec = 0,3`: nach 0,3 s näher als 1 Halbton, nach 0,05 s mehr als 6 Halbtöne entfernt; erste Note nach `reset` ohne Glide.
  - `legato`: überlappend (Gate endet 5 ms nach dem neuen Start): kein Neustart; angrenzend (endet genau dort): Neustart; dieselbe Entscheidung bei Blockgrößen 1, 64, 256.
  - `olderEnd`: Note A (lang), Note B startet vor A's Ende: A's Ende lässt B nicht los.
  - `extremes`: Emphasis 1, Drive 1, alle Pegel 1, Kontur 10, Tastatur voll, Modulation voll, MIDI 96, 10 s + 10 s Stille: Spitze ≤ +6 dBFS, kein NaN/Inf, nach der Stille Ausgabe exakt 0.
  - `shortNotes`: Dauer 0, kürzer als der Angriff, zwei gleiche Tonhöhen überlappend: danach nicht mehr `busy`.
  - `smooth`: dieselbe Note einmal ohne, einmal mit `set()` (anderer Cutoff und Pegel) in der Mitte: in der ersten Millisekunde nach der Änderung ist der größte Sprung des **Differenzsignals** höchstens 1 % der Spitze; dasselbe für einen Wechsel auf ein völlig anderes Preset (Wellen, Lagen, Schalter).
  - `choke`: nach `choke()` in 10 ms unter −60 dB; `cancelPending` verwirft eine Note, die erst im übernächsten Block beginnt.
  - `deterministic`: zweimal dieselbe Folge → bitgleich; Render in Stücken von 1, 64, 256 Frames → bitgleich.
  - `cost`: 10 s bei 48 kHz, Zeit ausgeben (Wert in die Übergabe).
- [ ] **Step 2:** scheitern sehen (`btg_modeld_tests` baut nicht, `ModelD` fehlt).
- [ ] **Step 3:** `ModelD` umsetzen nach den Regeln oben.
- [ ] **Step 4:** `btg_modeld_tests.exe` → `modeld: 0 of N checks wrong`.
- [ ] **Step 5: Commit** `feat(synth): the Model D style sound block in the core`

---

### Task 2: Die Werte der Front, ihre Kurven, ihr Weg als Zahlen

**Files:**
- Modify: `native/core/data/sound.json` (neuer Block `synth`), `native/core/src/sound_data.h`, `native/core/src/sound_data.cpp` (den Block laden)
- Modify: `native/core/src/modeld.h`/`.cpp` (Umrechnung)
- Test: `native/core/tests/test_modeld.cpp`

**Interfaces:**
- Consumes: `ModelDParams` (Task 1).
- Produces:
  - `sound.json` `synth.values`: geordnete Liste, je Wert `{ key, law, min, max, default }` mit `law` = `"linear"` (Schritt 0,5), `"fine"` (Verstimmung −7..+7: fein um 0, 0,01 bis ±1, dann 0,1), `"time"` (ms 1..10000, logarithmisch; Marken 10, 200, 600, 1000, 5000, 10000), `"percent"` (0..100, nur `modAmount`), `"int"` (`octave`), oder `{ key, choices: [...], default }` für Wahl, oder `{ key, switch: true, default }`. Schlüssel: `tune, octave, glide, glideOn, modMix, modLeft, modRight, lfoRate, lfoShape, modAmount, oscMod, filterMod, osc1Range, osc1Wave, osc2Range, osc2Freq, osc2Wave, osc3Range, osc3Freq, osc3Wave, osc3Kbd, mix1, mix1On, mix2, mix2On, mix3, mix3On, noise, noiseOn, noisePink, drive, driveOn, cutoff, emphasis, contour, kbd1, kbd2, fAttack, fDecay, fSustain, aAttack, aDecay, aSustain, decayOn, volume`. `osc3Wave` hat eigene Wahl (`revsaw` statt `trisaw`).
  - **Weg zum Spieler als Zahlen:** `btg::detail::synthTuningValues(const Json& values) -> Json` macht aus den Werten der Front ein Objekt nur aus Zahlen: Wahl als Index in ihrer `choices`-Liste, Schalter als 0/1 (wie `nam` und `full` bei den Amps). `ModelDParams btg::detail::modelDParams(const std::map<std::string, double>& tuned)` liest dieses Objekt (so wie `parseTuning` es liefert); fehlende Schlüssel nehmen den Standard, Werte außerhalb werden begrenzt; wirft nie.
  - Kurven: Cutoff −5..+5 exponentiell 20 Hz..20 kHz (0 ≈ 630 Hz); Emphasis 0..10 → 0..1 (Selbstschwingung ab etwa 8); Kontur 0..10 → 0..4 Oktaven; Glide 0..10 → 0..3 s (quadratisch); LFO 0..10 → 0,2..20 Hz exponentiell; Pegel 0..10 mit Audiokurve.
  - `synth.presets`: `[{ id, kind: "bass"|"lead", name: { de, en }, values: { … alle Schlüssel … } }]`, hier zwei Platzhalter `init-bass`, `init-lead` (Inhalt in Task 7).

- [ ] **Step 1: Tests:** jeder Schlüssel hat Gesetz, Grenzen und Standard; `synthTuningValues` liefert nur Zahlen und `parseTuning` verliert davon nichts; Rundweg Werte → Zahlen → `modelDParams` erhält jede Wahl und jeden Schalter; `modelDParams({})` = Standards; `cutoff: 99` → +5; unbekannter Index → Standard; Cutoff 0 ≈ 630 Hz ±5 %, −5 = 20 Hz, +5 = 20 kHz; Zeiten an den Marken kommen als Sekunden an; jeder Platzhalter enthält jeden Schlüssel.
- [ ] **Step 2–4:** scheitern, umsetzen, grün.
- [ ] **Step 5: Commit** `feat(synth): the front's values, their laws and their way to the player`

---

### Task 3: Die Stimme im Spieler

**Files:**
- Create: `native/core/src/voices/modeld.cpp`
- Modify: `native/core/data/music.json` (`voices.bass.modeld: ["mono"]`, `voices.lead.modeld: ["mono"]`, `voiceKinds.bass/lead.modeld: { kind: "synth", hidden: false }`), `native/core/data/sound.json` (`uses.bass.modeld: []`, `uses.lead.modeld: []`)
- Modify: `native/core/src/sampler.h` (`modelDVoice(...)`, `VoiceState::mono`, neuer virtueller Haken `Voice::retune(VoiceState&, Tones&) const`, Standard: nichts), `native/core/src/sampler.cpp` (`makeVoice`: `bass/modeld/mono`, `lead/modeld/mono`), `native/core/src/patch.h`/`.cpp` (`std::array<ModelD, MONOS> monos` mit `MONOS = 6` und `takeMono()` wie `takeChain()`), `native/core/src/engine.cpp`
- Test: `native/core/tests/test_engine.cpp`

**Interfaces:**
- Consumes: `ModelD`, `modelDParams`, `synthTuningValues` (Tasks 1, 2).
- Produces:
  - Die Stimme liest `tuning["synth/<layer>"]` beim Bauen (`makeVoice`). **Werte ohne Neustart:** Wo der Audio-Thread ein neues Setup übernimmt (`engine.cpp` beim Wechsel des Setups), ruft er für jede Schicht `voice->retune(state, tones)`; die Model-D-Stimme gibt dort ihre Werte an ihren Platz (`ModelD::set`). Der `VoiceState` bleibt bei gleicher Stimme erhalten (`rebuildVoices` behält die Seriennummer), also auch der Platz.
  - `play()`: Notenereignis → `ModelDNote` mit Startframe, Dauer in Frames aus `durBeats`, Velocity (`0.75 + 0.25 * vel` auf die Lautstärke), Vibrato aus `artSemi`/`artRate`/`artTime` (verzögerter Beginn). **Scoops und Slide-ins**: der Vorlauf (`leadBeats`) wird ignoriert, die Note beginnt auf ihrem Ereignis mit ihrer Zieltonhöhe.
  - **Stopp/Sprung/Stille:** Beim Abwürgen der Töne (Stopp) `choke()`; beim Sprung `cancelPending()` und Loslassen; die Plätze zählen in `sounding[gen][layer]` und in der Prüfung, ob der Spieler still ist. Ein Stimmenwechsel verwaist den Platz, er klingt aus. Das Vorhören einer Note (`playNote`) nutzt den Platz der Schicht, keinen neuen.
  - Kein Amp: Die Stimme steht nicht in `amps.voices`; der Spieler lässt den Amp dann von selbst weg.

- [ ] **Step 1: Tests** (`test_engine.cpp`, Stimme über `Engine::setVoices`): Funk-Spur mit Bass Model D: nicht still, bitgleich bei zwei Läufen, Spitze ≤ 0 dBFS; `setTuning` mit anderem Cutoff mitten in einer Note: Note läuft weiter (kein Neustart der Hüllkurve) und das Differenzsignal springt in der ersten Millisekunde höchstens 1 % der Spitze; `setTuning` mit Wechsel der Welle: ebenso (Überblenden); `prepare` mit neuer Rate während einer Note: kein NaN, nächste Note ±1 Cent; Stopp: in 100 ms still; Sprung mitten in eine lange Note: keine hängende Note; nach dem Ende der Spur wird der Spieler still (`busy` aller Plätze false); Stimmenwechsel weg vom Synth: Ausklang statt Abriss; Scoop-Ereignis auf dem Lead beginnt auf seinem Schlag; Bass und Lead gleichzeitig; Funk-Spur mit Legato-Bass bei Blockgrößen 64 und 256 bitgleich.
- [ ] **Step 2–4:** scheitern, umsetzen, `ctest -C Release` grün. **Eingefrorene Werte:** `tables` (neue Stimme in `voices`/`voiceKinds`) und `derived` (Stimmenlisten) ändern sich in allen Fällen; nur diese Funktionen dürfen abweichen, dann `--accept`.
- [ ] **Step 5: Commit** `feat(synth): the Model D voice plays in the engine`

---

### Task 4: Sitzung: Werte, Presets, Profile

**Files:**
- Modify: `native/core/src/session.cpp` (Zustand, Aktionen, `tuning()`/`tuningOf`, `derived()`, `tables()`), `native/core/src/profiles.cpp` (`sessionFields` Z. ~1077, Teil „sound“ Z. ~706–711, `applyParts` Z. ~819–823, Prüfung beim Lesen einer Datei neben `validAmps` Z. ~402, `writeSession` Z. ~1119)
- Test: `native/core/tests/test_logic.cpp`

**Interfaces:**
- Consumes: `synth.values`, `synth.presets`, `synthTuningValues` (Task 2).
- Produces:
  - `state.synths.<bass|lead>` = `{ values: {…alle Schlüssel…}, preset: { id, source: "factory"|"user", name } }` (Würfel-Felder in Task 6).
  - **Standard an einer Stelle:** `tuningOf` gibt für eine Schicht mit Stimme Model D ohne `synths.<layer>` die Werte des ersten Werk-Presets ihrer Art. So klingt auch ein Profil, das nur den Teil „Stimmen“ mitbringt.
  - Aktionen: `setSynthPreset { layer, id, source }`, `setSynthValue { layer, key, value }` (prüft gegen `synth.values`: Grenzen, Wahl, Schalter; kein Schrittraster), `resetSynth { layer }` (abgelehnt, wenn es das Preset nicht gibt).
  - `tuning()`: `synth/<layer>` = `synthTuningValues(values)`, nur wenn die Stimme der Schicht Model D ist.
  - `derived()`: `synthUser` = eigene Presets `[{ id, kind, name }]` (Werk-Presets stehen in `tables().SYNTH`); `synthState.<layer>` = `{ changed, missing }`.
  - `tables()`: `SYNTH` = `{ values, presets }`.
  - Profile: Teil „sound“ nimmt `synths` mit wie `amps`; eine Datei mit kaputtem `synths` wird abgelehnt wie bei `amps`; eine Sitzung von vorher ohne `synths` bleibt ohne.
  - Der Schalter „Samples ↔ Synth“ bekommt **keine** Änderung: der Eintrag in `voiceKinds` reicht (er wechselt nur dann zu Synth, wenn alle Schichten Samples sind).

- [ ] **Step 1: Tests:** `setVoice bass modeld mono` → `synths.bass` mit dem ersten Bass-Preset, `tuning()` hat `synth/bass` nur aus Zahlen; `setSynthValue cutoff 2` → nur dieser Wert, `changed`; `setSynthValue osc1Wave "narrow"` → Index im Tuning; `resetSynth`; unbekannter Schlüssel, Wert außerhalb, falsche Wahl → abgelehnt; `setVoice bass sample finger` → kein `synth/bass`, `synths.bass` bleibt für die Rückkehr; Profil mit `synths` stellt die Werte wieder her, auch mit unbekanntem Preset (`missing`, `resetSynth` abgelehnt); Profil nur mit Stimmen (Model D) → Standardwerte im Tuning; Sitzung ohne `synths` lädt unverändert; `playsAmp` für Model D false. **Eingefrorene Werte:** `tables` und `derived` ändern sich in allen Fällen (neue Felder); `state`, `track`, `events` nicht.
- [ ] **Step 2–4.** **Step 5: Commit** `feat(synth): the session keeps a synth per layer and gives it to the player`

---

### Task 5: Eigene Presets in `synth.json`

**Files:**
- Modify: `native/core/src/session.cpp` (Laden im Konstruktor, Schreiben über `pending.write` wie `nam.json`, `synth.damaged.json` wie `nam.damaged.json`)
- Test: `native/core/tests/test_logic.cpp`

**Interfaces:**
- Consumes: Task 4.
- Produces:
  - `synth.json` = `{ "presets": [{ id, kind, name, values }] }`; `id` vom Kern (`"u1"`, `"u2"`, …).
  - Aktionen: `saveSynthPreset { layer, name, id? }` (ohne `id` neu, mit `id` überschreiben), `renameSynthPreset { id, name }`, `deleteSynthPreset { id }`. Name getrimmt, 1..40 Zeichen. Speichern setzt `preset` der Schicht auf das gespeicherte.

- [ ] **Step 1: Tests:** speichern, nach neuer `Session` mit derselben Ablage wieder da; überschreiben ändert keine Songs (Kopie); umbenennen; löschen → `missing` bei Schichten, die es nutzen; leerer Name abgelehnt; beschädigtes `synth.json` → `synth.damaged.json` einmal; Schreibfehler → „nicht gespeichert“ wie bei `nam.json`.
- [ ] **Step 2–4.** **Step 5: Commit** `feat(synth): own presets in synth.json`

---

### Task 6: Der Stil wählt einen Synth

**Files:**
- Modify: `native/core/data/music.json` (`styles[].synth = { bass: { chance, presets }, lead: { chance, presets } }`), `native/core/src/session.cpp`, `native/tests/ui/fixture.js`
- Test: `native/core/tests/test_logic.cpp`; ganze UI-Suite

**Interfaces:**
- Consumes: Tasks 4, 5; Preset-IDs (bis Task 7 die Platzhalter; Task 7 trägt die echten ein).
- Produces:
  - `pickSynths()` in der Sitzung, **unmittelbar vor jedem `pickAmps()`** (die Stellen, an denen heute `pickAmps` läuft, außer beim ersten Lesen der Sammlung), nach dem Setzen des neuen Seeds (bei `surprise` erst nach dem neuen Seed). Würfel je Schicht aus dem Seed der Variante mit eigenem Fork (`"synth:" + layer`), die anderen Würfe des Songs bleiben gleich.
  - Zustand je Schicht in `synths.<layer>`: `auto` (vom Stil gewählt), `hand` (Hand-Wahl, gilt bis `setStyle`), `before` (die Stimme, die der Synth ersetzt hat). Treffer: Stimme Model D, Preset aus der Liste des Stils, `before` gemerkt. Kein Treffer: war die Schicht vom Würfel Model D, kommt `before` zurück. Hand-Wahl (`setVoice` der Schicht oder `setSynthPreset`) setzt `hand`; neue Varianten würfeln die Schicht dann nicht.
  - **Lead aus:** In keinem Stil ist das Lead an. Gewürfelt wird trotzdem; das Lead spielt den gewürfelten Synth, sobald der Nutzer es einschaltet (wie der Amp des Leads). (Entscheidung des Nutzers, 2026-12-20.)
  - Schalter: `namSettings.auto` gilt für Amps und Synth zusammen.
  - Startwerte: Funk Bass 0,30; Psych Lead 0,35; Dreamy Lead 0,30, Bass 0,15; Reggae Bass 0,15; Blues Lead 0,10; Rock/Hardrock/Pop-Punk/Country Lead 0,05, Bass 0.
  - **UI-Tests stabil:** Die Vorrichtung legt beim Start ein `nam.json` mit `settings.auto = false` in den Testordner; Tests, die die automatische Wahl brauchen, schalten sie selbst ein (wie heute die NAM-Tests).

- [ ] **Step 1: Tests:** gleiche Variante → gleiche Wahl, auch nach Neustart; über 400 Varianten Funk-Synth-Bass 0,30 ± 0,06; ein Treffer, dann ein Fehlwurf → die alte Stimme ist zurück; Hand-Wahl hält über `stepVariant`, nicht über `setStyle`; `surprise` würfelt mit dem neuen Seed; Schalter aus → kein Würfeln; gespeicherter Song lädt ohne neues Würfeln; Folge, Form und Amps bei gleicher Variante wie vorher.
- [ ] **Step 2–4.** **Eingefrorene Werte:** Alle `session`-Fälle starten mit Funk; Fälle, deren Variante einen Synth-Bass würfelt, ändern `state`, `track`, `tuning` und `events`. Vor `--accept`: jede abweichende Variante muss einen Treffer im Würfel haben (Liste ausgeben), sonst ist es ein Fehler.
- [ ] **Step 5:** ganze UI-Suite (`npm run test:app`) grün.
- [ ] **Step 6: Commit** `feat(synth): the style may choose a synth bass or lead`

---

### Task 7: Die Werk-Presets und Hörpaare

**Files:**
- Modify: `native/core/data/sound.json` (`synth.presets`: je 6–8 Bass und Lead), `native/core/data/music.json` (Preset-Listen der Stile)
- Create: `native/tools/synth-ab.mjs` (rendert je Preset eine Linie nach `.superpowers/synth-ab/` mit Hörseite wie `writeAbPage`)
- Test: `native/core/tests/test_engine.cpp` oder `test_modeld.cpp`

**Interfaces:**
- Consumes: Tasks 1–3; `patches.json`.
- Produces: Preset-IDs für die Stile; Hörseite für den Nutzer.

- [ ] **Step 1: Tests:** jedes Preset enthält jeden Schlüssel; jedes klingt über 4 Takte (nicht still, kein NaN); **Lautheit mit Bezug:** RMS derselben Linie je Bass-Preset innerhalb ±2 dB von `bass/sample/finger`, je Lead-Preset innerhalb ±2 dB von `lead/sample/guitar`; Spitze ≤ 0 dBFS; Namen de/en ohne „Moog“.
- [ ] **Step 2:** scheitern. **Step 3:** Kandidaten aus `patches.json` übertragen (Bass: Midnight Funk, Air Bass, Sawyer, Kraft, Bubble, More Bounce, Sub, Soft Rez, MusicRadar-Bass; Lead: Nothin' Lead, Classic Stanley, '70s Violin, Fuzz, 3-Square, Sync-Strike, Square Meow, West Coast Ghost, Outlaw, MusicRadar-Leads); `octave` so, dass die Linie des Generators in der gemeinten Lage klingt; Hüllkurven-Zeiten nach Gehör; je Art 6–8 auswählen; `volume` auf den Lautheitsbezug; eigene Namen; Preset-Listen der Stile eintragen. **Step 4:** grün; Hörseite erzeugt.
- [ ] **Step 5: Commit** `feat(synth): the factory presets for bass and lead`

---

### Task 8: „▶ Anhören“

**Files:**
- Modify: `native/core/src/session.cpp` (`Session::probe`: Anfrage `{ synth: "bass"|"lead" }`), `native/core/data/sound.json` (`synth.probes.bass`, `synth.probes.lead` in der Form von `amps.probes`: Song-Angaben, die der Generator spielt)
- Test: `native/core/tests/test_logic.cpp`

**Interfaces:**
- Consumes: Task 4.
- Produces: Probe mit der Stimme der Schicht und **Klang und Tuning der Sitzung** (nicht einem eigenen neutralen Klang), nur diese Schicht hörbar. Die Hülle bleibt, wie sie ist (`probe` mit `json`, `seq`; Antwort `probe { seq, started }`).

- [ ] **Step 1: Tests:** `probe({synth:"bass"})` → Spur mit `bass/modeld/mono`, `synth/bass` im Tuning gleich dem der Sitzung, nur Bass hörbar; unbekannte Schicht → leer; ändert die Sitzung nicht.
- [ ] **Step 2–4.** **Step 5: Commit** `feat(synth): a sound sample of the layer's synth`

---

### Task 9: Die Oberfläche

**Files:**
- Create: `native/app/ui/synth-panel.js`
- Modify: `native/app/ui/app.js`, `native/app/ui/knob-slots.js`, `native/app/ui/timbre-panel.js` (Klang-Knöpfe der Schicht bei Model D ausblenden statt grau), `native/app/ui/amp-panel.js` (Amp-Anzeige bei Model D ausblenden), `native/app/ui/voices-panel.js`, `native/app/ui/app.css`, `native/app/ui/i18n/de.js`, `native/app/ui/i18n/en.js`, Wortlaut im NAM-Manager („Stil wählt Amp und Synth“)
- Test: `native/tests/ui/synth-panel.spec.js`, `native/tests/ui/hints.spec.js` (neue Begriffe), `node native/tools/ui-check.mjs`

**Interfaces:**
- Consumes: `tables().SYNTH`, `state.synths`, `derived().synthUser`, `derived().synthState`, Aktionen aus Tasks 4, 5, Probe aus Task 8.
- Produces:
  - **Modul:** Bei Model D ersetzt die Anzeige `#synth-chip-<layer>` („Synth <Preset>“, Marke „automatisch“ wie beim Amp) die Amp-Anzeige am selben Platz. Bass: Zeile 1 des Knopfrasters zeigt die Schnellregler Cutoff, Emphasis, Kontur statt der Klang-Knöpfe, Zeile 2 bleibt leer. Lead: die Aufgaben-Wahl wird eine Zeile hoch, Zeile 2 zeigt Cutoff, Emphasis, Glide. Nur solange die Schicht Model D spielt.
  - **Fenster** `#synth-panel` (`<dialog>`) nach `b2.html`: Leiste des Signalwegs 1–5 oben, Felder in der Reihenfolge des Geräts mit Holzwangen, Gruppen mit Symbol und Namen, drei gleich gebaute Oszillator-Karten (rechts fester Platz für die Frequenz, bei Oszillator 1 der Bezugston), Mischer als Liste, Kippschalter für die Paare, Tastatur als Wahl „aus · ⅓ · ⅔ · voll“, Hüllkurven untereinander; Kopf (Schicht, LCD-Preset-Wahl ‹ ›, „geändert“, „(gelöscht)“, „Preset zurücksetzen“, „Als eigenes Preset speichern …“, „▶ Anhören“/„■ Stopp“, Schließen), Reiter Bass/Lead/Eigene, „…“-Menü an eigenen Presets (Umbenennen, Überschreiben, Löschen mit Rückfrage), die Front mit Hüllkurven-Zeichnungen, die beim Drehen mitlaufen; Lage und Welle als Segmente (`role=radiogroup`), Schalter mit `aria-pressed`, Knöpfe über `createKnob` mit den Gesetzen aus `synth.values` (Zeitskala, feine Verstimmung), Doppelklick auf den Preset-Wert.
  - **Sofort hören:** Läuft etwas, wirkt jeder Dreh live. Läuft nichts, spielt ein Dreh die Vorhör-Note der Schicht (`note`), höchstens alle 0,3 s.
  - Eigener Bereich der Folgenummern für die Probe (ab 7000; der NAM-Manager nutzt ab 9000).

- [ ] **Step 1: UI-Tests:** Stimme „Synth (Model D)“ → Anzeige und Schnellregler erscheinen, Amp-Anzeige und Klang-Knöpfe verschwinden; Anzeige öffnet das Fenster; Preset wechseln ändert Werte; Schnellregler drehen → „geändert“, derselbe Wert im Fenster; Hüllkurven-Zeichnung ändert sich beim Drehen; „Preset zurücksetzen“; eigenes Preset speichern, umbenennen, löschen (mit Rückfrage), dann „(gelöscht)“; „▶ Anhören“ startet (`engine.playing`), „■ Stopp“ endet; Dreh ohne Wiedergabe spielt die Vorhör-Note, Drehen in schneller Folge höchstens alle 0,3 s; Tastatur (Tab, Pfeile, Enter, Escape schließt, Fokus zurück zur Anzeige); 1280 × 720 ohne waagerechtes Scrollen; Englisch ohne rohe Schlüssel; Hinweistexte für jeden neuen Begriff; mit eingeschalteter automatischer Wahl und einer Variante mit Synth-Bass zeigt die Anzeige „automatisch“.
- [ ] **Step 2:** scheitern. **Step 3:** umsetzen. **Step 4:** `npm run test:app -- synth-panel.spec.js hints.spec.js` grün; `ui-check.mjs` ohne Probleme.
- [ ] **Step 5: Commit** `feat(synth): the synth window and the quick knobs`

---

### Task 10: Abschluss

**Files:**
- Modify: `native/UEBERGABE.md` (Synth: Aufbau, Setzungen, Messwert `cost`, Presets, offene Hörurteile), `native/PROTOKOLL.md` falls dort Aktionen gelistet sind

- [ ] **Step 1:** volle Prüfung: `pwsh -NoProfile -File native/build.ps1`, `npm test`, `npm run test:app`, `node native/tools/ui-check.mjs`; Fehlschläge mit Ursache benennen.
- [ ] **Step 2:** Bild des Fensters (verdeckter Desktop) und Hörseite `.superpowers/synth-ab/`.
- [ ] **Step 3: Commit** `docs: the handover on the Model D synth`
