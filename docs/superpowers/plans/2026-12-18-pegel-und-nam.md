# Pegel an den Amps und NAM-Profile: Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Jeder Amp-Wähler kann ein NAM-Profil spielen (aus Datei, dann von TONE3000), und alle Amps bekommen einen gemeinsamen Eingangspegel, damit Clean clean bleibt.

**Architecture:** Der Kern spielt NAM über NeuralAmpModelerCore (FetchContent, wie JUCE und nlohmann). Ein NAM-Profil ist JSON-Text; die Sitzung legt es über `btg::Storage` ab (Index `nam.json`, je Profil `nam-<hash>.nam`) und nennt es im Amp-Zustand `nam:<hash>`. Die Hülle reicht den Text der Engine (`Engine::setNamModel`), die das Modell außerhalb des Audio-Threads baut und tauscht. Pegel: ein Eingangsabgleich je Stimme in `sound.json`, ein Bezug für alle.

**Tech Stack:** C++20 (Kern, Engine), NeuralAmpModelerCore v0.6.2 (MIT) mit Eigen 5.0.1 (MPL-2.0), JUCE-Hülle mit WebView2, Seite in JS, Playwright gegen die App, Node-Werkzeuge.

**Spec:** `docs/superpowers/specs/2026-12-18-pegel-und-nam-design.md`

## Global Constraints

- Ein Zweig: `feat/nam-amps`. Nichts nach `develop`, nichts pushen.
- Kommentare: Englisch in Kern und Werkzeugen, Deutsch in `native/app/ui` und den Oberflächentests. Commit-Nachrichten Englisch, Ende `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Tests unsichtbar: nie `BTG_SHOW=1`, nie `start.cmd`.
- Kein fremdes NAM-Profil im Repository. Tests nehmen die Beispielmodelle aus dem heruntergeladenen Quellbaum des Kerns (MIT), über einen Pfad, den CMake setzt.
- Der Audio-Thread allokiert und sperrt nicht (wie `AmpRun`). Modelle werden im Nachrichten-Thread gebaut.
- Ein fehlendes Profil spielt den Preset, den der Stil vorschlägt; nie Stille.
- Export klingt wie die Wiedergabe.
- Lizenzen in `native/LICENSES.md`: NeuralAmpModelerCore (MIT), Eigen (MPL-2.0).

## Review Focus

1. Ein Song mit `nam:<hash>`, dessen Datei fehlt (anderer Rechner): spielt den Stil-Preset, zeigt den Hinweis, verliert die Wahl nicht beim Speichern.
2. Gerät mit 44,1 kHz: ein 48-kHz-Profil klingt gleich wie bei 48 kHz (Umrechnung), kein Knacken beim Wechsel.
3. Ein kaputtes oder fremdes JSON als `.nam`: klare Meldung, nichts gespeichert, kein Absturz.
4. Profil wechseln während der Wiedergabe: kein Aussetzer, kein Knacken, Rechenlast im Rahmen.
5. Bass mit NAM und Mischung: trocken und nass liegen zeitlich gleich (die Latenz des Modells ist 0, die der eigenen Presets nicht).

---

### Task 1: NAM-Kern einbinden und vermessen

**Files:** Modify `native/core/CMakeLists.txt`, `native/LICENSES.md`; Create `native/core/tests/test_nam.cpp`.

- [ ] FetchContent: `https://github.com/sdatkinson/NeuralAmpModelerCore/archive/refs/tags/v0.6.2.tar.gz` und `https://gitlab.com/libeigen/eigen/-/archive/5.0.1/eigen-5.0.1.tar.gz`. Eine statische Bibliothek `btg_nam` aus `NAM/*.cpp` und `NAM/*/*.cpp`, Eigen und `Dependencies/nlohmann` als System-Includes, `NAM_ENABLE_A2_FAST`, `NOMINMAX`. Definition `BTG_NAM_EXAMPLES` = Pfad zu `example_models` für die Tests.
- [ ] Test `btg_nam_tests` zuerst (rot, solange die Bibliothek fehlt): lädt `A2.nam`, `wavenet_a1_standard.nam`, `lstm.nam`; `Reset(48000, 512)`; 1 s Sinus 220 Hz bei −18 dBFS RMS; Ausgabe endlich, nicht stumm. Druckt Echtzeitfaktor je Modell (A2 voll, A2 Lite über `SetSlimmableSize`, A1).
- [ ] ctest-Eintrag `nam`. Lizenzen eintragen.
- [ ] Commit `build(core): NeuralAmpModelerCore and Eigen; a check that loads and plays its example models`.

### Task 2: `NamAmp` im Kern

**Files:** Create `native/core/src/nam_amp.h`, `nam_amp.cpp`; Modify `native/core/tests/test_nam.cpp`.

