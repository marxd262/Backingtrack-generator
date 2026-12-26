# Synth nach Model-D-Art für Bass und Lead

Stand 2026-12-20. Skizze: `.superpowers/synth-skizze/index.html` (nicht in Git). Abgelesene Presets: `.superpowers/synth-skizze/patches.json`.

## Anlass und Ziel

Der Nutzer hat sich Videos zum Minimoog Model D angesehen. Er findet die Klänge sehr gut und möchte das Klangbild der App damit erweitern, vor allem bei Bass und Lead. Gemeint ist eine **zusätzliche Stimme**: Die vorhandenen Bässe und Leads (Samples, Gitarre mit Amp) bleiben. Er will die **ganze Front** einstellen können, nicht nur ein paar Regler, und dazu **mehrere Presets** zur Auswahl haben.

Erfolg heißt:
- Ein Synth-Bass und ein Synth-Lead, die nach Model D klingen: fett, warm, mit dem typischen Filter, der „schmatzt“ und bei Resonanz pfeift.
- Presets, die sofort gut klingen.
- Ein Panel, in dem man alles nachstellen und als eigenes Preset speichern kann.

## Entscheidungen des Nutzers

- **Ganze Front im Panel (B):** Oszillatoren, Mischer, Filter, Hüllkurven, Modulation, Glide. Nicht nur eine Auswahl an Reglern.
- **Mehrere Presets** zur Wahl.
- **Schnellregler im Modul:** Cutoff, Emphasis und Kontur beim Bass; Cutoff, Emphasis und Glide beim Lead.
- **Eigene Presets speichern:** ja.
- **Der Stil darf selbst einen Synth wählen**, so wie bei der automatischen Amp-Wahl.
- **Für welche Schichten:** Bass und Lead auf jeden Fall. Pad und Ähnliches hat der Nutzer angefragt; im Gespräch ist das als späterer Schritt festgehalten (siehe Nicht-Ziele), ohne Widerspruch.

## Ziele, Nicht-Ziele, Anti-Ziele

**Ziele**
- Eine neue Stimme „Synth (Model D)“ für die Schichten Bass und Lead.
- Klangerzeugung im Kern: drei Oszillatoren, Rauschen, Mischer mit Drive, nichtlinearer 24-dB-Leiterfilter, zwei Hüllkurven, Glide, Modulation (Oszillator 3, Rauschen, LFO).
- Werk-Presets für Bass und Lead (je 6 bis 8), eigene Presets, „geändert“ je Song.
- Ein Fenster mit der ganzen Front, geöffnet über eine Anzeige im Modul, wie heute der Amp.
- Die Stile würfeln je Song, ob Bass oder Lead ein Synth werden und mit welchem Preset.

**Nicht-Ziele (jetzt)**
- **Mehrere Stimmen gleichzeitig** für Pad und Akkorde. Die Bausteine sind dieselben, das kommt als eigener Schritt danach.
- Schlagzeug- und Effekt-Presets aus dem Handbuch.
- Amp hinter dem Synth.
- Eine Nachbildung bis auf den Schaltplan (wie CA-72). Es soll nach Model D klingen, nicht bauteilgenau sein.
- MIDI-Eingang, Modulationsrad zum Spielen, Anschlagdynamik über eine kleine feste Wirkung hinaus.

**Anti-Ziele** (wäre ein Fehlschlag, auch wenn es technisch läuft)
- Digital dünner Klang: hörbares Aliasing bei hohen Tönen, ein Filter, der bei Resonanz nicht singt.
- Knackser beim Tonwechsel, beim Preset-Wechsel oder beim Drehen.
- Bestehende gespeicherte Songs klingen anders.
- Ein Panel, das waagerecht scrollt oder die Visualisierung verkleinert.
- Code aus GPL-Projekten in der App (die App steht unter MIT).

## Wege, die erwogen wurden

1. **Eigene Signalkette im Kern (gewählt).** Eine neue Stimme mit eigenem Zustand je Schicht, so wie die Orgel ihre eigene Kette hat (`voices/organ_chain.*`). Vorteil: frei in Oszillatoren und Filter, nichtlinear, mit Überabtastung. Kosten: neuer Code mit eigenen Tests.
2. **Den heutigen Synth-Graphen erweitern** (`patch.h`: Knoten nach Web-Audio-Vorbild, Biquad-Filter, höchstens 16 Knoten je Ton). Verworfen: Es gibt dort keinen nichtlinearen Leiterfilter, keine Rückkopplung und keine Überabtastung. Genau das macht den Model-D-Klang aus.
3. **`juce::dsp::LadderFilter` in der Hülle.** Verworfen: Die Klangerzeugung liegt im Kern, der ohne JUCE auskommt. Der Export rendert ebenfalls im Kern.

