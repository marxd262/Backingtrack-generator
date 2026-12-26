// Modul "Folge" im Rack und die Folge auf der Startseite: Muster, Aufteilung, Schluss und Würze der gewählten Folge als Auswahlen, der Würfel (er würfelt die gewählte Folge),
// der Schalter "Folgen" (1 bis 3), der Schalter "Würfel" (einfach, mittel, reich) und die ganze Zahl als Textfeld (Einfügen und Enter übernimmt eine); auf der Startseite "andere Folge" und die
// Zahl in der Zeile der Variante, in der Kopfleiste der Spielseite die Zahl mit einem Würfel für alle Folgen (nicht die Variante). Dazu die Schlösser hinter den Namen und "Freigeben" (hold.js).
// Welche Folge gewählt ist, weiß nur die Seite (selectedProgression); die Buchstaben und Zeilen zeichnet progression-editor.js.
// Die Regeln stehen in der Sitzung (rollProgression, setProgressionCode, setProgressionCount, enterProgressionCode, setRichness); was die Auswahlen bieten, gibt
// derived().code, den Wert state().progressions, state().held und state().richness, den Hinweis state().notice (die Live-Region sagt progression-editor.js an).
import { t } from './i18n/index.js';
import { session, send, holds } from './session.js';
import { $, setText, setAttr } from './dom.js';
import { createLcdSelect, syncLcdSelects } from './lcd-select.js';
import { readRichness, saveRichness } from './page-storage.js';
import { initHolds, syncHold } from './hold.js';

const PLACES = ['pattern', 'layout', 'ending', 'spice']; // die Stellen der Zahl, in ihrer Reihenfolge

// Die gewählte Folge (ihre Bausteine stehen rechts, der Würfel im Baustein würfelt sie); sinkt die Anzahl darunter, ist es A
let selected = 0;
const choosers = new Set(); // was sich bei einer Wahl neu zeichnen muss
export function selectedProgression() {
  if (selected >= session.state.progressions.length) selected = 0;
  return selected;
}
export function chooseProgression(index) {
  if (index === selected) return;
  selected = index;
  for (const fn of choosers) fn();
}
export const onChoose = (fn) => choosers.add(fn);
export const letterOf = (index) => String.fromCharCode(65 + index); // A, B, C

// Das Wort eines Bausteins; ohne Übersetzung seine id (ein Eintrag der Daten später braucht so keinen Code)
function word(kind, id) {
  if (id === 'plain') return t('block.plain');
  const text = t(`${kind}.${id}`);
  return text === `${kind}.${id}` ? id : text;
}

