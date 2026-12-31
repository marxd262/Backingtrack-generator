# Schnittstelle des Backingtrack-Generators

## Stand und Orte im Kern

Die JavaScript-Schnittstelle (der Einstieg `src/index.js`, gedacht für die Lern-App Interactive Scales) endete mit der Web-Version; deren letzter Stand ist der Tag `web-final`, dort steht auch die frühere Fassung dieses Dokuments (`git show web-final:docs/interface.md`). Der Generator ist der C++-Kern `native/core` (C++20, ohne JUCE). Eine Einbettung in eine Webseite ginge über einen späteren WebAssembly-Build des Kerns; den gibt es noch nicht, und dieses Dokument beschreibt dafür keine Schnittstelle.

Was bleibt, sind die **Daten**: der Track als Eingabe, der Ereignisstrom, die Akkordfolge, die Prüfcodes, Schlagworte, Stimmen und Profile. Es sind dieselben Daten, die der Kern nimmt und gibt. Wo er sie nimmt und gibt:

| Was | Wo im Kern |
| --- | --- |
| Ereignisstrom, Song, Takt-Anfang, Spur-Schlüssel | `native/core/include/btg/generator.h`: `buildEvents`, `buildSong`, `eventsJson`, `barStart`, `laneKey` (Text in, Ereignisse oder Text aus) |
| Track normieren und prüfen | `native/core/include/btg/track.h`: `normalizeTrack`, `validateTrack` (Text in, Text aus, werfen nie) |
| Sample-Packs lesen | `native/core/include/btg/pack.h`: `loadPack`, `loadPackFiles` (Format: `docs/PACK_FORMAT.md`) |
| Wiedergabe | `native/core/include/btg/engine.h`: `Engine` (`setTrack`, `setVoices`, `setTuning`, `setSound`, `setLevel`, `setMuted`, `setPan`, `setMaster`, `playNote`, `render`) |
| Zustand der Oberfläche, Profile, Korrekturen eigener Lieder | `native/core/include/btg/session.h`: `Session`, `Corrections`, `chordDisplays`, `trackView`; die Nachrichten: `native/PROTOKOLL.md` |
| Tabellen (Akkorde, Stile, Schlagworte, Grooves, Stimmen, Feinwerte) | `native/core/data/music.json`, `grooves.json`, `sound.json`, `collation.json` (in die Bibliothek eingebettet; sie sind die Quelle) |
| Funktionen der Abschnitte unten, die keine öffentlichen Header haben | `native/core/src`: `track_internal.h` (`allowedChords`, `chordOptions`, `chordName`, `completeVoices`, `completeJobs`), `harmony.h` (`chordTimeline`, `progressionFor`, `colorProgression`, `styleChordColor`), `form_internal.h` (`rollForm`, `editPart`, `limits` ...), `timbre.h` (`resolveTimbre`, `resolveTrackTimbre`), `profiles.h` (`captureParts`, `applyParts`, `sanitizeParts`, `parseFile`, die Baum-Operationen) |

Namen der Funktionen sind die der JavaScript-Fassung geblieben. Der Ereignisstrom des Kerns war beim Einfrieren der der Web-Version bit für bit; seitdem legt ihn `native/core/tests/golden/parity.json` fest und er ändert sich nur, wenn eine gewollte Änderung dort mit `--accept` übernommen wird (Abschnitt „Seed-Regel“).

## Track (Eingabe)

```json
{
  "key": { "root": "A", "mode": "minor" },
  "bpm": 100,
  "bars": [
    { "chord": { "root": "A", "quality": "min" }, "beats": 4 },
    { "chord": { "root": "D", "quality": "min" }, "beats": 4 }
  ],
  "length": 24,
  "meter": [4, 4],
  "tags": { "drums": ["driving"], "rhythm": ["funky"] },
  "layers": { "drums": true, "bass": true, "chords": true, "pad": true, "lead": true, "percussion": false },
  "jobs": { "lead": "melody", "percussion": "congas" },
  "seed": 1
}
```

`normalizeTrack` (`btg/track.h`) füllt die Standardwerte der Tabelle ein; `buildEvents` erwartet einen so normierten Track mit gefülltem `voices` und prüft ihn nicht selbst (`generator.h`).

| Feld | Pflicht | Standard | Regel |
| --- | --- | --- | --- |
| `key` | ja | - | `root` ist ein Notenname (`C`, `F#`, `Bb`), `mode` ist `minor`, `major` oder `dorian` |
| `bpm` | ja | - | 20 bis 400 |
| `bars` | ja | - | nicht leer; je Eintrag `chord: {root, quality}` und `beats` (ganze Zahl 1 bis 16), wahlweise `change: {at, chord}`: ein zweiter Akkord ab Schlag `at` (ganze Zahl ab 1, kleiner als `beats`; ein geteilter Takt, seit `feat/half-bar`). Bass, Akkordspur, Pad und Artikulation spielen ab dort den zweiten, die Ereignisse tragen an der Stelle ein eigenes Akkord-Ereignis (`beat` = `at`); die Melodie (`lead`) folgt nur dem ersten |
| `length` | nein | `24` | Anzahl Takte, 1 bis 512; `bars` läuft im Kreis darüber. Mit `form` **abgeleitet**: die Summe der `bars` der Teile (ein abweichender Wert wird überschrieben) |
| `meter` | nein | `[4, 4]` | Taktart `[Zähler, Nenner]`: `[4, 4]`, `[3, 4]`, `[6, 8]`, `[12, 8]` oder `[5, 4]` (Abschnitt "Taktarten, Raster und Grooves"); sie bestimmt das Raster und den Standard-Groove, eine andere Taktart meldet `badMeter`; fehlend oder `null` gilt `[4, 4]` |
| `groove` | nein | Standard der Taktart | Groove-ID aus `grooves.json`; ein Groove einer anderen Taktart wird durch den Standard der Taktart ersetzt, eine unbekannte ID meldet `badGroove` |
| `complexity` | nein | `0.5` | Zahl von 0 bis 1 (sonst `badComplexity`); 0,5 und fehlend lassen alles wie es ist |
| `loose` | nein | `0.5` | Lockerheit (Mikrotiming), Zahl von 0 bis 1 (sonst `badLoose`): 0 spielt genau auf dem Raster, 0,5 und fehlend der Standard, 1 am lockersten |
| `ornaments` | nein | `0.5` | Verzierungen (Artikulations-Schicht: Slides, Dead Notes, Flams ...), Zahl von 0 bis 1 (sonst `badOrnaments`). Faktor auf die Wahrscheinlichkeit jeder Regel unter 0,8 (`ornamentFactor` in `native/core/src/articulation.cpp`): 0 = keine Verzierung, 0,5 und fehlend = 1 (Standard), 1 = 4; je Regel höchstens 0,9, stilprägende Regeln (ab 0,8) bleiben, wie sie sind |
| `fullness` | nein | `0.5` | Fülle der angeschlagenen Akkorde, Zahl von 0 bis 1 (sonst `badFullness`): 0,5 und fehlend = die Mitte. Gitarre: 1 = jeder Anschlag der ganze Griff, 0 = der ganze Griff nur auf der Eins und am Anfang eines Halbtakt-Akkords, dazwischen Teile des Griffs und bis zu 60 % Einzeltöne (im Rock mit Powerchords immer der Grundton allein). Jede andere Stimme (Klavier, E-Piano, Orgel, Synths): 0,5 = jeder Anschlag der ganze Akkord, 1 = dazu in jedem Anschlag ein Ton in der Oktave verdoppelt, 0 = der ganze Akkord nur auf der Eins und am Anfang eines Halbtakt-Akkords, sonst 60 % Einzeltöne und 40 % zwei Töne (Terz mit Quinte oder Septime). Ändert nur, wie viele Töne klingen, nie die Anschläge; ohne Wirkung bei gezupften Mustern (`playChords` in `native/core/src/generator.cpp`). Ein gewählter Stil setzt seinen Startwert (`fullness` je Stil in `music.json`; fehlt er dort, die Mitte) |
| `voices` | nein | Standard je Schicht | Wählbare Stimmen: `{ drums, bass, chords, pad, lead, percussion }`, je Schicht eine Stimmen-ID (`'string'`) oder `{ id, variant }` aus dem Register `voices` in `music.json` (Abschnitt "Stimmen"). Fehlt etwas, gilt je Schicht die erste Sample-Variante (`completeVoices`); eine gültige Stimme ohne Variante bekommt ihre erste. Unbekannte Schichten, Stimmen oder Varianten melden `badVoice`; `null` gilt wie fehlend. Die Stimme entscheidet mit, welche Artikulationen der Ereignisstrom bekommt (z. B. Gitarren-Regeln nur für Sample-Gitarren, Crash mit Choke nur im Sample-Kit) |
| `tags` | nein | `{}` | `{Kategorie: [Schlagwort-IDs]}` (Objekt, je Kategorie ein Array), nur Kategorien und IDs aus `tags` in `music.json`, sonst `badTags`; `null` gilt wie fehlend |
| `timbre` | nein | `{}` | Klangregler: `{Gruppe: {Feld: Zahl 0 bis 1}}` mit den Gruppen und Feldern von `completeTimbre` (`native/core/src/sound_model.h`: `drums`, `bass`, `chords`, `pad`, `lead`, `master`; 57 Regler; der `lead` hat nur die drei Verzerrerfelder, Vibrato, Chorus und seine Anteile an Hall und Echo, die Percussion keine; `reverb` und `echo` in `bass`, `chords`, `pad` und `lead` sagen, wie viel des Instruments in den gemeinsamen Hall und das gemeinsame Echo geht: 0,5 ist der Standard, beim Hall 0 keiner und 1 24 dB mehr, beim Echo 0 keins (Standard des Basses) und 1 12 dB mehr; die Percussion teilt den Raum-Regler des Schlagzeugs, `drums.room`, also seinen Hall-Sendeweg). Nur die gesetzten Felder zählen; sie liegen **über** dem, was die Schlagworte ergeben, und schlagen sie. Werte außerhalb von 0 bis 1 werden begrenzt; unbekannte Gruppen oder Felder, Nicht-Zahlen und ein Nicht-Objekt werden ohne Fehler ignoriert. Die Felder `fuzz`, `overdrive` und `distortion` gibt es in `bass`, `chords`, `pad` und `lead` (nicht beim Schlagzeug und bei der Percussion, dort werden sie ignoriert): eine Gitarren-Verzerrerkette auf der **ganzen Schicht** (nicht je Ton, die Töne eines Akkords mischen sich in der Kappung), in der Reihenfolge Overdrive (Tube Screamer: Mitten getrieben, Tiefen sauber, weich), Distortion (RAT: Bässe vorher beschnitten, viel Verstärkung, hart), Fuzz (Fuzz Face plus Big Muff: unsymmetrisch, mit Oktavklang und Sputtern, Mittensenke), dahinter eine Lautsprecherbox (Kern: `native/core/src/guitar_fx.cpp`; Aufbau und Quellen: `docs/archiv/superpowers/specs/2026-11-09-guitar-effects-design.md`). Jeder Regler auf 0 schaltet seine Stufe aus; sind alle drei 0, geht das Signal unverändert durch. Ebenfalls in `bass`, `chords`, `pad` und `lead`: `vibrato` und `chorus` (Standard 0, `native/core/src/mod_fx.cpp`), eine zweite Kette hinter der Verzerrerkette, die auf jede Stimme wirkt. `vibrato`: die ganze Schicht schwankt in der Tonhöhe, ±40 Cent bei 1 (linear), Tempo 4 Hz bei 60 BPM bis 5,5 Hz ab 120 BPM (folgt dem Tempo). `chorus`: zwei verzögerte Kopien (18 ms ± 3 ms, 0,6 und 0,8 Hz), links und rechts gelegt, bis zum Pegel 0,7 je Kopie zugemischt, Summe auf gleiche Leistung ausgeglichen. Beide 0: unveränderter Durchgang. `chords.chorus` gibt es auch für den klassischen Akkord-Synth (verstimmte Oszillatoren); er behält das, bei allen anderen Akkord-Stimmen übernimmt die Kette, **auch wenn der Wert aus den Schlagworten kommt** (`chorused`, `psychedelic`: der Stil Psych hat damit Chorus auf der Sample-Gitarre; `ownsChorus` in `native/core/src/sound_data.h`). `master.tape` und `master.crackle` (Standard 0, `native/core/src/tape_fx.cpp`): die Summe klingt nach alter Kassette (die Tonhöhe leiert, die Höhen fallen ab, die Spitzen werden weich) und nach Schallplatte (Rauschen und Knacken, nur solange der Song läuft). Alle Zahlen sind Startwerte |
| `variety` | nein | `false` | `true` lässt den Seed (die Variante) mehr verändern: er streut Synkopen, Bass-Bewegung und Swing leicht innerhalb der Schlagwort-Werte, schaltet zusätzliche Muster frei und verschiebt sieben Klangfelder um höchstens ±0,08 (unter `timbre`, das gewinnt). Ohne den Schalter ist der Ereignisstrom bitgleich wie ohne dieses Feld; die Oberfläche setzt ihn auf `true`. Das Klangmodell mit Drift liefert `resolveTrackTimbre(track)` (`native/core/src/timbre.h`), es braucht dafür den `seed` im Track |
| `layers` | nein | je Schicht ihr `defaultOn` | `drums`, `bass`, `chords`, `pad`, `lead`, `percussion` (Tabelle `layers` in `music.json`); `false` lässt die Schicht aus dem Strom weg. Standard laut Tabelle: alle `true`, nur `percussion` ist `false`. Der `lead` ist also an, bleibt aber stumm, solange sein Job `off` ist |
| `jobs` | nein | erste Aufgabe je Schicht | Aufgabe je Schicht mit Aufgaben: `{ bass, chords, pad, lead, percussion }`. `bass`: `line` (Standard, die Basslinie), `seq8` und `seq16` (eine Sequenz: ein festes Muster je Takt in Achteln oder Sechzehnteln); `chords`: `barre` (Standard), `led`; `pad`: `pad` (Standard, die Akkorde), `follow` und `stay` (Drohnen); `lead`: `off` (Standard), `fills`, `arpeggio`, `melody`, `callResponse`, `riff`, `seq8` und `seq16` (wie beim Bass); `percussion`: `mixed` (Standard), `shaker`, `tambourine`, `congas`, `bongos`, `claves`, `cowbell` (Tabelle `layers` in `music.json`, `completeJobs` in `track_internal.h`). Eine Aufgabe bestimmt die **Ereignisse** der Schicht, nicht nur den Klang. Fehlt das Feld, eine Schicht darin oder ist sie `null`, gilt die erste Aufgabe; eine unbekannte Aufgabe oder eine Schicht ohne Aufgaben (`drums`) meldet `badJob`, ein Wert, der kein Objekt ist, ebenso (`layer: '?'`) |
| `form` | nein | fehlt (keine Songform) | Songform: `{ template?, feel?, sections }`. `sections`: 1 bis 64 Teile `{ type, bars, level?, density?, transition?, crash?, locked? }` mit `type` aus `intro`, `verse`, `build`, `chorus`, `bridge`, `break`, `outro`, `bars` ganzzahlig 1 bis 64, `level` in dB relativ zum Refrain (-24 bis 0), `density` -1 bis +1, `transition` aus `none`, `fill`, `roll`, `stop`, `crash` und `locked` Wahrheitswerte; fehlende Werte gelten als Standard des Typs (`TYPE_TABLE` in `native/core/src/generator.cpp`). `feel`: `structure`, `dynamics` (bis 1,3), `pauses`, `randomness`; fehlende Werte: 0,6 / 0,6 / 0,4 / 0,5. Die Gesamtlänge ist die Summe der `bars` (höchstens 512) und ersetzt `length`; die Akkordfolge `bars` beginnt in jedem Teil neu bei ihrem ersten Akkord. Unbekannte Felder werden ignoriert, Ungültiges meldet `badForm` (`params.reason`: `form`, `sections`, `type`, `bars`, `level`, `density`, `transition`, `crash`, `locked`, `feel`, `length`). Fehlt `form` (oder ist `null`), ändert sich nichts gegenüber dem Verhalten ohne Form |
| `seed` | nein | `1` | siehe Seed-Regel |