Gewählt hat der Nutzer die ganze Front (B) gegenüber „Presets und 6 bis 8 Regler“ (A). Der Weg im Kern ist meine Wahl; er folgt aus B.

## Der Klang

### Bausteine und Regler (Front wie am Gerät, Namen deutsch)

**Steuerung**
- Stimmung: ±2 Halbtöne (am Gerät ±1 bis 2).
- Oktave: −2 bis +2. Am Gerät nicht vorhanden; siehe „Tonlage“ unten.
- Glide: 0 bis 10, dazu der Schalter Glide an/aus.
- Modulations-Mix: 0 bis 10, zwischen den Quellen links (Oszillator 3 oder Filter-Kontur) und rechts (Rauschen oder LFO), je mit Wahlschalter.
- LFO-Tempo: 0 bis 10, Form Dreieck oder Rechteck.
- Mod.-Rad: 0 bis 100 %. Ersetzt das Modulationsrad: wie viel Modulation dauerhaft wirkt.
- Schalter Oszillator-Modulation (auf die Tonhöhe aller drei) und Filter-Modulation (auf den Cutoff).

**Oszillatoren**
- Drei Oszillatoren mit Lage LO, 32', 16', 8', 4', 2'.
- Wellenformen Dreieck, Dreieck-Säge, Säge, Rechteck, breiter Puls, schmaler Puls. Oszillator 3: umgekehrte Säge statt Dreieck-Säge.
- Oszillator 2 und 3 mit Frequenz ±7 Halbtöne (feine Verstimmung um 0 herum fein auflösen).
- Oszillator 3 mit Schalter „folgt der Tastatur“ (aus: feste Tonhöhe, als LFO oder Brummton).
- Bandbegrenzt erzeugt (z. B. PolyBLEP/PolyBLAMP), damit hohe Töne nicht aliasen.

**Mischer**
- Je Oszillator ein Pegel 0 bis 10 und ein An/Aus-Schalter.
- Rauschen weiß oder rosa, mit Pegel und Schalter.
- Drive 0 bis 10 mit Schalter: ersetzt am Gerät den externen Eingang mit dem Kabel vom Kopfhörer zurück (den bekannten Trick für fette Bässe). Eine weiche Sättigung vor dem Filter, die mit steigendem Pegel auch den Bass anhebt.

**Filter**
- Nichtlinearer 4-Pol-Leiterfilter (24 dB), nach Huovilainen oder D'Angelo/Välimäki, mit Überabtastung (mindestens 2-fach).
- Cutoff −5 bis +5, exponentiell über den hörbaren Bereich.
- Emphasis 0 bis 10. Bei hohen Werten schwingt der Filter selbst und spielt einen Ton, der der Tastatur folgt. Das brauchen zwei Lead-Presets („West Coast Ghost Lead“, „Broken Radio“), bei denen kein Oszillator klingt.
- Kontur-Menge 0 bis 10 (wie weit die Filter-Kontur den Cutoff öffnet, bis rund 4 Oktaven).
- Tastaturverfolgung ⅓ und ⅔ (beide zusammen: voll).

**Hüllkurven**
- Filter-Kontur und Lautstärke-Kontur, je Angriff, Abfall, Halten.
- Zeiten 1 ms bis 10 s auf der Skala des Geräts (10 ms, 200 ms, 600 ms, 1 s, 5 s, 10 s).
- Schalter „Ausklang = Abfall“ (am Gerät DECAY): an, dann klingt eine losgelassene Note mit der Abfallzeit aus; aus, dann endet sie schnell.

**Ausgang**
- Lautstärke 0 bis 10. Der Pegel der Schicht im Mischer bleibt davon getrennt.

### Spielweise

