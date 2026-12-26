# Entwurf: Pegel an den Amps und NAM-Profile

Stand 2026-12-18. **Vom Nutzer freigegeben am 2026-12-18** („ja, schreib den plan“). Plan: `docs/superpowers/plans/2026-12-18-pegel-und-nam.md`. Gebaut: Teil 1 (nur die Bässe, siehe dort), Teil 2, Teil 3 (nach seiner Skizzen-Durchsicht „Das passt“ und dem Auftrag vom 2026-12-18, mit EQ und Qualität; Stand und Setzungen in `native/UEBERGABE.md`). Zweig `feat/nam-amps` ab `develop` `d907bd1`.

## Anlass und Ziel

Der Nutzer (2026-12-18): Die Amp-Presets haben oft zu viel Drive, auch Clean zerrt an, weil das Signal zu heiß ankommt; bei Songs mit Dynamik ist das ein Problem. Statt Amp + IR schlägt er NAM vor (Neural Amp Modeler, Architektur A2). Mitliefern darf die App öffentliche Profile nicht ohne Erlaubnis (Recherche unten); damit kann er leben: „Dann können Nutzer eigene NAM-Profile hinzufügen.“ Dazu will er, „wenn möglich, per Knopf leicht NAM-Profile durchsuchen und hinzufügen, direkt über die API. Der Widerstand sollte so gering wie möglich sein“, und fragt, ob empfohlene Amps hinterlegt werden können, die der Nutzer als Bündel nachlädt.

**Ziele**
1. Clean bleibt clean, ein kräftiger Anschlag kippt nicht mehr. Das gilt für die eigenen Presets und für NAM gleich.
2. Jeder Amp-Wähler (Akkorde, Lead, Bass) kann ein NAM-Profil spielen, aus einer Datei oder direkt von TONE3000.
3. Möglichst wenige Schritte: einmal anmelden, dann Knopf, auswählen, fertig.
4. Empfehlungen je Art (Clean, Crunch, …), die der Nutzer mit einem Klick holt.

**Keine Ziele:** NAM-Profile mitliefern; eigene Profile aus Helix weitergeben; ein eigenes IR (ein NAM-Profil „amp-cab“ enthält die Box); eigenes Training in der App.

**Darf nicht passieren:** ein Song oder Profil, das ohne das NAM-Profil nicht mehr spielt oder stumm ist; ein Export, der anders klingt als die Wiedergabe; ein Zugangsschlüssel, der im Klartext in einer Datei liegt, die der Nutzer weitergibt (Profil-Export).

## Was die Recherche ergab (2026-12-18)

