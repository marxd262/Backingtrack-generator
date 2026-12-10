// Die Liste zum Anfügen und zum Ändern eines Akkords (geführte Akkordauswahl, Entwurf docs/superpowers/specs/2026-12-09-akkordauswahl-design.md, Abschnitt 5): sie ersetzt das
// Fenster mit Grundton und Akkordart und gehört zu #add-pop, einem dunklen Popover an der Taste, die es öffnet. Sie fragt die Sitzung (`chordGuide`, PROTOKOLL.md Abschnitt 4)
// und zeichnet die Antwort: je Kandidat eine Zeile (Farbe der Gruppe, Name, Stufe, kurzes Wort, Erklärung als Hinweis, davor die Gruppe in Worten) und dahinter die Akkordarten;
// der Fuß bleibt beim Scrollen stehen (die Folge mit dem Kandidaten, Anhören, Übernehmen). Die Sätze setzt die Seite aus den Gründen der Antwort zusammen (Schlüssel und Werte,
// i18n: guide.*); Namen von Tönen und Akkorden schreibt der Kern. Anhören ändert nichts (preview.js); erst „Übernehmen“ oder ein Doppelklick schickt `addChord`.
// openGuide gilt auch für eine Stelle der Folge (`at`, `half`): dann heißt es „… ersetzen“, die Zeile, die dort steht (`here` der Antwort), trägt „steht hier“ und ist
// gewählt (steht dort ein Akkord, den die Regeln nicht kennen, steht `current` als Zeile ganz oben), „Entfernen“ steht im Kopf, und „Übernehmen“ schickt `replaceChord`.
import { t, getLanguage } from './i18n/index.js';
import { session, send, post, on } from './session.js';
import { $, setText, setAttr } from './dom.js';
import { selectedProgression } from './progression-code.js';
import { preview, previewOf, stopPreview, onPreview, previewBand, setPreviewBand, onPreviewBand } from './preview.js';

const el = (tag, className = '', text = '') => Object.assign(document.createElement(tag), { className, textContent: text });
// `focus`: woran die Liste nach dem Neuzeichnen das Element mit dem Fokus wiederfindet
const button = (className, text, focus, id = '') => {
  const b = Object.assign(el('button', className, text), { type: 'button', id });
  b.dataset.focus = focus;
  return b;
};

// ein Grund { key, params } als Text: ein Wert ist Text, eine Liste (mit ", " verbunden) oder selbst ein Grund
const text = (v) => (Array.isArray(v) ? v.map(text).join(', ') : v !== null && typeof v === 'object' ? reason(v) : v);
const reason = ({ key, params }) => t(key, params && Object.fromEntries(Object.entries(params).map(([name, v]) => [name, text(v)])));
// die Erklärung: Absätze durch eine Leerzeile getrennt, jeder Absatz seine Gründe als Sätze hintereinander
const explanation = (paragraphs) => paragraphs.map((reasons) => reasons.map(reason).join(' ')).join('\n\n');

// Die Antworten von `chordGuide` tragen die Nummer der Frage; nur die jüngste zählt
let asked = Date.now() % 1e9;
const waiting = new Map();
on('chordGuide', (m) => { waiting.get(m.seq)?.(m.json ? JSON.parse(m.json) : null); waiting.delete(m.seq); });
const ask = (request) => new Promise((resolve) => {
  const seq = ++asked;
  waiting.set(seq, resolve);
  post('chordGuide', { json: JSON.stringify(request), seq });
});

// die Takte der Folge i im Zustand (track.progressions; ohne die Liste ist es die eine Folge)
const barsOf = (i) => {
  const { track } = session.state;
  const p = track.progressions?.[i];
  return p ? track.bars.slice(p.start, p.start + p.length) : track.bars;
};
// Tonart, Skalenart und die Takte der Folge: ändert sich eins davon, gilt die Liste nicht mehr
const signature = (i) => JSON.stringify([session.state.track.key, barsOf(i)]);