- **Ein Ton auf einmal**, der zuletzt gespielte gilt.
- **Glide** wirkt bei jedem Tonwechsel, wie am Gerät, auch wenn die Noten nicht überlappen. Der Generator muss dafür nichts ändern.
- **Hüllkurven** starten bei jeder neuen Note neu, wenn die vorige schon losgelassen ist. Bei überlappenden Noten laufen sie weiter (Legato).
- **Anschlag:** Die Velocity des Generators wirkt leicht auf die Lautstärke, fest eingestellt. Meine Setzung; das Gerät kennt keine Velocity, ohne sie klängen die Linien des Generators aber starr.

### Tonlage (meine Setzung)

Der Generator schreibt Bass und Lead in klingender Tonhöhe: Bass etwa E1 bis E3, Lead im Gitarrenbereich. Die Patch Sheets denken dagegen in Fußlagen auf einer Tastatur, die der Spieler wählt. Festlegung:
- 8' spielt die Note des Generators in ihrer Tonhöhe, 16' eine Oktave tiefer, 32' zwei Oktaven tiefer und so weiter.
- Jedes Preset hat zusätzlich eine **Oktave** (−2 bis +2), die es in die richtige Lage bringt. Ein Bass-Preset mit 32' hat zum Beispiel +2, damit es nicht zwei Oktaven unter dem Generator brummt.
- Die Oktave steht im Panel und lässt sich ändern.

### Rechenlast

Kein Thema für Desktop-Rechner (Überschlag: unter 1 % eines Kerns je Stimme, neben bis zu drei NAM-Modellen). Gemessen wird trotzdem, siehe Tests.

## Presets

- **Werk-Presets** stehen in `sound.json`, je Preset alle Werte der Front plus Art (Bass oder Lead) und Oktave.
- **Quelle:** die 44 Patch Sheets aus dem Handbuch des Model D (Moog, 2016), abgelesen in `patches.json`, dazu die Anleitungen von MusicRadar und aus dem Moog-Forum. Ausgewählt wird beim Bauen nach Gehör: je 6 bis 8 für Bass und Lead.
- **Kandidaten Bass:** Midnight Funk, Air Bass, Sawyer Bass, Kraft Bass, Bubble Bass, More Bounce Bass, Sub Bass, Soft Rez Bass, der klassische Drei-Oszillator-Bass (MusicRadar).
- **Kandidaten Lead:** Nothin' Lead, Classic Stanley, '70s Violin Lead, Fuzz Lead, 3-Square Lead, Sync-Strike, Square Meow, West Coast Ghost Lead, Outlaw, das einfache und das erweiterte Lead (MusicRadar).
- **Namen:** eigene, beschreibende Namen (z. B. „Funk-Bass“, „Sub-Bass“, „Pfeif-Lead“), nicht die Moog-Namen. „Minimoog“ und „Moog“ sind Marken; die Stimme heißt in der App „Synth (Model D)“ oder „Mono-Synth“. Meine Setzung.
- Die Hüllkurven-Zeiten der Sheets sind nur geschätzt (die Skala ist nicht gleichmäßig). Sie werden beim Bauen nach Gehör nachgestellt.

## Im Song und in der App

- **Stimme:** neue Stimmen `bass/modeld/mono` und `lead/modeld/mono` (Name der Stimme: meine Setzung), wählbar in der „Stimme“-Auswahl des Moduls.
- **Zustand je Schicht** (`state.synths.<schicht>`): alle Werte der Front (eine Kopie, siehe Setzung 2), Name und Herkunft des Presets (Werk oder eigenes) und ob der Stil es gewählt hat. „geändert“ zeigt an, dass Werte vom Preset abweichen.
- **Der Spieler** bekommt die fertigen Werte über `tuning()` (`synth/<schicht>`), so wie heute die Amps. Drehen wirkt sofort, ohne Neustart der Wiedergabe.
- **Eigene Presets** gelten für die ganze App und liegen in einer eigenen Datei neben `nam.json` (`synth.json`). Speichern unter einem Namen, Überschreiben, Umbenennen, Löschen. Ein beschädigtes `synth.json` wird vor dem ersten Überschreiben als `synth.damaged.json` aufgehoben (wie `nam.json`).
- **Profile:** Ein gespeichertes Profil nimmt die Werte des Synths mit, so wie die Amp-Werte. Es klingt nach dem Laden gleich, auch wenn das eigene Preset inzwischen gelöscht ist.
- **Gespeicherte Songs** klingen wie vorher: Wer keinen Synth gewählt hat, bekommt keinen.

## Die automatische Wahl durch den Stil

