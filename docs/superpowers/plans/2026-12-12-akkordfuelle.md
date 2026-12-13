# Regler „Fülle“ für die Rhythmusgitarre: Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ein Drehregler „Fülle“ im Modul „Folge“ stellt ein, wie viele Saiten die angeschlagene Rhythmusgitarre trifft: links Einzeltöne, Mitte wie heute, rechts volle Griffe.

**Architecture:** Ein neues optionales Track-Feld `fullness` (0 bis 1, fehlend = 0,5) verschiebt in `playChords` (`strike`) die Wahrscheinlichkeit des vollen Anschlags und macht links einen Teil der übrigen Anschläge zu Einzeltönen. Sitzung, Profile und Lanes behandeln es wie `complexity`, `loose` und `ornaments` (Aktion `setRhythmKnob`, Profilteil `rhythm`). Die Seite baut den Knopf in `rhythm.js` mit, platziert ihn aber in der Fußzeile von „Folge“ hinter „Griffe“.

**Tech Stack:** C++20 Kern (`native/core`, nlohmann json), Logiktests `btg_logic_tests`, Seite in plain JS (`native/app/ui`), Playwright gegen die echte App (`native/tests/ui`), Node-Werkzeuge (`native/tools`).

**Spec:** [docs/superpowers/specs/2026-12-12-akkordfuelle-design.md](../specs/2026-12-12-akkordfuelle-design.md)

## Global Constraints

