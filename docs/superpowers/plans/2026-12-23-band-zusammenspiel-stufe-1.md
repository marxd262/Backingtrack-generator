# Die Band spielt zusammen, Stufe 1: Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** In Funk und Blues spielen Schlagzeug, Bass und Gitarre dieselbe zweitaktige Figur, treffen sich auf gemeinsamen Schlägen, und am Ende einer Phrase füllt nur einer.

**Architecture:** Ein neues Modul `band.h`/`band.cpp` legt einmal je Song für jeden Takt fest, wer wo spielt (`BandPlan`). `playDrums`, `playBass`, `playChords`, `postProcess` und `chordRules` lesen den Plan nur; ohne Plan läuft der bisherige Weg Zeile für Zeile weiter. Ein Track-Feld `band` entscheidet, welche Songs einen Plan bekommen.

**Tech Stack:** C++20 Kern (`native/core`, nlohmann json), `btg_logic_tests` und `btg_parity_tests`, Seite in plain JS (nur Texte), Playwright gegen die echte App, Python-Messskripte in `.superpowers/band-2026-12-23`.

**Spec:** [docs/superpowers/specs/2026-12-23-band-zusammenspiel-design.md](../specs/2026-12-23-band-zusammenspiel-design.md). Stufe 2 (E-Piano, Orgel, Synth, Pad) bekommt einen eigenen Plan, wenn dem Nutzer Stufe 1 gefällt.

## Global Constraints

- Zweig `feat/band-plan`. Nicht pushen, nicht nach `develop` übernehmen: Songs, die man mit Stufe 1 speichert, ändern sich mit Stufe 2 noch einmal.
- Die App nie sichtbar starten: kein `BTG_SHOW=1`, kein `start.cmd`. Oberflächentests nur über `npx playwright test -c native/tests/ui`.
- **Ohne `band` bitgleich:** `btg_parity_tests` läuft in jeder Task ohne `--accept`, `node native/tools/sound-compare.mjs` ohne Abweichung.
- Der Plan greift nur, wenn `band` 1 ist, die Taktart 4/4 mit 16 Feldern in **jedem** Takt ist, der Groove `straight` heißt und das Profil `funk` oder `shuffle` ist.
- Der Zufall des Plans kommt nur aus eigenen Forks von `master.fork("band")`, deren Schlüssel die **Figur** nennt, nie Taktnummer oder Platz des Teils.
- „Zufall“ (`form.feel.randomness`) ändert nur Stellen, die weder Kick noch gemeinsamer Schlag sind, und nur beim Wiederkommen einer Art Teil: Anteil `0,4 · randomness`.
- Kommentare in Kern und Werkzeugen englisch, in `native/app/ui` und Oberflächentests deutsch. Commits englisch, Ende `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`.
- `cmake` und `ctest` liegen unter `C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin`. **Bauen** heißt unten: `cmake --build native/build --config Release --parallel`. **Logik** heißt: `native/build/core/Release/btg_logic_tests.exe native/core/tests/golden/logic`. **Parität** heißt: `native/build/core/Release/btg_parity_tests.exe native/core/tests/golden/parity.json`.

## Review Focus

1. **Gespeicherter Funk-Song von gestern:** laden, eine Nummer weiter und wieder zurück klingt wie vorher; erst „neue Variante“ gibt ihm den Plan. Test in Task 1.
2. **Song ohne Liedform** (Form „aus“) mit `band`: spielt den Plan ohne Pausen und stürzt nicht ab (`Section.kind` ist leer). Test in Task 2.
3. **Halbtakt-Akkord auf einer Stelle, die die Figur nicht hat:** Bass und Gitarre schlagen den zweiten Akkord trotzdem an seinem Anfang an, kein Ton des ersten klingt weiter. Test in Task 4.
4. **Schicht aus** (nur Gitarre an, Schlagzeug oder Bass stumm geschaltet): die Gitarre spielt genau dieselben Töne wie mit voller Band, und niemand füllt für eine Schicht, die nicht spielt. Test in Task 4.
5. **Teil mit „zupfen“ oder „gemischt“** in einem Song mit Plan: die gezupften Muster sind die von heute, und die Akkordspur ist dort nie der Füller. Test in Task 4.

## Dateien

