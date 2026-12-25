# Mehrere Spielarten in Funk und Blues – Bauplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Funk spielt in vier und Blues in fünf Spielarten statt in je einem Rezept, dazu zieht jeder Funk-Song eine von drei Weisen für die Gitarre.

**Architecture:** Ein vierter Planer `planFunkBlues` neben `planRock`, `planReggae`, `planCountry` und `planSoft` füllt dieselben `BandBar`. Neu sind darin nur `line` (Einzeltöne der Gitarre nach Stufen) und `open` (offene Hi-Hat). Rhythmen kommen aus Halbtakt-Zellen, gewichtet nach der Zahl der Künstler, die sie spielen. `band` = `5` schaltet das ein; das alte Rezept in `band.cpp` bleibt für `band` 1 bis 4 unverändert.

**Tech Stack:** C++20-Kern ohne JUCE, eigene Testprogramme, Playwright für die Oberfläche.

**Spec:** `docs/superpowers/specs/2026-12-25-band-funk-blues-spielarten-design.md`, freigegeben am 2026-12-25.

## Global Constraints

- Gespeicherte Songs behalten ihre Noten: ohne `band` = `5` ändert sich nichts, auch nicht in den sieben anderen Stilen (900 Prüfsummen, eingefrorene Werte).
- Nur 4/4 mit geradem Raster (`grooveIdFor` = `straight`). Andere Taktarten spielen wie bisher ohne Plan.
- Die Spielart folgt nur aus Variante, Stil und den Schlagworten „Swing“ und „gerade“, nie aus dem Tempo.
- Becken höchstens 6 Schläge je Sekunde. In Riff und Boogie keine Triole und kein Swing.
- Tasten und Pad behalten ihre Spielweisen (`keys.cpp`). Keine neuen Bedienelemente, keine neuen Aufnahmen, Lead und Percussion wie bisher.
- Aus den gezählten Songs kommen nur abgeleitete Regeln in die App. Keine Zelle unten stammt von weniger als zwei Künstlern.

## Review Focus

1. **Schlagworte, die den Stil oder die Spielart umschalten** („Swing“, „gerade“, „funky“, „sanft“, „rund“, „treibend“, auch zwei zugleich): Noten, Spuren und Engine erfahren es sofort. Test in Task 1.
2. **Alter Blues mit `band` 1:** behält seine Noten bei Instrument- und Tempowechsel; „neue Variante“ behält „Swing“ und zieht nur aus den drei geswingten. Test in Task 1.
3. **Halbtakt-Akkord auf einer Lücke** von Riff, Linie, Zwölfachtel oder Walking: Bass und Gitarre spielen den neuen Akkord an seinem Anfang, und kein Ton des alten klingt hinüber. Test in Task 2 bis 4.
4. **Tempo an den Schwellen** (120/121 beim Zwölfachtel, 180/181, Sechzehntel der Funk-Hi-Hat): Spielart und Figur bleiben, nur die Becken werden dünner. Test in Task 2.
5. **Gitarre spielt nur Einzeltöne, der Teil ist aber auf „zupfen“ gestellt, die Akkorde spielt ein Tasteninstrument oder Verzierungen stehen auf 0:** kein leerer Takt, keine Linie im Tasteninstrument, keine Abdämpfung bei 0. Test in Task 4.

## Vorab gerechnet

Mit dem Zufallsgenerator der App an den Formen von je 200 Varianten:

| | Funk heute | gerechnet | Ziel | Blues heute | gerechnet | Ziel |
|---|---|---|---|---|---|---|
| Ähnlichkeit zweier Songs, Kick | 0,86 | 0,66 | 0,70 | 0,91 | 0,66 | 0,80 |
| Ähnlichkeit zweier Songs, Bass | 0,75 | 0,56 | 0,60 | 0,97 | 0,75 | 0,80 |
| Ähnlichkeit zweier Songs, Gitarre | 0,43 | 0,26 | 0,40 | 0,97 | 0,77 | 0,80 (Entwurf 0,70) |
| Basstöne je Takt, untere und obere 10 % | 4,9 / 5,6 | 4,0 / 8,1 | ≤ 4 / ≥ 7,5 | 6,0 / 6,7 | 4,0 / 7,6 | ≤ 4,5 / ≥ 7,5 |
| Kicks mit Basston (Median) | 97 % | 78 % | ≥ 75 % | 93 % | 93 %, Riff 75 % | ≥ 90 %, Riff ≥ 75 % |
| Songs mit Kick auf jedem Viertel | 0 | 26 % | 17 bis 33 % | 0 | 8 % | 5 bis 15 % |
| Beckenschläge je Sekunde, höchstens | 5 | 5,8 | 6 | 2,9 | 4,4 | 6 |

