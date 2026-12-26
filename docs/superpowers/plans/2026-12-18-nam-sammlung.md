# NAM-Sammlung Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** NAM-Profile liegen in einem Ordner, den der Nutzer wählt (Unterordner = Gruppen); ein Manager in der Kopfleiste zeigt, benennt um, verschiebt, löscht, legt Gruppen an, fügt hinzu und sucht bei TONE3000; die Amp-Wähler zeigen die Profile nach Gruppen.

**Architecture:** Die Hülle besitzt den Ordner (`NamLibrary`, JUCE `File`): sie liest ihn, schreibt, benennt um, verschiebt, legt in den Papierkorb und zieht die alten Profile beim ersten Start um. Nach jeder Lesung gibt sie der Sitzung die Einträge (Aktion `setNamLibrary`); die Sitzung behält die Wahl je Schicht, die Herkunft je id (`nam.json`) und rechnet `derived().nam` und `ampMissing`. Der Klang holt die Texte über die Pfade der letzten Lesung; der Player vergisst Modelle, die nicht mehr da sind.

**Tech Stack:** C++20 (Kern, nlohmann/json), JUCE 8 (Hülle, `juce::File`, `FileChooser`, `PropertiesFile`), WebView2-Seite in reinem JavaScript, Playwright gegen die echte App.

**Spec:** `docs/superpowers/specs/2026-12-18-nam-sammlung-design.md` (dazu für TONE3000 und NAM: `docs/superpowers/specs/2026-12-18-pegel-und-nam-design.md`)

## Global Constraints

