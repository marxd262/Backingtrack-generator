# Die Band spielt zusammen in Reggae und Country: Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** In Reggae und Country spielen Schlagzeug, Bass und Gitarre eine gemeinsame Figur: Reggae in drei Spielarten mit Skank, Country in fünf mit Boom-Chick, Zweier und Shuffle.

**Architecture:** `band` = 3 schaltet die Regeln frei. Ein neues Modul `band_reggae_country.cpp` macht für die Profile `reggae` und `country` denselben `BandPlan` wie `band_rock.cpp` für Rock. Spieler und Artikulation lesen nur den Plan; drei neue Felder in `BandBar` sagen, wo die Snare schlägt, welche tiefen Einzeltöne die Gitarre spielt und welche Anschläge betont sind, eines in `BandPlan`, ob der Song swingt.

**Tech Stack:** C++20 Kern (`native/core`, nlohmann json), `btg_band_tests`, `btg_logic_tests`, `btg_parity_tests`, Seite in plain JS (nur Texte), Playwright gegen die echte App, Python-Messskripte in `.superpowers/rc-2026-12-24` und `.superpowers/rock-2026-12-24`.

**Spec:** [docs/superpowers/specs/2026-12-24-band-reggae-country-design.md](../specs/2026-12-24-band-reggae-country-design.md), darauf aufbauend [2026-12-24-band-rock-design.md](../specs/2026-12-24-band-rock-design.md).

## Global Constraints

- Zweig `feat/band-plan-reggae-country`. Nicht pushen, nichts nach `develop`, bevor der Nutzer die acht Hörpaare beurteilt hat.
- Die App nie sichtbar starten: kein `BTG_SHOW=1`, kein `start.cmd`. Oberflächentests nur über `npx playwright test -c native/tests/ui --workers=4`.
- **Ohne `band` und mit `band` = 1 oder 2 ändert sich keine Note**, auch nicht mit Schlagworten von Reggae und Country. `btg_parity_tests` läuft in jeder Task ohne `--accept`.
- Der Plan greift nur, wenn `band` mindestens 3 ist, das Profil `reggae` oder `country` heißt, der Groove `straight` ist und jeder Takt 4/4 mit 16 Feldern ist.
- Die Kick steht nur auf Achteln (Felder 0, 2, … 14), auch unter dem Drum-Fill. Im Country gilt das auch für Bass und Gitarre. Sechzehntel spielen nur der Reggae-Bass, der doppelte Skank, die Hi-Hat im Reggae und die Snare im Zug.
- Kein Becken liegt bei 40 bis 200 BPM über sechs Schlägen je Sekunde (verschiedene Felder je Takt gezählt).
- Die Spielart folgt nur aus der Nummer der Variante, dem Stil und den Schlagworten „gerade“ und „Swing“, nie aus Tempo, Reglern oder Liedform.
- Der Zufall des Plans kommt nur aus Forks von `master.fork("band")`, deren Schlüssel die Figur oder die Art des Teils nennt, nie die Taktnummer im Song.
- Aus den gezählten Songs kommen nur Regeln, keine Noten oder Dateien. NAM-Profile nicht ins Git.
- Kommentare in Kern und Werkzeugen englisch, in `native/app/ui` deutsch. Commits englisch, Ende `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`.
- **Bauen:** `.superpowers/band-2026-12-23/b.sh` (gibt nur Fehler aus). **Band-Tests:** `native/build/core/Release/btg_band_tests.exe native/core/tests/track-funk.json`. **ctest** liegt unter `C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin`; `-E logic -j 4` und `-R logic` gleichzeitig laufen lassen.

## Review Focus

1. **Akkordwechsel in der Taktmitte**, in jeder der acht Spielarten: Der Bass schlägt den neuen Grundton an, der tiefe Gitarrenton auf der 3 ist der neue Grundton statt der Quinte, kein Ton des alten Akkords klingt weiter, und der Skank bleibt trotzdem von der 3 weg. Test in Task 4.
2. **Schlagworte im laufenden Song:** „Swing“, „gerade“, „nachklingend“, „zupfend“ und „treibend“ an und aus. Noten und Spuren erneuern sich sofort. Test in Task 2.
3. **Akkordspur ist Orgel, E-Piano oder Synth, oder der Teil wird gezupft:** Tasten spielen den Skank kurz und lassen die tiefen Einzeltöne weg, gezupfte Teile spielen das Muster von heute. Test in Task 4.
4. **Tempo weit außerhalb der Spanne** (40, 121, 181, 200 BPM): dieselbe Spielart, Becken höchstens sechs je Sekunde, der Skank kurz. Test in Task 2 und 4.
5. **Alter Song, danach „neue Variante“:** Country behält „gerade“ und swingt nie, Reggae behält die gedämpfte Gitarre und spielt den Skank. Test in Task 4.