let pop = null;
let addBtn = null;
let lastAnchor = null; // die Taste der Liste, die offen ist oder war
// die offene Liste: { progression, at, half, answer, chosen: { cand, kind }, addHalf, open, signature, language, token, struck }; struck: ob der letzte erste Klick in ihr
// eine Zeile oder Art wählte (undefined: noch kein Klick)
let ui = null;
let opening = 0; // die Nummer des jüngsten Öffnens: eine ältere Antwort zeichnet nichts
const OWNER = 'guide'; // so findet die Liste in preview.js ihre Vorschau der Folge („▶ In der Folge“) wieder

// die Stelle, wie sie jede Frage und jede Vorschau nennt
const where = () => ({ progression: ui.progression, ...(ui.at !== null ? { at: ui.at } : {}), ...(ui.half !== null ? { half: ui.half } : {}), ...(ui.addHalf ? { addHalf: true } : {}) });
const chordOfChoice = () => ({ root: ui.chosen.cand.root, quality: ui.chosen.kind.quality });
// Die Zeilen der Antwort: beim Ändern eines Akkords, den die Regeln nicht kennen, ganz oben `current`
const everyone = () => [ui.answer.current, ...ui.answer.inKey, ...ui.answer.outside].filter(Boolean);
// die Art des Akkords, der an der Stelle steht (beim Ändern)
function qualityHere() {
  const bar = barsOf(ui.progression)[ui.at];
  return (ui.half === 1 ? bar?.change?.chord : bar?.chord)?.quality;
}
// Die Art, die ein Klick auf die Zeile wählt: die Art, die dort steht, wenn es die Zeile ist, die dort steht (`current` hat keine Arten: seine Art ist die, die dort steht);
// sonst die Art der Akkordfarbe des Songs, sonst der Grundakkord
function defaultKind(cand) {
  if (cand.here) return cand.kinds.find((k) => k.quality === qualityHere()) ?? { quality: qualityHere(), name: cand.name };
  return cand.kinds.find((k) => k.colour) ?? cand.kinds.find((k) => k.quality === cand.base);
}

// „½ Takt“ nur, wenn der letzte Takt der Folge eine Hälfte hat (gerade Schlagzahl ab 4) und noch nicht geteilt ist
function canHalf() {
  const last = barsOf(ui.progression).at(-1);
  return Boolean(last) && !last.change && last.beats >= 4 && last.beats % 2 === 0;
}

// Die Folge mit dem Kandidaten an seiner Stelle als Stücke { name, from, to, bar }: ein geteilter Takt hat zwei, beim Anfügen kommt eins dazu (mit „½ Takt“ aus der
// zweiten Hälfte des letzten Takts). Die Namen gibt position() des Kerns, ein Stück ist ein Akkord.
function slots() {
  const bars = barsOf(ui.progression);
  const names = session.position?.progressions[ui.progression] ?? [];
  const list = [];
  let from = 0;
  bars.forEach((bar, k) => {
    const [first, second] = (names[k]?.name ?? '?').split(' ');
    if (bar.change) list.push({ name: first, from, to: from + bar.change.at, bar: k }, { name: second ?? '?', from: from + bar.change.at, to: from + bar.beats, bar: k });
    else list.push({ name: first, from, to: from + bar.beats, bar: k });
    from += bar.beats;
  });
  const name = ui.chosen?.kind.name ?? '?';
  if (ui.at !== null) {
    const i = list.findIndex((s) => s.bar === ui.at) + (ui.half ?? 0);
    list[i] = { ...list[i], name, mine: true };
  } else if (ui.addHalf && list.length) {
    const last = list.at(-1);
    const mid = last.from + (last.to - last.from) / 2;
    list.push({ name, mine: true, from: mid, to: last.to, bar: last.bar });
    last.to = mid;
  } else list.push({ name, mine: true, from, to: from + (bars.at(-1)?.beats ?? 4), bar: bars.length });
  return list;
}