| Datei | Aufgabe |
|---|---|
| `native/core/src/band.h`, `band.cpp` (neu) | Plan: Figuren, Rang, Phrasenenden, Turnaround. Kennt keine Töne und keine Ereignisse. |
| `native/core/src/generator_internal.h` | `Track::band`; `DrumTier`, `BassStep`, `BassPattern`, `Fill`, `Groove` ziehen aus dem anonymen Namensraum von `generator.cpp` hierher, `levelOf`, `resolveSection` und `withSection` werden hier deklariert (alles unverändert) |
| `native/core/src/generator.cpp` | Die Schichten spielen den Plan, wenn es einen gibt |
| `native/core/src/articulation*.{h,cpp}` | `Env::band`; Chucks und Fills nach Plan |
| `track.cpp`, `session.cpp`, `profiles.cpp`, `lanes.cpp`, `music.json` | Weg des Feldes `band` |

---

### Task 1: Das Feld `band` reist mit dem Song

**Files:**
- Modify: `native/core/data/music.json` (`styles[]` `funk` und `blues`: `"band": 1`)
- Modify: `native/core/src/track.cpp:405`, `native/core/src/lanes.cpp:57`, `native/core/src/generator_internal.h:81`, `native/core/src/generator.cpp:143`
- Modify: `native/core/src/session.cpp` (`applyStyle` 561, `startState` 715, Aktion `newVariant` 976, `probeTrack` 3417)
- Modify: `native/core/src/profiles.cpp` (381 prüfen, 706 lesen, 818–820 anwenden, 1133 `factoryParts`)
- Modify: `native/app/ui/i18n/de.js:123`, `en.js:123` (`err.badBand`), `native/PROTOKOLL.md` Zeilen 66, 246, 399 und die Zeile `newVariant`
- Test: `native/core/tests/test_logic.cpp`, neuer Block „band field“ nach dem Block „fullness“

**Interfaces:**
- Produces: `bool Track::band = false;` (JSON: Zahl `1` oder fehlend/`null`), Fehlercode `badBand` mit `{band}`.

- [ ] **Step 1: Alten Stand sichern** (für Vergleich und Hörpaare). `native/build/core/Release` nach `.superpowers/band-2026-12-23/bin-before` kopieren (Stand `aab035b`, vorher mit `git diff --stat aab035b -- native` prüfen, dass kein Code abweicht). Aus `.superpowers/band-2026-12-23/render/probe.cpp` mit den Schaltern aus `.superpowers/klang-2026-12-23/build.bat` `probe-before.exe` in `render/` bauen.

- [ ] **Step 2: Write the failing test** — Block „band field“, Schlusszeile `band field: %d of 9 checks wrong`, Zähler in den `failed`-Ausdruck. Sitzungen wie im Block „led“.
  1. `validateTrack` mit `band: 2`, `0`, `true`, `"1"` meldet `badBand`; mit `1`, `null` und ohne Feld nichts.
  2. `start` (Variante 17): `track.band == 1`.
  3. `setStyle` nach `rock`: Feld fehlt; nach `blues` und `funk`: `1`.
  4. Sitzung in Funk, aus der gespeicherten Sitzung `track.band` entfernt und so geladen: Feld fehlt weiter, auch nach `stepVariant` +1, −1 und `enterVariant`.
  5. Danach `newVariant`: `band == 1`. Dasselbe in `rock`: Feld fehlt.
  6. `captureParts` eines Songs mit Feld: `rhythm.band == 1`; ohne Feld hat `rhythm` keinen Schlüssel `band`.
  7. `applyParts` mit `rhythm` ohne `band` auf einen Song mit Feld: Feld fehlt; mit `band: 1`: gesetzt; ohne Teil `rhythm`: bleibt.
  8. `factoryParts("funk")` und `("blues")`: `rhythm.band == 1`; `("rock")`: kein Schlüssel.
  9. `laneKey` mit und ohne Feld verschieden; ohne Feld gleich der eingefrorenen Summe (die Datei `laneKey.json` bleibt unberührt).

- [ ] **Step 3: Run it to verify it fails** — Bauen, Logik. Expected: `band field: N of 9 checks wrong`, N ≥ 7.