| Frage | Antwort | Quelle |
|---|---|---|
| Abspielcode | NeuralAmpModelerCore (C++), MIT. A2 seit v0.5.x, schneller Pfad A2-Lite und A2-Full ab v0.5.1, aktuell v0.6.2. Abhängig von Eigen und nlohmann/json (deren Lizenzhinweise beilegen). | GitHub sdatkinson/NeuralAmpModelerCore, Releases |
| Eine A2-Datei, zwei Größen | Ja („slimmable“), Wahl über `SetSlimmableSize` | TONE3000-Leitfaden A2, Releases v0.5.0/v0.5.2 |
| Rechenlast | A2-Full 30–40 % unter A1-Standard; ein Mac der M-Serie spielt rund 64 A2-Full gleichzeitig (Herstellerangabe) | TONE3000 |
| Öffentliche Profile mitliefern | Nein ohne schriftliche Erlaubnis von TONE3000 und Ersteller | Nutzungsbedingungen, API-Bedingungen |
| Anmeldung | Jeder Nutzer braucht ein TONE3000-Konto. OAuth 2.0 mit PKCE; die App trägt nur den öffentlichen Schlüssel (`t3k_pub_…`). Rückruf über `http://127.0.0.1/…` wird immer angenommen, auch aus einer eingebetteten WebView; JUCE-Beispiel liegt bei TONE3000. | tone3000.com/api, github.com/tone-3000/api (Ordner `juce`) |
| Suchen | Eigene Auswahlseite von TONE3000 (`prompt=select_tone`, Filter `gears`, `format=nam`, `architecture`, `calibrated`, `preview` zum Vorhören); Rückgabe `tone_id`. Eigene Suche über die API ist stark begrenzt und für freie Apps nicht vorgesehen. | tone3000.com/api |
| Gespeicherte IDs laden | `prompt=load_tone&tone_id=…`, ausdrücklich „für Apps, die Tone-IDs speichern, etwa in Presets“ | github.com/tone-3000/api |
| Herunterladen | `GET /api/v1/models?tone_id=` → `model_url` (mit Zugangsschlüssel) | tone3000.com/api |
| Pflichten der freien Stufe | „Powered by TONE3000“ nach deren Vorgaben, Link auf tone3000.com, Namen der Ersteller und Lizenz nicht verstecken, Suche und Auswahl unter TONE3000-Marke, Gegenwerbung nach deren Richtlinien. Die Seiten „Design Requirements“ und „Cross-Promotion“ habe ich nicht gelesen. | API-Bedingungen |
| Grenzen | „Nur herunterladen, wenn ein Nutzer es verlangt“, „nicht in großen Mengen laden, spiegeln oder den Katalog zwischenspeichern“, „nicht vorab auf Geräte laden oder mit dem Produkt bündeln“. 100 Anfragen je Minute. | API-Bedingungen |
| Frei oder kommerziell | Frei: nicht kommerziell (Open Source, Community-Werkzeuge). Kommerziell: bezahlt oder zu einem bezahlten Produkt; braucht Vertrag und Abnahme. | README tone-3000/api |
| Kalibrierter Eingangspegel | Filter `calibrated` in der Auswahl. Ein Feld je Modell dafür ist nicht dokumentiert; laut Leitfaden sind die Trainingsdaten auf −18 dB RMS normiert (nur aus einer Zusammenfassung, nicht wörtlich gelesen). | TONE3000 |

**Zur Frage nach dem Bündel:** Eine Liste von Tone-IDs in der App, die einzeln über `load_tone` geladen werden, ist genau der dokumentierte Zweck dieses Ablaufs. „Alle Empfehlungen mit einem Klick“ lädt dagegen mehrere Profile auf einmal. Das berührt „nicht in großen Mengen“ und „nicht bündeln“, und ob die freie Stufe die dafür nötigen Abfragen je ID nutzen darf, steht nicht fest. **Das klärt eine Mail an support@tone3000.com**; bis zur Antwort gibt es die Empfehlungen einzeln (siehe Teil 4).

## Wege

| Weg | Was | Für | Gegen |
|---|---|---|---|
| A | nur den Pegel richten, eigene Presets bleiben | billig, hilft allen sofort | Dynamik bleibt die einer festen Kurve |
| B | A + NAM aus Datei | kein Konto, keine Fremdregeln | hoher Widerstand: Profil im Browser suchen, laden, in der App öffnen |
| **C** | **A + NAM aus Datei + TONE3000 in der App + Empfehlungen** | geringster Widerstand, sein Wunsch | Konto nötig, Pflichten der API, Mail an TONE3000 für „alle auf einmal“ |

Gewählt: **C**, in vier Teilen, jeder für sich nutzbar und als eigener Zweig auf `develop` zusammenführbar.

## Teil 1: Pegel

**Gemessen am 2026-12-18** (`native/tools/amp-levels.mjs`, sechs Stile, am Eingang des Amps): Die Bässe kamen 3 bis 6 dB heißer an als die Clips, auf die die Presets angepasst wurden (Spitzen −0,5 bis −3 dBFS statt −6), die gitarrenartigen Stimmen 0 bis 7 dB leiser. **Gebaut:** nur der Abgleich der Bässe (`sound.json` `amps.input`, danach 0,0 dB Abweichung). Die Gitarren auf den Bezug zu heben, würde die Amps stärker zerren, gegen seine Klage; ihr Anzerren im Clean liegt also nicht am Pegel, sondern wohl an der festen Kurve des Modells. Statt neuer Gain-Startwerte gibt es Hörpaare mit 6 dB weniger Gain für Clean; er entscheidet. Seine Gitarrenaufnahme als Bezug steht weiter aus.