// den Fuß zeichnen: die Folge (der Akkord, der gerade klingt, markiert), die Tasten und ihre Sperren
function drawFoot() {
  const list = slots();
  const heard = previewOf(OWNER); // die Vorschau der Folge, solange sie läuft oder gleich läuft
  const now = heard?.beats != null ? list.findIndex((s) => heard.beats >= s.from && heard.beats < s.to) : -1;
  const line = $('guide-line');
  const drawn = JSON.stringify([list.map((s) => [s.name, s.mine, s.bar]), now]);
  if (line.dataset.drawn !== drawn) {
    line.dataset.drawn = drawn;
    line.replaceChildren(...list.flatMap((s, i) => [i === 0 ? '' : s.bar === list[i - 1].bar ? ' ' : ' · ', el('span', [s.mine && 'guide-new', i === now && 'guide-on'].filter(Boolean).join(' '), s.name)]));
  }
  for (const id of ['guide-hear', 'guide-hear-all', 'guide-take']) {
    const b = $(id);
    if (b.disabled !== !ui.chosen) b.disabled = !ui.chosen;
    // ein gesperrtes Bedienelement sagt, warum (render() schreibt aria-description zu data-i18n-hint nur dazu, nicht weg)
    if (ui.chosen) { b.removeAttribute('data-i18n-hint'); b.removeAttribute('aria-description'); } else { setAttr(b, 'data-i18n-hint', 'guide.pickFirst'); setAttr(b, 'aria-description', t('guide.pickFirst')); }
  }
  setText($('guide-hear-all'), t(heard ? 'guide.stop' : 'guide.hearAll'));
}

// den Kandidaten in einer Art wählen (und anspielen)
function choose(cand, kind, { hear = true } = {}) {
  ui.chosen = { cand, kind };
  if (hear) hearChord(); // die Vorschau des Akkords ersetzt die der Folge (preview.js)
  for (const item of pop.querySelectorAll('.guide-item')) {
    const row = item.querySelector('.guide-row');
    const mine = row.dataset.root === cand.root && row.dataset.base === cand.base;
    row.setAttribute('aria-pressed', String(mine));
    for (const chip of item.querySelectorAll('.guide-kind')) chip.setAttribute('aria-pressed', String(mine && chip.dataset.quality === kind.quality));
  }
  drawFoot();
}
const hearChord = () => preview({ kind: 'chord', ...where(), chord: chordOfChoice() });

function hearAll() {
  if (previewOf(OWNER)) stopPreview(); // „■ Stopp“
  else preview({ kind: 'progression', ...where(), chord: chordOfChoice(), band: previewBand() }, OWNER);
  drawFoot();
}

// „Übernehmen“: an die Folge anfügen (mit „½ Takt“ in die zweite Hälfte des letzten Takts) oder an der Stelle ersetzen; dann schließt die Liste
function take() {
  if (!ui?.chosen) return;
  const { progression, at, half, addHalf } = ui;
  send(at === null ? { action: 'addChord', ...chordOfChoice(), progression, ...(addHalf ? { half: true } : {}) }
    : { action: 'replaceChord', ...chordOfChoice(), progression, index: at, ...(half !== null ? { half } : {}) });
  closeGuide();
}
// ein Doppelklick ohne Klick davor in dieser Liste (so schickt ihn addChordByName der Tests): er wählt die Zeile oder Art, auf der er liegt, und übernimmt sie. Nach einem
// Klick übernimmt initChordGuide, was der erste Klick wählte
function takeAlone(cand, kind) {
  if (ui.struck !== undefined) return;
  choose(cand, kind, { hear: false });
  take();
}