- [ ] **Step 4: Implement**
  - `track.cpp`: gültig ist nur eine Zahl gleich 1; Text de „Das Feld band {band} ist ungültig. Erlaubt ist nur 1.“, en „The field band {band} is invalid. Only 1 is allowed.“
  - `applyStyle`, `startState`: wie `fullness` aus dem Stil, sonst löschen.
  - `newVariant` (nur diese Aktion, nicht `setVariant`): vor `x.setVariant` das Feld setzen, wenn `preset(style)` eines hat. Song in einem Stil ohne Feld: nichts tun.
  - `probeTrack`: Feld löschen, damit die Klangproben der Amps und des Synths bleiben.
  - `profiles.cpp`: lesen mit `put`, nicht `putOrNull` (sonst ändern sich alle Profile); anwenden wie `fullness` samt „fehlt: löschen“; `factoryParts` nur, wenn der Stil das Feld hat.
  - `laneKey`: das Feld nur anhängen, wenn der Track es hat.

- [ ] **Step 5: Run the tests** — Bauen, Logik, Parität. Expected: `band field: 0 of 9 checks wrong`, Parität ohne Abweichung. Rot sind nur eingefrorene Fälle in `session`, `factoryParts`, `factoryProfiles` und was sonst den Startzustand oder die Stile enthält.

- [ ] **Step 6: Die eingefrorenen Werte bewusst annehmen** — Für jeden roten Fall `--show <Funktion> <Platz>` mit `bin-before` und mit dem neuen Stand vergleichen, nachdem `"band":1` aus dem neuen Text entfernt ist (kleines Node-Skript im Scratchpad). Expected: kein Unterschied bleibt. Erst dann `--accept`, danach Logik erneut: alles grün.

- [ ] **Step 7: Commit** — `git add native && git commit -m "feat(core): the field band marks the songs that play by a plan"`

---

### Task 2: Der Plan

**Files:**
- Create: `native/core/src/band.h`, `native/core/src/band.cpp`; Modify: `native/core/CMakeLists.txt:70` (Quelle eintragen)
- Modify: `native/core/src/generator_internal.h`, `native/core/src/generator.cpp` (Umzug der Groove-Typen; Anfang von `buildSong` bis `voiceChords` als `setupOf(trackJson)` herausziehen, damit `bandOf` ihn mitbenutzt)
- Test: `native/core/tests/test_logic.cpp`, Block „band plan“, bindet `../src/band.h` ein

**Interfaces:**
- Consumes: `Track::band`.
- Produces:

```cpp
namespace btg::detail {
struct BandBar {
    int figure = 0;                              // 0 verse, 1 chorus, 2 bridge
    std::vector<int> kick, shared, ghosts;       // steps 0..15, ascending; shared is part of kick
    std::vector<BassStep> bass;                  // the bar's whole pattern; degrees r 3 5 6 b7 o c ap
    std::vector<int> chords, chucks;             // strikes; muted strokes (funk only)
    bool boogie = false, turnaround = false;     // blues
    std::string end;                             // "", "drums", "bass", "chords", "pause"
    int fillBeats = 0;                           // with "drums": 1 inside a part, 2 at its end
    std::string pause;                           // with "pause": "chords" or "pad"
    bool accent(int step) const;                 // step is one of shared
};
struct BandPlan { std::vector<BandBar> bars; explicit operator bool() const { return !bars.empty(); } };
bool playsBand(const Track& track, const std::vector<Bar>& bars);
BandPlan planBand(const Track&, const std::vector<Bar>&, const std::vector<Section>&, const Params&, const Groove&, const Rng& rng);
double pauseFactor(const std::string& kind);     // PAUSE_FACTOR out of postProcess, 0 for an unknown kind
}
// generator.cpp, for the tests: the plan buildSong plays the track by; empty without one
detail::BandPlan bandOf(const std::string& trackJson);
```

**Regeln** (S = Feld 0 bis 15; Takt A = gerader, Takt B = ungerader Takt des Teils; Parameter = `withSection(params, …, randomness 0,5)`, damit „Zufall“ die Figur selbst nicht verschiebt; ohne Liedform `params` selbst):