Anteile in diesen 200 Varianten: Synkopen 31, Dicht 28, Disco 26, Lücke 15; Shuffle 23, Walking 20, Zwölfachtel 15, Riff 26, Boogie 15; Schrubben 32, Stiche 35, Linie 32 Prozent. Alle liegen höchstens 7 Punkte neben der Tabelle.

**Geändert gegenüber dem Entwurf:**

1. **Das Ziel für die Blues-Gitarre liegt bei 0,80 statt 0,70.** Boogie und Akkorde auf 2 und 4 sind sich im Rhythmus ähnlich. Eine dritte Begleitweise änderte den Wert nicht. Echte Songs liegen bei 0,56.
2. **Funk-Refrain:** Der erste Takt behält den Bassrhythmus der Strophe mit eigenen Tönen, der zweite ist neu. Mit ganz eigener Figur lag der Bass bei 0,63 bis 0,67.
3. **Mit festem „Swing“** ähneln sich zwei Blues im Bassrhythmus weiter zu 0,97 und in der Gitarre zu 0,79. Sie unterscheiden sich dann in Tonfolge, Dichte, Kick und Becken. Mit „gerade“: 0,80 und 0,83.
4. **Funk-Refrain bleibt auf der Hi-Hat.** Heute wechselt er auf die Ride; mit Sechzehnteln und offener Hi-Hat passt das nicht. Der Blues wechselt weiter.
5. **Der gebrochene Zwölfachtel-Refrain** gilt nur ohne eigenen Anschlag des Teils. „Schlagen“ spielt lange Akkorde, „zupfen“ das bisherige Muster.
6. **„Swing“ ergibt immer Blues**, wie heute, auch neben „funky“ oder „treibend“. Die Ausnahmen des Entwurfs gelten nur für die Erkennung an „sanft“ und „rund“; sonst entstünde geswingter Rock ohne passenden Plan.

## Dateien

| Datei | Aufgabe |
|---|---|
| `native/core/src/band_funk_blues.cpp` (neu) | `planFunkBlues`, Zellen, Tonfolgen |
| `native/core/src/band.h`, `band_internal.h`, `band.cpp` | Spielarten, `line`, `open`, Weiche in `planBand` |
| `native/core/src/band_rock.cpp:119` | `planKey` |
| `native/core/src/articulation.cpp`, `articulation_harmony.cpp` | Stilerkennung, Refrain-Becken, Linie |
| `native/core/src/generator.cpp`, `keys.cpp` | Spieler |
| `native/core/src/track.cpp:406`, `profiles.cpp:383`, `native/core/data/music.json` | Feld `band`, Stile |
| `native/core/tests/test_logic.cpp`, `test_band.cpp` | Tests |

---

### Task 1: `band` = `5`, Stile, Schlagworte, Tempo

**Files:**
- Modify: `native/core/data/music.json` (funk, blues), `track.cpp:406`, `profiles.cpp:383`, `articulation.cpp:51` (`profileOf`), `band_rock.cpp:119` (`planKey`)
- Test: `native/core/tests/test_logic.cpp` („band field“)

**Interfaces:**
- Produces: `profileOf` gibt ab `band` 5 nach `softMood` und vor der Country-Regel `"shuffle"` zurück, wenn „swing“ gesetzt ist, oder wenn `chordSound` „mellow“ oder `bassSound` „round“ gesetzt ist und weder „funky“, „driving“, „halftime“ noch „dreamy“ oder „psychedelic“. `planKey` enthält ab `band` 5 zusätzlich: „swing“, „straight“, „mellow“, „round“ und `std::clamp(int(1440 / bpm) - 8, 0, 6)` (Platz für Sechzehntel der Hi-Hat). „fast“ über 120 BPM gibt es schon.