function row(cand) {
  const item = el('div', `guide-item g-${cand.group}`);
  const key = cand.root + cand.base;
  const word = cand.words.map(reason).join(', ');
  const main = button('guide-row', '', `row ${key}`);
  Object.assign(main.dataset, { root: cand.root, base: cand.base, group: cand.group });
  main.setAttribute('aria-pressed', 'false');
  main.setAttribute('aria-label', [cand.name, cand.degree, word, cand.here && t('guide.here')].filter(Boolean).join(', '));
  main.append(el('span', 'guide-name', cand.name), el('span', 'guide-deg', cand.degree), el('span', 'guide-word', word));
  if (cand.here) main.append(el('span', 'guide-here', t('guide.here')));
  // die Gruppe steht auch in Worten (Hinweis und Beschreibung), wer die Farbe nicht sieht, erfährt sie so; nicht jedes kurze Wort nennt sie („bleibt“, „sperrig“, „düster“)
  const why = [t('guide.groupOf', { group: t(`guide.group.${cand.group}`) }), explanation(cand.explain)].join('\n\n');
  main.dataset.hintText = why;
  main.setAttribute('aria-description', why);
  // der zweite Klick eines Doppelklicks spielt nicht noch einmal; der Doppelklick selbst übernimmt (was sein erster Klick wählte, initChordGuide)
  main.addEventListener('click', (e) => { if (e.detail < 2) choose(cand, defaultKind(cand)); });
  main.addEventListener('dblclick', () => takeAlone(cand, defaultKind(cand)));

  const more = button('guide-more', '', `more ${key}`);
  const kinds = el('div', 'guide-kinds');
  const unfold = (open) => {
    ui.open[open ? 'add' : 'delete'](key);
    kinds.hidden = !open;
    more.setAttribute('aria-expanded', String(open));
    more.textContent = `${t('guide.kinds')} ${open ? '▾' : '▸'}`;
  };
  more.setAttribute('aria-label', t('guide.kindsOf', { chord: cand.name }));
  more.addEventListener('click', () => unfold(kinds.hidden));
  for (const kind of cand.kinds) {
    const chip = button(`chip guide-kind${kind.outside.length ? ' guide-out' : ''}`, kind.name, `kind ${key} ${kind.quality}`);
    chip.dataset.quality = kind.quality;
    chip.setAttribute('aria-pressed', 'false');
    if (kind.colour) chip.dataset.colour = '';
    chip.setAttribute('aria-label', [kind.name, t(`chord.${kind.quality}`), kind.outside.length && t('guide.kindOutside'), kind.colour && t('guide.kindColour')].filter(Boolean).join(', '));
    const hint = explanation(kind.explain);
    chip.dataset.hintText = hint;
    chip.setAttribute('aria-description', hint);
    chip.addEventListener('click', (e) => { if (e.detail < 2) choose(cand, kind); });
    chip.addEventListener('dblclick', () => takeAlone(cand, kind));
    kinds.append(chip);
  }
  // was Strichelung und Raute an den Arten bedeuten, sichtbar unter ihnen (sonst stand es nur im Hinweis); nur die Zeichen, die diese Zeile trägt.
  // Für Vorleser versteckt: jede Art nennt es schon in ihrem Namen
  const signs = [['out', 'guide.kindOutside', (k) => k.outside.length], ['colour', 'guide.kindColour', (k) => k.colour]].filter(([, , has]) => cand.kinds.some(has));
  if (signs.length) {
    const legend = el('div', 'guide-key');
    legend.setAttribute('aria-hidden', 'true');
    legend.append(...signs.map(([sign, text]) => el('span', `guide-key-${sign}`, t(text))));
    kinds.append(legend);
  }
  item.append(main);
  if (cand.kinds.length) { // `current` (ein Akkord, den die Regeln nicht kennen) hat keine Arten
    item.append(more, kinds);
    unfold(ui.open.has(key));
  }
  return item;
}

// der Schalter Band | Akkorde: zwei echte Radio-Eingaben in der Schiene des Schalters „Würfel“
function bandSwitch() {
  const group = el('div', 'tri-switch guide-two');
  group.setAttribute('role', 'radiogroup');
  group.setAttribute('aria-label', t('guide.bandName'));
  group.dataset.i18nHint = 'guide.bandHint';
  group.setAttribute('aria-description', t('guide.bandHint')); // render() schreibt es erst im nächsten Zug, dann mitten in einem Takt des laufenden Songs
  for (const [value, key] of [['band', 'guide.band'], ['chords', 'guide.chordsOnly']]) {
    const label = el('label');
    const input = Object.assign(el('input'), { type: 'radio', name: 'guide-band', value, checked: (value === 'band') === previewBand() });
    input.dataset.focus = `band ${value}`;
    input.addEventListener('change', () => setPreviewBand(value === 'band'));
    label.append(input, el('span', '', t(key)));
    group.append(label);
  }
  return group;
}