| | Regel |
|---|---|
| Figur | `verse`, `intro`, `outro`, `build` und leere Art: 0; `chorus`: 1; `bridge`, `break`: 2. Fork `<Figur>`; Wiederkehr n ≥ 1 derselben **Art**: Fork `<Figur>:rep:<Art>:<n>` |
| Kick | Stufe = `levelOf(drive)` mit der Dichte, die `resolveSection` einem Teil `verse`/`chorus`/`bridge` ohne eigene Werte gibt. A und B je ein Muster aus `kicks` + `extraKicks`. Mit `0,6 · syncopation` eine Zusatzkick aus `offbeatKicks` in A oder B, einmal je Figur. Blues: ungerade Stellen auf die gerade davor (11→10, 7→6, 3→2) |
| Gemeinsam | S 0 in A und eine Kick, die nicht auf 0, 4, 8, 12 liegt (gewürfelt unter den vorhandenen). Gibt es keine: Kick auf S 10 in B dazu |
| Rang | Eigene Stellen werden einmal je Figur in eine Reihenfolge gebracht (gewichtetes Ziehen ohne Zurücklegen); ein Teil nimmt die ersten n. Wiederkehr: jede genommene Stelle wird mit `0,4 · randomness` durch eine ersetzt, die weder Kick noch eigene Stelle von Bass oder Gitarre ist |
| Ghosts | aus 7, 9, 15: n = `round(3 · 0,6 · syncopation)` |
| Bass Funk | S 0, alle Kicks, dazu n = `clamp((bassMovement < 0,45 ? 5 : 6) − Kicks, 1, 3)` eigene. Gewichte (Raster echter Bässe): 6, 8, 14: 1,7; 10: 1,1; 2, 3, 15: 0,8; 7: 0,6; 9, 13: 0,5; 5, 11: 0,4; nie 4 und 12. Stufen: S 0 und gemeinsame `r`; übrige gewürfelt `r` 0,35, `o` 0,2, `5` 0,15, `b7` 0,2, `c` 0,1, höchstens ein `c` je Figur. Länge bis zum nächsten Ton, höchstens 4 Felder |
| Bass Blues | Viertel nach einer von vier Linien: `r 3 5 6 \| b7 6 5 3`, `r r 5 5 \| 6 6 5 5`, `r 5 6 5 \| b7 5 6 5`, `r 3 5 6 \| o 6 5 3`. Achtel auf den Kicks zwischen den Vierteln, dazu 1 (`bassMovement` < 0,45) oder 2 aus 2, 6, 10, 14; ein Achtel wiederholt den Ton seines Viertels, jeder Ton hält bis zum nächsten. Wechselt der Akkord zum Taktanfang, ist S 0 `r` |
| Gitarre Funk | gemeinsame Schläge, dazu 2 (`drive` < 0,5) oder 3 Stellen, die weder Kick noch eine der drei ersten eigenen Stellen des Basses sind (so bleibt ein dünnerer Teil eine Teilmenge). Gewichte: 6: 1,3; 10: 1,2; 2, 3, 8, 14: 1; 7, 11, 15: 0,8; 4, 12: 0,6. Chucks: die Hälfte der freien Felder (abgerundet), gleich gewichtet |
| Gitarre Blues | Figur 0 und 2: Boogie auf allen Vierteln, den Kicks dazwischen und 2 (`drive` < 0,5) oder 3 aus 2, 6, 10, 14. Figur 1: gemeinsame Schläge, 4 und 12 |
| Phrasenende: was feststeht | Letzter Takt mit `fillAtEnd`, wenn das Schlagzeug spielt: `drums`, `fillBeats` 2, auch nach einer kürzeren Phrase. Sonst Takt 12 des Turnarounds: `bass`. Leer im letzten Takt des Songs und vor `stop` und `roll` |
| Phrasenende: was gewählt wird | alle übrigen vierten Takte voller Phrasen, in dieser Reihenfolge. **Pause:** Fork `pause:<Art>:<n>:<Phrase>`, Chance `pauses · pauseFactor(Art)`, Schicht aus Akkorden und Pad, soweit sie im Teil spielen. **Schlagzeug** (`fillBeats` 1): in Teilen ab zwei Phrasen in jeder vierten Phrase, beginnend mit der ersten. **Bass und Akkorde** im Wechsel; wer beginnt, steht je Figur fest. Es fällt aus, wer im Teil nicht spielt, dort zupft, das Phrasenende davor hatte oder das feststehende danach hat; bleibt niemand, füllt niemand |
| Lauf | `bass`: Funk 13 `5`, 14 `b7`, 15 `ap`; Blues 12 `5`, 13 `6`, 14 `ap` (Triole). `chords`: Funk 13, 14, 15; Blues 12, 13, 14. Der Lauf ersetzt die eigenen Stellen ab S 12, Kick bleibt |
| Turnaround | nur Blues, Folge des Teils 12 Takte lang und Teillänge durch 12 teilbar; Takte 11 und 12 jeder Runde. Takt 11: Bass 0 `r`, 4 `3`, 8 `5`, Akkorde 0, 4, 8. Takt 12: Bass 0 `r`, 4 `r`, 8 `5` und der Lauf, unter einem Fill am Teilende statt des Laufs 12 `5`; Akkorde wie Figur 1 |
| Halbtakt-Akkord | `changeStep` steht immer in `chords`; im Bass setzt ihn `playBass` wie bisher |