- [ ] **Step 1: Alten Stand sichern** — `btg_core.lib` von `develop` und `same.cpp` nach `.superpowers/fb-2026-12-25/same/`; `tracks.jsonl` neu ziehen: 900 zufällige Songs mit `band` fehlend und 1 bis 4 und Schlagworten aller Stile; `before.txt` mit dem alten Kern.
- [ ] **Step 2: Write the failing tests**
  - `band` 5 ist gültig, 6 gibt `badBand` (Track und Profil).
  - `setStyle` und `newVariant` setzen in `funk` und `blues` `band` 5, in den übrigen sieben Stilen den bisherigen Wert. Der Startsong hat `band` 5.
  - Neu gewählter Blues hat `tags.rhythm` = `[]`; `newVariant` auf einem Blues mit `band` 1 und „swing“ setzt `band` 5 und behält „swing“; `setVoice` und `setBpm` lassen `band` 1 und alle Noten, wie sie heute sind.
  - `profileOf` bei `band` 5: „mellow“ allein, „round“ allein → `shuffle`, je mit „driving“ oder „halftime“ nicht, mit „funky“ → `funk`; „swing“ → `shuffle`, auch mit „driving“, „funky“ oder „plucky“; „mellow“ + „plucky“ → `shuffle`; dieselben Songs mit `band` 4 → wie heute.
  - `toggleTag` von „swing“, „straight“, „mellow“, „round“, „funky“, „driving“ in einem Blues mit `band` 5 meldet `events`, und `laneKey` ändert sich; `setBpm` 120 → 121 ebenso, 100 → 101 im Blues nicht.
  - „Überrasch mich“ mit `tempo` 0 und 1: Funk 92 und 120, Blues 70 und 130.
- [ ] **Step 3: Run to verify it fails** — `btg_logic_tests`, rot in diesen Punkten.
- [ ] **Step 4: Implement** — `music.json`: funk `"tempo": [92, 120], "band": 5`; blues `"tempo": [70, 130], "band": 5`, `tags.rhythm` leer. Bis Task 2 spielen beide ihr altes Rezept.
- [ ] **Step 5: Run the tests** — `.superpowers/werkzeug/t1.sh` grün, 900 Prüfsummen gleich, eingefrorene Werte nur in Fällen mit Funk, Blues oder dem Startsong anders (`frozen.py`).
- [ ] **Step 6: Commit** — `feat(core): funk and blues ask for several ways of playing`

### Task 2: Der Plan

**Files:**
- Create: `native/core/src/band_funk_blues.cpp`
- Modify: `band.h`, `band_internal.h`, `band.cpp` (`planBand`), `native/core/CMakeLists.txt`
- Test: `native/core/tests/test_band.cpp` (neuer Block „funk blues plan“)

**Interfaces:**
- Produces in `band.h`:
  - `BandWay::{syncopated, busy, discoFunk, sparse, shuffle, walking, twelve, bluesRiff, boogie}` hinter `floating`
  - `bool BandBar::funk() const` (syncopated bis sparse), `bool BandBar::blues() const` (shuffle bis boogie); `soft()` endet bei `floating`; `stressed()` liest auch hier `strong`
  - `std::vector<BassStep> BandBar::line;` Einzeltöne der Gitarre nach Stufe; wo sie steht, ist `chords` leer (außer am Phrasenende)
  - `std::vector<int> BandBar::open;` Schritte aus `cymbals`, auf denen die Hi-Hat offen ist
- Produces in `band_internal.h`: `void planFunkBlues(BandPlan&, const Track&, const std::vector<Bar>&, const std::vector<Section>&, const Params&, const Rng&);`, aufgerufen von `planBand` ab `band` 5 bei Profil `funk` und `shuffle`.

**Regeln.** Schritte 0 bis 15, `C` = Komplexität, `more(a, b, C)` wie in `band_internal.h`. Ziehungen je Song aus `fork("way")`, `"guitar"`, `"song"`, `"kick"`, `"cymbal"`, je Figur aus `fork("0")` bis `fork("2")`. Eine **Zelle** ist ein halber Takt aus acht Sechzehnteln; ein Takt ist je eine gewichtete Zelle für vorn und hinten.

| Spielart | Anteil | Kick | Bass, Töne je Takt | Basslänge |
|---|---|---|---|---|
| syncopated | 0,35 | Zellen, 3 bis 4 | Zellen, 5 bis 6 | 0,75 |
| busy | 0,25 | Zellen, 3 bis 5 | Zellen, 7 bis 9 | 0,67 |
| discoFunk | 0,25 | 0 4 8 12 | Zellen, 6 bis 8 | 0,70 |
| sparse | 0,15 | Zellen, 2 bis 3 | Zellen, 3 bis 4 | 0,80 |
| shuffle | 0,30 | 0 4 8 12: 0,3 · 0 8: 0,35 · 0 8 14: 0,2 · 0 6 8: 0,15 | Linie, alle Achtel | 0,68 |
| walking | 0,15 | 0 8: 0,6 · 0 8 14: 0,25 · 0 6 8: 0,15 | Linie, Viertel; in jedem zweiten Song im zweiten Takt dazu 14 (Ton der 4) | 0,86 |
| twelve | 0,15 | 0 2 6 8 10 14: 0,5 · 0 6 8 14: 0,25 · 0 8 14: 0,25 | Linie, in 6 von 10 Songs alle Achtel, sonst Viertel und 14 (Ton der 4) | 0,88 |
| bluesRiff | 0,25 | Zellen, 2 bis 4 | Zellen, 4 bis 6, eine Lücke von mindestens 4 Schritten | 0,73 |
| boogie | 0,15 | 0 8 10: 0,4 · 0 8 10 14: 0,3 · 0 2 8 10: 0,3 | Linie, alle Achtel | 0,92 |

