// Schloss an einem Feld, das ein Würfel ändern kann: eine Taste mit zwei Zuständen (gehalten: der Würfel lässt das Feld stehen). Der Baustein bleibt klein, damit
// andere Bausteine ihn später übernehmen: initHolds hängt einen Klick-Zuhörer an eine Wurzel und schickt toggleHold, syncHold zeigt den Zustand.
// Ein Schloss ist <button class="hold" data-hold="<Feld>">, mit data-progression="<Index>" gilt es der Folge mit diesem Index (die Schlösser der Akkorde je Zeile und die der vier Stellen).
import { t } from './i18n/index.js';
import { send } from './session.js';
import { setAttr, pressed } from './dom.js';

// offener und geschlossener Bügel; welcher zu sehen ist, entscheidet das CSS über aria-pressed
const LOCK = '<svg viewBox="0 0 14 14" class="open" aria-hidden="true"><rect x="3" y="6.5" width="8" height="5.5" rx="1"/><path d="M4.8 6.5V3.9a2.2 2.2 0 0 1 4.4 0v.7"/></svg>'
  + '<svg viewBox="0 0 14 14" class="closed" aria-hidden="true"><rect x="3" y="6.5" width="8" height="5.5" rx="1"/><path d="M4.8 6.5V4.6a2.2 2.2 0 0 1 4.4 0v1.9"/></svg>';

/** Ein Klick auf eine Taste `.hold` in `root` schaltet das Schloss um (Aktion toggleHold). */
export function initHolds(root) {
  root.addEventListener('click', (e) => {
    const button = e.target.closest('.hold');
    if (!button || !root.contains(button)) return;
    const { hold: field, progression } = button.dataset;
    send({ action: 'toggleHold', field, ...(progression === undefined ? {} : { progression: Number(progression) }) }, button);
  });
}

/** Zeigt den Zustand: Bild (einmal), aria-pressed, der Name „<name> halten“ und der Hinweis, was der Zustand heißt und was ein Klick tut. `name`: der Name des Felds.
 *  `lockedHint`: der Schlüssel eines Hinweises statt des üblichen: wenn sich das Schloss nicht klicken lässt (es verspricht dann keinen Klick), oder wenn
 *  der Würfel ein freies Feld trotzdem stehen lässt (die Akkordfarbe, chord-color.js). */
export function syncHold(button, held, name, lockedHint) {
  if (!button.firstChild) button.innerHTML = LOCK;
  pressed(button, held);
  const hint = lockedHint ?? (held ? 'hint.holdOn' : 'hint.holdOff');
  setAttr(button, 'aria-label', t('ui.holdField', { name }));
  setAttr(button, 'data-i18n-hint', hint); // setAttr: ein Schreiben desselben Werts schlösse den sichtbaren Hinweis
  setAttr(button, 'aria-description', t(hint)); // render() schreibt es erst im nächsten Zug
}