- Zweig `feat/nam-amps`; nichts pushen; nach develop nur per Squash auf Ansage des Nutzers.
- Kommentare im Kern und in den Werkzeugen englisch, in `native/app/ui` und den UI-Tests deutsch. Commit-Texte englisch, mit `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Tests lassen die App nie auf dem Bildschirm des Nutzers erscheinen (`BTG_SHOW` nie setzen, `start.cmd` nie starten); sie füllen nicht den echten Papierkorb und nicht seinen Dokumente-Ordner.
- Startordner: `Dokumente\Backingtrack Generator\NAM-Profile`. Name = Dateiname ohne `.nam`. Gruppe = Unterordner, tiefere als „A / B“. id = `namModelId` des Inhalts.
- Löschen: eine Rückfrage, dann Papierkorb. Ordnerwechsel verschiebt nichts. Gleicher Inhalt oder gleiche Tone-id wird gewählt, nicht noch einmal geschrieben oder geladen.
- Gelöschtes gewähltes Profil: die Wahl bleibt, „fehlt“, das Preset spielt sofort (auch während der Wiedergabe). Angezeigt wird der Name aus der Sammlung, `namName` nur, wenn das Profil fehlt.
- Pflichten von TONE3000 bleiben: Ersteller, Lizenz, T3K-Zeichen sichtbar, auch nach Umbenennen und Verschieben.
- Texte deutsch und englisch (`native/app/ui/i18n/de.js`, `en.js`), keine rohen Schlüssel in der Oberfläche.
- Wenn die App des Nutzers aus `native/build` läuft: ihre Datei umbenennen statt sie zu beenden (`Backingtrack Generator.exe` → `… .running-old.exe`), dann bauen.

## Review Focus

1. **Eine Datei, die ein anderes Programm offen hält** (umbenennen, verschieben, löschen): erwartet eine Meldung im Manager, nichts halb erledigt. Test in Task 3 (`locked`).
2. **Der gewählte Ordner fehlt beim Start** (Laufwerk ab, gelöscht): erwartet eine leere Sammlung mit Hinweis, kein Absturz, gewählte Profile „fehlt“; der Startordner wird nur angelegt, wenn er der gewählte ist. Test in Task 3 (`missing folder`) und Task 6.
3. **Im Explorer geänderte Datei unter gleichem Pfad** (neuer Inhalt, gleiche Größe): erwartet die neue id nach dem nächsten Öffnen (der Zwischenspeicher prüft Größe und Änderungszeit). Test in Task 3 (`cache`).
4. **Namen außerhalb von ASCII und mit verbotenen Zeichen** („Ümlaut: A/B?“): erwartet einen gültigen Dateinamen, die Anzeige so nah wie möglich am Gewünschten. Test in Task 3 (`names`).
5. **Gelöschtes Profil, während der Song es spielt:** erwartet das Preset ab dem nächsten Block, keine alte Kopie des Modells im Player. Test in Task 1 (`keepNamModels`) und Task 4.

---

### Task 1: Kern: Modelle vergessen, id und Architektur öffentlich

**Files:**
- Modify: `native/core/include/btg/engine.h`, `native/core/src/engine.cpp`
- Test: `native/core/tests/test_engine.cpp` (Block NAM)

**Interfaces:**
- Produces: `static uint64_t btg::Engine::namModelId(const std::string& text);` (wie `detail::namModelId`), `static std::string btg::Engine::namArchitecture(const std::string& text);` (Architektur eines spielbaren Modells, sonst leer; wie `detail::namPlayable`), `void btg::Engine::keepNamModels(const std::vector<uint64_t>& ids);` (vergisst jedes gegebene Modell, dessen id nicht in `ids` steht; baut die Einstellungen neu, wenn eines wegfiel).

- [ ] **Step 1: Test schreiben.** Im NAM-Block: Bass auf `both` (Preset bassdrive + A2) spielen, 2 s rendern, `keepNamModels({})`, 2 s rendern; die zweite Hälfte unterscheidet sich von einem Lauf, der beim Modell blieb, um mehr als 1 dB (`apart` wie im Test „nam heard after a change while playing“) und gleicht ab 0,5 s einem Lauf, der von Anfang an nur das Preset hatte, bis auf weniger als 1 dB je 0,1 s. Dazu: `namModelId(a2) == detail::namModelId(a2)`, `namArchitecture(a2) == "SlimmableContainer"`, `namArchitecture("{").empty()`.
- [ ] **Step 2: Bauen, Test schlägt fehl.** `cmake --build native/build --config Release --target btg_engine_tests` (cmake aus Visual Studio, siehe `native/build.ps1`). Expected: Linkfehler `keepNamModels` nicht gefunden.
- [ ] **Step 3: Umsetzen.** `keepNamModels` löscht aus `Impl::namTexts` (und `namLevels`) die anderen ids und ruft `publish(nullptr, buildSetup(...))` wie `setNamModel`; `namRuns` bleiben bis `prepare` (siehe dortiger `shortcut:`).
- [ ] **Step 4: Test grün.** `native/build/core/Release/btg_engine_tests.exe native/core/tests/track-funk.json`. Expected: `all checks passed`.
- [ ] **Step 5: Commit** `feat(engine): forget NAM models no longer in the collection; id and architecture for the shell`.

### Task 2: Sitzung: Sammlung statt gespeicherter Texte

**Files:**
- Modify: `native/core/src/session.cpp` (Aktionen `addNam`, `setAmpNam`, `removeNam`; `Memory::nams`; `ampMissing`; `derived()`; `Session::namText`), `native/core/include/btg/session.h`
- Modify: `native/PROTOKOLL.md` (Abschnitt 3: Aktionen; Abschnitt 4: `derived().nam`, `ampMissing`)
- Test: `native/core/tests/test_logic.cpp` (Block `nam`), `native/core/tests/golden/logic/session.json` (nur `derived` neu annehmen)

**Interfaces:**
- Consumes: nichts aus Task 1.
- Produces:
  - Aktion `setNamLibrary { entries: [{ path, id, name, group, arch, playable }] }` (von der Hülle; `path` relativ zum Ordner mit `/`, `group` `""` für ohne Gruppe; höchstens 5000 Einträge; ids aus Ziffern, höchstens 15). Hält die Einträge im Speicher (nicht gespeichert). `c.sound = true`, wenn sich die Menge der spielbaren ids ändert.
  - Aktion `addNam { id, layer?, origin? }` (ersetzt die alte mit `text`): gültig, wenn `id` ein spielbarer Eintrag ist; `origin` (Regeln wie heute: Texte ≤ 500, Zahlen, höchstens 12 Felder) wird zur id in `nam.json` geschrieben, nur wenn die id noch keine Herkunft hat; mit `layer` (und `playsAmp`) wird gewählt wie `setAmpNam`.
  - `setAmpNam` wie heute (jede Schicht), gültig nur für spielbare ids der Sammlung.
  - `removeNam` entfällt, ebenso `Session::namText` und das Schreiben von `nam-<id>.nam`.
  - `nam.json`: Liste `[{ id, origin }]`; ältere Einträge mit `name`, `kind`, `arch` werden gelesen, nur `id` und `origin` zählen.
  - `std::string Session::namWithTone(const std::string& toneId) const;` → id eines spielbaren Eintrags, dessen Herkunft `source == "tone3000"` und `toneId` trägt, sonst `""`.
  - `derived().nam`: die Einträge in der Reihenfolge der Hülle, je `{ path, id, name, group, arch, playable, origin? }`. `derived().ampMissing[layer]`: `{ id, name }` (name = `namName`), wenn die gewählte id unter den spielbaren fehlt.

- [ ] **Step 1: Tests umschreiben** (Block `nam`, alte Prüfungen zu Text und `removeNam` raus): `setNamLibrary` mit zwei Einträgen (einer `playable: false`) → `derived().nam.size() == 2`; `addNam {id: unspielbar}` ändert nichts; `addNam {id, layer: "bass", origin}` wählt und schreibt `nam.json` mit `[{id, origin}]`; ein zweites `addNam` mit anderer Herkunft lässt die erste stehen; `namWithTone("124356") == id`; `setNamLibrary` ohne die id → `ampMissing.bass == {id, name: namName}`, `amps.bass.nam` bleibt, `sound` wahr; wieder mit der id → `ampMissing.bass` null; ein altes `nam.json` mit `name`/`kind` liefert die Herkunft; ungültig: `entries` kein Array, eine id mit Buchstaben, 5001 Einträge.
- [ ] **Step 2: Bauen, Tests rot.** `cmake --build native/build --config Release --target btg_logic_tests`, dann `native/build/core/Release/btg_logic_tests.exe native/core/tests/golden/logic`. Expected: `nam: N of M checks wrong` mit N > 0.
- [ ] **Step 3: Umsetzen** wie unter Interfaces. `Memory` bekommt `library` (die Einträge) neben `nams` (Herkunft).
- [ ] **Step 4: Grün.** Gleicher Befehl. Expected: `nam: 0 of M checks wrong`; Golden `session.json` nur `derived` geändert: mit `--accept` annehmen, vorher mit `git diff` prüfen, dass nur `derived` sich änderte.
- [ ] **Step 5: PROTOKOLL.md** nachziehen (die drei Aktionen, `derived().nam`, `ampMissing`).
- [ ] **Step 6: Commit** `feat(session): NAM profiles come from the shell's collection; nam.json keeps their origin`.