// roll(): die Zufallszahl 1 bis 9999 der Aktion (der Kern würfelt nicht)
export function initProgressionCode({ roll }) {
  const selects = Object.fromEntries(PLACES.map((place) => [place, $(`${place}-select`)]));
  const built = new Map(); // Auswahl -> ihre Einträge als Text: neu gebaut wird nur bei Änderung
  // die Folge, deren Bausteine rechts stehen, und die Zahl, an der die Auswahlen bauen: eine bearbeitete Folge zählt wie eine ohne Zahl (eine Stelle neu würde
  // die Takte aus der alten Zahl bauen und die Akkorde von Hand verwerfen; das Muster allein gibt eine neue Folge)
  const chosen = () => session.derived.code.progressions[selectedProgression()];
  const blockCode = () => (chosen().edited ? null : session.state.progressions[selectedProgression()].code);
  // was die Liste einer Auswahl zu einem Eintrag zeigt: die Erklärung nach festem Schema (fehlt der Text, keine Zeile), die Takte, die er ergäbe, und der Grund
  const info = new WeakMap(); // <option> -> { id, why, names } aus derived().code.options
  const textOf = (key) => { const text = t(key); return text === key ? undefined : text; };
  const describe = (place) => (option) => {
    const { id, why, names } = info.get(option) ?? {};
    return { text: id && textOf(`${place}.${id}.hint`), extra: names?.join(' │ '), why: why && textOf(why === 'same' ? `why.same.${place}` : `why.${why}`) };
  };
  PLACES.forEach((place, i) => {
    const select = selects[place];
    createLcdSelect(select, { prevKey: 'ui.lcdPrev', nextKey: 'ui.lcdNext', describe: describe(place) });
    // die ganze Zahl mit dieser einen Stelle geändert; ohne Zahl ist nur das Muster zu haben: [n]
    select.addEventListener('change', () => {
      const code = blockCode();
      const next = code ? [...code] : [];
      next[i] = Number(select.value);
      send({ action: 'setProgressionCode', code: next, progression: selectedProgression() }, select);
    });
  });

  // der Würfel im Baustein würfelt nur die gewählte Folge, die in der Kopfleiste und auf der Startseite alle Folgen und die Anzahl
  $('roll-progression').addEventListener('click', () => send({ action: 'rollProgression', roll: roll(), progression: selectedProgression() }));
  for (const id of ['new-progression', 'play-code-roll']) $(id).addEventListener('click', () => send({ action: 'rollProgression', roll: roll() }));

  // Schlösser (hold.js): der Klick auf eines im Baustein schaltet es um (auch die der Akkorde und der Akkordfarbe, die progression-editor.js und chord-color.js zeigen);
  // "Freigeben" löst alle auf einmal und ändert nichts an dem, was klingt; gesperrt, solange nichts gehalten ist
  initHolds($('mod-progression'));
  const release = $('release-holds');
  release.addEventListener('click', () => send({ action: 'releaseHolds' }, release));
  const locks = Object.fromEntries([...PLACES, 'count'].map((place) => [place, document.querySelector(`#mod-progression .hold[data-hold="${place}"]`)]));

  // Schalter "Folgen": drei Stellungen (1, 2, 3); geschickt wird nur bei einer Änderung (die Anzahl zu halten, die der Song schon hat, ist Sache des Schlosses daneben)
  const count = $('count');
  const countStops = [...count.querySelectorAll('input')];
  let counted = 0; // die Stellung, die der Schalter zuletzt zeigte oder schickte
  for (const stop of countStops) {
    stop.addEventListener('change', () => {
      const n = Number(stop.value);
      if (n === counted) return;
      counted = n;
      send({ action: 'setProgressionCount', count: n }, count);
    });
  }
  function showCount() {
    if (holds(count)) return; // die Hand hat gewählt, die Antwort steht noch aus
    counted = session.state.progressions.length;
    if (!countStops[counted - 1].checked) countStops[counted - 1].checked = true;
  }

  // Schalter "Würfel": drei Stellungen (0, 50, 100); jede Wahl schickt einmal (das würfelt die Anzahl, wo sie frei ist, und die freien Felder jeder Folge
  // mit ihrem gemerkten Wurf neu; Gehaltenes bleibt) und wird gemerkt
  const dice = $('richness');
  const stops = [...dice.querySelectorAll('input')];
  for (const stop of stops) {
    stop.addEventListener('change', () => {
      saveRichness(Number(stop.value));
      send({ action: 'setRichness', value: Number(stop.value) }, dice);
    });
  }
  // gezeigt wird die Stellung, die dem Wert der Sitzung am nächsten liegt (ein Werkzeug kann jeden Wert von 0 bis 100 schicken)
  const nearest = (percent) => stops.reduce((a, b) => (Math.abs(Number(b.value) - percent) < Math.abs(Number(a.value) - percent) ? b : a));
  function showRichness() {
    if (holds(dice)) return; // die Hand hat gewählt, die Antwort steht noch aus
    const stop = nearest(session.state.richness * 100);
    if (!stop.checked) stop.checked = true;
  }
  // nach dem Start der App (der erste Zustand der Seite) die gemerkte Stellung, wenn sie vom Zustand der Sitzung abweicht; ein gemerkter Wert
  // zwischen den Stellungen gilt als die nächste (sonst zeigte der Schalter sie, und ein Klick auf sie schickte nichts)
  const saved = readRichness();
  const first = nearest(saved ?? session.state.richness * 100);
  first.checked = true; // schon vor der ersten Antwort ist eine Stellung gewählt
  if (saved !== null && Number(first.value) !== Math.round(session.state.richness * 100)) send({ action: 'setRichness', value: Number(first.value), remembered: true }, dice);

  // Textfeld: zeigt die ganze Zahl der Sitzung (die Gruppen der Folgen mit "-", eine von Hand geänderte als "*"); ist der Song eine einzige, von Hand geänderte Folge,
  // steht "bearbeitet" als Platzhalter; auch nach einer abgelehnten Eingabe wieder die Zahl
  const field = $('progression-code');
  const fieldText = () => (session.derived.code.text === '*' ? '' : session.derived.code.text);
  let typing = false; // die Hand hat das Feld geändert und noch nicht abgegeben: die Anzeige schreibt nicht darüber
  field.addEventListener('input', () => { typing = true; });
  field.addEventListener('change', () => {
    typing = false;
    // trim(): auch ein geschütztes Leerzeichen außen (eingefügt); der Kern nimmt nur das einfache
    const text = field.value.trim();
    // derselbe Text wie gezeigt: nichts zu schicken (ein gezeigtes "*" lehnte der Kern ab, ohne dass die Hand etwas geändert hätte)
    if (text === fieldText()) { field.value = text; return; }
    send({ action: 'enterProgressionCode', text }, field).then(() => { field.value = fieldText(); });
  });
  field.addEventListener('blur', () => { typing = false; field.value = fieldText(); }); // verlassen ohne abzugeben: wieder die Zahl

  // eine Auswahl mit ihren Einträgen und dem gewählten Wert; nur ein Eintrag der Daten, der passt, ist wählbar (der gewählte immer, damit die Auswahl ihn zeigt)
  function fill(select, entries, value, off = false) {
    const key = JSON.stringify(entries);
    if (built.get(select) !== key) {
      built.set(select, key);
      select.replaceChildren(...entries.map(({ n, text, disabled, ...about }) => {
        const option = Object.assign(document.createElement('option'), { value: n, textContent: text, disabled });
        info.set(option, about);
        return option;
      }));
    }
    if (!holds(select) && select.value !== value) select.value = value;
    if (select.disabled !== off) select.disabled = off;
  }

  // Ein gesperrtes Select meldet weder Zeiger noch Fokus: solange die Auswahl gesperrt ist, trägt ihr Feld den Hinweis und ist mit der Tastatur
  // erreichbar (der Name darin behält seinen eigenen, das nächste Element mit dem Attribut gilt). aria-description schreibt render() erst im
  // nächsten Zug, darum hier gleich.
  function hintLocked(field, locked) {
    const label = field.querySelector('label');
    if (locked) {
      label.id ||= `${label.htmlFor}-name`;
      setAttr(field, 'data-i18n-hint', 'hint.blocksLocked'); // setAttr: schreibt nur bei Änderung, ein Schreiben desselben Werts schlösse den sichtbaren Hinweis
      setAttr(field, 'role', 'group');
      setAttr(field, 'aria-labelledby', label.id);
      setAttr(field, 'aria-description', t('hint.blocksLocked'));
      setAttr(field, 'tabindex', '0');
    } else if (field.dataset.i18nHint === 'hint.blocksLocked') {
      field.removeAttribute('data-i18n-hint');
      for (const name of ['role', 'aria-labelledby', 'aria-description', 'tabindex']) field.removeAttribute(name);
    }
  }

  // Kopfleiste der Spielseite: die Zahl ganz; reicht der Platz nicht (die Leiste würde zweizeilig), steht sie am Ende mit "…" gekürzt, trägt dann die ganze Zahl als Hinweis
  // (hints.js, data-hint-text) und als Beschreibung, statt des Hinweises hint.codeHead. Neu angepasst wird bei anderem Text, anderer Sprache, Breite der Leiste oder Länge von Taktzeile und Teil.
  const head = document.querySelector('.play-head');
  const codeBox = $('play-code');
  let fitted = ''; // Text, Sprache und Breite der letzten Anpassung
  let lastFull = '';
  let headWidth = 0; // vom Beobachter: head.clientWidth in jedem render() zu lesen, ließe den Browser jedes Mal das Layout rechnen
  // ein Kind der Leiste (außer der Meldung, die eine eigene Zeile hat) steht unter der ersten Zeile
  const wrapped = () => [...head.children].some((el) => !el.matches('.message') && el.getClientRects().length && el.getBoundingClientRect().top >= $('play-go').getBoundingClientRect().bottom);
  function fitHeadCode(full) {
    lastFull = full;
    // was die Leiste füllt: beim Spielen ist die Taktzeile länger, mit dem Teil wechselt sein Name
    const key = `${full}|${document.documentElement.lang}|${headWidth}|${$('play-position').textContent.length}|${$('play-part').textContent.length}`;
    if (key === fitted) return;
    if (!head.getClientRects().length) { setText(codeBox, full); return; } // die Spielseite ist verborgen: später, mit ihrer Breite
    fitted = key;
    let n = full.length;
    setText(codeBox, full);
    while (n > 1 && wrapped()) setText(codeBox, `${full.slice(0, --n)}…`);
    const cut = codeBox.textContent !== full;
    if (cut) {
      codeBox.removeAttribute('data-i18n-hint');
      setAttr(codeBox, 'data-hint-text', full);
      setAttr(codeBox, 'aria-description', full);
    } else {
      codeBox.removeAttribute('data-hint-text');
      setAttr(codeBox, 'data-i18n-hint', 'hint.codeHead');
    }
  }
  new ResizeObserver(() => { headWidth = head.clientWidth; if (lastFull) fitHeadCode(lastFull); }).observe(head);

  function renderProgressionCode() {
    const sel = selectedProgression();
    const { options } = chosen();
    const entry = session.state.progressions[sel];
    const code = blockCode();
    const at = (i) => String(code?.[i] ?? 0);
    const many = session.state.progressions.length > 1;
    setText($('roll-letter'), many ? letterOf(sel) : '');
    // die zwei Würfel tun Verschiedenes: dieser würfelt nur die gewählte Folge und nennt sie, der der Kopfleiste würfelt alle (index.html)
    setAttr($('roll-progression'), 'aria-label', many ? t('ui.rollLetter', { letter: letterOf(sel) }) : t('ui.rollProgression'));
    // die vier Stellen der gewählten Folge; eine Folge ohne Zahl kann sie nicht halten (der Kern lehnt es ab), eine von Hand geänderte zeigt keinen Wert, den sie
    // hielten: das Schloss ist dann gesperrt wie die Auswahl und trägt den Hinweis des gesperrten Felds, zu dem es gehört (hintLocked)
    for (const place of PLACES) {
      syncHold(locks[place], entry.held[place], t(`ui.${place}`), code ? undefined : 'hint.blocksLocked');
      setAttr(locks[place], 'data-progression', String(sel));
      if (locks[place].disabled !== !code) locks[place].disabled = !code;
    }
    syncHold(locks.count, session.state.held.count, t('ui.count'));
    showCount();
    const nothingHeld = !session.derived.code.held;
    if (release.disabled !== nothingHeld) {
      if (nothingHeld && document.activeElement === release) field.focus(); // sonst verliert die Tastatur den Fokus
      release.disabled = nothingHeld;
    }
    // gesperrt sagt der Hinweis, warum (nichts ist gehalten)
    const releaseHint = nothingHeld ? 'hint.releaseNone' : 'hint.release';
    setAttr(release, 'data-i18n-hint', releaseHint);
    setAttr(release, 'aria-description', t(releaseHint)); // render() schreibt es erst im nächsten Zug
    // Muster ohne Zahl (oder bearbeitet): ein erster Eintrag "–" (gesperrt), damit sich keines vortäuscht; die anderen Stellen sind dann gesperrt
    fill(selects.pattern, [...(code ? [] : [{ n: '', text: '–', disabled: true }]), ...options.pattern.map(({ n, name, names }) => ({ n: String(n), text: name, names }))], code ? at(0) : '');
    for (const [i, kind] of [[1, 'layout'], [2, 'ending'], [3, 'spice']]) {
      fill(selects[kind], options[kind].map(({ n, id, applies, why, names }) => ({ n: String(n), text: word(kind, id), disabled: !applies && String(n) !== at(i), id, why, names })), at(i), !code);
      // gewählt, aber ohne Wirkung (nach einem Wechsel von Akkordfarbe, Taktart oder Aufteilung): sein Name steht gedämpft und durchgestrichen
      selects[kind].parentElement.classList.toggle('void', !!code && !options[kind].find((entry) => String(entry.n) === at(i))?.applies);
      hintLocked(selects[kind].closest('.field'), !code);
    }
    showRichness();
    if (!holds(field) && !typing && field.value !== fieldText()) field.value = fieldText();
    const shown = fieldText();
    setAttr(field, 'placeholder', shown ? '' : t('ui.codeEdited'));
    // Kopfleiste der Spielseite: die ganze Zahl, bei einer einzigen von Hand geänderten Folge "bearbeitet"
    fitHeadCode(shown || t('ui.codeEdited'));
    // Startseite: die Zahl in der Zeile der Variante, bei einer einzigen von Hand geänderten Folge nichts
    setText($('start-code'), shown);
    if ($('start-code-wrap').hidden !== !shown) $('start-code-wrap').hidden = !shown;
  }
  // eine andere Wahl der Folge ändert die Auswahlen rechts, ohne dass die Sitzung etwas sagt: gleich neu zeichnen, samt den Tasten der LCD-Auswahlen
  onChoose(() => { renderProgressionCode(); syncLcdSelects(); });
  return renderProgressionCode;
}