- **Schlagworte:** „swing“ lässt nur shuffle, walking, twelve zu, „straight“ nur bluesRiff und boogie, im selben Verhältnis; mit beiden gilt „swing“. `plan.swung` in den drei ersten.
- **Kick:** Zellen neu ziehen, bis die Zahl passt; der zweite Takt gleicht zu 0,5 dem ersten. syncopated, busy und sparse ziehen den zweiten Takt im Refrain neu.
- **Bass aus Zellen:** neu ziehen, bis die Zahl `more(von, bis, C)` passt und höchstens ein Kick ohne Basston bleibt. Der zweite Takt gleicht zu 0,5 (Riff 0,45) dem ersten, wenn auch dort höchstens ein Kick fehlt. Funk-Refrain: erster Takt mit den Schritten der Strophe. bluesRiff: derselbe Riff in allen Figuren.
- **Stufen:** Auf 0 „r“, danach nach der Folge unten. discoFunk in jedem dritten Song: „r“ auf dem Schlag, „o“ dazwischen. Eine Linie ist eine der vier `BLUES_LINES`, ein Ton je Viertel, bei Achteln doppelt; walking nimmt statt der zweiten die erste. Neuer Akkord im Takt davor: der erste Ton ist „r“.
- **Länge:** bis zum nächsten Ton, höchstens 4 Schritte (sparse 6), mal Basslänge, nie über `changeStep`.
- **Gitarre im Funk** (je Song): Schrubben 0,35, Stiche 0,35, Linie 0,30.
  - Schrubben: Zellen, `more(6, 8, C)`, Refrain einer mehr; zweiter Takt zu 0,6 gleich; `chucks` wie heute.
  - Linie: Zellen, `more(6, 7, C)`; zweiter Takt zu 0,3 gleich; Stufen nach ihrer Folge; alle Schritte auch in `muted`; keine `chucks`.
  - Beide ziehen zweimal und nehmen die Figur, die seltener mit dem Bass zusammenfällt.
  - Stiche: 0, der gemeinsame versetzte Schlag und 2 eigene, im Refrain 3, nach `FUNK_GUITAR`, wo der Bass ruht; ohne gemeinsamen einer mehr.
- **Gitarre im Blues** (eigene Schläge auf den „Und“ 2, 6, 10, 14):

| Spielart | Strophe, Bridge | Refrain |
|---|---|---|
| shuffle | `boogie`; in jedem zweiten Song alle Achtel, sonst Viertel und 1 bis 3 eigene | 4 12 und 1 bis 3 eigene |
| walking | 4 12, `stopped`, dazu 0 bis 1 | Viertel, `stopped`, dazu 0 bis 2 |
| twelve | 0 8 | in jedem zweiten Song `picks` auf 0 1 2 4 5 6 8 9 10 12 13 14, Töne 0 1 2 3 2 1 (0,6) oder 0 2 3 1 3 2 (0,4) je halbem Takt, über 120 BPM ohne 1 5 9 13; sonst 0 8 und ein Schlag auf 6 oder 14 |
| bluesRiff | in jedem dritten Song `line` = Bass; sonst Zellen, 4 bis 5 Schläge, zweiter Takt zu 0,5 gleich | Schläge der Strophe und 1 bis 2 mehr nach Gewicht (2: 0,6, 4: 1, 6: 0,8, 8: 1,1, 10: 0,7, 12: 1, 14: 0,8) |
| boogie | `boogie` wie shuffle | `boogie`, alle Achtel |