### Task 3: Hülle: `NamLibrary` (Ordner lesen und ändern, Umzug)

**Files:**
- Create: `native/app/NamLibrary.h`, `native/app/NamLibrary.cpp`, `native/app/NamLibraryTests.cpp`
- Modify: `native/app/CMakeLists.txt` (Konsolenprogramm `btg_namlib_tests` wie `btg_storage_tests`, linkt `btg_core` und `juce::juce_core`; `add_test(NAME namlib …)`; `NamLibrary.cpp` in die App)

**Interfaces:**
- Consumes: `btg::Engine::namModelId`, `btg::Engine::namArchitecture` (Task 1).
- Produces:
```cpp
struct NamEntry { juce::String path, name, group, arch; uint64_t id = 0; bool playable = false; juce::File file; };
class NamLibrary {
public:
    explicit NamLibrary (juce::File folder, bool useTrash = true);
    juce::File folder() const;
    void setFolder (juce::File);                        // nichts wird verschoben
    juce::Result scan();                                 // liest den Ordner (fehlt er: leere Liste, Result::fail mit "missing")
    const std::vector<NamEntry>& entries() const;        // Reihenfolge: ohne Gruppe zuerst, dann Gruppen nach Namen, darin nach Namen (natürliche Ordnung, ohne Groß/klein)
    juce::StringArray groups() const;                    // auch leere, als "A" oder "A / B"
    std::optional<std::string> text (uint64_t id) const; // aus der letzten Lesung (erste Datei der id)
    // jede Änderung liest danach neu; `path` relativ zum Ordner mit "/"
    juce::Result add (const std::string& text, const juce::String& name, const juce::String& group, uint64_t& id, bool& existed);
    juce::Result rename (const juce::String& path, const juce::String& name);
    juce::Result move (const juce::String& path, const juce::String& group);
    juce::Result remove (const juce::String& path);      // Papierkorb (useTrash) oder löschen
    juce::Result addGroup (const juce::String& name);    // ein Unterordner oben
    static juce::String fileName (const juce::String& name); // verbotene Zeichen <>:"/\|?* und Steuerzeichen → "_", Punkte und Leerzeichen am Ende weg, höchstens 120 Zeichen, leer → "NAM"
    // die alten Profile (nam-<id>.nam im Speicherordner, Namen aus nam.json) in den Ordner; eine alte Datei wird erst gelöscht, wenn die Kopie gelesen
    // dieselbe id hat; gibt die ids zurück, die nicht umgezogen sind (sie bleiben und werden beim nächsten Start wieder versucht)
    std::vector<uint64_t> migrate (const juce::File& storageFolder, const std::string& namJson);
    void alsoRead (const juce::File& storageFolder, const std::string& namJson); // nicht umgezogene alte Profile mitlesen (ohne Gruppe, Name aus nam.json)
};
```
Gleicher Name am Ziel: „Name (2)“, „Name (3)“ … Zwischenspeicher je Pfad: Größe + Änderungszeit → id, Architektur.

