# Weiterwürfeln: Entwurf und Plan

> Ausgeführt mit superpowers:executing-plans in einer Sitzung. Freigabe: Der Nutzer hat die Arbeitsliste für die Nacht freigegeben (2026-12-25), weitere Entwürfe gibt die Sitzung selbst frei. Die Beschreibung der Funktion hat er vorher gelesen („Übungsmodus mit neu würfeln nach jedem Durchlauf … weil der hilft den Stil schnell zu wechseln. Hier muss es aber möglichkeiten zu geben was mit rein kommt“).

**Ziel:** Ist der Song zu Ende, beginnt ein neu gewürfelter. Der Nutzer stellt ein, was dabei neu wird und welche Stile vorkommen.

## Was er sieht

Auf der Spielseite im Modul „Tonart“, unter Tempo und Stil: eine Taste „Weiterwürfeln“ mit Licht (an oder aus). Sie öffnet ein Fenster:

    Weiterwürfeln                         [An]
    Neu bei jedem Durchlauf
    [Stil] [Akkordfolge] [Tonart] [Tempo] [Instrumente]
    Stile im Topf                 [alle] [keine]
    [Funk-Rock] [Blues] [Reggae] ...
    [Voriger Song]

In den letzten vier Takten steht darunter „Gleich: Reggae, G Moll, 76 bpm“. „Voriger Song“ tauscht mit dem Song davor, ein zweiter Klick geht wieder vor.

## Regeln

| Schalter | an | aus |
|---|---|---|
| Stil | einer aus dem Topf, nicht der laufende (außer er ist der einzige). Topf leer: der Stil bleibt | bleibt |
| Tempo | aus der Spanne des Stils, wie „Überrasch mich“ | bleibt, auch mit neuem Stil |
| Tonart | neuer Grundton und neue Skala; ohne „Akkordfolge“ nur der Grundton und eine Skala derselben Art (Dur bleibt Dur), die Folge wandert mit | bleibt |
| Akkordfolge | neu gewürfelt; was festgehalten ist, bleibt | dieselben Akkorde |
| Instrumente | die Stimmen und Amps des Stils, die automatischen neu gewürfelt | Stimmen, Schichten, Amps und Klang bleiben; die Fülle kommt mit dem Stil |

- Eine neue Variante gibt es immer: Rhythmus und Form werden neu, gesperrte Teile bleiben. Taktart, Lautstärken und Profile bleiben.
- Voreinstellung: alle fünf an, alle Stile im Topf, das Ganze aus. Die Auswahl bleibt über einen Neustart (`rollon.json`), das An nicht: Die App soll beim Start nicht von selbst weiterspringen.
- Zwischen zwei Songs liegt ein Atemzug von etwa 0,3 s. Nahtlos bräuchte eine zweite Engine, und mit neuem Tempo und neuer Tonart hilft die Lücke beim Umdenken.

## Aufbau

- **Kern, Sitzung:** `setRollOn { on?, change?, styles? }`, `rollOn { variant, style, tempo, scale, root }` (Zufallszahlen von außen wie `surprise`), `rollBack`. `state.rollOn` steht nur da, wenn etwas eingestellt ist, `state.canRollBack` nur mit einem Song davor: Ohne die Funktion bleibt der Zustand, wie er war.
- **Kern, Transport:** `setEnd (beats)`: Das laufende Spiel endet dort, wie eine Vorschau (`endBeats`).
- **Hülle:** Ist es an, endet das Spiel am Ende des Durchlaufs. Der Takt des Editors merkt das Ende und schickt `rollOn` durch die Warteschlange; danach spielt der neue Song von vorn. In den letzten vier Takten würfelt eine Kopie der Sitzung mit denselben Zahlen vor (für „Gleich: …“ und damit die Klänge schon geladen sind). Meldung an die Seite: Ereignis `next` und `playing` bleibt wahr.
- **Seite:** `roll-on.js`.

## Aufgaben

1. **Sitzung.** Test in `test_logic.cpp`, Block „roll on“: jeder Schalter allein und alle zusammen, Topf, Festgehaltenes, dieselben Zahlen geben denselben Song, `rollBack` hin und her, ungültige Aktionen, Speichern, Zustand ohne die Funktion unverändert (eingefrorene Werte).
2. **Transport und Hülle.** Test in `test_engine.cpp` (`setEnd`: auf den Frame genau, vor und nach dem Ende gesetzt, zurückgenommen, neues Spiel ohne Ende).
3. **Seite.** Test `roll-on.spec.js`: Fenster, Schalter, Topf, ein kurzer Song läuft durch in den nächsten, die Taste bleibt „Stopp“, „Gleich: …“ stimmt mit dem, was kommt, „Voriger Song“, Stopp kurz vor dem Ende, Aus kurz vor dem Ende.
4. **Übergabe, Protokoll, Durchsicht, voller Lauf.**

## Review Focus

- Stopp, Aus oder eine Änderung am Song in den letzten vier Takten oder im Atemzug.
- Spulen und Klick in den Verlauf über das Ende hinweg.
- Eine Vorschau (Akkord anhören, NAM-Probe) am Ende des Songs.
- Seitenwechsel zu den eigenen Songs, während es an ist.
- Export, während es weiterwürfelt.

**Nicht dabei:** Einzähler (Punkt 10), mehr als ein Song zurück (Punkt 12), Wiederholungen je Song.
