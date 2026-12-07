// Modul "Folge" im Rack und die Folge auf der Startseite: Muster, Aufteilung, Schluss und Würze als Auswahlen, der Würfel, sein Schalter
// (einfach, mittel, reich) und die Zahl der Folge als Textfeld (Einfügen und Enter übernimmt eine); auf der Startseite "andere Folge" und die Zahl in der Zeile der Variante.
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
  PLACES.forEach((place, i) => {
    const select = selects[place];
    createLcdSelect(select, { prevKey: 'ui.lcdPrev', nextKey: 'ui.lcdNext' });
    // die ganze Zahl mit dieser einen Stelle geändert; ohne Zahl ist nur das Muster zu haben: [n]
    select.addEventListener('change', () => {
      const code = blockCode();
      const next = code ? [...code] : [];
      next[i] = Number(select.value);
      send({ action: 'setProgressionCode', code: next }, select);
    });
  });

  for (const id of ['roll-progression', 'new-progression']) $(id).addEventListener('click', () => send({ action: 'rollProgression', roll: roll() }));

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
      select.replaceChildren(...entries.map(({ n, text, disabled }) => Object.assign(document.createElement('option'), { value: n, textContent: text, disabled })));
    }
    if (!holds(select) && select.value !== value) select.value = value;
    if (select.disabled !== off) select.disabled = off;
  }

  return function renderProgressionCode() {
    const { text, edited, options } = session.derived.code;
    const code = blockCode();
    const at = (i) => String(code?.[i] ?? 0);
    // Muster ohne Zahl (oder bearbeitet): ein erster Eintrag "–" (gesperrt), damit sich keines vortäuscht; die anderen Stellen sind dann gesperrt
    fill(selects.pattern, [...(code ? [] : [{ n: '', text: '–', disabled: true }]), ...options.pattern.map(({ n, name }) => ({ n: String(n), text: name }))], code ? at(0) : '');
    for (const [i, kind] of [[1, 'layout'], [2, 'ending'], [3, 'spice']]) {
      fill(selects[kind], options[kind].map(({ n, id, applies }) => ({ n: String(n), text: word(kind, id), disabled: !applies && String(n) !== at(i) })), at(i), !code);
    }
    showRichness();
    if (!holds(field) && !typing && field.value !== fieldText()) field.value = fieldText();
    setAttr(field, 'placeholder', edited ? t('ui.codeEdited') : '');
    // Startseite: die Zahl in der Zeile der Variante, bei bearbeiteter Folge nichts
    const shown = edited ? '' : text;
    setText($('start-code'), shown);
    if ($('start-code-wrap').hidden !== !shown) $('start-code-wrap').hidden = !shown;
  };
}