## Dateien

| Datei | Aufgabe |
|---|---|
| `native/core/src/band_reggae_country.cpp` (neu) | Spielarten, Figuren, Läufe und Phrasenenden beider Stile |
| `native/core/src/band.h`, `band_internal.h`, `band.cpp`, `band_rock.cpp` | `RockWay` wird `BandWay`, neue Felder, `weighted` und `without` ziehen nach `band_internal.h` um; an Rock ändert sich nichts |
| `native/core/src/generator.cpp` | `playDrums`, `playBass`, `playChords` lesen die neuen Felder; der Swing des Plans |
| `native/core/src/articulation.cpp`, `articulation_harmony.cpp` | Profil Country; der Plan bestimmt Tonlängen, Skank und Snare |
| `track.cpp`, `profiles.cpp`, `session.cpp`, `lanes.cpp`, `data/music.json` | `band` 3, Gitarre, Schlagwort, Tempospannen, Erneuern der Noten |
| `native/core/tests/test_band.cpp`, `test_logic.cpp` | Prüfungen |

---

### Task 1: `band` 3, Gitarre, Schlagwort und Tempospannen der zwei Stile

**Files:**
- Modify: `native/core/src/track.cpp:406`, `profiles.cpp:383`, `native/core/data/music.json` (Stile `reggae`, `country`), `native/app/ui/i18n/de.js:124`, `en.js:124`
- Test: `native/core/tests/test_logic.cpp` (Block „band field“, ab 2187), `native/tests/ui/tuning.spec.js:617-618`, eingefrorene Werte in `native/core/tests/golden/logic`

**Interfaces:**
- Produces: `Track::band` nimmt 0 bis 3 an. `reggae` und `country` in `music.json` mit `"band": 3`, `"tempo": [72, 104]` und `[95, 140]`. `reggae`: `voices.chords = { "id": "sample", "variant": "guitar" }`, der Amp bleibt. `country`: `tags.rhythm = []`.

- [ ] **Step 1: Alten Stand sichern** — `native/build` ist `develop` `e53dce8` (sonst erst bauen). `btg_core.lib`, `btg_nam.lib` und die Test-Programme nach `.superpowers/rc-2026-12-24/bin-before` kopieren. `same.cpp` und `probe.cpp` aus `.superpowers/rock-2026-12-24/same` gegen diesen Kern bauen (`same-before.exe`, `probe-before.exe`). Ein Python-Skript schreibt 900 zufällige Tracks: Schlagworte jedes der neun Stile je 100, davon je ein Drittel ohne `band`, mit 1 und mit 2, zufällige Liedform, Regler, Tempo 40 bis 200, Stimme der Akkorde aus `guitar`, `muted`, `steel`, `epiano`, je ein Zehntel mit Halbtakt-Akkord und mit gezupftem Teil. Expected: 900 Prüfsummen, keine Zeile `threw`.
- [ ] **Step 2: Write the failing test** — im Block „band field“:

```cpp
check(refused(4) && refused(0) && refused(1.5) && refused(true) && refused("1"), "a value that is not 1, 2 or 3 is not refused with badBand");
check(!refused(1) && !refused(2) && !refused(3) && !refused(nullptr) && btg::validateTrack(funk.dump()) == "[]", "1, 2, 3, null or no field is refused");
for (const char* id : { "reggae", "country" }) { style(session, id); check(bandOf(session) == 3, std::string(id) + " has no band 3"); }
for (const char* id : { "dreamy", "psych" }) { style(session, id); check(!Json::parse(session.state()).at("track").contains("band"), std::string(id) + " has a band"); }
```

  Dazu: nach `setStyle` in `reggae` ist `voices.chords.variant` `guitar`; nach `setStyle` in `country` enthält `tags.rhythm` weder `straight` noch `swing`; ein Reggae-Song ohne Feld mit `muted` und ein Country-Song ohne Feld mit `straight` bekommen durch `newVariant` `band` 3 und behalten beides; ein `rhythm`-Teil eines Profils trägt 3 hin und zurück, 4 wird dort verworfen; `surprise` mit gehaltenem Stil und `tempo` 0, 0,5 und 0,999 gibt in Reggae 72, 88, 104 und in Country 95, 118, 140. Die Tabelle der Werksprofile (Zeile 2273) erwartet für `reggae` 3. `tuning.spec.js`: Country ohne `rhythm.straight`.
