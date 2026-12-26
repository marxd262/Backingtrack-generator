// Akkordfolgen bearbeiten: eine Zeile je Folge (index.html, .prog-line) mit dem Buchstaben (nur bei mehreren Folgen), dem Schloss der Akkorde (hold.js, state().progressions[i].held.chords)
// und den Feldern im Raster (.prog-grid), eins je Takt. Ein Klick auf einen Akkord wählt seine Folge und spielt ihn einzeln an (preview.js), ein Doppelklick oder F2 öffnet die Liste
// zum Ändern (chord-guide.js), Entf entfernt ihn (der einzige bleibt); ein geteilter Takt hat in seinem Feld zwei Klickflächen (.chip-half), eine je Hälfte. "+" steht hinter dem
// letzten Feld der gewählten Folge und öffnet die Liste zum Anfügen. Die Fußzeile des Panels hat "▶" (die gewählte Folge einmal anhören) und den Schalter Band | Akkorde. Die Folgen mit
// Namen, Stufen und Rollen gibt position(), den Hinweis "Folge voll" und die Zahl der Ablehnungen state(); die Regeln stehen in der Sitzung (addChord, replaceChord, removeChord).
// Welche Folge gewählt ist, steht in progression-code.js.
import { t } from './i18n/index.js';
import { session, send } from './session.js';
import { $, setText, setAttr, setChord } from './dom.js';
import { syncHold } from './hold.js';
import { selectedProgression, chooseProgression, onChoose, letterOf } from './progression-code.js';
import { openGuide } from './chord-guide.js';
import { preview, previewOf, stopPreview, onPreview, previewBand, setPreviewBand, onPreviewBand } from './preview.js';

const element = (tag, className, attributes = {}) => {
  const el = Object.assign(document.createElement(tag), { className });
  for (const [name, value] of Object.entries(attributes)) el.setAttribute(name, value);
  return el;
};