**Interfaces — Produces:**
- `struct NamModel` (gebaut, nicht im Audio-Thread): `static std::shared_ptr<NamModel> load(const std::string& json, double sampleRate, int maxBlock, std::string& error)`; Felder: das DSP-Objekt, `modelRate`, `inputLevelDbu` (optional), `loudness` (optional), ein Resampler-Paar falls `sampleRate != modelRate`.
- `class NamRun { void set(const NamModel*, double gainDb, double toneDb, double sampleRate); void process(const float* in, float* out, int n); void reset(); }` mono.
- `double namInputGainDb(std::optional<double> inputLevelDbu)` = `REFERENCE_DBU − inputLevelDbu` ohne Wert 0; `REFERENCE_DBU` ist der Pegel unseres gedachten Interfaces für 0 dBFS (Konstante, Startwert 12 dBu wie die Voreinstellung des NAM-Plugins).
- `double namOutputGainDb(std::optional<double> loudness)` = `TARGET_LOUDNESS − loudness`, ohne Wert 0; `TARGET_LOUDNESS` −18 dB.

- [ ] Tests zuerst: Eingangs- und Ausgangsregel mit und ohne Metadaten; `load` mit kaputtem JSON gibt Fehlertext und kein Modell; 44,1 kHz gegen 48 kHz: Pegel eines 1-kHz-Sinus nach dem Modell innerhalb 0,5 dB, Grundton bei 1 kHz (Umrechnung wirkt); Gain +12 dB verzerrt mehr (Klirranteil steigt); Ton −6 dB senkt 8 kHz.
- [ ] Resampler: eigener gefensterter Sinc (Kaiser, 32 Stützstellen), nur wenn die Raten verschieden sind; Latenz wird gemeldet und vom Bass-Mix ausgeglichen.
- [ ] Commit `feat(core): NamAmp: a NAM model with calibrated input, normalised output, gain, tone, and resampling to its rate`.

### Task 3: Engine spielt NAM

**Files:** Modify `native/core/src/engine.cpp`, `native/core/include/btg/engine.h`, `native/core/tools/render.cpp`; Test `native/core/tests/test_engine.cpp` (oder wo die Amp-Tests der Engine stehen).

**Interfaces — Produces:** `void Engine::setNamModel(const std::string& id, const std::string& json)` (Nachrichten-Thread; baut für die aktuelle Rate, beim nächsten `prepare` neu); in der Tuning-Zeile `amp/<layer>` der Preset-Name `nam:<id>`. Unbekannte ID: der Ersatz-Preset aus `amp/<layer>.fallback`.

- [ ] Tests zuerst: Render mit `nam:<id>` gleich `NamRun` auf dem trockenen Signal der Schicht (Mitte, mit Abgleich und Pegeln wie bei `AmpRun`); fehlende ID spielt den Ersatz-Preset; Wechsel während des Spielens überblendet wie heute die Generationen; Bass-Mix mit NAM liegt zeitlich gleich.
- [ ] `btg_render` nimmt `--nam <Ordner>` (Dateien `<id>.nam`).
- [ ] Commit `feat(engine): a layer's amp can be a NAM model`.

### Task 4: Sitzung: Profile ablegen, wählen, fehlen

**Files:** Modify `native/core/src/session.cpp`, `native/core/src/profiles.cpp` (falls Amps dort gespeichert werden), `native/PROTOKOLL.md`; Test `native/core/tests/test_logic.cpp` (neuer Block `nam`).

**Interfaces — Produces:** Aktionen `addNam { text, name, kind, origin? }` → Speichert `nam-<hash>.nam` und Eintrag im Index `nam.json` (`{ id, name, kind: "guitar"|"bass", arch, origin: { source: "file"|"tone3000", toneId?, creator?, license?, url? } }`), wählt es für die Schicht, aus der es kam (`layer` in der Aktion); `removeNam { id }` nimmt den Eintrag weg (die Datei bleibt; `shortcut:` Storage kann nichts löschen). `setAmp` nimmt `nam:<id>`. `derived().nam`: die Einträge je Art; `derived().ampMissing[layer]`: der Name eines gewählten, aber fehlenden Profils. `tuning()` nennt `amp/<layer>` = `nam:<id>` und den Ersatz-Preset. Eine neue Abfrage `namText(id)` für die Hülle.

- [ ] Tests zuerst: kaputtes JSON abgelehnt (Fehlercode `badNam`), nichts geschrieben; gleiche Datei zweimal = ein Eintrag; Wahl übersteht Speichern und Laden; fehlender Text → `ampMissing` und Ersatz-Preset im Tuning; Stilwahl setzt weiter den Preset des Stils.
- [ ] Commit `feat(session): NAM profiles in the storage, chosen per layer, falling back to the style's preset`.

### Task 5: Hülle und Seite: NAM-Datei laden