- **`shared`:** 0 und je Takt ein versetzter Kick, den auch der Bass spielt; discoFunk und shuffle mit vier Kicks: alle Viertel. **`strong`:** im Funk `shared`; Blues 4 12 in shuffle- und boogie-Refrain und walking, 0 8 in twelve, sonst `shared`; dazu `changeStep`.
- **Becken:** Hi-Hat in Achteln, über 180 BPM Viertel. Funk: im Refrain vier Sechzehntel dazu, in jedem dritten Song überall vier, zusammen höchstens 6 (Reihenfolge 15, 7, 3, 11, 13, 5) und nie über `floor(1440 / bpm)` je Takt. discoFunk in jedem dritten Song `open` auf 2 6 10 14. shuffle und walking in jedem dritten Song durchgehend „ride“. twelve: 4k, 4k+1, 4k+2, über 120 BPM ohne 4k+1.
- **Geister der Snare:** im Funk und in den geswingten wie heute, in bluesRiff und boogie keine.
- **Dichte:** über 0,5 ein freier Ton mehr, unter −0,4 einer weniger, der nicht auf einer Kick liegt (Bass aus Zellen und eigene Schläge der Gitarre; freie Töne im Funk nach `FUNK_BASS`, im Riff nach den Gewichten seines Refrains, in discoFunk keine). Basslinien und die Kick bleiben. **Kehrt ein Teil wieder:** eigene Schläge wandern mit 0,4 · Zufall (`moveOwn`), im Bass aus Zellen tauscht mit derselben Chance ein Ton den Platz.
- **Halbtakt-Akkord:** Bass „r“ auf `changeStep`, Gitarre dort ein Schlag oder in `line` „r“; fehlt der Schritt in `picks`, wird er eingefügt.
- **Turnaround** in Takt 11 und 12 wie heute, ohne `line`, `picks` und `boogie`. **Phrasenende** nach `phraseEnds`: Bass im Funk 13 „5“, 14 „b7“, 15 „ap“, geswingt 12 „5“, 13 „6“, 14 „ap“, gerade 12 „5“, 14 „ap“; Akkorde im Funk 13 14 15, geswingt 12 13 14, gerade 12 14. Danach `onlyWhoPlays`.
- **Teil auf „zupfen“ oder „gemischt“, oder „Arpeggio“:** `chords`, `chucks`, `line` und `picks` leer, das bisherige Muster spielt.

**Zellen** (Gewicht = Zahl der Künstler; `v` vordere, `h` hintere Hälfte):