// Der Titel: beim Anfügen der Akkord davor, beim Ändern der Akkord an der Stelle, wie die Folge ihn nennt (position(); ein geteilter Takt nennt beide), und der davor
function titleText() {
  const { answer } = ui;
  if (ui.at === null) return t('guide.title.add', { chord: answer.before ?? '' });
  const names = (session.position?.progressions[ui.progression]?.[ui.at]?.name ?? '').split(' ');
  const chord = names[ui.half ?? 0] ?? names[0];
  return answer.before ? t('guide.title.change', { chord, before: answer.before }) : t('guide.title.changeOnly', { chord });
}

// „Entfernen“ im Kopf: die Folge entfernt den Akkord an der Stelle (`removal.run`, dieselbe Regel und derselbe Weg wie die Taste Entf, samt dem Fokus), die Liste schließt
function removeHere() {
  const { removal } = ui;
  closeGuide();
  removal.run();
}

// die ganze Liste aus der Antwort (neu, auch nach einem Sprachwechsel)
function draw() {
  const { answer } = ui;
  const title = el('h4', 'guide-title', titleText());
  title.id = 'guide-title';
  const head = el('div', 'guide-head');
  head.append(title);
  if (ui.removal) { // „Entfernen“ steht beim Ändern im Kopf (für die Maus; sonst die Taste Entf an der Folge), am einzigen Akkord gesperrt mit dem Grund
    const remove = button('guide-btn guide-remove', t('guide.remove'), 'remove', 'guide-remove');
    remove.disabled = !ui.removal.allowed();
    if (remove.disabled) {
      remove.dataset.i18nHint = 'guide.lastChord';
      remove.setAttribute('aria-description', t('guide.lastChord'));
    }
    remove.addEventListener('click', removeHere);
    head.append(remove);
  }
  const legend = el('div', 'guide-legend');
  for (const group of ['home', 'move', 'tension', 'outside']) {
    const leg = el('span', `guide-leg g-${group}`, t(`guide.group.${group}`));
    leg.dataset.hintText = t(`guide.group.${group}.hint`);
    legend.append(leg);
  }
  const order = el('p', 'guide-order', answer.before ? t('guide.order', { chord: answer.before }) : t('guide.orderNone'));

  const line = el('span', 'guide-line');
  line.id = 'guide-line';
  const lineRow = el('div', 'guide-line-row');
  lineRow.append(el('span', 'guide-line-label', t('guide.line')), ' ', line);
  const hear = button('guide-btn', t('guide.hear'), 'hear', 'guide-hear');
  const all = button('guide-btn', t('guide.hearAll'), 'hear-all', 'guide-hear-all');
  const accept = button('guide-btn guide-take', t('guide.take'), 'take', 'guide-take');
  hear.addEventListener('click', hearChord);
  all.addEventListener('click', hearAll);
  accept.addEventListener('click', take);
  const actions = el('div', 'guide-actions');
  actions.append(hear, all, bandSwitch(), accept);
  if (ui.at === null) {
    const half = button('chip guide-half', t('ui.addHalf'), 'half', 'add-half');
    half.disabled = !canHalf();
    // gesperrt sagt die Taste, warum: der letzte Takt ist schon geteilt, oder die Taktart hat keinen halben Takt
    const why = !half.disabled ? 'ui.addHalfHint' : barsOf(ui.progression).at(-1)?.change ? 'ui.addHalfWhy.split' : 'ui.addHalfWhy.meter';
    half.dataset.i18nHint = why;
    half.setAttribute('aria-description', t(why));
    half.setAttribute('aria-pressed', String(ui.addHalf));
    half.addEventListener('click', async () => {
      const { token } = ui;
      ui.addHalf = !ui.addHalf;
      const next = await ask({ progression: ui.progression, addHalf: ui.addHalf });
      if (ui?.token !== token) return;
      if (!next) { ui.addHalf = !ui.addHalf; return; } // die Sitzung nahm die Stelle nicht an: wie vorher
      ui.answer = next;
      refresh();
    });
    actions.append(half);
  }
  const foot = el('div', 'guide-foot');
  foot.append(lineRow, actions);

  pop.replaceChildren(head, legend, order, ...(answer.current ? [row(answer.current)] : []), ...answer.inKey.map(row), el('div', 'guide-divider', t('guide.outside')),
    ...answer.outside.map(row), foot);
  pop.setAttribute('aria-labelledby', 'guide-title');
  ui.language = getLanguage();
  // die Wahl steht noch (nach „½ Takt“ und einem Sprachwechsel), mit ihrer Art
  if (ui.chosen) {
    const cand = everyone().find((c) => c.root === ui.chosen.cand.root && c.base === ui.chosen.cand.base);
    const kind = cand?.kinds.length ? cand.kinds.find((k) => k.quality === ui.chosen.kind.quality) : ui.chosen.kind;
    ui.chosen = null;
    if (cand && kind) choose(cand, kind, { hear: false });
  }
  drawFoot();
}

