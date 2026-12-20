# NAM-Manager neu Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Der NAM-Manager bekommt drei Reiter (Bibliothek mit Karten, Hinzufügen, Einstellungen), Profile bekommen Klang-Tags, Stile wählen damit selbst ein Profil (gewürfelt mit der Variante), jede Karte spielt eine feste Klangprobe live.

**Architecture:** Die Sitzung im Kern hält Tags und Einstellungen je id in `nam.json` (neues Objektformat, das alte Listenformat wird gelesen), würfelt an den Stellen, an denen ein Stil seine Amps setzt oder ein neuer Song beginnt, und baut die Klangprobe als Track mit eigenem Feinwert-Satz. Die Hülle spielt die Probe über den Weg der Vorschau und reicht die Tags von TONE3000 durch. Die Seite baut den Manager nach der Skizze neu.

**Tech Stack:** C++20 (Kern, nlohmann/json), JUCE 8 (Hülle), WebView2-Seite in reinem JavaScript, Playwright gegen die echte App.

**Spec:** `docs/superpowers/specs/2026-12-18-nam-manager-v2-design.md` (Skizze: `.superpowers/nam-manager-skizze/index.html`; davor `2026-12-18-nam-sammlung-design.md`)

## Global Constraints

- Zweig `feat/nam-amps`; nichts pushen; nach develop nur per Squash auf Ansage.
- Kommentare im Kern englisch, in `native/app/ui` und UI-Tests deutsch. Commits englisch, mit `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Tests unsichtbar (kein `BTG_SHOW`, kein `start.cmd`); kein echter Papierkorb, nicht der Dokumente-Ordner des Nutzers (die Fixture setzt `BTG_NAM_DIR`, `BTG_NO_TRASH`, `BTG_NO_BROWSER`).
- Tags genau: Gitarre `clean`, `warm`, `chime`, `crunch`, `drive`, `highgain`, `fuzz`; Bass `basswarm`, `bassgrowl`, `bassdrive` (Anzeige: Clean, Warm, Chime, Crunch, Drive, High Gain, Fuzz, Bass Warm, Bass Growl, Bass Drive). Preset → Tag: clean, cleanjc → clean; warm → warm; chime → chime; crunch → crunch; drive → drive; highgain, metal → highgain; fuzz → fuzz; basswarm, bassgrowl, bassdrive gleich; off → keines.
- Gitarren-Tags für Akkorde und Lead, Bass-Tags für den Bass; eine Schicht, deren Stimme keinen Amp spielt (`playsAmp`), wird übersprungen.
- Würfeln: Kandidaten = spielbare Einträge der Sammlung mit dem Tag, je id einmal, nach id (als Text) geordnet; Platz = FNV-1a 32 Bit über `"<seed>/<layer>"` modulo Anzahl (`seed` = `track.seed`).
- Einstellungen app-weit (bei `nam.json`), nicht im Zustand, nicht im Rückgängig; Standard: Qualität Lite, automatische Wahl an, Probe `mix`.
- Proben: Gitarre `mix` (Standard), `chords`, `riff`, `melody`; Bass `mix`, `finger`, `pick`. Stimmen: Akkorde `chords/sample/guitar`, Lead `lead/sample/guitar`, Bass `bass/sample/finger` (`pick`-Probe: `bass/sample/pick`).
- Texte deutsch und englisch, keine rohen Schlüssel.
- Läuft die App des Nutzers aus `native/build`: ihre Datei umbenennen, nicht beenden.

## Review Focus

1. **Ein Stilwechsel während der Wiedergabe wählt automatisch ein A2-Profil:** der Song spielt weiter, das Modell kommt mit seiner Einblendung, kein Absturz, kein Knacken über dem der bestehenden Wechsel. Test in Task 3 (Engine-Lauf mit Wechsel).
2. **Das einzige Profil eines Tags verliert das Tag, dann neuer Song:** die Schicht fällt auf das Preset zurück, nicht auf ein fehlendes Profil. Test in Task 3.
3. **Die Probe, während ein Song spielt, und nach dem Schließen des Managers:** der Song hält an, die Probe endet beim Schließen, danach spielt „Los“ den Song wie vorher. Test in Task 5.
4. **Ein altes `nam.json` (Liste) neben neuen Schreibvorgängen:** Herkunft und Tags bleiben, das neue Format wird geschrieben, ein beschädigtes bricht `derived()` nicht. Test in Task 1.
5. **Die Standard-Qualität wird umgestellt, während ein Song mit A2-Profil spielt:** der Feinwert `full` folgt sofort für Schichten ohne eigene Wahl, Schichten mit eigener Wahl bleiben. Test in Task 2.

---

### Task 1: Sitzung: Tags und Einstellungen in `nam.json`

**Files:**
- Modify: `native/core/src/session.cpp` (Laden/Schreiben `nam.json`, Aktionen, `namView`), `native/core/src/profiles.{h,cpp}` (Tag-Liste, Abbildung, `namTagsOf`), `native/core/data/sound.json` (`amps.tags`, `amps.presetTags`), `native/core/src/sound_data.{h,cpp}`, `native/core/include/btg/session.h`
- Test: `native/core/tests/test_logic.cpp` (Block `nam`)
- Modify: `native/PROTOKOLL.md`

**Interfaces:**
- Produces:
  - `nam.json` = `{ "profiles": [{ id, origin?, tags? }], "settings": { "quality": "lite"|"full", "auto": bool, "probe": text } }`; gelesen wird auch die alte Liste (nur `id`, `origin`).
  - Aktion `setNamTags { id, tags: [Tag…] }` (nur bekannte Tags, ohne Doppel; id ein Eintrag der Sammlung oder schon in `nam.json`); `setNamSettings { quality?, auto?, probe? }` (`probe` eine der Proben-ids).
  - `addNam` bekommt wahlfrei `tags` (Vorschlag): nur übernommen, wenn die id noch keine Tags hat.
  - `derived().nam[i].tags` (Liste, leer wenn keine); `derived().namSettings` = die Einstellungen mit Standardwerten.
  - `static std::string btg::Session::namTagsOf(const std::string& namesJson, const std::string& title);` → JSON-Liste der Tags aus Namen (TONE3000 `tags[].name`) und Titel/Dateiname nach der Regel des Entwurfs (Abschnitt Klang-Tags).

- [ ] **Step 1: Tests schreiben:** `setNamTags` mit `["clean","crunch","clean","foo"]` → gespeichert `["clean","crunch"]`; `derived().nam[…].tags`; Tags bleiben nach `setNamLibrary` mit neuem Pfad derselben id; `addNam {id, tags:["drive"]}` auf eine id mit Tags lässt sie; ohne Tags übernimmt; `setNamSettings {quality:"full"}` → `derived().namSettings.quality == "full"`, `auto` bleibt `true`; ungültig: `quality:"max"`, `probe:"x"`; altes Listen-`nam.json` mit Herkunft → nach `setNamTags` steht das Objektformat mit Herkunft und Tags in der Datei; beschädigtes (`{"profiles":5}`) → `derived()` antwortet; Regel: „bass“ zusammen mit warm, growl oder drive ergibt den Bass-Tag dieses Klangs, „bass“ allein keinen; Erwartungen: `namTagsOf('["clean"]',"")=["clean"]`, `namTagsOf('["high_gain","metal"]',"")=["highgain"]`, `namTagsOf('["overdrive"]',"")=["drive"]`, `namTagsOf('[]',"Fender Super Reverb - Edge of Breakup")=["clean","crunch"]`, `namTagsOf('["bass","drive"]',"")=["bassdrive"]`, `namTagsOf('["bass"]',"Ampeg SVT warm")=["basswarm"]`, `namTagsOf('[]',"Mesa High Gain")=["highgain"]`, `namTagsOf('[]',"xyz")=[]`, `namTagsOf('["bass"]',"")=[]`.
- [ ] **Step 2: Rot.** `btg_logic_tests` bauen (Visual-Studio-cmake wie in `native/build.ps1`) und `native/build/core/Release/btg_logic_tests.exe native/core/tests/golden/logic`. Expected: Build-Fehler oder `nam: N of M checks wrong`.
- [ ] **Step 3: Umsetzen** wie unter Interfaces; `amps.tags` (Reihenfolge der Anzeige, mit `bass: true` für die Bass-Tags) und `amps.presetTags` in `sound.json`.
- [ ] **Step 4: Grün.** Gleicher Befehl. Expected: `nam: 0 of M checks wrong`, sonst nichts anders (Golden-Werte: nur `derived` dürfen sich ändern; mit `--accept` erst nach `git diff`).
- [ ] **Step 5: PROTOKOLL.md, Commit** `feat(session): sound tags and app-wide NAM settings in nam.json`.

### Task 2: Sitzung: Qualität mit drei Ständen

**Files:** `native/core/src/session.cpp` (`setAmpQuality`, `tuningOf`), `native/core/src/profiles.cpp` (`validAmps`, `ampTuning` bekommt die Standard-Qualität), Test `test_logic.cpp`, `PROTOKOLL.md`

**Interfaces:**
- Consumes: `derived().namSettings.quality` (Task 1).
- Produces: `setAmpQuality { layer, full: true | false | null }` (`null`: wieder Standard); `amps[layer].full` true/false/fehlt; `Json ampTuning(const Json& amps, bool fullByDefault)`; `full: 1` im Feinwert, wenn `amps[layer].full == true` oder (fehlt und Standard Full).

- [ ] **Step 1: Tests:** Standard Lite, Schicht ohne `full` → kein `full` im Tuning; `setNamSettings {quality:"full"}` → Tuning `full: 1` und `sound` gemeldet; Schicht mit `full:false` bleibt ohne; `setAmpQuality {full:null}` nimmt das Feld weg; ein gespeichertes Profil mit `full:false` ist gültig.
- [ ] **Step 2: Rot**, **Step 3: Umsetzen**, **Step 4: Grün** (Befehle wie Task 1). **Step 5: Commit** `feat(session): A2 quality per layer with a default from the settings`.

### Task 3: Sitzung: automatische Wahl

**Files:** `native/core/src/session.cpp` (Helfer `pickAmps`; Aufrufe nach `applyStyle` in `setStyle`, `surprise`, `loadProfile` (Werksprofil), in `start`, nach `setVariant`, in `setNamLibrary` beim ersten nicht leeren Lesen; `setAmp`/`setAmpNam`/`addNam` mit Schicht löschen `auto`), `native/core/src/profiles.cpp` (`validAmps`: `auto` bool), Tests `test_logic.cpp`, `test_engine.cpp`

**Interfaces:**
- Consumes: Tags, Einstellungen (Task 1), `x.library`.
- Produces: `void pickAmps(Json& s, const Json& library, const Json& nams, bool onlyAuto, bool onlyEmpty)` (in `session.cpp`): je Schicht (Global Constraints) das Tag des Style-Presets; gibt es Kandidaten: `amps[layer].nam`, `namName`, `auto: true`; sonst bleibt das Preset (und `nam` fällt weg, wo `auto` war). Mit `auto` aus der Einstellung wird nichts gewählt.

- [ ] **Step 1: Tests (Logik):** Sammlung mit drei Profilen (Tags `clean`; `clean`; `basswarm`), Stil Reggae (Akkorde clean, Lead clean, Bass basswarm) → Akkorde/Lead eines der zwei Clean-Profile, Bass das Bass-Profil, alle `auto: true`; dieselbe Variante zweimal (`enterVariant`) → dieselbe Wahl; 40 Varianten → beide Clean-Profile kommen vor; von Hand `setAmp` auf Akkorde, dann `newVariant` → Akkorde bleiben, Lead würfelt; Stil Funk mit Bass `off` → Bass ohne Profil; Orgel auf Akkorden → übersprungen; Einstellung `auto:false` → Presets wie bisher; einziges Bass-Profil verliert sein Tag, dann `newVariant` → Bass spielt das Preset (`nam` weg); `start` mit leerer Sammlung, dann `setNamLibrary` → würfelt; zweites `setNamLibrary` mit geänderten Tags → keine neue Wahl; eigenes Profil laden → dessen Amps, kein Würfeln; Werksprofil → würfelt.
- [ ] **Step 2: Test (Engine, Review Focus 1):** im NAM-Block: Spiel mit Preset, dann Tuning auf ein A2-Profil (wie es ein Stilwechsel mit automatischer Wahl gibt) → kein Sprung über dem der vorhandenen Wechseltests (`atSwitch <= elsewhere * 1.05`). Läuft er schon grün, ist er die Absicherung, nicht der Beweis; das so im Ledger vermerken.
- [ ] **Step 3: Rot**, **Step 4: Umsetzen**, **Step 5: Grün**, **Step 6: PROTOKOLL.md, Commit** `feat(session): styles choose a NAM profile by its sound tag, rolled with the variant`.

### Task 4: Kern: die Klangprobe als Track

**Files:** `native/core/data/sound.json` (`amps.probes`: je id `{ kind: "guitar"|"bass", … }` die Vorlage), `native/core/src/session.cpp` (`Session::probe`), `native/core/include/btg/session.h`, Test `test_logic.cpp`

**Interfaces:**
- Produces: `struct Probe { std::string track, tuning; };` und `Probe btg::Session::probe(const std::string& requestJson) const;` mit `{ id, probe? }` (`probe` fehlt: die der Einstellung; passt sie nicht zur Art des Profils, die `mix` seiner Art). Art: nur Bass-Tags → bass, sonst guitar. `track`: ein Track wie `previewTrack` ihn gibt (gültig für `Engine::setTrack`), feste Tonart, Akkorde, Tempo, Stimmen (Global Constraints), nur die Schichten der Probe; `mix`: zwei Teile Akkorde leise/kräftig und eine Lead-Linie (Gitarre) bzw. Basslinie leise/kräftig. `tuning`: das der Sitzung, darin `amp/chords`, `amp/lead` bzw. `amp/bass` = `{ preset: -1, nam: id, gain 0, tone 0, mix 1, full? }` (Qualität der Einstellung). Leer bei unbekannter id oder nicht spielbarem Eintrag.

- [ ] **Step 1: Tests:** `probe({id})` für ein Gitarren-Profil → Track mit Schichten Akkorde und Lead, Stimmen `sample/guitar`, Tuning mit dem Profil auf beiden; zweimal gleich; Bass-Profil → nur Bass, Stimme `sample/finger`; `probe:"pick"` → `sample/pick`; `probe:"riff"` für ein Bass-Profil → dessen `mix`; nicht spielbar → leer; die Spur des Tracks baut (`btg::buildSong` ohne Ausnahme, Länge 4 bis 16 Takte).
- [ ] **Step 2: Rot**, **Step 3: Umsetzen**, **Step 4: Grün**, **Step 5: Commit** `feat(session): the sound sample of a NAM profile as a track with its own fine values`.

### Task 5: Hülle: Probe abspielen, Tags von TONE3000

**Files:** `native/app/PluginProcessor.{h,cpp}` (`probe(request, seq)` wie `preview`, mit dem Tuning der Probe und den Modellen dafür), `native/app/PluginEditor.cpp` (Nachrichten `namProbe` in der Schlange, Ende über das vorhandene `stop`/`endPreview`), `native/app/Tone3000.cpp` (`tags` des Tones ins Ergebnis), `native/app/ui/amp-panel.js` und `nam-manager.js` (Tags-Vorschlag beim Hinzufügen: `namTagsOf` über eine Nachricht oder im `namAdd` der Hülle), Test `native/tests/ui/nam-manager.spec.js`, `native/tools/t3k-mock.mjs` (Ton mit `tags: [{id:1,name:"clean"},{id:2,name:"crunch"}]`)

**Interfaces:**
- Consumes: `Session::probe` (Task 4), `Session::namTagsOf` (Task 1).
- Produces: Nachricht `namProbe { id, probe?, seq }` → spielt; Ereignis wie bei der Vorschau (die Seite sieht `engine.playing`); die Hülle ruft bei `namAdd` `namTagsOf(tags, name)` und schickt sie als `tags` mit `addNam`.

- [ ] **Step 1: Tests:** TONE3000-Mock mit Tags → das Profil hat `["clean","crunch"]`; Datei „Mesa High Gain.nam“ hinzugefügt → `["highgain"]`; `namProbe` → `engine.playing` wahr und die Spitzen von Akkorden > 0 (wie `audition.spec.js` misst); spielt ein Song (`#play-go`), hält ihn die Probe an; Schließen des Managers → `engine.playing` falsch; danach `#play-go` spielt den Song.
- [ ] **Step 2: Rot** (`npx playwright test -c native/tests/ui nam-manager.spec.js --reporter=list`), **Step 3: Umsetzen**, **Step 4: Grün**, **Step 5: Commit** `feat(app): play a NAM profile's sound sample; tags from TONE3000 and from the name`.