```
Kick syncopated v: X....... 20  X......X 13  X.....X. 11  X.X....X 5  X.X..... 4
Kick syncopated h: X....... 19  X.....X. 7  X.X...X. 6  X.X..... 5  X......X 3
Kick busy v: X....... 15  X.X..... 6  X......X 6  X..X..X. 5  X.....X. 4
Kick busy h: X....... 14  X.X..... 7  X.X...X. 5  X.....X. 3  X.X....X 3
Kick sparse v: X....... 7  X.....X. 4  X......X 4
Kick sparse h: X....... 8  X.X..... 3
Kick bluesRiff v: X....... 13  X.....X. 8  X...X... 5  X.X..... 2  X.X...X. 2
Kick bluesRiff h: ........ 10  X....... 7  X...X... 6  X.X...X. 6  X.X..... 4  ..X..... 4  ..X...X. 3
Bass sparse v: X.....X. 6  X....... 6  X......X 6  X..X..X. 3
Bass sparse h: X....... 7  X...X... 5  ........ 4  X......X 3  ..X.X... 2  ......X. 2
Bass syncopated v: X.....X. 11  X......X 11  X...X... 9  X.X.X.X. 9  X.X..... 7  X...X.X. 6  X...X..X 5  X....... 5  X.X...X. 4  X..X..X. 4  X..XX..X 3  X....XX. 3  X.....XX 3  X.X....X 3
Bass syncopated h: X.X.X.X. 15  ..X.X.X. 8  X....... 6  X.....X. 5  ........ 5  .XX.X.X. 5  X...X.X. 5  X...X... 4  X..XX.X. 4  X..X..X. 4  ..X...X. 4  X.X..... 4  ..X.XXX. 3  X..XX..X 3  X.X...X. 3  X..X.XX. 3
Bass busy v: X.X.X.X. 8  X...X... 5  X.X.X..X 4  X...X..X 4  X......X 4  X.XXX.XX 3  X.X.X.XX 2  XXXXXXXX 2  X...XXXX 2  X..XXXXX 2  X...X.XX 2  X..XX..X 2  X..XX.XX 2  X.XX.XX. 2
Bass busy h: X.X.X.X. 12  XXXXXXXX 3  .XX.XXX. 3  XXX.X.X. 3  X.X.X... 3  .X.XXXXX 3  XXX...X. 2  .XX.X.X. 2  .X.XX.X. 2  .X.X.XXX 2  .XXX.XXX 2  XX.X..X. 2  XXXX.XXX 2  X.X.XXX. 2
Bass discoFunk v: X...X..X 10  X.X.X.X. 8  X...X... 7  X..X..X. 7  X......X 5  X.....X. 4  X..XX.X. 3  X.....XX 3  X.X.X.XX 3  X.XXX.X. 2  X.XXX.XX 2  X...X.X. 2  XXX.X.XX 2
Bass discoFunk h: X.X.X.X. 13  X...X... 6  X..X..X. 6  ..X.X.X. 5  X.X.X.XX 5  X.XXX.X. 4  X...X.X. 4  X.....X. 3  X..XX.X. 3  X.....XX 3  .XX.X.X. 2  X..X..XX 2  X.X..X.. 2
Bass bluesRiff v: X.....X. 11  X.X.X.X. 8  X....... 7  X...X... 4  X.X...X. 3  X.X..... 3  X...X.X. 3
Bass bluesRiff h: ........ 11  X.X.X.X. 10  ..X...X. 8  X...X... 7  X....... 5  X...X.X. 4  ..X.X.X. 4  X.X...X. 3  X.X..... 2
Gitarre Schrubben v: X.X.X.XX 4  X.XX.XX. 4  X....... 4  X.XXX.XX 4  X.XXX.X. 3  XXX.X.X. 3  X..X.XX. 3  X.X.X.X. 2  X...X.XX 2  X...X.X. 2  XX.X..XX 2  X...X... 2  ..X.X.X. 2  X.XX..X. 2  X.X..X.X 2
Gitarre Schrubben h: X.X.X.X. 5  X.XXX.XX 4  X.XX.XX. 3  X.XXXX.. 3  XXX.X.X. 3  XXX.X.XX 3  .XX.X.XX 2  XXX.XXX. 2  ..X...X. 2  XX.X..X. 2  XXXXX... 2  XXXX.XX. 2  .XXXX.XX 2
Gitarre Linie v: X....... 10  XXXX.XXX 4  X.X.X.X. 3  X..X..XX 2  ..XXXX.. 2  X.X.X.XX 2  X.X.XX.X 2  ..XXX.X. 2  .XX..... 2  X..XX..X 2  ..X.X.X. 2  .XXX.XXX 2
Gitarre Linie h: X..X..X. 4  X.X.X.X. 3  XXXX.... 2  XXX.X.X. 2  X...X.X. 2  X.X.X... 2  ..XXXXXX 2  ..XXXX.X 2  X.XXXXXX 2  .X.XXXXX 2  X.XX.XX. 2
Gitarre bluesRiff v: X....... 13  X.X.X.X. 8  X...X... 6  X.....X. 5  X...X.X. 4  ..X...X. 3  ..X.X.X. 3  ....X... 2
Gitarre bluesRiff h: ........ 12  X....... 9  X...X... 8  X.X.X.X. 6  ..X...X. 4  ..X..... 4  ..X.X.X. 4  X...X.X. 3  ....X... 3  X.X.X... 3  X.X...X. 2
```

**Tonfolgen** (von → nach: Gewicht):

| von | Funk-Bass | Riff | Funk-Linie |
|---|---|---|---|
| r | r 56, 5 12, b7 11, o 8, 3 7, 6 6 | r 60, 5 15, b7 13, 3 12 | r 60, b7 16, 5 14, 3 10 |
| 5 | r 30, b7 25, 5 20, 6 15, o 10 | b7 40, 5 20, 6 15, o 15, r 10 | 5 50, r 20, b7 15, 6 15 |
| b7 | b7 35, r 35, 5 15, o 15 | r 35, b7 30, 5 25, 6 10 | b7 50, r 30, 5 10, 6 10 |
| 3 | 5 35, 3 35, r 30 | 5 60, 3 20, b7 20 | 3 50, r 30, 5 20 |
| 6 | 5 40, r 30, 6 30 | 5 55, r 25, b7 20 | 5 50, r 30, b7 20 |
| o | o 30, r 30, b7 20, 5 20 | b7 50, 5 50 | – |