// current(): die Wiedergabe hat einen Takt erreicht (aria-current nur dann)
export function initProgressionEditor({ current }) {
  const list = $('progression-list');
  const addBtn = $('add-btn');
  const region = $('tuning-message');
  let removed = null; // { progression, at, length }: ein entfernter Akkord, bis die Folge ohne ihn da ist (dann der Fokus)
  let shown = { text: '', refusals: 0 };
  const ownerOf = (i) => `play ${i}`; // so findet „▶“ der Folge i seine Vorschau in preview.js wieder
  let marked = ''; // der Schlüssel (previewKey) der Vorschauen, wie sie zuletzt gezeichnet sind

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
  // Die Stelle eines Akkords der Folge: seine Folge, sein Takt und bei einer Hälfte (.chip-half) deren Nummer; `anchor` ist das Bedienelement (ein ganzes Feld oder eine Hälfte)
  function placeOf(target) {
    const anchor = target.closest('#progression button, .prog-chips button');
    if (!anchor) return null;
    const field = anchor.closest('.chip');
    const chips = field.parentElement;
    return { progression: chips.id === 'progression' ? 0 : Number(chips.dataset.progression), at: [...chips.children].indexOf(field),
      half: anchor.dataset.half === undefined ? null : Number(anchor.dataset.half), anchor };
  }
  const placed = ({ progression, at, half }) => ({ progression, at, ...(half !== null ? { half } : {}) });
  // Klick: die Folge wählen und den Akkord einzeln anspielen (der zweite Klick eines Doppelklicks spielt nicht noch einmal)
  list.addEventListener('click', (e) => {
    const place = placeOf(e.target);
    if (!place || e.detail > 1) return;
    chooseProgression(place.progression);
    preview({ kind: 'chord', ...placed(place) }); // sie ersetzt die Vorschau der Folge (preview.js)
    renderProgression();
  });
  // Entfernen gehört der Folge (die Taste Entf und „Entfernen“ in der Liste): der einzige, ungeteilte Akkord bleibt; ein geteilter Takt bleibt (die andere Hälfte füllt ihn), der
  // Fokus liegt danach auf demselben Feld, sonst auf dem nächsten Akkord (renderProgression gibt ihn, wenn die Folge ohne den Akkord da ist)
  const barsOf = (i) => session.state.track.bars.slice(startOf(i), startOf(i) + lengthOf(i));
  const removable = ({ progression }) => { const bars = barsOf(progression); return !(bars.length === 1 && !bars[0].change); };
  function removeAt(place) {
    if (!removable(place)) return;
    const bars = barsOf(place.progression);
    const mine = (removed = bars[place.at].change ? null : { progression: place.progression, at: place.at, length: bars.length - 1 });
    send({ action: 'removeChord', index: place.at, progression: place.progression, ...(place.half !== null ? { half: place.half } : {}) })
      .then(() => { if (mine && removed === mine && barsOf(mine.progression).length !== mine.length) removed = null; }); // abgelehnt: kein Fokus bei einer späteren Änderung
  }
  // die Liste zum Ändern: dieselbe Regel und derselbe Weg für „Entfernen“ in ihrem Kopf
  const openFor = (place) => openGuide({ ...place, removal: { allowed: () => removable(place), run: () => removeAt(place) } });
  // Ein Doppelklick gilt dem Akkord, den sein erster Klick traf: der Klick wählt die Folge, „+“ rückt mit, und die Zeilen darunter können springen. Der zweite Klick
  // löst darum im Panel nichts aus, was jetzt unter dem Zeiger liegt („+“, ein anderer Akkord, ein Schloss, ein Buchstabe)
  const panel = $('mod-progression');
  let struck = null; // die Stelle, die der letzte erste Klick traf (null: kein Akkord)
  document.addEventListener('click', (e) => {
    if (e.detail === 1) struck = placeOf(e.target);
    else if (e.detail > 1 && struck && panel.contains(e.target)) {
      e.stopPropagation();
      e.preventDefault();
      // Erst anhören, gleich danach der Doppelklick: der Browser zählt drei Klicks. Der zweite öffnete die Liste, der dritte lag neben ihr und schloss sie wie jeder
      // Klick daneben; sie öffnet wieder. Liegt sie unter dem Zeiger, blieb sie offen (der Klick ist oben geschluckt)
      if (e.detail > 2 && !$('add-pop').matches(':popover-open')) openFor(struck);
    }
  }, true);
  panel.addEventListener('dblclick', (e) => {
    if (!struck) return;
    e.stopPropagation();
    openFor(struck);
  }, true);
  list.addEventListener('keydown', (e) => {
    const place = (e.key === 'F2' || e.key === 'Delete') && !e.repeat && placeOf(e.target); // gehaltene Taste: einmal, nicht Akkord um Akkord
    if (!place) return;
    e.preventDefault();
    chooseProgression(place.progression);
    if (e.key === 'F2') openFor(place);
    else removeAt(place);
  });

  // ein Feld des Takts k in `chips`: eine Taste, bei einem geteilten Takt ein Behälter mit zwei Tasten (je Hälfte); wechselt die Art des Felds, steht ein neues da, mit dem Fokus
  const hearable = (className, half) => element('button', className, { type: 'button', 'data-i18n-hint': 'hint.chord', ...(half === undefined ? {} : { 'data-half': String(half) }) });
  function fieldAt(chips, k, split) {
    const old = chips.children[k];
    if (old?.classList.contains('chip-split') === split) return old;
    const fresh = split ? element('div', 'chip chip-split', { role: 'group' }) : hearable('chip');
    if (split) fresh.append(hearable('chip-half', 0), ' ', hearable('chip-half', 1)); // das Leerzeichen trennt die Namen im Text ("F G")
    const hadFocus = old?.contains(document.activeElement);
    if (old) old.replaceWith(fresh);
    else chips.append(fresh);
    if (hadFocus) focusIn(fresh);
    return fresh;
  }
  const focusIn = (field) => (field.querySelector('button') ?? field).focus(); // ein geteiltes Feld nimmt den Fokus an seiner ersten Hälfte

  // Knöpfe werden wiederverwendet, damit der Fokus beim Rendern je Takt nicht verloren geht
  function renderProgression() {
    const { track, notice, refusals } = session.state;
    const { progressions, playing, index } = session.position; // je Folge ihre Takte mit Name, Stufe und Rolle
    const count = session.state.progressions.length;
    const many = count > 1;
    const sel = selectedProgression();
    marked = previewKey();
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
      const key = track.form ? 'hint.silent' : 'hint.silentNoForm';
      if (silent) {
        setAttr(row, 'data-i18n-hint', key);
        for (const el of [row, chips]) setAttr(el, 'aria-description', t(key)); // render() schreibt es nur an das Element mit dem Hinweis, erst im nächsten Zug
      } else {
        row.removeAttribute('data-i18n-hint');
        row.removeAttribute('aria-description');
        if (many) chips.removeAttribute('aria-description'); // mit einer Folge schreibt render() den Hinweis der Gruppe
      }

      const progression = progressions[i] ?? [];
      const [start, length] = [startOf(i), lengthOf(i)];
      while (chips.children.length > progression.length) chips.lastChild.remove();
      const now = live === i ? index : -1;
      const sounding = soundingBar(i); // eine Vorschau der Folge spielt: der Takt, der klingt, trägt die Farbe des Songs für „jetzt“
      progression.forEach(({ name: chord, degree, role }, k) => {
        const split = Boolean(track.bars[start + k]?.change); // "Am G": zwei Klickflächen
        const b = fieldAt(chips, k, split);
        const shown = sounding < 0 ? role : k === sounding ? 'now' : k === sounding + 1 ? 'next' : 'later';
        setAttr(b, 'class', `chip${split ? ' chip-split' : ''} role-${shown}`); // Farbe nach Rolle
        if (split) {
          const [names, degrees] = [chord.split(' '), degree.split(' ')];
          setAttr(b, 'aria-label', chord);
          [...b.querySelectorAll('.chip-half')].forEach((half, h) => nameField(half, names[h], degrees[h], silent && key));
        } else nameField(b, chord, degree, silent && key);
        if (k === now) setAttr(b, 'aria-current', 'true');
        else b.removeAttribute('aria-current');
      });
      // die Folge ohne den entfernten Akkord ist da (position() kommt nach der Antwort): der Fokus bleibt an derselben Stelle (nächster Akkord),
      // war der entfernte Knopf der letzte, liegt er auf dem neuen letzten
      if (removed?.progression === i && progression.length === removed.length && length === removed.length) {
        if (!chips.contains(document.activeElement)) focusIn(chips.children[Math.min(removed.at, chips.children.length - 1)]);
        removed = null;
      }
    }
    renderFoot(sel, many);
    announce(notice ? t(notice, { max: session.tables.MAX_CHORDS }) : '', refusals);
  }

  // ein Akkord (ein ganzes Feld oder eine Hälfte): sein Name als Text, die Stufe darunter (CSS ::after, nicht im Text), zugänglicher Name und Hinweis. `silent`: der Schlüssel des
  // Hinweises einer Folge, die kein Liedteil spielt; der Akkord trägt ihn dann als zweiten Absatz hinter seinem eigenen (er verdeckt sonst den der Zeile)
  function nameField(el, chord, degree, silent) {
    setChord(el, chord);
    setAttr(el, 'data-degree', degree);
    setAttr(el, 'aria-label', t('ui.hearChord', { chord, degree }));
    if (silent) {
      el.removeAttribute('data-i18n-hint');
      setAttr(el, 'data-hint-text', `${t('hint.chord')}\n\n${t(silent)}`);
      setAttr(el, 'aria-description', `${t('hint.chord')} ${t(silent)}`);
    } else {
      el.removeAttribute('data-hint-text');
      setAttr(el, 'data-i18n-hint', 'hint.chord');
      setAttr(el, 'aria-description', t('hint.chord')); // render() schreibt es erst im nächsten Zug
    }
  }

  // was an den Vorschauen zu zeichnen ist, je Folge: -2 keine Vorschau, -1 eine, die die Hülle noch nicht meldet, sonst der Takt, der klingt. renderProgression merkt sich den
  // Schlüssel dessen, was es zeichnet (`marked`): jede Zeichnung, auch die nach einem Klick, ist der Stand, mit dem die nächste Meldung verglichen wird
  const previewKey = () => JSON.stringify(session.state.progressions.map((_, i) => (previewOf(ownerOf(i)) ? soundingBar(i) : -2)));

  // der Takt der Folge i, der in der Vorschau klingt (-1: keiner, oder die Vorschau gilt einer anderen Folge)
  function soundingBar(i) {
    const beats = previewOf(ownerOf(i))?.beats ?? null; // preview.js: der Ort, solange die Hülle die Vorschau dieser Folge meldet
    if (beats === null) return -1;
    let from = 0;
    for (let k = 0; k < lengthOf(i); k++) {
      from += session.state.track.bars[startOf(i) + k].beats;
      if (beats < from) return k;
    }
    return -1;
  }

  // die Fußzeile: „▶“ für die gewählte Folge (läuft ihre Vorschau, „■“) und der Schalter Band | Akkorde
  const play = $('play-progression');
  function renderFoot(sel, many) {
    const stopping = previewOf(ownerOf(sel)) !== null;
    setText($('play-icon'), stopping ? '■' : '▶');
    setText($('play-letter'), many ? letterOf(sel) : '');
    setAttr(play, 'aria-label', stopping ? t('ui.stopPreview') : many ? t('ui.playProgressionLetter', { letter: letterOf(sel) }) : t('ui.playProgression'));
    setAttr(play, 'aria-description', t('hint.playProgression')); // render() schreibt es erst im nächsten Zug
  }
  play.addEventListener('click', () => {
    const sel = selectedProgression();
    if (previewOf(ownerOf(sel))) stopPreview(); // „■“
    else preview({ kind: 'progression', progression: sel, band: previewBand() }, ownerOf(sel));
    renderProgression();
  });
  // die Meldungen der Hülle (preview.js führt Buch): neu gezeichnet wird, wenn sich ändert, welche Folge spielt oder welcher Takt klingt
  onPreview(() => { if (session.state && previewKey() !== marked) renderProgression(); });
  // der Schalter der Fußzeile: zwei echte Radio-Eingaben; er zeigt dieselbe Stellung wie der der Liste (preview.js)
  const bandInputs = [...$('preview-band').querySelectorAll('input')];
  const showBand = () => { for (const input of bandInputs) input.checked = (input.value === 'band') === previewBand(); };
  for (const input of bandInputs) input.addEventListener('change', () => setPreviewBand(input.value === 'band'));
  onPreviewBand(showBand);
  showBand();
  onChoose(renderProgression); // eine andere Wahl der Folge verschiebt "+" und die Wahltasten, ohne dass die Sitzung etwas sagt
  return renderProgression;
}
