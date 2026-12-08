// Akkordfarbe im Modul "Folge": eine Auswahl wie Muster und Aufteilung (state().chordColor), die die aktuelle Folge umfärbt und für neu erzeugte
// Folgen (Tonart, Skala, Variante) gilt; die Regel steht in der Sitzung (Aktion setChordColor). Ihre Liste erklärt jede Farbe (lcd-list.js); das Schloss
// dahinter zeigt, ob die Farbe gehalten ist (state().chordColorFromStyle falsch: eine Wahl hält sie, ein Stilwechsel lässt sie).
import { t } from './i18n/index.js';
import { session, send, holds } from './session.js';
import { $ } from './dom.js';
import { createLcdSelect } from './lcd-select.js';
import { syncHold } from './hold.js';

export function initChordColor() {
  const select = $('color-select');
  for (const color of session.tables.CHORD_COLORS) {
    const option = Object.assign(document.createElement('option'), { value: color });
    option.dataset.i18n = `chordColor.${color}`; // render() schreibt den Namen
    select.append(option);
  }
  const text = (key) => { const s = t(key); return s === key ? undefined : s; }; // fehlt der Text, steht der Eintrag ohne Erklärung
  createLcdSelect(select, { prevKey: 'ui.lcdPrev', nextKey: 'ui.lcdNext', describe: (option) => ({ text: text(`chordColor.${option.value}.hint`) }) });
  select.addEventListener('change', () => send({ action: 'setChordColor', color: select.value }, select));
  const lock = document.querySelector('#chord-color .hold');
  return function renderChordColor() {
    if (!holds(select) && select.value !== session.state.chordColor) select.value = session.state.chordColor;
    // frei, aber gehaltene Akkorde einer Folge lassen sie stehen (der Song hat eine Farbe): der Hinweis sagt es statt „Frei: Der Würfel darf …“
    const waits = session.state.chordColorFromStyle && session.state.progressions.some((p) => p.held.chords);
    syncHold(lock, !session.state.chordColorFromStyle, t('ui.chordColor'), waits ? 'hint.holdColorWaits' : undefined);
  };
}