- [ ] **Step 1: Tests schreiben** (`NamLibraryTests.cpp`, frische Ordner im Temp-Verzeichnis, danach weg; Modelle aus `BTG_NAM_EXAMPLES` wie in den Kern-Tests): `scan` mit `a.nam`, `Bass/b.nam`, `Bass/Fender/c.nam`, leerem `Clean/`, `kaputt.nam` (`{`) → Einträge in der Reihenfolge `a`, `kaputt` (playable false), `b` (Gruppe `Bass`), `c` (Gruppe `Bass / Fender`); `groups() == {"Bass", "Bass / Fender", "Clean"}`; **names**: `fileName("Ümlaut: A/B?") == "Ümlaut_ A_B_"`, `add` mit diesem Namen legt `Ümlaut_ A_B_.nam` an; **conflict**: zweimal `add` verschiedener Texte mit gleichem Namen → `x.nam`, `x (2).nam`; **existing**: `add` desselben Textes → `existed`, keine neue Datei; `rename`, `move` (auch nach oben mit `""`), `remove` (useTrash false) → Datei weg, `entries` ohne sie; `addGroup("Neu")` → leere Gruppe in `groups()`; **cache**: Datei mit gleichem Pfad und gleicher Größe neu schreiben, Änderungszeit +2 s → neue id; **missing folder**: `scan` auf nicht vorhandenem Ordner → `failed`, keine Einträge, Ordner nicht angelegt; **locked** (nur Windows, wie in `StorageTests.cpp` mit `CreateFileW` ohne Teilen): `rename`/`move`/`remove` einer gehaltenen Datei → `failed`, die Datei unverändert; **migrate**: zwei alte Dateien + `nam.json` → beide im Ordner mit ihren Namen, alte weg; dasselbe mit einem Zielordner, der eine Datei ist (nicht beschreibbar) → beide ids zurück, alte Dateien noch da, `alsoRead` listet sie spielbar.
- [ ] **Step 2: Bauen, rot.** `cmake --build native/build --config Release --target btg_namlib_tests`. Expected: Linkfehler (NamLibrary fehlt).
- [ ] **Step 3: Umsetzen** (`juce::File::moveFileTo`, `copyFileTo`, `moveToTrash`, `createDirectory`, `findChildFiles`, Lesen wie `FileStorage::read` mit Grenze 20 MB).
- [ ] **Step 4: Grün.** `native/build/app/btg_namlib_tests_artefacts/Release/btg_namlib_tests.exe`. Expected: Ende ohne Fehlermeldung, Rückgabe 0.
- [ ] **Step 5: Commit** `feat(app): NamLibrary, the NAM collection in a folder (scan, add, rename, move, trash, groups, move-in of the old profiles)`.