Weitere Felder (`id`, `title`, `style` ...) stören nicht und werden ignoriert. Ein Track im alten Format (`{ id, title, key, bpm, bars }`, so schrieb ihn die Lern-App Interactive Scales) wird weiter gelesen und ist gültig; die Schnittstelle zu dieser App endete mit der Web-Version, die Annahme bleibt für alte Dateien.

- Akkordarten: die 17 der Tabelle `chords` (Abschnitt "Akkordarten"). Akkordsymbole bleiben international (`B` bleibt `B`, nie das deutsche `H`).
- Ein Akkord ist gültig, wenn sein Grundton ein Notenname ist (sonst meldet `validateTrack` `badBar`) und seine Art in der Tabelle steht (sonst `unknownQuality`). Er darf außerhalb der Tonart liegen (ein `E7` vor `Am` in C-Dur, ein `Fm` nach `F`). Zur Tonart gehört ein Akkord, wenn sein Grundton eine Stufe der Tonart ist (diatonisch, in Moll zusätzlich die Dur-Dominante) **und** seine Art laut Tabelle auf dieser Stufe stehen darf (Spalte "erlaubt auf"); nur solche Akkorde färbt die Akkordfarbe um. `allowedChords(key)` (`track_internal.h`) liefert nur die Dreiklänge der Stufen; die erlaubten Arten je Grundton liefert `chordOptions(key)`. Dorisch hat keine Zusatzakkorde (A-Dorisch: `Am Bm C D Em F#dim G`).
- `allowedChords` schreibt die Akkorde in der Vorzeichnung der Tonart (D-Moll: `Bb`, E-Moll: `F#dim`); ein Grundton mit `#` oder `b` behält sein Vorzeichen. Geprüft wird nach Tonhöhe, `A#` und `Bb` sind im Track gleichwertig.

## Akkordarten

Die Tabelle `chords` in `native/core/data/music.json` ist die einzige Quelle für Intervalle, Symbole und die Stufen, auf denen eine Art stehen darf. `chordName({ root, quality })` (`track_internal.h`) liefert den Namen (`Am7`, `Cmaj7`, `G7`), `chordOptions(key)` je Grundton der Tonart die erlaubten Arten (`[{ root, qualities }]`, in Moll teilen sich die Moll-Stufe und die Dur-Dominante einen Grundton).

| Art (`quality`) | Symbol | Intervalle (Halbtöne) | erlaubt auf Stufen | Gruppe |
| --- | --- | --- | --- | --- |
| `maj` | (leer) | 0, 4, 7 | Dur | triad |
| `min` | `m` | 0, 3, 7 | Moll | triad |
| `dim` | `dim` | 0, 3, 6 | verm. | triad |
| `aug` | `aug` | 0, 4, 8 | Dur | triad |
| `sus2` | `sus2` | 0, 2, 7 | Dur, Moll | triad |
| `sus4` | `sus4` | 0, 5, 7 | Dur, Moll | triad |
| `power` | `5` | 0, 7 | Dur, Moll, verm. | triad |
| `dom7` | `7` | 0, 4, 7, 10 | Dur | seventh |
| `maj7` | `maj7` | 0, 4, 7, 11 | Dur | seventh |
| `min7` | `m7` | 0, 3, 7, 10 | Moll | seventh |
| `m7b5` | `m7b5` | 0, 3, 6, 10 | verm. | seventh |
| `dim7` | `dim7` | 0, 3, 6, 9 | verm. | seventh |
| `maj6` | `6` | 0, 4, 7, 9 | Dur | extended |
| `min6` | `m6` | 0, 3, 7, 9 | Moll | extended |
| `add9` | `add9` | 0, 4, 7, 14 | Dur | extended |
| `dom9` | `9` | 0, 4, 7, 10, 14 | Dur | extended |
| `min9` | `m9` | 0, 3, 7, 10, 14 | Moll | extended |

Die Grundart einer Stufe ist `maj`, `min` oder `dim` (Dur, Moll, vermindert). Die Dominante steht bei Dur auf der Stufe V, bei Moll ist es die ergänzte Dur-Dominante, bei Dorisch die Dur-Stufe IV. Die Muster nutzen die Intervalle des Akkords: der Bass spielt die Quinte und Septime des Akkords, Stabs und Pad alle seine Töne (ein Powerchord hat nur zwei), Arpeggios die ersten vier Töne zyklisch über die Oktaven (bei `dom9` und `min9` kommt die None darin nicht vor).