- [ ] **Step 1: Write the failing tests** (je 200 Varianten, Formen wie in „soft plan“)
  - Anteile je Spielart und je Gitarrenweise höchstens 8 Punkte neben der Tabelle; dieselbe Spielart bei 60, 100, 121 und 181 BPM.
  - Kick, Zahl der Basstöne, `strong` und Becken je Spielart wie oben; Snare 4 12; alle Werte aus „Vorab gerechnet“ innerhalb der Ziele.
  - Kein Takt mit Akkorden ist leer; `chords`, `line` und `picks` schließen sich außer am Phrasenende aus.
  - „swing“: nur drei Spielarten, `swung`; „straight“: nur zwei, nicht `swung`, kein ungerader Schritt in Bass, Kick, Gitarre und Becken.
  - `changeStep` 4, 8 und 12 in jeder Spielart: Bass „r“ dort, kein `BassStep` reicht darüber, Gitarre schlägt oder spielt „r“.
  - Zwölftaktige Folge: Takt 11 und 12 in allen fünf Blues-Spielarten gleich dem heutigen Turnaround.
  - `Komplexität`, `Zufall`, Dichte, Pausen je 0 und 1: Kennzeichen der Spielart bleiben (Kick auf jedem Viertel, laufende Viertel, Achtel).
  - Bearbeiten eines Teils ändert die Figur der anderen nicht.
- [ ] **Step 2: Run to verify it fails**
- [ ] **Step 3: Implement `planFunkBlues`**
- [ ] **Step 4: Run the tests** — Block grün; alle übrigen Blöcke unverändert grün, die alten Prüfungen für Funk und Blues laufen mit `band` 1 weiter.
- [ ] **Step 5: Commit** — `feat(core): a plan for funk and blues, four and five ways`

### Task 3: Schlagzeug und Bass spielen ihn

**Files:**
- Modify: `generator.cpp` (`playDrums`, `playBass`), `articulation.cpp:155` (Refrain-Becken), `articulation.cpp:213`
- Test: `test_band.cpp` („funk blues rhythm“)

**Interfaces:**
- Consumes: `BandBar::open`, `funk()`, `blues()`, `BandPlan::swung`.
- Produces: die Umrechnung Stufe → Midi aus `playBass` als `int bassMidi(const Bar& b, const std::string& degree, int step, int lowest)` für „r“, „o“, „3“, „5“, „6“, „b7“, ohne eigene Ziehungen; `playBass` ruft sie auf, seine Noten bleiben gleich.

Regeln: `open` spielt „openHat“ mit 0,5. Ungerade Schritte der Funk-Hi-Hat bekommen 0,5 statt 0,7 der Stärke. Der zweite Kick im Fill liegt im Funk auf dem letzten Sechzehntel, im Blues auf der letzten Achtel. Der Wechsel auf die Ride im Refrain entfällt bei `funk()`. Basslängen kommen aus dem Plan; `drumRules` und `bassRules` behandeln die Spielarten wie die der anderen Stile (`hasWay`).

- [ ] **Step 1: Write the failing tests** — gespielte Kicks, Snares, Becken und Basstöne sind je Takt die des Plans; Triolen liegen bei „swung“ auf Drittel des Viertels (± Streuung), in den geraden Spielarten kein Schlag dort; Becken je Sekunde ≤ 6 bei 60 bis 200 BPM; Basslänge je Spielart im Median ± 0,03 wie in der Tabelle; kein Basston klingt über einen Akkordwechsel; Refrain im Funk ohne „ride“, im Shuffle mit; Fill in jeder Spielart.
- [ ] **Step 2: Run to verify it fails**
- [ ] **Step 3: Implement**
- [ ] **Step 4: Run the tests** — `t1.sh`, 900 Prüfsummen gleich.
- [ ] **Step 5: Commit** — `feat(core): drums and bass play the ways of funk and blues`

### Task 4: Gitarre spielt ihn, Tasten passen dazu

**Files:**
- Modify: `generator.cpp:543-660` (`playChords`), `articulation_harmony.cpp:98-184`, `keys.cpp:36` (`styleOf`)
- Test: `test_band.cpp` („funk blues guitar“)

**Interfaces:**
- Consumes: `BandBar::line`, `picks`, `bassMidi`.
- Produces: keine neuen Namen.