// neu zeichnen und dabei Rollstand und Fokus behalten
function refresh() {
  const { scrollTop } = pop;
  const focus = pop.contains(document.activeElement) ? document.activeElement.dataset.focus : null;
  draw();
  pop.scrollTop = scrollTop;
  if (focus) [...pop.querySelectorAll('[data-focus]')].find((n) => n.dataset.focus === focus)?.focus({ preventScroll: true });
}

// Das Fenster an seiner Taste: unter ihr, wenn es passt; sonst rechts daneben, sonst links, damit die Folge sichtbar bleibt; erst wenn nirgends Platz ist, über ihr.
// Wächst es (aufgeklappte Arten), rückt es nach
function placeNear() {
  if (!ui || !pop.matches(':popover-open')) return;
  const a = lastAnchor.getBoundingClientRect();
  const [w, h] = [pop.offsetWidth, pop.offsetHeight];
  const below = a.bottom + 8 + h <= innerHeight - 12;
  const right = !below && a.right + 8 + w <= innerWidth - 12;
  const left = !below && !right && a.left - 8 - w >= 12;
  pop.style.left = `${right ? a.right + 8 : left ? a.left - 8 - w : Math.max(12, Math.min(innerWidth - w - 12, a.left))}px`;
  pop.style.top = `${below ? a.bottom + 8 : Math.max(12, Math.min(innerHeight - h - 12, right || left ? a.top : a.bottom + 8))}px`;
}

const closeGuide = () => { if (pop.matches(':popover-open')) pop.hidePopover(); };

/** Öffnet die Liste für eine Stelle der Folge: `at` null fügt hinter dem letzten Takt an, sonst ändert es Takt `at` (bei einem geteilten die Hälfte `half`). `anchor`: die
 *  Taste, an der sie steht und zu der der Fokus zurückkehrt. `removal` (nur beim Ändern): { allowed(), run() }, das „Entfernen“ im Kopf der Folge, die es besitzt. Es steht nichts
 *  da, bis die Sitzung geantwortet hat. */
export async function openGuide({ progression, at = null, half = null, anchor, removal = null }) {
  const token = ++opening;
  // Esc oder ein Klick neben die Taste, bevor die Antwort da ist: die Liste ist nicht mehr gewollt und öffnet nicht
  const abandon = (e) => { if ((e.type === 'keydown' ? e.key === 'Escape' : !anchor.contains(e.target)) && opening === token) ++opening; };
  addEventListener('keydown', abandon, true);
  addEventListener('pointerdown', abandon, true);
  const answer = await ask({ progression, ...(at !== null ? { at } : { addHalf: false }), ...(half !== null ? { half } : {}) });
  removeEventListener('keydown', abandon, true);
  removeEventListener('pointerdown', abandon, true);
  if (token !== opening || !answer) return;
  closeGuide(); // eine andere offene Liste endet hier (beforetoggle räumt sie gleich ab)
  lastAnchor = anchor;
  ui = { progression, at, half, removal, answer, chosen: null, addHalf: false, open: new Set(), signature: signature(progression), language: getLanguage(), token };
  // beim Ändern ist der Akkord, der dort steht, schon gewählt (die Tasten im Fuß sind frei); anspielen tut erst der Klick (die Vorschau des Klicks auf den Akkord läuft schon)
  const here = everyone().find((c) => c.here);
  if (here) ui.chosen = { cand: here, kind: defaultKind(here) };
  draw();
  pop.showPopover();
  placeNear();
  (pop.querySelector('.guide-row[aria-pressed="true"]') ?? pop.querySelector('.guide-row'))?.focus({ preventScroll: true });
}