**Akkordfarbe** (`colorProgression` in `native/core/src/harmony.h`; die Tabelle `chordColors` in `music.json`): schreibt die Arten einer Folge um, `triads` (Dreiklänge), `sevenths` (Septakkorde: Dur `maj7`, Dominante und in Moll die VII. Stufe `dom7`, Moll `min7`, vermindert `m7b5`), `extended` (Dur `add9`, Dominante `dom9`, Moll `min9`, vermindert `dim7`), `power` (Powerchords), und `jazz` (Dur `maj9`, Moll `min9`, vermindert `m7b5`, Dominante und in Moll die VII. Stufe `dom9`); dazu die Farben der Stile `blues` und `groove`. Wählt man eine Farbe, während die Folge noch genau die aus ihrer Zahl gebaute ist, wird sie in der neuen Farbe neu abgeleitet (verlustfrei, auch von `power` aus). Eine von Hand geänderte Folge wird umgefärbt; dabei geht bei `power` die Information über die Stufe verloren, weil `E5` in A-Moll nicht verrät, ob es die Moll-Stufe oder die Dominante war (zurück auf `triads` wird es `Em`). Ein Akkord außerhalb der Tonart bleibt bei jeder Farbe, wie er ist (ein `E7` in C-Dur, ein `E` in A-Dorisch).

## Taktarten, Raster und Grooves

Die Taktarten und die Grooves sind Tabellen des Kerns: in `music.json` ist `meters` die Liste der Namen, Schläge und Schritte je Schlag der Tabelle stehen in `meterGrid`; die Grooves stehen in `grooves.json`. **`bpm` zählt die Schläge (den Puls) der Taktart**: bei 4/4, 3/4 und 5/4 Viertel, bei 6/8 und 12/8 punktierte Viertel. Je Takt gilt `Schritte = Schläge * Schritte je Schlag`.

| Taktart | Schläge je Takt | Schritte je Schlag | Raster |
| --- | --- | --- | --- |
| `4/4` | 4 | 4 | Sechzehntel |
| `3/4` | 3 | 4 | Sechzehntel |
| `5/4` | 5 | 4 | Sechzehntel |
| `6/8` | 2 | 3 | Achteltriolen |
| `12/8` | 4 | 3 | Achteltriolen |

`beats` je Takt (1 bis 16) bleibt erlaubt; Takte mit anderer Schlagzahl als die Taktart schneiden die Muster ab oder wiederholen sie. `swing` verschiebt nur im Sechzehntel-Raster; im Triolen-Raster trägt das Raster das Shuffle-Gefühl selbst. Zeiten und `chordTimeline` bleiben `Schläge * 60 / bpm`.

Ein Groove ist ein Datensatz mit Taktart, Fill-Länge (`fillBeats`, Schläge am Abschnittsende) und Mustern je Instrument in Stufen von einfach bis komplex:

| Groove | Name | Taktart | `fillBeats` |
| --- | --- | --- | --- |
| `straight` | Gerade | 4/4 | 2 |
| `latin` | Latin | 4/4 | 2 |
| `waltz` | Walzer | 3/4 | 1 |
| `waltzRock` | Rock-Walzer | 3/4 | 1 |
| `ballad68` | Ballade (6/8) | 6/8 | 1 |
| `rock68` | Rock (6/8) | 6/8 | 1 |
| `shuffle` | Shuffle | 12/8 | 2 |
| `slowBlues` | Langsamer Blues | 12/8 | 2 |
| `fiveFour` | Fünfviertel | 5/4 | 2 |

Standard je Taktart: `straight` (4/4), `waltz` (3/4), `ballad68` (6/8), `shuffle` (12/8), `fiveFour` (5/4).

**Komplexität** (`complexity`, 0 bis 1, Standard 0,5) verschiebt die Parameter, die die Stufen der Grooves wählen: `drive` und `bassMovement` um `complexity - 0.5`, `syncopation` um `0.6 * (complexity - 0.5)`, jeweils auf 0 bis 1 begrenzt. Die Schlagworte wirken weiter, der Regler liegt darüber; mehr Komplexität heißt mehr Geisternoten, dichtere Hi-Hat, mehr synkopierte Kicks und mehr Bass-Bewegung.

## Songform

Mit `track.form` besteht der Song aus **Teilen** (Intro, Strophe, Aufbau, Refrain, Bridge, Break, Outro) statt aus einer gleichförmigen Schleife. Ohne `form` (fehlt oder `null`) gilt alles wie ohne Form. Die Form ist reine Daten im Track: `buildEvents` hängt nur von ihm ab, das Würfeln einer Form (`rollForm`, `native/core/src/form_internal.h`) liegt davor.

```json
{
  "key": { "root": "A", "mode": "minor" },
  "bpm": 100,
  "bars": [
    { "chord": { "root": "A", "quality": "min" }, "beats": 4 },
    { "chord": { "root": "D", "quality": "min" }, "beats": 4 },
    { "chord": { "root": "E", "quality": "maj" }, "beats": 4 }
  ],
  "form": {
    "template": "pop",
    "feel": { "structure": 0.6, "dynamics": 0.6, "pauses": 0.4, "randomness": 0.5 },
    "sections": [
      { "type": "intro", "bars": 4 },
      { "type": "verse", "bars": 8 },
      { "type": "build", "bars": 4, "locked": true },
      { "type": "chorus", "bars": 8, "crash": true },
      { "type": "break", "bars": 4, "level": -9, "transition": "stop" },
      { "type": "outro", "bars": 4 }
    ]
  },
  "seed": 7
}
```

Dieser Track hat 32 Takte (ein mitgegebenes `length` würde überschrieben), gültig ist er ohne weitere Felder.

**Felder** (Grenzen und Fehler: Tabelle `form` oben):

| Feld | Regel |
| --- | --- |
| `sections` | 1 bis 64 Teile, in Spielreihenfolge; Gesamtlänge höchstens 512 Takte |
| `type` | `intro`, `verse`, `build`, `chorus`, `bridge`, `break`, `outro` |
| `bars` | ganzzahlig 1 bis 64 |
| `level` | dB relativ zum Refrain, -24 bis 0; fehlt: Standard des Typs. Ein gesetzter Wert gilt für den ganzen Teil (`[x, x]`) und wird nie von `feel.dynamics` skaliert |
| `density` | Verschiebung der Rhythmusdichte, -1 bis +1; fehlt: Standard des Typs; wie `level` unskaliert |
| `transition` | Übergang **davor**: `none`, `fill`, `roll`, `stop`; fehlt: Standard des Typs. Er wirkt im letzten Takt des vorigen Teils, beim ersten Teil also nie |
| `crash` | Crash (`hit` `crash`) auf der Eins des Teils; fehlt: Standard des Typs |
| `locked` | Wahrheitswert (Standard `false`); gesperrte Teile bleiben beim Neuwürfeln stehen, auf die Wiedergabe hat das keinen Einfluss |
| `feel` | `structure`, `dynamics` (bis 1,3), `pauses`, `randomness`; fehlende Werte 0,6 / 0,6 / 0,4 / 0,5. `structure` wirkt nur beim Würfeln, die drei anderen beim Erzeugen der Ereignisse |
| `template`, `auto` | von `rollForm` gesetzt (`template` ist nie `auto`, `auto: true` heißt „folgt dem Stil“); `buildEvents` liest beides nicht |

**Standardwerte der Typen** (`TYPE_TABLE` in `native/core/src/generator.cpp`, die einzige Stelle der Zahlen). `Dichte` und `Pegel` sind `[Anfang, Ende]`, dazwischen steigt oder fällt der Wert Takt für Takt linear:

| Typ | Schichten | Dichte | Pegel (dB) | Übergang davor | Crash |
| --- | --- | --- | --- | --- | --- |
| `intro` | Bass, Akkorde, Pad | -0,25 | -5 | `none` | nein |
| `verse` | Bass, Schlagzeug, Akkorde | -0,15 | -3 | `fill` | nein |
| `build` | Bass, Schlagzeug, Akkorde, Pad | -0,10 bis +0,25 | -4 bis -1 | `roll` | nein |
| `chorus` | Schlagzeug, Bass, Akkorde, Pad | +0,20 | 0 | `fill` | ja |
| `bridge` | Bass, Schlagzeug, Akkorde, Pad | -0,05 | -2 | `fill` | nein |
| `break` | Akkorde, Pad | -0,40 | -7 | `stop` | nein |
| `outro` | Bass, Akkorde, Pad, Schlagzeug | -0,15 bis -0,30 | -4 bis -8 | `none` | nein |

Die **Bridge** ist der kontrastierende Teil nach einem Refrain; die Artikulations-Schicht spielt sie wie eine Strophe (dort zählt alles außer dem Refrain als Strophe). Lead und Percussion folgen wie ohne Form den Akkorden und dem Schlagzeug (`follows`, Tabelle `layers` in `music.json`). **Dynamik:** die Abweichung des Typs vom Refrain (Pegel und Dichte) wird mit `feel.dynamics / 0,6` multipliziert, begrenzt auf 0 bis 1,3 / 0,6 und auf die Grenzen von `level` und `density`: 0 macht alle Teile wie den Refrain, der Standard 0,6 (60 %) ergibt genau die Tabelle, 1,3 spreizt sie auf das 2,2-Fache.

**Wirkung auf die Ereignisse** (nur mit Form; `buildEvents` in `native/core/src/generator.cpp`):