Regeln:
- **`line`:** ein Ton je Schritt, bis zum nächsten Ton, höchstens 2 Schritte im Funk, im Riff wie der Bass. Funk: Stufe über dem klingenden Akkord, in das Fenster 52 bis 63 gelegt; Riff: `bassMidi` + 12. Anschlag und Zusammenlegung wie bei `low`. Nur Gitarren; Tasteninstrumente spielen ihren eigenen Plan.
- **`picks`** gelten für jede Spielart, nicht nur `soft()`: die vier Töne der Gitarre wie dort.
- **Griffe:** ganze Griffe auf `stressed` und `changeStep`, sonst nach `Comping` und „Fülle“.
- **Artikulation:** Ein Takt mit `line` zählt nicht als gezupft (`articulation_harmony.cpp:98`), bekommt keinen Choke und keine Schlagrichtung; `muted` wird nach „Verzierungen“ zu „palmMute“ wie im Rock.
- **`styleOf`:** `funk()` → `Style::funk`, `blues()` → `Style::blues`, vor allen anderen Abfragen.
- **Regler „Fülle“:** bleibt bedienbar, auch wenn die Gitarre fast nur eine Linie spielt. Er wirkt dann nur auf die Akkorde am Phrasenende und im Turnaround; das steht im Bericht.

- [ ] **Step 1: Write the failing tests**
  - Gespielte Schritte sind die des Plans, je Spielart und Gitarrenweise, mit jeder Gitarrenstimme.
  - Linie: jeder Ton ist Grundton, Terz, Quinte, Sexte oder Septime des klingenden Akkords und liegt in 52 bis 63; Riff eine Oktave über dem Bass im selben Takt.
  - E-Piano, Orgel und Synth spielen in jeder Spielart ihren Plan (kein Takt leer, keine Linie); Bass und Schlagzeug sind mit jedem Akkordinstrument gleich.
  - Teil auf „zupfen“, „gemischt“, „schlagen“ und mit „Arpeggio“ in jeder Spielart: nie leer, bei „schlagen“ keine `picks`.
  - Halbtakt-Akkord auf 4, 8 und 12 in `line`, `picks`, Boogie und Walking: die Gitarre spielt ihn an seinem Anfang, kein Ton des alten klingt hinüber.
  - Verzierungen 0: kein „palmMute“, keine `chucks`; „Fülle“ 0 und 1.
- [ ] **Step 2: Run to verify it fails**
- [ ] **Step 3: Implement**
- [ ] **Step 4: Run the tests** — `t1.sh`, 900 Prüfsummen gleich, eingefrorene Werte wie in Task 1.
- [ ] **Step 5: Commit** — `feat(core): the guitar scratches, stabs and plays lines in funk and riffs in blues`

### Task 5: Messen und abstimmen

- [ ] **Step 1: Noten** — 200 Varianten je Stil durch die fertige App-Logik, Tabelle „Vorab gerechnet“ mit den gespielten Noten. Expected: alle Ziele erreicht.
- [ ] **Step 2: Klang** — je Spielart ein Song vorher und nachher mit `store-nam` (in `<prefix>.state.json` prüfen, dass `amps.*.nam` gesetzt ist). Expected: Akkorde und Bass höchstens 2 LU anders als vorher, Refrain über 2 kHz höchstens 0,5 dB heller, Einzeltöne der Gitarre höchstens 3 LU leiser als ihre Akkorde, Bass ohne Sprünge über 0,1.
- [ ] **Step 3: Pegel anpassen**, wo Step 2 verfehlt ist, mit einer Prüfung in `test_band.cpp`. **Commit** — `tune(core): levels of the ways in funk and blues`, nur wenn sich etwas ändert.

### Task 6: Texte, alle Tests, Gegenprüfung, Hörpaare

- [ ] **Step 1: Texte** — `style.funk.hint`, `style.blues.hint` in `native/app/ui/i18n/{de,en}.js` prüfen; `native/PROTOKOLL.md` (`band` 5), `native/UEBERGABE.md`.
- [ ] **Step 2: Alle Tests** — `.superpowers/werkzeug/all.sh <Ordner>`, alles grün; die App erscheint dabei nicht auf dem Bildschirm.
- [ ] **Step 3: Commit** — `docs: the ways of funk and blues in the protocol and the handover`
- [ ] **Step 4: Gegenprüfung** — unabhängig, ganzer Zweig, mit „Review Focus“; ein Durchgang Korrekturen, je Befund erst ein roter Test.
- [ ] **Step 5: Neun Hörpaare**, eines je Spielart, vorher `develop` (`c1caf41`), nachher dieser Zweig; gleiche Lautheit (≤ 0,5 LU), mit den NAM-Profilen des Nutzers; `ab-open.cmd` zum Doppelklicken. Die drei Gitarrenweisen kommen in den vier Funk-Paaren alle vor.
- [ ] **Step 6: Bericht** — was sich ändert, Messwerte, eigene Entscheidungen, was offen ist. Kein Merge und kein Push ohne Auftrag.
