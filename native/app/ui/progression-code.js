// Modul "Folge" im Rack und die Folge auf der Startseite: Muster, Aufteilung, Schluss und Würze als Auswahlen, der Würfel, sein Schalter
// (einfach, mittel, reich) und die Zahl der Folge als Textfeld (Einfügen und Enter übernimmt eine); auf der Startseite "andere Folge" und die Zahl in der Zeile der Variante,
// in der Kopfleiste der Spielseite die Zahl mit einem Würfel nur für die Folge.
// Die Regeln stehen in der Sitzung (rollProgression, setProgressionCode, enterProgressionCode, setRichness); was die Auswahlen bieten, gibt
// derived().code, den Wert state().progressions und state().richness, den Hinweis state().notice (die Live-Region sagt progression-editor.js an).
import { t } from './i18n/index.js';
import { session, send, holds } from './session.js';
import { $, setText, setAttr } from './dom.js';
import { createLcdSelect } from './lcd-select.js';
import { readRichness, saveRichness } from './page-storage.js';

const PLACES = ['pattern', 'layout', 'ending', 'spice']; // die Stellen der Zahl, in ihrer Reihenfolge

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
  // die Zahl, an der die Auswahlen bauen: eine bearbeitete Folge zählt wie eine ohne Zahl (eine Stelle neu würde die Takte aus der alten Zahl
  // bauen und die Akkorde von Hand verwerfen; das Muster allein gibt eine neue Folge)
  const blockCode = () => (session.derived.code.edited ? null : session.state.progressions[0].code);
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
      send({ action: 'setProgressionCode', code: next }, select);
    });
  });

  for (const id of ['roll-progression', 'new-progression', 'play-code-roll']) $(id).addEventListener('click', () => send({ action: 'rollProgression', roll: roll() }));

  // Schalter "Würfel": drei Stellungen (0, 50, 100); jede Wahl schickt einmal (das würfelt eine unberührte Folge neu) und wird gemerkt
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
  if (saved !== null && Number(first.value) !== Math.round(session.state.richness * 100)) send({ action: 'setRichness', value: Number(first.value) }, dice);

  // Textfeld: zeigt die Zahl der Sitzung, bei bearbeiteter Folge "bearbeitet" als Platzhalter; auch nach einer abgelehnten Eingabe wieder die Zahl
  const field = $('progression-code');
  const fieldText = () => (session.derived.code.edited ? '' : session.derived.code.text);
  let typing = false; // die Hand hat das Feld geändert und noch nicht abgegeben: die Anzeige schreibt nicht darüber
  field.addEventListener('input', () => { typing = true; });
  field.addEventListener('change', () => {
    typing = false;
    // trim(): auch ein geschütztes Leerzeichen außen (eingefügt); der Kern nimmt nur das einfache
    send({ action: 'enterProgressionCode', text: field.value.trim() }, field).then(() => { field.value = fieldText(); });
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

  return function renderProgressionCode() {
    const { text, edited, options } = session.derived.code;
    const code = blockCode();
    const at = (i) => String(code?.[i] ?? 0);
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
    setAttr(field, 'placeholder', edited ? t('ui.codeEdited') : '');
    // Kopfleiste der Spielseite: die Zahl, bei bearbeiteter Folge oder ohne Zahl "bearbeitet"
    setText($('play-code'), edited || !text ? t('ui.codeEdited') : text);
    // Startseite: die Zahl in der Zeile der Variante, bei bearbeiteter Folge nichts
    const shown = edited ? '' : text;
    setText($('start-code'), shown);
    if ($('start-code-wrap').hidden !== !shown) $('start-code-wrap').hidden = !shown;
  };
}