1. **Dichte:** `drive` wird in das Fenster 0,2 bis 0,75 und `bassMovement` in 0,25 bis 0,6 gelegt (damit Stile mit extremen Werten die Teile nicht auf eine Stufe klemmen) und dann `drive` um die Dichte des Takts verschoben, `bassMovement` um 0,6 mal die Dichte, `syncopation` um 0,4 mal die Dichte plus `(randomness - 0,5) * 0,4`; alles auf 0 bis 1 begrenzt. Im Refrain steht die offene Hi-Hat fest, in Strophe, Break und Intro fehlt sie (Aufbau und Outro: wie bisher zufällig).
2. **Phrasen und Zufall:** Jeder Teil läuft in Phrasen zu 4 Takten (die letzte kürzer). Für Schlagzeug, Bass, Akkorde und Pad wird in jeder Phrase nach der ersten mit der Wahrscheinlichkeit `feel.randomness` ein neues Muster gewählt, sonst bleibt das vorige; ändert sich die Dichte von einer Phrase zur nächsten (Aufbau, Outro), wird ebenfalls neu gewählt. Lead und Percussion halten ihren Zustand über den ganzen Teil. Die Münze kommt aus einem eigenen Zweig des Seeds, sie verschiebt die Schichtströme nicht; gleicher Track und gleicher Seed geben denselben Strom.
3. **Pegel:** `vel` jedes `note` und `hit` wird mit `10^(dB/20)` des Takts multipliziert (nie über 1; es gibt keine Verstärkung über den Refrain). Der Crash wird dabei höchstens um 3 dB gedämpft, weil die Samples leise sind.
4. **Übergänge** (im letzten Takt des Teils davor, nach `transition` des folgenden Teils): `fill` setzt das Schlagzeug-Fill des Grooves (`fillBeats`) und den Marker `fill`. `roll` ersetzt ab der Taktmitte alle Schläge des Schlagzeugs außer dem Kick durch einen Snare-Wirbel (Achtel, dann Sechzehntel, `vel` von 0,45 auf 0,95), nur wenn die Schicht `drums` im Track und im Teil davor spielt. `stop` lässt den Takt ab dem letzten Schlag still (ab den letzten zwei Schlägen bei `feel.pauses` ab 0,6; der erste Schlag des Takts bleibt immer); `note` und `hit` ab dort entfallen, davor beginnende Töne werden gekürzt, `chord` und `marker` bleiben.
5. **Crash:** ein `hit` `crash` (`vel` 0,9 vor dem Pegel) auf der Eins jedes Teils mit `crash`, nie im allerersten Takt und nur bei eingeschalteter Schicht `drums`.
6. **Pausen:** im vierten Takt jeder Phrase eines Teils (Takt 4, 8, ... im Teil) fällt mit der Wahrscheinlichkeit `feel.pauses` mal Typfaktor (`verse` 0,6, `intro` und `outro` 0,5, `chorus` 0,25, `build` und `break` 0) eine Schicht aus `chords`, `pad`, `lead`, `percussion`, `drums` für diesen Takt aus. Vom Schlagzeug entfallen nur die Schläge außer `kick`, `hat` und `openHat`; der Bass pausiert nie. Der letzte Takt vor einem Fill oder Stopp pausiert nicht.
7. **Akkordfolge:** `bars` beginnt in jedem Teil neu beim ersten Akkord. `chordIndex(track, barIndex)` (`generator.cpp`, Vorbild `form.js`) liefert den Eintrag: mit gültiger Form `(Takt - Teilanfang) mod bars.length` (die Form läuft für weitere Durchläufe im Kreis), sonst `Takt mod bars.length`. `chordTimeline`, `barStart`, die Zeitleiste und das Griffbrett benutzen es.
8. **Schlagworte der Entwicklung** (`development`) wählen mit Form nicht mehr die Schichten (das tut die Tabelle), sondern beeinflussen nur das Würfeln: `buildsSlowly` erhöht die Wahrscheinlichkeit von Intro und Aufbau, `fullFromStart` senkt sie, `withBreakouts` erhöht die von Breaks. Gelesen werden sie direkt aus `tags.development`.

**Marker:** `{ t, bar, beat: 0, type: 'marker', name: 'section', kind, index }` am Anfang jedes Teils (`kind` ist der Typ, `index` der Platz in `sections`; nur mit Form), und `{ t, bar, type: 'marker', name: 'fill' }` am Anfang des Takts, der das Fill enthält, mit Form im letzten Takt des Teils vor einem Teil mit Übergang `fill`.

**Würfeln** (`rollForm({ template, style, targetBars, feel, seed, tags, previous })` in `native/core/src/form_internal.h`, rein, Zufall nur aus `createRng(seed).fork('formgen')`; liefert `{ template, auto, feel, sections }`, das `checkForm` besteht):

- **Vorlagen:** `jam`, `pop`, `buildDrop` (Build & Drop), `blues`, `rock`, `jazz` (`templates` in `music.json` führt ihren Aufbau); `auto` oder fehlend wählt nach dem Stil (`styleTemplate` in `music.json`: `funk`, `reggae`, `lofi`: `jam`; `psych`: `buildDrop`; `dreamy`, `country`, `poppunk`, `synthwave`, `ballad`: `pop`; `blues`: `blues`; `rock`, `hardrock`, `metal`: `rock`; `jazz`: `jazz`). Bei unbekanntem Stil wählt `buildsSlowly` (ohne `fullFromStart`) `buildDrop`, sonst `pop`; eine unbekannte Vorlage wird `pop`. Der Blues nutzt Teile zu 12 Takten mit der gewählten Akkordfolge (keine eigene 12-Takt-Folge). Jazz läuft immer A A B A in Teilen zu 8 Takten (A Strophe, B Refrain), wiederholt bis zur Zielgröße; mit `standard` in der Vorlage endet eine Form auch auf einer Strophe und bekommt keinen gewürfelten Stopp.
- **Zielgröße:** `targetBars` wird auf die nächste von 24, 32, 48, 64, 96, 128, 192 gesetzt (`targetSizes` in `music.json`, Standard 96); die Summe liegt höchstens 4 Takte daneben (Blues: das nächste Vielfache von 12).
- **Leitplanken:** (1) der erste Teil ist Intro oder Strophe, der letzte Outro oder Refrain; (2) ein Aufbau steht nur vor einem Refrain, ein Refrain nie am Anfang; (3) ein Break nie am Anfang oder Ende und nie zweimal hintereinander; (4) nie drei gleiche Typen hintereinander (nicht in `jam`); (5) ab 24 Takten mindestens ein Refrain (nicht in `jam`); (6) Mindestlänge Aufbau, Break, Intro und Outro 2, Strophe und Refrain 4, höchstens 32 Takte je Teil. Die Teile sind meist Vielfache von 4 Takten.
- **Struktur:** `feel.structure` (0 bis 1) skaliert die Wahrscheinlichkeit der optionalen Plätze (Aufbau, Break, Intro, Outro, Stopp vor dem Refrain, Bridge): kleiner ist Jam-artig, größer abwechslungsreicher.
- **Bridge:** nur die Vorlagen `pop` (35 %) und `rock` (30 %, jeweils beim Struktur-Standard) und nur ab der Zielgröße 48 bekommen höchstens eine Bridge von 4 oder 8 Takten. Sie wird in die fertig gewürfelte Form eingefügt (eigener Zweig des Zufalls): hinter dem vorletzten Refrain, wenn danach Strophe, Aufbau oder Refrain kommt und dahinter kein gesperrter Teil liegt; der längste freie Hauptteil (Strophe oder Refrain) gibt die Takte ab, wenn ihm mindestens 8 bleiben, die Summe bleibt gleich. Leitplanken um eine (auch gesperrte) Bridge: vor ihr ein Refrain, nach ihr Strophe, Aufbau oder Refrain, höchstens eine.
- **Sperren:** `previous` ist die bisherige Form; ihre gültigen Teile mit `locked: true` bleiben an ihrem Platz (Index, alle Felder), die anderen werden neu gezogen, die Leitplanken gelten auch rund um sie. Ohne Sperren ändert `previous` nichts. Bei unmöglichen Sperren bleibt das Ergebnis trotzdem gültig.
- **Reproduzierbar:** gleiche Eingaben ergeben dieselbe Form.

**Wann die Sitzung würfelt** (`Session`, `native/PROTOKOLL.md` Abschnitt 3): die nicht gesperrten Teile bei Variantenwechsel (Seed = Variante), beim Stilwechsel (nur mit Vorlage Auto) und beim Loslassen des Reglers Struktur; „Neu würfeln“ nimmt dazu die Variante plus `formSalt * 10000` als Seed, damit dieselbe Variante andere Teile zieht. **Alles** (Sperren fallen) wird bei Wechsel von Vorlage oder Zielgröße neu gewürfelt. Dynamik, Pausen und Zufall würfeln nicht, sie wirken live. „Ohne Form“ entfernt `track.form` (die Länge ist dann die Zielgröße); die Reglerwerte bleiben im Zustand und kehren mit der nächsten Form zurück. Beim Start würfelt die App eine Form mit Vorlage Auto und dem Ziel 96 Takte. Die Bearbeitung der Teile (`editPart`, `setLocked`, `addPart`, `copyPart`, `deletePart`, `movePart`, `limits`) steht in `form_internal.h`; jede Bearbeitung sperrt den Teil, „Teil hinzufügen“ hängt eine gesperrte Strophe mit 8 Takten an, der letzte Teil lässt sich nicht löschen.

## Stimmen

Jede Schicht (`drums`, `bass`, `chords`, `pad`, `lead`, `percussion`) hat wählbare Stimmen. Das Register steht in `native/core/data/music.json` (`voices`: Schicht, Stimme, Varianten; die erste Variante ist der Standard der Stimme; `voiceKinds`: je Stimme die Art `synth`, `model` oder `sample` und `hidden`) und die Klangregler, auf die eine Stimme hörbar reagiert, in `sound.json` (`uses`; Fuzz, Overdrive, Distortion, Vibrato und Chorus gelten immer, ihre Ketten liegen hinter jeder Stimme; `usesTimbreField` in `timbre.h`). Aufgefüllt wird mit `completeVoices` (`track_internal.h`); der Standard je Instrument ist seine erste Sample-Variante. `movedVoices` in `music.json` leitet entfernte Stimmen weiter: `chords` `sample/organ` klingt als `organ/jazz`, der Track behält den alten Namen. Das Synth-Kit spielt Schlagarten ohne eigenen Klang als Grundschlag (`sideStick` als leisere Snare), `hatPedal` entfällt dort.

Stand (`voices` in `music.json`): `drums`: `synth/classic`, `sample/standard`, `sample/brushes`, `sample/rimshot`, `sample/jazz`, `sample/electronic`, `sample/808`, `sample/muldjord` (Rock-Kit mit Raum, Format 2, CC-BY 4.0, siehe `CREDITS.md`), `sample/legacy` (Legacy Drums: das MuseScore-Standard-Kit; `sample/standard` und `sample/rimshot` spielen Naked Drums, Format 2, CC-BY 4.0); `bass`: `synth/classic`, `string/finger` (E-Bass), `sample/finger`, `sample/pick`, `sample/upright`; `chords`: `synth/classic`, `string/electric` (E-Gitarre clean), `epiano/rhodes` (FM), `organ/jazz`, `organ/rock`, `organ/gospel`, `organ/ballad` (Tonewheel-Orgel), `sample/guitar`, `sample/epiano`, `sample/muted`, `sample/jazz`, `sample/funk`, `sample/steel`, `sample/nylon`, `sample/twelve`, `sample/freepats`, `sample/freepatsjazz`; `pad`: `synth/classic`, `sample/strings`, `sample/warm`; `lead`: `synth/classic`, `sample/flute`, `sample/sax`, `sample/synth`, `sample/guitar` (Lead-Gitarre, spielt die Samples von `chords/sample/freepats`); `percussion`: `synth/classic`, `sample/studio`. Die Saitenmodelle (`string`) sind in `voiceKinds` mit `hidden: true` markiert: die Auswahl der Seite des Generators bietet sie nicht an, die Track-Felder, `setVoice` und die Seite „Hörprobe“ kennen sie. Die Stimmen von Schlagzeug und Percussion spielen Schläge (`hit`), die übrigen Töne (`note`).