- [ ] **Step 3: Run it to verify it fails** — Expected: `band field: … checks wrong` mit mehr als 6.
- [ ] **Step 4: Implement** — `track.cpp` und `profiles.cpp` nehmen 1, 2 und 3 an. `playsBand` bleibt in dieser Task unverändert. Fehlertext: „Erlaubt sind 1, 2 und 3.“ / „Allowed are 1, 2 and 3.“
- [ ] **Step 5: Eingefrorene Werte bewusst annehmen** — Betroffen sein dürfen nur Fälle, die einen der zwei Stile enthalten. Für jeden geänderten Fall alten und neuen Text ausgeben, daraus `"band":3`, `"tempo":[…]`, das Schlagwort `straight` im Country und `"variant":"muted"`/`"guitar"` der Akkordspur im Reggae entfernen: Der Rest muss gleich sein, außer den Noten der Country-Fälle, die ohne „gerade“ neu gewürfelt sind. Erst dann `--accept`, danach ein Lauf ohne.
- [ ] **Step 6: Run the tests** — Band-Tests, Logik, Parität ohne `--accept`, `npm test`. Expected: alle grün, 900 von 900 Prüfsummen gleich.
- [ ] **Step 7: Commit** — `feat(core): reggae and country ask for rules 3; reggae plays the clean electric guitar, country no longer forces straight eighths`

---

### Task 2: Der Plan

**Files:**
- Create: `native/core/src/band_reggae_country.cpp` (in `native/core/CMakeLists.txt` nach Zeile 73)
- Modify: `band.h`, `band_internal.h`, `band.cpp` (`playsBand`, `planBand`, `phraseEnds`), `band_rock.cpp` (Umbenennung), `articulation.cpp:47` (`profileOf`), `session.cpp:2272`, `lanes.cpp:63`
- Test: `native/core/tests/test_band.cpp` (neue Blöcke „reggae and country plan“ und „reggae and country session“)

**Interfaces:**
- Produces, in `band.h`:

```cpp
enum class BandWay { none, straight, driving, figure, stops, riff, hardDriving, popRiff, punk, four, onTheOne, oneDrop, steppers, honkyTonk, countryRock, withKick, boomChick, train };
// BandBar, new:
std::vector<int> snare { 4, 12 };  // where the snare strikes
std::vector<BassStep> low;         // country: single low tones of the guitar, "r" or "5"; not in `chords`, so keys leave them out
std::vector<int> strong;           // reggae and country: the strikes of `chords` at full level and with the whole shape
bool hasWay() const;               // replaces rock(): way != none
bool reggae() const;               // onTheOne, oneDrop, steppers
bool stressed(int step) const;     // reggae and country: in `strong`; else accent(step)
// BandPlan, new:
bool swung = false;                // the song's eighths are a shuffle, whatever its tags say
std::string planKey(const Json& track); // replaces rockPlanKey
```

- `band_internal.h`: `weighted`, `without`; `phraseEnds(…, bool drumsInside = true)`; `void planReggae(…)`, `void planCountry(…)` mit den Parametern von `planRock`.
- Neue Bassstufen `"w1"`, `"w2"`: der erste und der zweite Ton der Tonleiter vor dem nächsten Grundton (gespielt in Task 3).

**Welcher Stil gilt** (`profileOf`, nur bei `band` ≥ 3): `country`, wenn `chordSound.ringing` oder `bassSound.plucky` gesetzt ist und keines von `drums.driving`, `rhythm.funky`, `drums.halftime`, `mood.dreamy`. Die Abfrage steht vor der von `swing`, nach den Grooves. Reggae bleibt `halftime` mit `syncopated`. `playsBand` nimmt beide Profile ab `band` 3 dazu.

**Regeln Reggae.** `C` ist „Komplexität“ (fehlend 0,5), `more(lo, hi)` wie in Rock.

