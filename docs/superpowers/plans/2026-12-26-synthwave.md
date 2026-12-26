# Stil „Synthwave“: Entwurf und Plan

> Ausgeführt mit superpowers:executing-plans in einer Sitzung. Freigabe: Der Nutzer hat die Arbeitsliste für die Nacht freigegeben (2026-12-25), weitere Entwürfe gibt die Sitzung selbst frei.

**Ziel:** Ein zehnter Stil mit drei Spielarten, eine davon rau und treibend. Er benutzt, was die drei Zweige davor gebracht haben: Model D für Akkorde und Pad, Drohne, Sequenz.

**Gezählt** (`C:\dev\song-study`, `synth-band.txt`, `seq-bass.txt`, `seq-arp.txt`; 140 Songs, 19 Künstler aus Synth-Pop, jeder Künstler zählt einmal. Synthwave selbst ist nicht dabei):

| | |
|---|---|
| Tempo | 95 / 112 / **121** / 128 / 140 (10/25/50/75/90 %). Anleitungen für Synthwave nennen 80 bis 120 |
| Kick | auf allen Vierteln 28 % (12 Künstler), 1 und 3 17 % (10), dazu „2 und“ 9 % (6) oder „3 und“ 5 % (4). Im Song bleibt sie: 58 % fast nie durchgehend, 31 % fast immer, 11 % gemischt |
| Snare | auf 2 und 4 82 % (18). Halbes Tempo kommt nicht vor, Fills in 2 % der Takte |
| Hi-Hat | Achtel 26 % (12), Sechzehntel 20 % (10), Viertel 11 % (9), nur Off-Beats 4 %; offen meist nur auf „4 und“ 29 % (9) |
| Bass | Achtel durch 25 % (13), Galopp und durchgehende Sechzehntel je 5 bis 6 Künstler |
| Synths | gebrochene Akkorde 35 % (10), Linien aus wenigen Tönen 33 % (11), Akkordfiguren 12 %; Flächen liegen (39 %, 17) |
| Swing | keiner |

**Regeln**

- Der Stil hat `band: 6`. Diese Nummer ist sein Plan: Er gilt in 4/4 mit jedem Schlagwort, anders als bei den neun Stilen davor, die ihre Schlagworte unterscheiden. `softMood` und `isNewBlues` gelten bei 6 nicht, `profileOf` gibt `rock`.
- **Spielarten** (`BandWay`, gewürfelt aus `band` → `way`): `cruising` 40 %, `galloping` 35 %, `machine` 25 %.

| | cruising (ruhige Fahrt) | galloping (Galopp) | machine (rau) |
|---|---|---|---|
| Kick, je Song | 1 3 (4), {0,6,8} (2,5), {0,8,10} (2), Viertel (3) | Viertel | Viertel (4), {0,6,10} (1), {0,3,8,10} (1), im Refrain immer Viertel |
| Hi-Hat, je Song | Achtel .6, Sechzehntel .25, Viertel .15 | Achtel .4, Sechzehntel .3, offene Off-Beats .3 | Achtel .5, offene Off-Beats .5 |
| Bass (`jobs.bass`) | `seq8` | `seq16`, Galopp | `seq16`, die Muster mit Pausen und ohne |
| Akkorde | Arpeggio in Sechzehnteln in der Strophe (60 %) oder überall, sonst liegende Akkorde | Akkordfigur aus 3 bis 5 Schlägen; in der Hälfte der Songs in der Strophe Arpeggio in Achteln | 3 bis 5 kurze Schläge (Synth 60 %) oder ein Synth-Riff auf fast jedem Achtel (40 %) |
| Tempo | 104 (88 bis 124) | 104 (88 bis 124) | 132 (124 bis 144) |
| Pad | wie der Stil | wie der Stil | immer Synth: Drohne 70 %, sonst dunkle Fläche |

  Nur einer läuft in Sechzehnteln, Bass oder Akkorde: zwei zugleich sind Matsch.