- **Synthese** (`synth`, `epiano`, `organ`): im Kern unter `native/core/src/voices/` (`classic.cpp`, `drums.cpp`, `percussion.cpp`, `epiano.cpp`, `organ.cpp`, `organ_chain.cpp`), gebaut aus den Knoten von Web Audio (`patch.h`, `osc.h`, `param.h`); die Klangregler wirken live auf neue Töne.
- **Saitenmodell** (`string`, `native/core/src/string_model.cpp`, `voices/string.cpp`): jeder Ton wird vorab als Puffer aus der Summe seiner abklingenden Obertöne berechnet; die Zufallsanteile kommen aus dem Seed, ein Render ist reproduzierbar.
- **Tonewheel-Orgel** (`chords/organ`, Art `synth`): die Varianten sind Zugriegel-Presets `jazz` (888000000), `rock` (888800000), `gospel` (888888888) und `ballad` (838000000). Spielt die Akkord-Schicht die Orgel, setzt die Artikulations-Schicht (`native/core/src/organ.cpp`) an ihren Tönen die Felder `leslie` (1 = schnell: Refrain, Aufbau und der Takt vor dem Refrain), `swell` (Pedalstellung in dB aus dem Pegel der Songform) und im Takt vor dem Refrain `art: 'swell'` mit `artTime`; andere Stimmen bekommen diese Felder nie. Die Leslie-Wahl und die Zerre der Orgel gehen als Feinwerte in `Engine::setTuning` (`organTuning` in `timbre.h`) und stehen im Profil-Teil `sound`.
- **Samples** (`sample`, Art `sample`; `native/core/src/sampler.cpp`): Aufnahmen aus **MuseScore_General** (MIT-Lizenz; Quelle und Urhebervermerke: `native/assets/samples/LICENSE-MuseScore_General.md`), den **Freepats FSBS**-Gitarren (CC0, `LICENSE-Freepats-FSBS.md`) und den SFZ-Kits Naked Drums und Muldjord (CC-BY 4.0, `LICENSE-drums-naked.md`, `LICENSE-drums-muldjord.md`); `rimshot` hat **kein eigenes Pack**, sondern spielt das Naked-Drums-Kit mit dem Seitenschlag (Taste 37) als Snare. Welches Pack eine Stimme spielt (`packs` in `sound.json`), Format und Wiedergabe: `docs/PACK_FORMAT.md`. Die Engine liest ein Pack beim Wählen der Stimme und meldet den Zustand je Schicht in `Engine::voiceStatus` (`ready`, `error: …` ...); bis es da ist, spielt die alte Stimme.
- **Feinwerte** (`tunables` in `sound.json`, `tunedValue` in `sound_data.h`): je Stimme eine Tabelle `{ Name: { min, max, step, value } }` mit den inneren Werten (Zupfposition, Tonabnehmer, FM-Verhältnis, `level`, Natürlichkeit der Sample-Gitarren wie `velExp`, `softHz`, `oneShot`, `humanCents`, `humanDb` ...). `value` ist der ausgelieferte Standard; `Engine::setTuning` überschreibt sie. `Session::tunablesFile` schreibt die gesetzten Werte in der Form dieser Tabelle.

### So baut man die Packs neu