| | Regel |
|---|---|
| Spielart | Fork `way`: `onTheOne` 0,5, `oneDrop` 0,3, `steppers` 0,2 |
| Kick | Fork `kick`: `{0,8}`, in der Hälfte der Songs dazu 6 oder 14 (je zur Hälfte); `{4,12}`; `{0,4,8,12}`. Derselbe Fork würfelt danach „später Einsatz“ (0,25) und „Doppelschlag“ (1/6) |
| Rhythmus des Bass | je Takt zwei halbe Takte aus der Tabelle unten, neu gewürfelt, bis alles stimmt: `more(5, 8)` Töne; mindestens ein Abstand von vier Feldern zwischen zwei Anschlägen (oder bis zum Taktende); bei `oneDrop` ein Ton auf 12; bei „später Einsatz“ fällt Feld 0 weg, und der erste Ton steht spätestens auf 4 |
| Zweiter Takt | mit 0,33 der erste noch einmal, sonst neu |
| Töne | erster Ton `r`; auf 8 mit 0,7 `r`; sonst aus der Übergangstabelle; auf einem Halbtakt-Akkord `r` |
| Länge | zwei Drittel bis zum nächsten Ton, höchstens zwei Felder |
| Gemeinsam (`shared`) | Kicks, auf denen der Bass spielt |
| Tausch und Dichte | je Takt zwei Reihenfolgen: entbehrliche Töne (nicht 0, 8, 12 bei `oneDrop`, Halbtakt-Akkord) und freie Felder nach dem Raster unten, die den Vier-Felder-Abstand lassen (Ton `r`). Dichte unter −0,4: ein entbehrlicher weniger; über 0,5: ein freier mehr. Kommt ein Teil wieder: mit `0,4 · randomness` je Takt ein entbehrlicher gegen einen freien |
| Gitarre | `chords` und `strong` = `{2,6,10,14}`; bei „Doppelschlag“ im Refrain dazu 3, 7, 11, 15. Ein Halbtakt-Akkord fügt nichts hinzu |
| Becken | `hat`, Achtel; Fork `cymbal`: in jedem dritten Song zwei Sechzehntel dazu, im Refrain immer zwei mehr als in der Strophe (vier oder zwei), aus einer Reihenfolge der ungeraden Felder je Song. Über 120 BPM keine Sechzehntel, über 180 nur Viertel |
| Phrasenende | `phraseEnds` mit `drumsInside = false`. `bass`: ab 12 `{12, "5"}`, `{14, "ap" vor einem Wechsel, sonst "o"}`. `chords`: die Gitarre schweigt ab 12 |

Halbe Takte mit dem Gewicht (Zahl der Künstler, die sie spielen, beide Takthälften zusammen; keine unter zwei):

```
X...X... 7   X.X.X.X. 6   X....... 6   X..XX..X 5   X..XX.X. 5   X.X..... 4   XXXXX.X. 4   X.XXXXX. 3   X.X.X... 3
X.....X. 3   X..X..X. 2   X..X.XX. 2   X..X.... 2   X..XXXX. 2   XXX..... 2   XX.XX.X. 2   X.XXXXXX 2
```

Übergänge der Töne: nach `r`: `r` 0,45, `5` 0,27, `3` 0,16, `6` 0,12; nach `5`: `5` 0,3, `r` 0,35, `3` 0,15, `6` 0,2; nach `3`: `r` 0,4, `5` 0,5, `3` 0,1; nach `6`: `5` 0,6, `r` 0,4. (`6` ist im Moll-Akkord die Septime, das kann `playBass` schon.)
Raster der freien Felder 1 bis 15: 0,18 · 0,51 · 0,54 · 0,61 · 0,37 · 0,65 · 0,28 · 0,92 · 0,17 · 0,40 · 0,34 · 0,67 · 0,31 · 0,60 · 0,28.

**Regeln Country.** Gewichte der Spielarten: `honkyTonk` 0,3, `countryRock` 0,25, `withKick` 0,2, `boomChick` 0,15, `train` 0,1. Mit `straight` ohne die erste, mit `swing` nur die erste. `swung` = `honkyTonk`.