- Jeder Stil sagt in `music.json`, mit welcher Wahrscheinlichkeit Bass und Lead ein Synth werden und welche Presets passen (z. B. Funk: Bass öfter Synth mit Funk- und Bubble-Bass; Dreamy und Psych: Lead öfter Synth; Hardrock und Pop-Punk: selten).
- Gewürfelt wird je Song mit der Variante, so wie die automatische Amp-Wahl: gleiche Variante, gleiche Wahl.
- Eine Hand-Wahl bleibt bis zum nächsten Stilwechsel, wie bei den Amps.
- Die Zahlen sind ein Startvorschlag und werden nach Gehör eingestellt. Neue Songs mancher Stile klingen damit anders als bisher; gespeicherte nicht.

## Setzungen nach der Durchsicht (meine, nicht vom Nutzer)

Ein Prüfer hat den Entwurf gelesen. Seine fünf Fragen sind so entschieden, jeweils nach dem Vorbild der Amps:

1. **Klang-Regler, Tags und Effekte der Schicht.** Die Synth-Stimme nutzt keinen der heutigen Klang-Werte der Schicht (`bass.cutoff`, `bass.resonance`, `bass.sub`, `bass.pluck`, `bass.roundness`; in `sound.json` `uses` leer). Im Modul stehen an ihrer Stelle die drei Schnellregler. Tags eines Stils, die Cutoff oder Resonanz verschieben („resonant“, „round“, „sub“), wirken auf den Synth nicht: das Preset bestimmt den Filter. Die Effekte hinter jeder Stimme (Fuzz, Overdrive, Verzerrung, Vibrato, Chorus; `timbre.cpp` `ALWAYS_ON`) bleiben, wie bei allen Stimmen. Grund: ein Preset soll so klingen, wie es eingestellt ist; die Effekte sind Sache des Stils, nicht der Stimme.
2. **Der Song hält eine Kopie.** Ein Song (Sitzung, letzte Sitzung, Profil) speichert alle Werte des Synths, dazu Name und Herkunft des Presets für die Anzeige. Überschreiben oder Löschen eines eigenen Presets und eine spätere Änderung an einem Werk-Preset ändern gespeicherte Songs nicht. „geändert“ vergleicht mit dem Preset, wie es jetzt ist; gibt es das Preset nicht mehr, zeigt die Anzeige den Namen mit „(gelöscht)“, und „Preset zurücksetzen“ ist aus.
3. **Artikulation des Generators beim Lead.** Der Synth spielt das Vibrato, das der Generator langen Tönen gibt (auch am Gerät ist das Vibrato vom Modulationsrad typisch für Leads). Ansätze von unten (Scoops) spielt er nicht, das übernimmt Glide. Der Generator ändert sich dafür nicht; die Stimme lässt die Scoops beim Spielen aus. Nach Gehör zu prüfen.
4. **Würfeln, Hand-Wahl, Schalter.** Würfelt ein Song „kein Synth“, bekommt die Schicht die Stimme, die der Stil ohne Synth gäbe (wie heute `applyStyle`). Wer für Bass oder Lead von Hand eine Stimme wählt (Synth oder nicht), hält diese Wahl bis zum nächsten Stilwechsel; neue Varianten würfeln diese Schicht dann nicht. Der vorhandene Schalter „automatische Wahl“ in den Einstellungen des NAM-Managers gilt für Amps und Synth zusammen und heißt dann allgemeiner (Wortlaut beim Bauen).
5. **Der Schalter „Samples ↔ Synth“.** Die Model-D-Stimme zählt als Synth. Steht der Schalter auf Synth, bleibt ein Model-D-Bass oder -Lead, wie er ist; nur Schichten mit Samples wechseln auf die klassischen Synths. „Samples“ ersetzt auch den Model D durch Samples.

## Die Oberfläche (Skizze)

**Entscheidungen des Nutzers zur Oberfläche (2026-12-20):** Optik der App, Wiedererkennung des Geräts über Reihenfolge und Felder (Stufe B), neu geordnet nach `.superpowers/synth-skizze/b2.html`; die Hüllkurven-Zeichnung läuft beim Drehen mit; der Klang passt sich sofort an (läuft nichts, spielt ein Dreh einen kurzen Ton der Schicht, höchstens alle 0,3 s); das Lead würfelt einen Synth auch, wenn es aus ist, und spielt ihn, sobald es eingeschaltet wird.

