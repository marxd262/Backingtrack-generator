// Die Leertaste startet und stoppt, auf beiden Seiten: die Hand liegt auf der Gitarre, nicht auf der Maus. Wer mit der Maus arbeitet, startet und stoppt immer (sonst würfelte
// sie nach einem Klick auf den Würfel noch einmal). Wer mit der Tastatur unterwegs ist, löst mit ihr aus, was den Fokus hat.
const TYPES = 'input:not([type="range"], [type="radio"], [type="checkbox"]), textarea, [contenteditable], [role="listbox"]:popover-open, [role="treeitem"]'; // hier gehört sie immer dem Element
const ACTS = 'button, select, a[href], summary, input[type="radio"]:not(:checked), input[type="checkbox"], [role="option"], [role="button"], [role="radio"], [role="tab"]';

// press: startet oder stoppt; false: es gibt nichts zu starten
export function initSpaceKey(press) {
  let byMouse = false; // nicht :focus-visible: die Leertaste selbst lässt eine angeklickte Taste dazu passen
  let pressed = false;
  document.addEventListener('pointerdown', () => { byMouse = true; }, true);
  document.addEventListener('keydown', (e) => {
    if (e.code !== 'Space') { // nur was den Fokus weiterbewegt, macht den Nutzer zum Nutzer der Tastatur: nicht Esc in einem angeklickten Fenster, nicht Alt+Tab
      if (e.key === 'Tab' || (e.key.startsWith('Arrow') && e.target.matches('button, [role="option"]'))) byMouse = false;
      return;
    }
    if (e.ctrlKey || e.altKey || e.metaKey || document.querySelector('dialog[open]') || e.target.matches(TYPES) || (!byMouse && e.target.matches(ACTS))) return;
    if (!e.repeat && press() === false) return;
    pressed = true;
    e.preventDefault();
    e.stopPropagation(); // eine angeklickte Liste ginge sonst auf
  }, true);
  document.addEventListener('keyup', (e) => { // ebenso beim Loslassen
    if (e.code !== 'Space' || !pressed) return;
    pressed = false;
    e.preventDefault();
  }, true);
}
