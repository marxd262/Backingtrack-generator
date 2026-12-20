# Empfohlene Amps Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ein Reiter „Empfohlen“ im NAM-Manager mit 29 Empfehlungen (der Liste des Nutzers) als Karten; „Holen“ lädt über `load_tone`; das Fenster von TONE3000 bleibt aus dem Manager offen, bis man es schließt.

**Architecture:** Die Liste liegt in `sound.json` (`amps.recommended`) und kommt über `tables()` auf die Seite. `Tone3000` lädt eine gegebene Tone-ID (`prompt=load_tone`) und hält das Fenster für den Manager offen: jede Rückleitung wird abgefangen, das Profil im Hintergrund geladen (eine Warteschlange), die Auswahl im selben Fenster neu geöffnet. Die Seite fügt mit `namAdd` hinzu, mit Gruppe und Tags der Liste.

**Tech Stack:** C++20, JUCE 8, WebView2-Seite in JavaScript, Playwright.

**Spec:** `docs/superpowers/specs/2026-12-19-nam-empfehlungen-design.md` (Kandidaten: `2026-12-19-nam-empfehlungen-kandidaten.md`)

## Global Constraints

- Zweig `feat/nam-amps`; nichts pushen; Kommentare: Kern/Hülle englisch, Seite/UI-Tests deutsch; Commits englisch mit `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Tests unsichtbar, gegen den nachgebauten Server (`native/tools/t3k-mock.mjs`), nie gegen TONE3000 selbst.
- Die Liste genau wie im Entwurf (Abschnitt „Die Liste“); 110434 ist ein Eintrag mit `warm` und `crunch`; 29376 mit Modell „Dirt - Full Rig“.
- Gruppenname = Anzeigename des ersten Tags (Clean, Warm, Chime, Crunch, Drive, High Gain, Fuzz, Bass Warm, Bass Growl, Bass Drive).
- `load_tone` und die Auswahl aus dem Manager mit `architecture=2`; aus dem Amp-Fenster bleibt alles wie heute (ein Profil, dann zu).

## Review Focus

1. **Zwei Wahlen schnell hintereinander im offenen Fenster:** beide Profile kommen an, in ihrer Folge. Test in Task 2.
2. **Holen eines Tones, der schon in der Sammlung ist:** kein Laden, die Karte zeigt „✓ In der Sammlung“. Test in Task 3.
3. **Ein Abbruch oder Netzfehler beim Holen:** die Karte verlässt „wird geholt …“, oben steht die Meldung. Test in Task 3.
4. **Das Fenster aus dem Amp-Fenster:** schließt nach einer Wahl wie bisher (die vorhandenen Tests in `amps.spec.js`).
5. **Eine Bildadresse, die nicht lädt:** die Karte zeigt das Amp-Symbol-Grau, kein Fehler, der den Test bricht (in Tests sind die Bildadressen leer oder lokal).

---

### Task 1: Die Liste in den Daten und in `tables()`

**Files:** `native/core/data/sound.json` (`amps.recommended`), `native/core/src/sound_data.{h,cpp}` (Text wie `namProbes`), `native/core/src/session.cpp` (`tables()`: `NAM_RECOMMENDED`), Test `native/core/tests/test_logic.cpp`, `native/PROTOKOLL.md` (Abschnitt 4, Tabellen)

**Interfaces:** `tables().NAM_RECOMMENDED`: Liste von `{ toneId, title, creator, license, url, image, tags, pedal?, model? }` (Texte; `tags` Wörter aus `amps.tags`).

- [ ] **Step 1: Test:** `NAM_RECOMMENDED` hat 29 Einträge, Tone-IDs eindeutig, jede Tag-Liste nicht leer und nur aus `amps.tags`, jeder Klang hat mindestens 2 Einträge, 110434 trägt `warm` und `crunch`, 29376 hat `model` „Dirt - Full Rig“, jede `url` beginnt mit `https://www.tone3000.com/tones/`, jedes `image` ist leer oder beginnt mit `https://assets.tone3000.com/`.
- [ ] **Step 2: Rot** (`btg_logic_tests`), **Step 3: Umsetzen** (Liste aus der Kandidatendatei für die gewählten ids), **Step 4: Grün**, **Step 5: Commit** `feat(data): the recommended NAM amps (the user's list) in the tables`.

### Task 2: `Tone3000`: `load_tone`, Fenster bleibt offen, Warteschlange