**Im Modul**
- In der „Stimme“-Auswahl erscheint „Synth (Model D)“.
- Oben links eine Anzeige mit dem Preset-Namen (wie heute „Amp …“), ein Klick öffnet das Fenster.
- Drei Schnellregler: Bass Cutoff, Emphasis, Kontur; Lead Cutoff, Emphasis, Glide. Sie sind dieselben Werte wie im Fenster.

**Das Fenster**
- Breit, über dem Rack, wie der NAM-Manager. Nur senkrecht scrollbar.
- **Kopf:** Name der Schicht, Preset-Wahl (LCD mit ‹ ›), „geändert“, „Preset zurücksetzen“, „Als eigenes Preset speichern …“, „▶ Anhören“, Schließen.
- **Preset-Liste:** Werk-Presets der Art der Schicht zuerst, dann die eigenen; Wechsel auf die andere Art möglich (ein Lead-Preset auf dem Bass ist erlaubt). Eigene Presets mit „…“-Menü: Umbenennen, Überschreiben, Löschen.
- **Die Front** in fünf Feldern: Steuerung, Oszillatoren, Mischer, Filter und Hüllkurven, Ausgang. Holzrahmen als Wiedererkennung.
- **Abweichungen vom Gerät** (meine Vorschläge, in der Skizze zu sehen): Lage und Wellenform als Segmente statt Drehschalter; Drive statt externem Eingang; Mod.-Rad als Regler; eine kleine Zeichnung der Hüllkurve über ihren Knöpfen.
- **Bedienung:** die vorhandenen Bausteine der App (Drehknopf, LCD-Wahl, LED-Schalter). Pfeiltasten drehen, Doppelklick setzt auf den Wert des Presets zurück.
- **Anhören:** eine kurze feste Phrase (Basslinie oder Lead-Linie) mit den Werten im Fenster, über den Weg der Klangprobe aus dem NAM-Manager. Ein laufender Song hält dabei an.
- Deutsch und Englisch.

## Prüfen

- **Kern, Klang:** Tonhöhe jeder Lage und Wellenform; Aliasing unter einer Schwelle bei hohen Tönen; Filter: Cutoff-Verlauf, Selbstschwingung bei hoher Emphasis folgt der Tastatur; Hüllkurven-Zeiten; Glide-Zeit; keine NaN, keine Denormals; gleiches Ergebnis bei gleichem Song; kein Knacks bei Tonwechsel und Preset-Wechsel (Sprung im Signal unter einer Schwelle); Rechenzeit je Stimme gemessen.
- **Kern, Sitzung:** Stimme wählen, Preset wählen, Werte ändern („geändert“), zurücksetzen, eigene Presets speichern, umbenennen, löschen; `synth.json` und `synth.damaged.json`; Profile nehmen die Werte mit; der Stil würfelt mit der Variante; gespeicherte Songs unverändert.
- **Oberfläche:** Fenster öffnet aus dem Modul, alle Bedienelemente mit Tastatur, kein waagerechtes Scrollen bei 1280 × 720, Schnellregler und Fenster zeigen dasselbe, Anhören startet und endet.
- **Hören:** Hörpaare je Preset für das Urteil des Nutzers; danach löschen.

## Was dem Bauenden überlassen bleibt

- Die genaue Filterform (Huovilainen oder eine andere veröffentlichte Fassung), Art und Faktor der Überabtastung, die Bandbegrenzung der Oszillatoren.
- Die genauen Kurven der Knöpfe (Cutoff in Hz, Zeiten, Glide), solange die Skalen des Geräts gelten.
- Aufteilung in Dateien im Kern und in der Oberfläche, Namen der Aktionen.
- Die Auswahl der Werk-Presets nach Gehör und ihre Namen.
- Die Zahlen der automatischen Wahl je Stil.

## Lizenzen und Quellen

- Kein Code aus GPL-Projekten (CA-72, OpenMini). Sie dürfen zum Vergleichen angehört werden.
- Filter nach den veröffentlichten Arbeiten selbst geschrieben, oder aus MoogLadders nur Dateien mit freier Lizenz (je Datei prüfen und in `native/LICENSES.md` nennen).
- Presets: Knopfstellungen aus dem Moog-Handbuch und aus Artikeln, als eigene Presets mit eigenen Namen.
