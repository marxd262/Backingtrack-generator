// Akkordfolgen bearbeiten: eine Zeile je Folge (index.html, .prog-line) mit dem Buchstaben (nur bei mehreren Folgen), dem Schloss der Akkorde (hold.js, state().progressions[i].held.chords)
// und den Chips im Raster (.prog-grid). Klick auf einen Akkord wählt seine Folge und entfernt ihn (nie leer; bei einem geteilten Takt nur dessen zweiten); die zweistufige Auswahl (erst
// ein Grundton der Tonart, dann eine Akkordart) fügt an die gewählte Folge an, "+" steht hinter ihrem letzten Chip. Die Folgen mit Namen, Stufen und Rollen gibt position(), die Akkordarten
// je Grundton derived(), den Hinweis "Folge voll" und die Zahl der Ablehnungen state(); die Regeln stehen in der Sitzung (addChord, removeChord). Welche Folge gewählt ist, steht in progression-code.js.
import { t } from './i18n/index.js';
import { session, send } from './session.js';
import { $, setText, setAttr, pressed } from './dom.js';
import { syncHold } from './hold.js';
import { selectedProgression, chooseProgression, onChoose, letterOf } from './progression-code.js';

const button = (onClick) => {
  const b = Object.assign(document.createElement('button'), { type: 'button', className: 'chip' });
  b.addEventListener('click', onClick);
  return b;
};
const element = (tag, className, attributes = {}) => {
  const el = Object.assign(document.createElement(tag), { className });
  for (const [name, value] of Object.entries(attributes)) el.setAttribute(name, value);
  return el;
};