- Snare immer 2 und 4. Sechzehntel der Hi-Hat nur bis 120 BPM (höchstens acht Schläge je Sekunde, wie gezählt). Offene Hi-Hat auf Schritt 14 des zweiten Taktes in der Hälfte der Songs. Mit 25 % geht eine andere Kick im Refrain auf Viertel.
- Am Ende einer Phrase füllt niemand, am Ende eines Teils das Schlagzeug. Pausen wie der Regler sagt.
- **Auf dem Raster:** kein Streuen und kein Microtiming bis zur Mitte des Reglers „Locker“, darüber wächst beides bis zum Vollen.
- **Der Stil setzt die Sequenz:** Mit jeder Variante bekommt der Bass die Aufgabe seiner Spielart, bis eine von Hand gewählt wird (`synths.bass.jobHand`, bis zum nächsten Stil). Klänge je Spielart: `styles[].synth.<Schicht>.ways.<Spielart>.presets`.
- **Klang:** Schlagzeug und die Grundstimmen sind die klassischen Synths, der Model D würfelt sich mit hoher Chance dazu (Bass immer, Akkorde 85 %, Pad 70 %, Lead 80 %). Zwei neue Bass-Presets: `runner-bass` (kurz, sauber) und `dirt-bass` (verzerrt, das Filter wandert langsam). Tempo 104 (88 bis 124), Akkordfarbe Dreiklänge.
- Akkordfolgen: Gewichte für die Moll-Folgen über VI und VII (eigene Wahl, die Akkorde der Songs sind nicht gezählt).

**Nicht dabei:** Gated Reverb der Snare, ein eigenes Sampling eines Drumcomputers, ein Teil nur mit Bass ohne Kick (23 % der Songs).

**Nachgebessert nach dem Hören** (2026-12-26): Der raue Weg war dem Nutzer „etwas sehr ruhig, um mit LMNC verglichen zu werden“. Er lief mit 104 BPM und ein bis zwei Akkordschlägen je Takt, Hard Rock daneben mit 148. Songs von Look Mum No Computer liegen nach Schätzungen aus dem Netz bei 86, 111, 133 und 140 BPM. Die Tabelle oben zeigt den neuen Stand.

## Aufgaben

1. **Plan der Band:** `band_synth.cpp` mit `planSynth` und `synthwaveWay(seed)`; `BandWay` und `BandBar::synthwave()`; `planBand`, `playsBand`, `profileOf`, `softMood`, `isNewBlues`, `planKey`, `compingOf`, `drumProfile`; Raster in `buildSong`; Muster je Spielart in `sequence.cpp`. Test: Block `synthwave` in `test_band.cpp` (Anteile der Spielarten, Kick, Snare, Hi-Hat nach Tempo, Akkorde, Raster, Schlagworte ändern den Plan nicht, zweimal dasselbe).
2. **Tasten:** Spielweisen je Spielart in `keys.cpp`, Arpeggio in Sechzehnteln ohne Lücken. Test im selben Block: nie Bass und Akkorde zugleich in Sechzehnteln.
3. **Daten und Sitzung:** Stil in `music.json`, zwei Presets in `sound.json` (eingepegelt), Aufgabe des Basses in `session.cpp`, Texte, Stilkarte, Doku. Test in `test_logic.cpp`: Aufgabe und Presets je Spielart, Wahl von Hand, nächster Stil, Profil; Zahl der Stile in den Oberflächen-Tests.
4. **Messen, Hörpaare, Durchsicht, Übergabe.** Lautheit je Spielart gegen die anderen Stile, Bass gegen Kick, Schlagzeug-Stimmen im Vergleich.

## Review Focus

- Ein Song mit 3/4, 6/8 oder Swing im neuen Stil: spielt, ohne Plan oder mit Swing, nichts fehlt.
- Gitarre, E-Piano oder Orgel statt Synth; Akkorde aus, Schlagzeug aus.
- Wechsel in den Stil und wieder hinaus: Bass-Aufgabe, Stimmen, Akkordfarbe.
- Automatische Wahl abgeschaltet: Der Stil klingt auch ohne Model D.
- Ein Profil, das im Stil gespeichert ist, in einem anderen Song.
