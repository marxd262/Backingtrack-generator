// „Rückgängig“ und „Wiederholen“ für den ganzen Song (undo und redo der Sitzung, native/PROTOKOLL.md Abschnitt 3): zwei runde Tasten in der freien Ecke über den
// Spurnamen, eine Taste auf der Startseite, solange es etwas zurückzunehmen gibt, dazu Strg+Z und Strg+Y (oder Strg+Umschalt+Z).
import { $ } from './dom.js';
import { readRichness, saveRichness } from './page-storage.js';
import { session, send } from './session.js';

const TYPED = 'textarea, input:not([type="range"], [type="radio"], [type="checkbox"])'; // hier nimmt Strg+Z das Getippte zurück
const WINDOW = 'dialog[open], [popover="auto"]:popover-open, [popover=""]:popover-open'; // ein offenes Fenster (die Profile haben ihr eigenes „Rückgängig“): nichts am Song dahinter

/** Eine Aktion, die einen früheren Song zurückholt: undo, redo, rollBack (roll-on.js). */
export async function step(action) {
  const { richness } = await send({ action });
  if (readRichness() !== null) saveRichness(Math.round(richness * 100)); // sonst schickte die Seite beim nächsten Laden den zurückgenommenen Würfel wieder
}

export function initUndo() {
  for (const [id, action] of [['undo', 'undo'], ['redo', 'redo'], ['start-undo', 'undo']]) $(id).addEventListener('click', () => step(action));
  addEventListener('keydown', (e) => {
    if (!(e.ctrlKey || e.metaKey) || e.altKey || e.target.matches?.(TYPED) || document.querySelector(WINDOW)) return;
    const key = e.key.toLowerCase();
    const action = key === 'z' ? (e.shiftKey ? 'redo' : 'undo') : key === 'y' && !e.shiftKey ? 'redo' : null;
    if (!action) return;
    e.preventDefault();
    step(action);
  });
  return () => {
    const focused = document.activeElement; // eine Taste, die jetzt ruht, gibt den Fokus weiter
    $('undo').disabled = !session.undo;
    $('redo').disabled = !session.redo;
    if (focused === $('undo') && !session.undo) $('redo').focus();
    if (focused === $('redo') && !session.redo) $('undo').focus();
    if (focused === $('start-undo') && !session.undo) $('new-variant').focus();
    $('start-undo').hidden = !session.undo;
  };
}