### Task 4: Hülle verdrahten: Nachrichten, Ordner, Klang, TONE3000

**Files:**
- Modify: `native/app/PluginEditor.cpp` (Nachrichten, Ereignis `namLibrary`, Ordnerdialog), `native/app/PluginProcessor.{h,cpp}` (eine `NamLibrary`, Umzug beim Start, `namsOf`), `native/app/WaveRenderer.cpp` (`giveNams` ruft erst `keepNamModels`), `native/app/Tone3000.{h,cpp}` (vorhandene Tone-id), `native/tests/ui/fixture.js` (Umgebung)
- Modify: `native/PROTOKOLL.md` Abschnitt 7 (Nachrichten der Seite an die Hülle)

**Interfaces:**
- Consumes: `NamLibrary` (Task 3), `setNamLibrary`/`addNam`/`namWithTone` (Task 2), `keepNamModels` (Task 1).
- Produces (Seite ↔ Hülle):
  - Seite → Hülle: `namList`; `namAdd { text, name, group, layer?, origin? }`; `namRename { path, name }`; `namMove { path, group }`; `namDelete { path }`; `namGroupAdd { name }`; `namFolderChoose` (Dialog, Ordnerwahl); `namFolderSet { path }` (ohne Dialog, für die Tests); `namFolderReveal`; `tone3000 { layer?, group? }`.
  - Hülle → Seite: Ereignis `namLibrary { folder, groups, missing, error?, added? }` (`error`: `"locked"`, `"denied"`, `"missing"`, `"exists"`; `added`: `{ id, existed, name }`). Die Einträge selbst kommen über `derived().nam`.
  - Ordner: Einstellung `namFolder` in der Einstellungsdatei der Hülle; `BTG_NAM_DIR` ersetzt sie (Tests); ohne beides der Startordner, angelegt beim ersten Lesen. `BTG_NO_TRASH=1`: löschen statt Papierkorb (Tests).
  - Nach jeder Lesung schickt die Hülle `setNamLibrary` als Aktion in die Schlange der Seite (über `handle` mit `{ type: "action", json }`, ohne `seq`), nach einem Hinzufügen dahinter `addNam`.
  - `namsOf` nimmt die Texte aus `NamLibrary::text`; `giveNams` ruft `keepNamModels(ids)` vor `setNamModel`.
  - `Tone3000`: neuer Parameter `std::function<juce::String (const juce::String& toneId)> known` im Konstruktor; liefert er eine id, lädt der Ablauf nichts herunter und meldet `{ ok, layer, group, existing: id }`; sonst wie heute mit `text`, `name`, `origin` und dazu `group`.