- [ ] **Step 1: Write the failing test** — Block „band plan“ (`band plan: %d of 14 checks wrong`). Fixture `track-funk.json` mit `band: 1`, Tags aus `music.json`, zwei Formen: Song mit `intro 4, verse 12, chorus 8, verse 12, bridge 8, chorus 8` und ein Blues mit zwölftaktiger Folge und `verse 12, chorus 12, verse 12`. Je sechs Varianten (17, 42, 77, 101, 150, 203).
  1. Ohne `band`, in 6/8, in 5/4, mit einem Takt von zwei Schlägen, mit Groove `latin` und mit den Tags von `rock`: Plan leer.
  2. Alle Takte derselben Figur und Takthälfte: gleiche `kick` und `shared`, auch bei `randomness` 1.
  3. `randomness` 0: Takte derselben Art, Hälfte und Dichte haben außerhalb von Phrasenende und Turnaround dieselben Stellen (die Stufe auf S 0 darf dem Akkord folgen).
  4. `randomness` 0,5 über 40 Varianten: Anteil der geänderten eigenen Stellen im zweiten `verse` zwischen 10 und 30 %.
  5. Dichte, Pegel, Anschlag oder Länge **eines** Teils ändern: `kick` und `shared` aller anderen Teile gleich; bei gleicher Taktzahl ihr ganzer Plan.
  6. Teil mit weniger Dichte: seine `bass`-, `chords`- und `ghosts`-Stellen sind eine Teilmenge der dichteren Fassung (außer Phrasenende).
  7. `shared` ⊂ `kick`, `shared` von A enthält 0, und jede Figur hat genau eine weitere, unbetonte Stelle.
  8. Funk: Kick ⊂ Bass-Stellen, 4 bis 7 Töne je Takt, keiner auf 4 oder 12, wenn dort keine Kick liegt; eigene Stellen der Gitarre schneiden den Bass nicht; Chucks höchstens die Hälfte der freien Felder.
  9. Blues: keine Kick auf ungeraden Feldern; Bass auf 0, 4, 8, 12.
  10. Je Phrase höchstens ein Ende, nie Füllung und Pause zugleich, nie zweimal hintereinander derselbe im selben Teil, `pause` nur `chords` oder `pad`.
  11. `pauses` 0: keine Pause, und der Anteil der Takte mit `fillBeats` > 0 liegt je Stil im Mittel zwischen 10 und 15 %; `pauses` 1: mehr Pausen als bei 0,4.
  12. Zwölftakter: Turnaround genau in den Takten 11 und 12 jeder Runde; mit achttaktiger Folge oder Teillänge 16: keiner.
  13. Sechs Varianten ergeben je Stil mindestens fünf verschiedene Figuren 0 (Kick, Bass und Akkorde zusammen).
  14. Song ohne `form`: Plan nicht leer, Figur 0, keine Pausen, Fill im letzten Takt jedes Achttakters außer dem letzten.

- [ ] **Step 2: Run it to verify it fails** — Bauen schlägt fehl (`band.h` fehlt); mit leerem `bandOf` kompiliert es und meldet mehr als 10 falsche.
- [ ] **Step 3: Move** — zuerst nur der Umzug der Groove-Typen, `setupOf` und `pauseFactor`. Bauen, Logik (außer „band plan“), Parität: grün. Expected: keine Note bewegt sich.
- [ ] **Step 4: Implement** `band.cpp` nach der Tabelle.
- [ ] **Step 5: Run the tests** — Logik: `band plan: 0 of 14 checks wrong`; Parität grün. Noch spielt niemand nach dem Plan.
- [ ] **Step 6: Commit** — `feat(core): a plan for the band: figures, shared hits, who fills`