- Arbeitsbaum `C:\dev\git\backingtrack-generator-fullness` auf Zweig `feat/chord-fullness`; `node_modules` als Verknüpfung (`cmd //c "mklink /J node_modules C:\dev\git\backingtrack-generator\node_modules"`), die `.onnx`-Modelle nach `native/models` kopieren. Vor dem Entfernen des Arbeitsbaums die Verknüpfung mit `rmdir` lösen.
- Die App nie sichtbar starten: kein `BTG_SHOW=1`, kein `start.cmd`. Oberflächentests laufen über `npm run test:app` (eigener Desktop).
- **Mitte = heute, bitgleich:** Ohne Feld und mit `fullness: 0.5` zieht `strike` genau so oft aus `own` wie heute. `btg_parity_tests` ohne `--accept`, Klangvergleich (`node native/tools/sound-compare.mjs`) ohne Abweichung.
- Formel (aus dem Entwurf, wörtlich): rechts `p = p0 + (1 − p0) · (2k − 1)`; links auf der Eins und am Anfang eines Halbtakt-Akkords `p = p0`, sonst `p = p0 · 2k`; Anteil Einzeltöne unter den nicht vollen Anschlägen links `q = 0,6 · (1 − 2k)`.
- Einzelton: `high` höchster oder zweithöchster Ton des Griffs je zur Hälfte; `low` und `boogie` der Grundton; `chug` unverändert. Lautstärke wie ein Teilanschlag (× 0,85).
- Kommentare im Kern und in Werkzeugen englisch, in `native/app/ui` und den Oberflächentests deutsch. Commit-Nachrichten englisch, Ende `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Name: `ui.fullness` „Fülle“ / „Fullness“.

## Review Focus

1. **Ein gespeicherter Song oder ein Profil von vorher** (ohne `fullness`) klingt und lädt wie heute; ein Profil mit `fullness: null` setzt den Song auf 0,5 zurück, eines ohne das Feld lässt ihn. Test in Task 2.
2. **Gitarre mit „Griffe: geführt“:** Einzeltöne kommen aus dem geführten Griff (`tonesAt`), nicht aus dem Barré-Griff. Test in Task 1.
3. **Halbtakt-Akkord:** Der Anfang des zweiten Akkords bleibt links voll wie die Eins, und ein Einzelton nach dem Wechsel gehört zum zweiten Akkord. Test in Task 1.
4. **Stimme ohne Gitarre oder gezupftes Muster:** Der Regler ändert nichts (Tasten, `arpeggio`). Test in Task 1; auf der Seite ist der Knopf ohne Gitarre verborgen (Task 3).
5. **Drehen während des Spielens** wirkt live ohne Neustart, wie bei Verzierungen. Test in Task 3.

---

### Task 1: Der Generator spielt die Fülle

**Files:**
- Modify: `native/core/src/generator_internal.h:81` (Feld), `native/core/src/generator.cpp:142` (lesen), `native/core/src/generator.cpp` `playChords` / `strike` (~Zeile 632–645)
- Modify: `native/core/src/track.cpp:404` (`number01("fullness", "badFullness")`)
- Modify: `native/app/ui/i18n/de.js`, `en.js` (`err.badFullness`, neben `err.badOrnaments`)
- Test: `native/core/tests/test_logic.cpp`, neuer Block „fullness“ direkt nach dem Block „led“

**Interfaces:**
- Produces: Track-Feld `fullness` (`std::optional<double>` in `Track`, JSON-Zahl 0..1 oder fehlend/`null`); Fehlercode `badFullness` mit Platzhalter `{fullness}`.

- [ ] **Step 1: Write the failing test** — Block „fullness“ in `test_logic.cpp`, gebaut wie der Block „led“ (gleiche Hilfen `trackOf`, `events`, `same`, Fixture `track-funk.json`). Testtracks: Gitarre auf der Akkordspur (`voices.chords = { id: "sample", variant: "guitar" }`), `ornaments: 0` (damit die Verzierungen keine Anschläge umformen), `jobs.chords: "barre"`. Ein **Anschlag** = alle Ereignisse der Schicht `chords` mit demselben `t`; **voll** = mindestens 4 Töne, **Einzelton** = 1 Ton. Prüfungen (Zähler `fullnessWrong`, Schlusszeile `fullness: %d of 9 checks wrong`):
  1. `normalizeTrack` mit `fullness: 1.5` wirft/meldet `badFullness`; mit `0.3` bleibt der Wert.
  2. Funk ohne Feld und mit `fullness: 0.5`: `same(...)` ist wahr.
  3. Funk und Rock bei 0, 0,5 und 1: alle Ereignisse außer `layer == "chords"` gleich, und die Menge der Anschlagszeiten der Akkordspur gleich.
  4. Funk bei 0: jeder volle Anschlag liegt auf Schlag 0 eines Takts oder auf dem Schlag `change.at` eines Halbtakt-Takts; mindestens ein Einzelton.
  5. Funk bei 1: jeder Anschlag ist voll.
  6. Funk: Anteil voller Anschläge bei 0 < bei 0,5 < bei 1.
  7. Funk mit `jobs.chords: "led"` bei 0: jeder Einzelton gehört zu den Tönen des geführten Griffs desselben Takts (Vergleich: dieselben Tracks bei 1 liefern je Takt den vollen geführten Griff; der Einzelton ist einer davon).
  8. Ballade mit Halbtakt-Akkord (wie im Block „led“: `bars[0].change = { at: 2, chord: G maj }`) bei 0: der Anschlag auf Schlag 2 von Takt 0 ist voll, und Einzeltöne nach Schlag 2 in diesem Takt sind Töne von G.
  9. Funk mit `variant: "epiano"` und Funk mit Schlagwort `arpeggio` (in `tags.synths`): bei 0 und 1 `same(...)` mit 0,5.

- [ ] **Step 2: Run it to make sure it fails**

Run: `native\build.ps1 -NoApp` (baut und startet ctest), dann `native\build\core\Release\btg_logic_tests.exe native\core\tests\golden\logic`
Expected: `fullness: N of 9 checks wrong` mit N > 0 (Feld wird noch nicht gelesen).

- [ ] **Step 3: Implement** — `Track::fullness` wie `ornaments` lesen. In `strike`: `k = track.fullness.value_or(0.5)`; `onBeat = s == 0 || s == b.changeStep`; `p0 = onBeat ? 0.85 : comp.full`; `p` nach der Formel (Global Constraints). Bei `k >= 0.5` bleibt der Ablauf der Ziehungen wie heute (eine Ziehung für voll, bei `high` eine für die Saiten). Nur bei `k < 0.5` und nicht vollem Anschlag eine zusätzliche Ziehung aus `own` gegen `q`; ein Treffer gibt den Einzelton nach `Comping.part` (Global Constraints). `vel` wie beim Teilanschlag. Bei `p` = 1 oder 0 dennoch ziehen wie heute (die Zahl der Ziehungen hängt nicht von `k` ab, außer der zusätzlichen links).

- [ ] **Step 4: Run the tests and make sure they pass**

Run: wie Step 2, dazu `native\build\core\Release\btg_parity_tests.exe` (ohne `--accept`).
Expected: `fullness: 0 of 9 checks wrong`; parity ohne Abweichung; alle übrigen Blöcke unverändert. Bewegt sich eine eingefrorene Prüfsumme, ist das ein Fehler (das Feld ist in keinem eingefrorenen Track gesetzt).

- [ ] **Step 5: Commit**

```bash
git add native/core native/app/ui/i18n
git commit -m "feat(generator): a fullness for the strummed rhythm guitar, single tones to the left, full strokes to the right"
```

### Task 2: Sitzung, Profile, Lanes und Protokoll

**Files:**
- Modify: `native/core/src/session.cpp:980` (Gültigkeit `setRhythmKnob`), `:1727` (`replaceKey`), `:1894` (`derived().rhythm`)
- Modify: `native/core/src/profiles.cpp:379` (lesen), `:702` (`putOrNull(part, "fullness", …)`), `:800` (anwenden)
- Modify: `native/core/src/lanes.cpp:57` (`laneKey`: `"fullness"` hinter `"ornaments"`)
- Modify: `native/PROTOKOLL.md` (Zeilen 88, 239, 320, 388), `docs/interface.md` (Tabelle der Track-Felder nach `ornaments`, Profilteil `rhythm` Zeile 245)
- Test: `native/core/tests/test_logic.cpp`, Block „fullness“ um drei Prüfungen erweitern (Schlusszeile dann `of 12`)

**Interfaces:**
- Consumes: Track-Feld `fullness` (Task 1).
- Produces: Aktion `{ action: "setRhythmKnob", knob: "fullness", value: 0..100 }` → `track.fullness = value / 100`; `derived().rhythm.fullness` (Zahl 0..1, fehlend 0,5); Profilteil `rhythm.fullness` (Zahl oder `null`).

- [ ] **Step 1: Write the failing tests** (im Block „fullness“, mit `btg::Session` wie die Fälle in „led“ bzw. `applyParts` aus `applyParts.json`):
  10. `setRhythmKnob` mit `knob: "fullness", value: 20` setzt `track.fullness` auf 0,2, und `derived().rhythm.fullness` ist 0,2; ohne Feld zeigt `derived().rhythm.fullness` 0,5.
  11. `applyParts` mit `rhythm: { fullness: null }` entfernt ein gesetztes `fullness`; mit `rhythm: { complexity: 0.5 }` (ohne Feld) lässt es stehen; mit `rhythm: { fullness: 0.2 }` setzt es.
  12. `captureParts` eines Songs mit `fullness: 0.2` schreibt `rhythm.fullness: 0.2`, ohne Feld `null`.

- [ ] **Step 2: Run them to make sure they fail**

Run: wie Task 1 Step 2. Expected: `fullness: N of 12 checks wrong`, N ≥ 3.

- [ ] **Step 3: Implement** — `"fullness"` in jede der sechs Listen neben `"ornaments"` aufnehmen; die Doku-Zeilen um `fullness` ergänzen (Beschreibung wie im Entwurf: 0 bis 1, fehlend 0,5, nur angeschlagene Gitarre).

- [ ] **Step 4: Run the tests, then accept the frozen values that the new key moves**

Run: Logiktests wie oben. Expected: `fullness: 0 of 12`; Abweichungen nur in Prüfsummen, die `fullness` als neuen Schlüssel tragen (`session` über `derived().rhythm`, `laneKey`, `captureParts`, vermutlich `saveLast`, `loadTree`). Für jede Funktion vor dem Annehmen eine Stichprobe mit `--show <fn> <place>` ansehen: Der Unterschied ist nur `fullness` (0,5 oder `null`). Dann `--accept`. parity weiterhin unverändert.

- [ ] **Step 5: Commit**

```bash
git add native/core native/PROTOKOLL.md docs/interface.md
git commit -m "feat(session): the fullness is a rhythm knob: setRhythmKnob, derived, the profile's rhythm part and the lanes"
```

### Task 3: Der Knopf im Modul „Folge“

**Files:**
- Modify: `native/app/ui/index.html` (Fußzeile `.prog-foot`, direkt hinter `#job-slot-chords`)
- Modify: `native/app/ui/rhythm.js` (`fullness` in die Liste der Knöpfe; Sichtbarkeit)
- Modify: `native/app/ui/app.css` (`.prog-foot #fullness-cell`)
- Modify: `native/app/ui/i18n/de.js`, `en.js` (`ui.fullness`, `hint.fullness`, `part.rhythm.hint` um die Fülle ergänzen)
- Test: `native/tests/ui/jobs-ui.spec.js` (Platz und Sichtbarkeit), `native/tests/ui/rhythm.spec.js` (Verhalten wie der Test „Verzierungen“), `native/tests/ui/profiles.spec.js` (speichern und laden)