- [ ] **Step 1: UI-Test schreiben** (`native/tests/ui/amps.spec.js`): `fixture.js` setzt für jeden Start `BTG_NAM_DIR: join(folder, 'nam')` und `BTG_NO_TRASH: '1'`. Test „NAM: geladene Datei liegt in der Sammlung; gelöscht spielt das Preset“: Datei laden (Akkorde) → `<folder>/nam/A2.nam` existiert, `derived.nam[0].path == "A2.nam"`; die Datei von außen löschen, Amp-Fenster neu öffnen → `ampMissing.chords.id` gesetzt, `amps.chords.nam` bleibt. Test „TONE3000: ein Ton, der schon da ist, wird nicht noch einmal geladen“: Mock zählt `model_url`-Abrufe; zweimal derselbe Ton → 1 Abruf, eine Datei.
- [ ] **Step 2: Rot.** App bauen (`pwsh -NoProfile -File native/build.ps1 -NoTests`), `npx playwright test -c native/tests/ui amps.spec.js --reporter=list`. Expected: die zwei neuen Tests scheitern (Datei nicht im Ordner; 2 Abrufe).
- [ ] **Step 3: Umsetzen** wie unter Interfaces; Umzug in `BackingtrackProcessor` beim Bau, bevor die Sitzung das erste Mal antwortet; Dateiarbeit auf dem Nachrichten-Thread (kleine Dateien), Lesen danach.
- [ ] **Step 4: Grün.** Gleicher Befehl. Expected: alle Tests der Datei bestehen. Dazu das Mock (`native/tools/t3k-mock.mjs`) um den Zähler erweitern.
- [ ] **Step 5: Commit** `feat(app): the shell keeps the NAM collection (folder setting, messages, sound from its files, known tones not fetched again)`.

### Task 5: Amp-Fenster: Gruppen, Verwalten, Hinzufügen über die Hülle

**Files:**
- Modify: `native/app/ui/amp-panel.js`, `native/app/ui/i18n/de.js`, `native/app/ui/i18n/en.js`, `native/app/ui/app.css`
- Test: `native/tests/ui/amps.spec.js`

**Interfaces:**
- Consumes: `namAdd`, `namList`, `tone3000 { layer }`, Ereignis `namLibrary`, `derived().nam`, `ampMissing` (Task 2, 4).
- Produces: `#amp-<layer>-manage` („Verwalten …“, öffnet den Manager über `openNamManager()` aus Task 6; bis dahin ein Ereignis `nam-manage` auf `document`).

- [ ] **Step 1: Tests anpassen und schreiben:** der Wähler hat je Gruppe ein `optgroup` mit dem Namen der Gruppe („Ohne Gruppe“ zuerst; Profile mit `playable: false` fehlen); Name im Wähler und an der Anzeige ist der aus der Sammlung, nach Umbenennen von außen und neuem Öffnen der neue; „NAM-Datei laden …“ derselben Datei ein zweites Mal → Hinweis „schon in der Sammlung als A2“, keine zweite Datei; zwei Dateien mit gleichem Inhalt ergeben eine Wahl; eine leere Gruppe erscheint nicht; der Knopf „Entfernen“ ist weg, „Verwalten …“ da (deutsch und englisch, keine rohen Schlüssel).
- [ ] **Step 2: Rot.** `npx playwright test -c native/tests/ui amps.spec.js --reporter=list`. Expected: die neuen Prüfungen scheitern.
- [ ] **Step 3: Umsetzen.** Öffnen des Fensters schickt `namList`; Laden und TONE3000-Ergebnis schicken `namAdd` mit `layer` (und `origin`); `existing` aus TONE3000 → `setAmpNam`.
- [ ] **Step 4: Grün.** Gleicher Befehl. Expected: alle bestehen.
- [ ] **Step 5: Commit** `feat(amps): the amp window lists the collection by group and adds through the shell`.

### Task 6: Der Manager

**Files:**
- Create: `native/app/ui/nam-manager.js`, `native/tests/ui/nam-manager.spec.js`
- Modify: `native/app/ui/index.html` (Knopf `#nam-manager-btn` in `header.top`, `<dialog id="nam-manager">`), `native/app/ui/app.js` (Einbinden), `native/app/ui/i18n/de.js`, `en.js`, `native/app/ui/app.css`