**Befund:** Die Presets sind an seine Helix-Renders angepasst. Die Eingangsdateien hatten Spitzen bei −6 dBFS, „ungefähr wie eine Gitarre am DI“; ob seine Gitarre dort liegt, ist nie beantwortet worden. Die feste Kurve der Clean-Presets braucht 22 bis 27 dB Drive, um Helix nachzuahmen; schon damals klang Clean erst mit −12 dB Gain sauber. Die Stimmen kommen zudem unterschiedlich laut am Amp an (Samples, Anschlagsstärke, Pegel der Songteile).

**Ein Bezug für alle:** Jede Stimme, auf der ein Amp spielt, bekommt einen festen Eingangsabgleich, so dass ihr Signal am Amp-Eingang im Mittel auf einem gemeinsamen Bezugspegel liegt. Der Bezug ist ein DI-Pegel in dBFS RMS, gemessen über die Songs aller Stile mit dieser Stimme, ohne Amp.
- **Den Bezug stellt seine Gitarre:** Er spielt 30 s seine eigene Gitarre trocken über sein Interface ein, normal und kräftig. Ihr RMS ist der Bezug. Ohne Aufnahme: −18 dBFS RMS (die Normierung der NAM-Trainingsdaten laut Leitfaden, unbestätigt).
- **Eigene Presets:** Der Abgleich ändert, wie heiß sie angefahren werden. Die Startwerte von Gain je Preset werden danach neu gesetzt: Clean und Warm so, dass ein kräftiger Anschlag höchstens leicht anraut, die anderen so, dass sie im Mittel so zerren wie heute (gemessen am Klirranteil). Danach Hörpaare je Preset: heute gegen neu, mit einem leisen und einem lauten Teil.
- **NAM:** bekommt dasselbe abgeglichene Signal. Ein NAM-Profil ist ja auf einen echten DI-Pegel trainiert.
- **Lautstärke nach dem Amp:** Jeder Preset und jedes NAM-Profil wird auf dieselbe Lautheit nachgeregelt (einmal beim Laden mit einem festen Prüfsignal gemessen), damit ein Wechsel nicht springt. Bei den eigenen Presets gibt es das schon (`level`, `gainLevels`).

## Teil 2: NAM abspielen und aus Datei laden