---

### Task 3: Schlagzeug, Bass und Pausen spielen den Plan

**Files:**
- Modify: `native/core/src/generator.cpp` (`playDrums`, `playBass`, `postProcess`, `buildSong`), `native/core/src/articulation_internal.h` (`Env`, `articulate`), `native/core/src/articulation.cpp` (`drumRules`, `drumRulesB`), `native/core/src/generator_internal.h` (Signatur `articulate`)
- Test: `test_logic.cpp`, Block „band rhythm“

**Interfaces:**
- Consumes: `BandPlan`, `BandBar` aus Task 2.
- Produces: `articulate(events, track, bars, sections, params, rng, const BandPlan& band)`; `Env::band` (`const BandPlan&`); `constexpr double BAND_SOFT = 0.9;` in `band.h` (Kick, Bass und Akkorde abseits der gemeinsamen Schläge).

- [ ] **Step 1: Write the failing test** — Songs und Varianten aus Task 2, `ornaments: 0`, Schwelle für Lautstärken ist der Mittelwert über alle Takte (`humanVel` streut). Schlusszeile `band rhythm: %d of 10 checks wrong`.
  1. Je Takt ohne Fill, `roll` und `stop`: die Kick-Stellen der Ereignisse sind `plan.kick`.
  2. Snare (auch `sideStick`, `rimshot`) ab Stärke 0,3 in jedem solchen Takt auf 4 und 12, auch in der Blues-Strophe.
  3. Leise Snares nur auf `plan.ghosts`.
  4. `fillBeats` 1: neue Schläge nur ab S 12, davor wie die Figur; `fillBeats` 2: ab S 8 wie heute.
  5. Bass-Stellen sind `plan.bass` (dazu höchstens `changeStep`); im Funk über alle Songs 5 bis 6 Töne je Takt im Mittel.
  6. Bass-Töne: `3` ist die Terz des Akkords (bei Power- und Sus-Akkorden die Quinte), `6` in Moll die kleine Septime, alles in 28 bis 52.
  7. Halbtakt-Akkord: ab `changeStep` nur Töne des zweiten Akkords oder Annäherung, sein erster ist der Grundton.
  8. Kick und Bass sind auf gemeinsamen Schlägen im Mittel 8 bis 14 % stärker als auf den übrigen.
  9. Pausen: genau die Takte mit `end == "pause"`, genau die genannte Schicht fehlt; Lead und Percussion setzen nie aus.
  10. Mit `ornaments` 0,5: die Schläge eines inneren Fills bleiben `snare` und Toms, auch in einem leisen Blues-Teil (`sideStick` nur davor).

- [ ] **Step 2: Run it to verify it fails** — Expected: mindestens 7 von 10 falsch.
- [ ] **Step 3: Implement**
  - `playDrums` bekommt `int fillBeats` statt `bool fill` (0 = keiner; bisherige Aufrufer geben `g.fillBeats`) und `const BandBar*`. Mit Plan: Kick und Ghosts aus dem Plan ohne Wurf, Snare auf 4 und 12, Hi-Hat, offene Hi-Hat und Fill-Auswahl wie bisher aus `DrumVoicing`.
  - `playBass`: mit Plan `pattern = plan.bass`, `thirds` 0, `colours {0, 1}`, `approach` 1 in Takten mit Lauf, sonst wie heute; `degree` lernt `3`, `6`, `c` (`colourTones(q)[0]`).
  - `postProcess`: mit Plan entfällt das Würfeln der Pausen, `paused` kommt aus dem Plan.
  - `drumRules`, `drumRulesB`: „im Fill“ heißt mit Plan ab `beats − fillBeats` dieses Takts.
- [ ] **Step 4: Run the tests** — Logik: `band rhythm: 0 of 10 checks wrong`, „band plan“ weiter 0; Parität ohne `--accept` grün.
- [ ] **Step 5: Commit** — `feat(core): drums, bass and rests follow the band's plan`