| | `honkyTonk` | `countryRock` | `withKick` | `boomChick` | `train` |
|---|---|---|---|---|---|
| Kick | `{0,8}` | Hauptmuster des Songs `{0,6,8}` 5, `{0,8,10}` 4, `{0,8,10,14}` 3; je Takt mit 0,7 dieses, sonst `{0,8}` | `{0,6,8}` | `{0,8}`, in 45 % der Songs im zweiten Takt dazu 6 | `{0,4,8,12}` |
| Snare | 4, 12 | 4, 12 | 4, 12 | 4, 12 | `{2,6,10,14}`, `ghosts` auf den zwölf anderen Feldern |
| Bass | Strophe `r` auf 0, `5` auf 8; Refrain Viertel, je Takt eine Linie: `r 3 5 3` 5, `r 3 5 6` 4, `r r r r` 4, `r 3 5 r` 3 | alle Achtel `r`; mit 0,6 ein Ton neben der Eins `5` (0,6) oder `3` | Kick, dazu je Song 12 oder 14; auf 8 mit 0,4 `5`, der letzte mit 0,6 `5` | `r` auf 0, auf 8 je Song zur Hälfte `5`, sonst `r` | `r 5 r 5` in Vierteln |
| Länge des Bass | 0,92 | 0,75 | 0,92 | 0,92 | 0,92 |
| Gitarre, Strophe | `low` 0 `r`, 8 `5`; Akkord 4, 12 | 0 und `more(4, 5)` weitere nach Raster A | 0 und `more(1, 2)` ab Feld 6 nach Raster B | wie Honky-Tonk, dazu `more(0, 1)` leichte nach Raster C | `low` 0, 8 `r`, 4, 12 `5`; Akkord 2, 6, 10, 14 |
| Gitarre, Refrain | Akkorde 0, 4, 8, 12, dazu `more(0, 2)` leichte nach Raster D | Schläge der Strophe, dazu 4 und 12; dann auffüllen auf sechs oder, wenn sie schon sechs hat, um einen; mit Chance `C` einer mehr | 0, 4, 12 und auffüllen auf sechs, mit Chance `C` sieben | wie Strophe, mit `more(1, 3)` leichten | wie Strophe |
| `strong` | Strophe 4, 12; Refrain 4, 12 | Strophe 0; Refrain 4, 12 | Strophe 0; Refrain 4, 12 | 4, 12 | Refrain 2, 6, 10, 14, Strophe keiner |

- **Bridge** spielt wie die Strophe mit eigenen Würfen. Bei `countryRock` und `withKick` ist das Schlagmuster der Gitarre in 60 % der Songs in beiden Takten gleich (ein Wurf je Song).
- **Raster**, Achtel 2 bis 14: A 0,52 · 0,76 · 0,70 · 0,78 · 0,67 · 0,77 · 0,70. B 0,53 · 0,62 · 0,68 · 0,59 · 0,62 · 0,58 · 0,54. C (nur 2, 6, 10, 14) 0,53 · 0,60 · 0,59 · 0,53. D (nur 2, 6, 10, 14) 0,34 · 0,54 · 0,52 · 0,48.
- **Becken:** `hat` auf Achteln, über 180 BPM auf Vierteln; im Zug keine. Die Ride im Refrain macht wie heute die Artikulation.
- **Läufe:** vor einem Wechsel des Grundtons, Fork `approach:<Teil>:<Takt>`: Honky-Tonk mit 0,5 (`w2` auf 8, `w1` auf 12; bei einem Halbtakt-Akkord nur `w1`), sonst mit 0,2 ein Ton (`countryRock` und `withKick`: der letzte Ton des Takts wird `w1`; `boomChick`: `w1` kommt auf 12 dazu; `train`: 12 wird `w1`).
- **Dichte und Wiederkehr** wirken wie in Rock auf die leichten Schläge und die eigenen der Gitarre (ein Schlag weniger oder mehr, `moveOwn` mit `0,4 · randomness`). `strong` und `low` bleiben.
- **Halbtakt-Akkord:** Bass `r` und Gitarre schlagen dort an; steht dort ein `low`, wird es `r`.
- **Phrasenende:** `phraseEnds` mit `drumsInside = false`; `bass` und `chords` werden zu niemandem.

Für beide: Die Eins mit Crash verliert wie in Rock ihren Beckenschlag, gezupfte Teile leeren `chords`, `low` und `strong`, eine ausgeschaltete Schicht beendet keine Phrase.

`planKey`: wie `rockPlanKey`; ab `band` 3 dazu, ob das Profil Country gilt, und ob das Tempo über 120 liegt.