**Interfaces:**
- Consumes: alle Nachrichten und das Ereignis aus Task 4, `derived().nam`, das Ablaufbild von TONE3000 aus `amp-panel.js` (Partnerschaftsseite beim ersten Mal: die Funktion dort teilen, nicht doppeln).
- Produces: `export function initNamManager()` → `render`; `export function openNamManager()`.

- [ ] **Step 1: Tests schreiben** (`nam-manager.spec.js`, Ordner aus `BTG_NAM_DIR` mit vorbereiteten Dateien in `beforeEach`): Knopf „NAM-Profile“ in der Kopfleiste öffnet den Dialog mit dem Pfad; Gruppen „Ohne Gruppe“, „Bass“, „Bass / Fender“, leere „Clean“; ein kaputtes Profil mit „kein spielbares Profil“; **Umbenennen** → Datei umbenannt, Liste und Amp-Wähler zeigen den neuen Namen, ein Profil von TONE3000 behält T3K-Zeichen, Ersteller und Lizenz; **Gruppe ▾** → Datei im Unterordner; **Löschen** → Rückfrage, nach „Löschen“ Datei weg (BTG_NO_TRASH), nach „Abbrechen“ noch da; **Neue Gruppe** → Unterordner, als Ziel gewählt; **Datei hinzufügen** (über ein verstecktes `input type=file`, im Test `setInputFiles`) landet in der gewählten Gruppe; **TONE3000** mit dem Mock landet in der gewählten Gruppe; **Ordner ändern** (`namFolderSet` über die Testhilfe, der Dialog bleibt ungeprüft) → andere Liste, gewählte Profile „fehlt“; **missing**: `BTG_NAM_DIR` auf einen fehlenden Ordner → Hinweis „Ordner nicht gefunden“; **locked** über eine gehaltene Datei → Meldung „Die Datei ist gerade in Benutzung“; englisch ohne rohe Schlüssel; der Dialog ist per Tastatur bedienbar (Escape schließt, Fokus kehrt zum Knopf zurück).
- [ ] **Step 2: Rot.** `npx playwright test -c native/tests/ui nam-manager.spec.js --reporter=list`. Expected: alle scheitern (kein Knopf).
- [ ] **Step 3: Umsetzen** nach der Skizze im Entwurf; Stil der übrigen Fenster (wie `#t3k-splash`). Öffnen schickt `namList`; jede Aktion des Managers wartet auf das nächste `namLibrary` und zeigt dessen `error`.
- [ ] **Step 4: Grün.** Gleicher Befehl. Expected: alle bestehen. Dann `layout.spec.js` und `ui.spec.js` (Kopfleiste). Expected: bestehen.
- [ ] **Step 5: Commit** `feat(ui): the NAM manager (folder, groups, rename, move, delete, add, TONE3000)`.

### Task 7: Abschluss

**Files:**
- Modify: `native/UEBERGABE.md` (Abschnitt NAM: Sammlung, Manager, Umzug, Umgebungsvariablen), `docs/superpowers/specs/2026-12-18-nam-sammlung-design.md` (Stand: gebaut)

- [ ] **Step 1: Alles bauen und prüfen.** `pwsh -NoProfile -File native/build.ps1` (Expected: `100% tests passed`), `npm test` (Expected: `fail 0`), `npm run test:app` (Expected: alle bestehen), `node native/tools/ui-check.mjs` falls vorhanden.
- [ ] **Step 2: Umzug am echten Speicher nachstellen** mit einer Kopie des App-Ordners des Nutzers unter `BTG_STORAGE_DIR` und `BTG_NAM_DIR` im Scratch-Ordner, unsichtbar: die zwei Profile liegen danach als `<Name>.nam` im Ordner, Herkunft erhalten, alte Dateien weg. Nie im echten App-Ordner.
- [ ] **Step 3: Doku nachziehen, Commit** `docs: the NAM collection in the handover and the design`.