Die `.sf3` liegt **nicht** im Repository (39,9 MB, [MuseScore_General.sf3](https://ftp.osuosl.org/pub/musescore/soundfont/MuseScore_General/MuseScore_General.sf3)). `node scripts/extract-samples.mjs <MuseScore_General.sf3> [ausgabeordner]` schneidet daraus die Packs (Voraussetzung: `ffmpeg`; er dekodiert die Ogg-Vorbis-Samples zu 16-Bit-PCM); ohne Ausgabeordner schreibt es nach `native/assets/samples`. Ein anderes Instrument oder eine andere Quelle: Eintrag in `PACKS` im Skript (`bank` und `program` des Presets, bei Schlagzeug und Percussion `keys`), Stimme im Register (`music.json`), Pack-Zuordnung und Feinwerte (`sound.json`, `level` nach Messung gegen den Synth) und die Namen der Stimme in `native/app/ui/i18n`.

**Format 2 (SFZ-Libraries; vollständige Beschreibung beider Formate und der Wiedergabe: `docs/PACK_FORMAT.md`):** `node scripts/import-sfz.mjs <ordner-der-library> <pack-id> [ausgabeordner]` baut aus einer SFZ-Library (Auswahl je Pack in `SFZ_PACKS` im Skript, Voraussetzung `ffmpeg`) `<id>.json` mit `version: 2`, `<id>.<hash>.flac` und `LICENSE-<id>.md`. Namensnennung der Quellen: `CREDITS.md` und die Seite `native/app/ui/credits.html`.

## Profile (Teile, Dateiformate, Einlesen)

Ein Profil ist ein Satz Einstellungen aus der Sitzung; die Oberfläche (Baum, Fenster, Auswahl, Rückgängig, Ziehen) beschreibt `native/PROTOKOLL.md` (Abschnitte 3 und 4). Die Daten und Regeln stehen in `native/core/src/profiles.h` (`profiles.cpp`, `profile_tree.cpp`); der Baum der eigenen Profile liegt im Speicher der App (`profiles.json`, Abschnitt „Speicher“).

Der Baum hat die Zeilen **Aktuelle Sitzung**, **Werksprofile** (nur lesbar, die 11 Stile aus `styles` in `music.json`; `factoryProfiles`) und **Meine Profile** (beliebig verschachtelte Ordner und Profile, nach Name sortiert, Ordner zuerst, keine manuelle Reihenfolge; Sortierung `compareNames` mit `collation.json`).

### Die 10 Teile eines Profils

Ein Profil hält nur die Teile, die beim Speichern angehakt waren (`PART_IDS` in `profiles.h`). **Fehlt ein Teil, ist er nicht im Profil und wird beim Laden nicht angefasst.** Innerhalb eines Teils heißt ein fehlendes Feld „nicht enthalten“, ein ausdrückliches `null` heißt „Standard“ (Wert zurücksetzen).

| Teil (`parts.…`) | Felder | Bedeutung |
| --- | --- | --- |
| `harmony` | `key` {root, mode}, `scale`, `bars`, `chordColor`, `chordColorFromStyle`, `meter`, `progressions` | Tonart, Akkorde und Taktart; `progressions` (optional) die Zahl der Folge, `[{ code, roll, chosen }]` (`native/PROTOKOLL.md` Abschnitt 3a) |
| `tempo` | `bpm`, `meter` | Tempo; `meter` (optional, z. B. `[4, 4]`) ist die Taktart, in deren Puls `bpm` zählt (`captureParts` schreibt die Taktart der Sitzung) |
| `rhythm` | `groove`, `complexity`, `loose`, `ornaments`, `fullness`, `length` | `groove` (Id), `complexity`, `loose` (Lockerheit), `ornaments` (Verzierungen) und `fullness` (Fülle der angeschlagenen Akkorde; je 0 bis 1) sind `null`, wenn die Sitzung den Standard hat; beim Laden wird das Feld dann aus dem Track **entfernt** (Standard-Groove der Taktart, Komplexität 0,5). Fehlt das Feld, bleibt der Wert der Sitzung; nur ein fehlendes `fullness` (gespeichert, bevor es den Regler gab) lädt wie `null` als Mitte. `length` ist die Taktzahl |
| `style` | `style` (Id), `tags` | Stil und Schlagworte |
| `sound` | `timbre`, `organ` | die Regler-Überschreibungen; `{}` setzt alle Regler zurück. `organ`: `{ leslie, drive }` mit `leslie` aus `off`, `slow`, `auto`, `fast` und `drive` 0 bis 1 oder `null` (die Zerre des Presets); fehlt es (ältere Profile), bleiben Leslie und Zerre, wie sie sind |
| `voices` | `voices`, `jobs` | Stimmen und Aufgaben je Schicht; `captureParts` hält die vollständige Wahl fest (je Instrument bzw. Schicht mit Aufgaben ein Eintrag, auch der Standard), damit ein Profil mit Standardstimmen eine später gewählte Stimme zurücksetzt |
| `layers` | `layers` | Schichtschalter |
| `mixer` | `mix`, `pan` | Mischpult-Pegel (je Schicht und `master`, 0 bis 1) und die Lage je Schicht im Panorama (`pan`, -1 links bis 1 rechts); ältere Profile ohne `pan` lassen die Lage, wie sie ist |
| `variant` | `seed`, `variety` | Variante (1 bis 9999 in der Oberfläche; Datei: ganze Zahl 0 bis 4294967295) und der Schalter für mehr Abwechslung |
| `form` | `form` { `template`, `auto`, `feel`, `sections` } | die Songform (`track.form`, „Songform“) samt Vorlage, Auto-Schalter, den vier Reglern und allen Teilen mit ihren Sperren |

**Der Teil `form`.** `captureParts` kopiert `track.form` tief (nur bekannte Felder). Hat die Sitzung keine (gültige) Form („Ohne Form“), **gibt es den Teil nicht**: `captureParts(session, ['form'])` liefert `{}` und ein Profil entsteht ohne ihn (9 von 10 Teilen). `sanitizeParts` prüft jeden Teil der Liste einzeln wie `checkForm` (Typ, `bars` 1 bis 64, `level`, `density`, `transition`, `crash`, `locked`): ein ungültiger Teil fällt allein weg und wird gezählt, unbekannte Felder werden ignoriert, mehr als 64 Teile oder mehr als 512 Takte insgesamt werden abgeschnitten (der Rest wird gezählt), eine leere oder fehlende Liste lässt den Teil ganz wegfallen. `template` muss eine bekannte Vorlage sein (sonst Pop, gezählt), `auto` ein Wahrheitswert; fehlende oder ungültige Regler (`structure`, `dynamics` bis 1,3, `pauses`, `randomness`) bekommen den Standard (ungültige werden gezählt). **Laden:** `applyParts` setzt `track.form`, und die Länge ist die Summe der Teile (ein mitgeliefertes `rhythm.length` gilt dann nicht); danach folgen `formTarget` (nächste Zielgröße) und `formFeel` der Form. **Profile ohne den Teil lassen die Form unberührt.** Ausnahme: bringt ein Profil `rhythm.length`, aber keinen Teil `form` mit, wird die vorhandene Form (gleiche Vorlage, gleicher Auto-Schalter, gleiche Regler, Sperren fallen) für die nächste Zielgröße dieser Länge neu gewürfelt (`rollForm`, gleiche Eingaben, gleiche Form); liegt die Zielgröße der Länge schon bei der der vorhandenen Form, bleibt die Form samt Sperren; bei „Ohne Form“ setzt `rhythm.length` nur die Länge. Dateien ohne den Teil `form` laden die Form deshalb nicht an: Version 1, und auch Version-2-Dateien aus der Zeit vor der Songform (die Versionsnummer blieb 2, `form` ist nur ein zusätzlicher Teil). Werksprofile haben keinen Teil `form`.

`captureParts(session, ids)` hält die Sitzung `{ track, scale, style, chordColor, chordColorFromStyle, mix, pan, organ }` (`readSession` und `writeSession` in `profiles.h` lesen und schreiben sie aus dem Zustand der Sitzung) als tiefe Kopie fest. Layout und Sprache gehören nie dazu. Die Schnellwahlen sind Alles, Klang (`sound`, `voices`, `mixer`), Rhythmus (`tempo`, `rhythm`) und Nichts (`PART_PRESETS`).

**Laden** (`applyParts(session, parts)`, rein: die Eingabe bleibt unverändert): Die Werte der vorhandenen Teile ersetzen die der Sitzung. Die Objekte `layers`, `mix`, `pan`, `organ`, `voices` und `jobs` werden je Schlüssel gemischt (ein Profil, das nur `lead` enthält, ändert nur `lead`); `timbre`, `tags` und `bars` ersetzen im Ganzen. Das Ergebnis wird als Track geprüft (`validateTrack`, dieselben Codes wie überall). **Ist es ungültig, ändert sich nichts**: `{ ok: false, errors }`; sonst `{ ok: true, session }`. Besonderheiten:

- Passt `scale` nicht zum Modus von `key`, gilt die Standardskala des Modus.
- Nur `tempo` setzt `bpm`. Hat der Teil ein `meter` mit anderem Puls als die Taktart nach dem Laden (die der Sitzung, oder die von `harmony`, wenn derselbe Ladevorgang sie wechselt), wird wie beim Taktartwechsel umgerechnet (`convertTempo` in `profiles.h`: gleiche Achtelgeschwindigkeit, auf 40 bis 200 begrenzt); 100 aus 4/4 wird in 6/8 zu 67. Ohne `meter` (ältere Profile und Dateien) gilt `bpm`, wie es ist. Ein ungültiges `meter` fällt beim Einlesen weg und wird gezählt.
- Der Teil `style` setzt nur Stil und Schlagworte, nicht die Akkordfarbe und färbt keine Akkorde um. `harmony` setzt `chordColor` und `chordColorFromStyle` aus den eigenen Werten.

**Werksprofile:** Laden ist genau das, was der Wechsel auf den Stil tut (Stil, Schlagworte, die Stimmen des Stils für Bass, Akkorde und Schlagzeug, Tempo mit Umrechnung auf die Taktart, Akkordfarbe des Stils, Startwert der Fülle, Klangregler zurücksetzen). „Kopie in Meine Profile speichern“ legt ein eigenes Profil mit den Teilen `style`, `tempo` (das Stiltempo mit `meter: [4, 4]`, beim Laden also auf die Taktart umgerechnet), `sound` (`timbre: {}`), `voices` (die drei Stimmen des Stils) und `rhythm` (nur `fullness`, der Startwert des Stils) an, ohne Akkordfarbe (`factoryParts` in `profiles.h`). Werksprofile lassen sich nicht ändern oder löschen.

### Dateiformate

```json
{ "format": "backingtrack-profile", "version": 2, "name": "Mein Groove", "parts": { "tempo": { "bpm": 96, "meter": [4, 4] }, "rhythm": { "groove": null, "complexity": 0.7, "length": 24 } } }
{ "format": "backingtrack-profile", "version": 2, "name": "Mit Songform", "parts": { "form": { "form": { "template": "pop", "auto": false, "feel": { "structure": 0.6, "dynamics": 0.6, "pauses": 0.4, "randomness": 0.5 }, "sections": [ { "type": "verse", "bars": 8 }, { "type": "chorus", "bars": 8, "crash": true } ] } } } }
{ "format": "backingtrack-folder", "version": 1, "name": "Meine Profile", "backup": true, "items": [
  { "type": "folder", "name": "Blues", "items": [ { "type": "profile", "name": "Langsam", "parts": { "tempo": { "bpm": 70 } } } ] },
  { "type": "profile", "name": "Mein Groove", "parts": { "tempo": { "bpm": 96 } } } ] }
```

„Alles sichern“ ist ein Ordner mit dem Namen „Meine Profile“ (alles darunter) und dem Feld `"backup": true`. Die Wurzel einer Sicherung ist nur ein Behälter: ihre Einträge haben Ebene 1, sie selbst zählt nicht als Knoten, und beim Import kommen die Einträge einzeln in den gewählten Ordner (kein zusätzlicher Ordner „Meine Profile“); die Sicherung ergänzt den Ordner und ersetzt nichts. Der Export eines gewählten Ordners hat das Feld nicht und wird als ein Ordner wieder eingelesen; `backup` mit einem anderen Wert als `true`/`false` zählt als ungültig. Der Export (`makeProfileFile`, `makeFolderFile`) schreibt alle Felder, die er kennt, und nie die internen Ids. Ein Ordner ohne Einträge wird nicht exportiert, weil er sich nicht wieder einlesen ließe. Den Text der Datei einer Zeile des Profilfensters gibt `Session::exportFile`.

**Einlesen** (`parseFile(text|objekt)` in `profiles.h`, wirft nie) liefert `{ ok: true, node, skipped }` (`node` ohne Ids, `skipped` zählt verworfene Felder, Teile und Knoten) oder `{ ok: false, errors: [{ code: 'badProfile', params: {} }] }`. Die Regeln:

1. Unbekannte Felder werden überall ignoriert (oberste Ebene, in Teilen, in Knoten); `__proto__`, `constructor` und `prototype` zählen als ungültig.
2. Ein fehlendes oder ungültiges Feld fehlt im Ergebnis, der Rest bleibt (`sanitizeParts(raw)` liefert `{ parts, skipped }`). Die Körnung: in `voices`, `jobs`, `layers`, `mix` und `timbre` fällt ein ungültiger Eintrag allein weg (unbekannte Id bleibt still unberücksichtigt, Wert außerhalb des Bereichs wird gezählt); `tags` und `bars` sind je ein Wert. Ein Teil ohne jeden brauchbaren Inhalt fällt ganz weg. **`harmony` ist unteilbar:** `key`, `bars` und `meter` müssen vollständig sein und zusammen einen gültigen Track ergeben (Akkorde mit Notennamen als Grundton und bekannter Art, auch außerhalb der Tonart; Schläge je Takt gleich der Taktart, höchstens 512 Takte), sonst fällt der ganze Teil weg; `scale`, `chordColor` und `chordColorFromStyle` hängen davon nicht ab.
3. `version` ist nur eine Information: eine höhere Version wird nach bestem Wissen gelesen, nicht abgelehnt.
4. Abgelehnt (`badProfile`, nichts ändert sich) wird nur: kein JSON oder kein Objekt, unbekanntes `format`, ein Text über 5 000 000 Zeichen, nach dem Bereinigen kein Teil (Profil) bzw. kein Knoten (Ordner).
5. **Alte Dateien** (Version 1, ohne `parts`: `track`, `scale`, `style`, `chordColor`, `chordColorFromStyle`, `mix`) werden gelesen und auf die 9 alten Teile abgebildet (nie `form`) (ohne `meter` gilt 4/4). Brauchbar sind sie nur, wenn der Teil `harmony` gültig ist.
6. Namen: Randleerzeichen weg, höchstens 60 Zeichen, leer wird „Importiert“.

Grenzen: `LIMITS = { name: 60, depth: 8, nodes: 1000, file: 5_000_000 }` (`LIMITS()` in `profiles.h`). Tiefe 8 zählt so: die Einträge direkt in „Meine Profile“ haben Ebene 1, der oberste Knoten einer Datei hat Ebene 1, bei einer Sicherung dessen Einträge (beim Import kommt die Ebene des Zielordners dazu). Was tiefer läge, fällt weg (ein Ordner auf Ebene 8 bleibt, sein Inhalt nicht) und wird gemeldet; ebenso alles ab dem 1001. Knoten (Ordner und Profile zählen; Speichern und Anlegen melden dann `tooMany`). Beim Einlesen der Datei zählt das als übersprungene Angabe (`skipped`); was erst beim Aufnehmen in den Zielordner zu tief läge oder keinen Platz mehr hat, zählt `importNode` als `dropped` (jeder Knoten samt Inhalt).

### Speicher, Baum, Namen

Die App speichert über `btg::Storage` (`session.h`) in Dateien ihres Speicherordners: `profiles.json` (der Baum: `{ "version": 3, "items": [ Knoten ] }`, vor den Folgen aus Bausteinen Version 2, die wie bisher lädt; Knoten wie im Ordnerformat plus eine zufällige `id` für Auswahl und Verschieben), `session.json` (die zuletzt gespielte Sitzung), `mix.json` (Pegel und Lage); beschädigte oder neuere Fassungen hebt sie als `profiles.damaged.json` und `profiles.newer.json` auf. Was wann geschrieben und gelesen wird: `native/PROTOKOLL.md` Abschnitt 3a. Beim Laden wird jeder Knoten einzeln bereinigt: Defektes fällt weg, Ids und Namen werden repariert (doppelte oder die festen Schlüssel `session`, `mine`, `factory`, `factory:…` bekommen neue Ids), unbekannte Felder werden nicht übernommen. Die Baum-Operationen (`profiles.h`: `addFolder`, `addProfile`, `renameNode`, `removeNode`, `overwriteParts`, `moveNode`, `importNode`, `canMove`, `moveTargets`, `validName`, `freeName`) sind rein und liefern einen neuen Baum oder `{ ok: false, code }`.

**Namen:** Innerhalb eines Ordners ist ein Name eindeutig, ohne Unterschied zwischen Ordner und Profil und ohne Beachtung der Groß-/Kleinschreibung. Speichern, Umbenennen und „Neuer Unterordner“ mit einem vergebenen oder leeren Namen werden **abgelehnt** (nichts wird ersetzt); Import, Verschieben und „Kopie speichern“ hängen stattdessen „ (2)“, „ (3)“ … an (mit dem Zusatz höchstens 60 Zeichen). **Mit Sitzung überschreiben** ersetzt nur die angehakten Teile des gespeicherten Profils (`overwriteParts`, `mergeParts`); nicht angehakte Teile bleiben, wie sie waren. Gültige Ziele beim Verschieben sind „Meine Profile“ und eigene Ordner, nicht der Ordner, in dem der Eintrag schon liegt, nicht er selbst oder seine Unterordner, nicht Ziele, bei denen die Tiefe über 8 ginge, nie Werksprofile (`canMove`, `moveTargets`).

**Fehlercodes:** `badProfile` steht für alles Unlesbare beim Einlesen; er gehört nicht zu den Codes von `validateTrack`. Ein Laden, das den Track ungültig machen würde, meldet dessen Codes. Fehler der Baum-Operationen sind `nameEmpty`, `nameTaken`, `tooDeep`, `tooMany`, `notFound`, `invalidTarget`.

## Schlagworte und Stile

- `tags` in `music.json`: `[{ id, tags: [id, ...] }]`, alle Kategorien und Schlagwort-IDs, die der Generator kennt (zehn Kategorien: `drums`, `bass`, `synths`, `rhythm`, `mood`, `development`, `drumSound`, `bassSound`, `chordSound`, `padSound`).
- `styles` in `music.json`: `[{ id, bpm, voices, tags }]` für die 14 Stile (`funk`, `psych`, `dreamy`, `blues`, `rock`, `hardrock`, `reggae`, `country`, `poppunk`, `synthwave`, `ballad`, `lofi`, `metal`, `jazz`). `tags` kann direkt in einen Track übernommen werden, `bpm` ist der Vorschlag des Stils. `voices` schlägt Sample-Stimmen für `bass`, `chords` und `drums` vor (Synthwave: die klassischen Synths, `{ id: 'synth', variant: 'classic' }`; sonst je `{ id: 'sample', variant }`, direkt als Teil von `track.voices` verwendbar: funk finger / funk / standard, psych finger / twelve / standard, dreamy finger / epiano / brushes, blues finger / jazz / jazz, rock pick / guitar / standard, hardrock und poppunk pick / muted / standard, reggae finger / muted / rimshot, country upright / steel / brushes, ballad finger / guitar / standard, lofi finger / das E-Piano `{ id: 'epiano', variant: 'rhodes' }` / standard und in seiner jazzigen Spielart upright / jazz / brushes, `ways` in `music.json`, metal pick / guitar / muldjord, jazz meat / jazz / standard, im Bebop mit dem CP80 und in der Ballade mit dem E-Piano `rhodes`); `double: true` (nur Metal) spielt die gesampelte Gitarre der Akkordspur zweimal, links und rechts (`amps.chords.double`, der Schalter „Gedoppelt“); die Sitzung setzt sie beim Wählen des Stils, `buildEvents` liest das Feld nicht. Die Akkordfarbe des Stils steht in `styleColors` (`chordColor`: `triads`, `sevenths`, `extended`, `jazz`, `power`; fehlt es, gelten Dreiklänge; Blues und LoFi: Septakkorde, Hardrock, Pop-Punk und Metal: Powerchords); mit `variety` wählt der Seed in etwa jeder vierten Variante die Ausweichfarbe `chordColorAlt` (Blues: Erweiterungen, LoFi: Jazz, Hardrock, Pop-Punk und Metal: Dreiklänge). Die Berechnung steht in `styleChordColor(style, seed, variety)` in `harmony.h`; `buildEvents` ignoriert beide Felder.
- Aufbau (Kategorie `development`) in Abschnitten zu 8 Takten (nur ohne `form`; mit Form bestimmen die Teile die Schichten, siehe „Songform“), der letzte Abschnitt spielt immer alles: ohne Angabe Bass, Schlagzeug und Akkorde, Pad erst im letzten Abschnitt; `fullFromStart` alles von Anfang an; `buildsSlowly` Bass und Schlagzeug ab Takt 1, im zweiten Abschnitt kommt (je Seed) Akkorde oder Pad dazu, ab dem dritten alles. Der Aufbau beginnt mit jedem Durchlauf über `length` Takte neu.
- Klang-Schlagworte: vier Kategorien (`drumSound`, `bassSound`, `chordSound`, `padSound`) und die Schlagworte `gritty`, `warm`, `dark`, `bright`, `psychedelic`, `dusty` ändern den **Klang**, dazu `dreamy`. `dreamy` behält seine alte Muster-Wirkung (`padWidth` +0.2, kann über 0.6 das Pad-Voicing verdoppeln) und wirkt zusätzlich auf den Klang. Zusammen sind es 28 klangrelevante Schlagworte (`timbreEffects` in `music.json`):

  | Kategorie | Schlagwort-IDs | Wirkung |
  | --- | --- | --- |
  | `drumSound` | `punchy` | Kick kräftiger und kürzer, Snare knackiger |
  | | `boomy` | Kick länger, weniger Anschlag |
  | | `snappy` | Snare mit mehr Anschlag und Ton |
  | | `crisp` | Hi-Hats heller und kürzer |
  | | `roomy` | Schlagzeug mit Raumhall |
  | `bassSound` | `sub` | zusätzlicher Sub-Bass, dunklerer Filter |
  | | `fuzz` | übersteuerter, zerrender Bass |
  | | `plucky` | gezupfter Anschlag: Filter fällt schneller, der Ton klingt ab |
  | | `round` | runder, weicher Bass |
  | | `resonant` | Filterresonanz, Bass „quakt“ |
  | `chordSound` | `mellow` | Akkorde dunkler und weicher |
  | | `biting` | Akkorde heller und kürzer, bissig |
  | | `chorused` | Chorus auf den Akkorden |
  | | `tremolo` | Lautstärke-Tremolo auf den Akkorden |
  | | `ringing` | Akkorde klingen länger aus |
  | | `reverberant` | mehr Hall auf den Akkorden |
  | `padSound` | `swelling` | Pad setzt langsam ein |
  | | `airy` | luftiges Pad mit Schimmer, offener Filter |
  | | `glassy` | gläsernes, dünnes Pad mit viel Schimmer |
  | | `thick` | dickes, breit verstimmtes Pad |
  | | `moving` | Filter des Pads bewegt sich schneller und tiefer |
  | `bass` | `gritty` | leichte Zerrung im Bass |
  | `synths` | `warm` | Akkorde und Pad dunkler, Bass runder, Summe etwas dunkler |
  | `mood` | `dark` | Summe dunkler, Hi-Hats, Akkorde und Pad gedämpft |
  | | `bright` | Summe heller, Hi-Hats heller |
  | | `psychedelic` | mehr Echo und Hall, Chorus auf den Akkorden, tiefere Pad-Bewegung |
  | | `dreamy` | mehr Hall, Pad setzt etwas langsamer ein |
  | | `dusty` | die Summe wie von einer alten Kassette, mit dem Knistern einer Schallplatte |

- Die 26 Schlagworte ohne `dreamy` ändern **nur den Klang, nie den Ereignisstrom**: `buildEvents` liefert für denselben Track mit und ohne sie dieselben Ereignisse. `dreamy` behält seine alte `padWidth`-Verschiebung und kann deshalb weiterhin Ereignisse ändern. Der Klang liegt in einem Klangmodell (`resolveTimbre(tags)` in `native/core/src/timbre.h`), das nur das Audio liest.
- `withBreakouts` (Kategorie `development`) hat keine Wirkung auf Muster und Klang; mit Songform macht es beim Würfeln Breaks wahrscheinlicher (Abschnitt „Songform“). Unbekannte Kategorien und Schlagworte werden abgelehnt (`badTags`).
- Die Presets in `styles` führen alle zehn Kategorien (leere Liste, wo nichts gewählt ist); ihre Klang-Schlagworte sind: `funk` kräftig und knackig (Schlagzeug), gezupft (Bass), bissig (Akkorde), ohne `warm` (das dunkelte die ganze Mischung ab und arbeitete gegen `biting`); `psych` Fuzz-Bass, Chorus-Akkorde, anschwellendes und gläsernes Pad; `dreamy` räumliches Schlagzeug, runder Bass, weiche Akkorde, luftiges und anschwellendes Pad.
- Beschriftungen der Schlagworte, Stile, Schichten, Skalen und Modi stehen in `native/app/ui/i18n` (`category.<id>`, `tag.<Kategorie>.<id>`, `style.<id>`, `layer.<name>`, `scale.<name>`, `mode.<name>`).

## Seed-Regel

- Ein Track ohne `seed` ist gültig und bedeutet Seed 1: wiederholte Aufrufe liefern identische Ausgabe.
- Ein Track mit `seed` ist wiederholbar: gleiche Eingabe plus gleicher Seed ergibt denselben Strom (der Seed wird mit `>>> 0` zu einer 32-Bit-Zahl).
- Die Ausgabe für feste Seeds ist festgehalten: `native/core/tests/golden/parity.json` hält je Track der Prüfung (1143 Tracks) die Zahl der Ereignisse und eine Prüfsumme (FNV-1a) über jedes Feld jedes Ereignisses; `btg_parity_tests` vergleicht den Kern damit. Ändert sich der Strom gewollt, wird das mit `btg_parity_tests <Datei> --accept` übernommen und der Unterschied der Datei geprüft; dann ändert sich der Klang gespeicherter Tracks, was bewusst entschieden wird.
- Will ein Aufrufer Abwechslung, würfelt er selbst einen Seed (zum Beispiel eine Zufallszahl 1 bis 9999) und gibt ihn mit. Soll eine Übung immer gleich klingen, gibt er einen festen Seed mit.

## `buildEvents(track)` und der Ereignisstrom

`btg::buildEvents(trackJson)` (`generator.h`) berechnet vorab, ohne Audio, den nach `t` sortierten Strom (bei gleichem `t`: `chord`, dann `marker`, dann der Rest) als `std::vector<Event>`; `buildSong` gibt dazu Tempo, Seed und die Schläge je Takt, `eventsJson` den Strom als Text. Die Felder von `Event` stehen im Header. Der Track muss normiert und gültig sein (`normalizeTrack`, `validateTrack`).

```js
// Beispiel bei 120 bpm, lauter 4/4-Takte (ein Takt = 2 s): Takt 3 beginnt bei t = 6.0
{ t: 6.0,  bar: 3, beat: 0,   type: 'chord',  chord: { root: 'D', quality: 'min' } }   // ein Ereignis je Takt
{ t: 6.0,  bar: 3,            type: 'marker', name: 'fill' }                           // am Taktanfang
{ t: 7.25, bar: 3, beat: 2.5, type: 'hit',  layer: 'drums', name: 'snare', vel: 0.8 }  // 6.0 + 2.5 * 0.5
{ t: 7.25, bar: 3, beat: 2.5, type: 'note', layer: 'bass',  midi: 33, vel: 0.9, dur: 0.25 }
{ t: 7.5,  bar: 3, beat: 3,   type: 'note', layer: 'lead',  midi: 81, vel: 0.6, dur: 0.25 }    // Lead, wenn sein Job nicht off ist
{ t: 7.5,  bar: 3, beat: 3,   type: 'hit',  layer: 'percussion', name: 'congaHigh', vel: 0.5 } // Percussion, wenn die Schicht an ist
```

(Die echten Zeiten von `hit` und `note` weichen durch Swing und leichtes Timing-Jitter um wenige Millisekunden von der Rasterzeit ab.)

- `t`: Sekunden ab Start (auf 6 Stellen gerundet). `bar`: 0-basierter Takt. `beat`: 0-basierte Rasterposition im Takt in Schlägen (Sechzehntel = 0.25).
- `hit` hat `layer: 'drums'` und einen Namen aus `kick`, `snare`, `hat`, `openHat`, `tomHigh`, `tomMid`, `tomLow`, `crash`, `sideStick`, `rimshot`, `ride`, `rideBell`, `hatHalf`, `hatPedal` (den `crash` gibt es nur mit `form`). Die sechs letzten setzt die Artikulations-Schicht (mit `ornaments: 0` kommen sie nicht vor); wer sie nicht kennt, spielt den Grundschlag aus `DRUM_FALLBACK` (`native/core/src/sampler.cpp`: Snare, Snare, Hi-Hat, Hi-Hat, offene Hi-Hat, Hi-Hat). Geisternoten sind `snare` mit `vel < 0.3`.
- `hit` mit `layer: 'percussion'` hat einen Namen aus `shaker`, `tambourine`, `congaHigh`, `congaLow`, `bongoHigh`, `bongoLow`, `claves`, `cowbell`; die Anschläge liegen unter 0,8, die Schicht spielt hinter dem Schlagzeug. Welche Namen vorkommen, bestimmt `jobs.percussion` (`mixed`: Shaker, Tamburin und Congas; `congas`: `congaHigh` und `congaLow`; `bongos`: `bongoHigh` und `bongoLow`; die übrigen je ihr eigener Name).
- `note` hat `layer` `bass`, `chords`, `pad` oder `lead`, `midi`, `vel` (0 bis 1) und `dur` in Sekunden. Der `lead` ist einstimmig, liegt zwischen MIDI 72 und 88 (eine Oktave über den Akkorden) und nimmt Töne der Tonleiter der Tonart (Moll: Moll-Pentatonik, Dur: Dur-Pentatonik, Dorisch: dorisch) und des Akkords im Takt; seine Aufgabe (`jobs.lead`) bestimmt das Muster: `fills` kurze Phrasen am Taktende in der zweiten Hälfte eines Abschnitts, `arpeggio` einen Lauf durch die Akkordtöne, `melody` lange, spärliche Töne, `callResponse` eine Phrase und im nächsten Takt die Antwort; `off` liefert nichts. Ausnahme `riff`: eine Boogie-Linie in Achteln (Grundton, darüber Quinte, Sexte, Septime, Sexte), tief zwischen MIDI 45 und 67, mit Sexte und Septime aus der ganzen Tonleiter der Tonart (im Shuffle immer große Sexte und kleine Septime). Ausnahme `seq8` und `seq16`: ein festes Muster über die Akkordtöne, zwischen MIDI 64 und 86. Töne einer Sequenz (auch der des Basses) haben `art` `step`: Das Glide des Model D nimmt dort höchstens ein Drittel des Tons ein.
- `marker` mit `name: 'fill'` sitzt am Anfang des Takts, der das Schlagzeug-Fill enthält. Mit `form` kommt je Teil ein `marker` mit `name: 'section'`, `kind` (Typ des Teils) und `index` (Platz in `sections`) am Teilanfang (`beat: 0`) dazu, und der Schlag `crash` (Abschnitt „Songform“); ohne `form` gibt es weder den Marker noch den Crash.
- Ausgeschaltete Schichten fehlen im Strom; `chord` und `marker` gibt es immer (`section` nur mit Form). Im Arrangement spielt der `lead` dort, wo die Akkorde spielen, die Percussion dort, wo das Schlagzeug spielt (`follows`, Tabelle `layers` in `music.json`). Mit `lead: off` und ausgeschalteter Percussion ist der Strom bitgleich wie vor diesen Schichten.

## `chordTimeline(track)`

`chordTimeline(track)` (`native/core/src/harmony.h`, ohne öffentlichen Header) liefert ein Eintrag je Takt für `length` Takte (mit `form` die Summe der Teile, die Folge beginnt in jedem Teil neu), genau so berechnet wie die `chord`-Ereignisse:

```js
chordTimeline(track) // [{ time: 0, bar: 0, chord: { root: 'A', quality: 'min' }, durationSec: 2.666667 }, ...]
```

`time` ist der Taktanfang in Sekunden (gleich `t` des `chord`-Ereignisses), `durationSec = beats * 60 / bpm`. Beides auf 6 Stellen gerundet. Für mehrere Durchläufe verschiebt der Aufrufer `bar` um `loop * length` und `time` um die Summe der `durationSec`. Den Schlag, an dem ein Takt beginnt, gibt `btg::barStart` (`generator.h`).

## Prüfung

`btg::validateTrack(trackJson)` (`btg/track.h`) liefert `[{ code, params }]` als Text (`[]` heißt gültig) und wirft nie (auch nicht bei Text, der kein JSON ist: der gilt als `null`). Es meldet die Codes in der Reihenfolge der Web-Version; die Standardwerte setzt vorher `normalizeTrack` ein, `validateTrack` akzeptiert also auch Teil-Tracks wie das alte Format von Interactive Scales. Es gibt 17 Codes: `emptyBars`, `badBpm`, `unknownQuality`, `badBeats`, `badLength`, `badKey`, `badBar`, `badTags`, `badMeter`, `badComplexity`, `badLoose`, `badOrnaments`, `badGroove`, `badVoice`, `badJob`, `badForm`, `badChange` (ein `change`, das kein Objekt ist, dessen `at` nicht zwischen 1 und `beats` − 1 liegt oder dessen Akkord keinen Notennamen als Grundton oder eine unbekannte Art hat; `params.bar`) (`badMeter`, `badComplexity`, `badLoose`, `badOrnaments` und `badGroove` tragen den Wert als `params.meter`, `params.complexity`, `params.loose`, `params.ornaments`, `params.groove`; `badVoice` trägt `params.layer` und `params.voice`, bei einer ungültigen Variante als `id/variante`; `badJob` trägt `params.layer` und `params.job`; `badForm` trägt `params.reason`, ein kurzes englisches Stichwort: `form` (kein Objekt), `sections` (keine Liste, leer oder mehr als 64 Teile, oder ein Teil kein Objekt), `type`, `bars`, `level`, `density`, `transition`, `crash`, `locked`, `feel` oder `length` (Summe über 512); jedes Stichwort höchstens einmal). `badTags` trägt `params.category` und `params.tag`, soweit bekannt (kein Objekt: leere `params`). Die Texte der Meldungen stehen in `native/app/ui/i18n` (`err.<code>`).

## Entfallen mit der Web-Version

Diese Teile der früheren Fassung beschrieben etwas, das nur die JavaScript-Version hatte (nachzulesen am Tag `web-final`, `git show web-final:docs/interface.md`):

- Der JavaScript-Einstieg `src/index.js` mit `play(ctx, track, options)` und seinem Handle (`setLayer`, `setLevel`, `setMaster`, `setPan`, `setTempo`, `setTimbre`, `setVoices`, `setTuning`, `setTrack`, `stop`), `loadVoices`, `createInstruments`, `t`, `setLanguage` und `getLanguage`. Den Platz von `play` nimmt in der App `Engine` (`btg/engine.h`) ein; die Sprache liegt in `native/app/ui/i18n`.
- Die Abbildung der Funktionen von Interactive Scales (`buildEvents(track, loops)`, `playBacking`, die `?bpm=`-Überschreibung) auf diese Schnittstelle.
- Die Anleitungen „So ergänzt man eine Akkordart“, „… einen Groove“ und „… eine Stimme“ (sie nannten Dateien unter `src/core`, `src/audio` und `src/i18n` und die Tests unter `tests/e2e`; die Tabellen sind jetzt die Dateien in `native/core/data`).
- Die Web-Audio-Umsetzung der Stimmen im Einzelnen (Graph je Ton, `createInstruments`, `whenReady` und `voiceStatus`, der Cache der Packs in der Cache API) und der Stand ihrer Feinwerte im Browser.
- Die Beschreibung der Web-Oberfläche: die Spielseite, die Stimmenwahl, die Aufgaben, das Profilfenster mit Baum, Auswahl, Export, Import, Rückgängig und Ziehen, die Hörhilfen `render-harness.html` und `spectrogram.html` und `scripts/render-form.mjs`, `render-organ.mjs`, `render-ab.mjs`, `render-full.mjs`, `render-check.mjs`. Die Oberfläche der App beschreiben `native/PROTOKOLL.md` (Aktionen, Zustand, Nachrichten) und `README.md`; die Seite „Hörprobe“ der App ersetzt die Hörprobe-Seite.
- Der Golden-Test `tests/core/golden.test.js` (SHA-256 des Stroms für drei Stile); an seiner Stelle steht `native/core/tests/golden/parity.json`.