- [ ] **Step 1: Write the failing test** — über `VARIANTS`, beide Stile, dazu Country mit `straight` und mit `swing`:
  - `the share of each way`: Varianten 1 bis 200, jeder Anteil höchstens acht Punkte neben der Tabelle, auch mit `straight`; mit `swing` alle 200 `honkyTonk`. `the same way at every tempo`: 40, 121, 181, 200 BPM.
  - `the skank`: in jedem Takt mit Anschlägen stehen `{2,6,10,14}` und keine Zählzeit in `chords`, außer am Phrasenende der Gitarre (ohne 14).
  - `the reggae bass`: fünf bis acht Töne (mit „später Einsatz“ ebenfalls), eine Lücke von mindestens vier Feldern, `oneDrop` mit Ton auf 12, kein Ton länger als zwei Felder; Mittel über 200 Varianten bei `C` 0 / 0,5 / 1: 5 / 6 bis 7 / 8.
  - `the country tables`: je Spielart Kick, Snare, Bassfelder, `low` und `strong` wie oben; außer `BandBar::ghosts` ist jedes Feld gerade.
  - `kick meets bass`: über 200 Varianten Reggae mindestens 65 %, Country mindestens 90 % der Kicks.
  - `cymbals`: verschiedene Felder je Takt · BPM / 240 höchstens 6 bei 40 bis 200 BPM; im Reggae hat der Refrain mehr als die Strophe (bis 120 BPM).
  - `ends`: `fillBeats` nur am Ende eines Teils; im Country ist `end` nie `bass` oder `chords`.
  - `walks`: nur vor einem Wechsel des Grundtons; Anteil über 200 Varianten Honky-Tonk 0,4 bis 0,6, sonst 0,1 bis 0,3.
  - `a returning part`: bei `randomness` 0 gleich, bei 1 ändert sich mindestens ein Ton oder Schlag, Kick und Skank nie.
  - `no plan`: `band` 0, 1, 2 mit denselben Schlagworten; 3/4 und 6/8 mit `band` 3.
  - `session`: Reggae und Country starten, dann je eine Aktion (`toggleTag` für `swing`, `straight`, `ringing`, `plucky`, `driving`; `setTempo` 119 → 121 und 179 → 181): ändert sich der Plan, meldet die Aktion `events` oder `restart`, und `laneKey` ist ein anderer.
- [ ] **Step 2: Run to verify it fails** — Expected: Übersetzungsfehler (`BandWay` fehlt), nach dem Anlegen der Namen rot.
- [ ] **Step 3: Implement** — erst umbenennen und umziehen (Band-Tests unverändert grün, 900 Prüfsummen gleich), dann die neue Datei. `.superpowers/rc-2026-12-24/rules.py` rechnet dieselben Regeln in Python und gibt die Erwartungswerte aus.
- [ ] **Step 4: Run the tests** — Band-Tests, Parität. Expected: grün. `--show reggae 3`, `--show country 5` ansehen: `show` druckt auch `low` (`t`) und Snare.
- [ ] **Step 5: Commit** — `feat(core): the band's plan for reggae and country, in three and five ways`

---

### Task 3: Schlagzeug, Bass und Swing

**Files:**
- Modify: `native/core/src/generator.cpp` (`playDrums`, `playBass` und sein Aufruf, `buildSong:1066`), `articulation.cpp` (`drumRules`, `bassRules`)
- Test: `native/core/tests/test_band.cpp` (Block „reggae and country rhythm“)

**Interfaces:**
- Consumes: `BandBar::snare`, `hasWay()`, `reggae()`, `BandPlan::swung`, Stufen `w1`, `w2`.
- Produces: `playBass(…, const Track& track)` (letzter Parameter, für die Tonleiter).

- [ ] **Step 1: Write the failing test** — an fertigen Songs, alle Arten von Teilen, Regler `ornaments` 0, 0,5 und 1:
  - `kick and snare are the plan's` außerhalb von Fill und Roll; im Reggae und Country heißt die Snare `sideStick`, im Zug `snare` mit vier betonten und zwölf leisen (Pegel unter 0,3 vor dem Pegel des Teils) Schlägen je Takt.
  - `cymbals`: im Reggae spielt auch der Refrain `hat` und kein `ride` oder `hatPedal`; im Zug kein Becken außer dem Crash am Teilanfang; im Country-Refrain `ride`.
  - `the bass keeps the plan's lengths`: Reggae im Median 0,55 bis 0,75 des Wegs zum nächsten Ton, Country mindestens 0,7; kein Ton klingt über einen Akkordwechsel; kein Ton und kein Dead Note außerhalb des Plans.
  - `a walk`: `w1` liegt einen oder zwei Halbtöne neben dem nächsten Grundton, `w2` weiter weg auf derselben Seite, beide in der Tonleiter und zwischen MIDI 28 und 52.
  - `the shuffle`: Varianten mit `honkyTonk` ohne Schlagwort haben das „Und“ auf 0,6 bis 0,7 des Schlags, die vier geraden auf 0,45 bis 0,55; mit `straight` keine der 200 Varianten geswingt.
