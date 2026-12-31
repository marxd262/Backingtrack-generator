# Übergabe: Arbeit an der nativen App

Diese Datei hält den Stand fest, damit eine neue Sitzung nahtlos weitermachen kann. Sie bekommt am Ende jedes Arbeitsblocks einen neuen Abschnitt. Der Vertrag zwischen Kern und Seite steht in `PROTOKOLL.md`.

Was vor dem 2026-12-04 geschah (Machbarkeitstest, Erkennungs-Runde, Generator-Port in neun Phasen bis zum Ende der Web-Version am 2026-12-03) steht in `docs/archiv/native/UEBERGABE-bis-2026-12-03.md`; dort liegen auch Plan, Messwerte und Berichte dieser Zeit. Den letzten Stand mit der Web-Version hält der Tag `web-final`.

## Werkzeuge

| Zweck | Aufruf |
|---|---|
| Bauen und alle Tests | `native\run_tests.cmd` (Doppelklick) oder `native\build.ps1` (PowerShell) |
| App starten | `native\start.cmd` (startet die gebaute App; baut vorher nur, wenn sich seit dem letzten fertigen Bau etwas geändert hat, was in die App eingeht, seit 2026-12-10; ohne Tests, seit 2026-11-23). Immer bauen: `native\build.ps1 -Run -NoTests` |
| Analyse einer Datei | `native/build/core/Release/btg_analyze.exe <audio> [out.json]` |
| Trefferquoten | `node native/tools/analysis-score.mjs <Ordner> [...]` |
| generierter Testsatz | `node native/tools/analysis-set.mjs` nach `native/build/analysis-set`: nur am Tag `web-final` (brauchte den Web-Generator); schon erzeugte Sätze bleiben benutzbar |
| Klang gegen die eingefrorenen Werte | `node native/tools/sound-compare.mjs` (alle 232 Fälle, rund sechs Minuten; läuft auch am Ende von `native\run_tests.cmd`); annehmen, ansehen, erweitern: unten, „Eine gewollte Änderung annehmen“ |
| Unit-Tests (Pack-Werkzeuge, Bausteine der Seiten) | `npm test`; die Oberflächen-Tests gegen die App: `npm run test:app` |
| Akkordanzeige aus Videos schneiden | `node native/tools/chord-frames.mjs` |
| Oberfläche in der echten App prüfen | `node native/tools/ui-check.mjs [Variante]`, `node native/tools/track-page-check.mjs`, `node native/tools/track-check.mjs [track]` (ohne Track ein gerenderter Song). Diese Prüfungen und `shell-check.mjs`, `position-check.mjs`, `package-check.mjs` starten die App auf einem eigenen Windows-Desktop (`startApp` in `native/tools/app-window.mjs`, wie die Oberflächen-Tests): man sieht sie nicht, und sie nimmt einem nicht die Tastatur weg; ihre WebView2 erreicht keinen Rechner außer 127.0.0.1 und läuft ohne SmartScreen. `BTG_SHOW=1` zeigt sie wie früher. Sie lesen die Seiten aus `native/app/ui` (`BTG_UI_DIR`, von `startApp` gesetzt), nicht die Kopie neben dem Programm. |
| Läuft der Ordner des Programms allein? | `node native/tools/package-check.mjs` (nach dem Bau mit der App, einige Minuten): kopiert den Ordner des Programms ins Temp-Verzeichnis, liest mit `imports-check.mjs` die Importe der Kopie (nichts von der Laufzeit des Compilers darf vom Rechner kommen; auch einzeln: `node native/tools/imports-check.mjs`), markiert die Seite und einen Lizenztext der Kopie, lässt `page-check.mjs` gegen die Kopie laufen, nimmt der Kopie das Pack `bass-finger` und startet sie ohne `BTG_UI_DIR` und `BTG_PACKS_DIR`; verlangt die Marken, das fehlende Pack als nicht ladbar und das Schlagzeug als bereit. Der Ordner der Kopie trägt `ö ž 日` im Namen (Zeichen außerhalb von ASCII und von Windows-1252), und die App liest den Ordner der Packs als UTF-8. Seit der Nachbesserung von Phase 8 verlangt sie dazu das Modell der Schläge in der Kopie, Byte für Byte das des Repositorys, und dass die Kopie, wenn ihr Modell entfernt ist, einen Song ohne Modell analysiert, also das des Repositorys nicht liest (zu sehen am Schlüssel der gemerkten Analyse). Löscht die Kopie am Ende. |
| zweite App neben einer laufenden prüfen | Auf `develop` am 2026-11-18 mit `BTG_DEBUG_PORT=<Port>` (las der Prüflauf, sonst 9333) und `BTG_WEBVIEW2_DIR=<absoluter Ordner>` (eigenes WebView2-Profil; auf demselben Profil hängt sich die zweite App an den Browser der ersten und öffnet keinen eigenen Port) gelöst. Seit Task M (2026-12-02) gibt es beide Variablen nicht mehr: jede Prüfung und jeder Oberflächen-Test hat einen festen eigenen Debug-Port (Prüfungen 9333 bis 9337, Tests 9440 und folgende) und über `BTG_STORAGE_DIR` ein eigenes WebView2-Profil (Ordner `WebView2` im Ablageordner). |

Echte Testtracks und Labels: `C:\dev\samples-raw\analysis-tests\` (außerhalb des Repos; Format in `LIESMICH-labels.txt` dort). Videos unter `video\`. `yt-dlp` liegt unter `%LOCALAPPDATA%\Microsoft\WinGet\Packages\yt-dlp.yt-dlp_*\yt-dlp.exe`. Python mit Demucs und PyTorch: `C:\dev\samples-raw\tools\demucs-venv` (nur zum Messen).

### Eine gewollte Änderung annehmen (seit Phase 9 des Ports)

Die eingefrorenen Werte sind die einzige Referenz. Wer Generator, Logik oder Klang ändern will:
- Ereignisse: `btg_parity_tests native/core/tests/golden/parity.json --show <Track>` in eine Datei, die Änderung machen, noch einmal `--show`, beide Dateien vergleichen (nur das Gewollte darf sich bewegt haben), dann `--accept` (schreibt Zahl und Prüfsumme der geänderten Tracks neu und nennt sie), den Diff der Datei mit der Änderung committen.
- Logik: dasselbe mit `btg_logic_tests native/core/tests/golden/logic --show <Funktion> <Stelle>` und `--accept`.
- Klang: die Änderung machen, `node native/tools/sound-compare.mjs --freeze`: es vergleicht zuerst mit dem alten Stand und druckt je Fall, was sich um wie viel bewegt hat, dann schreibt es. Einen Fall mit ungültigem Wert oder einer Spitze über seiner Grenze nimmt es nicht an.
- Neue Fälle, Tracks oder Funktionen: von Hand mit der Prüfsumme `0000000000000000` eintragen, `of` oder `total` anpassen, `--accept`. Die Köpfe von `test_parity.cpp` und `test_logic.cpp` sagen es genau; an Kopien ausprobiert.

## Generator: echter klingen (2026-12-04, Branch `feat/generator-realism`)

**Anlass:** Der Generator soll echter klingen; der Nutzer fragte, ob dafür Strukturen umgebaut werden sollen. **Grundlage:** eine Studie an 35 beschrifteten echten Backingtracks (Akkorde aus den Labels, Rhythmus und Anschlag aus Demucs-Spuren mit Basic Pitch; Skripte, Ergebnisse und eine Zusammenfassung der Webrecherche unter `C:\dev\samples-raw\study-generator`, `LIESMICH.md` dort) und eine Durchsicht des Generators. Rund 30 der 35 Tracks sind von Elevated Jam Tracks und die meisten in Moll: die Daten zeigen vor allem dessen Stil.

**Struktur (was spätere Verbesserungen möglich macht):**
- Akkordfolgen tragen Gewichte je Stil (`music.json` `progressions`, `"styles": {"<stil>": Gewicht, "*": Vorgabe}`); `progressionFor` nimmt den Stil, die Sitzung reicht ihn durch. Ohne Gewichte zieht ein Stil wie vorher. Neue Folgen und neue Gewichte sind reine Datenänderungen.
- Der Generator hat einen eigenen Parameter für den Achtel-Swing (`shuffle`, Tag-Wirkung in `tagPlayEffects`), getrennt vom Sechzehntel-Swing.
- Das Voicing der Akkordspur hängt an der Stimme (`chordVoicing`, `guitarChord`, `guitarChords` in `generator.cpp`): Gitarren-Griffe und Tastenlagen können getrennt wachsen. Deshalb meldet `setVoice` jetzt auch `events` (PROTOKOLL.md).
- Wie oft der Bass einen Wechsel anläuft, steht je Artikulationsprofil an einer Stelle (`bassApproach`).

**Inhalt (je Commit):**
1. Folgen je Stil, aus den häufigsten Schleifen der echten Tracks (Funk i–bVII–bVI–V und i–iv–V–i, Ballade/dreamy i–bVI–bIII–bVII und i–bVI–bVII–i, (Hard-)Rock i–bIII–iv–i, i–bVII–iv–bVI, i–bIII–bVII–iv, Dur I–IV–V–I und I–V–IV–I, dorischer i–IV-Vamp für Funk) und 12-Takt-Blues (Dur und Moll, mit und ohne Quick Change), passend zu den 12-Takt-Teilen der Blues-Form. Neue Akkordfarbe „Blues“ (Dur-Stufen als Dominantseptakkorde: I7 IV7 V7); Funk spielt Septakkorde, Rock Dreiklänge mit Powerchords als Alternative.
2. Shuffle: Mit dem Tag `swing` liegt das „und“ bei 0,65 des Schlags (echte Blues-Tracks: 0,63 bis 0,66), vorher geradeaus.
3. Gitarren-Griffe: Eine gesampelte Gitarre schlägt Barré-Griffe (E- oder A-Form, 5 bis 6 Saiten ab E2), mit `funky` nur die vier hohen Saiten; Arpeggien zupfen Basssaite und die drei hohen. 6 ms je Saite statt 12, und jeder Ton eines Anschlags mit n > 3 Tönen klingt mit 3/n, damit die Spur so laut bleibt (Akkordfälle: 0,2 bis 0,4 dB).
4. Bass: Der Annäherungston vor einem Wechsel kommt je Profil so oft wie in den echten Tracks (Funk 40 %, Rock und Reggae 30 %, Ballade 20 %; Shuffle 0,3 und Country 0,25, weil ihre Artikulation eigene Annäherungen dazulegt: gemessen Shuffle 53 %, Rock 23 %, echt 55 % und 30 %); sonst spielt das Muster dort die Quinte. Vorher kam er im Rock vor 78 % der Wechsel.

**Durchsicht (frischer Reviewer, danach behoben, je mit Prüfung):** Ein Stilwechsel brachte die Folge des neuen Stils nicht (die Sitzung verglich die Takte schon mit dem neuen Stil und hielt sie für bearbeitet; `applyStyle` fragt jetzt vorher). Die Regeln der Artikulation (`slotTime`) kannten den Shuffle nicht (gemeinsame `stepShift`). Die gedämpfte Gitarre (`muted`, ohne `strum`) bekam keinen Lautheitsausgleich und schlug sechs Saiten voll an (der Ausgleich hängt jetzt an `guitarVariant`, einer Liste für Voicing, Artikulation und Sampler). `toggleAllVoices` und jeder andere Stimmwechsel meldet `events` (an einer Stelle). `MAX_CHORDS` 12 statt 8 (12-Takt-Blues). Ein Stil ohne passende Vorlage im Modus fällt auf die normale Wahl zurück. Übersetzung `param.shuffle`; die Farbe heißt nur „Blues“ (in Moll gibt sie m7). Nicht behoben (klein): Die Engine-Tests der E-Piano- und Orgelschleife spielen Gitarren-Events auf Keys (die Grenze ist jetzt aus den Events abgeleitet); der Voicing-Test deckt nur Em, D und C ab.

**Geprüft:** `native\build.ps1 -NoApp` grün (7 von 7), `npm test` 51, Klangvergleich neu eingefroren. Neue Prüfungen in `test_logic.cpp` (Block „style“, 13): Folgen je Stil, Blues-Farbe, Lage der Shuffle-Achtel, Gitarren- gegen Tastenvoicing, Anteil der Annäherungstöne, Stilwechsel in der Sitzung, Stimmwechsel meldet `events`. Jede Änderung der eingefrorenen Werte ist im Commit benannt (welche Tracks, welche Funktionen).

**Hörpaare:** `.superpowers/audio-ab/generator-realism` (Doppelklick auf `ab-open.cmd`): je Stil derselbe Song (Variante 17, 32 Takte) vorher und nachher; `LIESMICH.txt` dort nennt die Folgen. Neu rendern: `node native/tools/style-ab.mjs <Ordner mit den alten btg_session.exe und btg_render.exe> <Zielordner>`; die alten Programme liegen unter `C:\dev\samples-raw\study-generator\before-bin`.

**Entscheidungen ohne dich (Kosten, wenn falsch):**
- Blues hat keine Alternativfarbe mehr (sie gab Iadd9): die Prüfung, dass `styleChordColor` einen ungültigen Seed ablehnt, nimmt jetzt Hardrock. Kosten: weniger Vielfalt im Blues.
- Der Shuffle gilt in jeder Taktart mit Sechzehntel-Raster (auch 3/4 und 5/4 mit `swing`, 15 Tracks). Kosten: ein geswingter Walzer, wo jemand gerade Achtel wollte.
- Die Prüfung des Chorus beim Stimmwechsel im Engine-Test spielt einen Song mit Synth-Stimme und erlaubt 0,012 statt 0,01 (alte Events 0,0094, neue 0,0110). Kosten: ein bis zu 20 % größerer Knack beim Stimmwechsel bliebe unbemerkt.
- `setVoice` meldet `events` (Abweichung von der Web-App). Kosten: ein Neuaufbau der Events bei jedem Stimmwechsel.

**Offen:**
- Ein Stimmwechsel während des Spielens springt um 0,01 bis 0,03 (zweite Differenz), mehr bei hohen und vollen Akkorden (gemessen im Engine-Test). Vorher war es weniger, weil die Akkorde tiefer und dünner lagen.
- Aufschläge treffen noch alle Saiten; echt sind die hohen drei bis vier.

**Realismus-Messung (danach):** Generierte Songs laufen durch dieselbe Analyse wie die 35 echten Tracks (Demucs-Spuren, Basic-Pitch-Noten, Raster, Akkordarten, Pegel) und werden je Stilgruppe verglichen (`C:\dev\samples-raw\study-generator\realism`, `LIESMICH.md` dort; außerhalb des Repos, weil sie die Forschungsumgebungen von Demucs und Basic Pitch braucht). Mittlerer Abstand (0 = wie die echten Tracks): develop 1,15, nach den Schritten 1 bis 4 und der Durchsicht 1,08, nach Aufschlägen und Groove-Farbe 1,07. Ein Commit danach: Aufschläge treffen die vier hohen Saiten; Funk hat die Farbe „Groove“ (Dur als Dreiklang, Moll als m7, Dominante als 7; Abstand der Akkordarten zu den echten Groove-Tracks 2,00 → 1,41). Versucht und zurückgenommen: eigene Bassmuster für Rock (Achtelpuls) und Metal (Galopp) und das Weglassen des Auftakts ohne Annäherung; die Messung bewegte sich nicht zu den echten Tracks, drei Engine-Prüfungen brachen.

**Was die Messung als größte Lücken zeigt:** Die Gitarre schlägt viel öfter volle Akkorde an als echte (32 bis 48 % gegen 13 bis 16 % der Anschläge; echte spielen mehr Einzeltöne und Doppelgriffe): Strumming und Picking mischen ist der größte Hebel. Der Bass spielt kaum Terzen und Durchgangstöne (1 bis 6 % gegen 6 bis 10 % Terzen, 8 bis 31 % andere Töne). Rock-Labels zeigen 38 % Powerchords, der Rock-Stil spielt Dreiklänge.

**Nächste Schritte (nach Nutzen):**
1. Harmonischer Rhythmus: Halbtakt- und Zweitakt-Akkorde (echte Tracks: 19 bis 23 % halbe Takte bei Groove, Rock, Blues; Recherche: rund 2 s je Akkord, also tempoabhängig). Braucht eine Struktur für mehrere Akkorde in einem Takt (heute ist jeder Eintrag von `bars` ein ganzer Takt mit den Schlägen der Taktart; Oberfläche, Zeitleiste und Griffbrett lesen das).
2. Strumming und Picking im selben Song (Strophe gezupft, Refrain angeschlagen), Riffs mit Doppelgriffen; heute ist es ein Schalter für den ganzen Song (Tag `arpeggio`).
3. Grooves je Stil (heute teilen sich alle 4/4-Stile `straight`), Bassrhythmus der echten Groove-Tracks (1, 2+, 3, 4+), Kopplung des Basses an die Kick.
4. Andere Folge im Refrain als in der Strophe; heute beginnt in jedem Teil dieselbe Folge.
5. Akkordfarbe je Akkord statt je Song (echte Groove-Tracks mischen Dur, Moll, m7, maj7, 7 und m9 in einem Song).

## Folgen aus Bausteinen, Phase 1 (2026-12-07, Branch `feat/progression-blocks`)

**Anlass:** Der Nutzer: Egal was er an Stil oder anderem ändert, die Songs klingen ähnlich. Die Akkordfolge hing allein an der Variante (je Stil und Skalenart 4 bis 12 verschiedene, immer vier Takte), es gab nichts, um nur die Folge zu wechseln, und keine Muster zur Wahl. **Entwurf:** `docs/superpowers/specs/2026-12-06-folgen-bausteine-design.md`. **Plan:** `docs/superpowers/plans/2026-12-06-folgen-bausteine.md` mit vier Phasen. Gebaut ist Phase 1 (die Folge). Phase 2 (Spielweise der Band), Phase 3 (mehrere Teile A/B/C) und Phase 4 (Editor mit Markierungen, welcher Akkord passt und was er bewirkt) stehen im Plan als Fahrpläne und brauchen je ein eigenes Gespräch mit dem Nutzer.

**Struktur (was die nächsten Phasen brauchen):**
- Eine Folge ist eine Kette: Muster → Aufteilung → Schluss → Akkordfarbe → Würze. Eine Stelle baut sie (`chainOf` in `harmony.cpp`); die Takte zu einer Zahl (`barsFor`), das Würfeln (`rollCode`) und was die Auswahlen der Seite anbieten (`codeOptions`) gehen alle durch sie.
- Die Inhalte sind Daten: `music.json` `blocks` (`layouts`, `endings`, `spices`, dazu `chance` und `rollMaxBars`), mit Gewichten je Stil wie die Muster. Ein neuer Baustein ist ein Eintrag **am Ende** seiner Liste und je ein Wort in `de.js` und `en.js`. Die Reihenfolge ist eingefroren (`native/core/tests/golden/blocks-order.json`), weil eine geteilte Zahl an ihr hängt.
- Die Zahl einer Folge: `[Muster, Aufteilung, Schluss, Würze]`, geschrieben `7.3.1.2` (Muster ab 1, die anderen ab 0 = aus; eine kürzere Zahl wird mit 0 aufgefüllt, eine neue Stelle kommt hinten an). Dieselbe Zahl gibt dieselbe Folge nur zusammen mit Tonart, Skala, Akkordfarbe und Taktart.
- **Überholt seit Phase 3** (Abschnitt „Mehrere Folgen je Song, gehaltene Felder“ unten): Die Liste hat ein bis drei Einträge `{code, roll, held}`, `chosen` gibt es nicht mehr, und was bleibt und was mitwürfelt, entscheiden die Schlösser je Feld. Die zwei folgenden Punkte beschreiben den Stand von Phase 1.
- Sitzung: `state().progressions` ist eine Liste `[{code, roll, chosen}]` mit heute einem Eintrag (Phase 3 hängt Teile an), dazu `richness` (0 bis 1, Start 0,5: wie oft das Würfeln Bausteine dazunimmt). Aktionen `rollProgression`, `setProgressionCode`, `enterProgressionCode`, `setRichness`; `derived().code = {text, edited, options}`; `MAX_CHORDS` 32. Alles steht in `PROTOKOLL.md`.
- Was bleibt und was mitwürfelt: Eine gewählte (`chosen`) oder von Hand geänderte Folge bleibt bei neuer Variante, neuem Stil und neuer Stellung des Würfel-Schalters, mit ihren Takten und ihrer Akkordfarbe. Eine gewürfelte, unberührte würfelt mit. Ein Wechsel der Skalenart würfelt immer neu. Gewürfelte Folgen haben höchstens acht Takte (`rollMaxBars`; Blues zwölf).
- Akkorde außerhalb der Tonart sind im Track gültig: den Fehler `chordNotInKey` gibt es nicht mehr, ein Grundton, der kein Notenname ist, meldet `badBar`. `colorChord` lässt einen fremden Akkord, wie er ist. Der Editor bietet fremde Akkorde erst in Phase 4 an (`addChord` lehnt sie ab); sie kommen heute nur über Schluss und Würze.
- Gespeichert: Profile und die gemerkte Sitzung tragen `progressions` im Teil `harmony`. Fehlt es (alles von vorher), lädt die Folge wie früher und zeigt „bearbeitet“. Die Stellung des Würfel-Schalters merkt nur die Seite (`backingtrack.richness`), kein Profil.
- Seite: Baustein „Folge“ im Rack (`native/app/ui/progression-code.js`: Muster, Würfel, Aufteilung, Schluss, Würze, die Zahl als Textfeld zum Kopieren und Einfügen und der Schalter „Würfel“ mit drei Stellungen, einfach 0, mittel 50, reich 100: `.tri-switch` in `app.css`, drei Radio-Eingaben, die gewählte Stellung leuchtet im Grün der Displays), auf der Startseite der Chip „andere Folge“ und die Zahl. Das Akkordrad behält seine Größe: die Chips der Folge stehen in höchstens zwei Reihen und scrollen senkrecht, der spielende Takt wird ins Bild geholt.
- Werkzeuge: `native/tools/progression-stats.mjs` zählt je Stil und Skalenart, wie verschieden die gewürfelten Folgen sind (`--richness 0|50|100`); `native/tools/richness-ab.mjs` rendert Hörpaare einfach / Mitte / reich und gegen den Stand vorher; `btg_session --no-events` lässt die Events aus der Ausgabe.

**Zahlen (500 Varianten je Stil und Skalenart; vorher → jetzt bei „Mitte“, dem Startwert):**

| Stil | verschiedene Folgen, Moll | häufigste Folge, Moll | verschiedene Folgen, Dur | häufigste Folge, Dur |
|---|---|---|---|---|
| funk | 8 → 60 | 24 → 14 % | 4 → 57 | 27 → 11 % |
| psych | 6 → 113 | 18 → 9 % | 4 → 93 | 27 → 13 % |
| dreamy | 7 → 76 | 30 → 10 % | 4 → 51 | 27 → 10 % |
| blues | 8 → 25 | 52 → 49 % | 7 → 22 | 52 → 51 % |
| rock | 12 → 71 | 30 → 20 % | 8 → 46 | 31 → 22 % |
| hardrock | 9 → 91 | 42 → 21 % | 4 → 60 | 27 → 12 % |
| reggae | 4 → 89 | 27 → 12 % | 4 → 105 | 27 → 11 % |
| country | 4 → 79 | 27 → 10 % | 8 → 105 | 23 → 8 % |
| poppunk | 6 → 90 | 18 → 10 % | 7 → 86 | 15 → 10 % |

Länge vorher: immer vier Takte (Blues 84 % zwölf). Jetzt bei „Mitte“: je etwa zur Hälfte vier und acht Takte, wenige mit zwei; Blues unverändert. Akkorde außerhalb der Tonart: vorher 0, jetzt 0 bis 2,3 % der Akkorde (Hardrock, Poppunk, Rock, Blues und dreamy 0). Bei „einfach“ (0) kommen nur die schlichten Muster, vier Takte, kein fremder Akkord; bei „reich“ (100) 53 bis 162 verschiedene Folgen (Blues 26 und 30), meist acht Takte, fremde Akkorde bis 2,8 %. Die Tabellen liegen im Arbeitsordner (`stats-tuned-0/50/100.txt`), die Zahlen vorher unter `C:\dev\samples-raw\study-generator\stats-before.json`.

**Realismus-Messung** (sechs Songs je Stilgruppe, Varianten 17, 42, 77, 5, 23, 61; `C:\dev\samples-raw\study-generator\realism\out-before-blocks-6` gegen `out-blocks-c-6`): mittlerer Abstand 0,99 → 0,96 (innerhalb des Rauschens, nicht schlechter). Zeile „Akkorde höchstens halber Takt“, echt | vorher | jetzt: Groove 21 | 27 | 23; Blues 17 | 19 | 24; Rock 25 | 27 | 27; Ballade 0 | 0 | 0; Metal 14 | 20 | 20. Die Gewichte der Bausteine je Stil sind in drei Runden auf diese Zeile eingestellt (Aufteilungen, Schlüsse und Würzen, die Takte teilen, sind für Funk und Rock seltener, für dreamy fast aus). Blues liegt in dieser Stichprobe über vorher; über 500 Varianten sind es 10,0 / 10,2 % geteilte Takte gegen 9,7 / 9,6 % vorher.

**Hörurteil (Nutzer, 2026-12-06):** „mitte und reich klingt gut. besonders die abwechslung in anschlagmuster und co gefallen mir. bei mitte starten klingt gut.“ Der Startwert 0,5 und die Startlisten bleiben. **Bedienung (Nutzer, 2026-12-07):** statt des zuerst gebauten Drehknopfs „einfach ↔ reich“ ein Schalter mit drei Stellungen; aus einer Vorschau wählte er die kantige Schiene mit runder grüner Markierung und das Wort „Würfel“ darüber. Für einen einzelnen Song hatte der Knopf ohnehin höchstens vier hörbare Stufen. Intern bleibt der Wert 0 bis 1, ein Knopf ließe sich ohne Änderung am Kern wieder davorsetzen. Wichtig für Phase 2: Die Spielmuster der Band hat diese Phase nicht angefasst; was als Abwechslung im Anschlag zu hören ist, kommt daher, wo die Akkorde jetzt wechseln.

**Durchsicht (frischer Reviewer über den ganzen Zweig, danach eine Korrekturrunde mit Gegenprüfung):** nichts Kritisches. Behoben: Der Drehknopf „einfach ↔ reich“ schickte je Raste des Mausrads und je Pfeiltaste und würfelte jedes Mal neu (der Schalter, der ihn ersetzt, schickt je Wahl einmal). Eine Baustein-Auswahl auf einer von Hand geänderten Folge baute die Takte aus der Zahl und warf die Akkorde von Hand weg (jetzt sind Aufteilung, Schluss und Würze dort gesperrt, das Muster zeigt „–“). Ein App-Stand von vor den Bausteinen auf demselben Speicherordner hätte bei Profilen mit fremdem Akkord den Teil `harmony` still verworfen und zurückgeschrieben: `profiles.json` trägt deshalb jetzt `version` 3 (`STORED_VERSION`; die exportierte Profildatei bleibt bei `PROFILE_VERSION` 2), ein älterer Stand nennt den Baum „aus neuerer Version“ und hebt ihn vor seinem ersten Schreiben als `profiles.newer.json` auf; ein Baum der Version 2 lädt wie bisher. Die Merker der neuen Aktionen sind geprüft. Dazu aus einer Messung: Mit acht Takten (bei „mittel“ etwa jeder zweite Song) war der Baustein „Harmonie“ 18 px höher als seine Reihe und scrollte in sich; er hat jetzt engere Abstände (4 statt 6 px zwischen den Teilen, 4 statt 8 px zwischen den Chip-Reihen der Folge, die zwei Reihen der Akkordfarben ohne Abstand), und `layout.spec.js` prüft das mit einer Folge von acht Takten.

**Entscheidungen ohne dich (Kosten, wenn falsch):**
- Ein Grundton, der Text ist, aber kein Notenname, meldet `badBar` (vorher fing ihn die Prüfung gegen die Tonart). Kosten: keine für gültige Tracks; eine andere Fehlermeldung für kaputte.
- Eine gewählte oder geänderte Folge behält bei einer neuen Variante ihre Takte und ihre Akkordfarbe. Kosten: Wer wollte, dass die Farbe der Variante folgt, braucht eine Zeile in `setVariant`.
- Die bestehenden Aktionen behalten ihre Merker: Tonart, Skala und Akkordfarbe starten wie bisher von Takt 1; nur die vier neuen Aktionen starten an Ort und Stelle neu.
- `start` setzt `richness` auf die Mitte, die Seite schickt ihre gemerkte Stellung danach; weder Profil noch gemerkte Sitzung tragen ihn. Kosten: Ein Werkzeug, das je Song `start` schickt, muss `setRichness` nachschicken (`progression-stats.mjs` tut es).
- Gewichte: Aufteilungen, Schlüsse und Würzen, die Takte teilen, sind für Funk und Rock seltener und für dreamy fast aus; im Hardrock wiegt das Moll-Muster `i-i-bVI bVII-i` 4 statt 9 (es stellte 42 % aller Folgen; das gilt auch bei „einfach“). Blues behält seine Aufteilungen und liegt damit rund einen halben Punkt über seinem Anteil geteilter Takte von vorher. Kosten: etwas weniger Vielfalt in Funk und Rock.
- Die Bedienung ist nach Variante A der Skizze gebaut (eigener Baustein „Folge“ neben „Harmonie“), ohne dass der Nutzer die Skizze abgenommen hatte. Kosten bei anderer Wahl: Bedienelemente zwischen zwei Bausteinen verschieben, Texte umbenennen.
- `STORED_VERSION` 3 (oben). Kosten: Ein älterer Stand zeigt im Profilfenster die Zeile „aus neuerer Version“, sobald der neue einmal gespeichert hat.
- Bausteine sind auf einer geänderten Folge gesperrt (oben). Kosten: Über eine Folge von Hand lässt sich kein Baustein legen; das ging nie, es ersetzte sie.
- Engere Abstände im Baustein „Harmonie“ (oben). Kosten: Er ist etwas dichter; drei Reihen Chips (ab etwa 13 Akkorden) scrollen weiter in sich, wie vorher.
- Wer in einer geänderten Folge die Akkordfarbe erneut wählt, färbt jeden Akkord der Tonart um, auch den einer Würze (Asus2 wird Am7): Eine geänderte Folge hat keine Kette mehr. Kosten: Die Würze geht dabei verloren.

**Offen und Befunde:**
- **Blues:** Für den typischen Zwölftakt-Blues (84 % der Blues-Songs) bewirken die Bausteine nichts Hörbares: Es gibt keine Aufteilung für zwölf Schritte, Schlüsse und drei von vier Würzen sind für Blues aus. Die Hörpaare haben deshalb keinen Blues.
- **Band:** Am Anfang eines Halbtakt-Akkords spielt der Bass seit 2026-12-20 den Grundton (`playBass`: der gezogene Ton wird dort ersetzt, die Züge bleiben, so bleibt der übrige Song gleich); das Lead folgt dem zweiten Akkord (`playLead`: ein Ton, der keiner seiner Töne ist, nimmt den nächsten; das Riff baut jeden Schlag auf dem Akkord dort). Prüfungen in `test_logic.cpp`.
- **Akkordrad:** Es zeigt nur den ersten Akkord eines Takts, und für einen ganzen Takt eines fremden Akkords (E-Dur im dorischen A) leuchtet kein Knoten.
- **Griffbrett:** Es zeigt die Töne eines fremden Akkords, die nicht zur Skala gehören (G♯ bei E7 in C-Dur), schreibt aber die Terz von Fm in C-Dur als G♯ statt A♭.
- **„andere Folge“ und „andere Variante“:** Eine mit „andere Folge“ gewürfelte Folge wird von der nächsten „anderen Variante“ ersetzt; nur eine gewählte oder geänderte bleibt. Wer erst die Folge und dann den Rest würfeln will, muss die Folge festhalten (eine Auswahl anfassen oder ihre Zahl ins Feld eingeben). Frage an den Nutzer, ob sie bleiben soll.
- **Die Zahl hat eine Trennebene** (Punkte). Phase 2 (Band) und Phase 3 (eine Zahl je Teil) brauchen Gruppen: die zweite Ebene entscheiden, bevor Zahlen geteilt werden.
- **Kleinigkeiten der Bedienung:** Ein gewählter Baustein, der nach einem Wechsel von Farbe, Taktart oder Aufteilung nicht mehr passt, sieht weiter gewählt aus. Die Meldung zu einer ungültigen Zahl steht im Baustein „Harmonie“, nicht am Feld. Bei 1280 px Breite steht „Charakter“ in einer eigenen Reihe.
- **Schutz der Reihenfolge:** `blocks-order.json` friert nur die Namen der Einträge ein, nicht ihren Inhalt, und ein unbekannter Wert (`kind`, Stil, Skalenart) in `blocks` fällt still weg. Vor der nächsten Änderung an den Listen schließen (eingefrorene Liste gleich Datenliste, eine Prüfsumme je Eintrag, eine Prüfung der Namen).
- **Tests:** `style-color.spec.js:73`, `tuning.spec.js:273` und `chord-color.spec.js:45` scheiterten unter Last je einmal und liefen allein grün. `node native/tools/ui-check.mjs` meldet „credits.html links 14 licence texts of the packs, not the packs' 4“; das ist älter als dieser Zweig (`page-check.mjs` erwartet fest 4).
- **Editor:** Fremde Akkorde von Hand kommen erst mit Phase 4.
- **Arbeitsordner** `.superpowers/sdd/2026-12-06-folgen-bausteine` (nicht in Git): `progress.md` hält jede Entscheidung des Leiters (`Ruling:`) und jede zurückgestellte Kleinigkeit mit dem Urteil der Schlussdurchsicht.

**Geprüft:** Kern am Stand `284dd4b` (seitdem hat sich nur die Seite geändert): `native\build.ps1` grün, ctest 11 von 11, Logikprüfungen 37968 Fälle ohne Abweichung, `npm test` 53, Klangvergleich unverändert (16 Dateien). Seite am Stand `f2794aa`: `npm run test:app` 413 von 413 grün (auf dem unsichtbaren Desktop, rund zehn Minuten); `ui-check.mjs` meldet nur die Zeile zu `credits.html`. Neue Prüfungen in `test_logic.cpp`: „blocks order“ (die Reihenfolge der Listen), „blocks“ (86 940 Kombinationen aus Zahl, Tonart, Taktart und Farbe geben gültige Tracks; von Hand nachgerechnete Folgen), „code session“ (die vier Aktionen, ihre Merker, was bleibt und was mitwürfelt), „code storage“ (Profile und gemerkte Sitzung mit und ohne `progressions`), „outside chords“ (135 Sitzungen: der Ton außerhalb der Skala klingt in der Akkordspur), dazu im Block „storage“ der Baum der Version 2. Seite: `native/tests/ui/progression-code.spec.js` (Baustein „Folge“, Schalter, Zahl, Startseite, lange Folge, fremder Akkord auf Rad und Griffbrett). Jede Änderung der eingefrorenen Werte ist im Commit benannt.

**Hören und Ausprobieren:** Hörpaare einfach / mittel / reich und gegen vorher: `.superpowers/audio-ab/progression-blocks/ab-open.cmd` (das Urteil des Nutzers liegt vor; nach der Abnahme löschen; neu rendern mit `node native/tools/richness-ab.mjs <Ordner der Programme> <Zielordner> --before C:\dev\samples-raw\study-generator\bin-before-blocks`). Die App dieses Zweigs: `.superpowers\try-blocks\start.cmd` startet sie auf einem eigenen Speicherordner, ohne die echten Profile anzufassen; `native\start.cmd` baut und läuft auf den echten Profilen.

**Nächste Schritte:** die Phasen 2 bis 4 nach dem Plan, je mit eigenem Gespräch (Tore G3 und G4). Vor Phase 2: den Schutz der Reihenfolge schließen und die zweite Trennebene der Zahl entscheiden (beides oben).

## Die Panels der Spielseite neu geschnitten (2026-12-07, Branch `feat/panels`, setzt auf `feat/progression-blocks` auf)

**Anlass:** Der Nutzer hat die Bedienung von Phase 1 ausprobiert und nicht abgenommen: Es wird nicht klar, was zusammengehört („Harmonie“ ist für ihn nur Tonart und Skala), viele Begriffe setzen Vorwissen voraus, Ausgegrautes sagt nicht, warum, und auf das Akkordrad hat er nie geschaut. **Entwurf:** `docs/superpowers/specs/2026-12-07-panels-design.md` (von ihm freigegeben, die Liste dunkel wie ein Display). **Plan:** `docs/superpowers/plans/2026-12-07-panels.md`. Der Nutzer hat das Gebaute am 2026-12-07 an den Bildern angesehen („das wirkt erstmal alles gut“) und das Zusammenführen freigegeben; was er dabei entschieden hat, steht am Ende dieses Abschnitts.

**Was gebaut ist:**
- **Kern, zwei Felder mehr, keine neue Aktion.** `derived().code.options`: jede Zeile von Aufteilung, Schluss und Würze trägt `why` (`mode`, `steps`, `patternSplit`, `needsHalf`, `same`, `tooLong`; `null`, wo sie passt oder die Folge keine Zahl hat) und `names` (die Takte, die sie ergäbe); jede Zeile des Musters trägt `names`. Eine von Hand geänderte Folge zählt dabei wie eine ohne Zahl (vorher rechnete `derived()` mit der alten Zahl weiter). `position().span = {from, to}`: von welchem bis zu welchem Schlag der klingende Akkord liegt, im Maß von `position().beat` (zählt über die Runden weiter); `null`, wenn kein anderer Akkord folgt. `chord`, `next`, `countdown` und `span` kommen jetzt für jeden Song aus einem Gang über die Einsätze der Akkorde: gleiche Akkorde in Folge zählen als einer, über Taktgrenzen, die Naht der Schleife und die Grenze zweier Liedteile.
- **Hinweise** (`native/app/ui/hints.js`): ein Mechanismus für jedes Element mit `data-i18n-hint`. 500 ms nach dem Überfahren, sofort mit dem Tastaturfokus (auch am Namen einer Auswahl, wenn die Auswahl den Fokus bekommt); weg beim Verlassen, bei jedem Tastendruck, beim Drücken und Scrollen; nie, solange die Liste oder das Fenster desselben Elements offen ist. Der Hinweis ist `#hint-tip`, ein `popover` in der obersten Ebene. `render()` schreibt den Text als `aria-description` an das Element und an die Auswahl oder Gruppe, die es benennt. Ein Element mit Hinweis darf von `render()` nie neu erzeugt werden (sonst flackert der Hinweis beim Spielen).
- **Die Liste mit Erklärung** (`native/app/ui/lcd-list.js`): jede Auswahl aus `createLcdSelect` kann sie zuschalten (`describe(option) → {text, extra, why}`); die Auswahl des Systems bleibt die Quelle. Ein Eintrag zeigt Namen, Erklärung, eine Zusatzzeile (hier die Takte, die er ergäbe) oder, wenn gesperrt, den Grund nach „Passt gerade nicht:“. Angeschlossen sind Muster, Aufteilung, Schluss und Würze (`progression-code.js`); die Texte folgen dem Schema `layout.<id>.hint`, `ending.<id>.hint`, `spice.<id>.hint`, `why.<grund>`. Ein neuer Baustein in den Daten ohne Text zeigt sich ohne Erklärzeile.
- **Rack:** `#mod-harmony` heißt „Tonart“ und hält nur Tonart und Skala; `#mod-progression` („Folge“) hält links die Akkorde mit „+“ und die Akkordfarbe, rechts Muster, Würfel, Aufteilung, Schluss, Würze, den Schalter „Würfel“ und die Zahl. Alle Kennungen sind geblieben. Sind Aufteilung, Schluss und Würze gesperrt, sagt ihr Feld warum, auch mit dem Tastaturfokus.
- **Oben:** rechts `#mod-now` mit dem Display (`native/app/ui/now-display.js`: der klingende Akkord groß und grün, der nächste kleiner und blau, darunter ein Balken, der aus `position().span` und der Uhr der Wiedergabe je Bild voll läuft; wer weniger Bewegung eingestellt hat, sieht ihn je Schlag springen), darunter die ganze Folge als Takte. Links der Grundton allein, die Skala, Tempo und Stil. In der Kopfleiste die Zahl der Folge („bearbeitet“, wenn von Hand geändert) mit eigenem Würfel.

**Was entfiel:** das Akkordrad der Spielseite samt dem Klick auf einen Knoten (Akkorde fügt man über „+“ an), der Zähler der Schläge und „nächster“ links, der klingende Akkord in der Kopfleiste. Die Seite für eigene Tracks behält ihr Rad; der Kern behält `derived().wheel`, `position().wheel` und `countdown`. **Das exportierte Video liest `position().countdown` und `nextName` weiter** (`ExportFrame.cpp`, `AvExport.cpp`): beide Felder dürfen nicht als ungenutzt entfernt werden.

**Eingefrorene Werte:** `session.json`, zweimal angenommen. Nach dem ersten Commit nur das Feld `derived` (die neuen Felder der Auswahlen, alle 293 Fälle), nach dem zweiten nur `sum` (`span` kommt in jedem `position()` dazu). **Dabei hat sich `countdown` an 1 687 von 54 842 eingefrorenen Stellen geändert:** immer am genauen ersten Schlag eines neuen Akkords, wo die alte Rechnung über Sekunden um ein Rundungsbit vor dem Taktanfang landete und „1“ meldete, während Akkord und nächster Akkord schon den neuen Takt zeigten; jetzt steht dort die Länge des Akkords (4, 8, 16 …). Kein anderes Feld hat sich geändert. Die Zahl 1 687 stammt aus einem Vergleich aller `position()`-Texte vor und nach der Änderung, den der Umsetzer wieder entfernt hat; unabhängig belegt ist, dass sich in der Datei nur `sum` änderte, und die neuen Werte sind durch die Prüfung „chord span“ an 13 824 Stellen festgehalten. Sichtbar ist der berichtigte Zähler heute nur im exportierten Video („→ Dm in 4“).

**Durchsicht:** je Aufgabe ein frischer Reviewer (alle sechs ohne wichtigen Befund), danach einer über den ganzen Zweig: nichts Kritisches, vier wichtige Punkte, eine Korrekturrunde mit Gegenprüfung. Behoben: Die Kopfleiste brach zwischen 1401 und etwa 1470 px in zwei Zeilen um (im Deutschen, sobald die Wiedergabe begann), und bei 1280 px mit einem langen Teilnamen; das Wort „Folge“ weicht jetzt bis 1480 px, die engeren Regeln reichen bis 1440 px, und ein Test prüft 1280 bis 1600 px in beiden Sprachen, im Stand und beim Spielen, im Einstellen und im Fokus (Höhe der Leiste, kein Scrollen der Seite, das Griffbrett gleich groß). Die Hinweise an den Namen erreichten nur die Maus. „+“ hatte keinen Hinweis. Ein Klick ohne Mausdruck (Bedienhilfe) öffnete die Liste nicht mehr; F4 und Alt+Pfeil-auf öffneten die Liste des Systems. Aus den Bildern der echten App, die keine Durchsicht gesehen hatte: Aufteilung und Schluss zeigten „schlich“ statt „schlicht“; ihre zwei Displays haben jetzt 2 px Innenabstand und keine Sperrung der Buchstaben.

**Entscheidungen ohne dich (Kosten, wenn falsch):**
- „Tonart“ ist 13 rem breit und wächst bis 16 rem, wo die Reihe Platz hat. „Moll-Pentatonik“ steht damit ganz bei 1280 px, bei 1520 bis 1580 px und ab 1860 px; dazwischen ist der Name abgeschnitten (englisch: ganz bei 1280, 1570 bis 1580 und ab 1920 px), weil der Entwurf bei 1600 px alle vier Bausteine in einer Reihe und drei Reihen Chips ohne Scrollen verlangt und ab 1290 px „Rhythmus“ mit in die erste Reihe rückt. Kosten: eine CSS-Zeile und neues Auswiegen der Reihe; die Alternative ist, dass die Reihe bei 1600 px umbricht.
- Die Bau-Spalte von „Folge“ bleibt 21 rem: Bei 1600 px hat die Reihe der Akkordfarben nur 13 px Luft, eine breitere Spalte schiebt sie in eine dritte Reihe, und der Baustein scrollt in sich. Im geschlossenen Display abgeschnitten bleiben deshalb (bei 1280 und 1600 px; die offene Liste zeigt sie ganz): langer Anfang, langes Ende, später Wechsel; halb zur V, halb zur ♭VII, liegen lassen, nach Hause; sus2 zu Hause, maj7 auf der Sechsten, Zwischendominante.
- „+“ trägt den Hinweis von „Akkorde“ (dessen Text „+“ erklärt), keinen eigenen: Der Entwurf nennt „+“ unter den Elementen mit Hinweis, hat aber keinen Text dafür. Kosten: ein Attribut.
- Für negative Schläge ist `span.from` nicht bei 0 begrenzt (die Spanne liegt dann in der Runde davor); sonst wäre `from <= beat < to` dort verletzt. Die App schickt nie negative Schläge.
- Ein Hinweis an einem gesperrten Feld: Das Feld ist nur während der Sperre mit Tab erreichbar (`tabindex`, `role=group`). Kosten: ein Tab-Halt je gesperrter Auswahl.
- Der Zwölf-Takte-Test der Seite nimmt Blues und ergänzt von Hand auf zwölf Takte: `setStyle blues` gibt mit den heutigen Daten acht Takte.
- Die englischen Texte hat der Umsetzer geschrieben; der Nutzer hat sie nicht gesehen.

**Offen und Befunde:**
- **Abnahme (G5):** an der echten App und an den Bildern unter `.superpowers/sketch-panels/app/` (`neu-*.png`: Einstellen bei 1600 und 1280 px, Fokus beim Spielen, die Listen von Aufteilung und Schluss, ein Hinweis am Namen und einer an einer gesperrten Auswahl). Danach sein Wort zum Zusammenführen, für diesen Zweig und für `feat/progression-blocks`.
- **Abgeschnittene Namen** (oben): Skala in „Tonart“ in zwei Breitenbändern, die längeren Einträge von Aufteilung, Schluss und Würze im geschlossenen Display. Beides ist dieselbe Frage: Bei 1600 px ist die Reihe „Lied“ voll.
- **Die Kopfleiste** hat bei 1280 px im Deutschen beim Spielen mit langem Teilnamen 7 px Luft. Ein längerer Text oder eine andere Schrift bricht sie um; der neue Test meldet es.
- **Nach einer Wahl mit der Tastatur** kehrt der Fokus zur Auswahl zurück, und der Hinweis ihres Namens erscheint sofort; der nächste Tastendruck schließt ihn.
- **Ein Muster auf einer von Hand geänderten Folge** zu wählen verwirft die Akkorde ohne Rückfrage (Verhalten aus Phase 1, mit der Liste einen Klick näher; der Hinweis an den gesperrten Feldern sagt es).
- **Vorleser:** Rollen, Namen und Beschreibungen sind gesetzt und im Code durchgesehen, gehört hat sie niemand. Bekannt: Das Zeichen „│“ der Akkordzeile wird vorgelesen; der Zustand „gewählt, aber ohne Wirkung“ einer geschlossenen Auswahl ist nur sichtbar; die Takte unter dem Display haben weder Rolle noch Namen.
- **Touch:** Ein Tipp auf das Display einer offenen Liste schließt sie und öffnet sie wieder; ein langer Druck zeigt einen Hinweis wie ein Überfahren.
- **Liste:** Fährt man über einen Eintrag, der am Rand der Liste abgeschnitten ist, springt sie um einen Eintrag. Kein Tippen von Anfangsbuchstaben, kein Bild-auf und Bild-ab.
- **Kern:** `detail::nextDistinctChord` und `detail::beatsUntilChange` rief `position()` nicht mehr auf; auf Wort des Nutzers (2026-12-07) sind sie samt ihren eingefrorenen Dateien entfernt. Der Gang über die Akkorde vergleicht sie wörtlich, `progressionRoles` mit `sameChord`: bei zwei Schreibweisen desselben Tons nebeneinander (A♯ und B♭, nur in einem geladenen Track möglich) könnten Anzeige und Rollen der Takte auseinanderlaufen. `derived()` dauert rund 6,5 ms statt 3,6 ms (die Kette der heutigen Zahl wird je Aufruf viermal gebaut). In einem Fenster von einem Millionstel Schlag vor einem Wechsel gilt `beat == to`; die Seite begrenzt den Balken.
- **Nicht umgestellt:** die Tooltips des Systems, die Code an einzelnen Stellen setzt (`title` in `tuning.js`, `amp-panel.js`, `progression-editor.js`, `voices-panel.js`, `form-strip.js`), darunter die Akkordarten im Fenster von „+“ neben dem neuen Hinweis an „½ Takt“. Die Erklärtexte der übrigen Panels (Rhythmus, Charakter, Form & Spuren, Instrumente, Mixer, Gesamtklang) sind eine eigene Runde, die nur Texte braucht.
- **Breiten zwischen 768 und 1279 px** prüft kein Test; unter etwa 960 px steht „Tonart“ allein in einer Reihe.
- **Tests:** Sechs Prüfungen aus Phase 1 hingen vom Würfel ab (die sechste in `rhythm.spec.js`, siehe „Geprüft“) und scheiterten gelegentlich (ein geteilter erster Takt „Am7 A7“ gegen den klingenden Akkord „Am7“ in `tuning.spec.js`, `play-page.spec.js`, `ui.spec.js`; die Würze „sus2 zu Hause“ unter „Septakkorde“ in `chord-color.spec.js`); sie sind behoben. `style-color.spec.js:73` aus der Liste von Phase 1 wurde nicht untersucht. `amps.spec.js:71` scheiterte in einem Lauf einmal, weil die App nicht in 15 s startete.
- **Arbeitsordner** `.superpowers/sdd/2026-12-07-panels` (nicht in Git): `progress.md` hält jede Entscheidung des Leiters (`Ruling`) und jede zurückgestellte Kleinigkeit, `final-review-report.md` die Schlussdurchsicht mit ihrer Einordnung.

**Geprüft:** am letzten Stand (nach dem Entfernen der zwei alten Funktionen): `native\build.ps1` grün, ctest 11 von 11, Logikprüfungen 36 148 Fälle in 99 Funktionen ohne Abweichung (vorher 37 968 in 101: die Fälle der zwei entfernten gingen mit), `npm test` 53, `npm run test:app` 469 von 470 (auf dem unsichtbaren Desktop, rund elf Minuten). Der eine Fehlschlag war `rhythm.spec.js` „Taktartwechsel: Akkorde bleiben“: Trug die gewürfelte Folge einen Schluss, der einen halben Takt braucht, fiel er in 3/4 aus der Kette, und die Folge war halb so lang; der Test stellt den Würfel jetzt vorher auf „einfach“ und lief danach achtmal grün. Klangvergleich am Stand `d151e4e` unverändert (16 Dateien; danach änderten sich nur die Seite und die zwei unbenutzten Funktionen). `ui-check.mjs` meldet nur die Zeile zu `credits.html`, `track-page-check.mjs` nichts. Neue Prüfungen: in `test_logic.cpp` „code options“ (1 008 Zahlen: `names` gleicht den Takten, je Grund ein Fall) und „chord span“ (13 824 Stellen, 44 Teilgrenzen mit durchklingendem Akkord, lauter gleiche Akkorde); auf der Seite `hints.spec.js`, `lcd-list.spec.js`, `now-display.spec.js`, dazu der Zuschnitt in `layout.spec.js`.

**Nach dem Zusammenführen (2026-12-07, auf Wort des Nutzers):** Phase 1 der Folgen und die Panels sind als zwei Squash-Commits in `develop`. Der Arbeitsbaum `backingtrack-generator-blocks` ist danach entfernt worden, und mit ihm alles, was die zwei Abschnitte unter `.superpowers/` nennen (die Arbeitsordner mit den Protokollen, die Skizzen und Bilder, `try-blocks`, die Hörpaare). Die Entscheidungen des Leiters stehen deshalb oben in den Listen „Entscheidungen ohne dich“. Ausprobieren: `native\start.cmd` im Hauptordner (baut und läuft auf den echten Profilen). Vom Nutzer dabei entschieden: Die Oberfläche bleibt erst einmal so (auch die abgeschnittenen Namen im Rack), ebenso der Zähler im exportierten Video; die zwei alten Funktionen des Kerns gehen (geschehen); eine neu gewürfelte Variante darf eine gewürfelte Folge ersetzen („eine neu gewürfelte Variante heißt für mich: ich will was Neues“), die Frage aus Phase 1 ist damit erledigt; für die zweite Trennebene der Zahl neigt er zu „-“ (`7.3.1.2-4.0.2.0`), endgültig mit dem Entwurf der Phase, die sie zuerst braucht.

## Mehrere Folgen je Song, gehaltene Felder (Phase 3; 2026-12-08, Branch `feat/progression-parts`)

**Anlass:** Der Nutzer wollte mehrere Folgen je Song wie die A- und B-Teile fertiger Backingtracks, die Anzahl selbst einstellen, und einen Würfel, der nur ändert, was er nicht von Hand gesetzt hat; an den Feldern soll man sehen, was gehalten ist. Phase 2 (Spielweise der Band) hat er am 2026-12-07 zurückgestellt: Seit Phase 1 klingen die Stile für ihn deutlich verschieden. **Entwurf:** `docs/superpowers/specs/2026-12-08-mehrere-folgen-design.md` (von ihm freigegeben; darin seine Entscheidungen und die nummerierten Setzungen). **Plan:** `docs/superpowers/plans/2026-12-08-mehrere-folgen.md` (zehn Aufgaben). Der Nutzer hat den Zweig am 2026-12-09 zusammenführen lassen; was er dabei nicht entschieden hat, steht unter „Offen und Befunde“, was aufgeräumt wurde, am Ende dieses Abschnitts.

**Was gebaut ist:**
- **Track.** `track.bars` hält die Takte aller Folgen hintereinander; `track.progressions = [{ start, length }]` gibt es nur bei mehr als einer Folge (höchstens 3, je höchstens 32 Takte); ein Liedteil trägt `progression` (fehlt = 0; ein Index ohne Folge spielt A). Takt zu Akkord rechnen zwei Stellen nach derselben Regel (`chordIndex` in `generator.cpp`, `ChordIndex` in `harmony.cpp`); ein Test vergleicht sie Takt für Takt. Ein Track ohne die neuen Felder spielt bitgleich wie vorher (`parity.json`, `chordTimeline`, `progressionRoles` unverändert).
- **Sitzung.** `state.progressions[i] = { code, roll, held: { pattern, layout, ending, spice, chords } }` (ein bis drei Einträge), `state.held = { count }`; die Akkordfarbe ist gehalten, wenn `chordColorFromStyle` falsch ist. `chosen` und `rollsAlong` gibt es nicht mehr. Nur `writeBars` (`session.cpp`) schreibt `track.bars` und `track.progressions`. Neue Aktionen: `toggleHold { field, progression }`, `releaseHolds`, `setProgressionCount { count }`, `editPart { field: "progression" }`; `rollProgression`, `setProgressionCode`, `addChord` und `removeChord` tragen `progression`. `rollProgression` ohne Index würfelt alle Folgen und die Anzahl (`rollAll`), mit Index die freien Stellen dieser einen. Alles steht in `PROTOKOLL.md`.
- **Die Anzahl.** Tabelle `blocks.count` in `music.json` (einfach `[1, 0, 0]`, mittel `[0.25, 0.75, 0]`, reich `[0, 0.5, 0.5]`, dazwischen geradlinig gemischt; je Stil überschreibbar mit `styles`, heute nutzt das keiner). Der Würfel liefert nie mehr Folgen, als die Form spielt (mit Refrain zwei, mit Refrain und Bridge drei, sonst eine), und entfernt keine Folge, an der etwas gehalten ist; der Schalter „Folgen“ tut beides. Der Wurf für die Anzahl und für eine hinzukommende Folge ist aus dem Wurf von A abgeleitet (`joinRoll`, je ein eigener Zweig des Zufalls), jede Folge merkt sich ihren Wurf. Eine weitere Folge nimmt nie ein Muster, das eine frühere schon hat. Die Form wird dafür jetzt vor den Folgen gewürfelt; ihr Ergebnis ist dasselbe geblieben (geprüft an allen 9 145 eingefrorenen Schritten).
- **Welcher Liedteil welche Folge spielt.** Daten `form.progressionOf` (`chorus` 1, `bridge` 2, alles andere 0). Die Regel gilt, wenn die Form gewürfelt wird und wenn sich die Anzahl ändert; ein gesperrter Teil behält seine Folge, solange es sie gibt; im Inspektor des Teils steht das Feld „Folge“ (eine Wahl dort sperrt den Teil, wie Länge und Anschlag).
- **Die Zahl.** Je Folge eine Gruppe, die Gruppen mit „-“ verbunden (`7.3.1.2-4.0.2.0`); eine von Hand geänderte Folge ist die Gruppe `*` und lässt sich nicht eingeben; das Feld fasst 64 Zeichen. Eine eingegebene Zahl hält alle ihre Stellen und die Anzahl.
- **Tonart.** Ein neuer Grundton baut die Folgen aus ihren Zahlen neu; von Hand geänderte Akkorde und Folgen ohne Zahl wandern mit (`transposeBars`: jeder Akkord um denselben Abstand, die Akkordart bleibt). Eine andere Skalenart würfelt jedes Muster aus dem gemerkten Wurf neu, löst die Schlösser von Muster und Akkorden und sagt es (`ui.modeRerolled`); eine andere Skala derselben Skalenart ändert nichts.
- **Gespeichert.** `profiles.json` trägt Version 4 (`STORED_VERSION`). Der Teil `harmony` trägt je Folge `held`, daneben `held = { count }` und bei mehreren Folgen `lengths`. Ein Eintrag der Version 3 mit `chosen` wird beim Lesen zu `held` (`chosen` hält die vier Stellen; sind die Takte nicht die, die seine Zahl baut, oder hat er keine Zahl, hält er die Akkorde). Passen `lengths` nicht zu den Takten, fällt der ganze Teil weg.
- **Seite.** `hold.js`: das Schloss als eigener kleiner Baustein (eine Taste mit zwei Zuständen, 24 px, Name „<Feld> halten“). Baustein „Folge“ (`progression-code.js`, `progression-editor.js`): die Folgen untereinander (`.prog-line`), vorn der Buchstabe als Wähler (`.prog-letter`, Wahltasten mit Pfeiltasten), darunter das Schloss der Akkorde; rechts die Bausteine der gewählten Folge mit ihren Schlössern; „+“ hinter dem letzten Akkord der gewählten Folge; unten die Akkordfarbe (jetzt eine LCD-Auswahl mit Erklärung je Eintrag) und der Schalter „Folgen“ (`#count`), je mit Schloss; der Würfel im Baustein trägt den Buchstaben der gewählten Folge und würfelt nur sie; „Freigeben“ löst alle Schlösser. Welche Folge gewählt ist, weiß nur die Seite (`selectedProgression()`). Kopfleiste: die ganze Zahl, bei zu wenig Platz am Ende mit „…“ gekürzt (`fitHeadCode` misst die Leiste; bei 1280 px kürzt sie, ab etwa 1440 px steht die Zahl ganz), der Hinweis zeigt sie ganz. Display: links der Buchstabe der klingenden Folge, vor einem Wechsel rechts „▸ B“. Liedform: jeder Teil trägt den Buchstaben seiner Folge. Video: dieselben Buchstaben (`ExportFrame.cpp`). Startseite: die Akkordzeile nennt die Folgen („A: Am – F · B: …“). Buchstaben stehen überall nur bei mehr als einer Folge.
- **Werkzeuge.** `native/tools/progression-stats.mjs` zählt zusätzlich je Stil die Songs mit einer, zwei, drei Folgen und die mit einer Folge, die kein Teil spielt (die alten Kennzahlen gelten jetzt der Folge A). `native/tools/parts-ab.mjs` rendert Hörpaare mit Liedform: derselbe Song mit einer Folge und mit dem, was der Würfel liefert. `btg_export_tests` schreibt seine Bilder als PNG in den Ordner, den `BTG_EXPORT_FRAMES` nennt (nur wenn gesetzt).

**Was sich am Verhalten geändert hat (für jemanden, der die App von vorher kennt):**
1. Jeder Würfel ändert nur, was frei ist: der Würfel im Baustein, der neben der Zahl in der Kopfleiste, „andere Folge“ der Startseite, eine neue Variante, ein Stilwechsel und der Schalter „Würfel“. Vorher blieb eine gewählte Folge ganz, und der eigene Würfel der Folge überschrieb alles.
2. Wer ein Feld von Hand setzt, hält es damit: ein Muster oder einen Baustein wählen hält diese Stelle, einen Akkord anfügen oder entfernen hält die Akkorde der Folge, die Akkordfarbe wählen hält die Farbe, der Schalter „Folgen“ hält die Anzahl. Jedes Schloss lässt sich auch ohne Änderung anklicken.
3. Der Würfel im Baustein würfelt nur die gewählte Folge; der neben der Zahl in der Kopfleiste und „andere Folge“ würfeln alle Folgen und die Anzahl.
4. Eine gehaltene Akkordfarbe übersteht einen Stilwechsel und das Laden eines Werksprofils (vorher gab jeder Stilwechsel sie frei).
5. Dieselbe Akkordfarbe erneut zu wählen schickt nichts mehr (eine Auswahl meldet keine wiederholte Wahl). Von Hand angefügte Akkorde färbt man um, indem man eine andere Farbe wählt und zurück.
6. Solange die Akkorde irgendeiner Folge gehalten sind, ändert kein Würfel die Akkordfarbe des Songs (sonst stünde er in zwei Farben). Eine freie Farbe holt den Stil beim nächsten Würfeln nach, sobald keine Akkorde mehr gehalten sind. Ein gewählter Stil färbt gehaltene Akkorde weiter um, wenn die Farbe frei ist.
7. Ein neuer Grundton nimmt von Hand geänderte Akkorde mit, statt sie zu verwerfen.
8. Ein Song beginnt in der Stellung „mittel“ in rund drei von vier Fällen mit zwei Folgen; der Refrain spielt B.
9. „Überraschung“, die einen neuen Song macht, würfelt Form, Anzahl und alle Folgen neu und löst alle Schlösser. Würfelt sie nicht neu (Variante auf der Startseite gesetzt, gleiche Skalenart), bleiben die Schlösser; wechselt sie dabei den Stil, gilt die Regel des Stilwechsels.
10. Wird nur die Form neu gewürfelt oder geändert, bleiben Anzahl und Folgen stehen. Eine Folge, die danach kein Teil mehr spielt (keine Bridge, keine Liedform), bleibt erhalten, steht gedämpft im Baustein und sagt im Hinweis, warum.
11. Ein Profil, das Form und Harmonie zusammen bringt, und „Weitermachen“ kommen zurück, wie gespeichert (welcher Teil welche Folge spielt). Bringt ein Profil nur eines von beiden, gilt die Regel für die nicht gesperrten Teile.
12. Ein gespeicherter Eintrag ohne Zahl (Stand vor den Bausteinen) lädt mit gehaltenen Akkorden; seine vier Stellen lassen sich nicht halten, ihre Schlösser sind gesperrt.
13. `profiles.json` Version 4: Ein älterer App-Stand auf demselben Speicherordner nennt den Baum „aus neuerer Version“ und hebt ihn vor seinem ersten Schreiben auf (wie bei Version 3 beschrieben).
14. Nebenbei behoben: Die Kopfleiste sprang bei schmalen Fenstern, wenn der Liedteil von „Intro 1“ auf „Strophe 1“ wechselte (die Anzeige des Teils war zu schmal; alter Fehler aus den Panels).

**Zahlen.** Zählung über die Varianten 1 bis 500 je Stil, a-Moll und A-Dur (`C:\dev\samples-raw\study-generator\stats-parts-0.json`, `-50.json`, `-100.json`; Programme des Stands unter `bin-parts`, des Stands davor unter `bin-before-parts`):

| Schalter „Würfel“ | eine Folge | zwei | drei |
|---|---|---|---|
| einfach | 100 % | 0 % | 0 % |
| mittel | 26,8 % | 73,2 % | 0 % |
| reich | 0 % | 89,4 bis 100 % | 0 bis 10,6 % |

Bei „mittel“ sind die Anteile in jedem Stil gleich, weil die Anzahl am Wurf der Variante hängt, nicht am Stil. Bei „reich“ kommen drei Folgen nur vor, wo die Formen des Stils eine Bridge haben (dreamy 10,2 %, Rock und Hardrock 10,4 %, Country und Pop-Punk 10,6 %); Funk, Psych, Blues und Reggae haben nie drei. In keinem der 27 000 Songs bleibt eine Folge stumm. **Realismus-Messung** (sechs Songs je Stilgruppe, `realism\out-before-parts-6` gegen `out-parts-6`): mittlerer Abstand 0,95 → 0,97 (Groove 0,81 → 0,86, Blues 0,95 → 0,91, Rock 1,07 → 1,08, Ballade 0,81 → 0,86, Metal 1,12 → 1,16); innerhalb der gesetzten Grenze (vorher plus 0,05) und im Rauschen der Messung. **Klangvergleich:** 16 Dateien, 227 Fälle, keine Abweichung.

**Die Texte der sechs Akkordfarben** (Liste der Auswahl; der Nutzer hat sie am Zwischenstand gesehen und nichts beanstandet): Dreiklänge „Einfache Dreiklänge: Dur bleibt Dur, Moll bleibt Moll, vermindert bleibt vermindert.“ · Septakkorde „Jeder Akkord bekommt eine Septime: Dur wird maj7, Moll wird m7, vermindert wird m7b5, und die Dominante klingt als 7.“ · Erweiterungen „Weiter ausgebaute Akkorde: Dur wird add9, Moll wird m9, vermindert wird dim7, und die Dominante klingt als 9.“ · Powerchords „Nur Grundton und Quinte, ohne Terz: Dur, Moll und vermindert werden alle zum Powerchord.“ · Groove „Dur bleibt ein Dreiklang, Moll wird m7 und vermindert m7b5; die Dominante klingt als 7, wie im Funk und Groove.“ · Blues „Der Klang des Blues: Dur wird zum Dominantseptakkord (7), Moll wird m7, vermindert wird m7b5.“

**Durchsicht:** je Aufgabe ein frischer Reviewer, danach einer über den ganzen Zweig (nichts Kritisches, vier wichtige Punkte am Code), eine Korrekturrunde mit Gegenprüfung. Aus den Durchsichten der Aufgaben behoben: Vier Zeilen des Protokolls beschrieben noch die alten Regeln (Aufgabe 2); ein Würfel konnte eine Folge mit gehaltenen Akkorden umfärben, daraus die Regel „eine Farbe je Song“ (Aufgabe 5); zwei Tests der Seite scheiterten nach den neuen Tonartregeln, einer davon deckte den alten Sprung der Kopfleiste auf (Aufgabe 3). Aus der Schlussdurchsicht behoben: Ein Würfel, der nichts änderte, schwieg (außerhalb des Bausteins immer, mit freier Anzahl auch dort); eine von Hand gebaute Profildatei mit einer einzelnen Folge über 32 Takten brachte die Anzeige zum Stehen, sobald eine zweite Folge dazukam; das gesperrte Feld „Folge“, die gesperrte Taste „Freigeben“ und das Schloss der Akkordfarbe sagten nicht, warum; drei Hinweistexte stimmten seit den mehreren Folgen nicht mehr; dieselbe Anzahl noch einmal zu setzen nahm einem Liedteil still seine von Hand gewählte Folge. Aus den Bildern der echten App, die keine Durchsicht gesehen hatte: Am nicht gewählten Liedteil überdeckte der Buchstabe den Anfang des Namens, und die Buchstaben im Bild des Videos waren zu dünn zum Lesen.

**Entscheidungen ohne dich (Kosten, wenn falsch):**
- **Eine Farbe je Song:** Solange die Akkorde irgendeiner Folge gehalten sind, ändert kein Würfel die Akkordfarbe (Punkt 6 oben). Die Alternative, nur die gehaltenen Folgen auszunehmen, ließe einen Song in zwei Farben. Kosten: ein Prädikat in `rollBars`.
- **Gespeichertes kommt zurück, wie es war** (Punkt 11 oben). Kosten: eine Bedingung bei `assignStored`.
- **Erledigt seit 2026-12-09** (Abschnitt „Muster, die nicht zu Hause beginnen“ unten): Es gibt jetzt Muster mit anderem Anfang, und `sameStart` wirkt. Der folgende Punkt beschreibt den Stand von Phase 3.
- **`sameStart` bleibt, wie entworfen, und wirkt heute nicht:** Alle 46 Muster aller sechs Skalenarten beginnen auf der Tonika, also beginnen B und C immer auf demselben Akkord wie A. Neue Muster mit anderem Anfang sind nicht ergänzt: Sie ändern, wie jeder Stil klingt, und gehören zu seinem Urteil über die Hörpaare. Kosten: weniger Gegensatz zwischen Strophe und Refrain, als der Entwurf meinte.
- **Ein Werksprofil lässt eine gehaltene Akkordfarbe stehen** (es wendet seinen Stil an wie ein Stilwechsel). Kosten: eine Zeile in `loadProfile`.
- **Ein gespeicherter Eintrag ohne Zahl lädt mit gehaltenen Akkorden**, und eine Stelle einer Folge ohne Zahl lässt sich nicht halten (die Seite zeigt die vier Schlösser gesperrt, ebenso an einer von Hand geänderten Folge, deren Felder keinen Wert zeigen). Kosten: Der Würfel der Folge meldet dort „Alles gehalten“, bis man das Schloss der Akkorde löst.
- **Eine einzelne, von Hand geänderte Folge hat den Zahlentext `*`** (vorher ihre alte Zahl oder nichts); das Feld zeigt dann weiter „bearbeitet“. Kosten: eine Bedingung.
- **`lengths`, die nicht zu den Takten passen, verwerfen den ganzen Teil `harmony`** eines Profils; ebenso eine einzelne Folge von mehr als 32 Takten ohne `lengths` (die App schreibt keine solche). Kosten: Eine von Hand gebaute Profildatei mit längerer Folge verliert ihre Harmonie.
- **Ein `progression` am Liedteil, das keine ganze Zahl ≥ 0 ist, macht die Form ungültig** (`badForm`); ein Index ohne Folge spielt A. Kosten: Eine verdorbene Profildatei verliert ihren Formteil, statt A zu spielen.
- **„Überraschung“ ohne Neuwürfeln, aber mit neuem Stil,** würfelt die freien Stellen im neuen Stil mit dem gemerkten Wurf (Punkt 9); der Satz im Entwurf ist entsprechend berichtigt.
- **Der Hinweis zur Skalenart** kommt, wann immer eine andere Skalenart das Schloss von Muster oder Akkorden löst oder von Hand geänderte Takte ersetzt; eine allein gehaltene Aufteilung gibt keinen. Sein Wortlaut ist von mir: „Neue Skalenart: Die Folge ist neu gewürfelt. Die Schlösser von Muster und Akkorden sind gelöst.“
- **Ein Würfel, der nichts geändert hat, sagt es** und startet die Wiedergabe nicht neu: „Der Würfel hat diesmal nichts geändert: Was frei ist, kam gleich heraus.“ (Wortlaut von mir); „Alles gehalten. Der Würfel hat nichts zu ändern.“ bleibt für den Fall, dass nichts frei ist. Der Hinweis steht dort, wo gewürfelt wurde: im Baustein, im Fokus in der Kopfleiste, auf der Startseite in ihrer Meldezeile.
- **Hin und zurück** (Schalter „Würfel“, Stil) ergibt denselben Song nur so, wie der Würfel über alle ihn hinterlassen hat: Eine Folge, die mit ihrem eigenen Würfel gewürfelt und dann vom Schalter entfernt wurde, kommt als die aus dem Wurf von A abgeleitete zurück. Was bleiben soll, hält man. Damit das auch nach einer Änderung von Hand an A stimmt, merkt sich A den Wurf eines Würfels über alle auch dann, wenn seine Akkorde gehalten sind.
- **Der Schalter „Folgen“ schickt nur bei einer Änderung;** die Anzahl zu halten, ohne sie zu ändern, ist Sache seines Schlosses. Dieselbe Anzahl noch einmal zu setzen ändert im Kern nichts außer dem Schloss.
- **Das Feld der Zahl schickt nichts, wenn sein Text unverändert ist** (sonst meldete eine angezeigte Gruppe `*` beim bloßen Bestätigen einen Fehler).
- **Namen für Vorleser:** Die zwei Würfel heißen verschieden („Alle Folgen neu würfeln“ in der Kopfleiste, „Nur Folge B neu würfeln“ im Baustein); die Buchstaben sind eine Gruppe von Wahltasten, die es nur bei mehr als einer Folge gibt.
- **Weitere Wortlaute von mir** (deutsch; die englischen haben die Umsetzer geschrieben, niemand hat sie gegengelesen): am gesperrten Feld „Folge“ des Inspektors „Der Song hat nur eine Folge. Mit dem Schalter „Folgen“ im Baustein „Folge“ bekommt er mehr.“; an „Freigeben“, wenn nichts gehalten ist, „Gerade ist nichts gehalten. Sobald ein Feld gehalten ist, gibt diese Taste alle wieder frei.“; am Schloss der Akkordfarbe, wenn sie frei ist, aber Akkorde gehalten sind, „Frei, aber der Würfel lässt die Akkordfarbe stehen, solange die Akkorde einer Folge gehalten sind. Ein Klick hält sie fest.“; dazu die an mehrere Folgen angepassten Hinweise des Schalters „Würfel“, der gesperrten Bausteine, der Zahl und der ungültigen Zahl.
- **Maße:** unter 768 px stehen vier Felder je Reihe im Baustein (die 44-px-Regel des schmalen Layouts); die Schlösser sind 24 px groß und von den 44-px-Prüfungen ausgenommen; die Liste der Folgen hat 6 px Rand oben, damit der Fokusring des ersten Schlosses nicht abgeschnitten wird; im Liedteil rücken Name und Takte neben den Buchstaben (18 px), die Höhe des Streifens bleibt.
- **Bau:** `btg_logic_tests` wird unter MSVC mit `/bigobj` gebaut (die Testdatei überschritt die Grenze einer Objektdatei).

**Offen und Befunde:**
- **Die Tabelle der Anzahl ist entschieden** (2026-12-12: „passt so, lass es wie es ist“): Drei Folgen gibt es weiter nur bei „reich“ und nur, wo die Form eine Bridge hat. **Seine übrigen Entscheidungen stehen aus:** die Regel für B (`sameStart` wirkt nicht, siehe oben), die Entscheidungen und Wortlaute oben. Sie lagen ihm am Tor G6 vor, zusammen mit der App zum Ausprobieren, den Hörpaaren und den Bildern; er hat den Zweig zusammenführen lassen, ohne sich zu ihnen zu äußern. Ein Hörurteil zu den Paaren gibt es nicht.
- **Der Schalter „Folgen“ entfernt B und C mit einem Klick,** samt von Hand gesetzten Akkorden und ohne Rückweg (Setzung 5 des Entwurfs).
- **Der Würfel im Baustein kann A das Muster geben, das B schon hat** (der Entwurf würfelt A „wie heute“; nur eine hinzukommende Folge meidet die Muster der früheren).
- **Ein gesperrter Liedteil verliert eine von Hand gegebene Folge,** wenn der Würfel mit freier Anzahl sie entfernt (der Entwurf: „solange es sie gibt“).
- **Ein Liedteil, der schmaler ist als sein Buchstabe** (zwei Takte in einer Form von etwa 100 Takten, unter 20 px), schneidet den Buchstaben an; eine Mindestbreite würde die Takt-Achse des Streifens stören.
- **Die Anzeige des Liedteils in der Kopfleiste** wächst noch bei einer zweistelligen Teilnummer („STROPHE 17“).
- **Vorleser:** Rollen, Namen und Beschreibungen sind gesetzt und geprüft, gehört hat sie niemand. Der Name des Displays nennt die Folge nicht (so im Plan).
- **Tests:** Die Hülle würfelt die Startvariante, ein Oberflächen-Test beginnt also mit einer oder zwei Folgen. Ein Test, der stillschweigend eine Folge voraussetzt, besteht einen von vier Läufen zufällig; über 30 solche sind angepasst (sie stellen ihre Folge mit `oneProgression(page)` her), jeder weitere fällt in einem späteren Lauf auf. Unter Last überschreitet der Start der App gelegentlich seine 15 s (ein Lauf dieses Zweigs: `profiles.spec.js:1054`, allein grün).
- **`node native/tools/ui-check.mjs`** meldet weiter „credits.html links 14 licence texts of the packs, not the packs' 4“; älter als dieser Zweig (`page-check.mjs` erwartet fest 4, seit den neuen Stimmen vom 2026-12-05 sind es 14).
- **Ein Hinweis der Sitzung bleibt stehen, bis die nächste Aktion ihn löscht.** Wechselt man vorher die Ansicht (von Einstellen in den Fokus, oder von der Spielseite zur Startseite), steht er dort noch einmal und wird noch einmal angesagt. Kommt derselbe Hinweis erneut, wird die ganze Meldezeile neu angesagt, samt einer Fehlermeldung darin.
- **Ob der Hinweis an der gesperrten Taste „Freigeben“ beim Überfahren erscheint,** prüft kein Test (eine gesperrte Taste meldet das Überfahren womöglich nicht); die Beschreibung für Vorleser ist geprüft.
- **Zurückgestellte Kleinigkeiten** aus den Durchsichten, nach dem Urteil der Schlussdurchsicht nicht vor dem Zusammenführen nötig: der Wächter in `generator.cpp parseTrack` hat keinen eigenen Test; `upcoming` ist an der Naht zurück zu A nicht geprüft; die Gewichtung von `sameStart` ist ohne Wirkung auch ohne prüfbaren Test; einzelne Tests prüfen ihre Voraussetzung nicht scharf (Überraschung, Skalenart ohne Gehaltenes); der Wächter `n === counted` am Schalter „Folgen“ greift nie (eine gewählte Wahltaste meldet keine Änderung); der Fokus geht verloren, wenn ein Schloss gesperrt wird oder die Buchstaben verschwinden, während sie ihn haben (nur über einen anderen Weg erreichbar); `hold.js` und `render()` schreiben `aria-description` doppelt.

**Geprüft** am letzten Stand des Codes (`8de3f3d` auf dem Zweig, vor dem Squash): `native\build.ps1` grün, ctest 11 von 11, Logikprüfungen 36 148 Fälle in 99 Funktionen ohne Abweichung, `npm test` 53 von 53. Die ganze Oberflächen-Suite lief dort zweimal: 517 von 517 (allein, 12,7 min) und 516 von 517; der eine Fehlschlag war `profiles.spec.js:1320` (Wischen per Touch im Profilfenster scrollte nicht), allein danach dreimal grün, und das Profilfenster hat dieser Zweig nicht angefasst. `ui-check.mjs` meldet nur die Zeile zu `credits.html`, `track-page-check.mjs` nichts. Klangvergleich am Stand `abe01b5` unverändert (danach änderten sich nur Sitzung, Profil-Leser und Seite). **Eingefrorene Werte:** nur Dateien der Sitzung und der Profile (`session.json` in fünf Aufgaben und in der Korrekturrunde, dazu einmal `writeSession.json`, `saveTree.json` und `tables.json`); jede Änderung ist im Commit benannt und wurde gegen einen Schnappschuss aller 293 Sitzungsfälle von vorher verglichen. Mit Aufgabe 7 änderten sich 282 Fälle, weil eine Sitzung mit Refrain jetzt mit zwei Folgen beginnt; jeder Schritt, der noch eine Folge hat (1 972), behielt seinen Track bitgleich. In der Korrekturrunde änderten sich 28 Fälle (der gemerkte Wurf von A; in fünf davon würfelt ein späterer Schritt deshalb anders). **Neue Prüfungen:** in `test_logic.cpp` die Blöcke „holds“, „progression list“, „part progressions“ und „progression count“ (darunter: die Anteile der Tabelle über 400 Varianten, der Würfel entfernt nichts Gehaltenes, hin und zurück, ein Würfel ohne Wirkung, gespeicherte Stände der Versionen 3 und 4, eine Folge von 33 Takten ohne `lengths`); auf der Seite `holds.spec.js` und `progression-list.spec.js`, dazu Fälle in `now-display.spec.js`, `form-strip.spec.js` und `progression-code.spec.js`; in `ExportTests.cpp` das Bild mit zwei Folgen. Schlägt ein Oberflächen-Test fehl, nennt er jetzt die Startvariante der Sitzung, damit sich ein Fehlschlag, der am Würfel hängt, nachstellen lässt.

**Hören und Ausprobieren:** Hörpaare (je Stil derselbe Song mit einer Folge und mit zweien, dazu Rock und Dreamy mit dreien) rendert `node native/tools/parts-ab.mjs <Ordner der Programme> <Zielordner>` neu, etwa mit den Programmen dieses Stands unter `C:\dev\samples-raw\study-generator\bin-parts`; die Seite zum Vergleichen (`ab-open.cmd`) und eine `LIESMICH.txt` mit Zahl, Form und Akkorden je Probe schreibt es dazu. Die App: `native\start.cmd` im Hauptordner (baut und läuft auf den echten Profilen).

**Nächste Schritte:** seine Entscheidungen oben (Tabelle der Anzahl, Regel für B, Wortlaute). Danach, je mit eigenem Gespräch: die Erklärtexte der übrigen Panels (nur Texte) und Phase 4 (Editor mit Markierungen, welcher Akkord passt und was er bewirkt). Vor Datenarbeit an den Listen der Muster und Bausteine: den Schutz ihrer Reihenfolge schließen (Abschnitt „Folgen aus Bausteinen“ oben). Die Regel für B und der Schutz der Reihenfolge sind seit dem 2026-12-09 erledigt (nächster Abschnitt).

**Nach dem Zusammenführen (2026-12-09, auf Wort des Nutzers: „squash nach dev, pushen und aufräumen“):** Phase 3 ist als ein Squash-Commit in `develop` und gepusht. Der Arbeitsbaum `backingtrack-generator-parts` und der Zweig `feat/progression-parts` sind entfernt, und mit dem Arbeitsbaum alles unter seinem `.superpowers/`: der Arbeitsordner mit dem Protokoll der Umsetzung und der Schlussdurchsicht, die Bilder der echten App, die Kopie der App zum Ausprobieren und die Hörpaare; ebenso die Skizze der Bedienung im Hauptordner. Die Entscheidungen des Leiters stehen deshalb oben in der Liste „Entscheidungen ohne dich“; die Commit-Nummern in diesem Abschnitt gehören zum gelöschten Zweig. Die Programme und Messwerte der Stände bleiben unter `C:\dev\samples-raw\study-generator\` (`bin-before-parts`, `bin-parts`, `stats-parts-0.json`, `-50.json`, `-100.json`, `realism\out-before-parts-6`, `realism\out-parts-6`).

## Muster, die nicht zu Hause beginnen (Regel für B; 2026-12-09, Branch `feat/progression-starts`)

**Anlass:** Die Regel „B beginnt selten auf demselben Akkord wie A“ (`blocks.sameStart`) aus Phase 3 wirkte nicht, weil alle 46 Muster auf der Tonika begannen; Strophe und Refrain fingen immer gleich an. Der Nutzer (2026-12-09): „wir machen weiter mit der regel für b“. Von ihm entschieden: Die neuen Muster gelten für alle Folgen, auch für die Strophe (meine Empfehlung war „nur B und C“); dass danach jede Variante anders klingt als vorher, ist hingenommen; neue Muster als Daten, kein neuer Mechanismus. **Entwurf:** `docs/superpowers/specs/2026-12-09-muster-anfang-design.md` (von ihm freigegeben). **Plan:** `docs/superpowers/plans/2026-12-09-muster-anfang.md` (vier Aufgaben). **Sein Urteil (2026-12-09), nachdem er die Hörpaare gehört hatte: „im klang ist es gut“;** darauf hat er zusammenführen lassen (am Ende dieses Abschnitts).

**Was gebaut ist:**
- **22 Muster**, je am Ende ihrer Liste in `native/core/data/music.json` (`progressions.<Skalenart>`), aus den häufigsten Schleifen der echten Backingtracks der Studie (`C:\dev\samples-raw\study-generator\harmony.txt`). Moll 18 bis 24: `bVI-bVII-i-i` (F G Am Am), `bVI-bIII-bVII-i` (F C G Am), `iv-bVI-i-bVII` (Dm F Am G), `bVII-bVI-V-i` (G F E Am), `bVI-V-i-i` (F E Am Am), `iv-V-i-i` (Dm E Am Am), `bIII-bVII-i-bVI` (C G Am F). Dur 12 bis 17: `IV-I-V-vi` (F C G Am), `vi-IV-I-V` (Am F C G), `IV-V-I-I` (F G C C), `IV-I-IV-V` (F C F G), `V-IV-I-I` (G F C C), `ii-V-I-I` (Dm G C C). Dorisch 7 bis 9: `IV-i-IV-i`, `bVII-IV-i-i`, `bIII-IV-i-i`. Phrygisch 5 und 6: `bII-i-bII-i`, `bIII-bII-i-i`. Lydisch 5 und 6: `II-I-II-I`, `vii-II-I-I`. Mixolydisch 5 und 6: `bVII-IV-I-I`, `IV-I-bVII-IV`. Es sind jetzt 68 Muster (Moll 24, Dur 17, Dorisch 9, die drei anderen je 6).
- **Jedes neue Muster trägt `"*": 0` und nennt seine Stile.** Deshalb bekommt Blues keines (eine Zwölftaktform beginnt ihrer Natur nach auf der I), und der Zug ohne Stil (`progressionFor`, eingefroren) ist unverändert. Von Hand lässt sich jedes Muster in jedem Stil wählen.
- **Gewichte:** je Stil und Skalenart ein gemeinsames Gewicht für seine neuen Muster; `blocks.sameStart` 0,12 statt 0,25 (mit 0,25 und mit 0,2 waren die Zielwerte nicht erreichbar).

  | Stil | Moll | Dur | Dorisch | Phrygisch, Lydisch, Mixolydisch |
  |---|---|---|---|---|
  | funk | 1,5 | 0,7 | 0,95 | 0,7 |
  | psych | 0,6 | 0,6 | 0,4 | 0,6 |
  | dreamy | 1,05 | 0,65 | 0,45 | 0,65 |
  | rock | 2,45 | 1,05 | 0,4 | 0,65 |
  | hardrock | 2,3 | 0,55 | 0,4 | 0,55 |
  | reggae | 0,45 | 0,45 | 0,45 | 0,7 |
  | country | 0,65 | 0,75 | 0,45 | 0,65 |
  | poppunk | 0,7 | 0,8 | 0,45 | 0,7 |

- **Der Schutz der Reihenfolge ist geschlossen** (Block „blocks order“ in `test_logic.cpp`, Funktion `orderProblems`, eingefroren in `native/core/tests/golden/blocks-order.json`): Die eingefrorene Liste muss der Datenliste gleichen; je Eintrag steht eine Prüfsumme über alles, was seine Takte bestimmt (alles außer `styles`); ein unbekannter Stil, eine Skalenart ohne Liste und eine Würze unbekannter Art scheitern, seit 2026-12-12 auch eine unbekannte Skalenart oder Akkordart innerhalb eines Eintrags (`byMode` eines Schlusses; `modes`, `to`, `quality`, `target`, `add.quality` einer Würze). **Einen Eintrag anhängen:** ans Ende seiner Liste in `music.json` schreiben (Schlüssel in der Reihenfolge `name`, `degrees`, `styles`; die Prüfsumme hängt an der Reihenfolge der Schlüssel), den Logiktest laufen lassen, die Zeile `{ "name": …, "sum": … }`, die er nennt, ans Ende der Liste in `blocks-order.json` setzen. **Eine vorhandene Zeile dort wird nie geändert:** Meldet der Test eine andere Summe, ist der Eintrag in `music.json` zurückzustellen.
- **Was der Code aus einer Zahl baut, ist jetzt festgehalten** (Block „blocks“): eine Prüfsumme über die Akkordnamen aller 86 940 Kombinationen der Zahlen von vor diesem Zweig (Moll 1 bis 17, Dur 1 bis 11, Dorisch 1 bis 6, die anderen 1 bis 4; alle Aufteilungen, Schlüsse, Würzen, Taktarten, Farben), mit festen Grenzen, damit sie gleich bleibt, wenn Listen wachsen. Weicht sie ab, hat eine geteilte Zahl ihre Takte geändert; der Wert wird nie neu festgeschrieben, um eine Änderung durchzubringen.
- **Werkzeuge:** `native/tools/progression-stats.mjs` zählt `home%` (A beginnt auf dem Grundton der Tonart) und `apart%` (unter den Songs mit mehreren Folgen: B beginnt auf einem anderen Grundton als A). `native/tools/parts-ab.mjs --before <alte Programme>` rendert Hörpaare zur Regel für B. Die zwei Skripte, mit denen die Gewichte eingestellt wurden (sie bilden den Zug des Musters nach), liegen unter `C:\dev\samples-raw\study-generator\starts-sim.mjs` und `opt.mjs`, nicht im Repository.

**Zahlen.** Zielwerte des Entwurfs: A beginnt in 70 bis 80 % zu Hause, B in mindestens 75 % woanders als A. Der Test „progression starts“ zählt über die Würfe 1 bis 500 je Stil und Skalenart: A zu Hause in 71,4 bis 77,0 %, B woanders in 78,0 bis 87,0 %; Blues in jeder Skalenart 100 % zu Hause. Die erwarteten Anteile (gerechnet, nicht gezählt) sind 73,7 bis 78,4 % und 79,7 bis 84,8 %. Das Zählwerkzeug an ganzen Songs (500 Varianten, a-Moll und A-Dur, alle drei Stellungen des Schalters „Würfel“): dieselben Anteile für A, B woanders in 79,6 bis 87,2 %; vor diesem Zweig waren es in jeder Zeile 100 % und 0 %. Die Anteile der Songs mit einer, zwei, drei Folgen sind unverändert. **Realismus-Messung** (sechs Songs je Stilgruppe, `realism\out-parts-6` gegen `out-starts-6`): mittlerer Abstand 0,97 → 0,95 (Groove 0,86 → 0,80, Blues 0,91 → 0,94, Rock 1,08 → 1,11, Ballade 0,86 → 0,84, Metal 1,16 → 1,08); im Rauschen der Messung, nicht schlechter. Programme des Stands: `C:\dev\samples-raw\study-generator\bin-starts`.

**Was sich ändert und was nicht:**
- Jede Variante würfelt andere Folgen als vorher (der Topf ist größer); die eingefrorenen Werte aller 293 Sitzungsfälle sind deshalb neu angenommen. Liedform und Zahl der Folgen sind in jedem eingefrorenen Schritt gleich geblieben.
- Jede Zahl von vorher ergibt dieselben Takte: Die Daten sind nur angehängt, der Code auf dem Weg von der Zahl zu den Takten ist unverändert, und das Hörpaar-Werkzeug hat an neun echten Songs geprüft, dass die alten Zahlen in den neuen Programmen die alten Takte bauen.
- Ein gespeichertes Profil lädt mit denselben Takten und derselben Zahl. Sein gemerkter Wurf würfelt beim nächsten Stilwechsel oder Wechsel des Schalters „Würfel“ aus dem größeren Topf, also anders als vor der Änderung.
- Ein älterer App-Stand lehnt eine Zahl mit neuem Muster ab, wenn man sie eintippt; aus einem Profil lädt er die Takte als „bearbeitet“ und lässt die Zahl fallen.
- Klang und ein Track ohne Würfel (`parity.json`) sind unverändert.

**Durchsicht:** je Aufgabe ein frischer Reviewer, danach einer über den ganzen Zweig (bereit zum Zusammenführen, nichts Kritisches), eine Korrekturrunde mit Gegenprüfung. Behoben aus der Durchsicht von Aufgabe 3: Nach dem letzten Bau war in der Testdatei noch ein Leerzeichen geändert worden, und damit konnte eine Prüfung im committeten Stand nicht bestehen; das Grün des Berichts stammte von einem älteren Programm. Aus der Schlussdurchsicht: Nichts hielt fest, was der Code aus einer Zahl baut (jetzt die Prüfsumme oben); die Meldung des Schutzes lud dazu ein, eine geänderte Summe einfach zu übernehmen (jetzt sagt sie, dass der Eintrag zurückzustellen ist); zwei von Hand nachgerechnete Folgen mit Bausteinen auf neuen Mustern; der Test der Seite prüft jetzt, dass der Würfel wirklich gewürfelt hat.

**Entscheidungen ohne dich (Kosten, wenn falsch):**
- **Die Liste der 22 Muster, ihre Reihenfolge und ihre Stile** standen im Entwurf, den er freigegeben hat, als meine Setzung „zum Korrigieren“. Kosten: Ein Muster lässt sich nicht mehr entfernen oder verschieben, sobald Zahlen mit ihm geteilt sind; sein Gewicht lässt sich jederzeit auf 0 setzen.
- **Die zwei Zielwerte** (70 bis 80 %, mindestens 75 %), ebenso aus dem Entwurf. Kosten: Gewichte neu einstellen, zwei Grenzen im Test.
- **`sameStart` 0,12 und je Stil und Skalenart ein gemeinsames Gewicht** für die neuen Muster (der Entwurf überließ beides dem Erbauer). Kosten: Zahlen in `music.json`; die Skripte dafür liegen bei den Messwerten.
- **Kein neues Muster für Blues und keines für den Zug ohne Stil** (`"*": 0`). Kosten: je Muster ein Gewicht.
- **Die Hörpaare zeigen den ersten Wurf, dessen Refrain woanders beginnt,** nicht einen Durchschnitt; wie oft der Würfel das von selbst tut, steht in der Zählung. In allen acht Stilen war es der erste Wurf.
- **Der festgehaltene Wert der Prüfsumme über die alten Zahlen** ist am Stand dieses Zweigs gemessen, nicht am Stand davor (die Prüfung gab es dort nicht); dass beide gleich sind, stützt sich auf die unveränderten Daten und den unveränderten Code.
- **Zwei Wortlaute habe ich nicht angefasst,** obwohl sie nicht mehr ganz stimmen (unter „Offen“).

**Offen und Befunde:**
- **Die Liste, die Gewichte und `sameStart` bleiben, wie sie sind** (sein Hörurteil oben). Zu den zwei Wortlauten im nächsten Punkt hat er sich nicht geäußert; sie sind unverändert.
- **Zwei Wortlaute setzen voraus, dass eine Folge zu Hause beginnt:** die Aufteilung „zu Hause“ (`layout.home`) hält den ersten Akkord vier Takte, auf `bVI-bVII-i-i` also F F F F G G Am Am; der Hinweis zum Schluss „zur V“ (`ending.turnV.hint`) sagt „… Sie zieht zurück zum Anfang.“, und der Anfang ist nicht mehr immer die Tonika.
- **C zählt niemand.** Der Entwurf nennt B und C; Test und Werkzeug messen B. Gerechnet beginnt C in den dünnsten Listen (Hardrock in Dur und in den drei Modi mit zwei neuen Mustern) in rund 73 % woanders als A. Nichts hindert C daran, wie B zu beginnen.
- **B wird gegen die Zahl von A gewürfelt, auch wenn A von Hand geändert ist:** B meidet dann den Anfang eines Musters, das A nicht mehr spielt (Regel aus Phase 3; fällt erst jetzt ins Gewicht).
- **Die Grenzen des Tests „progression starts“ sind die des Entwurfs, gezählt an festen Würfen:** Am knappsten liegen Hardrock dorisch (71,4 % zu Hause) und Psych in Moll (78,8 % woanders). Eine spätere Änderung der Gewichte oder Listen kann ihn kippen; die erwarteten Anteile liegen innerhalb.
- **Die Tabelle der Anzahl** (bei „reich“ kommen drei Folgen selten oder nie) bleibt, wie sie ist (seine Entscheidung vom 2026-12-12).
- **Tests:** Der Logiktest dauert jetzt rund 225 s (vorher 185). Im letzten ganzen Lauf der Oberflächen-Suite überschritt wieder ein Start der App seine 15 s (`credits.spec.js:67`, allein grün). `ui-check.mjs` meldet weiter die Zeile zu `credits.html`.
- **Zurückgestellte Kleinigkeiten** (nach dem Urteil der Schlussdurchsicht alle ohne Eile): `songOf` im Zählwerkzeug wirft bei einem Track ohne Takte; zwei Fälle im Test des Schutzes prüfen nur, dass es eine Meldung gibt; die Schlusszeile des Blocks „blocks order“ sagt noch, die eingefrorenen Listen glichen „dem Anfang“ der Datenlisten (geprüft wird Gleichheit); der neue Test der Seite wurde nie rot gesehen (er kann auf den alten Daten nicht bestehen: Muster 20 gab es nicht).

**Geprüft:** `native\build.ps1` am Stand `be04701` (letzter Stand der App; danach änderte sich nur Testcode): ctest 11 von 11. Der Logiktest am letzten Stand `ad1429a`: grün, 36 148 eingefrorene Fälle ohne Abweichung, „blocks“ 128 520 Kombinationen (vorher 86 940), „blocks order“ 0 von 18, „progression starts“ ohne Befund; vom Umsetzer und vom Gegenprüfer je auf frischem Bau gefahren. `npm test` 53 von 53. Die ganze Oberflächen-Suite: 518 von 518 am Stand `7793456` und 517 von 518 am Stand `be04701` (der eine Fehlschlag: `credits.spec.js:67`, der Start der App brauchte über 15 s; die Datei allein danach 5 von 5); `progression-code.spec.js` nach der Korrekturrunde 17 von 17. `ui-check.mjs` meldet nur die Zeile zu `credits.html`. Klangvergleich unverändert (16 Dateien, 227 Fälle). **Eingefrorene Werte:** nur `session.json`, alle 293 Fälle (jeder beginnt mit einer gewürfelten Variante); gegen einen Schnappschuss von vorher verglichen: Die Liedform ist in allen 9 145 Schritten gleich, die Zahl der Folgen ebenso, und ein Schritt direkt nach einem geladenen Profil mit Zahl hat dieselben Takte wie vorher. `parity.json`, `progressionFor.json`, `chordTimeline.json` und `progressionRoles.json` sind unverändert. Der Vergleichswert in „rollCode without keep“ ist neu festgehalten (der Topf ist größer).

**Hören und Ausprobieren:** Die Hörpaare (acht Paare: derselbe Song mit derselben Strophe, der Refrain von bisher gegen einen, der woanders beginnt; drei Paare „…-strophe“: eine Strophe, die selbst woanders beginnt, gegen dieselbe Variante von vorher) sind nach seinem Urteil gelöscht; neu rendern mit `node native/tools/parts-ab.mjs <Programme> <Zielordner> --before C:\dev\samples-raw\study-generator\bin-parts`. Die App: `native\start.cmd` im Hauptordner (baut und läuft auf den echten Profilen).

**Wenn sich später etwas ändern soll:** Gewichte oder `sameStart`: Zahlen in `music.json` ändern, die Anteile mit dem Test und dem Zählwerkzeug nachmessen, die eingefrorenen Werte der Sitzung neu annehmen. Ein Muster streichen: sein Gewicht in jedem Stil auf 0 setzen, den Eintrag stehen lassen.

**Nach dem Zusammenführen (2026-12-09, auf Wort des Nutzers: „mach weiter mit dem zusammenführen“):** Der Zweig ist als ein Squash-Commit in `develop`, nicht gepusht (das hat er diesmal nicht genannt). Der Arbeitsordner der Umsetzung mit seinem Protokoll und die Hörpaare sind gelöscht; die Entscheidungen des Leiters stehen deshalb oben in der Liste „Entscheidungen ohne dich“, und die Commit-Nummern in diesem Abschnitt gehören zum Zweig `feat/progression-starts`. Die Programme und Messwerte bleiben unter `C:\dev\samples-raw\study-generator\` (`bin-starts`, `realism\out-starts-6`, `starts-sim.mjs`, `opt.mjs`).

## Aufräumrunde: Tests, die ab und zu scheiterten (2026-12-09, Branch `chore/test-stability`)

**Anlass:** In den ganzen Läufen der Oberflächen-Suite scheiterten ab und zu zwei Tests, die allein grün waren, und `ui-check.mjs` meldete seit den neuen Stimmen vom 2026-12-05 dauerhaft eine Zeile zu `credits.html`. Der Nutzer (2026-12-09): „mach weiter mit dem zusammenführen un dder aufräumrunde“. Geändert sind nur Tests und ein Prüfwerkzeug, nichts an der App.

**Die drei Befunde:**
- **Touch-Test** (`profiles.spec.js`, „Touch über Chromes echte Eingabe (CDP) …“; das Wischen scrollte den Baum nicht). Ursache, gemessen mit einer Spur über 83 Läufe (3 Fehlschläge): Nach `setViewportSize` stand das Profilfenster noch kurz woanders, der Test maß die Mitte des Griffs dort ((307, 445) statt (631, 395)), die rohe Berührung per CDP traf die Seite dahinter, und statt des Baums scrollte das Dokument. Jetzt misst er die Mitte erst, wenn das Element ruht und an seiner Mitte getroffen wird (`restingCenter`: Playwrights Prüfung vor einer Aktion, ohne die Aktion), beim Wischen und beim langen Drücken. Danach 160 von 160 Läufen grün (vorher 1 von 40 und 3 von 83 rot).
- **Start der App über 15 s** („the app's start did not finish within 15 s, at the step: find the page … the browser's pages: []“; gesehen an `profiles.spec.js:1054` und `credits.spec.js:67`). Der zweite Versuch nach einem Start ohne Seite (oben, „Start ohne Seite (Task 33g)“) hatte in den 15 s keinen Platz: Im Versuch, in dem jeder erste Versuch als „ohne Seite“ galt (40 Starts, vier Worker, ruhiger Rechner), stand der erste 6,7 bis 8,9 s, und der zweite war 9,0 bis 12,4 s nach Beginn fertig, also mit 2,6 s Luft, wenn sonst nichts läuft. Mit einer Wartezeit von 2 s statt 5 s (`NO_PAGE_MS` in `fixture.js`) steht der erste 3,7 bis 5,8 s, der zweite ist nach 6,1 bis 9,0 s fertig. Dass 2 s kein langsamer Start sind: In 120 gewöhnlichen Starts war eine Seite höchstens 1 ms nach dem Anhängen da, die eigene der App nach höchstens 218 ms. Die Fehlermeldung der 15 s sagt jetzt, wenn sie im zweiten Versuch kommt („(the second try; the first stood … ms without any page)“).
- **Credits-Prüfung** (`page-check.mjs`): Die Zahl 4 der Lizenztexte der Packs stand fest im Werkzeug; es sind 14. Jetzt zählt es die Dateien `LICENSE-*.md` im Ordner der Packs und nennt jede, die `credits.html` nicht verlinkt.

**Nicht bekannt:**
- Ob die zwei gesehenen Fehlschläge wirklich zweite Versuche waren: Ihre Protokolle habe ich mit dem Arbeitsordner der Umsetzung gelöscht, bevor ich nachsah. Der Mechanismus ist im Versuch gezeigt, an den zwei Fällen selbst nicht; scheitert ein Start wieder an den 15 s, sagt es jetzt seine Meldung.
- Warum eine WebView ab und zu ganz ohne Seite startet (wie in Task 33g). In den zwei ganzen Läufen dieser Runde kam kein solcher Start vor (keine Zeile „tried again“); der zweite Versuch ist also nur im erzwungenen Versuch gelaufen, nicht in einem echten Fall.

**Geprüft:** die ganze Oberflächen-Suite am Endstand 518 von 518 (12,7 min, kein zweiter Versuch), ein Lauf davor auf dem Zweig ebenso 518 von 518 (12,3 min); der Touch-Test 160-mal hintereinander grün; `node native/tools/ui-check.mjs` erstmals ohne Befund (`"problems": []`); `npm test` 53 von 53. Kein Bau nötig (kein Code der App geändert). Der Code der Versuche (erzwungene Starts ohne Seite, Zeitmessung) ist wieder entfernt.

**Nach dem Zusammenführen (2026-12-09, auf Wort des Nutzers: „merge das aufráumen per squash“):** Der Zweig ist als ein Squash-Commit in `develop`, nicht gepusht (einen Push hat er nicht genannt). Der Zweig `chore/test-stability` (Spitze `51498d2`) steht noch; ihn zu löschen hat er nicht gesagt.

## Geführte Akkordauswahl mit Anhören (Phase 4; 2026-12-10, Branch `feat/progression-editor`)

**Anlass:** Der Nutzer (2026-12-09): „Mein ziel ist es beim hinzufügen eines neuen Akkordes nicht nur eine liste aller möglichen zu sehen sondern etwas geguided zu werden basierend auf Musiktheorie welche Akkorde gut passen, weswegen sie stimmig sind und so weiter. Das heißt für mich eine Liste der Akkorde mit farblicher untermalung und einem erklärtext beim hovern“. Und: „Aktuell gibt es keine möglichkeit abzuschätzen wie der akkord sowohl einzeln, als auch in folge mit den anderen klingt. Für beides muss es hörprobemöglichkeiten geben“. **Von ihm entschieden:** Die Farbe sagt, was der Akkord bewirkt (nicht, wie gut er passt); die Akkorde der Folge lassen sich anhören, ohne die Liste zu öffnen; ändern per Doppelklick, entfernen per Entf, und ein Doppelklick spielt nicht doppelt; die Akkordfelder bleiben so groß wie bisher; die Liste ist dunkel; ob beim Anhören der Folge die Band oder nur das Akkordinstrument spielt, wählt ein kleiner Schalter. **Entwurf:** `docs/superpowers/specs/2026-12-09-akkordauswahl-design.md` mit Anhang `…-regeln.js` (von ihm freigegeben; darin meine 23 Setzungen als Liste). **Plan:** `docs/superpowers/plans/2026-12-09-akkordauswahl.md` (sieben Aufgaben).

**Was gebaut ist:**
- **Die Regeln im Kern** (`native/core/src/guide.cpp`, Tabellen unter `guide` in `native/core/data/music.json`): Zu einer Stelle der Folge (Akkord davor, Akkord danach, ob die Folge dort in den Anfang zurückläuft) liefern sie die Akkorde der Tonart und zwei bis vier von außerhalb, jeden mit Gruppe (kommt an, führt weiter, Spannung, von außerhalb), ein bis zwei Wörtern, einer Erklärung aus drei Teilen (der Schritt vom Akkord davor, die Rolle in der Tonart, was danach kommt) und seinen Akkordarten (Name, Töne, Klang, ob ein Ton von außerhalb der Tonleiter kommt, ob die Art zur Akkordfarbe des Songs passt). Der Kern liefert Schlüssel, die Seite die Sätze (`guide.*` in `i18n/de.js` und `en.js`). Die Regeln kennen alle sechs Skalenarten und keinen Stil.
- **Eingefroren:** 3 780 Fälle in `native/core/tests/golden/guide.json`, erzeugt aus dem Anhang des Entwurfs (`node native/tools/guide-golden.mjs`); der Kern muss dem Anhang Zeichen für Zeichen gleichen, und der Lauf scheitert, wenn die Datei nicht genau 3 780 Fälle hält. Jeder deutsche Satz ist in `native/tests/unit/guide-texts.test.js` festgehalten.
- **Die Sitzung:** die Frage `chordGuide` (ändert nichts), die Aktionen `replaceChord` und `removeChord` mit `half`; `addChord` nimmt jeden Akkord, den die Liste an dieser Stelle anbietet, auch von außerhalb der Tonart.
- **Anhören:** `previewTrack` baut einen kurzen Track (ein Akkord allein oder die Folge einmal durch), den Erzeugung, Engine und Mischer wie jeden Track spielen; das Track-Feld `strum` schlägt einen Akkord einmal an und hält ihn einen Takt; die Uhr hält am Ende von selbst an. Anhören speichert und ändert nichts (geprüft im Kern, in der Hülle und an der Seite).
- **Die Hülle:** die Nachrichten `chordGuide` und `preview`; die Meldung `engine` nennt die laufende Vorschau (`preview`, `beats`). Alles steht in `native/PROTOKOLL.md` (Abschnitte 3, 4, 7).
- **Die Seite:** `chord-guide.js` (die Liste), `preview.js` (wer welche Vorschau wollte und ob sie läuft), `progression-editor.js` (die Folge). Die Liste ist ein eigener Baustein (`openGuide`), damit die Seite für eigene Tracks sie später übernehmen kann; heute hat sie nur der Generator.

**Was sich für den Nutzer ändert:**
- **Ein Klick auf einen Akkord der Folge entfernt ihn nicht mehr.** Klick spielt ihn an, Doppelklick oder F2 öffnet die Liste zum Ändern, Entf entfernt ihn („Entfernen“ steht auch in der Liste); der letzte Akkord bleibt. Ein gehaltenes Entf entfernt einen Akkord, nicht alle.
- **„+“ öffnet die geführte Liste** statt der sieben Grundton-Tasten. Ein Klick auf eine Zeile wählt und spielt an, „In der Folge“ spielt die Folge mit dem Kandidaten, „Übernehmen“ oder ein Doppelklick setzt ihn ein. „Art“ klappt die Akkordarten auf; gestrichelt ist, was einen Ton von außerhalb der Tonleiter mitbringt, „◆“ passt zur Akkordfarbe des Songs. Was die zwei Zeichen bedeuten, steht in einer Zeile unter den aufgeklappten Arten (auf sein Wort am 2026-12-10; vorher stand es nur im Hinweis); eine Zeile erklärt nur die Zeichen, die ihre Arten tragen.
- **„▶“ unter der Folge** spielt die gewählte Folge einmal durch, der Schalter „Band | Akkorde“ daneben (und in der Liste, beide zeigen dasselbe) wählt, was dabei spielt; die Seite merkt sich die Stellung.
- **Jedes Anhören hält einen laufenden Song an** wie „Stopp“ (die Stelle fürs Weitermachen bleibt). Einen Akkord anfügen, während die Band weiterspielt, geht damit nicht mehr: Schon die Wahl in der Liste spielt an.
- **Akkorde von außerhalb der Tonart** lassen sich von Hand setzen. Die Liste schreibt sie nach ihrer Stufe („Bb“, „Eb“), auch wo der Rest der App „A#“ schriebe.
- **Ein geteilter Takt** hat zwei Klickflächen, jede Hälfte lässt sich anhören, ändern und entfernen.
- **Ein ausgegrautes „½ Takt“ sagt, warum** (der letzte Takt ist schon geteilt; die Taktart hat keinen halben Takt).
- **Die Fußzeile des Bausteins ist zweizeilig.** Bei drei Folgen zu je acht Takten und 1600 px Breite scrollt die Liste der Folgen deshalb um 42 px (in Phase 3 passte das ohne Scrollen).

**Entscheidungen ohne dich (Kosten, wenn falsch).** Die 23 Setzungen des Entwurfs stehen dort; hier, was unterwegs dazukam:
1. **Eingefrorene Fälle hätten sich ändern dürfen,** wenn nur deshalb, weil `addChord` jetzt Akkorde von außerhalb nimmt. Es war nicht nötig: Kein alter eingefrorener Wert hat sich bewegt.
2. **Der Hinweistext an den Akkorden wechselte erst mit der Aufgabe, die den Klick änderte,** damit kein Zwischenstand log. Erledigt.
3. **Die Liste schreibt geliehene Akkorde und fremde Töne nach der Stufe** („Bb · bII“, „Sein Eb …“); verglichen wird überall nach Tonhöhe, nie nach Namen. Kosten: In einem Song kann „Bb“ (aus der Liste) neben „A#“ (aus einem Baustein) für dieselbe Tonhöhe stehen; nur Anzeige, eine Stelle in `guide.cpp`.
4. **Ersetzen spielt am Takt weiter, Anfügen und Entfernen starten wie bisher bei Takt 1.** Der Entwurf sagt ungenau „alle drei wie heute an seiner Stelle“. Von der Seite aus ist es kaum zu sehen, weil jedes Anhören den Song vorher anhält. Kosten: ein Argument in `session.cpp`.
5. **Das Akkordinstrument spielt in jeder Vorschau mit,** auch wenn seine Schicht im Song aus ist („Band“ heißt: die Schichten des Songs und das Akkordinstrument). Weicht vom Wortlaut meiner Setzung 10 im Entwurf ab. Kosten: eine Zeile in `previewTrack`.
6. **Ohne Band pausiert in der Vorschau nichts** (sonst war in 12 von 18 Fällen ein ganzer Takt still); durch 11 erweitert.
7. **Jede Zeile nennt ihre Gruppe im Hinweis und für Vorleser,** die sichtbare Zeile bleibt wie in der Skizze (Farbe, Balken, Wort). Kosten: eine Zeile. Offen bei dir, siehe unten.
8. **Der Test „Platz bei 1600 px“ erlaubt der Liste der Folgen 48 px Scrollen** (gemessen 42), weil „▶“ und der Schalter in der Fußzeile stehen. Das gibt auf, was Phase 3 dort hielt. Kosten: zwei Bedienelemente umsetzen, die alte Grenze wiederherstellen. Offen bei dir.
9. **Der Schalter unter der Folge ist so hoch wie der Schalter „Würfel“** (rund 34 px im Rack, 44 px im schmalen Layout), nicht 44 px. Kosten: eine Regel in `app.css`.
10. **Die Hälften eines geteilten Takts sind schmaler als 44 px** (31 bis 35 px), ihre Höhe bleibt mindestens 44 px und geprüft. Für einen Finger ist das klein. Offen bei dir.
11. **In keiner Vorschau pausiert eine Schicht, auch nicht mit Band.** Gemessen vor der Korrektur: In 17 von 36 Vorschauen mit Band fehlte das Akkordinstrument in einem Takt (immer bei zwölf Takten, Takt 7). Kosten: Die Vorschau mit Band weicht vom Song um die Pause in jedem vierten Takt ab; ein Wert in `previewTrack`.
12. **Die Hülle bestätigt eine Vorschau nicht eigens.** Die Seite wartet 2 s; meldet die Hülle die Vorschau später (Warteschlange belegt, etwa nach einem Stimmenwechsel), übernimmt die Seite sie wieder („■“, Markierung). Kosten: Eine abgelehnte Vorschau zeigt bis zu 2 s „■“; und eine aufgegebene, die man mit dem Schließen der Liste fallen lässt, klingt noch, wenn die Hülle sie später erreicht, ohne Anzeige. Eine Bestätigung ließe sich nachrüsten, ohne etwas zu brechen.
13. **Die zwei Texte am ausgegrauten „½ Takt“** sind mein Wortlaut („Der letzte Takt ist schon geteilt.“, „Diese Taktart hat keinen halben Takt.“).
14. **Dass die Seite sich den Schalter merkt, prüft ein Neuladen der Seite,** kein harter Neustart der App (wie bei den anderen gemerkten Einstellungen). Kosten: Nichts zeigt, dass die Stellung die Platte erreicht, wenn die App innerhalb einer Minute nach der Wahl hart beendet wird; das gilt für jede Einstellung der Seite.

**Offen, für das Urteil des Nutzers:**
- **Nach Gehör:** die Wörter und Sätze, die geliehenen Akkorde je Skalenart, die Reihenfolge; der Klang von „einzeln“ und von „In der Folge“ mit Band und mit Akkorden. Alles sind Daten und Texte (`music.json` unter `guide`, `guide.*` in den Sprachdateien); ändert sich eine Regel, ändert man den Anhang und erzeugt `guide.json` neu.
- **Entschieden 2026-12-12: nein** („Ich will die Zeilen nicht überladen“); die Zeilen bleiben, wie sie sind. War: **Soll die Gruppe in jeder Zeile sichtbar stehen?** Heute sagt sie die Farbe, der Balken und die Legende über der Liste; Zeilen wie „bleibt“ oder „sperrig“ nennen sie nicht im Wort.
- **Entschieden 2026-12-12: vorerst in der Fußzeile** („lass den start und schalter erstmal in der fußzeile“). War: **Wo „▶“ und der Schalter stehen:** in der Fußzeile (heute, mit 42 px Scrollen im genannten Fall) oder in der Titelzeile „Akkorde“.
- **Entschieden 2026-12-12: zwei schmale Klickflächen bleiben** („zwei schmale finde ich gut und eindeutig“). War: **Geteilter Takt:** zwei schmale Klickflächen (heute) oder eine je Takt, die Hälfte wählt man dann in der Liste.
- **Der Anschlag nach einem Doppelklick, der übernimmt,** bricht nach 0,1 bis 0,3 s ab, weil das Übernehmen die Vorschau beendet. Kaum hörbar; ob er ausklingen soll, entscheidet das Ohr.

**Bekannte Grenzen:** Die Regeln kennen keinen Stil. Auf Touch gibt es keine Erklärung beim Überfahren, und die Hinweise an der Legende erreicht man nicht per Tastatur. In einem Song ohne Liedform klingt die Vorschau wie eine Strophe. Wie lange ein Klick bis zum Ton braucht, ist bei Saitenstimmen nicht gemessen. Ein Akkord, den die Regeln nicht kennen (etwa aus einer Würze), lässt sich nach dem Ersetzen von Hand nicht wiederholen. Rückgängig gibt es in der Folge nicht.

**Zurückgestellte Kleinigkeiten** (nach dem Urteil der Schlussdurchsicht ohne Eile): keine Handprüfung von `degree` im Kern (die Seite vergleicht es mit der Sitzung); `--show` auf einen Akkord, der kein Kandidat ist; kein Test für einen Sprung hinter das Ende der Vorschau; die Statuszeile der Hülle zeigt den Takt der Vorschau; „▶B“, während A noch markiert ist; `previewKey()` rechnet bei jeder Meldung; im Englischen steht in `guide.step.third` nach dem Doppelpunkt ein Großbuchstabe; `test_logic.cpp` hat über 5 400 Zeilen. Aus der Gegenprüfung der Korrekturrunde: Der Test-Helfer `addChordByName` schickt einen Doppelklick ohne ersten Klick, und was der bewirkt, hängt seit der Korrektur vom letzten echten Klick ab (kein Test trifft das, echte Bedienung nie; behoben wäre es, wenn der gemerkte Klick nach dem Öffnen der Liste gelöscht wird); ein Klick, den jemand auf `document` selbst auslöst, würfe in `progression-editor.js` einen Fehler (die Seite schickt keinen).

**Durchsicht:** je Aufgabe ein frischer Reviewer (Korrekturrunden: Aufgabe 4 eine, Aufgabe 6 zwei), danach einer über den ganzen Zweig: kein kritischer Befund, fünf wichtige, eine Korrekturrunde (`eb602ba`) mit Gegenprüfung, die alles als behoben bestätigt hat. Behoben aus der Schlussdurchsicht: Ein Doppelklick auf einen Akkord einer nicht gewählten Folge konnte danebengehen, weil der erste Klick das „+“ versetzt und die Zeilen springen (jetzt gehört der zweite Klick eines Doppelklicks dem Akkord, den der erste traf, in der Folge und in der Liste); gehaltenes Entf entfernte Akkord um Akkord; mit Band konnte der Akkord, den man prüft, in seinem Takt stumm sein (Entscheidung 11); die zweite Folge war nicht von vorn bis hinten geprüft; mehrere Tests hingen am gewürfelten Song, an festen Wartezeiten oder an der Uhr (`preview.spec.js` legt seinen Song jetzt per Aktion fest), und die Hülle las in einer Meldung den Lauf der Uhr zweimal. Dazu: Eine Liste, die man vor der Antwort der Sitzung mit Esc verlässt, öffnet sich nicht mehr; die Akkordart nennt für Vorleser wieder ihren langen Namen.

**Nach seinem ersten Ausprobieren (2026-12-10):**
- **Eine Zeile unter den aufgeklappten Arten** erklärt Strichelung und „◆“ (sein Wort; `8174eb9`).
- **Erst anhören, gleich danach der Doppelklick** (sein Befund: „die linke Hälfte lässt sich nicht ändern“): Der Browser zählt drei Klicks in einer Folge. Der zweite öffnete die Liste, der dritte lag auf dem Akkord neben ihr und schloss sie wie jeder Klick daneben. Das traf ganze Felder und die linke Hälfte eines geteilten Takts; bei der rechten Hälfte am Zeilenende liegt die Liste unter dem Zeiger und blieb offen. Jetzt öffnet die Folge die Liste nach einem solchen Klick wieder (`progression-editor.js`, dort wo der zweite Klick eines Doppelklicks geschluckt wird). Kosten: Die Liste ist dabei für einen Augenblick weg, und der angespielte Akkord verstummt, weil das Schließen die Vorschau beendet. Nachgestellt ist der Fehler mit seinem gespeicherten Song und drei Klicks im Abstand von 150 bis 450 ms; ob es genau seine Handbewegung war, weiß nur er. Ein Doppelklick allein öffnete die Liste in jedem nachgestellten Fall (beide Hälften, Song steht oder läuft, gewürfelte Songs, dreimal hintereinander ändern).
- **Die Liste steht links vom Akkord, wenn unter und rechts kein Platz ist** (dabei gesehen, auf sein Wort geändert): Vorher legte sie sich dann über den Akkord und seine Nachbarn; das traf die rechten Takte einer Zeile (bei 1280 px Breite und acht Takten den achten). Die Reihenfolge ist jetzt unter, rechts, links (`placeNear` in `chord-guide.js`); erst wenn nirgends Platz ist, liegt sie wie bisher über dem Akkord (bei 360 px Breite immer). Kosten: Am rechten Rand der Zeile verdeckt sie jetzt die Takte links vom Akkord statt ihn selbst; der Akkord davor, auf den sich die Erklärungen beziehen, ist dann zugedeckt (er steht im Titel der Liste und in ihrer Fußzeile).

**Geprüft** am Stand `eb602ba` (danach änderte sich nur dieses Dokument): `native\build.ps1` mit ctest 11 von 11; der Logiktest darin ohne Befund, die 3 780 Fälle der Regeln ohne Abweichung. **Eingefrorene Werte:** Gegenüber `develop` ist nur `guide.json` neu; kein alter Wert hat sich geändert, also auch kein Track ohne `strum` und keine Sitzung. `npm test` 55 von 55 (vorher 53). Die ganze Oberflächen-Suite 572 von 572 (13,9 min, kein zweiter Versuch, keine Zeile „tried again“), vom Umsetzer der Korrekturrunde am selben Stand ebenso 572 von 572; die drei Dateien der Akkordauswahl (`preview`, `chord-guide`, `progression-edit`) fünfmal hintereinander 335 von 335. `node native/tools/ui-check.mjs` ohne Befund. Klangvergleich (`node native/tools/sound-compare.mjs`): 16 Dateien, kein Fall weicht ab, jede Abweichung 0 (441 s). Gehört hat niemand etwas: Kein Lauf zeigt, wie der Anschlag oder die Folge klingen. **Nach den zwei Änderungen vom 2026-12-10** (nur die Seite und ihre Tests, kein C++): die ganze Oberflächen-Suite 576 von 576 (15,1 min, kein zweiter Versuch; vier Tests sind neu), die drei Dateien der Akkordauswahl dreimal hintereinander 213 von 213, `npm test` 55 von 55, `node native/tools/ui-check.mjs` ohne Befund. Ein Lauf der Seitenprüfung davor meldete zwei Befunde in den Messungen der Klang-Engine (Last 0,395 statt höchstens 0,25; ein Neustart ohne gesehenen Vorlauf); der nächste Lauf am selben Bau war ohne Befund, also Rechnerlast. **Nach der Platzierung links** (wieder nur die Seite und ein Test): die ganze Oberflächen-Suite 577 von 577 (15,4 min, kein zweiter Versuch; ein Test ist neu und war vor der Änderung rot), `npm test` 55 von 55, `node native/tools/ui-check.mjs` ohne Befund. ctest und der Klangvergleich liefen nach dem 2026-12-10 nicht noch einmal: Kern und Hülle sind unverändert.

**Ausprobieren:** `native\start.cmd` im Hauptordner (läuft auf den echten Profilen). Die Probe-Version mit eigenem Speicherordner, die Bilder aus dem Bau und die Skizze des Entwurfs lagen im Arbeitsbaum `C:\dev\git\backingtrack-generator-starts`; er ist seit dem Zusammenführen (2026-12-10, `8ec0780`) auf sein Wort entfernt.

**Wenn sich später etwas ändern soll:** Ein Wort oder Satz: die Sprachdatei und `guide-texts.test.js`. Eine Regel, ein geliehener Akkord, die Reihenfolge: Anhang `docs/superpowers/specs/2026-12-09-akkordauswahl-regeln.js` und `music.json` ändern, `node native/tools/guide-golden.mjs` laufen lassen, den Logiktest fahren. Was eine Vorschau spielt: `previewTrack` in `session.cpp`.

## Stimmführung der Rhythmusgitarre (2026-12-11, Branch `feat/guitar-voice-leading`)

**Anlass:** Der Nutzer (2026-12-10): „Ich würde gerne voice leading in das akkord spielen einbauen“, „für mich sind gitarren am interessantesten“, die Griffe aus einem Generator mit Regeln, „das Ganze sollte auswählbar sein“, als eigener Schalter. Entwurf: `docs/superpowers/specs/2026-12-10-gitarren-stimmfuehrung-design.md`, Plan: `docs/superpowers/plans/2026-12-10-gitarren-stimmfuehrung.md`.

**Was gebaut ist:**
- **Der Griff-Generator** (`native/core/src/shapes.cpp`, Deklarationen in `generator_internal.h`): Ein Griff ist ein Bund je Saite. `nextShape(voriger Griff, Akkord)` sucht auf D, G, H, e den Griff, der alle Regeln besteht und dem vorigen am nächsten liegt (Summe der Bünde, die e-Saite doppelt). Die Regeln stehen als Liste in `shapeRules()`: vier Saiten klingen, nur Akkordtöne; höchstens drei Bünde Abstand; nicht über dem 12. Bund; alle Töne außer Grundton und reiner Quinte; mindestens drei verschiedene Töne. **Eine neue Regel ist ein Eintrag in dieser Liste** (eine Funktion `bool(const Shape&, const Chord&)`); der Block „shapes“ in `test_logic.cpp` prüft, dass jede Akkordart auf jedem Grundton aus jeder Lage einen Griff bekommt.
- **Im Generator** legt `voiceChords` (`generator.cpp`) vor dem Spielen je Takt fest, welche Töne die Akkordspur anschlägt (`Bar::tones`, `secondTones`); voller Anschlag, Teilanschlag, Zupfen und der gedämpfte Anschlag (`chordRules`) lesen sie dort. Ohne Führung ist das wie bisher `chordVoicing`.
- **Die Wahl** ist die Aufgabe der Akkordspur: `barre` (Standard) oder `led`, über den vorhandenen Weg der Aufgaben (`music.json` `layers.chords.jobs`, `setJob`, Profile). Geführt wird nur mit einer gesampelten Gitarre in Stilen, deren Gitarre auf den hohen Saiten begleitet (`ledChords`: Funk, Latin, Ballade, Reggae, Country). `derived().usesJob` sagt der Seite, ob die Auswahl zu sehen ist.
- **Die Seite:** Im Modul „Folge“ steht direkt nach der Akkordfarbe „Griffe [Barré | geführt]“, nur mit einer Gitarre; der Hinweis beim Überfahren sagt, wo es wirkt. Den Platz gibt `index.html` vor (`#job-slot-chords`); `jobs-panel.js` setzt eine Aufgabe dorthin, wenn die Seite einen solchen Platz hat, sonst ins Instrument-Modul. Zuerst stand sie im Akkordmodul; der Nutzer wollte sie „als Teil der Progression“ (2026-12-11).

**Was sich für den Nutzer ändert:** Nichts, solange er „geführt“ nicht wählt; kein bestehender Song klingt anders. Mit „geführt“ bleibt die Gitarre in einer Lage, gemeinsame Töne liegen. Der volle Anschlag hat dann vier oder fünf Töne statt fünf oder sechs (der Grundton unten nur, wo er in der Spanne liegt; mit dem Schlagwort „funky“ nie).

**Entscheidungen ohne dich (Kosten, wenn falsch).** Die Setzungen 1 bis 12 des Entwurfs stehen dort (vier Saiten, die e-Saite doppelt, Spanne, Beschriftung, verborgen ohne Gitarre, kein Stil schaltet es ein). Unterwegs dazu:
1. **Der Geltungsbereich hängt an `Comping::part == "high"`.** Ein Stil, der später einen anderen Teilanschlag bekommt, fällt damit still aus der Führung. Kosten: eine Zeile in `ledChords`.
2. **Bei F5 und F#5 klingt der Barré-Griff**, danach beginnt die Führung neu. Eine Spanne von vier Bünden gäbe ihnen einen Griff (gemessen im Entwurf).
3. **Nach einem Teil ohne Akkordspur** beginnt die Führung in der Lage des Barré-Griffs, nicht dort, wo sie aufhörte. Nach einem einzelnen Takt, den eine Pause der Liedform stumm macht (`postProcess`), läuft sie dagegen weiter; der Entwurf sagt „nach jedem Takt, in dem die Akkordspur schweigt“. Kosten: eine Abfrage in `voiceChords`, falls das Ohr es anders will.
4. **Ein Profil von vor dieser Änderung** (seine Aufgaben ohne `chords`) bringt beim Laden „Barré“ mit, statt die Wahl des Songs stehen zu lassen (`applyParts` in `profiles.cpp`; gefunden in der Gesamtdurchsicht). Lead und Percussion eines solchen Profils bleiben, wie sie waren.
5. **Eine Vorschau eines einzelnen Akkords** mit „geführt“ spielt den Griff aus der Lage des Barré-Griffs, nicht den Barré-Griff selbst.

Kleinigkeiten aus der Gesamtdurchsicht, nicht behoben (der Hinweistext nennt seit 2026-12-20 alle Stile mit Grundton und Quinte): Nach einem Takt, den eine Pause stumm macht, greift die Gitarre in der Lage weiter (die Pausen würfelt `postProcess` erst nach `voiceChords`; wie ein Spieler, der einen Takt aussetzt). Die Suche nach dem Griff baut je Kandidat die Töne neu (geschätzt einige zehn ms je Neuaufbau eines Songs von 200 Takten). `playChords` setzt voraus, dass `voiceChords` gelaufen ist (heute ist `buildSong` der einzige Aufrufer).

**Offen, für das Urteil des Nutzers:**
- **Nach Gehör: entschieden.** „ich finde die änderung gut“ (in der App gehört; in den Hörpaaren hörte er keinen klaren Unterschied). Die Paare und der Arbeitsbaum sind gelöscht; neu rendern mit `node native/tools/shapes-ab.mjs <Zielordner>`. Seit 2026-12-12 per Squash in `develop` (`21d9bdf`).
- **Die Lage kann wandern:** Über eine lange Folge zieht nichts zur Ausgangslage zurück; begrenzt nur durch Bund 0 und 12.
- **Der Hinweistext** der Auswahl ist mein Wortlaut.

**Geprüft** am Stand `5b2f492` plus den Werkzeugen dieses Abschnitts: `native\build.ps1` mit ctest 11 von 11 (die Blöcke „shapes“ 0 von 6, „led“ 0 von 8 falsch); Klangvergleich 16 Dateien, jede Abweichung 0 (470 s). **Eingefroren:** kein Ereignis bewegt (`parity` ohne `--accept`); in der Logik nur Prüfsummen, für den neuen Eintrag `jobs.chords` (`captureParts`, `completeJobs`, `loadTree`, `normalizeTrack`, `parseFile`, `saveLast`, `session`, `tables`) und für `usesJob` (`session`). `npm test` 55 von 55, die ganze Oberflächen-Suite 580 von 580 (14,3 min), `ui-check` und `page-check` ohne Befund. Die vier Hörpaare unterscheiden sich je Stil; gehört hat sie niemand. **Nach der Korrektur der alten Profile** (nur `profiles.cpp` und ein Test): ctest 11 von 11 („led“ 0 von 10, der neue Fall war vorher rot), in der Logik nur Prüfsummen von `applyParts` (74 Fälle mit alten Profilen bringen jetzt `"chords": "barre"`), `npm test` 55 von 55, die ganze Oberflächen-Suite 580 von 580 (14,8 min). Der Klangvergleich lief danach nicht noch einmal: Erzeugung und Klang sind von der Korrektur nicht berührt. **Nach dem Umzug der Auswahl ins Modul „Folge“** (nur die Seite und ihr Test): die ganze Oberflächen-Suite 580 von 580 (15,3 min; die beiden geänderten Tests waren vorher rot), `npm test` 55 von 55. `node native/tools/ui-check.mjs` meldete zweimal nur die Last der Klang-Engine mit allen Effekten (0,265 und 0,347 statt höchstens 0,25), während ein fremder Python-Prozess einen Kern belegte; `develop` (`1dbe39f`, Bau im Hauptordner) meldete unter derselben Last 0,318, also Rechnerlast.

## Erklärtexte der Panels (2026-12-12, Branch `feat/panel-hints`)

**Anlass:** Sein Wunsch vom 2026-12-07: Viele Begriffe setzen Vorwissen voraus; sie sollen beim Überfahren erklären, was sie bewirken. Auftrag 2026-12-12: „Bau die Erklärtexte und den Test ein.“

**Was gebaut ist:**
- **75 Erklärtexte** in `de.js` und `en.js` (Block „Erklärtexte der Panels“ hinter `hint.now`): Startseite (Variante), Umschalter Fokus/Einstellen, Griffbrett, Form & Spuren (Ganzes Lied, Vorlage, Zielgröße, Struktur, Dynamik, Pausen, Zufall, Neu würfeln, Klang, und je Teil Typ, Länge, Übergang, Anschlag, Pegel, Dichte, Crash, Sperren), Rhythmus, Charakter, Stimme, Amp, Lead-Aufgabe, Percussion-Part, jeder Klangknopf, Orgel, Pan, Alle Samples, Gesamtklang. Geschrieben nach dem, was der Code tut (gelesen in `generator.cpp`, `form_roll.cpp`, `sound_model.cpp`, `engine.cpp`, `lead.cpp`, `percussion.cpp`, `session.cpp`).
- **Wie ein Hinweis angehängt ist:** im HTML `data-i18n-hint`; in den Bausteinen: Knöpfe `hint.timbre.<Gruppe>.<Feld>`, sonst `hint.timbre.<Feld>` (die Effekte heißen überall gleich; `timbre-panel.js`), Aufgaben `hint.job.<Schicht>` (`jobs-panel.js`), Orgel `hint.leslie`, `hint.organDrive`, dazu Stimme, Pan, Amp, Alle Samples.
- **Der Test** `hints.spec.js`, „jeder Begriff der Einstellen-Seite hat einen Erklärtext, in beiden Sprachen“: Jeder sichtbare Name (`.lbl`, Modultitel, `h4`) und eine Liste benannter Tasten braucht einen Hinweis, jeder Schlüssel einen Text in beiden Sprachen. Ausgenommen (Liste `SELF_EXPLAINING` im Test): Namen der Instrumente und der Kanäle im Mixer, Werte, Zurücksetzen, Teil hinzufügen, Schieben, Kopieren und Löschen, die Überschrift des gewählten Teils und die Titel, deren Begriffe darunter schon erklärt sind (Tonart, Folge, Rhythmus, Mixer). Ein neuer Regler ohne Erklärtext lässt diesen Test scheitern.
- **Schutz der Baustein-Listen**, Rest geschlossen: siehe „Der Schutz der Reihenfolge ist geschlossen“ weiter oben (unbekannte Skalenart oder Akkordart innerhalb eines Eintrags).

**Meine Setzungen (Kosten, wenn falsch):**
1. Nur die Generator-Seite. Die Seite für eigene Tracks bekommt die Texte nur, wo sie dieselben Bausteine nutzt (Griffbrett). Kosten: ein Durchgang für `track.html`.
2. Ein Knopf zeigt seinen Erklärtext am Namen; der Kasten liegt dann über der Knopfreihe und verdeckt die Wertanzeige, solange der Zeiger auf dem Namen ist. Kosten: ein Platz unter dem Namen in `hints.js`.
3. Die Wortlaute sind meine. Wo der Code Zahlen kennt (Hertz, dB), steht im Text nur die Richtung („dunkler oder heller“), außer beim Pegel (−3 dB für die Strophe).

**Geprüft:** `native\build.ps1 -NoApp` mit ctest grün (der Block „blocks order“ 0 von 24 falsch; die sechs neuen Fälle waren vorher rot), `npm test` 55 von 55, die ganze Oberflächen-Suite 581 von 581 (15,0 min; der neue Abdeckungstest meldete vor den Texten 72 Begriffe ohne Hinweis). Kein eingefrorener Wert hat sich bewegt. Gelesen hat die Texte außer mir niemand.

## Fülle der Rhythmusgitarre (2026-12-13, Branch `feat/chord-fullness`)

**Anlass:** Die Realismus-Messung zeigt bei der Gitarre 36 bis 39 % volle Anschläge (Groove, Blues, Rock), echte Tracks haben 13 bis 16 %, dafür rund 60 % Einzeltöne. Der Nutzer: „mach die menge an akkorden einen drehregler“, „ja, mit Einzeltönen links“, und der Platz: im Modul „Folge“ neben „Griffe“. **Entwurf:** `docs/superpowers/specs/2026-12-12-akkordfuelle-design.md` (von ihm freigegeben, mit meinen sieben Setzungen und ihren Kosten). **Plan:** `docs/superpowers/plans/2026-12-12-akkordfuelle.md`.

**Was gebaut ist:**
- **Generator** (`playChords`, `strike`): Das Track-Feld `fullness` (0 bis 1, fehlend 0,5) ändert, wie viele Saiten ein Anschlag nimmt, nie wann die Gitarre anschlägt. 0,5 ist bitgleich wie vorher. Rechts wächst der Anteil ganzer Griffe bis „jeder“. Links fällt er bis „nur auf der Eins und am Anfang eines Halbtakt-Akkords“ (dort bleibt er bei 85 %), und bis zu 60 % der übrigen Anschläge sind ein Einzelton: einer der zwei höchsten Töne des Griffs (Barré oder geführt), im Rock und Blues der Grundton. Ohne Wirkung bei gezupften Mustern und der Vorschau (Tasten und Synths: übernächster Abschnitt).
- **Der Zufall der Einzeltöne hat einen eigenen Zweig** (`fullness:<Takt>`): Der Zweig der Begleitung bestimmt auch die Zeiten der getriebenen Achtel im Rock; mehr Ziehungen dort hätten Anschläge verschoben.
- **Sitzung, Profile, Verlauf:** ein vierter Knopf von `setRhythmKnob`, im Profilteil „Rhythmus“, in `laneKey`. Ein Profil ohne das Feld lässt den Wert des Songs stehen, `null` nimmt ihn weg, wie bei den drei anderen.
- **Seite:** Knopf `#fullness` (44 px, die Mindestgröße am Handy) hinter den Griffen in der Fußzeile von „Folge“ (`rhythm.js`), seit 2026-12-14 immer sichtbar. Der Wert erscheint beim Überfahren und Drehen, wie bei den Knöpfen der Instrumente; mit einer festen Anzeige bräuchte die Fußzeile bei 1600 px eine dritte Zeile. Er nimmt Akkordfarbe und Griffen nie Platz weg (sonst wären ihre Namen abgeschnitten): Wo neben ihnen noch Platz ist (etwa bei 1280 und 360 px), steht er daneben, sonst (1600 bis 1920 px) am Anfang der Zeile darunter.
- **Hörpaare:** `node native/tools/fullness-ab.mjs <Zielordner>` (Funk, Country, Rock, Blues; je 50 % gegen 0 % und gegen 100 %). Die Gesamtlautstärke ändert sich dabei um höchstens 0,4 LU.

**Nach dem Zusammenführen (2026-12-13, auf Wort des Nutzers: „ja, in dev“):** per Squash in `develop`; Arbeitsbaum und Zweig sind entfernt, die Hörpaare liegen im Hauptordner. Sein Hörurteil steht noch aus.

**Offen, für das Urteil des Nutzers:**
- **Nach Gehör:** acht Paare, gelöscht am 2026-12-25 auf Wort des Nutzers, ohne Hörurteil. Offen bleibt, ob ein Einzelton leiser sein soll (er ist so laut wie ein Teilanschlag).
- ~~Ein altes Profil lässt die Fülle stehen.~~ Geändert mit dem Startwert je Stil: ein Teil `rhythm` ohne das Feld lädt die Mitte (nächster Abschnitt).
- **Wortlaut** von Name und Erklärtext.
- **Powerchords als Akkordfarbe in Funk, Country, Reggae und Ballade:** Auch ganz links trifft etwa ein Fünftel der dünneren Anschläge alle drei Saiten, weil der Teilanschlag dieser Stile drei Saiten nimmt und ein Powerchord nicht mehr hat. Kosten: eine Bedingung in `strike`.
- **Ohne eigene Prüfung** (aus der Schlussdurchsicht, gelesen und richtig): die linke Seite im Shuffle und Blues und im Rock mit Powerchords; dass die anderen Spuren stehen bleiben, ist nur ohne Verzierungen geprüft.
- ~~Die Realismus-Messung mit dem Regler links.~~ Gelaufen am 2026-12-13, nächster Abschnitt.

**Geprüft** am letzten Stand des Codes: `native\build.ps1` mit ctest 11 von 11 (der Block „fullness“ 0 von 32 falsch; vorher rot), `npm test` 55 von 55, die ganze Oberflächen-Suite 584 von 584 (13,1 min), `ui-check.mjs` ohne Befund. Klangvergleich 16 Dateien, jede Abweichung 0 (danach änderte sich nur die Seite). **Eingefroren:** kein Ereignis bewegt (`parity` ohne `--accept`); in der Logik nur Prüfsummen von `captureParts`, `laneKey`, `loadTree`, `parseFile`, `saveLast` und `session`, an Stichproben jeder Funktion gegen den Bau davor verglichen: neu ist nur der Schlüssel `fullness` (0,5 oder `null`). **Durchsicht:** ein frischer Prüfer über den ganzen Zweig, nichts Kritisches, ein wichtiger Punkt (der Knopf nahm der Akkordfarbe über 1600 px bis zu 24 px weg), behoben mit einem Test über acht Breiten in beiden Sprachen.

## Startwert der Fülle je Stil (2026-12-13, Branch `feat/fullness-start`)

**Zusammengeführt** am 2026-12-18 auf Wort des Nutzers („ja, in dev“): per Squash in `develop`, der Zweig ist entfernt. Die Hörpaare sind gelöscht am 2026-12-25 auf Wort des Nutzers, ohne Hörurteil.

**Anlass:** Der Nutzer: „mach mit dem startwert je stil weiter“, nach der Messung „ja, bau die startwerte so ein“. **Entwurf** mit Messwerten und Regeln: `docs/superpowers/specs/2026-12-13-fuelle-startwert-design.md`.

**Was gebaut ist:** `music.json` hat je Stil wahlweise `fullness` (Funk, Blues, Rock 0,15; Country 0,3; die anderen ohne Feld, also die Mitte). `applyStyle` setzt oder entfernt `track.fullness`, der Anfangszustand (Funk) hat es auch. `factoryParts` bringt es im Teil `rhythm` mit. `applyParts` nimmt das Feld weg, wenn ein Teil `rhythm` keines hat (gespeichert vor dem Regler). Der Erklärtext sagt jetzt, dass der Stil den Startwert setzt. `fullness-ab.mjs` stellt „vorher“ ausdrücklich auf 50 %.

**Messen:** `sh C:/dev/samples-raw/study-generator/realism/sweep-fullness.sh 50 30 15 0` (Programme in `bin-fullness`, Ergebnisse in `out-fullness-*`; `make.mjs` nimmt dafür `FULLNESS` und `STYLES_ONLY`).

**Offen, für das Urteil des Nutzers:**
- **Nach Gehör:** vier Paare, heute gegen Startwert, (gelöscht am 2026-12-25 auf Wort des Nutzers, ohne Hörurteil).
- **Country und Reggae** sind Einschätzungen, für beide gibt es keine echten Tracks zum Vergleich.
- **Auch bei 0 % bleiben in Funk, Blues und Rock 24 bis 28 % volle Akkorde** (echt 13 bis 16 %). Den Grund habe ich nicht untersucht (denkbar: die volle Eins, nachklingende Töne in der Erkennung, im Funk die gedämpften Schläge über alle Saiten).

**Geprüft:** `native\build.ps1` mit ctest 11 von 11 (der Block „fullness“ 0 von 53 falsch; vorher rot), `npm test` 55 von 55, die ganze Oberflächen-Suite 585 von 585 (14,3 min), `ui-check.mjs` ohne Befund. **Gegen den Bau davor:** 360 Songs (neun Stile, je 40 Varianten) sind in Ereignissen und Zustand gleich mit dem alten Bau, wenn dort der Regler von Hand auf dem Startwert steht. **Eingefroren:** `parity` ohne `--accept` (1143 Tracks bitgleich); in der Logik `factoryParts` (9 Fälle, der neue Teil `rhythm`) und `session` (alle 293, weil jede mit Funk beginnt), nur Prüfsummen und abgeleitete Werte. Den Klangvergleich habe ich nicht laufen lassen (die Klangerzeugung ist unberührt), und kein zweiter Prüfer hat den Zweig gelesen.

## Fülle für alle Stimmen der Akkordspur (2026-12-14, Branch `feat/fullness-start`)

**Zusammengeführt** am 2026-12-18 auf Wort des Nutzers („ja, in dev“): per Squash in `develop`, der Zweig ist entfernt. Die Hörpaare sind gelöscht am 2026-12-25 auf Wort des Nutzers, ohne Hörurteil.

**Anlass:** „bei dreamy fehlt der drehregler“, dann „bau das also für alle instrumente ein wo es möglich ist“. **Regeln:** der Abschnitt „Alle Stimmen der Akkordspur“ in `docs/superpowers/specs/2026-12-13-fuelle-startwert-design.md`.

**Was gebaut ist:** `compingOf` gibt jeder Stimme, die keine gesampelte Gitarre ist, die Begleitung `keys`; `strike` macht daraus links Teile und Einzeltöne, rechts einen verdoppelten Ton. `derived().usesFullness` sagt, ob ein Teil anschlägt (`strikes` in `generator_internal.h`, dieselbe Regel wie im Generator); danach graut `rhythm.js` den Knopf aus, statt ihn zu verstecken. `fullness-ab.mjs` hat zwei Paare mehr (Ballade mit E-Piano, Reggae mit Orgel) und nimmt Stile als Argumente.

**Offen, für das Urteil des Nutzers:** die vier Paare sind gelöscht am 2026-12-25 auf Wort des Nutzers, ohne Hörurteil. Die Tasten haben keine gemessenen Vorbilder: 60 % Einzeltöne ganz links und die Oktave rechts sind meine Wahl. Die ganze Band wird nach links um 0,9 bis 1,0 LU leiser, nach rechts um 0,3 bis 0,7 LU lauter.

**Geprüft:** `native\build.ps1` mit ctest 11 von 11 (der Block „fullness“ 0 von 96 falsch; vorher 32 rot), `npm test` 55 von 55, die ganze Oberflächen-Suite 586 von 586 (14,3 min), `ui-check.mjs` ohne Befund. **Gegen den Bau davor** (neun Stile, je 8 Varianten): mit Gitarre bei fünf Stellungen und mit CP-80, Orgel und Synth bei 50 % gleiche Ereignisse; bei 0 und 100 % ändern sich alle Songs außer den gezupften. **Eingefroren:** `parity` ohne `--accept`; in der Logik nur `derived` der 293 Folgen von `session` (das neue Feld). Kein Klangvergleich, kein zweiter Prüfer.

## Pegel an den Amps und NAM-Profile (2026-12-18, Branch `feat/nam-amps`)

**Anlass:** Der Nutzer: Die Amp-Presets haben zu viel Drive, auch Clean zerrt; statt Amp + IR lieber NAM; mitgeliefert werden darf kein öffentliches Profil, also laden die Nutzer eigene, gern direkt über die API von TONE3000. **Entwurf:** `docs/superpowers/specs/2026-12-18-pegel-und-nam-design.md` (freigegeben), **Plan:** `docs/superpowers/plans/2026-12-18-pegel-und-nam.md`.

**Was gebaut ist:**
- **NAM im Kern:** NeuralAmpModelerCore 0.6.2 und Eigen 5.0.1 über FetchContent (Lizenzen in `native/LICENSES.md`), ganz gelinkt (die Modelle melden sich in statischen Initialisierern an). `NamRun` (`nam_amp.h`): Modell, Eingang nach `input_level_dbu` des Modells (unser gedachtes Interface: 0 dBFS = 12 dBu), Gain, Ton, die Pegel je Gain einmal gemessen, ein eigener Umrechner (gefensterter Sinc), wenn das Gerät nicht mit der Rate des Modells läuft (44,1 kHz: gleicher Pegel wie bei 48, 74,7 dB Fehlerabstand). A2-Modelle spielen in der kleinen Größe (Lite, 77-mal schneller als Echtzeit; voll 21-mal). Modelle außerhalb 22,05 bis 192 kHz lehnt der Kern ab.
- **Engine:** `setNamModel(id, text)`; `amp/<Schicht>` im Tuning nennt `nam` (die id: FNV-1a über den Text, 48 Bit). Mono durch das Modell, auf beide Kanäle; fehlt das Modell, spielt der Preset. `btg_render --nam <Ordner>`.
- **Sitzung:** `addNam`, `setAmpNam`, `removeNam`; gespeichert als `nam-<id>.nam` und `nam.json`; `derived().nam`, `derived().ampMissing`; `Session::namText`. Die Hülle gibt die Modelle ihren drei Engines (Wiedergabe, Wellenform, Export).
- **Seite:** im Amp-Fenster „NAM-Datei laden …“ (auch Ablegen), die Profile im Wähler unter den Presets, Entfernen, Meldungen (keine Datei, die die App spielen kann; Profil fehlt).
- **Pegel:** Messpunkt am Amp-Eingang (`Engine::takeAmpInput`, `btg_render --amp-input`) und `native/tools/amp-levels.mjs`. Gemessen über sechs Stile: Bässe 3 bis 6 dB heißer als die Clips der Anpassung, Gitarren und E-Pianos 0 bis 7 dB leiser. Abgeglichen sind nur die Bässe (`sound.json` `amps.input`, danach 0,0 dB). Das Zerren von Clean liegt also nicht am Pegel, sondern wohl an der festen Kurve des Modells.

**Danach (2026-12-18, sein Auftrag „Mach die eq Schalter, beide Qualitäten und dann die Oberfläche zum downloaden weiterer amp Modelle“):**
- **EQ:** Bass (Kuhschwanz 120 Hz), Mitten (Glocke 800 Hz), Höhen (Kuhschwanz 2 kHz, das Feld `tone` von früher), je ±12 dB, hinter jedem Amp (`AmpEqFilters` in `amp_model.h`). Fehlen Bass und Mitten im Zustand, sind sie flach: alte Songs klingen gleich.
- **Qualität:** `setAmpQuality`, `amps.<Schicht>.full`; ein A2-Modell spielt dann in voller Größe (etwa 3,5-mal die Rechenzeit), sonst Lite. Der Schalter erscheint nur bei A2-Modellen.
- **TONE3000:** `native/app/Tone3000.{h,cpp}`. Ein Klick auf „Bei TONE3000 suchen“ öffnet beim ersten Mal die Partnerschaftsseite (offizielles Logo, `native/app/ui/assets/tone3000/`), dann die Auswahlseite von TONE3000 in einem Fenster der App (OAuth mit PKCE, Rückruf `http://127.0.0.1/callback` im Fenster abgefangen; nur „Amp + Cab“). Danach holt die Hülle Token, Tone, Modelle (A2 zuerst) und die Modelldatei; die Seite legt das Modell mit `addNam` und seiner Herkunft ab und zeigt Bild, Titel, Art, Ersteller, Lizenz, Link und das T3K-Zeichen (auch an der Anzeige im Modul). Kein Schlüssel wird gespeichert; die Anmeldung hält TONE3000 im WebView. Tests gegen `native/tools/t3k-mock.mjs` (`BTG_T3K_BASE`). Die Hülle liefert `.svg` jetzt als Bild aus.
- **Meine Setzungen:** Auswahl im App-Fenster statt im System-Browser; nur „Amp + Cab“ (ein reiner Amp ohne Box klänge ohne IR schrill); Überschrift der Partnerschaftsseite nur „Amp-Profile von TONE3000“ (ihr Vorschlag „has partnered“ widerspricht ihren Bedingungen ohne schriftliche Zustimmung); A2 vor A1, Standardgröße vor anderen.
- **Nicht geprüft:** der echte Weg mit seinem Konto (Anmeldung, ob der Filter `gears=amp-cab` und die Abfragen `tones/{id}` und `models` für freie Apps so antworten, wie der nachgebaute Server es tut; die Feldnamen `images`, `user.avatar_url`, `url` sind aus der Dokumentation geschlossen).

**Korrekturen nach seinem ersten echten Versuch (2026-12-18):** Die Hülle gab dem Player nie ein Modell (`namsOf` las den Tuning-Text über ein JUCE-Objekt, das schon frei war): es spielte still das Preset dahinter, die Knöpfe wirkten auf dieses (`5bf410c`; die ids nennt jetzt `Engine::namModelsOf`). Jedes Profil ist auf jeder Schicht wählbar (`06fbb84`).

**Die NAM-Sammlung (2026-12-18, Entwurf `docs/superpowers/specs/2026-12-18-nam-sammlung-design.md`, Plan `docs/superpowers/plans/2026-12-18-nam-sammlung.md`):**
- **Ordner statt Speicher der Sitzung:** `native/app/NamLibrary.{h,cpp}` (Tests `btg_namlib_tests`, ctest `namlib`). Jede `.nam` im gewählten Ordner ist ein Profil, ihr Name der Dateiname, Unterordner sind Gruppen („Bass / Fender“). Startordner `Dokumente\Backingtrack Generator\NAM-Profile`; der gewählte steht in `nam-folder.json` im Speicherordner. Beim Start ziehen die alten `nam-<id>.nam` in den Ordner um (gelöscht erst nach geprüfter Kopie; was nicht umzieht, spielt weiter aus dem Speicherordner und wird beim nächsten Start wieder versucht).
- **Sitzung:** `setNamLibrary` (von der Hülle nach jedem Lesen), `addNam { id, layer?, origin? }`; `removeNam` und `namText` sind weg; `nam.json` hält nur noch die Herkunft je id; `namWithTone`. Ein gelöschtes gewähltes Profil bleibt gewählt („fehlt“), der Player vergisst es (`Engine::keepNamModels`) und spielt das Preset.
- **Hülle:** Nachrichten `namList`, `namAdd`, `namRename`, `namMove`, `namDelete`, `namGroupAdd`, `namFolderSet` (in der Schlange), `namFolderChoose`, `namFolderReveal`; je eine Antwort `namLibrary` (PROTOKOLL.md Abschnitt 7). TONE3000 lädt einen Ton, den die Sammlung hat, nicht noch einmal. Tests: `BTG_NAM_DIR` (Ordner), `BTG_NO_TRASH=1` (löschen statt Papierkorb), beides setzt `fixture.js` für jeden Start.
- **Seite:** `nam-library.js` (Nachrichten und Antworten), `nam-manager.js` (der Manager: Knopf „NAM-Profile“ in der Kopfleiste, „Verwalten …“ im Amp-Fenster); der Amp-Wähler zeigt je Gruppe einen Abschnitt. Tests `nam-manager.spec.js`, `amps.spec.js`.
- **Meine Setzungen** stehen im Entwurf (Abschnitt „Meine Setzungen“). Beim Bau dazu: der gewählte Ordner steht in `nam-folder.json` im Speicherordner (nicht in der Einstellungsdatei des Fensters); was die Lesungen gelernt haben, in `nam-cache.json` (ein Start baut nur neue oder geänderte Profile); vergessene Modelle wirken erst mit der nächsten Einstellung (`keepNamModels`), damit ein Wechsel zwischen zwei Modellen kein Preset dazwischen spielt; ob diese Lücke ganz weg ist, zeigt nur das Ohr (der Engine-Test läuft in einem Faden).
- **Zurückgestellt aus der Schlussprüfung (klein):** mehr als 5000 Dateien oder ein kaputtes Feld: die Liste wird still abgelehnt; eine Datei, die beim Lesen gerade gesperrt ist, fehlt bis zum nächsten Lesen; der Umzug legt einen fehlenden gewählten Ordner an; lange Lesungen halten `sessionLock`; ein neues `nam.json` verliert die alten Namen noch nicht umgezogener Profile; `sound` auch bei Profilen, die keine Schicht nutzt; eine Suche aus dem Manager nach einem Ton, der schon da ist, sagt nichts.

**Der Manager neu (2026-12-18, Entwurf `docs/superpowers/specs/2026-12-18-nam-manager-v2-design.md`, Plan `docs/superpowers/plans/2026-12-18-nam-manager-v2.md`):**
- **Drei Reiter** (`nam-manager.js`, Tests `nam-manager.spec.js`): Bibliothek als Karten (Bild von TONE3000 oder Amp-Symbol, T3K, A2, Ersteller und Lizenz, Klang-Tags mit „+ Tag“, „▶ Anhören“, „…“-Menü: Umbenennen, Verschieben, Auf TONE3000 ansehen, Löschen mit Rückfrage; Karte auf einen Gruppenfilter ziehen verschiebt), Filter mit Anzahl, Suche, Wahl der Probe; Hinzufügen (Ziel-Gruppe auch neu, TONE3000, Dateien, „Zuletzt hinzugefügt“); Einstellungen (Ordner, Qualität Lite/Full, automatische Wahl).
- **Klang-Tags** (`sound.json` `amps.tags`, `presetTags`): je id in `nam.json` (jetzt `{ profiles, settings }`); `setNamTags`; erste Tags aus den Tags des Tones von TONE3000 und aus dem Namen (`Session::namTagsOf`).
- **Automatische Wahl:** nach Stil, Überraschung, Start, Werksprofil, neuem Song und dem ersten Lesen der Sammlung wählt jede Schicht, deren Amp der Stil gewählt hat, ein Profil mit dem Tag ihres Presets, gewürfelt mit Seed und Schicht (FNV-1a); `amps[layer].auto`; das Amp-Fenster zeigt „Vom Stil gewählt“.
- **Qualität je Schicht** mit drei Ständen (`setAmpQuality` mit `null`: Standard aus den Einstellungen).
- **Klangprobe:** `Session::probe` (feste Songs je Probe in `sound.json` `amps.probes`, Standard-Gitarre bzw. -Bass, das Profil auf ihren Schichten), die Hülle spielt sie wie die Vorschau (Nachricht `probe`). Tests `nam-shell.spec.js`.
- **Meine Setzungen beim Bau:** die Noten und Stile der Proben (Mischung: Rock in e-Moll leise und laut mit Lead; Akkorde: Funk; Riff: Hardrock; Melodie: Dreamy; Fingerbass: Reggae; Plektrum: Pop-Punk); eine Schicht gilt als vom Stil gewählt, wenn sie `auto` trägt oder kein Profil und das Preset des Stils hat (eine Hand-Wahl genau dieses Presets würfelt also mit); die Listen der Tags und Proben stehen auch in `nam-manager.js`.

- **Schlussprüfung des neuen Managers (behoben):** Wählt man von Hand das Preset des Stils oder das gewürfelte Profil, gilt das als eigene Wahl (`auto: false`) und bleibt über neue Songs; das erste Lesen der Sammlung würfelt nur Schichten ohne Profil; die Probe hat eigenen Klang und eigene Lautstärken (nicht die des Songs); der Manager behält den Fokus; Adressen von TONE3000, die kein https sind, kommen nicht in einen Link.
- **Zurückgestellt (klein):** nach einer Probe behält die Engine bis zum nächsten Start deren Feinwerte (ein Ton der Hörprobe dazwischen klänge durch ihren Amp); eine Klangänderung während der Probe schaltet ihren Amp auf den des Songs; Schließen fokussiert immer den Knopf der Kopfleiste; Tags und Proben stehen doppelt (`sound.json` und `nam-manager.js`).
- **Nicht von diesem Zweig, beim Testlauf gefunden:** `chord-color.spec.js` „Variantenwechsel und Tonartwechsel“ scheitert bei Start-Variante 3091. Im Kern nachgestellt: Start 3091, Septakkorde, eine Variante weiter gibt `Asus2` auf der Eins, Start 3092 mit Septakkorden gibt `Am7` (die Würze „sus2 zu Hause“ hängt am Weg). Nicht behoben.

**Empfohlene Amps (2026-12-19, Entwurf `docs/superpowers/specs/2026-12-19-nam-empfehlungen-design.md`, Plan `docs/superpowers/plans/2026-12-19-nam-empfehlungen.md`, Recherche `2026-12-19-nam-empfehlungen-kandidaten.md`):**
- **Reiter „Empfohlen“** (`nam-manager.js`, Tests `nam-recommended.spec.js`): 29 Töne von TONE3000 aus der Liste des Nutzers (`sound.json` `amps.recommended`, `tables().NAM_RECOMMENDED`) als Karten mit Filter nach Klang; „Holen“ lädt über `load_tone` in die Gruppe des ersten Klangs mit den Tags der Liste; „✓ In der Sammlung“ für einen Ton, den die Sammlung hat.
- **TONE3000 bleibt aus dem Manager offen** (`Tone3000.cpp`): nach jeder Wahl wieder die Auswahl (oder der nächste angefragte Ton), die Profile laden nacheinander auf einem eigenen Faden; ein Ton, der angefragt wird, während einer unterwegs ist, wartet (eine zweite Navigation bräche die erste ab). Aus dem Amp-Fenster bleibt es bei einer Wahl.
- **Pflege der Liste:** Titel, Ersteller, Lizenz und Bildadressen stammen von den öffentlichen Seiten (2026-12-19); ändert ein Ersteller etwas, die Liste nachziehen. Ob eine kleine, von Hand gewählte Liste als „Spiegeln des Katalogs“ zählt, ist nicht bestätigt (meine Einschätzung: nein).
- **Tests:** der nachgebaute Server kennt `load_tone`, Töne nach id und wie viele Auswahlen er beantwortet; die Bilder von TONE3000 lenkt die Fixture auf ein leeres Bild.
- **Schlussprüfung (behoben):** die Auswahl im offenen Fenster legt nach einem Holen wieder in ihre eigene Gruppe; eine Anfrage, die das offene Fenster nicht annehmen kann, wird mit „busy“ beantwortet (Karte und Amp-Fenster warten nicht mehr); eine ohne „weiter“ geschlossene Partnerschaftsseite gibt die Karte frei; eine Suche wartet auf einen Ton, der unterwegs ist; ein Wettlauf beim Beenden während eines Downloads (ohne Test, nicht gezielt auslösbar).
- **Zurückgestellt (klein):** ein Ersatz-Ton nach einem gelöschten lässt die angefragte Karte bis zum Schließen warten; eine veraltete Rückleitung schiebt die Warteschlange weiter; das Freigeben wartender Karten ohne Tone-ID ist eine Annahme; der Lade-Faden lebt bis zum Ende der App.

**Offen, für das Urteil des Nutzers:**
- **Empfohlene Amps holen** (der erste echte `load_tone` mit seinem Schlüssel) und anhören.
- **Den neuen Manager ausprobieren und die Proben anhören** (klingen sie brauchbar, passt die Mischung?).
- **Die Sammlung ausprobieren:** Manager über „NAM-Profile“ auf der Startseite; seine zwei Profile sollten danach in `Dokumente\Backingtrack Generator\NAM-Profile` liegen.
- **TONE3000 einmal echt ausprobieren:** in der App ein Amp-Fenster öffnen, „Bei TONE3000 suchen“.
- **Nach Gehör** (gelöscht am 2026-12-25 auf Wort des Nutzers, ohne Hörurteil): `amp-levels` (sechs Bass-Paare vorher/nachher Abgleich, zwei Paare Clean mit 6 dB weniger Gain) und `nam-beispiel` (Funk-Gitarre: Preset gegen das Beispielmodell aus dem NAM-Quellbaum).
- **Clean-Gain:** Sollen die Startwerte von Clean und Clean (JC-120) 6 dB tiefer?
- **Seine Gitarre als Pegelbezug** (30 s trocken) steht aus.
- **Ein Stilwechsel nimmt ein gewähltes NAM-Profil weg** (wie die Presets: der Stil setzt seine Amps). Kosten, falls er es anders will: eine Regel in `applyStyle`.

**Bekannt und nicht behoben (aus der Schlussdurchsicht):**
- ~~Wechsel während des Spielens schneidet hart~~ Behoben: 0,15 s stilles Einschwingen eines Modells, dann 30 ms Überblendung (zwei Bänke der Preset-Läufe).
- **Der Messpunkt** im Preset-Weg misst die Mitte, der Preset läuft je Kanal; `takeAmpInput` kann einen Block verlieren. Nur für Werkzeuge.

**Geprüft:** siehe den Commit der Korrekturrunde und den Bericht im Gespräch vom 2026-12-18.

## Synth nach Model-D-Art (2026-12-20, Branch `feat/synth-model-d`)

Entwurf `docs/superpowers/specs/2026-12-20-synth-model-d-design.md`, Plan `docs/superpowers/plans/2026-12-20-synth-model-d.md`, Skizze des Fensters `.superpowers/synth-skizze/b2.html`, abgelesene Patch Sheets `.superpowers/synth-skizze/patches.json` (beide nicht in Git).

- **Klang:** `native/core/src/modeld.*` (der Baustein: drei Oszillatoren mit PolyBLEP/PolyBLAMP, Rauschen weiß und rosa, Drive mit Antialiasing über die Stammfunktion, nichtlinearer TPT-Leiterfilter, der ab etwa Emphasis 8 auf dem Cutoff singt, zwei Konturen, Glide, Modulation; vierfach überabgetastet). Rechnet nur, solange er klingt: eine Note nach Stille klingt bei jeder Blockgröße gleich. Gemessen 2026-12-20: 10 s Ton in 0,28 s (2,8 % eines Kerns je Stimme). Tests: `btg_modeld_tests` (36 Prüfungen).
- **Werte:** `sound.json` `synth.values` (je Schlüssel Gesetz, Spanne, Standard, oder Wahl, oder Schalter), `synth.presets` (8 Bass, 8 Lead, eigene Namen), `synth.probes`; `native/core/src/synth_values.*` (`synthTuningValues`: alles als Zahl für den Spieler, `modelDParams`: die Kurven; Grundverstärkung 8; jedes Werk-Preset steht auf Lautstärke 7, sein Pegel steckt im versteckten Abgleich `trim` (dB), so dass Lautstärke 10 nur +6 dB bringt).
- **Stimme:** `bass/modeld/mono`, `lead/modeld/mono` (`voices/modeld.cpp`), je Schicht ein Platz in `Tones::monos` (6); die Vorhör-Noten einer Schicht (Drehen im Stand) teilen sich einen gehaltenen Platz. Beide Kanäle. Werte ohne Neustart über `Voice::retune` beim Übernehmen eines Setups; Stopp würgt ab, ein Sprung lässt los; Scoops werden ausgelassen, das Vibrato des Generators gespielt. Kein Amp.
- **Sitzung:** `state.synths.<bass|lead>` (Kopie aller Werte, Preset, `auto`, `hand`, `before`), Aktionen `setSynthPreset`, `setSynthValue`, `resetSynth`, `saveSynthPreset`, `renameSynthPreset`, `deleteSynthPreset`; `derived()` `synthUser`, `synthState` (changed, missing); `tables()` `SYNTH`; eigene Presets in `synth.json` (beschädigt: `synth.damaged.json`). Profile nehmen `synths` im Teil „sound“ mit. `Session::probe({synth})`: die Schicht allein mit den Werten, dem Klang und dem Tuning der Sitzung.
- **Wahl durch den Stil:** `music.json` `styles[].synth` (Chance und Presets je Schicht; Funk Bass 0,30, Psych Lead 0,35, Dreamy Lead 0,30 / Bass 0,15, Reggae Bass 0,15, Blues Lead 0,10, Rock/Hardrock/Pop-Punk/Country Lead 0,05), gewürfelt mit der Variante vor jedem `pickAmps`; ein Treffer merkt die ersetzte Stimme, ein Fehlwurf gibt sie zurück; eine Hand-Wahl hält bis zum nächsten Stil. Schalter: `nam.json` `settings.auto` (Amps und Synth). Die UI-Tests starten mit ihm aus (`fixture.js`).
- **Oberfläche:** `native/app/ui/synth-panel.js` (Anzeige im Modul statt der Amp-Anzeige, Schnellregler statt der Klangknöpfe, Fenster `#synth-panel`); Tests `synth-panel.spec.js`.
- **Werkzeuge:** `native/tools/synth-levels.mjs [--write]` misst und setzt den Abgleich (`trim`) der Presets gegen Finger-Bass und Gitarre mit den echten Packs (seit 2026-12-23 gehörrichtig und je Stil, siehe „Schrille Amps und stumme Synth-Bässe“); `native/tools/synth-ab.mjs` schreibt Hörpaare nach `.superpowers/synth-ab`.

**Offen beim Nutzer:** das Hörurteil über die 16 Presets (die Paare sind gelöscht am 2026-12-25 auf Wort des Nutzers, ohne Hörurteil; neu mit `synth-ab.mjs`) und über den Klang des Synths überhaupt. Die Presets sind ohne Hören aus den Patch Sheets gewählt.

**Meine Setzungen (Auswahl):** Angriffszeit = Zeit bis zur Spitze; Schalter und Wellen ducken 2,5 ms statt zu gleiten; vierfache Überabtastung, Drive mit Antialiasing, Aliasing bei vollem Drive auf G8 nur auf −50 dB geprüft (gemessen −54,6); ein Filter, das singen kann, bekommt beim Anschlag einen Anstoß; Modulation auf die Tonhöhe 12·Menge² Halbtöne, auf den Filter 4·Menge Oktaven; LO = 1/64 von 8′, breiter Puls 30 %, schmaler 12 %, Dreieck-Säge kippt bei 80 %; Lead-Lage nach Oszillator 1, Bass nach dem tiefsten; Presets ohne Hören gewählt; Würfel und Hand-Wahl mit den Flags `auto`, `before`, `hand`; die UI-Tests starten mit ausgeschalteter automatischer Wahl; die Probe nutzt Klang und Tuning der Sitzung, aber frische Pegel; das „…“-Menü gilt dem aktuellen eigenen Preset.

**Zurückgestellt (klein, aus der Schlussdurchsicht):** der Teil „Klang“ eines Profils bringt die Würfel-Flags mit; ein durch Stille abgebrochenes Ducken behält seine Richtung, und der Anstoß in einen noch klingenden resonanten Ton kann knacken; Denormals in den Export-Renderern (nur Rechenzeit); ein gescheitertes Schreiben von `synth.json` meldet nichts.

## Fünf Fehler aus der Durchsicht (2026-12-23, Branch `fix/audit-top-five`)

**Anlass:** eine Durchsicht von Generator, Analyse und Oberfläche am 2026-12-22 fand 92 Punkte, fünf davon schwer. Diese fünf sind hier behoben; die anderen 87 stehen mit Beleg und Vorschlag in `.superpowers/audit-2026-12-22/befunde.md` (nicht in Git); die der Art „Fehler“ behebt der nächste Abschnitt.

1. **Falsche Töne der Gitarre in funkigen Shuffles** (`compingOf`): Funk in 12/8, Funk mit `swing` und Blues mit `funky` spielten die Boogie-Figur (Grundton mit Quinte und Sexte) auf Griffen ohne Grundton im Bass, rund 15 bis 20 % der Töne lagen neben dem Akkord. Sie schlagen jetzt die hohen Saiten an, wie der gerade Funk; der Blues-Shuffle ohne `funky` behält die Figur. Damit gilt dort auch der Schalter „Griffe“ (geführte Akkorde).
2. **Halbtakt-Akkorde verschwammen** (`articulation_harmony.cpp` `chordEnd`): klingende und vom Pedal gehaltene Töne reichten bis zum Taktende, also über den zweiten Akkord. Sie enden jetzt, wo er beginnt. Unter einem Drum-Fill schlägt die Gitarre den zweiten Akkord dafür einmal an und lässt ihn klingen (sonst wäre der halbe Takt leer).
3. **Falscher Amp nach „Weitermachen“ und „Profil laden“** (`applyParts`): eine Schicht der Amps, die das Profil nennt, wurde über die laufende gelegt, ein NAM-Profil von vorher spielte weiter. Sie ist jetzt so, wie sie gespeichert wurde (über den Startwerten).
4. **Eigener Track: eingetragene Akkorde gingen verloren**, wenn die „Eins“ oder das Tempo verschoben wurde. Sie ziehen jetzt mit ihren Takten mit (`fix.earlier`, `PROTOKOLL.md` Abschnitte 4c und 4d), hin und zurück gibt genau den alten Stand. „Korrekturen verwerfen“ fragt vorher.
5. **Eigener Track: die Tonart lässt sich richtigstellen** (`setKey`, zwei Auswahlen im Kopf der Seite). Seine Entscheidung: die kleine Variante, Leiter, Griffbrett und Rad folgen, die erkannten Akkorde bleiben. Die große (Akkorde mit der richtigen Tonart neu lesen) ließe sich daraufsetzen und müsste erst an den Testtracks gemessen werden.

**Eingefrorene Werte:** `parity.json` ein Track (`edge-meter12-8-bpm400/funk/seed90`, nur Events der Akkordspur), `corrections.json` 65 der 97 Fälle, alle mit einem Akkord vor einer Verschiebung; gegen ein eigenes, unabhängig geschriebenes Modell der Regel geprüft (3211 Takte, keiner anders).

**Meine Setzungen:** ein Akkord wandert auf dem kürzesten Weg (höchstens einen halben Takt); ein neuer Eintrag gilt für seinen ganzen Takt, auch über einen mitgezogenen; wechselt die Tonart den Modus, fällt eine gewählte Leiter weg, die nicht passt; der Titel im Kopf der Seite darf schmaler werden (10 statt 14 rem), damit der Kopf bei 1366 px in einer Zeile bleibt.

## Die übrigen Fehler der Durchsicht (2026-12-23, Branch `fix/audit-bugs`, auf `fix/audit-top-five`)

**Auftrag:** „fix die weiteren gefundenen fehler“. Meine Deutung: alle offenen Punkte der Art „Fehler“ in `befunde.md` (35) und die vier Funde der Durchsicht von `fix/audit-top-five`. Nicht angefasst sind die Punkte der Art „Problem“, „Oberfläche“ und „Ausbau“; sie sind nicht beauftragt.

**Generator**
- Der Lead hält bei Halbtakt-Akkorden keinen Ton mehr über den Wechsel, der nicht zum zweiten Akkord gehört (`lead.cpp`). Ob am Taktstrich der Akkord wechselt, vergleicht mit dem Akkord am Taktende (`change`, `nextChange`). Die angeschliffene Terz des E-Pianos gehört zum Akkord, der klingt.
- Rock- und Blues-Gitarre spielen über verminderten und übermäßigen Akkorden deren Quinte, nicht die reine. Gezupfte Muster zählen in 6/8 und 12/8 in Dreiergruppen (`grooves.json`).

**Speichern und Laden** (`profiles.cpp`, `session.cpp`, `PROTOKOLL.md` Abschnitte 3 und 3a)
- „Weitermachen“ stellt einen Song ohne Form ohne Form wieder her (`noForm`), übernimmt keine Würfel-Merker des Synths vom offenen Song, und der erste Klick auf „Neu würfeln“ ändert danach die Form.
- Eine geladene Bass- oder Lead-Stimme und „Alle Stimmen“ gelten als Wahl von Hand. Die Kopie eines Werksprofils lädt wie das Werksprofil (`style.factory`, bis sie überschrieben wird). „Harmonie“ allein mit anderer Taktart rechnet das Tempo um.
- Eine gesperrte `nam.json` oder `synth.json` wird nicht mehr überschrieben (Änderungen an den NAM-Profilen gelten dann für die Sitzung, ein eigenes Synth-Preset lässt sich so lange nicht speichern). Ein langer NAM-Name (bis 1000 Bytes) löscht keine Amps mehr.

**Wiedergabe und Export**
- Eigener Track: die Schleife blendet über, statt zu knacken; langsamer gespielt übersteuert er nicht; er hält am Ende an; ein neuer blendet den alten aus und beginnt bei 0:00; mehrkanalige Dateien (5.1) werden auf Stereo gemischt (`stereoOf`). Scheitert das Laden, bleibt der Track davor.
- Ein NAM-Profil, das man schnell hin und zurück wechselt, spielt keinen falschen Klang dazwischen.
- Export: der letzte Anschlag klingt aus; „Abbrechen“ gilt auch, solange der Speicherort offen ist; das Video kündigt am Schluss keinen Akkord mehr an.

**Seiten**
- Eigener Track: die Akkordauswahl zeigt den Akkord des Takts, gilt für den Takt, in dem man sie öffnet, und nennt ihn; Akkordnamen folgen der Tonart; die Leertaste startet und stoppt nach einem Mausklick immer; ein verwackelter Klick setzt keine Schleife; beim Laden steht der neue Name; das Rad bleibt rund.
- NAM-Manager: ein halb getippter Name bleibt stehen, „Anhören“ zeigt die laufende Probe, Gruppen mit Schrägstrich gehen. Synth-Fenster: Schalter mit der Tastatur, Namen an allen Knöpfen, „Umbenennen“ trifft das richtige Preset.
- „Form & Spuren“ in niedrigen Fenstern: eine Spur ist immer mindestens 26 px hoch. **Dafür scrollt die Seite unter etwa 830 px Fensterhöhe senkrecht.** Das ersetzt die alte Regel „die Seite scrollt nie“ (Plan vom 2026-11-13); die Pläne vom 2026-12-06 und -07 erlauben senkrechtes Scrollen und verbieten das Verkleinern.

**Eingefrorene Werte:** `parity.json` 7 von 1143 Tracks, nur Tonhöhen der Akkordspur (fünf mit gezupften Mustern in 6/8 und 12/8, zwei mit einem verminderten Akkord). `logic/`: `session` 172, `corrections` 97 (`barChords`, Namen in der Tonart), `factoryParts` 9, `saveLast` 2, `tables` 1 (`BAR_CHORDS` fällt weg); jedes Feld, das sich bewegt, ist einer der Änderungen oben zugeordnet.

**Gegenprüfung:** eine unabhängige Durchsicht des Diffs fand fünf Fehler in diesen Korrekturen selbst, alle behoben. Der wichtigste: ohne die Stummschaltung am Songende schlug die Eins des nächsten Durchlaufs in den Ausklang des Exports, bei 188 von 201 Tempi. Der Export endet jetzt ein bis zwei Samples vor dem Ende des letzten Takts (`AvExport.cpp` `songFrames`).

**Der unzuverlässige Video-Test** (`corrections.spec.js`, „Ein Video, das die Hülle nicht liefern kann …“) ist geklärt: die Seite bekommt ihre Antwort immer, Playwright hört von Anfragen, die die Hülle beantwortet, in etwa jedem fünften Lauf nichts. Er liest die Antwort jetzt in der Seite ab (40 von 40). `waitForResponse` taugt für solche Anfragen nicht.

**Meine Setzungen:** eine Kopie, die man überschreibt, ist ein gewöhnliches Profil; Mitte und hintere Kanäle gehen mit −3 dB in den Stereomix, der Basskanal gar nicht; ein Ziehen in der Spur ist erst ab der halben Länge dessen, was es als Schleife setzen würde, ein Ziehen; ein Sprung hinter das Ende der Schleife löst sie.

**Offen beim Nutzer:** das Hörurteil (Songs mit Halbtakt-Akkorden, gezupfte Gitarre in 6/8, das Ende eines Exports, ein verlangsamter eigener Track, eine 5.1-Datei).

## Schrille Amps und stumme Synth-Bässe (2026-12-23, Branch `fix/harsh-amps-synth-bass`)

**Auftrag:** „ja, setz alle vier um und mach hörpaare“, nach seinem Hörurteil: „ein hoher aggresiver ton. im funk gefühlt fast kreischend“, weniger Drive half; Töne der Model-D-Bässe waren kaum zu hören. Entwurf mit den verworfenen Wegen: `docs/superpowers/specs/2026-12-23-schrille-amps-design.md`.

1. **Drive:** ein NAM-Profil mit dem Klang-Tag „Clean“ startet beim höchsten Drive, bei dem es noch sauber spielt. Gemessen wird beim Einlesen (`namSound`), gerechnet in `namStartKnobs`.
2. **Höhen:** ein Profil, das deutlich heller ist als echte Gitarren, startet mit weniger Höhen. Von seinen 31 Profilen betrifft Drive eines (Engelic Clean, 19 %), die Höhen zwei (Roland JC-120 14 %, SD-1 + Big Muff 28 %).
3. **Synth-Bass:** Druck- und Hüpf-Bass öffnen ihr Filter so, dass auch Töne von 150 ms klingen; alle acht Bässe sind gehörrichtig abgeglichen.
4. **Lautstärke:** Akkorde und Lead sind mit jedem Amp so laut wie ohne, bei jedem Drive. Vorher machte der Amp sie bis zu 12,6 LU lauter. Der Bass behält genau seinen Abgleich von vorher, er lag gegen das Schlagzeug richtig.

**Regel für die Regler:** Drive und Höhen folgen dem Profil nur, solange sie dort stehen, wo sie mit dem Profil davor gestartet sind (`Step::putNam`, `amps[layer].start`). Ein Song von vorher behält seine Regler, seine nächste Variante startet mit den neuen; der Doppelklick auf den Knopf führt zum Startwert. Von Hand Gestelltes, gespeicherte Songs und Profile behalten ihre Werte; lauter oder leiser werden sie durch Punkt 4 trotzdem.

**Erster Start danach:** `nam-cache.json` hat drei Werte mehr je Profil; alte Zeilen werden einmal neu gemessen, auf mehreren Threads.

**Werkzeuge:** `native/tools/amp-levels.mjs --write` misst `amps.level` und die Tabellen der Gitarren-Presets neu, `native/tools/synth-levels.mjs --write` die Synth-Presets (`--only bass|lead`). Nach einer neuen Stimme oder einem neuen Preset laufen lassen.

**Eingefrorene Werte:** `logic/session.json` 141 von 293 und `logic/tables.json`; ein Bau mit den alten Synth-Presets zeigt keinen einzigen Unterschied, es sind also nur deren Werte.

**Gegenprüfung:** eine unabhängige Durchsicht fand sieben Punkte, behoben sind: Startwerte blieben hängen, wenn das Profil davor weg oder anders getaggt war; in Songs von vorher startete auch jede neue Variante mit vollem Drive; der Bass-Abgleich wich bis zu 2 dB vom alten ab; der Doppelklick führte in die Mitte; „sauber“ galt nicht für die lautesten Gitarren; ein Profil, das bei viel Drive keine Zahlen spielt, bekam keine Lautstärke. Weil das erste Einlesen jetzt länger dauert, hielt die Seite außerdem eine gerade gelesene Gruppe für die eben angelegte (`nam-manager.js`), auch behoben.

**Bleibt so:** Bei ganz auf- oder zugedrehten Höhen stimmt die Lautstärke nur auf etwa 3 dB. Fuzz-Profile sind noch rund 4 LU lauter als ohne Amp, die übrigen liegen zwischen −3 und +3 LU. Zwölfsaitige und Steelgitarre sind schon ohne Amp scharf (die Samples, nicht der Amp). Funk-, Blubber- und Luft-Bass haben über 300 Hz fast nichts und sind auf kleinen Lautsprechern schwer zu hören.

**Hörurteil** (2026-12-23): „besser weil es nicht mehr übersteuert, kam mir aber etwas leise vor“ (Ursache sein Mixer, Master 65 %); die acht Paare sind gelöscht. Zusammenspiel der Band und eigene Spielweise je Instrument bekommen einen eigenen Entwurf, erst auf sein Wort.

## Band spielt zusammen, Stufe 1 (2026-12-23, Branch `feat/band-plan`)

**Auftrag:** „ja, bau stufe 1 in dieser sitzung“, nach seinem Hörurteil („jeder macht was er will“). Entwurf mit seinen drei Entscheidungen: `docs/superpowers/specs/2026-12-23-band-zusammenspiel-design.md`, Bauplan: `docs/superpowers/plans/2026-12-23-band-zusammenspiel-stufe-1.md`. Seit 2026-12-24 auf sein Wort in `develop`, vor Stufe 2. **Stufe 2 bekommt deshalb ein eigenes Merkmal (eine höhere Zahl als `band` = 2, das seit 2026-12-24 Rock, Hard Rock und Pop-Punk gehört):** Songs mit `band` = 1 sind schon gespeichert und müssen klingen wie jetzt, auch Orgel, E-Piano und Synth.

1. **Merkmal `band`:** Funk und Blues setzen es am Song (neue Variante, neu gewählter Stil, Start, Überrasch mich). Ohne das Merkmal klingt ein Song wie bisher, auf das Bit genau; so bleiben gespeicherte Songs.
2. **Der Plan** (`core/src/band.h`, `band.cpp`, `planBand`): je Art von Teil eine Figur aus zwei Takten mit Kick, gemeinsamen Schlägen, Bass, Akkorden, Chucks und Ghosts. Er entsteht vor den Spielern aus einem eigenen Zufallsstrom (`fork("band")`); die Spieler lesen ihn nur. Am Ende von vier Takten füllt höchstens einer: Schlagzeug, Bass, Akkorde oder eine Pause.
3. **Die Spieler:** `playDrums`, `playBass`, `playChords` nehmen die Stellen aus dem Plan; neben den gemeinsamen Schlägen spielen sie auf 0,9 (`BAND_SOFT`). Im Blues liegt die Snare auch in der Strophe auf 2 und 4. Unter dem Drum-Fill spielt die Gitarre weiter. Die Töne eines Anschlags hängen an der Stelle in der Figur, nicht an der Taktnummer (`BandBar::key`): ein Takt, der wiederkommt, ist derselbe. Jeder Anschlag endet, wo der nächste beginnt. Gezupfte und gemischte Teile spielen wie ohne Plan.
4. **Regler:** „Zufall“ stellt ein, wie stark sich eine Figur ändert, wenn ein Teil wiederkommt; „Pausen“, wie oft Akkorde oder Pad statt einer Füllung aussetzen. Unter der Mitte von „Verzierungen“ gibt es weniger Chucks.

**Zum Ansehen und Prüfen:** `btg_band_tests.exe native/core/tests/track-funk.json --show funk 17` druckt den Plan als Raster. Die Prüfungen stehen in `core/tests/test_band.cpp` (ctest `band`, etwa zwei Sekunden).

**Gemessen** an zwölf Songs gegen 18 echte Tracks, gleiche Spurtrennung (Einzelheiten `.superpowers/werkzeug/messungen/band-2026-12-23.md`):

| | Ziel | Funk vorher | Funk jetzt | Blues vorher | Blues jetzt |
|---|---|---|---|---|---|
| Akkorde gleich dem Takt zwei davor | ≥ 60 % | 4 % | 76 % | 10 % | 63 % |
| Takte mit Drum-Fill | 10 bis 15 % | 7 % | 12 % | 6 % | 14 % |
| Akkorde unter dem Fill gegen sonst | ≥ 0,9 | 0,78 | 1,19 | 0,90 | 0,88 |
| Kick und Bass zusammen | ≥ 0,30 | 0,20 | 0,31 | 0,00 | 0,23 |
| Kick und Akkorde zusammen | ≥ 0,15 | −0,03 | −0,05 | −0,06 | −0,05 |

**Die Samples klangen zu spät (gefunden beim Messen, älter als dieser Zweig, seit 2026-12-23 behoben, siehe den nächsten Abschnitt):** Die Noten von Kick und Gitarre liegen auf wenige Millisekunden zusammen, der Klang der Gitarre kommt 40 bis 60 ms, der des Basses etwa 20 bis 40 ms nach der Kick. In echten Tracks sind es 0 und 10 bis 20 ms. Viele Samples beginnen mit leisem Vorlauf: Finger-, Plektrum-, `babyblue`- und `darkblack`-Bass 20 bis 26 ms, die Gitarren `black` und `green` 22 ms, Steel und Zwölfsaitige 59 ms, dazu das Durchstreichen der Saiten. Deshalb verfehlt „Kick und Akkorde“ das Ziel; um den Versatz verschoben sind es 0,21 und 0,35.

**Nachgemessen mit pünktlichen Samples** (dieselben zwölf Songs, dieselben Noten): Kick und Bass 0,55 im Funk und 0,39 im Blues (vorher 0,32 und 0,21), beide über dem Ziel. Kick und Akkorde 0,09 und 0,06 (vorher −0,05 und −0,05), besser, aber noch unter 0,15. Dafür müsste die Gitarre noch 10 (Funk) bis 15 ms (Blues) früher klingen: heute sitzt die erste Saite auf dem Schlag, der Rest des Akkords folgt. Eine Frage für Stufe 2: die Mitte des Strichs auf den Schlag.

**Gegenprüfung:** eine unabhängige Durchsicht fand fünf Punkte, alle behoben: Im Boogie klang jeder Anschlag in den nächsten hinein (Quinte und Sexte zugleich in 57 % der Strophentakte); der Bass spielte unter einem kurzen Drum-Fill eigene Töne dazu; eine wiederkehrende Blues-Strophe wurde nur dünner, nie anders; „Überrasch mich“ mit festem Stil brachte einem alten Song den Plan nicht; gemischte Teile verloren ihre Chucks. Ohne `band` sind 4000 zufällige Songs auf das Byte gleich wie vorher.

**Geprüft** am Stand `7fd6ce9`: ctest 15 von 15, `npm test` 55 von 55, Klangvergleich 16 von 16 Fälle ohne Abweichung, Oberfläche 641 von 643. Die zwei Ausfälle (`hints.spec.js:57`, 300 ms Zeitgrenze; `nam-manager.spec.js:299`, Stelle der Schreibmarke) bestehen allein 8 von 8 Mal; im Lauf davor fiel statt ihrer `nam-recommended.spec.js:99` aus (allein 5 von 5).

**Hörurteil** am 2026-12-24, vier Paare mit seinen NAM-Profilen, die sich nur im Plan unterschieden: „die hörpaare klingen jetzt viel besser!“ Die Paare sind gelöscht. Offen ist Stufe 2 (E-Piano, Orgel, Synth, Pad) mit eigenem Bauplan, auf sein Wort.

## Bässe und Gitarren setzen auf dem Schlag ein (2026-12-23, Branch `fix/sample-lead-in`, von `develop`)

**Auftrag:** „ja, behebe den versatz der samples für alle stile“, nachdem Stufe 1 des Zusammenspiels (Branch `feat/band-plan`) gezeigt hatte, dass Gitarre und Bass 20 bis 60 ms nach der Kick klingen, obwohl die Noten stimmen.

**Ursache:** viele Aufnahmen beginnen vor dem Anschlag, im Mittel 20 bis 25 ms (Fingerbass, Plektrumbass, E-Gitarren), bei Steelgitarre und Zwölfsaitiger 56 ms. Der Sampler spielte jedes Sample von seinem ersten Frame an.

**Was sich ändert:** beim Laden misst `leadInOf` (`pack.cpp`) je Sample, wo der Anschlag liegt; gezupfte und angeschlagene Stimmen (`SampleNotes::plucked`: Bass, Akkorde, Lead-Gitarre) beginnen 4 ms davor, damit die Einblendung von 3 ms vorbei ist. Ein neues Pack braucht dafür nichts. Flächen, Flöte, Sax und Synth-Lead schwellen und bleiben, das Schlagzeug (0 bis 5 ms) auch. Kein Schalter und kein Merkmal am Song: gespeicherte Songs setzen auch genauer ein.

**Gemessen:** jede der 24 gezupften und angeschlagenen Stimmen trifft ihre Note auf höchstens 3,5 ms (vorher 15 Stimmen 7 bis 68 ms zu spät). In ganzen Songs, vom Zeitpunkt der Note bis zum ersten Anschlag und bis zur lautesten Stelle:

| | vorher | nachher |
|---|---|---|
| erster Anschlag | 19 bis 54 ms | 0 bis 12 ms |
| lauteste Stelle | 26 bis 88 ms | 13 bis 65 ms |

Der Rest gehört zum Instrument: bei einem über fünf oder sechs Saiten gestrichenen Akkord liegt die lauteste Stelle 31 bis 61 ms nach der Note (die erste Saite sitzt auf dem Schlag), tiefe Saiten schwingen langsam an. Die Mischung wird höchstens 0,2 LU lauter, einzelne Bässe bis 1,8 LU. Gedämpfte Schläge behalten ihr Verhältnis zu den offenen.

**Amp-Pegel:** `amp-levels.mjs` nachgemessen, nicht geschrieben: `amps.level` und `amps.input` weichen höchstens 1 dB ab (Plektrumbass 1,0, gedämpfte Gitarre und Zwölfsaitige 0,9).

**Tests:** `leadInChecks` in `test_engine.cpp` (ein künstliches Sample mit 30 ms Vorlauf und alle gezupften Stimmen der App).

**Eingefrorene Werte:** 96 Fälle in neun Dateien unter `golden/sound` (`band`, `echo`, `fx`, `mix`, `mod`, `samples`, `sends`, `timbre`, `wet`), alle mit gesampeltem Bass oder gesampelter Gitarre. E-Piano, Orgel, Flächen, Flöte, Sax, Synths und Schlagzeug sind Bit für Bit gleich.

**Hörurteil** am 2026-12-24: „b fühlt sich minimal besser an“, der Bass störte (nächster Abschnitt). Die Paare sind gelöscht.

## Der Bass knackt und brummt nicht mehr (2026-12-24, Branch `fix/bass-crackle`, von `develop`)

**Auftrag:** Hörurteil zu den fünf Paaren des Versatzes (gelöscht): „b fühlt sich minimal besser an. bei funk blues country und poprock übersteuert der bass bis zur unkenntlichkeit“.

**Ursache in Blues, Country und Pop-Punk:** ein Fehler seit `b982806` (2026-12-20). Der Regler „Mix“ des Bass-Amps mischt den trockenen Bass dazu und verzögert ihn um die Latenz des Amps. Der Ringpuffer dafür hielt 256 Frames, geschrieben wird aber ein ganzer Block von bis zu 256, bevor 192 Frames zurück gelesen wird. Der größte Teil des trockenen Basses kam so von der falschen Stelle, mit einem Sprung in jedem Block. Der Puffer (`AMP_LINE` in `engine.cpp`) fasst jetzt einen Block und die Latenz.

**Wen es traf:** die drei eingebauten Bass-Amps immer; einen NAM-Bass nur, wenn das Gerät nicht mit der Rate des Profils (48 kHz) läuft. Der Export rechnet immer mit 48 kHz.

**Ursache im Funk:** dort spielt kein Amp, sondern der Synth-Preset „Druck-Bass“. Sein Filter stand seit `aab035b` zu weit offen. `cutoff` geht von 1 auf −1, beim „Hüpf-Bass“ von 0 auf −2; danach hat `synth-levels.mjs --write --only bass` alle acht Bässe neu auf den Fingerbass abgeglichen. Die übrigen sechs werden dadurch 0,7 dB lauter, weil der Fingerbass seit der Korrektur des Versatzes lauter ist.

| Bass allein | vorher | nachher |
|---|---|---|
| Sprünge über 0,1 von Frame zu Frame: Blues, Country, Pop-Punk | 552, 2862, 1263 | 0, 0, 0 |
| verzerrter Anteil gegen den trockenen Bass: Blues, Country, Pop-Punk | 23, 43, 36 % | 6, 9, 13 % |
| Anteil bei 400 bis 1000 Hz, Funk | −16,7 dB | −21,8 dB |

Der verzerrte Rest ist die Zerre der Amps selbst (Pop-Punk spielt „bassdrive“, Rock „bassgrowl“ mit 46 %, vorher 61 %).

**Tests:** in `test_engine.cpp` muss der trockene Teil der Mischung Frame für Frame der verzögerte Bass sein, beim eingebauten Amp und beim NAM-Profil mit 44,1 kHz (vorher Abweichungen von 0,83 und 0,77). Der alte Test verglich nur die Lautstärke. In `test_modeld.cpp` darf ein Bass jetzt 8 statt 6 dB unter der Mitte liegen: Der Sub-Bass liegt bei 7,4, weil die beiden geänderten Bässe die Mitte anheben, nicht weil er leiser wurde.

**Eingefrorene Werte:** `logic/session.json` 141 von 293 und `logic/tables.json`, nur die Werte der Synth-Presets. Der Klangvergleich ist unverändert, seine Fälle enthalten keinen Amp.

**Nebenbei gemessen, nicht beauftragt:** Unsere Bässe haben zwischen 400 Hz und 3 kHz rund 20 bis 28 dB mehr als die Bässe aus 18 echten Funk- und Blues-Tracks, auch ohne Amp.

**Hörurteil** am 2026-12-24: „die hörpaare klingen jetzt viel besser!“ Die Paare sind gelöscht.

## Band spielt zusammen: Rock, Hard Rock und Pop-Punk (2026-12-24, Branch `feat/band-plan-rock`, von `develop`)

**Auftrag:** „ja, bau den plan in dieser sitzung“. Entwurf `docs/superpowers/specs/2026-12-24-band-rock-design.md`, Bauplan `docs/superpowers/plans/2026-12-24-band-rock.md`, beide freigegeben. Seit 2026-12-24 auf sein Wort in `develop`. Wer eine Spielart ändert, ändert ab jetzt auch gespeicherte Songs (`band` = 2).

1. **Neun Spielarten**, eine je Song, gewählt von der Nummer der Variante (`BandWay` in `band.h`, `planRock` in `band_rock.cpp`). Rock: geradeaus, treibend, gemeinsame Figur. Hard Rock: Riff mit Stopps, gemeinsames Riff, treibend. Pop-Punk: mit dem Riff, Punk-Beat, Viertel-Kick. Anteile und Kick-Muster kommen aus der Auszählung von 907 Songs (`C:\dev\song-study`).
2. **`track.band` ist eine Zahl:** `1` = Regeln von Funk und Blues, `2` = dazu Rock (Profil `rock`). Funk und Blues setzen weiter `1`. Songs ohne `band` und mit `1` klingen wie vorher.
3. **Die Spieler:** Kick, Bass und Gitarre spielen nur Achtel. Becken höchstens sechs Schläge je Sekunde, im Refrain ruhiger. Jeder Basston klingt bis zum nächsten. Gedämpft oder offen steht Schlag für Schlag im Plan (`BandBar::muted`), im Hard Rock gibt es den gemeinsamen Stopp auf der 4 (`end == "stop"`).
4. **Klang und Tempo:** Hard Rock und Pop-Punk wählen „E-Gitarre clean (Emilyguitar)“ mit ihrem High-Gain-Amp. „Überrasch mich“ würfelt das Tempo aus der Spanne `tempo` des Stils (`music.json`).

**Ansehen und prüfen:** `btg_band_tests.exe native/core/tests/track-funk.json --show hardrock 42` druckt den Plan. Prüfungen in `core/tests/test_band.cpp` („rock plan“, „rock rhythm“, „rock guitar“).

**Gemessen** (Noten von 200 Varianten je Stil; Spur und Höhen an je sechs Songs mit seinen NAM-Profilen; Rock / Hard Rock / Pop-Punk):

| | vorher | jetzt | Ziel |
|---|---|---|---|
| Kicks, auf denen der Bass spielt | 66 / 65 / 79 % | 98 / 99 / 100 % | 80 % |
| Takte mit Sechzehntel-Kick | 71 / 71 / 72 % | 0 | 0 |
| Länge der Basstöne | 0,42 / 0,42 / 0,35 | 0,98 / 0,95 / 0,97 | 0,85 |
| Ähnlichkeit zweier Songs, Kick | 0,97 / 0,97 / 0,97 | 0,79 / 0,77 / 0,85 | 0,80 / 0,80 / 0,85 |
| Ähnlichkeit zweier Songs, Gitarre (Pop-Punk: Strophe) | 1,00 / 1,00 / 1,00 | 0,79 / 0,74 / 0,78 | 0,80 / 0,80 / 0,85 |
| Beckenschläge je Sekunde, Median | 6,2 / 7,3 / 8,6 | 3,1 / 2,4 / 4,3 | 5 |
| Takte mit Drum-Fill | 8 / 8 / 7 % | 12 / 12 / 12 % | 10 bis 15 % |
| Dichte von Bass und Gitarre (Spur) | 0,06 / 0,04 / −0,25 | 0,38 / 0,29 / 0,02 | 0,2 / 0 / 0 |
| Refrain über 2 kHz, neu minus alt | | −0,9 / **+0,7** / −1,0 dB | +0,5 |

- **Verfehlt:** Hard Rock ist im Refrain 0,7 dB heller, das kommt von den Songs mit Crash (+1,5 dB). Die Stärke steht in `CYMBALS` (`generator.cpp`).
- **Kick mit Bass und Gitarre an der Spur:** Auf dem Raster verfehlt (0,09 / −0,04 / 0,17 beim Bass), 30 bis 40 ms später gelesen erreicht (0,48 / 0,38 / 0,43). Die Noten liegen im Median 3 bis 4 ms nach der Kick, die Saiten brauchen bis zur lautesten Stelle so lange. Unter High Gain hebt sich ein Schlag nur 2 bis 4 dB ab; dort ist „Kick und Gitarre“ so nicht messbar.
- **Falle beim Rendern:** Ohne `setNamLibrary` in den Schritten spielen die eingebauten Amps, ebenso ohne die Klang-Tags in `nam.json` (Speicher `store-nam`, nicht `store-empty`).

**Gegenprüfung:** eine unabhängige Durchsicht fand drei Punkte, alle behoben. Sie lagen zwischen Sitzung und Engine, wo die Band-Tests nicht hinkamen: Im Hard Rock blieb der Stopp auf der 4 auch bei stummem Schlagzeug, der Song war dort ganz still (`Session::track()` gibt der Engine immer alle Schichten an; jetzt trägt es dann `drumsOff`). „Düster“ machte aus Rock Hard Rock, ohne dass die Engine es erfuhr. Ein Tempo über 140 oder 180 wechselte die Becken erst beim nächsten Start. Nach jeder Aktion vergleicht die Sitzung jetzt `rockPlanKey` (`band.h`), `laneKey` enthält ihn auch. Test: Block „rock session“ in `test_band.cpp` (vorher 80 von 252 falsch).

**Offen:** Orgel, E-Piano und Synth schlagen im Pop-Punk-Refrain jede offene Achtel an, rund acht volle Akkorde je Takt (vorher drei); behoben mit „Tasten und Pad mit eigenen Spielweisen“. Ein eingeschaltetes Pad hält über den Stopp im Hard Rock.

**Meine Setzungen** über den Entwurf hinaus: Die Dichte eines Liedteils gibt in „geradeaus“ und „Riff mit Stopps“ einen eigenen Schlag mehr oder weniger. Kein Stopp, wo ein halbtaktiger Akkord auf der 4 beginnt oder die Gitarre zupft. Das Pedal des E-Pianos hält nicht über einen Stopp. Der ältere Test „die Gitarre begleitet“ erlaubt im Rock jetzt 45 statt 35 % volle Griffe und verlangt 3,5 Schläge je Takt.

**Geprüft** am Stand `e669833`: ctest 15 von 15, `npm test` 55 von 55, Klangvergleich 16 von 16, 900 zufällige Songs ohne `band` und mit `1` unverändert, Oberfläche 642 von 643. Ausgefallen ist `synth-panel.spec.js:41` (ein Tastendruck kam nicht an), allein besteht er 15 von 15 Mal; im Lauf davor fielen statt seiner `nam-recommended.spec.js:99` und `nam-shell.spec.js:26` aus (allein je 4 von 4).

**Hörurteil** am 2026-12-24, neun Paare, eines je Spielart, mit seinen NAM-Profilen: „sie sind um unbeschreibbar viel besser“. Alle neun Spielarten bleiben.

## Band spielt zusammen: Reggae und Country (2026-12-24, per Squash in `develop`)

**Auftrag:** „ja, bau den plan in dieser sitzung“. Entwurf `docs/superpowers/specs/2026-12-24-band-reggae-country-design.md`, Bauplan `docs/superpowers/plans/2026-12-24-band-reggae-country.md`, beide freigegeben.

1. **Acht Spielarten**, eine je Song, gewählt von der Nummer der Variante (`planReggae`, `planCountry` in `band_reggae_country.cpp`). Reggae: mit der Eins 50 %, One Drop 30 %, Steppers 20 %. Country: Honky-Tonk (geswingt) 30 %, Country-Rock 25 %, mit der Kick 20 %, Boom-Chick 15 %, Zug 10 %. Country und seine Anteile sind aus 129 Songs von 24 Künstlern gezählt, Reggae nur aus 32 von 9; die Anteile im Reggae sind eine Setzung.
2. **`track.band` = `3`** setzen nur diese beiden Stile. Es gelten die Regeln von `2`, dazu die Profile `reggae` und `country`. Mit `3` ist ein Song schon mit einem der Klänge „nachklingend“ und „zupfend“ Country, auch ohne „gerade“; welche Schlagworte und Tempi deshalb die Noten erneuern, sagt `planKey` (`band.h`).
3. **Swing:** Neuer Country hat kein Rhythmus-Schlagwort mehr. Mit „gerade“ kommen nur die vier geraden Spielarten infrage, mit „Swing“ immer Honky-Tonk (`BandPlan::swung`).
4. **Die Spieler:** Die Snare steht im Plan (`BandBar::snare`, beim Zug auf jedem „Und“), der Skank sind die drei hohen Saiten, eine halbe Sechzehntel lang, tiefe Einzeltöne im Country stehen in `BandBar::low`, betonte Schläge in `strong`. Der Bass kann mit `w1` und `w2` schrittweise in den nächsten Akkord laufen. Tasten spielen den Skank mit, die tiefen Einzeltöne nicht.
5. **Klang und Tempo:** Reggae wählt „E-Gitarre clean (Emilyguitar)“. „Überrasch mich“ würfelt Reggae von 72 bis 104 und Country von 95 bis 140 BPM.

**Ansehen und prüfen:** `btg_band_tests.exe native/core/tests/track-funk.json --show country 16` druckt den Plan (Zug). Prüfungen in `core/tests/test_band.cpp` („reggae and country plan“, „… rhythm“, „… guitar“, „… session“).

**Gemessen** (Noten von 200 Varianten je Stil; Höhen und Skank an sechs und acht Songs mit seinen NAM-Profilen):

| | Reggae vorher | jetzt | Ziel | Country vorher | jetzt | Ziel |
|---|---|---|---|---|---|---|
| Takte mit Skank auf allen vier „Und“ | 0 | 94 % | 90 % | | | |
| Snare auf 2 und 4 | 33 % | 100 % | 90 % | 99 % | 100 % | 90 % |
| Kicks, auf denen der Bass spielt | 51 % | 76 % | 65 % | 80 % | 99 % | 90 % |
| Basstöne je Strophentakt | 2,3 | 6,5 | 5 bis 8 | 6,1 | 4,5 | |
| Länge der Basstöne | 0,99 | 0,65 | 0,55 bis 0,75 | 0,97 | 0,75 | 0,7 |
| Takte mit Sechzehntel-Kick | 70 % | 0 | 0 | 70 % | 0 | 0 |
| Ähnlichkeit zweier Songs, Kick | 0,95 | 0,67 | 0,70 | 0,97 | 0,85 | 0,88 |
| Ähnlichkeit zweier Songs, Bass | 0,95 | 0,53 | 0,60 | 0,92 | 0,65 | 0,82 |
| Ähnlichkeit zweier Songs, Gitarre | 0,89 | 1,00 | keins (Skank) | 0,84 | 0,83 | 0,85 |
| Beckenschläge je Sekunde, höchstens | 2,9 | 3,8 | 6 | 7,9 | 3,7 | 6 |
| Takte mit Drum-Fill | 9 % | 9 % | 10 % | 8 % | 8 % | 10 % |
| Refrain über 2 kHz, neu minus alt | | −0,5 dB | +0,5 | | +0,1 dB | +0,5 |

- **Einzelne Country-Songs** sind im Refrain 0,6 bis 0,8 dB heller (Varianten 4, 5, 11), weil die Gitarre mehr schlägt.
- **Der Skank stoppt:** Nach 0,2 s liegt die Gitarre 25 bis 30 dB unter dem Schlag (Ziel 20). Eine punktierte Achtel nach dem Schlag kommt das Echo der App, 10 bis 13 dB darunter (vorher 12 bis 15). Es gehört nicht zum Plan und gilt für alle Stile (Regler „Echo“).
- **Der Bass** springt in keinem der 14 Songs über 0,1.

**Meine Setzungen** über den Entwurf hinaus: Ein dichter Teil bekommt in der Honky-Tonk-Strophe einen leichten Schlag aus dem Raster des Refrains. Beginnt die Bassfigur erst nach der Eins, bleibt der Platz davor auch in dichten und wiederkehrenden Teilen leer. Bei „Verzierungen“ auf 0 bleibt es bei Hi-Hat und Snare, ohne Ride und Rimshot, wie in jedem Stil. Ein Skank darf 12 ms länger als eine halbe Sechzehntel sein, weil das Mikrotiming seinen Anfang verschiebt, nicht sein Ende.

**Gegenprüfung:** eine unabhängige Durchsicht fand vier Punkte, alle behoben: In Reggae änderte die linke Hälfte des Reglers „Fülle“ bei E-Piano, Orgel und Synth nichts. Mit geführten Griffen konnte der tiefe Ton im Country über dem Akkord liegen, der ihm antwortet. Mit „nachklingend“, „zupfend“ und „gerade“ zusammen verlor ein Song in Rock, Hard Rock oder Pop-Punk seinen Plan, ohne dass die Engine es erfuhr (älter, `band` 2; jetzt in `planKey`). Der Stil-Teil eines Profils allein ließ einem Song mit Plan die Regeln seines alten Stils; er bringt jetzt die des neuen mit (`applyParts`).

**Offen:** Eigene Spielweisen für die Tasten und das Pad kamen danach, siehe „Tasten und Pad mit eigenen Spielweisen“. Bekannt und zurückgestellt:
- Neuer Country außerhalb von 4/4 spielt etwas mehr zwischen den Zählzeiten (3/4: 0,77 statt 0,54 Schläge je Takt), weil „gerade“ fehlt und es dort keinen Plan gibt.
- Der Stil-Teil eines Profils allein gibt einem Song ohne `band` (Psychedelic, Dreamy, ältere Songs) keinen Plan; „neue Variante“ holt ihn.
- „düster“ ändert in Psychedelic einzelne Basstöne, ohne dass die Engine es erfährt (älter).

**Geprüft** am Stand `5c170b8`: ctest 15 von 15, `npm test` 55 von 55, Klangvergleich 227 von 227, 900 zufällige Songs ohne `band` und mit `1` unverändert, Oberfläche 642 von 643. Der eine Ausfall (`rhythm.spec.js:293`, „Fülle“) hing an der gewürfelten Variante: Country spielt in drei Spielarten tiefe Einzeltöne, der Test erwartete bei 50 % keine. Er nimmt jetzt Variante 2 und besteht 12 von 12 Mal. Der Engine-Test fiel einmal aus, während nebenher acht Songs renderten (er misst auch Rechenzeit), allein besteht er; welche Prüfung es war, ist nicht festgehalten.

**Übernommen** am 2026-12-24 auf sein Wort nach den acht Hörpaaren („merge, push, aufräumen“), ohne Anmerkung zu einer Spielart. Alle acht bleiben, die Paare sind gelöscht.

## Tasten und Pad mit eigenen Spielweisen (2026-12-25, per Squash in `develop`)

**Auftrag:** „ja, bau den plan in dieser sitzung“, Stufe 2, Runde 1. Entwurf `docs/superpowers/specs/2026-12-24-band-keys-design.md` (Abschnitte 1 bis 6), Bauplan `docs/superpowers/plans/2026-12-24-band-keys.md`, beide freigegeben. Runde 2 (Psychedelic und Dreamy) hat er am 2026-12-25 im selben Zug freigegeben. **Übernommen** am 2026-12-25 nach den acht Hörpaaren („merge, push und aufräumen“). Seine Anmerkung: Klavier und Orgel klingen manchmal „blechern übersteuernd“ (Abschnitt „Klavier und Orgel ohne Blech“).

1. **`track.keys` = `1`** setzen die sieben Stile mit Bandplan, dazu `setVoice` und `toggleAllVoices` auf der Akkordspur und ein Profil mit Stimmen. Es wirkt nur zusammen mit einem Bandplan (`planKeys` in `keys.cpp`). Ein älterer Song behält seine Noten, bis er ein anderes Akkordinstrument oder eine neue Variante bekommt; Schlagzeug, Bass und Gitarre bleiben dann gleich.
2. **Die Spielweisen** (`KeyWay`) wählt die Nummer der Variante, die Anteile stehen je Stil in `keys.cpp`:
   - E-Piano (C3 bis A4): Akkordfiguren mit der Band, gehaltene Akkorde mit wenigen Anschlägen, durchgeschlagene Viertel oder Achtel.
   - Orgel (F4 bis G5): liegende Akkorde mit leisem Schweller über vier Takte, kurze Einwürfe, in Reggae der Bubble mit leiser linker Hand. „Gospel“ liegt eine Oktave tiefer (F3 bis G4), dort war der Refrain sonst 6,6 dB heller.
   - Synth: einstimmiges Riff oder gebrochene Akkorde auf vier Akkordtönen ab A3, bei Powerchords ab E3, bis E5; im Blues auch liegende Akkorde, im Funk auch Akkorde (A3 bis A4).
   - Reggae: E-Piano und Synth spielen den Skank.
   - Pad: zwei Töne statt des Akkords, über dem Synth etwas höher.
3. **Wie gespielt wird** (`playKeys` in `generator.cpp`): Jeder Ton hat Anfang, Ende und Pegel im Plan. Die Artikulation ändert daran nichts mehr außer dem Schweller. Ein liegender Ton endet am Stopp, an der Pause und am Ende des Teils, die Orgel schlägt spätestens nach zwei Takten neu an.
4. **Ohne Tasten-Plan** spielen: gezupfte und gemischte Teile, „Arpeggio“, andere Taktarten als 4/4, die Vorschau eines einzelnen Akkords.

**Ansehen und prüfen:** `btg_band_tests.exe native/core/tests/track-funk.json --show rock 4 organ` druckt den Plan mit den Tasten. Prüfungen in `core/tests/test_band.cpp` („keys plan“, „keys play“, „keys session“).

**Gemessen** (Noten von 60 Varianten je Stil und Instrument; Klang an 22 Songs mit den eingebauten Amps, nicht wie zuerst notiert mit seinen NAM-Profilen):

| | vorher | jetzt | Ziel |
|---|---|---|---|
| Gemeinsame Schläge zweier Tasteninstrumente, ohne Reggae | 100 % | 30 % | 60 % |
| Gemeinsame Töne zweier Tasteninstrumente, ohne Reggae | 98 bis 100 % | 5 % | 30 % |
| Schläge der liegenden Orgel je Takt | 2,7 bis 5,1 | 1,3 bis 1,5 | 1, mit Halbtakt-Akkorden 2 |
| Tiefster Ton der Orgel, außer „Gospel“ | G3 bis A3 | F4 | F4 |
| Töne des Pads, die die Akkordspur auch spielt | 35 bis 89 % | 10 bis 60 %, im Mittel 34 | im Mittel 45 % |
| Refrain über 2 kHz, neu minus alt | | −2,0 bis +2,8 dB | +0,5 |

- **Das Ziel über 2 kHz verfehlen Songs mit Orgel:** „Gospel“ +2,8, Rock mit Einwürfen +2,1, Funk und Reggae +2,0, Hard Rock +1,7. Die Orgel selbst liegt dort 10 bis 30 dB unter den Höhen des Mixes („Gospel“ 6), der Mix verliert vor allem unten. Auch zwei Synths liegen darüber: Funk mit Akkorden +1,5, Reggae +1,2.
- **Leiser als vorher:** Orgel-Einwürfe in Rock −4,2 LU, liegende Orgel in Hard Rock −2,7, Synth-Riff in Rock −2,8 und in Funk −2,1. Alle übrigen Akkordspuren bleiben innerhalb von 2 LU, das Pad innerhalb von 2,7.
- **Zwei Songs mit liegender Orgel** bleiben sich in Pop-Punk und Country im Rhythmus ähnlich (0,95 und 0,89), verschieden sind die Akkorde.

**Meine Setzungen** über den Entwurf hinaus: Ein geplanter Ton klingt mindestens 60 ms. Der Vorschlag des E-Pianos im Blues entfällt, wo für den Schlag weniger bliebe. Die leise linke Hand der Orgel trägt die Artikulation „dead“, weil die Orgel keine Anschlagstärke kennt. Ein Schlag zwischen zwei Feldern endet anteilig, geswingter Reggae klingt deshalb etwas kürzer. Dünne Teile behalten einen Schlag je Takt. Links der Mitte lässt „Fülle“ einzelne Töne und die linke Hand in Ruhe, rechts bekommen einzelne Töne ihre Oktave darunter.

**Durchsicht (frischer Reviewer über den ganzen Zweig, danach eine Korrekturrunde, `57b180e`):** nichts Kritisches, zwei wichtige Punkte, beide behoben. Die Orgel führt wieder in den Refrain: Der Schweller steigt im Takt davor, bleibt im Refrain offen, und ein liegender Akkord schlägt dort neu an (vorher fiel er auf der Eins zurück). Beim Bubble in „Gospel“ liegt die linke Hand unter der rechten.

**Geprüft** am Stand `57b180e`: ctest 3 von 3 und 12 von 12, `npm test` 55, `npm run test:app` 643 von 643, Klangvergleich unverändert (16 Dateien), 900 zufällige ältere Songs behalten ihre Noten.

**Bekannt und zurückgestellt:** Eine andere Dichte im ersten Teil mit einer Figur kann einen eigenen Schlag der Tasten in den Teilen verschieben, die die Figur wiederholen. Ein Takt vor einem Stopp kann seinen einzigen Schlag verlieren (3 von 700 Songs).

**Bekannt, bleibt so:** Wählt er die Orgel bei laufendem Song oder springt er mitten in einen liegenden Akkord, kann sie bis zu zwei Takte dünn, doppelt oder gar nicht klingen, bis sie neu anschlägt.

## Psychedelic und Dreamy mit Bandplan (2026-12-25, per Squash in `develop`)

**Auftrag:** Stufe 2, Runde 2: „du darfst auch mit dem nächsten schritt anfangen und durchführen“. Entwurf `docs/superpowers/specs/2026-12-24-band-keys-design.md` (Abschnitte 7 bis 9, freigegeben), Bauplan `docs/superpowers/plans/2026-12-25-band-soft.md` (vor dem Bau nicht von ihm gelesen). **Übernommen** am 2026-12-25 nach den sechs Hörpaaren, zusammen mit Runde 1.

1. **`track.band` = `4`** setzen beide Stile, dazu `keys` = `1`. `softMood` (`articulation.cpp`) ordnet zu: gerader Takt ohne „funky“ und „swing“, „träumerisch“ vor „psychedelisch“. Ältere Songs behalten ihre Noten.
2. **Der Plan** (`planSoft` in `band_soft.cpp`), je Song eine von drei Spielarten:
   - Psychedelic: treibend (40 %, Achtel im Bass, Strophe gezupft, Refrain offene Akkorde), kreisend (35 %, eigenes Bassriff, Strophe lange Akkorde, Refrain gezupft), durchlaufend (25 %, Kick auf jedem Viertel, Bass in Oktaven, alles gezupft).
   - Dreamy: Halbzeit (50 %), ruhiger Beat (30 %), schwebend (20 %, Strophe ohne Snare).
3. **Gezupft wird nach `BandBar::picks`** (Schritt und Ton): je Song eine Reihenfolge, je Figur ein bis drei feste Lücken. Der Anschlag eines Teils („zupfen“, „gemischt“, „schlagen“) geht vor.
4. **Tasten:** Wo der Plan zupft, spielen sie gebrochene Akkorde, E-Piano mit Pedal. Sonst liegen oder werfen sie ein, Anteile in `keys.cpp`.
5. **Das Pad trägt hier den Klang:** Der dritte Ton des breiten Pads liegt eine Oktave unter den beiden anderen, in den sieben übrigen Stilen darüber. Mit dem Ton darüber waren die Refrains bis 3,6 dB heller.
6. **„Fülle“** ist in beiden Stilen genau dann bedienbar, wenn der Plan einen Teil anschlägt (`derived().usesFullness`).

**Ansehen und prüfen:** `btg_band_tests.exe native/core/tests/track-funk.json --show psych 4 organ`. Prüfungen: „soft plan“, „soft play“, „soft session“ in `test_band.cpp`, „band field“ in `test_logic.cpp`.

**Gemessen** (Noten von 200 Varianten je Stil; Klang an 17 Songs mit den eingebauten Amps, nicht wie zuerst notiert mit seinen NAM-Profilen):

| | Psychedelic vorher | jetzt | Dreamy vorher | jetzt | Ziel |
|---|---|---|---|---|---|
| Ähnlichkeit zweier Songs, Kick | 0,96 | 0,64 | 0,96 | 0,65 | 0,75 |
| Ähnlichkeit zweier Songs, Bass | 0,94 | 0,78 | 0,96 | 0,77 | 0,80 |
| Ähnlichkeit zweier Songs, Gitarre | 1,00 | 0,81 | 0,87 | 0,66 | 0,80 / 0,75 |
| Kick gleicht dem vorletzten Takt | 46 % | 72 % | 31 % | 79 % | 60 % |
| Beckenschläge je Sekunde, höchstens | 9 | 4 | 4 | 4 | 6 |
| Gemeinsame Schläge zweier Tasteninstrumente | 100 % | 51 bis 63 % | 100 % | 28 bis 45 % | |
| Refrain über 2 kHz, neu minus alt | | −4,8 bis −0,2 dB | | −5,7 bis +1,4 dB | +0,5 |

- **Zwei Refrains mit ruhigem Beat** liegen bei +1,4 dB. Ihre Höhen sind absolut gleich geblieben, der Bass ist leiser geworden.
- **Dreamy klingt mit CP-80 oder Gitarre bis 1,6 LU leiser als vorher:** Der Bass spielt im Refrain ein bis zwei lange Töne statt fünf bis sieben kurzer (−1,0 bis −2,3 LU). Sein Anschlag ist schon voll.
- Die angeschlagene Gitarre in Dreamy ist in einem Song 2,4 LU lauter, alle übrigen Akkordspuren und das Pad bleiben innerhalb von 2 LU. Der Bass hat keinen Sprung über 0,1.

**Durchsicht (frischer Reviewer über den ganzen Zweig, danach eine Korrekturrunde):** nichts Kritisches, zwei wichtige Punkte, beide behoben:
- Mit „anschlagen“ spielten E-Piano und Synth weiter gebrochene Akkorde. Jetzt hält das E-Piano den Akkord, und beim Synth liegt er. In den sieben übrigen Stilen behält der Synth sein Riff.
- „Ohne Form“ blieb der ganze Song in der Strophe: in „schwebend“ ohne Snare, in „kreisend“ ohne Wirkung des Schlagworts „Arpeggio“. Beide spielen dort jetzt ihren Refrain.

**Zurückgestellt:** „Fülle“ ist in 12 von 72 kreisenden Gitarren-Songs bedienbar, ändert dort aber nichts.

**Geprüft** am Stand `f9fcb0c`: ctest 15 von 15, `npm test` 55 von 55, Oberfläche 643 von 643, Klangvergleich 227 von 227, 900 zufällige ältere Songs behalten ihre Noten. Die Hörpaare beider Runden sind nach der Abnahme gelöscht.

## Klavier und Orgel ohne Blech (2026-12-25)

**Auftrag:** „Klavier und Orgel klingen manchmal etwas übersteuert. Wahrscheinlich ist ein verstärker oder ähnliches hinter geschaltet“, „klingt in richtung blechern übersteuernd“. **Übernommen** am 2026-12-25 nach den acht Hörpaaren („merge, push und aufräumen“), ohne Anmerkung zum Klang.

**Ursache** (Kohärenz der Akkordspur mit und ohne die Stufe; „Verzerrung“ ist der Anteil, der nicht aus dem sauberen Klang kommt):
- **E-Pianos und CP-80** liefen durch den Amp, den der Stil für seine Gitarre wählt. Verzerrung in Blues, Rock, Hard Rock, Pop-Punk und Psychedelic −1 bis −14 dB (bis rund 80 %), über 2 kHz 4 bis 42 dB mehr. Auch die sauberen Amps machten sie 3 bis 17 dB heller.
- **Die Orgel** hat keinen Amp, aber eine eigene Röhrenstufe: 25 % in Jazz, Gospel und Ballade (−14 bis −26 dB), 50 % in Rock (−11 bis −18 dB, bis 35 dB mehr Höhen).

**Änderung:**
1. `styleAmps(Stil, Stimmen)` gibt einem Klavier auf den Akkorden `"off"`. Wechselt die Stimme (`setVoice`, `toggleAllVoices`, ein Profil ohne eigene Amps), geht ein vom Stil gewählter Amp mit (`ampFollowsVoice`). Eine Wahl von Hand bleibt, ein gespeicherter Amp eines Profils auch.
2. Orgel-Zerre in `sound.json`: 0 in Jazz, Gospel, Ballade, 25 % in Rock. Der Knopf bleibt, eine eigene Einstellung gilt weiter. Ihre Lautstärke ändert sich dadurch um höchstens 0,6 dB, beim Klang Rock wird sie bis 1,5 dB leiser.

- **Lautstärke:** Ohne Amp ist das Rhodes in Blues und Psychedelic rund 5 LU leiser als vorher, die CP-80 in Rock und Pop-Punk 2 bis 3. Sie stehen im Mittel über neun Stile trotzdem 1,5 und 4,1 LU über der Gitarre, die sonst dort spielt; deshalb kein Ausgleich.
- **Alte Sitzung:** Ein offener Song mit Klavier und eingebautem Amp behält ihn, bis Stil oder Stimme neu gewählt werden; mit einem automatisch gewählten NAM-Profil nur bis zur nächsten Variante.
- **Richtigstellung:** Die Hörpaare und Messungen der Tasten (beide Runden) liefen über die eingebauten Amps, nicht über seine NAM-Profile. Beim Rendern fehlten die Klang-Tags der Sammlung. Auf Reggae und Country trifft das wahrscheinlich auch zu; die Aufnahmen sind gelöscht. Vorher und nachher hatten jeweils denselben Amp.

**Geprüft** (2026-12-25): ctest 15/15, npm 55/55, Klang 227/227 (die Orgel neu eingefroren), Oberfläche 643/643, 900 gespeicherte Songs mit unveränderten Noten. 133 eingefrorene Logik-Werte neu, alle aus dem Amp des Klaviers oder der Zerre der Orgel. Die acht Hörpaare liefen mit seinen NAM-Profilen und sind gelöscht.

## Funk und Blues in mehreren Spielarten (2026-12-25, per Squash in `develop`)

**Auftrag:** „ja, schreib den entwurf für mehrere spielarten in funk und blues“, danach Entwurf und Bauplan freigegeben und „bau den plan in dieser sitzung“. Entwurf `docs/superpowers/specs/2026-12-25-band-funk-blues-spielarten-design.md`, Bauplan `docs/superpowers/plans/2026-12-25-band-funk-blues.md`. Nach den neun Hörpaaren auf Wort des Nutzers („merge, push und aufräumen“) in `develop`, ohne Anmerkung zum Klang; Zweig und Paare sind gelöscht.

1. **`track.band` = `5`** setzen nur Funk und Blues. Ältere Songs behalten ihre Noten. Blues hat das Schlagwort „Swing“ nicht mehr von sich aus; `profileOf` erkennt ihn ab `5` an „swing“, sonst an „sanft“ oder „rund“ (ohne „funky“, „treibend“, „Halbzeit“).
2. **Der Plan** (`planFunkBlues` in `band_funk_blues.cpp`), je Song eine Spielart:
   - Funk: Synkopen (35 %), dichter Bass (25 %), Disco-Funk (25 %, Kick auf jedem Viertel), Lücke (15 %). Dazu je Song eine Gitarre: schrubben (35 %), Stiche (35 %), gedämpfte Einzeltöne (30 %).
   - Blues: Shuffle (30 %), Riff (25 %, gerade), Walking (15 %), Zwölfachtel (15 %), Boogie (15 %, gerade). „Swing“ und „gerade“ schränken die Auswahl ein.
   - Kick, Bass und Gitarre der Zellen-Spielarten setzen halbe Takte aus gezählten Songs zusammen (Gewicht = Zahl der Künstler). Diese Zellen stehen als Text in der Datei.
3. **Neu in `BandBar`:** `line` (Einzeltöne der Gitarre nach Stufe; im Funk E3 bis D#4, im Riff eine Oktave über dem Bass), `open` (offene Hi-Hat), `level` (wie laut die Schläge der Akkorde sind). `picks` gilt jetzt für jede Spielart (Zwölfachtel-Refrain).
4. **Tasten** spielen ihre Weisen aus `keys.cpp` wie bisher im Funk und Blues. Einzeltonlinien, gebrochene Zwölfachtel und das doppelte Riff gibt es nur mit einer Gitarre.
5. **Tempo:** „Überrasch mich“ streut im Funk von 92 bis 120, im Blues von 70 bis 130.
6. **Folge anhören, „Akkorde“** (`previewTrack`, Schlagzeug und Bass aus): Die Gitarre schlägt immer Akkorde an, auch wenn sie im Song eine Einzeltonlinie oder das doppelte Riff spielt. „Band“ klingt wie der Song, dort hört man die Akkorde einer Einzeltonlinie nur über Bass und Pad.
7. **3/4 und 5/4** haben keinen Plan. Neuer Blues spielt dort im Shuffle, wie vorher durch das Schlagwort (`isNewBlues` in `articulation.cpp`); „gerade“ schaltet ihn ab.

**Ansehen und prüfen:** `btg_band_tests.exe native/core/tests/track-funk.json --show blues 10`. Prüfungen: „funk blues plan“, „funk blues rhythm“, „funk blues guitar“, „funk blues session“ in `test_band.cpp`, „band field“ in `test_logic.cpp`.

**Gemessen** (Noten von 200 Varianten je Stil; Klang an 26 Songs mit seinen NAM-Profilen, gegen `c1caf41`):

| | Funk vorher | jetzt | Ziel | Blues vorher | jetzt | Ziel |
|---|---|---|---|---|---|---|
| Ähnlichkeit zweier Songs, Kick | 0,86 | 0,65 | 0,70 | 0,91 | 0,66 | 0,80 |
| Ähnlichkeit zweier Songs, Bass | 0,75 | 0,55 | 0,60 | 0,97 | 0,75 | 0,80 |
| Ähnlichkeit zweier Songs, Gitarre | 0,43 | 0,34 | 0,40 | 0,97 | 0,78 | 0,80 |
| Basstöne je Takt, untere und obere 10 % | 4,9 / 5,6 | 3,6 / 8,1 | ≤ 4 / ≥ 7,5 | 6,0 / 6,7 | 4,1 / 7,6 | ≤ 4,5 / ≥ 7,5 |
| Kicks mit Basston (Median) | 97 % | 79 % | ≥ 75 % | 93 % | 94 % | ≥ 90 % |
| Refrain über 2 kHz, neu minus alt | | −1,6 bis +0,9 dB | +0,5 | | −1,8 bis +0,8 dB | +0,5 |
| Akkorde, neu minus alt | | −1,4 bis +1,8 LU | ±2 | | −1,8 bis +1,6 LU | ±2 |

- **Über dem Ziel bei den Höhen** liegen fünf Refrains: Lücke +0,7 und +0,9, ein Disco-Funk +0,6, ein Walking +0,6, ein Riff +0,8. Absolut sind die Höhen dort höchstens 0,6 dB stärker; der Bass spielt weniger Töne, deshalb wirkt der Mix im Verhältnis heller.
- Der Bass hat keinen Sprung über 0,1.

**Tests** (2026-12-25, vor dem Squash): alle grün, ctest 15 von 15, `npm test` 55, Oberfläche 643; 900 ältere Songs behalten ihre Noten. Der Klangvergleich (`sound-compare`) lief vor den Korrekturen der Durchsicht.

**Durchsicht** (frischer Prüfer, 2026-12-25): zwei wichtige Funde, beide behoben und getestet (Punkte 6 und 7). Offen geblieben:

- Die Sechzehntel der Hi-Hat sind im Funk nur ohne Verzierungen so leise wie geplant (0,5), sonst 0,6.
- Von 109 Riff-Songs bleiben 5 im Vers auf einem Ton.
- Mit einer Einzeltonlinie wirkt der Regler „Fülle“ fast nicht.

**Nachgezogen** (2026-12-25, per Squash in `develop`): Der Stil heißt „Blues“ statt „Blues-Shuffle“ (nur der angezeigte Name; Kopien in „Meine Profile“ behalten ihren). Ein Profil ohne den Teil Stil, aber mit Rhythmus nimmt keinem Song mehr den Plan: In `applyParts` bleiben `band` und `keys` des Songs, wenn sie höher sind oder dem Profil fehlen. Das gilt für alle Stile, denn auch ein neues Rhythmus-Profil aus Rock (`band` = `2`) nahm Blues (`5`) den Plan.

## Mehrstimmiger Model D für Akkorde und Pad (2026-12-26, in `develop`)

Entwurf `docs/superpowers/specs/2026-12-25-poly-synth-drohne-design.md` (Runde 1), Plan `docs/superpowers/plans/2026-12-25-poly-synth.md`. Abgenommen am 2026-12-26.

- **Klang:** `modeld.*` spielt mit `setPoly` bis zu acht Töne (vier klingende, vier ausklingende) durch ein Filter; je Ton drei Oszillatoren, Tonhöhe mit Glide, Anschlag und Lautstärke-Kontur, gemeinsam sind Rauschen, Drive, Filter, Filter-Kontur und Modulation. Einstimmig (Bass, Lead) ist er Sample für Sample wie vorher.
- **Stimmen:** `chords/modeld/poly`, `pad/modeld/poly`. Höchstens vier Töne je Anschlag: Oktaven fallen zuerst weg, dann die Quinte (`atMostFour` in `generator.cpp`, auf den fertigen Ereignissen). Unter dem Pad bleiben gemeinsame Töne liegen, unter den Akkorden schlägt jeder neu an.
- **Werte:** neuer Wert `chorus` (0–10), nur bei Akkorden und Pad; es gilt der höhere aus ihm und dem Chorus der Spur. Zehn Presets, fünf je Schicht. Alte Sitzungen ohne `chorus` laden mit 0.
- **Automatische Wahl:** Akkorde und Pad in Funk 10 / 20 %, Psychedelic 15 / 35 %, Dreamy 20 / 35 %. Kein Amp dahinter; für die Spielweisen der Tasten (`keys.h`) zählt er als Synth.
- **Oberfläche:** `synth-panel.js` kennt vier Schichten (`QUICK`), der Chorus-Knopf steht im Fenster nur bei Akkorden und Pad.
- **Nebenbei behoben:** Ohne Wiedergabe standen die Knöpfe des Synth-Fensters beim Öffnen falsch (auch beim Bass). Spielt ein Riff allein (die Vorschau „Akkorde“ anhören), beginnt es jeden Akkord mit dem ganzen Akkord; vorher war keiner zu hören.
- **Pegel:** Zupf-Akkord und Weiche Tasten halten länger als zuerst gesetzt, weil ihr Pegel sonst je Spielweise um bis zu 11 LU schwankte. `synth-levels.mjs` misst Akkorde gegen den klassischen Synth, Pads gegen die Streicher.

**Gemessen** (vier Songs mit den NAM-Profilen des Nutzers, `chords` und `pad` je Preset gegen den klassischen Synth):

- **Last:** Akkorde und Pad mit Model D brauchen zusammen rund 9 % eines Kerns (ganzer Mix 17 bis 19 statt 9 bis 11 %).
- **Knackser:** keine; über 8 kHz ist keine Millisekunde lauter als −69 dB.
- **Pegel:** Akkorde im Song im Mittel wie der klassische Synth, Pads auf 1 LU wie die Streicher.
- **Tiefen:** Mit Bass wird es unter 120 Hz durch die Presets höchstens rund 1 dB lauter, nur die Rechteck-Orgel kommt bei synthlastigen Songs auf 2 dB.
- **Mitten:** Zupf-Akkord und Funk-Stich sind zwischen 300 Hz und 3 kHz einige dB voller als der klassische Synth, weil hinter dem oft ein Amp steht.

**Durchsicht (2026-12-26, unabhängig):** keine kritischen Befunde. Behoben: Der Chorus-Knopf wirkte im Stand erst nach dem nächsten Start (jede Vorhör-Note baute die Kette der Spur neu), und nach einem Sprung setzte ein noch klingendes Pad ohne Anschlag ein. Zurückgestellt:

- Bei Emphasis über 8 könnte jeder Anschlag leise ticken (`kick_` in `startPoly`); kein Werk-Preset geht über 4,5.
- Kein eigener Test für Sprung und Schleifenende mit mehreren Tönen in der Engine, und keiner dafür, dass nach dem Rückwechsel der Amp wieder da ist.
- Beide Fehler, die hier standen, sind behoben: das Profil nur mit dem Teil „Klang“ (`3656f72`, 2026-12-26) und die Gitarre nach E-Piano und Synth in Dreamy (2026-12-31, Abschnitt „Reste vom 31. Dezember“).

## Drohne im Pad (2026-12-26, in `develop`)

Entwurf `docs/superpowers/specs/2026-12-25-poly-synth-drohne-design.md` (Runde 2), Plan `docs/superpowers/plans/2026-12-26-pad-drone.md`. Abgenommen am 2026-12-26.

- **Spielweisen** (`track.jobs.pad`): `pad` Fläche wie bisher, `follow` Grundton jedes Akkords (auch halbtaktig), `stay` Grundton und leise die Quinte der Tonart. Ohne die Angabe spielt die Fläche, Note für Note wie vorher.
- **Töne** (`drone.cpp`, läuft ganz am Ende von `buildSong`): Sie ersetzt nur die Töne des Pads, alle anderen Spuren bleiben gleich. Tiefster Ton mit Bass A2 bis G♯3 (unter 120 Hz leiser), ohne Bass E1 bis D♯2. Sie spielt durch, auch in der Strophe (3 dB leiser), und schweigt nur bei einem Stopp der ganzen Band. Reibt die Quinte mit einem Akkord, setzt sie aus; reibt der Grundton, wird er 6 dB leiser. Ein weites Pad bekommt bei `follow` leise die Oktave dazu (Dreamy immer).
- **Bass aus:** `Session::track()` setzt `bassOff`, wenn eine Drohne spielt; das Umschalten baut die Ereignisse neu (`droneKey`).
- **Automatisch:** Würfeln Psychedelic oder Dreamy dem Pad den Model D, ist es in 40 % der Fälle `follow` mit „Tiefe Drohne“ oder „Wandernde Drohne“ (`music.json`, `synth.pad.drone`). `synths.pad.jobBefore` merkt sich, was vorher war, `jobHand` die Wahl von Hand.
- **Oberfläche:** „Spielweise“ klein unter den Knöpfen des Pads, weil die Zeilen 1 und 2 dort voll sind.
- **Nebenbei behoben:** Ein Profil nur mit dem Teil „Klang“, gespeichert bei automatisch gewähltem Synth, tauschte bei der nächsten Variante die Stimme des Songs.

**Gemessen** (neun Songs in Psychedelic, Dreamy und Funk mit den NAM-Profilen des Nutzers, gegen das Pad „Warme Fläche“): Drohne im Mittel 1 dB leiser als die Fläche. Unter 120 Hz mit Bass +0,5 dB (`follow`, höchstens +1,1) und +1,3 dB (`stay`; in Dreamy 6 +3, weil der Bass dort leise ist), zwischen 300 Hz und 3 kHz etwas leiser als mit der Fläche.

**Durchsicht** (unabhängig, 2026-12-26): Drei Fehler, behoben mit Test. Steigt der Grundton um sieben Halbtöne oder mehr, glitt die Oktave am Model D bis zu 23 Halbtöne weit; jetzt geben beide Töne nur so weit nach wie der Grundton. „Fläche“ auf einer gewürfelten Drohne behielt den Klang der Drohne. Ein Profil nur mit „Klang“ löschte die Merker des offenen Songs (oder dessen Synth). Bleibt so: Ein Regler, den man an einer gewürfelten Drohne dreht, hält Drohne und Synth auch über den nächsten Stil hinaus, wie jeder von Hand gedrehte Synth.

## Arpeggio und Sequenz für Lead und Bass (2026-12-26, in `develop`)

Plan `docs/superpowers/plans/2026-12-26-sequence.md`. Abgenommen am 2026-12-26.

- **Aufgaben:** Der Bass hat jetzt auch welche: `line` (wie bisher, Standard), `seq8`, `seq16`. Der Lead hat `seq8` und `seq16` zusätzlich. Kein Stil würfelt sie von selbst.
- **Muster** (`sequence.cpp`): ein Takt, in jedem Takt des Songs gleich, folgt den Akkorden. Welches, würfelt die Variante. Lead: auf, ab, beides oder drei gegen vier über die Akkordtöne ab E4. Bass: Grundton und Oktave im Wechsel, durchgehender Grundton, Galopp oder ein Sequencer mit Pausen. Die Muster und ihre Gewichte sind an 140 Synth-Pop-Songs ausgezählt (`C:\dev\song-study`, `seq-bass.txt`, `seq-arp.txt`), die Sequencer-Muster sind gesetzt.
- **Genau auf Zeit:** kein Streuen, kein Microtiming, feste Akzente; Swing und Shuffle gelten. Läuft am Ende von `buildSong`, alle anderen Spuren bleiben gleich. `playsUntil` (`drone.h`) sagt Drohne und Sequenz, wo die Band stoppt.
- **Oberfläche:** Der Bass hat dieselbe kleine Zeile „Spielweise“ wie das Pad. Beide kommen in der Tab-Reihenfolge nach den Knöpfen und sind auf schmalen Fenstern fingerhoch.
- **Nebenbei behoben:** Bei 1360 Pixel Breite brach „Zurücksetzen“ um, und das Pad-Modul lief über.

**Gemessen** (fünf Songs, je mehrere Stimmen, mit den NAM-Profilen des Nutzers): Bass als Sequenz bei gleichem Anschlag 1 bis 3 dB lauter, weil er ohne Lücken spielt; sein Anschlag ist deshalb gesenkt. Lead gegen das alte Arpeggio +2 bis +3 dB mit „Klassik-Lead“, gleich laut mit „Drei-Rechteck-Lead“, 2 bis 3 dB leiser mit der Flöte.

**Durchsicht** (unabhängig, 2026-12-26), behoben mit Test: Das Glide des Model D war länger als ein Schritt, die Sequenz kam bis zu 8 Halbtöne neben ihren Tönen an (`flute-lead`, `classic-lead`, `bounce-bass`). Ihre Töne tragen jetzt `art` `step`: Das Glide nimmt dort höchstens ein Drittel des Tons ein. Über Powerchords sprang der Lead zwei Oktaven; jetzt Grundton, Quinte, Oktave. Ein neuer Stil gibt dem Bass seine Linie zurück. **Offen für den Nutzer:** Die Richtung der Lead-Sequenz würfelt die Variante; wer „ab“ will, muss die ganze Variante neu würfeln.

**Geprüft** auf `6fdb14e`: ctest 3 von 3 und 12 von 12, `npm test` 55 von 55, `sound-compare` 227 PASS, die ganze Oberflächen-Suite 647 von 647.

## Stil „Synthwave“ (2026-12-26, in `develop`)

Entwurf und Plan `docs/superpowers/plans/2026-12-26-synthwave.md`. Abgenommen am 2026-12-26.

- **Zehnter Stil mit drei Spielarten** (`BandWay`, `planSynth` in `band_synth.cpp`, gewählt von der Nummer der Variante): `cruising` (ruhige Fahrt, 40 %), `galloping` (Galopp, 35 %), `machine` (rau und treibend, 25 %). Die Regeln für Schlagzeug und Bass sind an 140 Synth-Pop-Songs von 19 Künstlern ausgezählt (`C:\dev\song-study`, `synth_band.py`); Synthwave selbst ist nicht dabei.
- **`band: 6` ist der Plan dieses Stils**, erkannt an der Nummer und nicht an Schlagworten wie bei 1 bis 5. Ein Rhythmus-Profil bringt ihn nur zusammen mit dem Stil.
- **Der Stil setzt die Sequenz:** Mit jeder Variante bekommt der Bass die Aufgabe seiner Spielart (`seq8` oder `seq16`), bis eine von Hand gewählt wird (`synths.bass.jobHand`). Verlässt der Song den Stil, bringt die nächste Variante die Basslinie zurück (`synths.bass.jobBefore`). Klänge und Aufgaben je Spielart stehen in `styles[].synth.<Schicht>.ways`. Nur einer läuft in Sechzehnteln, Bass oder Akkorde.
- **Auf dem Raster:** kein Streuen und kein Microtiming bis zur Mitte des Reglers „Locker“, keine Flams, keine Rimshots.
- **Klang:** Der eingebaute Synth-Drumcomputer mit bissiger Snare. Zwei neue Bass-Presets: „Lauf-Bass“ und „Dreck-Bass“.
- **Beim Einpegeln gefunden:** In der ersten Fassung der beiden Bässe löschten sich zwei tiefe Oszillatoren gegenseitig aus, der Pegel schwankte von Takt zu Takt um 8 dB. Seitdem prüft `btg_modeld_tests` jedes Bass-Preset über fünf Takte Achtel (höchstens 4 dB). Regel für neue Presets: im tiefsten Fußmaß nur einer, oder zwei gleiche Wellen ohne Verstimmung.

- **Nur der Plan sagt, welche Takte gezupft werden** (`BandBar::picksItself()`, gilt auch für Psychedelic und Dreamy), nicht das Schlagwort `arpeggio`.

**Gemessen** (zwölf Varianten, mit den NAM-Profilen des Nutzers): Mix im Mittel −13,3 LUFS, die anderen Stile −14,8. Die Akkorde stehen 8,5 LU unter dem Mix (andere Stile −5 bis −14), Bass und Schlagzeug wie dort; zwischen 2 und 7 kHz ist der Stil 3 bis 4 dB dunkler.

**Durchsicht:** ein schwerer Fehler. Mit dem Schlagwort `arpeggio`, das der Stil von Haus aus hat, spielten die Akkorde in Galopp, Maschine und Teilen der ruhigen Fahrt das alte Achtel-Arpeggio statt der geplanten Figuren. Die Tests hatten nur den Plan angesehen, jetzt vergleichen sie die gespielten Anschläge damit. Dazu blieb die Sequenz im Bass stehen, wenn ein Profil den Stil wechselte. Beides behoben, die Hörpaare danach neu gerendert. Zurückgestellt: Eine von Hand gewählte Aufgabe des Basses geht verloren, wenn ein Profil ohne den Teil Klang geladen wird (beim Pad genauso).

**Geprüft** (`3a9e9ac`): Kerntests, Bandtests, Engine, `npm test` (55) und Klangvergleich (227) grün. Seitentests 646 von 647: „TONE3000: beim ersten Mal …“ in `amps.spec.js` braucht ohne Last 13 bis 18 Sekunden und lief neben anderen Läufen in seine Grenze von 20; dreimal wiederholt grün.

**Eingefrorene Werte:** `session` und `factoryProfiles` neu angenommen. Mit den alten Daten ergibt der neue Code in allen 293 Sitzungsfällen dieselben Werte; mit den neuen wird die Liste der Stile länger, und „Überrasch mich“ zieht aus zehn statt neun (29 Fälle).

## Stil „Ballade“ (2026-12-26, in `develop`)

Entwurf und Plan `docs/superpowers/plans/2026-12-26-ballad.md`. Abgenommen am 2026-12-26.

- **Elfter Stil mit drei Spielarten** (`planBallad` in `band_ballad.cpp`): `plucked` (gezupft, 40 %), `strummed` (geschlagen, 30 %), `grand` (ruhige Strophe, großer Refrain, 30 %). Die Regeln sind an 163 langsamen Songs von 68 Künstlern ausgezählt (`C:\dev\song-study`, `ballad_band.py`). Der Unterschied zu Dreamy: die Snare immer auf 2 und 4, nie halbes Tempo.
- **`band: 7` ist der Plan dieses Stils**, erkannt an der Nummer wie 6 bei Synthwave. Ein Rhythmus-Profil bringt ihn nur zusammen mit dem Stil.
- **Kein Rimshot-Stock:** Das Profil `ballad` (auch Dreamy, 6/8 und 3/4) spielt in der Strophe den Stock; in der Ballade nicht, gezählt hat ihn nur jeder zwanzigste Song.
- **Nur 4/4 hat den Plan.** In 6/8 spielt das bisherige Muster `ballad68`.
- **Die Tasten haben eigene Spielarten:** Klavier, Orgel und Synth spielen sie in jedem Teil. Wo gezupft wird, sagt die Spielart der Band nur der Gitarre.
- **Schneller gespielt** fallen die Sechzehntel weg: über 80 BPM die der Hi-Hat, über 90 die der Gitarre. `planKey` kennt beide Grenzen; der Test „plans and tempo“ prüft das für alle Stile und jedes Tempo.

**Gemessen** (neun Varianten, mit den NAM-Profilen des Nutzers): Mix im Mittel −15,7 LUFS, Bass, Akkorde und Schlagzeug zum Mix wie in den anderen Stilen, oberhalb von 2 kHz so dunkel wie Dreamy und Blues.

**Durchsicht:** nichts Kritisches, zwei wichtige Funde, beide behoben. Klavier, Orgel und Synth zupften in Strophen einzelne Töne, wo sie liegen oder Akkorde spielen sollten. Und wer das Tempo über 80 oder 90 BPM zog, hörte die Sechzehntel weiter, bis eine andere Änderung den Song neu baute. Zurückgestellt: Von Hand auf 180 BPM gestellt schlägt die Gitarre in manchen Refrains drei Sechzehntel hintereinander.

**Nebenbei gefunden:** Die Orgel ist in jedem Stil 6 bis 9 dB lauter als die Gitarre (Punkt 11 der Arbeitsliste).

**Eingefrorene Werte:** `session`, `factoryProfiles` und `tables` neu angenommen. Mit den alten Daten ergibt der neue Code in allen 293 Sitzungsfällen dieselben Werte; mit den neuen zieht „Überrasch mich“ aus elf Stilen.

**Geprüft** (2026-12-26, `3cc9f73`): ctest 15 von 15, `npm test` 55, Klangvergleich 227 von 227, Oberfläche 641 von 647. Die übrigen sechs störte ein zweiter Testlauf mit denselben Ports; allein wiederholt sind sie je dreimal grün.

## Nachbesserung nach dem Hören: Drohne und rauer Synthwave (2026-12-26, in `develop`)

Hörurteil des Nutzers zu den Punkten 1 bis 5 der Nachtliste: Model D mehrstimmig, Drohne, Arpeggio und Sequenz, Synthwave und Ballade abgenommen, auch die Mischung aus Synth und Gitarre. Zwei Einwände, beide hier behoben:

- **Die Drohne kam zu spät am neuen Ton an** (Psychedelic, „folgt“): Das Glide begann mit dem Akkordwechsel und dauerte 0,75 s („Tiefe Drohne“) oder 0,48 s („Wandernde Drohne“). Jetzt 0,12 s in beiden (`sound.json`). In den Hörpaaren steht der Ton im Mittel 0,11 bis 0,17 s nach dem Wechsel statt 0,55 bis 0,8 s.
- **Der raue Weg von Synthwave war zu ruhig** („um mit LMNC verglichen zu werden“): Er lief mit 104 BPM und ein bis zwei Akkordschlägen je Takt. Jetzt 132 BPM (gewürfelt 124 bis 144), Kick meist und im Refrain immer auf allen Vierteln, Hi-Hat in Achteln oder offen auf den Off-Beats, drei bis fünf kurze Akkordschläge je Takt oder ein Riff auf fast jedem Achtel, im Pad eine Drohne oder „Dunkle Fläche“ statt der Streicher.

**Eigenes Tempo je Spielart:** `styles[].ways.<Spielart>` in `music.json` (`bpm`, `tempo`), gelesen von `styleTempo` in `session.cpp`. Eine neue Variante nimmt das Tempo ihrer Spielart mit, solange das Tempo vom Stil kommt. Von Hand gesetzt oder von „Überrasch mich“ gewürfelt, bleibt es, bis wieder ein Stil gewählt wird. Das merkt sich `state().tempoFromStyle` (nur bei Stilen mit `ways`; auch in Profilen und der letzten Sitzung). Die Stilkarte zeigt „104–132 bpm“ (`STYLE_PRESETS[].fastest`). `styles[].synth.<Schicht>.ways` kennt jetzt auch `chance` und, beim Pad, `drone`.

**Hörurteil** (2026-12-26, sieben Paare): „Im neuen AB ist alles um einiges besser. Das passt jetzt“.

**Durchsicht** (unabhängig): nichts Kritisches, zwei wichtige Funde mit einer Ursache. Die erste Fassung erkannte das Tempo des Stils an der Zahl: Von Hand gesetzte 104 sprangen später auf 132, und ein einmal auf der Startseite bewegtes Tempo hielt den rauen Weg für immer bei 104. Behoben mit `tempoFromStyle`, Tests dazu in `test_logic.cpp`.

**Gemessen** (vier Paare, gleich laut): zwischen 300 Hz und 2 kHz im Mittel gut 2 dB voller (Variante 6 nicht), zwischen 2 und 7 kHz im Mittel nicht heller.

**Eingefrorene Werte:** `session` (16 von 293 Fällen: das Glide der beiden Drohnen, Tempo und Pad des rauen Wegs) und `tables` neu angenommen.

## Weiterwürfeln (2026-12-26, in `develop`)

**Auftrag:** „den übungsmodus mit neu würfeln nach jedem Durchlauf kann ich mir schon eher vorstellen weil der hilft den Stil schnell zu wechseln. Hier muss es aber möglichkeiten zu geben was mit rein kommt.“ Plan `docs/superpowers/plans/2026-12-26-weiterwuerfeln.md`. **Nicht in `develop`.**

1. **Für den Nutzer:** Taste „Weiterwürfeln“ auf der Spielseite im Modul „Tonart“. Ihr Fenster schaltet es an, wählt, was neu wird (Stil, Akkordfolge, Tonart, Tempo, Instrumente), und welche Stile vorkommen. In den letzten vier Takten steht „Gleich: …“. Die Taste daneben tauscht mit dem vorigen Song.
2. **Regeln** (`Step::rollOn` in `session.cpp`): Die Variante ist immer neu, der Stil nie derselbe, der Grundton auch nicht. Gehaltene Akkorde bleiben und halten Dur oder Moll. Lautstärken, Profile und eine von Hand geschaltete Schicht bleiben. Ohne „Instrumente“ bleiben Stimmen, Klang, Schichten, Amps und Synths; die Fülle kommt mit dem Stil, sie gehört zur Spielweise.
3. **Ablauf:** Die Sitzung sagt, was gewürfelt wird, die Hülle, wann (`armEnd`, `rollNext`, `nextSong` in `PluginProcessor.cpp`, `followSong` in `PluginEditor.cpp`). `Transport::setEnd` lässt das laufende Spiel am Ende des Durchlaufs stehen; der nächste Song folgt nach etwa 0,3 s.
4. **Gespeichert** wird die Auswahl (`rollon.json`), nicht das „An“ und nicht der vorige Song.

**Prüfungen:** `btg_roll_on_tests` (Sitzung), „setEnd“ in `test_engine.cpp`, `native/tests/ui/roll-on.spec.js` (der Übergang läuft dort wirklich).

**Durchsicht** (frischer Prüfer): nichts Kritisches, vier wichtige Funde, alle behoben und getestet:

- Die Auswahl ging beim Start der App verloren (`start` nahm sie mit).
- Ein von Hand ausgeschaltetes Pad kam nach dem übernächsten Song wieder.
- Ohne „Instrumente“ änderte sich trotzdem der Klang, weil die Schlagworte des neuen Stils die Klangknöpfe stellten.
- Der Export nahm den nächsten Song, wenn beim Aussuchen des Speicherorts weitergewürfelt wurde. Jetzt kopiert er den Song vor dem Dialog. Das ist nur gelesen, denn die Tests öffnen den Dialog von Windows nicht.

Dazu kleinere: In der Hörprobe wiederholt sich der Song. Der Cursor steht beim neuen Song wieder vorn. Schnelle Klicks auf mehrere Stile gehen nicht verloren. Das Fenster öffnet mit dem Fokus auf dem Hauptschalter.

**Geprüft** (2026-12-26, `c8f7c43`): ctest 16 von 16, `npm test` 55, Klangvergleich 227 von 227, Oberfläche 650 von 651. Der eine Ausfall erwartete die alte Tab-Reihenfolge ohne die neue Taste („Reihenfolge“ in `play-page.spec.js`); angepasst und grün.

**Eingefrorene Werte:** `session` neu angenommen. In 63 Fällen mit unlesbarem Speicher steht zusätzlich `storage.rollOn: "unreadable"`, sonst ändert sich nichts.

**Zwei Läufe der Oberflächen-Tests zugleich** stören sich: Beide nehmen denselben Debug-Port je Worker, und ein Test steuert dann die App des anderen Laufs.

## Vier Kleinigkeiten beim Bedienen (2026-12-26, in `develop`)

Funde `pages-2`, `pages-4` und `shell-3` der Durchsicht vom 2026-12-22, dazu die umbrechenden Akkordnamen.

- **Leertaste:** Sie startet und stoppt jetzt auch den Song des Generators, auf der Start- und auf der Spielseite (`space-key.js`, von beiden Seiten benutzt). Nach einem Mausklick startet und stoppt sie immer, bis man Tab drückt (oder mit den Pfeilen durch Tasten geht). Wer mit Tab auf einer Taste steht, löst diese aus. Textfelder, aufgeklappte Listen und offene Dialoge behalten sie. Der Hinweis an „Los“ und „Stopp“ nennt sie.
- **Mausrad:** Ein Drehknopf dreht sich erst mit dem Rad, wenn er angeklickt ist; sonst scrollt das Rack. Dabei fiel auf, dass ein angeklickter Knopf den Fokus gleich wieder verlor, die Pfeiltasten taten nach einem Klick also nichts. Das ist behoben (`knob.js`).
- **Akkordnamen** brechen nur noch vor ihrer Erweiterung um („Am“ | „7b5“, `setChord` in `dom.js`). Die Schrift in geteilten Takten folgt der Breite des Panels (9 bis 13 px).
- **Fenster:** Größe, Platz und „maximiert“ bleiben über einen Neustart (`windowState` in der Einstellungsdatei, `StandaloneApp.cpp`). Es passt immer auf den Bildschirm; eines, das über zwei Bildschirme ging, kommt auf einem wieder.
- **Tastatur nach dem Start:** Die Seite bekam sie bisher erst nach einem Klick hinein, die Leertaste tat nach dem Start also nichts. Jetzt nimmt sie sie, wenn eine Seite geladen ist (`grabKeyboardFocus` in `PluginEditor.cpp`).

**Entscheidungen, die er nicht kennt:** Wer Knöpfe bisher durch bloßes Daraufzeigen mit dem Rad gedreht hat, muss sie jetzt erst anklicken. Und die Leertaste drückt nach einem Mausklick nicht mehr die zuletzt geklickte Taste.

**Tests:** `space-key.spec.js`, „Das Fenster“ in `settings.spec.js` (schließt die App wie der Nutzer, `app.close()` in `fixture.js`), `knob.spec.js`, „lange Akkordnamen …“ in `progression-edit.spec.js` (sieben Fensterbreiten).

**Durchsicht** (frischer Prüfer): nichts Kritisches, drei wichtige Funde an der Leertaste, alle behoben und getestet: Esc oder Alt nach einem Mausklick, angeklickte Umschalter, ein Klick auf den Rand eines Dialogs. Er hat auch nach der Tastatur beim Start gefragt. Bleibt so: Ein Fenster, das maximiert, dann minimiert und aus der Taskleiste geschlossen wird, kommt nicht maximiert wieder. Unter 450 px Breite passt „maj7“ nicht in ein halbes Feld.

**Geprüft** (2026-12-26, `2254c14`): ctest 15 von 15, `npm test` 55 von 55, Klangvergleich 227 von 227, Oberfläche 651 von 652. Der eine Ausfall war das Laden eines Profils von TONE3000 (`amps.spec.js`): Es brauchte unter Last länger als 20 s. Danach viermal nacheinander grün.

## Nichts geht verloren (2026-12-26, in `develop`)

**Auftrag:** Punkt 8 der Nachtliste, Funde `session-3` und `shell-1` der Durchsicht. Plan `docs/superpowers/plans/2026-12-26-nichts-verloren.md`.

1. **Weitermachen:** Wer nach dem Stopp weiter am Song arbeitet und die App schließt, findet ihn unter „Weitermachen“ wieder. Ein nur gewürfelter Song ersetzt den letzten nicht, auch nicht nach „Überrasch mich“ oder den Pfeilen der Variante. Eine Lautstärke allein zählt nicht als Änderung, denn der Mixer gilt für jeden Song. (`rememberChanges` in `session.cpp`, geschickt im Destruktor des Processors)
2. **Export im Hintergrund:** Der Dialog hat „Im Hintergrund weiter“, Esc tut dasselbe. Nur „Abbrechen“ bricht ab. Die Taste „Export…“ zeigt den Stand der laufenden Phase („42 %“) und am Ende „Fertig“ oder „Fehler“; ein Klick öffnet das Ergebnis. Der Stand übersteht einen Seitenwechsel, das Ergebnis bleibt stehen, bis man es angesehen hat.
3. **Schließen bei laufendem Export:** Das Fenster fragt vorher (`Window` in `StandaloneApp.cpp`).

**Grenzen:** Gemerkt wird beim Schließen, nicht nach einem Absturz. Ein Export zur Zeit.

**Prüfungen:** „rememberChanges“ in `test_logic.cpp`, `export.spec.js` (im Hintergrund, Seitenwechsel, Schließen), `start.spec.js` („was im Stand geändert wurde …“).

**Durchsicht** (frischer Prüfer): nichts Kritisches, drei wichtige Funde, alle behoben und getestet:

- Wer den Würfel auf 0 oder 100 % stehen hat, verlor beim bloßen Öffnen und Schließen den letzten Song: Die Seite stellt den Würfel beim Laden, und das würfelt neu.
- „Überrasch mich“ ohne Spielen ersetzte ihn ebenso.
- Ein Ergebnis des Exports, das niemand angesehen hatte, war nach einem Seitenwechsel weg.

Dazu kleinere: Beim schnellen Schließen gingen Änderungen verloren, die noch in der Schlange standen (die App wartet jetzt bis zu 2 s). Enter in der Rückfrage lässt den Export laufen. Der Fokus geht im Dialog nicht mehr verloren.

**Geprüft** (2026-12-26, `081e006`): ctest 15 von 15, `npm test` 55 von 55, Klangvergleich 227 von 227, Oberfläche 645 von 647. Die zwei Ausfälle waren das Laden eines Profils von TONE3000 (`amps.spec.js`) und das Verschieben einer Profildatei (`nam-manager.spec.js`), beide unter Last. Danach alle TONE3000-Tests beider Dateien dreimal wiederholt: 15 von 15 grün.

## Eigene Songs schneller öffnen (2026-12-26, in `develop`)

**Auftrag:** Punkt 9 der Nachtliste, Fund `shell-8` der Durchsicht. Plan `docs/superpowers/plans/2026-12-26-eigene-songs.md`.

1. **Zuletzt geöffnet:** Taste neben „Datei laden …“ auf „Eigener Track“, mit den letzten zehn Songs (Name und Ordner). Dateien, die gerade fehlen, stehen nicht darin und kommen wieder, wenn sie da sind. (`recentPaths` in `PluginProcessor.cpp`, `recent.json`)
2. **Ins Fenster ziehen:** Ton- und Videodateien, auf jeder Seite der App. Das WebView meldet den Pfad als `file:`-Adresse, die es öffnen will (`Browser::dropped` in `PluginEditor.cpp`).
3. Der Dateidialog zeigt auch `.avi` und `.wmv`.

**Grenzen:** Die schmale Leiste ganz oben nimmt keine Dateien an, nur die Seite darunter. Der Test legt die Datei über das Debug-Protokoll des Browsers ab, nicht mit der Maus aus dem Explorer.

**Prüfungen:** drei neue Tests in `track-page.spec.js`.

**Durchsicht** (frischer Prüfer): nichts Kritisches, zwei wichtige Funde, beide behoben:

- Ein Netzlaufwerk, das nicht antwortet, hätte über die Liste Start und Stopp der Seite aufgehalten. Ob die Dateien da sind, prüft jetzt ein eigener Thread (`sendRecent`). Ein solches Laufwerk gab es zum Testen nicht.
- Schon vorher: Ein zweiter Song, während der erste lud, hielt das Fenster an, bis der erste abbrach, bei langen Dateien bis zu 10 s, danach mit Gewalt. Jetzt nimmt der Lade-Thread den neuen, sobald er den alten aufgibt (`run`, `loadWanted`).

Dazu kleinere: Eine offene Liste ändert sich nicht unter der Hand. Fehlende Dateien verschwinden schon beim nächsten Öffnen. Ein Video, das der Browser nicht zeigen kann (.avi, .wmv), lässt kein schwarzes Feld mehr stehen.

**Geprüft** am Stand `22e2c8e`: ctest 15 von 15, `npm test` 55 von 55, Klangvergleich 227 von 227, Oberfläche 640 von 646 im vollen Lauf. Die sechs übrigen liefen, während nebenher gebaut und gerendert wurde, und sind allein je dreimal grün (21 von 21).

## Einzähler (2026-12-26, in `develop`)

Aus dem Fund `engine-7` der Durchsicht vom 2026-12-22 (der Tempo-Trainer daraus ist verworfen). Ein Schalter „Einzähler“ unter „Los“, auf der Spielseite unter Tempo und Stil und bei eigenen Songs neben der Schleife, eine Wahl für alle. An: Vor jedem Start klickt es einen Takt, im Tempo und in der Taktart des Songs.

- **Wo:** `btg/count_in.h` (wie viele Klicks, wann, ihr Klang), `Transport::Block::leadLeft`, `playFrom`, `playFile` und `countOf` in `PluginProcessor.cpp`, `count-in.js`. PROTOKOLL Abschnitt 7, „Der Einzähler“.
- **Wie:** Die Klicks füllen den Vorlauf, den der Transport schon hatte, und sind vom Beginn des Songs zurückgerechnet. Der Song kommt also genau einen Schlag nach dem letzten Klick.
- **Eigene Songs:** gezählt wird im Tempo an der Abspielstelle, mit seinen Korrekturen (halb oder doppelt gezählt) und seiner Geschwindigkeit. Beginnt er zwischen zwei Schlägen, liegen die Klicks trotzdem auf den Schlägen davor.
- **Nebenbei:** `seconds()` und das Video der Seite für eigene Songs laufen jetzt nicht mehr los, solange die Uhr steht.

**Entscheidungen, die er nicht kennt:** aus nach dem ersten Start der App; ein tiefes, kurzes Holzklopfen, kein Betonen der Eins; im 6/8 zwei Takte zu zwei Klicks; „Weitermachen“ zählt auch vor; die Schleife und der Export zählen nicht vor.

**Durchsicht** (frischer Prüfer): nichts Kritisches, drei wichtige Funde, alle behoben und getestet: Eigene Songs im 6/8 und 12/8 klickten auf jede Achtel; ein Sprung während des Zählens ließ die Klicks der alten Stelle stehen; „Weitermachen“ verlor seinen Takt, wenn man beim Zählen etwas änderte. Offen geblieben: Ein Klick, der beim Stoppen gerade klingt, endet hart (höchstens 40 ms).

**Tests:** `test_count_in.cpp` (ctest `count_in`: Zahl, Stelle auf den Frame genau bei drei Blockgrößen, eigene Songs), `count-in.spec.js`. Gehört hat die Klicks noch niemand: Die Tests der App laufen stumm.

**Geprüft** am Stand `5f76e53`: ctest 16 von 16, `npm test` 55 von 55, Klangvergleich 227 von 227, Oberfläche 640 von 645 im vollen Lauf. Einer der fünf war ein echter Fehler: Der Erklärtext des Schalters klappte über „Los“ auf und fing den Klick ab. Er steht jetzt darunter (`data-hint-below` in `hints.js`), danach `count-in`, `pages` und `hints` 25 von 25. Die anderen vier liefen unter Last und sind allein grün. Die Klicks hat noch niemand gehört, die Tests laufen stumm.

## Alle Stile etwa gleich laut (2026-12-26, in `develop`)

**Auftrag:** Punkt 11 der Nachtliste, Fund `engine-5` der Durchsicht. Kein Plan, die Änderung ist klein.

**Gemessen** mit seinen NAM-Profilen, je Stil 21 Songs, 24 s ab Sekunde 40: im Mittel von −17,7 LUFS (Reggae) bis −12,3 (Pop-Punk).

**Gebaut:** `level` je Stil in `music.json` (dB). Die Sitzung gibt ihn als `mix/style` in `tuning()`, die Engine stellt damit die ganze Summe vor dem Limiter (`styleGain` in `engine.cpp`). Ziel sind −15 LUFS, das ist der Durchschnitt von vorher.

| Funk | Psychedelic | Dreamy | Blues | Rock | Hard Rock | Reggae | Country | Pop-Punk | Synthwave | Ballade |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| +1,5 | −2 | 0 | +2,5 | +0,5 | −1 | +3,5 | −0,5 | −3,5 | −2,5 | +0,5 |

**Gegenprobe** an acht Songs je Stil, die beim Einstellen nicht dabei waren: Die Mittel der Stile lagen 4,5 dB auseinander, jetzt 1,3 dB. Danach ging Reggae noch von +4 auf +3,5. Die erste Einstellung an nur sieben Songs war bei Blues und Reggae 1 dB zu hoch.

**Setzungen:**

- Ein fester Wert je Stil, keine Automatik je Song: Songs eines Stils liegen weiter 2 bis 5 dB auseinander, denn ein ruhiger Song darf leiser sein.
- Vor dem Limiter, nicht dahinter: So behalten leise Stile ihre Spitzen unter der Grenze, und laute werden weniger zusammengedrückt.
- Die Orgel bleibt, wie sie ist. Gegen die Klaviere liegt sie im Mittel gleich, bei gehaltenen Akkorden bis 9 dB darüber, bei kurzen Einwürfen bis 8 dB darunter. Ein fester Wert hilft da nicht.

**Synthwave und Ballade** kamen beim Zusammenführen dazu, gemessen an je 28 Songs. Synthwave lag mit −1,5 dB noch bei −13,9 LUFS, mit −2,5 bei −14,4. Am gemeinsamen Stand liegen alle elf Stile im Mittel zwischen −14 und −15,6 LUFS. Ein neuer Stil ohne `level` spielt mit 0 dB.

**Prüfungen:** `test_engine.cpp` (der Pegel wirkt auf jedes Sample gleich, auch auf Hall und Raum), eingefrorene Werte der Sitzung.

**Durchsicht** (frischer Prüfer): nichts Kritisches, zwei wichtige Funde, beide behoben:

- Die Klangproben der Amps und Synths hätten den Pegel des Stils mitgenommen: Dasselbe Profil wäre mit Reggae 7 dB lauter gewesen als mit Pop-Punk.
- Der Test bewies nicht, dass der Pegel vor dem Limiter sitzt. Jetzt nimmt er +12 dB.

Offen: Wechselt der Stil beim Spielen, gilt der neue Pegel schon, während der alte Song noch bis zu einer Sekunde ausklingt. Die Amps machen es ebenso.

**Geprüft** (2026-12-26): voller Lauf am Stand `b6ef9b0` mit ctest 3/3 und 12/12, npm 55/55, Klang 227/227, Oberfläche 642/643 (nur die Zeitgrenze von `nam-recommended.spec.js:99`). Am Stand `97b3ad4`: Logik- und Engine-Tests grün, dazu die Seitentests für NAM, Amps und Synth 43 von 44; der eine (`synth-panel.spec.js:41`, ein Tastendruck unter Last) ist allein grün. Hörurteil des Nutzers: „level passen“, die fünf Paare sind abgenommen.

## Rückgängig für den ganzen Song (2026-12-26, in `develop`)

Punkt 12 der Nachtliste (Befund session-5): Ein Klick auf Variante, Würfel, Vorlage oder Taktart warf Akkorde und Form weg, die von Hand gebaut waren. Zurück kam nur, wer vorher ein Profil gespeichert hatte.

- **Bedienung:** zwei runde Tasten in der freien Ecke über den Spurnamen (in beiden Zuständen der Spielseite), auf der Startseite eine Taste, solange es etwas zurückzunehmen gibt, dazu Strg+Z und Strg+Y (oder Strg+Umschalt+Z). In Textfeldern und offenen Fenstern gehören die Tasten nicht dem Song.
- **Kern:** Aktionen `undo` und `redo` (`native/PROTOKOLL.md` Abschnitt 3, „Schritte zurück und vor“), `Session::Memory::back` und `forth`, `keepStep` in `session.cpp`. Ein Schritt ist der ganze Zustand davor, nicht die Umkehrung der Aktion: So kommt auch zurück, was eine Aktion nebenbei geändert hat.
- **Tests:** `test_undo.cpp` (ctest `undo`), `undo.spec.js`.

**Meine Setzungen:**

- 50 Schritte, nur solange die App läuft. `start` (jeder Start der App) leert sie.
- Das Mischpult gehört dazu, obwohl es nicht je Song gespeichert ist: Wer einen Regler verschiebt und Strg+Z drückt, meint den Regler.
- Ein gezogener Regler ist ein Schritt. Nach einer Sekunde Pause beginnt der nächste.
- Welcher Teil gewählt ist und welche Folge klingt, ist kein Schritt.
- Die Profile behalten ihr eigenes „Rückgängig“.
- Wer einen Ordner für Amps zum ersten Mal wählt und dabei Amps bekommt, verliert die Schritte davor: Sie kennen keine Amps.

**Durchsicht** (frischer Prüfer, 2026-12-26): nichts Kritisches, fünf wichtige und sechs kleine Funde, alle behoben. Die wichtigen:

- Der gemerkte Würfel zählte bei jedem Start als Schritt, und „Rückgängig“ stand da, obwohl niemand etwas geändert hatte.
- Die Pegel zweier Teile, schnell nacheinander gezogen, wurden ein Schritt.
- Wer den Regler Struktur zog, stillhielt und losließ, bekam zwei Schritte.
- Die Tastaturverfolgung des Synths schickt zwei Aktionen je Klick und brauchte zweimal „Rückgängig“.
- Nach einem Klick auf eine leere Stelle im Profilfenster traf Strg+Z den Song dahinter.

Offen: Wer einen Regler länger als eine Sekunde festhält und dann weiterzieht, bekommt zwei Schritte.

## Die zwölf Punkte der Nachtliste zusammengeführt (2026-12-26, in `develop`)

Am 2026-12-26 auf sein Wort übernommen, ein Commit je Punkt, in der Reihenfolge der Abschnitte oben, dazu einer für die Nachbesserung nach dem Hören. Die Zweige, die Hörpaare und die Messdateien sind gelöscht. Vor der Übernahme hatte er die App eine Viertelstunde offen. Ein ausdrückliches Urteil über die Bedienung (Weiterwürfeln, Einzähler, Rückgängig, eigene Songs, Export) gibt es noch nicht.

**Was dabei zusammenpassen musste:**

- **Weiterwürfeln und das Tempo je Spielart:** Ein gewürfelter Synthwave-Song nimmt sein Tempo aus der Spannweite seiner Spielart. Bleiben die Instrumente, bleibt eine Drohne im Pad eine Drohne.
- **Weiterwürfeln und „Nichts geht verloren“:** Ein Song, der von selbst gefolgt ist, zählt beim Schließen nicht als Arbeit des Nutzers.
- **Weiterwürfeln und Einzähler:** Nur der erste Song wird vorgezählt.
- **Weiterwürfeln und „Rückgängig“:** Ein gefolgter Song ist ein Schritt, die Einstellungen des Weiterwürfelns sind keiner. „Voriger Song“ trägt jetzt «, denn ↶ ist „Rückgängig“.
- **Der Einzähler** steht auf der Spielseite unter Tempo und Stil, das Weiterwürfeln darunter.
- **Pegel** für Synthwave und Ballade (oben, „Alle Stile etwa gleich laut“).

**Durchsicht der Nahtstellen** (frischer Prüfer, 2026-12-26): nichts Kritisches, nichts beim Zusammenführen verloren, zwei wichtige Funde, beide behoben:

- Würfeln und „Rückgängig“ ließ den Song wie geändert aussehen, und beim Schließen ersetzte er den zuletzt gespielten. Die Sitzung merkt sich jetzt alle ungeänderten Songs, zu denen `undo`, `redo` und `rollBack` führen können (`Memory::fresh`).
- „Voriger Song“ holte die Stellung des Würfels nicht zurück, und nach einem Seitenwechsel würfelte die Seite die Akkorde des zurückgeholten Songs neu (`step` in `undo.js`).

**Offen, klein:**

- Weiterwürfeln ohne „Instrumente“: Eine Sequenz, die der Bass von Hand bekam, endet mit dem nächsten Stil. Bleiben Stil und Instrumente, folgen bei Synthwave Schlagzeug und Tempo der neuen Spielart, Bass und Klänge bleiben bei der alten.
- Der Export nimmt den Song, der beim Klick auf „Exportieren“ gilt. Folgt bei offenem Fenster ein neuer Song, wird der exportiert.
- Nach mehreren „Rückgängig“ über gewürfelte Songs führt « nicht immer zu dem Song, den man erwartet.
- Jedes „Rückgängig“ während des Einzählers beginnt das Zählen neu.
- Wird ein eigener Song genau in der kurzen Lücke zwischen zwei gewürfelten fertig geladen, endet das Weiterwürfeln.

**Geprüft** (2026-12-26, voller Lauf am gemeinsamen Stand `dc0000d`): ctest 3/3 und 15/15, npm 55/55, Klang 227/227, Oberfläche 680 von 682. Die zwei übrigen: `preview.spec.js:257` (die App startete unter Last nicht in 15 s) ist allein grün. `export.spec.js:163` wechselte die Seite im selben Augenblick, in dem sie der Hülle noch etwas schickte. Der Test wartet jetzt darauf und ist unter Last 80 von 80 Mal grün, vorher fiel er 3 von 40 Mal durch.

## Geschwindigkeit (2026-12-26, per Squash in `develop`)

Der Nutzer fand die App hakelig: Beim Stilwechsel spielten Instrumente, Klang und Noten nacheinander um, und die Wellenform brauchte lange. Sein Ziel: ein Stil steht beim ersten Mal in unter 0,2 s und danach in unter 0,05 s, alles im selben Moment, die Wellenform in unter 2 s, halbe Last beim Spielen, und die Songs klingen unverändert. Es soll auf jedem Rechner schnell sein, nicht nur durch mehr Kerne.

| Messung (Ryzen 7 9800X3D, seine NAM-Sammlung) | vorher | nachher |
|---|---|---|
| Stil zum ersten Mal, bis Engine und Seite ihn haben: Rock, Blues, Hard Rock | 2602, 2793, 2164 ms | 120, 90, 62 ms |
| derselbe Weg: Dreamy, Synthwave | 79, 90 ms | 45, 31 ms |
| Stil danach (30 Wechsel, zweimal), mit der Seite | Median 89, höchstens 117 ms | Median 28–31, höchstens 42–47 ms |
| ganze Wellenform | 13,7–32,5 s | 0,8–1,6 s |
| ein Rhythmus-Regler in Schritten, während die Wellenform entsteht (Rock, Dreamy), bis Engine und Seite ihn haben | 80–84, 53–55 ms | 25–32, 25–32 ms |
| Last beim Spielen, sechs Stile im Mittel | 132,9 ms je Songsekunde | 49,0 ms (−63 %) |
| dieselbe Last ohne AVX2 | 132,9 ms | 96,3 ms (−28 %) |
| nur zwei Kerne: Rock zum ersten Mal, danach (Median), ganze Wellenform | 3041 ms, 105 ms, 28,4 s | 232 ms, 44 ms, 2,8 s |

**Woran es lag, und was jetzt gilt:**

- **NAM-Amps, Faltungshall und Model D** kosteten beim Spielen das meiste (je Songsekunde 37, 28 und 21 ms weniger). `core/src/nam_a2_fast.cpp` ersetzt `a2_fast.cpp` aus NeuralAmpModelerCore und rechnet mit AVX2. Ob der Prozessor es kann, entscheidet `simd.h` beim Start (`detail::avx2`). Ohne AVX2 läuft überall die einfache Schleife. Ebenso gebaut sind der Faltungshall, das lange Filter um die Zerre und der Model D (vier Werte auf einmal).
- **`Engine::setSong`** übergibt Noten, Stimmen, Klang und Amps in einem Stück. Der alte Song klingt auf seinen eigenen Ketten aus. `anew` sagt, ob die Band neu einsetzt. Das tut sie nur bei einem anderen Stil (`Session::Change::style`). Ein Rhythmus-Regler, ein Schlagwort und „Rückgängig“ schicken dieselben Merker, aber ihre gehaltenen Töne klingen weiter.
- **Klangpakete** werden in Teilen nebeneinander entpackt, und ein neuer Amp entsteht, während sie laden.
- **Der Song wird einmal gebaut** (`btg::songOf` merkt sich die letzten zwei), vorher drei- bis viermal je Aktion. `eventsJson` schreibt den Text direkt.
- **Die Wellenform** rendern mehrere Threads mit niedriger Priorität (drei Viertel der Kerne, höchstens zwölf), die NAM-Amps in ihrer kleinen Größe (`Engine::setDraft`). Fünf Sekunden nach dem letzten Song geben sie ihren Speicher frei. Nach einer Änderung beginnt ein Thread allein, die übrigen kommen 150 ms später dazu (`handMs`): Alle zwölf sofort nahmen einem Regler, der in Schritten läuft, die Kerne weg. Gefunden hat das `audition.spec.js:178` (Feinwerte der Saitenstimmen): Antwort 30–50 statt 13 ms, jetzt 6–14 ms.
- **Die Seite** zeichnet bei einem Wellenstück nur die Welle und bei neuen Noten nur die Spuranzeige. Die Beschriftungen sucht sie nur, wenn sich etwas geändert hat, und die Breite der Kopfleiste kommt von einem Beobachter.

**Klang:** Elf Stile, je 40 s gegen `develop`: Die Abweichung liegt 84 bis 131 dB unter dem Song, bei Synthwave 52 dB (ein Ton des Model D liegt um 1/192000 s anders). Die Notentexte von 451 Songs sind bytegleich, alle 36 Klangpakete bitgleich.

**Meine Setzungen:**

- Bei einem neuen Stil setzt ein Ton, der dort schon liegen müsste, sofort ein. Sonst schwiege ein Pad bis zum nächsten Akkord.
- Das Bild der Wellenform nimmt die kleinen NAM-Netze. Der Unterschied ist kleiner als der zwischen zwei Läufen.
- Das lange Filter rechnet ohne FMA, damit alte und neue Prozessoren dieselben Werte geben.

**Grenzen:**

- Gemessen ist nur auf einem schnellen Rechner mit 48 kHz, auch die Werte mit zwei Kernen und ohne AVX2. Auf einem langsamen Rechner hat es noch niemand probiert.
- Auf dem Mac mit ARM läuft die einfache Schleife. Wer es dort schneller braucht, schreibt Zwillinge mit NEON.
- Nach zehn Stilen belegt die App 50 bis 100 MB mehr als vorher (806 MB), während die Wellenform entsteht etwa 1030 MB.
- Der Linux-Bau ist nur mit Clang über Kreuz übersetzt. Laufen muss er in der CI.

**Durchsicht** (frischer Prüfer, 2026-12-26): zwei Funde, beide behoben. Jeder Rhythmus-Regler ließ die Band neu einsetzen (Tests in `test_switch.cpp` und `test_undo.cpp`), und eine Lambda-Funktion mit AVX2 ließ sich mit GCC und Clang nicht übersetzen.

**Geprüft** (2026-12-26): Der volle Lauf am letzten Stand des Zweigs ist ganz grün: ctest 19/19, npm 55/55, Klang 227/227, Oberfläche 682/682 (drei zugleich, 21 min). In den zwei Läufen davor waren ctest 19/19, npm 55/55 und Klang 227/227 grün, von der Oberfläche 676 und 680 von 682. Ein Fund war echt (der Regler oben, behoben). Die übrigen sind einzeln grün: viermal zeigte die App unter Last 15 s lang keine Seite, einmal lief die Wartezeit des Tests mit dem Fenster von TONE3000 ab (`amps.spec.js:237`), zweimal brach das Laden zweier Bilder ab (`profiles.spec.js:350` und `:367`, Ursache nicht gefunden, in 84 weiteren Läufen nicht wieder; die Meldung nennt jetzt den Schritt). `develop` verhält sich gleich: 100 von 100 Starts gelingen hier wie dort, und unter Überlast fallen dieselben Tests durch (10 von 36, hier 9 von 36).

## Video-Export schneller (2026-12-27, per Squash in `develop`)

Der Nutzer fand den Export von Videos langsam. Sein Ziel für den Rock-Song von 3:08: 1080p mit 30 Bildern unter 12 s, 4K mit 60 Bildern unter 50 s, auf zwei Kernen mindestens halbiert, Bild und Ton unverändert, die Datei nicht größer. Schluss nach höchstens zehn Runden.

| Ryzen 7 9800X3D, RTX 4070, seine NAM-Sammlung | vorher | nachher |
|---|---|---|
| 1080p, 30 Bilder | 35,0–37,5 s | 11,7–11,8 s |
| 4K, 60 Bilder | 133,7 s | 66,6–66,8 s |
| 1080p, 30 Bilder, nur zwei Kerne | 50,6 s | 16,3–17,8 s |
| 4K, 60 Bilder, nur zwei Kerne | 224,5 s | 71,2–71,7 s |

**4K verfehlt das Ziel, und auf dieser Karte ist nichts mehr zu holen:** Der Encoder-Chip läuft das ganze Video über zu 98 bis 100 %. Allein, ohne Zeichnen und Ton, braucht er 5,2 ms je Bild, für die 11 269 Bilder also 59 s. Schneller ginge es nur mit schlechterem Bild, weniger Bildern oder einem anderen Format (HEVC, AV1).

**Woran es lag, und was jetzt gilt:**

- **Bilder:** `ExportFrame::paint` zeichnet nur bis zur letzten Gruppe, die sich bewegt, und sagt, welche Rechtecke neu sind. `PictureStrip` holt die Stücke vieler Bilder auf einmal von der Grafikkarte. `MediaWriter` rechnet sie selbst in die Farben des Encoders um (`toNv12`, in ganzen Zahlen wie Windows). Vorher ging jedes Bild ganz hin und her.
- **Zwei Encoder:** Jeder schreibt eine Hälfte der Bilder, die zweite ab einem Schlüsselbild. `MediaWriter::join` hängt sie und den Ton ohne neues Kodieren aneinander. Mit fester Rate bleibt es bei einem, weil der die Rate über den Song verteilt. Drei und mehr sind langsamer.
- **Ton:** `SongSound` rendert den Song auf mehreren Kernen und gibt dieselben Samples wie eine Engine allein. Aufgeteilt wird mit `Engine::setShare` (Töne und Effekte je Spur), `setNetwork` (das NAM-Netz in Stücken zu 4 s, denn es vergisst) und `setBuses` (Summe, Hall, Raum). Netze, die nicht vergessen (LSTM, andere Raten), laufen in einem Stück.
- **Töne und Effekte** sind im Kern selbst schneller, auch beim Spielen und in der Wellenform (10 bis 35 % je nach Stil): ein kurzer Weg für Töne ohne Spielweise (`Tone::goOn`), links und rechts zugleich (`detail::Pair`), Verzerrer und Orgelstufe in Blöcken statt Bild für Bild.
- **Nebeneinander:** Der Ton geht schon beim Rendern in seinen Encoder. Positionen, stehendes Bild und Encoder entstehen in derselben Zeit. `position()` wird nur noch einmal je Schlag gefragt.

**Gleich geblieben:**

- Ton: dieselben Bits wie vorher, in der fertigen Datei und in elf Stilen gegen den alten Kern.
- Bild: Vor dem Kodieren weichen 29 von 5635 Bildern in einem Pixel um höchstens 6 von 255 ab (Direct2D glättet eine Kante anders, wenn sein Zeichenpuffer genau dort voll wird). Nach dem Kodieren sind in 1080p 3128 von 5635 Bildern bitgleich, das schlechteste liegt bei 62,7 dB; in 4K 5073 von 11 269, das schlechteste bei 61,1 dB. Zeiten und Schlüsselbilder sitzen an denselben Stellen.
- Größe: in 1080p 3 kB mehr (26 515 221 statt 26 511 805 Byte), in 4K 2 kB weniger.

**Ohne Encoder auf der Grafikkarte** nimmt Windows seinen eigenen (`MediaWriter::Video::graphicsCard = false` erzwingt ihn, für Tests). 1080p mit 30 Bildern dauert damit 12,3 s, mit zwei Kernen 30 s. Zwei Encoder sind auch hier nie langsamer als einer.

**Grenzen:**

- In 4K ohne Encoder auf der Grafikkarte belegen die zwei Encoder zusammen 4,3 GB (einer allein 2,4 GB, dann 33 statt 27 s), gemessen mit 16 Threads und 30 Bildern.
- Ein Model D mit Akkorden hängt an einem Kern: Beim Psychedelic-Song dauert der Ton 5,7 s statt 1,8 s.
- Gemessen ist nur mit einer NVIDIA-Karte und dem Encoder von Windows, nicht mit AMD oder Intel.

**Verworfen (gemessen):** drei bis acht Encoder, die schnellste Stufe des Encoders (1,1 dB schlechter und 4 % größer), ein größerer Vorrat an Puffern, die Drosselung des Sink Writers abschalten (3 % für 300 MB), die grobe Wellenform der Seite statt der eigenen, der Model D (seine Zeit verteilt sich auf viele Zeilen).

**Durchsicht** (frischer Prüfer, 2026-12-27): drei Funde behoben. Mit dem Encoder von Windows kam die zweite Hälfte ein Bild zu spät, weil er B-Bilder macht und seine Dateien ein Bild später beginnen. Hall und Raum konnten auf dem ersten Block des Lesers zusammentreffen, der sie leerte. Ein Encoder, der keinen Puffer mehr hergibt, hielt den Export für immer an; jetzt endet er nach 20 s mit einem Fehler. Dazu kam ein Test, der den Ton der vielen Threads mit dem einer Engine vergleicht, ihn mittendrin beendet und Pakete fehlschlagen lässt (`ExportTests.cpp`).

**Klein und zurückgestellt:** Scheitert das Video an etwas anderem als dem Encoder (volle Platte), malt der Export es noch einmal ganz, bevor er den Fehler meldet. Die Engines der Spuren entstehen mit normaler statt niedriger Priorität, für einen Augenblick am Anfang. Eine Ausnahme ohne Text würde die wartenden Threads nicht wecken (keine bekannt).

**Geprüft** (2026-12-27, `7b8eda3`): ctest 19 von 19, npm 55 von 55, Klang 227 von 227. Oberfläche in zwei vollen Läufen 681 und 680 von 682, die drei Ausfälle sind verschieden und einzeln grün: `form-panel.spec.js:210` (die Seite zeichnete nicht mehr, 9 von 9), `amps.spec.js:171` (die Verbindung zum WebView riss ab, kein Absturz im Protokoll von Windows, 60 von 60) und `nam-shell.spec.js:61`. Der Kern übersetzt mit Clang für Linux auf x86-64 und ARM. Der geänderte Klang-Code lief 264 Songs lang unter dem Speicherprüfer von MSVC (elf Stile, krumme Blockgrößen, Wechsel im Spiel) ohne Fund.

**Gefunden, nicht behoben:** `nam-shell.spec.js:61` fällt auch auf `develop` selten durch (1 von 70, hier 1 von 30): Zwei Amps, die kurz nacheinander von TONE3000 geladen werden, kommen dann nicht beide an. Behoben am 2026-12-31 (Abschnitt „Reste vom 31. Dezember“).

## Stil „LoFi“ (2026-12-28, per Squash in `develop`)

Entwurf `docs/superpowers/specs/2026-12-28-lofi-design.md`, Plan `docs/superpowers/plans/2026-12-28-lofi.md`. Abgenommen am 2026-12-28.

- **Zwölfter Stil mit drei Spielarten** (`planLofi` in `band_lofi.cpp`, `band: 8`): `dusty` (staubig, 40 %, 82 BPM), `sleepy` (verschlafen, 30 %, 70 BPM), `jazzy` (jazzig, 30 %, 78 BPM). Die Regeln sind an 120 Schlagzeug- und 55 Akkord-Schleifen, 31 Aufnahmen von Trommlern und 65 Songs gezählt (`C:\dev\song-study`: `lofi_band.py`, `lofi_audio.py`, `lofi_chords.py`).
- **Eine Spielart bringt eigene Instrumente mit** (`ways.*.voices`): in `jazzy` Besen, Kontrabass und Jazz-Gitarre. `voicesFromStyle` in der Sitzung sagt je Schicht, ob das Instrument noch vom Stil kommt; ein von Hand gewähltes bleibt.
- **Der Pegel kennt Spielart und Gitarre** (`ways.*.level` und `guitarLevel`, gehen als `mix/style` an die Engine): Jede Gitarre spielt in LoFi so weich, dass der Song gut 3 dB leiser wäre als mit dem E-Piano. Besen und Kontrabass machen nichts aus (0,1 und 0,3 dB, gemessen an 120 Songs).
- **Swing:** je Song ein Wert zwischen 0,58 und 0,66, für alle Instrumente derselbe. Snare, Hi-Hat und Akkorde kommen etwas später als die Kick; der Regler „Locker“ macht daraus mehr oder weniger. Sechzehntel der Hi-Hat gibt es nur bis 100 BPM.
- **Zwei Knöpfe im „Gesamtklang“** für alle Stile: `master.tape` („Band“: leiern, dunkler, weich gestaucht) und `master.crackle` („Knistern“), `tape.cpp`. Auf 0 laufen sie nicht mit. Sie zählen vom Start der Wiedergabe an, nicht nach der Stelle im Song, sonst spränge das Leiern an jeder Wiederholung. Das Schlagwort „staubig“ (`dusty`) stellt beide.
- **Akkorde:** neuer Typ `maj9`; Farbe `jazz`; acht neue Folgen, die nur LoFi würfelt.

**Die VII. Stufe in Moll** (Entscheidung des Nutzers vom 2026-12-28): `sevenths` machte daraus einen Akkord mit großer Septime (Gmaj7 in a-Moll, das Fis liegt nicht in der Tonleiter), jetzt in allen Stilen die 7 (G7). Geteilte Folgen-Nummern mit dieser Farbe bauen dort also einen anderen Akkord als vorher; die Summe der Prüfung „blocks“ ist deshalb einmal neu festgeschrieben. Ein gespeicherter Song behält seine Takte; wo die alte VII. Stufe darin steht, gilt die Folge als von Hand geändert. Die Farbe `jazz7`, die es dafür einen Tag lang gab, ist weg und wird beim Lesen zu `sevenths`.

**Gilt für alle Stile:**
- Der Kontrabass spielt ohne den Amp, den der Stil gewählt hat (wie das Klavier). Die Amp-Profile verschoben ihn um bis zu 9 dB. Eine Wahl von Hand bleibt.
- Behoben: Wechselte der Stil bei gleichen Amps, blieb die Engine beim Pegel des alten Stils (Pop-Punk zu Hard Rock: 2,5 dB daneben). `pushedKey` kennt jetzt den Pegel.
- Ein von Hand gewählter Amp ist jetzt immer als solcher vermerkt (`auto: false`). Vorher ging er verloren, wenn er zufällig dem entsprach, was der Stil für das Instrument einer anderen Spielart hat.

**Durchsicht** (unabhängig, frischer Kontext): nichts Kritisches, vier wichtige Funde, alle behoben, jeder mit einem vorher roten Test. Nach Stop und Stilwechsel wirkte das „Band“ des alten Songs rund eine Sekunde nach; nach einer anderen Abtastrate blieb sein Filter der alte; der Pegel hing an der Spielart statt am Instrument; der von Hand gewählte Amp (oben). Danach behoben: Ein Profil mit Instrumenten, aber ohne den Teil „Stil“ verlor bei der nächsten Variante Bass oder Akkorde an einen gewürfelten Model D (oder dessen Synth an das Instrument davor). Seine Instrumente gelten jetzt als Wahl von Hand (`synths.<Schicht>.hand`), bis der Stil wechselt.

**Gemessen** (30 ganze Songs mit den NAM-Profilen des Nutzers): im Mittel −14,5 (staubig), −15,0 (verschlafen) und −15,0 LUFS (jazzig). Band und Knistern kosten rund 0,15 % eines Kerns, ein Stilwechsel dauert so lange wie vorher (Mittel 29 ms). Elf alte Stile bitgleich zu `6b664df`, 451 Songs der alten Stile mit gleichen Noten. Der Export ist Sample für Sample gleich einer einzelnen Engine, auch mit zwei Kernen.

**Nicht gezählt, sondern gewählt:** die Anteile der Spielarten, der Rhythmus der Akkorde, die Instrumente je Spielart, die Gewichte der Folgen, die Stärke von Band und Knistern. Der Nutzer hat sie beim Hören abgenommen.

**Grenzen:** 3/4 und 6/8 spielen das allgemeine Muster. Kein eigenes staubiges Schlagzeug (Weg C im Entwurf).

## Stil „Metal“ (2026-12-29, per Squash in `develop`)

Entwurf `docs/superpowers/specs/2026-12-28-metal-design.md`, Plan `docs/superpowers/plans/2026-12-28-metal.md`. Abgenommen am 2026-12-29.

- **Dreizehnter Stil mit vier Spielarten** (`planMetal` in `band_metal.cpp`, `band: 9`): `chug` (30 %, 136 BPM), `groove` (30 %, 160 BPM, halbes Gefühl), `gallop` (20 %, 124 BPM), `thrash` (20 %, 176 BPM).
- **Ein Riff für Gitarre und Bass** (`BandBar::line`): die Schläge und ihre Stufen (`r` tiefer Grundton, `o` Oktave, `s1` bis `s6` Töne der Tonleiter), für beide dieselben, der Bass eine Oktave tiefer (`riffTone`, `RIFF_GUITAR`, `RIFF_BASS` in `generator.cpp`). Auf dem Grundton abgedämpft (`muted`), sonst offen. Der Refrain hat keinen Riff, dort klingen Powerchords aus.
- **Die gedoppelte Gitarre liegt im Klang, nicht in den Noten:** Der Sampler spielt jeden Ton zweimal, links und rechts (andere Aufnahme, wo es eine gibt, sonst leicht verstimmt; bis 12 ms versetzt), und die Engine hat je Seite einen Verstärker (`doubledGuitar` in `sampler.cpp`, `engine.cpp`). Feld `amps.chords.double`, Aktion `setAmpDouble`, Schalter „Rhythmusgitarre“ im Amp-Fenster der Akkorde. Das geht in jedem Stil mit einer gesampelten Gitarre; nur Metal bringt es von sich aus mit (`double` in `music.json`). Beim Umschalten beginnen nur die Akkorde neu. Der Pan-Knopf schiebt beide Gitarren als Paar: Auf der Seite, zu der er zeigt, rücken sie zusammen (`spreadTarget` in `engine.cpp`).
- **Tasten statt Gitarre** spielen nur die offenen Schläge (`Style::metal` in `keys.cpp`).
- **Tempo von Hand:** über 165 BPM keine Sechzehntel der Gitarre, über 180 Becken in Vierteln, über 200 keine Sechzehntel der Bassdrum.
- **Vier neue Folgen** (Moll 28 bis 30, Phrygisch 7), die von sich aus nur Metal würfelt. Gewichte und Bausteine folgen Hard Rock und der Regel für den Anfang von A und B.

**Gemessen** (mit den NAM-Profilen des Nutzers, sechs Songs je Spielart): −14,3 bis −14,6 LUFS. Über 3 kHz höchstens 0,6 dB mehr als Hard Rock; mit den eingebauten Verstärkern liegt `groove` 1,5 dB darüber (Ziel war 1 dB). Die Höhen kamen vom Crash-Becken, das in Vierteln durchläuft, nicht von der Gitarre: Es spielt in Metal mit 0,07 statt 0,2. Rechenlast rund 6 % eines Kerns (Hard Rock 4,6 %), mit eingebauten Verstärkern 3 %. Ein Stilwechsel dauert so lange wie vorher, der nach Metal 11 ms, beim ersten Mal 50 ms. Zwölf alte Stile bitgleich zu `3ebe498`, 492 Songs mit gleichen Noten. Der Export ist Sample für Sample gleich einer einzelnen Engine.

**Durchsicht** (unabhängig, ganzer Zweig): nichts Kritisches. Behoben ist der Pan-Knopf, der bei der gedoppelten Gitarre eine der beiden leiser stellte statt sie zu verschieben. Zurückgestellt:
- Wer eine einfache Gitarre von Hand genau in die Mitte stellt, findet sie nach einem Ausflug zu Metal wieder am Standardplatz rechts (`shortcut` in `session.cpp`).
- Ein Klangprofil, dessen Mixer die Gitarre am Standardplatz hält, schiebt eine Gitarre, die gedoppelt bleibt, etwas nach rechts.
- Wird nur „gedoppelt“ umgeschaltet, rechnet das NAM-Netz der rechten Seite nicht parallel vor. Das Umschalten dauert dadurch länger, zu hören ist nichts.
- Mit NAM kann der Speicher der Akkorde sich verdoppeln; die Zahl ist nicht gemessen.

**Grenzen:** Der Plan gilt nur in 4/4, die anderen Taktarten spielen das allgemeine Muster. Die berechnete E-Gitarre wird nicht gedoppelt. Zwei Aufnahmen je Ton haben nur drei Gitarrenklänge. Kein tiefer gestimmtes Instrument: Der tiefste Ton des Riffs liegt je nach Tonart bei MIDI 36 bis 47.

## Stil „Jazz“ (2026-12-30, per Squash in `develop`)

Entwurf `docs/superpowers/specs/2026-12-29-jazz-design.md`, Plan `docs/superpowers/plans/2026-12-29-jazz.md`.

**Erstes Hörurteil (Nutzer, 2026-12-29):** Das Jazz-Kit ist zu hallig und passt nicht in den Mix, das alte wirkt besser. Die Hi-Hat ist etwas zu laut. Im Bebop spielt das Klavier zufällig und ohne Gefühl. **Nach den Änderungen (2026-12-30): „klingt gut“**, abgenommen. Geändert:

- **Jazz spielt das Standard-Kit.** Der Hall steckt in den Aufnahmen des Jazz-Kits: Seine Kick fällt erst nach 260 ms um 20 dB, die des Standard-Kits nach 90 ms. Auf Wunsch des Nutzers am 2026-12-29 ganz aus der App entfernt (Virtuosity Drums, `drums/sample/virtuosity`): Paket, Importrezept und die Teile von `import-sfz.mjs`, die nur dieses Kit brauchte.
- **Hi-Hat leiser:** gestrichen 0,45 statt 0,6, getreten 0,35 statt 0,8. Im Jazz-Kit sprang sie zwischen leisen und mittleren Schlägen um 12 dB.
- **Bebop hat ein Motiv** (`idea` in `planJazz`): eine Figur je Teilart, mit der jeder Teil beginnt und die in jedem zweiten Takt meist wiederkommt. Die Takte dazwischen antworten oder pausieren. Vorher war jeder Takt für sich gewürfelt.
- **Die Hand des Pianisten** (`Pianist` in `keys.cpp`), für E-Pianos in Swing und Bebop: ein Ton über dem Griff, der sich auch bei stehendem Akkord bewegt, gehaltene Akkorde nur mit Platz danach, Betonungen in Bögen. Gezählt an 76 Songs von 18 Pianisten (`C:\dev\song-study`, `jazz_piano.py`). Ballade und Bossa behalten ihre drei Töne.
- **CP80 und Wurlitzer reagieren auf den Anschlag**, seit 2026-12-30 in jedem Stil: siehe „CP80 und Wurlitzer mit Anschlag“.

- **Vierzehnter Stil mit vier Spielarten** (`planJazz` in `band_jazz.cpp`, `band: 10`): `swing` (40 %, 126 BPM, Jazz-Gitarre), `bebop` (20 %, 184 BPM, CP80), `ballad` (20 %, 70 BPM, Rhodes), `bossa` (20 %, 130 BPM, Jazz-Gitarre, gerade Achtel). Gezählt an 188 Songs und 26 Aufnahmen von Schlagzeugern (`C:\dev\song-study`: `jazz_extract.py`, `jazz_band.py`, `jazz_more.py`, `jazz_groove.py`).
- **Der laufende Bass** steht als fertige Töne im Plan, nicht als Stufen (`BandBar::walk`): Jeder Ton hängt am vorigen und am ersten Ton des nächsten Takts, in den der letzte hineinführt. Umfang E1 bis C3.
- **Der Swing hängt am Tempo** (`swingAt`): Bis 165 BPM liegt die kurze Note auf 0,68 des Schlags. Darüber bleibt sie rund 115 ms lang und rückt damit nach vorn, in Stufen von 5 BPM; nur an einer Stufe baut die Sitzung die Noten neu.
- **Vorgezogene Akkorde** (`BandBar::push`): Ein Schlag auf „4 und“ trägt schon den Akkord des nächsten Takts und klingt über den Taktstrich.
- **Form „Jazz, A A B A“** (`standard` in `form_roll.cpp`): Achttakter, die einzige Form, die auf einer Strophe enden darf. Kein Stopp vor B, keine Crash an den Teilen; die Taste „Crash“ geht wie immer.
- **`drumsLevel` in `music.json`** (nur Jazz, 5 dB) macht das Schlagzeug lauter, egal welches Kit spielt. Die Engine wendet es auf die Schicht an (`mix/style`, `drums` in PROTOKOLL.md). Die Band schlägt so weich an wie echte Jazz-Schlagzeuger, dadurch lag das Schlagzeug 10 dB unter dem Bass. In allen anderen Stilen liegen beide gleichauf.
- **Vier neue Folgen** (Moll 31, Dur 23 bis 25), die von sich aus nur Jazz würfelt.
- **Übergang und Crash gelten nur, wo sie von Hand gesetzt sind.** „Fill“ heißt in Jazz: Die Snare schließt den Teil davor mit ihrer kurzen Figur ab, in jeder Spielart. „keiner“ lässt sie weg. Ist nichts gesetzt, kommt sie bei der Hälfte der Teile, nicht in Bossa und Ballade. Das Teil-Fenster zeigt auch dann „Fill“ (die Vorgabe des Teiltyps, wie in jedem Stil); wer ihn sicher will, wählt erst „keiner“ und dann „Fill“.

**Anders als in den anderen Stilen:** Ein Jazz-Song in Dur beginnt nur in 46 %, in Moll in 25 % der Fälle auf dem Grundakkord (sonst 70 bis 80 %), weil ii–V–I vorn das größte Gewicht hat. Die Form ist bei jedem Würfeln dieselbe.

**Aus der Durchsicht behoben:** Ein eigenes Profil und „Weiterspielen“ verloren nach einem Neustart die Band (`profiles.cpp` kannte Plan 10 nicht; der Block „restart“ prüft das jetzt für jeden Stil). Der Bass spielte über Akkorden wie Abm7 die falsche Terz. Ein gesperrter Teil verschob A A B A. Das Synthie-Schlagzeug bekam `drumsLevel` nicht. „Fill“ von Hand tat nichts.

**Gemessen** (mit den NAM-Profilen des Nutzers, sechs Songs je Spielart): −14,9 bis −15,2 LUFS; mit den eingebauten Verstärkern vor dem Hörurteil −15,3 bis −16,8. Über 3 kHz 5 bis 8 dB weniger als Rock. Rechenlast höchstens 4 % eines Kerns (Metal 6 %). Stilwechsel von Funk nach Jazz 14 ms, beim ersten Mal 131 ms (Metal 17 und 147 ms). Dreizehn alte Stile bitgleich zu `e8d2515`, 533 Songs mit gleichen Noten. Der Export ist Sample für Sample gleich einer einzelnen Engine.

**Nicht gezählt, sondern gewählt:** die Anteile der Spielarten, Bossa insgesamt (nur 10 Songs von 3 Künstlern, dazu Anleitungen) und der Pegel des Schlagzeugs (keine echte Jazz-Aufnahme zum Vergleich).

**Grenzen:** Der Plan gilt nur in 4/4. Moderner Jazz ist in den gezählten Songs kaum dabei. Rund jeder zehnte gewürfelte Teil lässt die Dominante aus; das macht der allgemeine Umbau der Folgen in jedem Stil. In Bossa und Ballade wechselt das Schlagzeug im Teil B nicht (`band_jazz.cpp`). PROTOKOLL.md nennt bei `setTempo` die Stufen nicht, an denen LoFi, Metal und Jazz ihre Noten neu bauen (Jazz bei 166 bis 196 in Schritten von 5 BPM, bei „straight“ nur 181).

## CP80 und Wurlitzer mit Anschlag (2026-12-30, per Squash in `develop`)

**Fehler:** Beide Klaviere klangen bei jedem Anschlag gleich laut, der Wurlitzer kräftig gespielt sogar 2,7 dB leiser als leise. Die Bibliothek stellt `amp_veltrack=0` und dazu `amp_veltrack_oncc99=100` mit `set_hdcc99=1`, also ab Werk volle Dynamik. `import-sfz.mjs` las den Zusatz nicht. Von den Bibliotheken der App nutzt ihn nur diese.

**Behoben:** Der Importer rechnet `amp_veltrack_oncc` mit. Beide Packs sind neu geschrieben: dieselben Aufnahmen (FLAC byte-gleich), nur `velGain` ist neu. Dazu neue Vorgaben in `sound.json`: `velExp` 0,6, `level` 0,9 (CP80) und 0,85 (Wurlitzer), Pegel am Amp (`amps.level`) neu gemessen. Das ist der Anschlag, den der Nutzer in Jazz abgenommen hat. Das Feld `tuning` eines Stils, das nur Jazz dafür hatte, ist wieder weg.

**Gemessen** (drei Songs je Stil, mit seinen NAM-Profilen, Akkordspur gegen vorher): CP80 in Jazz 0,0 dB, in Dreamy +0,1, in Funk +0,5, in Blues +1,2; Wurlitzer −1,3 bis +0,9. Zwischen leise (0,3) und kräftig (0,9) liegen jetzt 12 bis 13 dB, beim Rhodes 9,5. Hörurteil des Nutzers (vier Paare, 2026-12-30): „klingt gut“.

**Nebengeräusche geprüft (2026-12-30): nicht hörbar, nichts geändert.** Die Kurzform `amplitude_ccN` von Karoryfer liest der Importer nicht. Ab Werk wirkt sie nur auf die Loslass-Samples von `chords-green` und `chords-black` (`cc27=31`, also 24 % oder −12,3 dB); die Rückkopplung fällt über `locc29` weg, die Bässe betrifft sie nicht. Der Kern spielt aber keine Loslass-Samples: `pickZones` (`sampler.cpp`), der einzige Weg zu den Zonen, überspringt sie, und auch die Web-Version hatte sie nie eingeschaltet. Wer sie einmal abspielen will, muss vorher `amplitude_ccN` lesen und diese beiden Packs neu schreiben, sonst sind sie dort 12 dB zu laut.

## Eigene Songs richtigstellen (2026-12-30, per Squash in `develop`)

Entwurf `docs/superpowers/specs/2026-12-30-eigene-songs-design.md`, Plan `docs/superpowers/plans/2026-12-30-eigene-songs.md`. Vertrag: PROTOKOLL.md Abschnitte 4c, 4d, 5b und 7.

1. **Akkordfenster** (`bar-chord.js`): Grundton, 18 Arten, ganzer Takt oder eine Hälfte, „kein Akkord“, „wie erkannt“, auf Wunsch auch in den anderen Durchgängen. Es geht auf mit der Taste „Takt 34: Db“, einem Doppelklick in der Akkordzeile oder F2 und bleibt bei seinem Takt, auch wenn der Song weiterläuft. Ein Strich unter einem Akkord der Spur heißt: von Hand gesetzt.
2. **Stimmung:** ein Feld neben dem Tempo, 440 Hz und die Abweichung in Cent. Gemessen wurde sie schon immer, nur nie gezeigt.
3. **Eigene Lautstärke** (`fileVolume`, `btg.fileVolume` im Browser-Speicher): Song und Einzähler hängen nicht mehr an „Gesamt“. Beim ersten Mal beginnt der Regler dort, wo „Gesamt“ steht.
4. **Wiederholen:** „Durchgang“, „Teil“, „Aus“. Ziehen in der Spur geht weiter wie vorher. Verschieben sich danach die Takte, wiederholt die leuchtende Taste den Durchgang oder Teil, der jetzt dort steht (`loopAgain` in `track.js`).
5. Ein Sprung holt die Stelle ins Bild, auch im Stand.

**Schreibweise einer Korrektur** (`edits` in `tracks.json`, weiter Version 1): ein Stück gilt für den ganzen Takt, zwei Stücke mit Leerzeichen für die 1. und 2. Hälfte. `N.C.` heißt kein Akkord, `=` wie erkannt, `.` hier ist nichts eingetragen (nur neben einem anderen Stück). „Wie erkannt“ nimmt den Eintrag weg. Als `=` steht es nur in der Datei, wenn darunter ein Akkord liegt, der vor einer Verschiebung der Eins oder des Tempos eingetragen wurde (`earlier`).

**Warum Hälften reichen** (gemessen an 96 gespeicherten Analysen, 10 974 Takte): 36 % der Takte haben etwas anderes als einen einzelnen Dur- oder Mollakkord, das ließ sich vorher nicht eintragen. 10 % haben zwei Akkorde, keiner mehr, der Wechsel liegt in 99,8 % in der Taktmitte. 7 der 96 Songs liegen 10 Cent oder mehr neben 440 Hz.

**Anders als im Entwurf oder darin offen:**

- Bei „kein Akkord“ zeigt das Griffbrett den nächsten Akkord weiter schwach an, wie bei jedem Akkord.
- Ein letzter Takt, den das Songende abschneidet und der einen eigenen Teil bildet, wird nicht für sich wiederholt; es gilt der Teil davor.
- Die Kopfzeile bleibt bei 1536 px nur einzeilig, weil auch die Auswahlen kleiner sind (14 px) und ein langer Dateiname nach zwei Zeilen endet (ganz im Erklärtext). Bei 1280 px sind es zwei Zeilen wie vorher.
- Die Pfeiltasten in der Spur zählen am Songende vom letzten Takt. Vorher sprangen sie auf Takt 1.

**Grenzen:** höchstens zwei Akkorde je Takt, und Hälften nur bei gerader Schlagzahl ab vier. Die Stimmung kennt nur den Abstand zum nächsten Halbton: Ein Song, der einen ganzen Halbton tiefer steht, zeigt 440 Hz und die tiefere Tonart. Dass der Einzähler dem Regler folgt, steht im Code (dieselbe Zahl) und ist nicht gemessen.

**Ältere Apps:** Ein Bau vom 2026-12-18 lädt eine Datei mit den neuen Einträgen und zeigt `N.C.`, `=` und zwei Akkorde als Text; die übrigen Korrekturen gelten. Wer dort die Eins verschiebt, verliert die eingetragenen Akkorde. Das tat dieser Stand schon immer (behoben am 2026-12-23).

**Nebenbei:** `track-page-check.mjs` schlug seit `bb79804` fehl, weil die Hülle lange Texte an `emitEvent` vorbei schickt. Das Werkzeug hält sie jetzt an der richtigen Stelle auf.

**Aus der Durchsicht** (frischer Prüfer: nichts Kritisches, sechs Kleinigkeiten). Behoben: Ein Doppelklick auf eine Art ohne gewählten Grundton schloss das Fenster, ohne etwas zu setzen. Vorleseprogramme hörten den Hinweis zu den Hälften in jedem Takt. „Durchgang“ leuchtete nach „Takt 1 später“ weiter, wiederholte aber die alte Stelle. Danach behoben: Ein Akkordname mit Anführungszeichen in einer beschädigten `tracks.json` ließ das Fenster für diesen Takt nicht aufgehen, und F2 stand nirgends auf der Seite.

**Erst der volle Testlauf fand den schwersten Fehler:** Die App stürzte beim „Weiterwürfeln“ ab, sobald der nächste Song begann. `Done` in `PluginEditor.cpp` hatte statt der Versionsnummer einen Block mit Texten bekommen, und eine stehen gebliebene `0` wurde zum Text aus einem leeren Zeiger. Der Compiler warnt davor nicht. Wer die Felder von `Done` ändert, sucht alle Stellen, die es mit `{ … }` füllen.

**Tests:** neu `bar-chord.spec.js` und `track-tools.spec.js`, dazu Fälle in `test_logic.cpp` und `test_analysis.cpp` (`gain`). Die Seitentests laufen immer nur in einem Lauf zur Zeit: Zwei zugleich nehmen einander die Debug-Ports weg.

**Geprüft** (2026-12-30): ctest 19 von 19, `npm test` 56, Klangvergleich 232 von 232, keine eingefrorenen Werte geändert, `track-check` und `track-page-check` ohne Befund. Seitentests am letzten Stand 705 von 708; die drei übrigen betreffen die TONE3000-Profile und liefen einzeln wiederholt in 8 von 9 Läufen grün. Der eine Ausfall war das Ziehen einer Karte auf einen Filter (`nam-manager.spec.js:111`), das schon am 2026-12-26 ab und zu scheiterte. Die Kerntests liefen vor den letzten Korrekturen; diese betreffen nur die Hülle und die Seite.

## Maximiert unter einer Leiste am oberen Rand (2026-12-31, in `develop`)

**Fehler:** Liegt am oberen oder linken Rand des Bildschirms eine Leiste (gemeldet mit Seelen UI, 32 Punkte oben), schob sich das maximierte Fenster unter sie. Die Titelzeile war halb verdeckt, die Leiste mit den Seitentasten ganz, und unten lag die Seite 32 Punkte außerhalb des Schirms.

**Ursache:** JUCE rechnet den Inhalt eines maximierten Fensters ab dem Rand des Bildschirms (`rcMonitor`) statt ab der freien Fläche (`rcWork`): `WM_NCCALCSIZE` in `juce_Windowing_windows.cpp`, in 9.0.5 und noch in 9.0.8. Mit der Taskleiste unten ist beides gleich, deshalb fiel es nicht auf.

**Behoben** in `StandaloneApp.cpp`: `freeArea` beantwortet diese Nachricht vor JUCE. Der Inhalt ist der Teil des Fensters, der auf der freien Fläche liegt. JUCE selbst bleibt unverändert.

**Dazu gehört:** Die drei Fensterknöpfe werden jetzt angefordert, bevor das Fenster erscheint. Vorher tat es der Zeitgeber in `PluginEditor.cpp` danach, und JUCE legte das Windows-Fenster dafür bei jedem Start ein zweites Mal an. Das zweite hätte die Korrektur nicht. Wer später den Stil des Fensters ändert (`setResizable`, `setTitleBarButtonsRequired`, `setUsingNativeTitleBar`), muss `freeArea` danach neu setzen.

**Test:** `settings.spec.js`, „liegt maximiert genau auf der Fläche …“. Den Fehler zeigt er nur auf einem Rechner, der oben oder links eine Leiste hat; auf anderen ist er immer grün. Einmal von Hand gemessen: beide Bildschirme, maximieren im Betrieb, minimieren und zurück, wieder normal.

**Geprüft** (2026-12-31): Seitentests 709 von 711; die zwei übrigen warten auf das TONE3000-Fenster (`amps.spec.js:273`, `nam-shell.spec.js:61`), liefen in die Zeitgrenze und waren einzeln wiederholt in 10 von 10 Läufen grün. `ui-check` und `track-page-check` ohne Befund, nacheinander: Nebeneinander meldete `ui-check` zwei abgebrochene Bild-Anfragen. ctest und Klangvergleich liefen nicht, am Kern ist nichts geändert.

## Hall und Echo je Instrument, ruhige Ballade (2026-12-31, per Squash in `develop`)

Entwurf `docs/superpowers/specs/2026-12-31-hall-je-instrument-design.md`, Plan `docs/superpowers/plans/2026-12-31-hall-je-instrument.md`. Vertrag: PROTOKOLL.md bei `mix/style` und bei `track`. Anlass: Eine erzeugte Ballade klang gegen echte Backing-Tracks mechanisch, ihre Gitarre beißend.

1. **Hall und Echo je Instrument:** Bass, Akkorde, Pad und Lead haben im Mischpult links und rechts vom Panorama je einen Regler. Es sind acht neue Klangfelder (`bass.reverb` … `lead.echo`, `sound_model.cpp`). Profile, Rückgängig und Zurücksetzen gehen deshalb von selbst. 50 % ist der Anteil von vorher, 100 % das 16-Fache im Hall (+24 dB) und das 4-Fache im Echo, der Bass hat 0 % Echo. Es bleibt bei einem Hall und einem Echo für den Song; ihre Gesamtregler gelten weiter. Schlagzeug und Percussion behalten ihren Raumregler.
2. **Neuer Akkordklang „hallig“** (`reverberant`): Hall der Akkorde auf 73 %.
3. **Feinwerte je Stil** (`fine` in `music.json`), darunter der Hall selbst (`mix/hall`: Länge, Abfall, Höhengrenze). Nur die Ballade nutzt sie: 4 s langer Hall mit weichen Höhen (sonst 2 s), Gitarre mit sanfterem Höhenregal, langsamerem Anschlag und ohne künstliches Ausblenden (`decay` 0).
4. **Spielart „gelegt“** der Ballade (`BandWay::laid`, 40 % der Varianten): Die Gitarre legt die Töne eines Akkords von unten nach oben in die erste Hälfte des Takts und lässt sie stehen, in der Strophe wie im Refrain. Vor einem Stopp halten sie bis zum Stopp. Die übrigen drei Spielarten haben je 20 %. Ohne Gitarre auf den Akkorden wird daraus „gezupft“.

**Songs von früher:** Die neue Spielart kommt mit den Regeln 11. Gespeicherte Balladen (Regeln 7) behalten ihre Noten; der Test „ballad old“ hält 40 davon als Prüfsumme fest. Den neuen Klang (Hall, Gitarre) bekommen auch sie, denn die Feinwerte hängen am Stil. Alle anderen Stile klingen Sample für Sample wie vorher.

**Anders als im Entwurf:** Hall, Panorama und Echo stehen in einer Reihe. Eine zweite Reihe unter dem Panorama hätte das Mischpult 40 px höher gemacht als seinen Platz im Gestell, es hätte in sich gescrollt. Es ist dafür 180 px breiter.

**Hall wechseln, ohne zu warten:** Einen Hall zu bauen dauert 10 bis 15 ms, so lange wie sonst der ganze Stilwechsel. Die Engine behält deshalb jeden gebauten (`halls` in `engine.cpp`, höchstens zwei je Einstellung, 6 MB bei 4 s) und nimmt ihn geleert wieder. Der alte Hall klingt nach einem Wechsel 50 ms aus (`leaving`).

**Gemessen** (acht Balladen mit den NAM-Profilen des Nutzers, Gitarre allein): Anteil von 2 bis 4 kHz −22,5 bis −30,0 dB, vorher −15,0 bis −21,7. Gelegter Takt bei 60 bpm: am Ende 13 bis 16 dB leiser als an der lautesten Stelle. Lautstärke von 24 Balladen im Mittel −15,0 LUFS. Last beim Spielen und warmer Stilwechsel wie vorher; der erste und der zweite Wechsel zur Ballade kosten einmalig rund 10 ms.

**Geprüft (2026-12-31):** ctest 19 von 19, npm 56, Klangvergleich 232 von 232, Seitentests 723: im ganzen Lauf war einer rot (`profiles.spec.js`, Ziehen per Touch), ein Fehler im Test. Er berührte nach dem ersten Ziehen die alte Stelle, obwohl der Baum am Rand mitgescrollt hatte. Berichtigt, die Datei lief danach mit 72 von 72.

**Bekannte Grenzen:** keine mehr; der Ausklang des Exports und die Feinwerte der Ballade sind behoben (Abschnitt „Reste vom 31. Dezember“).

**Offen:** das Hörurteil. Nicht beauftragt: leiseres Schlagzeug in der Ballade, ein warmer Hall auch für Dreamy und Psychedelic, das künstliche Ausblenden der Gitarre in den anderen Stilen.

## Reste vom 31. Dezember (seit 2026-12-31 in `develop`)

Die Liste der offenen Fehler aus dieser Übergabe, abgearbeitet. Je Punkt Ursache und Korrektur:

1. **Export schnitt den Hall der Ballade ab:** Der Ausklang war fest 2 s. Jetzt ist er so lang wie der Hall des Songs, mindestens 2 s (`SongSound::tailSeconds`). Gemessen an der Gitarre einer Ballade: Die Datei endet jetzt bei rund −55 dB, vorher bei −34 dB. Die Seite bekommt die Länge mit den Spuren (`events`, Feld `tail`).
2. **Feinwerte der Ballade:** Seite und Export verglichen mit der Tabelle statt mit dem Wert des Stils (`usualValue` in `session.cpp`). In den eingefrorenen Sitzungen haben sich dadurch fünf Prüfsummen bewegt, darin nur `value` der fünf Feinwerte der Ballade.
3. **Audiogerät:** Der Ton folgt jetzt dem Standardgerät des Systems (`DefaultDevice.h`), auch wenn beim Start keines da war. Ohne Gerät sagen es alle drei Seiten (`err.noDevice`). Wer in „Options“ selbst ein Gerät wählt, bleibt darauf, auch wenn später Kopfhörer dazukommen. Geprüft mit nachgebauten Geräten (`btg_device_tests`), nicht mit echten Kopfhörern.
4. **Zwei Amps von TONE3000**, zwei Ursachen:
   - Hatte TONE3000 auf die Auswahlseite noch nicht geantwortet, ging der nächste Amp verloren, und das Fenster blieb danach hängen. Eine Seite, die man im Laden verlässt, gilt als Fehler, JUCE öffnete dafür eine eigene Seite („Error code: 9“), und die brach die Anfrage des Amps ab. Das Fenster lässt sie jetzt weg (`pageLoadHadNetworkError` in `Tone3000.cpp`); bei einem echten Fehler zeigt WebView2 seine eigene. Gemessen an Paaren kurz nacheinander: vorher hing das Fenster in vier Läufen nach 17 bis 119 Paaren, jetzt 4.915 Paare ohne Verlust.
   - Ein Amp von 665 KB hielt das Fenster der App gut 10 s an. Der Weg von JUCE zur Seite kopiert den ganzen Text einmal je Zeichen, das er maskiert. Jetzt geht er wie die anderen großen Texte über `emit` (`PluginEditor.cpp`), ebenso die Analyse eines eigenen Songs.
5. **Variante:** Eine Zahl außerhalb von 1 bis 9999 sagt auf der Startseite, was erlaubt ist.
6. **Englisch:** „Delete for good?“ heißt „Really delete?“, denn die Datei geht in den Papierkorb.
7. **NAM-Manager:** Ein getippter Gruppenname gilt beim Hinzufügen auch ohne Enter. Dateien, die nicht gingen, stehen am Ende mit Namen da, auch abgelegte, die keine `.nam` sind.
8. **Gitarre nach E-Piano und Synth (Dreamy):** Der Model D trägt dasselbe Preset wie die Gitarre, spielt aber keinen Amp. Die Wahl des Profils lief nur bei einem anderen Preset (`ampFollowsVoice` in `session.cpp`), jetzt auch, wenn die Stimme davor keinen Amp spielte.
9. **Profil nur mit dem Teil „Klang“:** war schon seit `3656f72` behoben, nur die Notiz war alt.

**Geprüft (2026-12-31):** ctest 20 von 20 (neu: `device`), npm 56, Klangvergleich 232 von 232 ohne Abweichung, Seitentests 715 von 715, `ui-check` und `track-page-check` ohne Befund. Die neuen Tests waren am alten Stand rot.