- **Kern:** NeuralAmpModelerCore als Abhängigkeit (feste Version ≥ 0.6.2, Lizenzhinweise in `native/LICENSES.md`). Ein NAM-Amp ist eine weitere Art von Amp neben `AmpRun`: Eingang abgleichen, Gain (dB vor dem Modell), Modell, Lautheitsausgleich, Ton (das Höhenregal von heute), beim Bass die Mischung mit dem trockenen Signal wie heute.
- **Mono:** Ein NAM-Amp verarbeitet die Mitte der Schicht und gibt sie auf beide Seiten, wie ein echter Amp. Das halbiert die Rechenlast gegenüber zwei Kanälen. Ob die Stimmen heute am Amp stereo ankommen, prüft der Bau; falls ja, ist das eine hörbare Änderung, die in die Hörpaare gehört.
- **Größe:** A2-Profile laufen als Lite, solange die Messung der Rechenlast keine Luft für Full zeigt (drei Schichten, zwei Generationen beim Überblenden, dazu der Export). A1-Profile spielen, wie sie sind.
- **Abtastrate:** NAM-Profile sind für 48 kHz trainiert. Läuft das Gerät mit einer anderen Rate, wird für den Amp umgerechnet. Ob der Kern das seit v0.6.0 („variable sample rate“) selbst kann, prüft der Bau; sonst rechnet die App um.
- **Laden:** Im Amp-Fenster unter dem Wähler „NAM-Datei laden …“ (Dateidialog) und Ziehen und Ablegen einer `.nam` auf das Amp-Fenster. Die Datei wird in den Speicherordner der App kopiert (`%APPDATA%\BackingtrackGenerator\nam\`, Name nach dem Inhalt, so liegt dieselbe Datei nur einmal da) mit einer kleinen Beschreibung daneben: Name, Herkunft (Datei oder TONE3000 mit Tone-ID, Ersteller, Lizenz, Link), Art (Gitarre oder Bass), Architektur.
- **Wähler:** Der Amp-Wähler zeigt zuerst die eigenen Presets, darunter „NAM“ mit den geladenen Profilen dieser Art. Ein Profil lässt sich dort wieder entfernen.
- **Song und Profil:** speichern den Amp als `nam:<Inhaltskennung>` und dazu den eigenen Preset, den der Stil vorschlägt. Fehlt die Datei (anderer Rechner, gelöscht), spielt dieser Preset, und das Amp-Fenster sagt, welches Profil fehlt; mit TONE3000-Herkunft gibt es den Knopf „neu laden“ (Teil 3, `load_tone`).
- **Export:** Er rendert mit demselben Kern, also mit NAM. Die Prüfung „Export klingt wie Wiedergabe“ bekommt einen Fall mit NAM.
- **Tests:** Ein kleines frei lizenziertes oder selbst erzeugtes Test-Modell (ein lineares NAM-Modell aus einer WAV kann der Kern seit v0.6.0 bauen) prüft Laden, Abspielen, Fehlen und Export, ohne ein fremdes Profil ins Repository zu legen.

## Teil 3: TONE3000 in der App

- **Ein Knopf** „Bei TONE3000 suchen“ im Amp-Fenster. Er öffnet ein eigenes Fenster der App mit der Auswahlseite von TONE3000 (`prompt=select_tone`, `format=nam`, `gears=amp-cab` bzw. `amp`, mit Vorhören). Beim ersten Mal meldet sich der Nutzer dort an; das Fenster behält die Anmeldung. Nach der Wahl schließt es sich, die App lädt das Modell (A2, wo vorhanden), legt es wie in Teil 2 ab und wählt es gleich aus.
- **Anmeldung:** OAuth mit PKCE und Rückruf auf `http://127.0.0.1/callback`, abgefangen im Fenster, wie im JUCE-Beispiel von TONE3000. Der Erneuerungsschlüssel liegt verschlüsselt für den Windows-Benutzer (DPAPI) im Speicherordner, nie in Songs, Profilen oder Exporten. „Abmelden“ im Amp-Fenster löscht ihn.
- **Pflichten:** „Powered by TONE3000“ mit Logo nach deren Vorgaben im Fenster und am Knopf; zu jedem TONE3000-Profil im Amp-Fenster Ersteller, Lizenz und ein Link auf die Seite des Profils; ein Link auf tone3000.com in den Lizenzhinweisen der App. Die Seiten „Design Requirements“ und „Cross-Promotion“ werden vor dem Bau gelesen und hier nachgetragen.
- **Ohne Netz:** Geladene Profile liegen lokal und spielen weiter; nur der Knopf sagt dann, dass keine Verbindung besteht.
- **App-Schlüssel:** Den öffentlichen Schlüssel legt der Nutzer in seinem TONE3000-Konto an (Einstellungen → API Keys). Er steht im Quelltext der App, wie vorgesehen; der geheime Schlüssel wird nicht gebraucht.

### Vorgaben von TONE3000 (gelesen 2026-12-18, tone3000.com/api, „Design Requirements“ und „Cross-Promotion“)

Sie gehen weiter als oben angenommen und brauchen seine Entscheidungen, bevor Teil 3 gebaut wird:
- **Einstieg** dort, wo der Nutzer einen Klang wählt (bei uns: das Amp-Fenster). Wer nicht angemeldet ist, sieht vorher eine **Partnerschaftsseite** (Vorschlag von TONE3000: „[Marke] has partnered with TONE3000 to give you access to a massive library …“), dann „Weiter“ zur Anmeldung mit E-Mail und 6-stelligem Code.
- **Logo:** Der Nutzer sieht zuerst das volle TONE3000-Logo (Partnerschaftsseite, Kopf von Listen), erst danach das kurze T3K-Zeichen (Knöpfe, Markierung am geladenen Amp). Nur die offiziellen Dateien (`TONE3000%20Logos.zip`); Größen und Schutzraum nennt die Seite nicht. Den Satz „Powered by TONE3000“ verlangt die API-Seite nicht (die API-Bedingungen nennen ihn; beides vor dem Bau klären).
- **Am geladenen Amp:** Tone-Bild und T3K-Zeichen, wo Platz ist auch Titel, Art (Amp, Amp + Cab), Format und Ersteller.
- **Listen und Details** (falls wir eigene zeigen): Bild, Titel, Art, Format, Ersteller mit Name (`display_name`, sonst `username`) und Avatar, TONE3000-Marke; immer ein Weg zum ganzen Katalog über die Auswahlseite.
- **Gegenwerbung:** auf der Produktseite das volle Logo, der Nutzen, ein Link auf tone3000.com; bei Ankündigungen TONE3000 nennen.
- **Technisch** bestätigt: Rückruf mit `code`, `state`, `tone_id` (oder `canceled=true`, `error`); danach `GET /api/v1/tones/{id}`, `GET /api/v1/models?tone_id=…&architecture=2`, Download über `model_url` mit `Authorization: Bearer`. Das offizielle JUCE-Beispiel öffnet die Auswahl bevorzugt im System-Browser (Rückruf an einen lokalen Port) und hält die Schlüssel in DPAPI.

## Teil 4: Empfohlene Amps

- **Eine Liste in den Daten der App** (`sound.json`): je Art (Gitarre: clean, warm, chime, crunch, drive, highgain, metal, fuzz; Bass: warm, growl, drive) eine Tone-ID mit Namen und dem eigenen Preset, den sie ersetzt. Nur IDs, keine Dateien.
- **Im Amp-Fenster:** „Empfohlen“ zeigt die Einträge der Art; ein Klick holt das eine Profil über `load_tone` (einzeln, auf Wunsch des Nutzers, wie vorgesehen) und wählt es aus. Ist es schon da, wird es nur gewählt.
- **„Alle Empfehlungen laden“ ist zurückgestellt** (Nutzer, 2026-12-18: „die bundles sind für mich erstmal unwichtiger. einzeln herunterladen ist ok“). Keine Mail an TONE3000 dafür.
- **Die Auswahl der Einträge:** Ich suche je Art Kandidaten (A2, kalibriert, verifiziert, viele Downloads), er hört sie in der Auswahlseite vor und entscheidet.

## Reihenfolge und Prüfung

Teil 1 zuerst (hilft sofort, und alles Weitere misst gegen denselben Bezug), dann 2, 3, 4. Jeder Teil: Tests rot vor dem Code, eingefrorene Klangwerte nur dort neu, wo sich der Klang gewollt ändert, ganze Oberflächen-Suite, Hörpaare mit leisen und lauten Stellen, danach löschen.

## Offen beim Nutzer

1. ~~Ist die App frei?~~ **Ja** (Nutzer, 2026-12-18): die freie Stufe von TONE3000, ohne Vertrag und Abnahme.
2. ~~API-Schlüssel~~ **Liegt vor** (2026-12-18, `t3k_pub_LY-o…`; öffentlich, kommt beim Bau von Teil 3 in den Quelltext). TONE3000 nimmt ihn an (die Anmeldung leitet auf ihre Seite weiter, ein erfundener Schlüssel bekommt `invalid_client`). **Modelle holen nach der Auswahl:** Das offizielle JUCE-Beispiel von TONE3000 ruft in seinen Demos für Auswahl und Laden `GET /api/v1/tones/{id}` und `GET /api/v1/models?tone_id=` auf; wir gehen davon aus, dass das in der freien Stufe geht (Nutzer: „wir gehen erstmal davon aus das das get geht“). Endgültig zeigt es der erste echte Lauf mit seiner Anmeldung.
3. **Eine Aufnahme seiner Gitarre** (30 s trocken, normal und kräftig) als Bezug für den Pegel.

## Meine Setzungen (Kosten, falls falsch)

1. NAM mono pro Schicht. Kosten: zweiter Kanal, doppelte Rechenlast.
2. Lite als Standard für A2. Kosten: eine Zeile, sobald die Messung Luft für Full zeigt.
3. Fehlendes Profil spielt den vorgeschlagenen eigenen Preset statt Stille. Kosten: eine Regel.
4. Profile im Speicherordner der App, nicht neben den Songs. Kosten: ein Profil, das man auf einen anderen Rechner trägt, braucht das NAM-Profil erneut (über „neu laden“).
5. Teil 1 ändert den Klang der eigenen Presets für alle Songs. Kosten: alte Songs klingen sauberer als gespeichert; das ist der Zweck.

## Für den Bau offen

Der Zustand, der den Amp beschreibt (heute `amps[layer].preset`), die Form der Beschreibungsdatei, die Wahl der Lautheitsmessung, die Einbindung des Kerns in CMake, das Verhalten beim Überblenden zweier Generationen mit NAM.