- [ ] **Step 2: Run to verify it fails** — Expected: rot in jedem der fünf Punkte.
- [ ] **Step 3: Implement** — `playDrums` nimmt `plan->snare` statt `BACKBEAT`. `buildSong`: `b.shuffle = setup.band.swung ? 0.9 : params.shuffle` (0,9 wie das Schlagwort „Swing“). `w1`/`w2`: die Tonleiter der Tonart (`generator.cpp:908`) von der Seite, auf der der jetzige Grundton liegt; fiele ein Ton unter 28, von oben. `drumRules`: mit Plan kein Tausch zu `ride` im Reggae, im Zug kein `sideStick`. `bassRules`: `rings` gilt für jeden Plan mit Spielart, dann kein Legato und keine zusätzliche Annäherung.
- [ ] **Step 4: Run the tests** — Band-Tests, Parität, 900 Prüfsummen. Expected: grün und gleich.
- [ ] **Step 5: Commit** — `feat(core): drums and bass play reggae and country by the plan; honky-tonk swings, the bass walks into the next chord`

---

### Task 4: Gitarre und Tasten

**Files:**
- Modify: `native/core/src/generator.cpp` (`playChords`), `articulation_harmony.cpp` (`chordRules`)
- Test: `native/core/tests/test_band.cpp` (Block „reggae and country guitar“)

**Interfaces:**
- Consumes: `BandBar::chords`, `low`, `strong`, `stressed()`, `reggae()`.

- [ ] **Step 1: Write the failing test** — mit `guitar`, `muted`, `steel`, `epiano`, Orgel und Synth:
  - `the skank`: genau drei Töne bei Gitarre und Fülle 0,5, die drei höchsten des Griffs (ein kleinerer Griff ganz), alle abwärts; Länge höchstens 0,55 Felder bei 40, 76 und 200 BPM und bei `ornaments` 0 und 1, auch auf Tasten.
  - `boom-chick`: auf jedem `low` genau ein Ton, der tiefste Grundton des Griffs oder die Quinte darüber; Tasten spielen dort nichts.
  - `rings`: im Country klingt jeder Anschlag bis zum nächsten oder zum Akkordwechsel; `strong` in mindestens 80 % mit dem ganzen Griff, andere in höchstens 50 %.
  - `a half-bar chord` in allen acht Spielarten: Punkt 1 des Review Focus.
  - `picked parts`: gleich wie ohne Plan. `an old song`: Punkt 5 des Review Focus, über `Session`.
  - Fülle 0 und 1: weniger und mehr Töne als bei 0,5, die Anschläge bleiben dieselben.
- [ ] **Step 2: Run to verify it fails** — Expected: rot in Skank, Boom-Chick und Halbtakt-Akkord.
- [ ] **Step 3: Implement** — `playChords`: gespielt werden `chords` und `low`; `low` nimmt den tiefsten Ton des Griffs mit der Tonhöhe des Grundtons, bei `5` dazu die Quinte des Akkords. Reggae: Anteil ganzer Griffe 0, sonst immer die drei höchsten Saiten, Länge ein halbes Feld. `stressed` ersetzt `accent` bei Lautstärke und Griff. `chordRules`: `choke` kürzt mit Plan nicht über die Länge hinaus, betonte Schläge gehen abwärts.
- [ ] **Step 4: Run the tests** — Band-Tests, Parität, 900 Prüfsummen, `btg_engine_tests`. Expected: grün und gleich.
- [ ] **Step 5: Commit** — `feat(core): the reggae guitar plays the skank, the country guitar boom-chick and strummed figures`

---

### Task 5: Messen und Nachstellen

**Files:**
- Modify: nur Gewichte in `band_reggae_country.cpp`
- Neu, nicht im Git: `.superpowers/rc-2026-12-24/after.py`, `messung.md`

