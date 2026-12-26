# Nichts geht verloren: Entwurf und Plan

> Ausgeführt mit superpowers:executing-plans in einer Sitzung. Freigabe: Arbeitsliste für die Nacht, Punkt 8 (2026-12-25); weitere Entwürfe gibt die Sitzung selbst frei. Funde `session-3` und `shell-1` der Durchsicht vom 2026-12-22.

**Ziel:** Wer nach dem Stopp weiter am Song arbeitet und die App schließt, findet ihn unter „Weitermachen“ wieder. Und ein Export läuft neben der Arbeit her, statt sie zu sperren.

## Was er sieht

1. **Schließen der App:** „Zuletzt gespielt“ bringt den Song, wie er beim Schließen war, auch wenn er stand oder nie lief. Ein frisch gewürfelter Song, an dem nichts geändert wurde, ersetzt den letzten nicht.
2. **Laufender Export:** Der Dialog hat eine Taste „Im Hintergrund weiter“, Esc tut dasselbe. Nur „Abbrechen“ bricht ab. Die Taste „Export…“ zeigt dann den Stand („42 %“), am Ende „Fertig“ oder „Fehler“ (mehr passt nicht in die Kopfleiste, ohne dass sie umbricht); ein Klick öffnet den Dialog mit dem Ergebnis.
3. **Seitenwechsel:** Wer zu „Eigener Track“ geht und zurückkommt, sieht den Stand wieder, auch das Ende, das er verpasst hat.
4. **Schließen bei laufendem Export:** Die App fragt, ob sie trotzdem beenden soll.

## Aufbau

- **Kern:** Aktion `rememberChanges { bar, at }`: wie `rememberSession`, aber nur, wenn sich der Song seit `start` geändert hat und nicht schon so gemerkt ist. `Memory::fresh` hält die Teile des Songs nach `start` (und nach der ersten Sammlung, die von selbst Amps wählt).
- **Hülle:** Der Destruktor schickt sie, wenn nichts spielt, mit dem Takt des Cursors. `exportAv` kommt nach dem `sync` einer Seite noch einmal; ein Ende, das keine Seite gesehen hat, hebt die Hülle auf. Das Fenster fragt vor dem Schließen.
- **Seite:** `export-dialog.js` hört jede Meldung `exportAv`, auch von einem Export, den die Seite vor ihr begonnen hat.

## Aufgaben

1. **Sitzung.** Test in `test_logic.cpp` (Block „remember changes“): unverändert → nichts, geändert → gemerkt, schon gemerkt → nichts geschrieben, nach `resume` ohne Änderung → nichts, Sammlung nach `start` → nichts.
2. **Hülle und Seite.** Test in `export.spec.js`: Esc lässt den Export laufen, die Taste zeigt den Stand, der Song lässt sich ändern, Seitenwechsel, das Ende. Test in `flow.spec.js`: ändern im Stand, App schließen, „Weitermachen“.
3. **Übergabe, Protokoll, Durchsicht, voller Lauf.**

## Review Focus

- Schließen während die Schlange noch arbeitet; Schließen auf der Seite der eigenen Songs.
- Ein Export, der endet, während der Dialog zu ist oder eine andere Seite steht; ein zweiter Export danach.
- Abbrechen über den wieder geöffneten Dialog.
- Unlesbare oder volle `session.json`.

**Nicht dabei:** Sichern nach jeder Änderung (Absturz, Stromausfall); mehrere Exporte zugleich.