export function initChordGuide() {
  pop = $('add-pop');
  addBtn = $('add-btn');
  // „+“ öffnet; war die Liste beim Druck offen, schloss ihn das Klicken daneben schon (wie die Listen der Displays)
  let wasOpen = false;
  addBtn.addEventListener('pointerdown', () => { wasOpen = pop.matches(':popover-open'); }, true);
  addBtn.addEventListener('click', (e) => {
    const closing = wasOpen && e.detail > 0;
    wasOpen = false;
    if (!closing) openGuide({ progression: selectedProgression(), anchor: addBtn });
  });
  // beforetoggle kommt gleich mit dem Öffnen und Schließen (auch bei Esc und Klick daneben)
  pop.addEventListener('beforetoggle', (e) => {
    if (e.newState === 'open') {
      if (lastAnchor === addBtn) lastAnchor.setAttribute('aria-expanded', 'true'); // die Akkorde der Folge öffnen sie nur auf Doppelklick und F2
      return;
    }
    if (lastAnchor === addBtn) lastAnchor.setAttribute('aria-expanded', 'false');
    if (!ui) return;
    ui = null;
    stopPreview(); // Schließen beendet eine laufende Vorschau
  });
  pop.addEventListener('toggle', (e) => {
    if (e.newState !== 'closed' || pop.matches(':popover-open')) return; // eine neue Liste steht schon
    // ein Klick auf etwas anderes behält seinen Fokus; sonst kehrt er zur Taste zurück
    if (pop.contains(document.activeElement) || document.activeElement === document.body) lastAnchor.focus();
    pop.replaceChildren();
  });
  // Ein Doppelklick übernimmt, was sein erster Klick wählte (ui.chosen): bricht #guide-line danach um eine Zeile mehr um, rückt die Liste, und unter dem zweiten Klick liegt
  // eine andere Zeile. Der zweite Klick löst darum nichts aus, was jetzt unter dem Zeiger liegt; traf der erste nichts zum Wählen, übernimmt der Doppelklick nichts
  pop.addEventListener('click', (e) => {
    if (!ui) return;
    if (e.detail === 1) ui.struck = Boolean(e.target.closest('.guide-row, .guide-kind'));
    else if (e.detail > 1 && ui.struck) { e.stopPropagation(); e.preventDefault(); }
  }, true);
  pop.addEventListener('dblclick', () => { if (ui?.struck) take(); });
  // Pfeile gehen durch die Zeilen
  pop.addEventListener('keydown', (e) => {
    const step = { ArrowDown: 1, ArrowUp: -1 }[e.key];
    if (!step || !e.target.matches('.guide-row')) return;
    e.preventDefault();
    const rows = [...pop.querySelectorAll('.guide-row')];
    rows[(rows.indexOf(e.target) + step + rows.length) % rows.length].focus();
  });
  new ResizeObserver(placeNear).observe(pop);
  addEventListener('resize', placeNear);
  addEventListener('scroll', placeNear, true); // das Rack scrollt in sich: die Liste bleibt an ihrer Taste
  // der Schalter der Fußzeile änderte die Stellung (preview.js), während die Liste offen war
  onPreviewBand(() => {
    for (const input of pop.querySelectorAll('input[name="guide-band"]')) input.checked = (input.value === 'band') === previewBand();
  });
  onPreview(() => { if (ui) drawFoot(); }); // die Meldung der Hülle: der klingende Akkord, „■ Stopp“ und „▶ In der Folge“ folgen preview.js
  // wird bei jedem Zeichnen der Seite gerufen: die Liste schließt, wenn Tonart, Skalenart oder die Folge sich ändern, und folgt der Sprache
  return function renderGuide() {
    if (!ui || !session.state) return;
    if (signature(ui.progression) !== ui.signature || !lastAnchor.getClientRects().length) closeGuide(); // auch wenn die Seite wechselt: die Taste ist dann nicht mehr da
    else if (ui.language !== getLanguage()) refresh();
    else drawFoot();
  };
}