**Interfaces:**
- Consumes: `setRhythmKnob` mit `knob: "fullness"`, `derived().rhythm.fullness`, `derived().usesJob.chords` (Task 2 und vorhanden).
- Produces: `#fullness-cell` (`.knob-cell`), darin `input#fullness` (range 0..100), `label.lbl[for=fullness]` mit `data-i18n="ui.fullness"` und `data-i18n-hint="hint.fullness"`, `output#fullness-out`.

- [ ] **Step 1: Write the failing tests**
  - `jobs-ui.spec.js`: Mit Gitarre auf der Akkordspur ist `#mod-progression .prog-foot > #job-slot-chords + #fullness-cell #fullness` sichtbar; mit einem E-Piano verborgen. Bei 360, 1280 und 1600 px ist die Beschriftung „Fülle“ und die Anzeige nicht abgeschnitten (wie der Test von „Griffe“ dort).
  - `rhythm.spec.js`, neuer Test nach dem Muster „Verzierungen“: Standard 50 %, `track.fullness` fehlt; `fill('0')` → Anzeige „0 %“, `track.fullness` 0, live ohne Neustart (gleiche `sets`/`contexts`); Doppelklick → 50 %; englisch „Fullness“.
  - `profiles.spec.js`: Ein Profil, gespeichert bei 20 %, stellt nach dem Zurückdrehen auf 50 % beim Laden 20 % her.