**Files:** Modify `native/app/PluginProcessor.cpp` (Modelltexte an die Engine, bei Wahl und beim Start), `native/app/ui/amp-panel.js`, `native/app/ui/i18n/de.js`, `en.js`, `native/app/ui/app.css`; Test `native/tests/ui/amp.spec.js` (oder die Datei der Amp-Tests).

- [ ] Im Amp-Fenster unter dem Wähler: „NAM-Datei laden …“ (`<input type=file accept=".nam">`, Text per `FileReader`, Aktion `addNam`), Ablegen einer Datei auf das Fenster tut dasselbe. Im Wähler eine Gruppe „NAM“ mit den Profilen der Art. Bei einem NAM-Profil: Herkunft (Datei oder TONE3000 mit Ersteller, Lizenz, Link) und „Entfernen“. Fehlt das gewählte: Hinweis „Profil fehlt: <Name>, es spielt <Preset>“.
- [ ] Oberflächentests zuerst (mit `A2.nam` aus dem Quellbaum): laden, gewählt, Wähler zeigt es, Wiedergabe läuft ohne Neustart, Entfernen, kaputte Datei mit Meldung, beide Sprachen ohne rohe Schlüssel, 360 px ohne waagerechtes Scrollen.
- [ ] Commit `feat(ui): load a NAM file into an amp`.

### Task 6: Pegel (Teil 1)

**Files:** Create `native/tools/amp-levels.mjs`; Modify `native/core/data/sound.json` (je Stimme mit Amp `ampInput` in dB; Gain-Startwerte der Presets), `native/core/src/engine.cpp` (Abgleich vor jedem Amp, eigener wie NAM); Test im Kern und Klangvergleich.

- [ ] `amp-levels.mjs`: je Stimme, auf der ein Amp spielt, Songs aller Stile mit dieser Stimme trocken rendern (`btg_render --dry`, nur die Schicht), RMS am Amp-Eingang messen; Ausgabe Tabelle und die Abgleichwerte zum Bezug `REFERENCE_RMS` (Startwert −18 dBFS; ersetzt durch die Aufnahme des Nutzers).
- [ ] Test zuerst: nach dem Abgleich liegt jede Stimme innerhalb 1 dB des Bezugs.
- [ ] Gain-Startwerte: Clean und Warm so, dass der Klirranteil eines kräftigen Takts unter einer Schwelle bleibt (aus dem Klirranteil des Helix-Clean-Renders), die anderen so, dass ihr mittlerer Klirranteil gleich bleibt.
- [ ] Hörpaare je Preset (heute gegen neu, ein leiser und ein lauter Teil) nach `.superpowers/amp-levels`.
- [ ] Eingefrorene Klangwerte neu, nur die betroffenen Fälle; Begründung im Commit.
- [ ] Commit `feat(sound): one input level for every voice an amp plays on; gain defaults re-set`.

### Task 7: TONE3000 (Teil 3)

**Files:** Create `native/app/Tone3000.cpp/.h` (PKCE, Token, DPAPI, Abruf), Modify `PluginEditor.cpp` (Fenster mit `WebBrowserComponent`, Abfangen von `http://127.0.0.1/callback`), `amp-panel.js`; Create `native/tools/t3k-mock.mjs` (nachgebauter Server für Tests); Test `native/tests/ui/tone3000.spec.js`.

- [ ] Basis-URL über `BTG_T3K_BASE` (Tests: der nachgebaute Server). Schlüssel `t3k_pub_…` als Konstante.
- [ ] Ablauf: Knopf → Fenster mit `/api/v1/oauth/authorize?prompt=select_tone&format=nam&gears=amp-cab,amp|<Bass>&preview=true` → Rückruf `code`, `tone_id` → Token → `GET /tones/{id}`, `GET /models?tone_id=&architecture=2` (sonst ohne) → Modell wählen (A2, sonst Standard) → `model_url` laden → `addNam` mit Herkunft.
- [ ] Tests gegen den nachgebauten Server: ganzer Ablauf, abgelehnte Anmeldung, Netzfehler mit Meldung, Token-Erneuerung, Abmelden löscht den Schlüssel.
- [ ] „Powered by TONE3000“ nach deren Vorgaben (die Seiten „Design Requirements“ und „Cross-Promotion“ vorher lesen und im Entwurf nachtragen).
- [ ] Commit `feat(app): find and add NAM profiles on TONE3000`.

### Task 8: Abschluss

- [ ] Ganze Prüfung: `native\build.ps1`, `npm test`, `npm run test:app`, `ui-check.mjs`, Klangvergleich.
- [ ] Übergabe-Abschnitt in `native/UEBERGABE.md`, `docs/interface.md`, `PROTOKOLL.md`.
- [ ] Ein frischer Prüfer über den ganzen Zweig.

Teil 4 (Empfehlungen) kommt nach dem ersten echten Lauf mit der Anmeldung des Nutzers: dann suche ich Kandidaten, er hört vor und wählt.