- [ ] **Step 1: Noten** — `now.py` und `now2.py` mit dem neuen `probe-after.exe`, je 200 Varianten. Erwartet:

| | Reggae | Country |
|---|---|---|
| Skank auf allen vier „Und“ | mindestens 90 % | – |
| Snare oder Rimshot auf 2 und 4 | mindestens 90 % | mindestens 90 %, ohne Zug |
| Kicks, auf denen der Bass spielt | mindestens 65 % (gerechnet 77) | mindestens 90 % (99) |
| Basstöne je Takt, Strophe | 5 bis 8 (6,5) | – |
| Länge der Basstöne | 0,55 bis 0,75 | mindestens 0,7 |
| Takte mit Sechzehntel-Kick | keine | keine |
| Ähnlichkeit zweier Songs, Kick | höchstens 0,70 (0,65) | höchstens 0,88 (0,82) |
| Ähnlichkeit zweier Songs, Bass | höchstens 0,60 (0,51) | höchstens 0,82 (0,65) |
| Ähnlichkeit zweier Songs, Gitarre | keine Vorgabe | höchstens 0,85 (0,80) |
| Beckenschläge je Sekunde | nie über 6 | nie über 6 |
| Takte mit Drum-Fill | höchstens 10 % (9,1) | höchstens 10 % (7,6) |

- [ ] **Step 2: Klang** — je Spielart eine Variante, vorher und nachher mit den NAM-Profilen des Nutzers (`steps-nam`, erster Schritt `setNamLibrary`), Spuren einzeln. `highs-nam.py`: Pegel über 2 kHz im Refrain höchstens 0,5 dB mehr. `clicks.py`: keine Sprünge im Bass. Skank: Pegel der Gitarre zwischen den Schlägen mindestens 20 dB unter dem Schlag, sonst klingt er nach.
- [ ] **Step 3: Nachstellen** — nur Gewichte und Pegel, höchstens drei Runden; was danach fehlt, steht mit Zahl im Bericht. Tests danach noch einmal.
- [ ] **Step 4: Commit** — `tune(core): weights of the plan for reggae and country after measuring 200 variants each`

---

### Task 6: Texte, Dokumente, Tests, Hörpaare, Gegenprüfung

**Files:**
- Modify: `native/app/ui/i18n/de.js:555-556`, `en.js:555-556`, `native/PROTOKOLL.md` (Zeilen 61, 66, 67, 74, 121, 246, 397 bis 404), `native/UEBERGABE.md`

- [ ] **Step 1: Texte** — `hint.formPauses`, `hint.formRandomness`: „In Funk, Blues, Rock, Hardrock, Pop-Punk, Reggae und Country …“ / „In funk, blues, rock, hard rock, pop-punk, reggae and country …“. PROTOKOLL: `band` 3, `planKey`, welche Schlagworte und Tempi die Noten erneuern. UEBERGABE: Stand, Setzungen, offene Punkte.
- [ ] **Step 2: Alle Tests** — ctest in zwei Teilen gleichzeitig, `npm test`, Klangvergleiche mit `xargs -P 4`, dann alle Oberflächentests im Hintergrund. Expected: grün; geänderte Klangvergleiche und eingefrorene Werte nur in Fällen mit Reggae oder Country, angenommen wie in Task 1, Step 5. Ausfälle mit Namen nennen.
- [ ] **Step 3: Commit** — `docs: the band's plan in reggae and country in the protocol, the hints and the handover`
- [ ] **Step 4: Gegenprüfung** — ein unabhängiger Prüfer liest den ganzen Zweig gegen Entwurf, Plan und Review Focus. Schwere und wichtige Funde in einem Durchgang beheben, jeder mit einem Test, der vorher rot war.
- [ ] **Step 5: Hörpaare** — `pairs.py` aus `.superpowers/rock-2026-12-24` anpassen: acht Paare, eines je Spielart, vorher (`develop`) gegen nachher, gleiche Variante, gleiches Tempo, gleich laut (höchstens 0,5 LU Unterschied), mit den NAM-Profilen, vorher auf Knackser gemessen. Dazu `ab-open.cmd` für den Doppelklick.
- [ ] **Step 6: Bericht** — was gebaut ist, Messwerte gegen Ziele, alle Setzungen mit ihren Kosten, zurückgestellte Kleinigkeiten, was nicht geprüft ist. Danach entscheidet der Nutzer über `develop`.