- [ ] **Step 2: Build the app and run them to make sure they fail**

Run: `native\build.ps1 -NoTests`, dann `npx playwright test -c native/tests/ui jobs-ui.spec.js rhythm.spec.js profiles.spec.js`
Expected: die neuen Tests scheitern (`#fullness` fehlt).

- [ ] **Step 3: Implement** — Markup wie die Knopfzellen im Modul Rhythmus (`index.html` ~Zeile 408), mit deutschem Kommentar. In `rhythm.js` `'fullness'` in die Liste aufnehmen und für ihn `createKnob(slider, { origin: 'center', kind: 'teal', size: 's' })`; in `renderRhythm` `#fullness-cell.hidden = !session.derived.usesJob.chords`. CSS: die Zelle hält ihre Breite in der umbrechenden Fußzeile (wie `#job-slot-chords`). Erklärtext (Vorschlag, deutsch): „Wie voll die Gitarre anschlägt. In der Mitte wie der Stil, links öfter einzelne Töne und zwei, drei Saiten, rechts öfter der ganze Griff. Die Eins bleibt voll. Wirkt bei angeschlagenen Mustern, nicht bei gezupften.“ Englisch sinngleich.

- [ ] **Step 4: Rebuild and run the tests**

Run: `native\build.ps1 -NoTests`, dann die drei Dateien wie in Step 2, dazu `hints.spec.js` und `progression-list.spec.js` (Platz bei 1600 px).
Expected: alle grün.

- [ ] **Step 5: Commit**

```bash
git add native/app/ui native/tests/ui
git commit -m "feat(ui): the fullness knob beside the guitar's shapes in the progression module"
```

### Task 4: Hörpaare, ganze Prüfung, Übergabe

**Files:**
- Create: `native/tools/fullness-ab.mjs` (nach dem Muster von `native/tools/shapes-ab.mjs`)
- Modify: `native/UEBERGABE.md` (neuer Abschnitt „Fülle der Rhythmusgitarre“; dazu: Abschnitt Stimmführung, die Hörpaare sind gelöscht, der Arbeitsbaum ist entfernt; Abschnitt Phase 3, die Tabelle der Anzahl ist entschieden: bleibt, 2026-12-12)

**Interfaces:**
- Consumes: `trackFor`, `render`, `CASES` aus `style-ab.mjs`; `writeAbPage` aus `ab-page.mjs`; `setRhythmKnob` mit `fullness`.
- Produces: `node native/tools/fullness-ab.mjs <out folder>` schreibt je Stil `<style>-links-vorher.wav` (50 %) / `<style>-links-nachher.wav` (0 %) und `<style>-rechts-vorher.wav` (50 %) / `<style>-rechts-nachher.wav` (100 %), die Seite und `LIESMICH.txt`.

- [ ] **Step 1: Write the tool** — Stile `funk`, `country`, `rock`, `blues`; Gitarre auf der Akkordspur wie in `shapes-ab.mjs`. Bricht ab, wenn ein Paar bytegleich ist.

- [ ] **Step 2: Run it**

Run: `node native/tools/fullness-ab.mjs .superpowers/fullness-ab`
Expected: acht Paare, keines bytegleich; `LIESMICH.txt` nennt Stil, Tonart, Tempo, Akkorde.

- [ ] **Step 3: Full check**

Run: `native\build.ps1` (ctest 11 von 11), `npm test`, `npm run test:app` (ganze Suite), `node native/tools/sound-compare.mjs`, `node native/tools/ui-check.mjs`.
Expected: alles grün, Klangvergleich ohne Abweichung. Eine Meldung von `ui-check` zur Last der Engine nur mit Gegenmessung auf `develop` als Rechnerlast werten.

- [ ] **Step 4: Write the handover** — Abschnitt „Fülle der Rhythmusgitarre“ wie die vorigen: Anlass, was gebaut ist, Setzungen aus dem Entwurf, Geprüft (mit Zahlen), offen beim Nutzer (Hörurteil, Wortlaut des Erklärtexts, ob ein Einzelton leiser sein muss).

- [ ] **Step 5: Commit**

```bash
git add native/tools/fullness-ab.mjs native/UEBERGABE.md
git commit -m "chore: listening pairs for the fullness; the handover names it and the decisions of 2026-12-12"
```
