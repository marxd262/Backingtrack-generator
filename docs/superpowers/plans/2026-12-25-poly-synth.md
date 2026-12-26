# Mehrstimmiger Model D für Akkorde und Pad (Runde 1): Bauplan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans, inline.

**Ziel:** Akkorde und Pad spielen den Model D mit bis zu vier Tönen durch einen Filter, mit Chorus, eigenen Presets, Fenster, Schnellreglern und automatischer Wahl.

**Aufbau:** `ModelD` lernt bis zu acht Töne (vier klingende und die ausklingenden davor); mit einem Ton rechnet er Bit für Bit wie bisher. Eine Stimme `modeld/poly` für `chords` und `pad`, Werte und Presets in `sound.json`, die Sitzung behandelt vier statt zwei Synth-Schichten.

**Spec:** [2026-12-25-poly-synth-drohne-design.md](../specs/2026-12-25-poly-synth-drohne-design.md)

## Global Constraints
- Bass und Lead mit Model D: Sample für Sample wie vorher. Gespeicherte Songs: gleiche Noten.
- Höchstens vier Töne je Anschlag; Akkorde und Pad zusammen höchstens 10 % eines Kerns.
- Stimmen heißen `chords/modeld/poly` und `pad/modeld/poly`, Anzeige „Synth (Model D)“.
- Kein Amp hinter dem Synth. Texte auf Deutsch und Englisch, ohne Markennamen.

## Review Focus
- Alte gespeicherte Synth-Werte ohne `chorus` (Sitzung, eigene Presets, Profile) laden weiter.
- Ein Griff mit mehr als vier Tönen (weites Pad ohne Plan, Akkorde mit None).
- Stimme wechseln, während Töne klingen; Stopp; Sprung im Song; Schleifenende.
- Blockgröße 64 und 256 klingen gleich.
- Der Wurf des Stils ersetzt eine Gitarre durch den Synth und gibt sie zurück: Amp, `keys` und Anzeige stimmen.

### Task 1: Der Klangbaustein
**Dateien:** `native/core/src/modeld.h/.cpp`, Test `native/core/tests/test_modeld.cpp`
**Schnittstelle:** `void ModelD::setPoly(bool poly, bool tied)`; `tied` (Pad): gemeinsame Töne klingen weiter, geänderte gleiten bei eingeschaltetem Glide ohne neuen Anschlag; sonst (Akkorde) schlägt jeder Anschlag neu an, auch die Filter-Hüllkurve. `static constexpr int TONES = 8`.
- [ ] Tests zuerst: vier Töne je auf 1 Cent; Aliasing eines hohen Vierklangs wie beim einstimmigen; kein Sprung, wenn ein Ton kommt, geht, gleitet (größter Schritt höchstens doppelt so groß wie im Klang davor); gemeinsamer Ton beim Pad ohne Einbruch, beim Akkord mit neuem Anschlag; Blockgröße 64 gegen 256; neunter Ton: endlich, ohne Knacken; Kosten mit vier Tönen gedruckt.
- [ ] Vergleich alt gegen neu mit einem Ton über alle Presets, Glide, Vibrato, Schalterwechsel: Bit für Bit (Wegwerfprogramm mit der alten Datei).
- [ ] Umsetzen: je Ton Oszillatoren, Tonhöhe, Anschlagstärke, Lautstärke-Hüllkurve; gemeinsam Rauschen, Drive, Filter, Filter-Hüllkurve, LFO. Der lauteste Ton regelt den Ausgang, die anderen zählen im Verhältnis zu ihm vor dem Filter. Tastaturverfolgung nach dem tiefsten Ton, geglättet. Zwischenwerte merken (`exp2`, `exp`), damit es schneller wird.

### Task 2: Werte, Presets, Stimme, Sitzung
**Dateien:** `sound.json`, `music.json`, `synth_values.*`, `voices/modeld.cpp`, `sampler.*`, `patch.h` (`MONOS` 8), `engine.cpp`, `keys.cpp` (`instrumentOf`), `generator.cpp` (höchstens vier Töne), `session.cpp`, `profiles.cpp`; Tests `test_engine.cpp`, `test_logic.cpp`, `test_band.cpp`
- [ ] Tests zuerst: Stimme klingt auf beiden Schichten; `chorus` macht den Klang stereo und steht nur dort; alte Werte ohne `chorus` laden; `setVoice`, Presets, Speichern, Anhören, Profil für `chords` und `pad`; Plan der Tasten nimmt `modeld` als `synth` (gleiche Noten wie der klassische Synth); kein Amp; Wurf je Stil und Rückgabe.
- [ ] Neuer Wert `chorus` (0 bis 10, Voreinstellung 0). Je fünf Presets, Namen wie im Entwurf.
- [ ] Automatische Wahl: Funk 10/20 %, Psychedelic 15/35 %, Dreamy 20/35 % (Akkorde/Pad).

### Task 3: Oberfläche
**Dateien:** `synth-panel.js`, `app.css`, `de.js`, `en.js`; Test `native/tests/ui/synth-panel.spec.js`
- [ ] Reiter Bass, Akkorde, Pad, Lead, eigene; Schnellregler Akkorde Cutoff/Emphasis/Kontur, Pad Cutoff/Emphasis/Chorus; Chorus im Fenster nur bei Akkorden und Pad.

### Task 4: Pegel und Messung
- [ ] `synth-levels.mjs` kann `chords` und `pad` (gegen den klassischen Synth), Trims schreiben; Kosten in echten Songs messen; Mitten und Knackser messen.

### Task 5: Abschluss
- [ ] `PROTOKOLL.md`, `UEBERGABE.md`, alle Tests, Durchsicht mit frischem Blick, eine Korrekturrunde, sechs Hörpaare.