**Files:** `native/app/Tone3000.{h,cpp}`, `native/app/PluginEditor.cpp` (Nachricht `tone3000` mit `toneId`, `keep`, `model`), `native/tools/t3k-mock.mjs` (`load_tone`; Töne nach id mit eigenem Modelltext), Test `native/tests/ui/nam-shell.spec.js`

**Interfaces:**
- `void Tone3000::select (const juce::String& layer, const juce::String& group, const juce::String& language, bool keepOpen = false);`
- `void Tone3000::load (const juce::String& toneId, const juce::String& group, const juce::String& model, const juce::String& language);` (hält offen wie der Manager)
- `static juce::var pickModel (const juce::var& models, const juce::String& name = {});` (Name ohne Groß/klein, alle Bindestriche gleich; fehlt er: wie heute)
- Ergebnis zusätzlich `toneId`; Nachricht `tone3000 { layer?, group?, toneId?, model?, keep? }` (`toneId` gesetzt: `load`; sonst `select` mit `keep` = kein `layer`).
- Mock: `startMock(modelText, mode, byTone = {})` – `byTone[id]` = Modelltext des Tones `id`; `load_tone` leitet mit der angefragten `tone_id` zurück; jeder Ton hat Titel „Testamp <id>“ außer 42 (wie bisher).

- [ ] **Step 1: Tests:** aus dem Manager (`post('tone3000', { group: 'Clean' })`): nach der ersten Wahl kommt eine zweite Anfrage an `authorize` (das Fenster lädt die Auswahl neu), das Profil liegt in `Clean`; `post('tone3000', { toneId: '7', group: 'Drive' })` lädt Ton 7 (Log: `prompt=load_tone`, `tone_id=7`, `architecture=2`) in `Drive`; zwei `load` direkt hintereinander (Töne 7 und 8) → beide Dateien da; aus dem Amp-Fenster (`layer: 'chords'`) nur eine Anfrage an `authorize`.
- [ ] **Step 2: Rot**, **Step 3: Umsetzen**, **Step 4: Grün** (`nam-shell.spec.js`, `amps.spec.js`), **Step 5: Commit** `feat(app): TONE3000 loads a given tone and stays open for the manager`.

### Task 3: Der Reiter „Empfohlen“

**Files:** `native/app/ui/nam-manager.js`, `native/app/ui/app.css`, `native/app/ui/i18n/de.js`, `en.js`, `native/app/PluginProcessor.cpp` (`namAdd`: `tags` aus der Nachricht vor den geratenen), Test `native/tests/ui/nam-recommended.spec.js`

**Interfaces:** Reiter `#nam-tab-rec` / `#nam-panel-rec`; Filter `.nam-rec-filter[data-tag]`; Karten `.nam-rec-card[data-tone]` mit `.nam-rec-get`, `.nam-rec-listen` (Link), `.nam-rec-have`, `.nam-rec-pedal`, `.nam-tag`.

- [ ] **Step 1: Tests** (Mock mit Tönen 69174, 104093 …, Modelltexte aus den Beispielen): Reiter-Folge Bibliothek, Empfohlen, Hinzufügen, Einstellungen; Filter „Alle 29“, „Clean 4“ …; Karte 106343 zeigt „mit Pedal: Maxon OD808“; „Holen“ auf 69174 → Datei in `Clean`, Tags `["clean"]`, Karte „✓ In der Sammlung“, kein zweites Holen; danach „Holen“ auf 104093 ohne Partnerschaftsseite; ein Ton, der schon da ist (gleiche Tone-ID), zeigt sofort „✓“; Abbruch (Mock `cancel`) → Karte wieder „Holen“, keine Meldung; Netzfehler (Mock `noModel`) → Meldung; „Auf TONE3000 anhören“ geht als `external` mit der Adresse der Liste; englisch ohne rohe Schlüssel.
- [ ] **Step 2: Rot**, **Step 3: Umsetzen**, **Step 4: Grün** (dazu `nam-manager.spec.js`, `layout.spec.js`), **Step 5: Commit** `feat(ui): the recommended amps tab`.

### Task 4: Abschluss

- [ ] `pwsh -NoProfile -File native/build.ps1`, `npm test`, `npm run test:app`, `node native/tools/ui-check.mjs`; ein Bild des Reiters; `native/UEBERGABE.md`, `native/PROTOKOLL.md` (Nachricht `tone3000`); Commit `docs: the recommended amps in the handover`.