---

### Task 4: Die Gitarre spielt den Plan

**Files:**
- Modify: `native/core/src/generator.cpp` (`playChords`, Aufruf in `buildSong`), `native/core/src/articulation_harmony.cpp` (`chordRules`)
- Test: `test_logic.cpp`, Block „band guitar“

**Interfaces:**
- Consumes: `BandBar::chords`, `chucks`, `boogie`, `end`; `Env::band`; `BAND_SOFT`.
- Produces: nichts Neues. Bis Stufe 2 spielt jede andere Stimme der Akkordspur den Rhythmus der Gitarre mit ihren heutigen Tönen.

- [ ] **Step 1: Write the failing test** — wie Task 3, Gitarre `sample/funk` und `sample/jazz`, `jobs.chords` `barre` und `led`. Schlusszeile `band guitar: %d of 10 checks wrong`.
  1. `ornaments` 0: die Anschläge je Takt sind `plan.chords` (ohne Pausentakte).
  2. Jeder Ton gehört zum klingenden Akkord; Ausnahme die Sexte des Boogie zwischen den Vierteln.
  3. Halbtakt-Akkord auf Schlag 2 und 3: Anschlag auf `changeStep`, kein Ton des ersten Akkords reicht darüber.
  4. Funk: bei `fullness` 0 haben alle Anschläge außer der Eins und `changeStep` höchstens drei Töne, bei 0,15 (Startwert) mindestens 85 % davon.
  5. Blues bei `fullness` 0: Figur 0 Boogie (Grundton allein oder mit Quinte auf dem Viertel, mit Sexte dazwischen), Figur 1 nur die drei hohen Saiten; beides außer der Eins und `changeStep`.
  6. `ornaments` 0,5, Funk: Chucks genau auf `plan.chucks`, soweit dort kein Anschlag liegt und kein Stopp ist; in jedem Takt mit derselben Figur dieselben.
  7. Unter dem Fill: die Gitarre spielt in Takten mit `end == "drums"` alle Stellen der Figur.
  8. Schlagzeug und Bass aus (`layers`): Töne und Zeiten der Akkordspur gleich wie mit voller Band; kein Takt hat `end` einer Schicht, die aus ist.
  9. Teil mit `attack: "pick"` und `"mix"`: seine Anschläge haben das Arpeggio-Raster wie ohne `band`, und `end` ist dort nie `chords`.
  10. `randomness` 0, `ornaments` 0, `fullness` 0,5, Griffe `barre`, ohne Phrasenenden: zwei Takte derselben Figur und Hälfte über demselben Akkord haben dieselben Töne (nicht nur dieselben Stellen).

- [ ] **Step 2: Run it to verify it fails** — Expected: mindestens 6 von 10 falsch.
- [ ] **Step 3: Implement**
  - `playChords`: mit Plan und schlagendem Teil (`strikes(attack, params.arp)`) sind die Stellen `plan.chords`; kein Wurf aus `offbeatStabs`. `own` und `lone` werden je Anschlag neu geforkt, Schlüssel `<Figur>:<Takthälfte>:<Feld>` statt Taktnummer, damit ein Takt derselbe bleibt. `boogie` wählt `part` `boogie`, sonst `high`; das Tag „Funky“ bleibt bei `high`.
  - `chordRules`: mit Plan `fillFrom = infinity` und Chucks nur aus `plan.chucks`.
- [ ] **Step 4: Run the tests** — Logik: `band guitar: 0 of 10 checks wrong`, die anderen Blöcke unverändert; Parität grün.
- [ ] **Step 5: Commit** — `feat(core): the guitar plays the band's figure, through the drum fill too`

---

### Task 5: Messen und nachstellen

**Files:**
- Modify (nur wenn die Zahlen es verlangen): Gewichte, Anzahlen und `BAND_SOFT` in `native/core/src/band.cpp`, `band.h`
- Modify: `.superpowers/band-2026-12-23/messung.md` (nicht im Git)