### Task 6: Seite: der Manager neu

**Files:** `native/app/ui/nam-manager.js` (neu aufgebaut), `native/app/ui/app.css`, `native/app/ui/i18n/de.js`, `en.js`, `native/app/ui/amp-panel.js` (Marke „automatisch“, Qualität: Schalter zeigt den wirksamen Stand, Wechsel setzt ihn eigens), Tests `native/tests/ui/nam-manager.spec.js` (neu geschrieben), `amps.spec.js`

**Interfaces:**
- Consumes: alles oben; `namAsk`, `namLibrary`, `findOnTone3000`.
- Produces: Reiter `#nam-tab-lib`, `#nam-tab-add`, `#nam-tab-set` (role tab), Karten `.nam-card[data-path]` mit `.nam-card-menu`, `.nam-tags`, `.nam-tag-add`, `.nam-play`; Filter `.nam-filter[data-group]`; Suche `.nam-search`; Probe `#nam-probe`; Hinzufügen: `#nam-target`, `.nam-drop`, `.nam-t3k`, `.nam-recent`; Einstellungen: `.nam-folder-path`, `#nam-quality`, `#nam-auto`, `.nam-auto-example`.

- [ ] **Step 1: Tests** (die Abläufe der bisherigen Manager-Tests in der neuen Form, dazu): Reiter wechseln per Klick und Pfeiltasten; Karte zeigt Bild bei Herkunft mit `image` (sonst Symbol), T3K, A2, Ersteller, Lizenz; „…“ → Umbenennen, Verschieben ▸, Auf TONE3000 ansehen (nur mit Herkunft; unter `BTG_NO_BROWSER` als `external`), Löschen mit Rückfrage; „+ Tag“ setzt und nimmt Tags (Sitzung); Filter „Bass“ zeigt nur Bass; Suche „mesa“ und „high gain“ findet; Karte auf Filter „Clean“ ziehen verschiebt; Hinzufügen: Ziel-Gruppe „+ Neue Gruppe …“ legt an und wählt, Ablage zweier Dateien, „Zuletzt hinzugefügt“; Einstellungen: Pfad, Qualität Full → `derived().namSettings.quality`, Schalter automatisch, Beispielzeile nennt den Stil; Probe wählen bleibt nach Neustart; Amp-Fenster zeigt „automatisch“ nach Stilwahl; englisch ohne rohe Schlüssel; Escape schließt, Fokus zurück.
- [ ] **Step 2: Rot**, **Step 3: Umsetzen** nach der Skizze, **Step 4: Grün**, dazu `layout.spec.js`, `ui.spec.js`, `hints.spec.js`. **Step 5: Commit** `feat(ui): the NAM manager anew: library cards, add, settings, tags, sound sample`.

### Task 7: Abschluss

- [ ] **Step 1:** `pwsh -NoProfile -File native/build.ps1` (Expected `100% tests passed`), `npm test` (`fail 0`), `npm run test:app` (alle; Startfehler ohne Seite einzeln nachprüfen), `node native/tools/ui-check.mjs` (keine Probleme).
- [ ] **Step 2:** Bild des neuen Managers mit Beispielsammlung (unsichtbar) für den Nutzer; Übergabe (`native/UEBERGABE.md`) und Entwurf (Stand: gebaut) nachziehen; Commit `docs: the new NAM manager in the handover and the design`.