// current(): die Wiedergabe hat einen Takt erreicht (aria-current nur dann)
export function initProgressionEditor({ current }) {
  const { CHORD_GROUPS, CHORDS } = session.tables;
  const list = $('progression-list');
  const addBtn = $('add-btn');
  const rootsBox = $('add-roots');
  const region = $('tuning-message');
  let addKey = '';
  let picked = ''; // gewählter Grundton
  let removed = null; // { progression, at, length }: ein entfernter Akkord, bis die Folge ohne ihn da ist (dann der Fokus)
  let half = false; // "½ Takt" an: der nächste Akkord geht in die zweite Hälfte des letzten Takts
  const halfButton = $('add-half');
  halfButton.addEventListener('click', () => { half = !half; renderProgression(); });
  // Chips der Akkordarten einmal bauen (alle des Registers, je Gruppe eine Reihe; app.js hält die Gruppen offen);
  // beim Rendern wechseln nur Text und Aktivierung
  const qualityChips = [];
  for (const group of CHORD_GROUPS) {
    const details = Object.assign(document.createElement('details'), { className: 'group' });
    details.dataset.group = group;
    const summary = document.createElement('summary');
    summary.dataset.i18n = `chordGroup.${group}`;
    const chips = Object.assign(document.createElement('div'), { className: 'chips' });
    for (const quality of Object.keys(CHORDS).filter((id) => CHORDS[id].group === group)) {
      const b = button(() => send({ action: 'addChord', root: picked, quality, ...(half ? { half } : {}), progression: selectedProgression() }));
      b.dataset.quality = quality;
      chips.append(b);
      qualityChips.push(b);
    }
    details.append(summary, chips);
    $('add-qualities').append(details);
  }
  let shown = { text: '', refusals: 0 };

  // Live-Region nur bei Änderung schreiben; gleiche Meldung erneut (state().refusals zählt weiter): leeren und im nächsten Frame wieder setzen
  function announce(text, refusals) {
    if (text === shown.text && refusals === shown.refusals) return;
    const repeat = text !== '' && text === shown.text;
    shown = { text, refusals };
    if (!repeat) {
      region.textContent = text;
      return;
    }
    region.textContent = '';
    requestAnimationFrame(() => { if (shown.text === text) region.textContent = text; });
  }

  // Die Takte der Folge i stehen in track.bars ab ihrem start (track.progressions; ohne die Liste ist es die eine Folge über alle Takte)
  const startOf = (i) => session.state.track.progressions?.[i].start ?? 0;
  const lengthOf = (i) => session.state.track.progressions?.[i].length ?? session.state.track.bars.length;
  // Die Zeile der Folge i; Zeile 0 steht in index.html (ihre Chips sind #progression), die anderen baut buildRow
  const rowOf = (i) => list.children[i];
  const chipsOf = (i) => (i === 0 ? $('progression') : rowOf(i).querySelector('.prog-chips'));
  function buildRow(i) {
    const row = element('div', 'prog-line', { 'data-progression': String(i) });
    const lock = element('button', 'hold', { type: 'button', 'data-hold': 'chords', 'data-progression': String(i) });
    const grid = element('div', 'prog-grid');
    grid.append(element('div', 'prog-chips', { role: 'group', 'data-progression': String(i) }));
    const head = element('div', 'prog-head');
    head.append(lock);
    row.append(head, grid);
    list.append(row);
  }
  // der Wähler der Folge i: eine Wahltaste einer radiogroup, nur die gewählte in der Tabfolge (render macht es)
  function buildLetter(i) {
    const b = element('button', 'prog-letter', { type: 'button', role: 'radio', 'data-progression': String(i), 'data-i18n-hint': 'hint.pickProgression' });
    b.addEventListener('click', () => chooseProgression(i));
    return b;
  }
  // Pfeiltasten wechseln die Wahl im Kreis (die gewählte Taste hat den Fokus, die Wahl folgt ihm wie bei Radiotasten)
  list.addEventListener('keydown', (e) => {
    const letter = e.target.closest('.prog-letter');
    const step = { ArrowRight: 1, ArrowDown: 1, ArrowLeft: -1, ArrowUp: -1 }[e.key];
    if (!letter || !step) return;
    e.preventDefault();
    const count = session.state.progressions.length;
    const next = (Number(letter.dataset.progression) + step + count) % count;
    chooseProgression(next);
    list.querySelector(`.prog-letter[data-progression="${next}"]`).focus();
  });
  // ein Chip der Folge i: Klick wählt die Folge und entfernt den Akkord
  function buildChip(i) {
    const container = chipsOf(i);
    const b = button(() => {
      const at = [...container.children].indexOf(b);
      // ein geteilter Takt bleibt (nur sein zweiter Akkord geht), der Fokus auch
      removed = session.state.track.bars[startOf(i) + at]?.change ? null : { progression: i, at, length: container.children.length - 1 };
      chooseProgression(i);
      send({ action: 'removeChord', index: at, progression: i });
    });
    container.append(b);
  }

  // Knöpfe werden wiederverwendet, damit der Fokus beim Rendern je Takt nicht verloren geht
  function renderProgression() {
    const { track, notice, refusals } = session.state;
    const { progressions, playing, index } = session.position; // je Folge ihre Takte mit Name, Stufe und Rolle
    const count = session.state.progressions.length;
    const many = count > 1;
    const sel = selectedProgression();
    const live = current() ? playing : -1; // die Folge, die gerade klingt
    while (list.children.length < count) buildRow(list.children.length);
    // "+" hinter dem letzten Chip der gewählten Folge (vor dem Entfernen der Zeilen: es geht mit keiner verloren)
    const grid = rowOf(sel).querySelector('.prog-grid');
    if (addBtn.parentElement !== grid || grid.lastElementChild !== addBtn) grid.append(addBtn);
    while (list.children.length > count) list.lastChild.remove();
    // Namen: mit mehreren Folgen ist die Liste die Gruppe der Wahltasten und jede Zeile hat eine Gruppe "Folge X"; mit einer die Gruppe der Chips die einzige benannte
    if (many) {
      setAttr(list, 'role', 'radiogroup');
      setAttr(list, 'aria-labelledby', 'progression-title');
    } else {
      list.removeAttribute('role');
      list.removeAttribute('aria-labelledby');
    }
    let lost = false; // der fokussierte Chip wird gesperrt (der letzte, ein geteilter wurde eben zusammengelegt): der Fokus geht zur Akkordart
    for (let i = 0; i < count; i++) {
      const [row, chips] = [rowOf(i), chipsOf(i)];
      const head = row.firstElementChild;
      const name = t('ui.progressionLetter', { letter: letterOf(i) });
      if (many) {
        chips.removeAttribute('aria-labelledby');
        setAttr(chips, 'aria-label', name);
      } else {
        chips.removeAttribute('aria-label');
        setAttr(chips, 'aria-labelledby', 'progression-title');
      }
      let letter = head.querySelector('.prog-letter');
      if (many) {
        if (!letter) head.prepend((letter = buildLetter(i)));
        setText(letter, letterOf(i));
        setAttr(letter, 'aria-label', name);
        setAttr(letter, 'aria-description', t('hint.pickProgression')); // render() schreibt es erst im nächsten Zug
        setAttr(letter, 'aria-checked', String(i === sel));
        setAttr(letter, 'tabindex', i === sel ? '0' : '-1');
        letter.classList.toggle('sounding', live === i);
      } else letter?.remove();
      syncHold(head.querySelector('.hold'), session.state.progressions[i].held.chords, many ? `${t('ui.chords')} (${name})` : t('ui.chords'));
      // eine Folge, die kein Liedteil spielt: gedämpft, mit dem Hinweis (ohne Liedform spielt nur A)
      const silent = session.derived.code.progressions[i]?.sounds === false;
      row.classList.toggle('silent', silent);
      if (silent) {
        const key = track.form ? 'hint.silent' : 'hint.silentNoForm';
        setAttr(row, 'data-i18n-hint', key);
        for (const el of [row, chips]) setAttr(el, 'aria-description', t(key)); // render() schreibt es nur an das Element mit dem Hinweis, erst im nächsten Zug
      } else {
        row.removeAttribute('data-i18n-hint');
        row.removeAttribute('aria-description');
        if (many) chips.removeAttribute('aria-description'); // mit einer Folge schreibt render() den Hinweis der Gruppe
      }

      const progression = progressions[i] ?? [];
      const [start, length] = [startOf(i), lengthOf(i)];
      while (chips.children.length < progression.length) buildChip(i);
      while (chips.children.length > progression.length) chips.lastChild.remove();
      const now = live === i ? index : -1;
      progression.forEach(({ name: chord, degree, role }, k) => {
        const b = chips.children[k];
        const split = Boolean(track.bars[start + k]?.change); // "Am G": der Klick nimmt G weg
        setText(b, chord);
        setAttr(b, 'class', `chip role-${role}`); // Farbe nach Rolle
        setAttr(b, 'data-degree', degree); // Stufe darunter (CSS ::after, nicht im Namen)
        setAttr(b, 'aria-label', t('ui.removeChord', { chord: split ? chord.split(' ').at(-1) : chord }));
        const off = progression.length === 1 && !split;
        if (b.disabled !== off) {
          if (off && b === document.activeElement) lost = true;
          b.disabled = off;
        }
        if (k === now) setAttr(b, 'aria-current', 'true');
        else b.removeAttribute('aria-current');
      });
      // die Folge ohne den entfernten Akkord ist da (position() kommt nach der Antwort): nur noch ein (gesperrter) Akkord, Fokus auf den ersten
      // aktiven Chip der Akkordart; sonst bleibt er an derselben Stelle (nächster Akkord), war der entfernte Knopf der letzte, auf dem neuen letzten
      if (removed?.progression === i && progression.length === removed.length && length === removed.length) {
        if (progression.length === 1) qualityChips.find((c) => !c.disabled)?.focus();
        else if (!chips.contains(document.activeElement)) chips.children[Math.min(removed.at, chips.children.length - 1)].focus();
        removed = null;
      }
    }
    if (lost) qualityChips.find((c) => !c.disabled)?.focus();
    const length = lengthOf(sel); // die Takte der gewählten Folge im Zustand

    // Grundtöne der Tonart; bei neuer Tonart wieder der erste gewählt
    const key = JSON.stringify(track.key);
    if (key !== addKey) {
      addKey = key;
      picked = session.derived.chordOptions[0].root;
      rootsBox.replaceChildren(...session.derived.chordOptions.map(({ root }) => {
        const b = button(() => { picked = root; renderProgression(); });
        b.textContent = root;
        b.dataset.root = root;
        return b;
      }));
    }
    for (const b of rootsBox.children) pressed(b, b.dataset.root === picked);
    // "½ Takt" nur, wenn der letzte Takt eine Hälfte hat (gerade Schlagzahl ab 4) und noch nicht geteilt ist; sonst aus
    const last = track.bars[startOf(sel) + length - 1];
    const canHalf = Boolean(last) && !last.change && last.beats >= 4 && last.beats % 2 === 0;
    if (!canHalf) half = false;
    if (halfButton.disabled !== !canHalf) halfButton.disabled = !canHalf;
    pressed(halfButton, half);
    // Akkordarten für den gewählten Grundton: Name mit dem Grundton, nur erlaubte aktiv
    const { names, qualities: allowed } = session.derived.chordOptions.find((o) => o.root === picked);
    for (const b of qualityChips) {
      const name = names[b.dataset.quality];
      setText(b, name);
      // Hilfetext und zugänglicher Name nennen die Art (Mollseptakkord), damit man das Symbol nicht lesen können muss
      const kind = t(`chord.${b.dataset.quality}`);
      setAttr(b, 'title', kind);
      setAttr(b, 'aria-label', t('ui.addChordKind', { chord: name, kind }));
      const off = !allowed.includes(b.dataset.quality);
      if (b.disabled !== off) b.disabled = off;
    }
    announce(notice ? t(notice, { max: session.tables.MAX_CHORDS }) : '', refusals);
  }
  onChoose(renderProgression); // eine andere Wahl der Folge verschiebt "+" und die Wahltasten, ohne dass die Sitzung etwas sagt
  return renderProgression;
}