- [ ] **Step 1: Rendern** — `probe.exe` gegen den neuen Kern bauen (Task 1, Step 1). Die zwölf Sitzungen in `steps/` mit `store0` nach `gen/<name>` rendern (Argumente `stems` und `events`), sechs Prozesse zugleich; danach Demucs `htdemucs` über die Summen nach `genstems`. Arbeitsordner und Pfade stehen am Kopf von `meas-sep.py`.
- [ ] **Step 2: Messen** — `meas-sep.py` und `ev.py` mit `/c/dev/samples-raw/tools/demucs-venv/Scripts/python.exe`.

| | Ziel Funk und Blues |
|---|---|
| Kick und Bass (`lock_kick_bass`, erster Wert) | ≥ 0,30 |
| Kick und Akkorde (`lock_kick_rest`, erster Wert) | ≥ 0,15 |
| Akkorde gleich dem Takt zwei davor (`ev.py`) | ≥ 60 % |
| Takte mit Drum-Fill (aus dem Plan gezählt) | 10 bis 15 % |
| Akkorde unter dem Fill (`fill_rest`) | ≥ 0,9 |

- [ ] **Step 3: Nachstellen** — höchstens drei Runden, je Runde eine Größe. Die Tests aus Task 2 bis 4 bleiben grün; eine Regel des Entwurfs wird dafür nicht geändert. Wird ein Ziel verfehlt, steht die Zahl im Bericht an den Nutzer.
- [ ] **Step 4: Commit** (falls geändert) — `tune(core): weights of the band's figures after measuring`

---

### Task 6: Texte, Doku, alle Tests, Hörpaare

**Files:**
- Modify: `native/app/ui/i18n/de.js:554-555`, `en.js:554-555`; `native/PROTOKOLL.md`; `native/UEBERGABE.md`
- Create: `.superpowers/band-2026-12-23/ab/` (nicht im Git)

- [ ] **Step 1: Erklärtexte** — an die vorhandenen Sätze anhängen:
  - `hint.formRandomness` de: „In Funk und Blues spielt die Band eine feste Figur: Hier stellst du ein, wie stark sie sich ändert, wenn ein Teil wiederkommt.“ en: „In funk and blues the band plays a fixed figure: this sets how much it changes when a part returns.“
  - `hint.formPauses` de: „In Funk und Blues setzen nur Akkorde oder Pad aus, und zwar statt einer Füllung.“ en: „In funk and blues only the chords or the pad rest, instead of a fill.“
- [ ] **Step 2: Doku** — `PROTOKOLL.md`: was `band` bewirkt und wann der Plan greift. `UEBERGABE.md`: Abschnitt „Band spielt zusammen, Stufe 1“ mit Zweig, gemessenen Zahlen, offenem Hörurteil und dem Hinweis, dass der Zweig bis Stufe 2 nicht nach `develop` geht.
- [ ] **Step 3: Alle Tests** — gleichzeitig `ctest --test-dir native/build -C Release -j 4` (14 von 14) und `npm test` (55 von 55); danach `node native/tools/sound-compare.mjs <Fall>` für alle 16 Fälle, vier zugleich (keine Abweichung); danach `npx playwright test -c native/tests/ui --workers=4` (643 von 643, etwa 17 Minuten, im Hintergrund). Ein Oberflächentest, der die alten Noten des Standardsongs erwartet, wird einzeln angesehen und mit Begründung angepasst.
- [ ] **Step 4: Hörpaare** — vier Songs, je 32 Takte, Gitarre auf der Akkordspur, Lead aus, neutraler Mixer, Amp-Profile des Nutzers aus `render/nam`: Funk Variante 17 und 42 in E dorisch, Blues 17 und 42 in A Blues. „vorher“ mit `probe-before.exe`, „nachher“ mit `probe.exe`, gleiche Schritte; Schreibweise `<name>-vorher.wav`/`-nachher.wav`, Seite mit `node native/tools/ab-page.mjs <Ordner>`. `LIESMICH.txt` nennt je Paar in einem Satz, worauf man achten kann. Vorher messen: kein Paar weicht in der Lautheit um mehr als 1,5 LU ab, sonst steht der Unterschied in der `LIESMICH.txt`.
- [ ] **Step 5: Commit** — `docs: the band's plan, stage 1: hints, protocol, handover`
- [ ] **Step 6: Bericht an den Nutzer** — Hörpaare mit einem Doppelklick, Zahlen vorher/nachher, verfehlte Ziele, und die Frage, ob Stufe 2 beginnen soll.
