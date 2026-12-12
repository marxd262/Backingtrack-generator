// Griffbrett-Block: SVG in Pixeln des Behälters aufbauen (6 Saiten, Bünde 0..22, hohe e-Saite oben); neu aufgebaut wird nur bei
// neuer Größe oder anderem Bundabstand. update() ändert sonst nur Rollen, Sichtbarkeit und Beschriftung, und nur bei Änderung
// (render läuft je Takt). Farben und Formen stehen in app.css. Die Töne gibt position().fretboard, Saiten und Bünde tables().
import { t } from './i18n/index.js';
import { pressed, setAttr, setText } from './dom.js';

const NS = 'http://www.w3.org/2000/svg';
const MIN_W = 640; // schmaler wird der Behälter waagerecht gescrollt, das Brett bleibt so breit
const NUT_X = 46; // links davon die Leersaiten-Töne
const NUM_H = 18; // eigene Zeile der Bundzahlen unter dem Brett
const NOTE_R = 17; // größter Notenradius; kleiner, wo der Platz fehlt: höchstens 36 % des Saitenabstands und 44 % der Bundbreite
const RING = 4; // Grundton-Ring samt Strich über den Notenradius hinaus: so weit ragt das Brett mindestens über eine Note
const OPEN_R = 15; // Leersaiten: links vom Sattel ist nur NUT_X Platz (mit Grundton-Ring)
const MARKS = [3, 5, 7, 9, 12, 15, 17, 19, 21];
const RING_LENGTH = 48; // Umfang der Ringe in den Einheiten von stroke-dasharray (app.css): gleich viele Striche bei jeder Notengröße

function el(name, attrs, parent) {
  const node = document.createElementNS(NS, name);
  for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, String(v));
  parent.append(node);
  return node;
}

const roles = (n) => [
  n.scale && 'scale',
  n.current && n.next ? 'both' : n.current ? 'current' : n.next && 'next',
  n.root && 'root',
  n.third && 'third',
  n.seventh && 'seventh',
  !n.scale && 'outside', // sichtbar und nicht in der Leiter: Akkordton außerhalb
].filter(Boolean).join(' ');

// strings: die Saiten (MIDI, die hohe e-Saite zuerst), frets: die Zahl der Bünde
export function createFretboard(container, { strings, frets: FRETS }) {
  let svg = null;
  let cells = [];
  let built = '';
  let view = null;
  let last = '';

  // Neu aufbauen, wenn Größe oder Bundabstand nicht mehr stimmen; ohne Größe (versteckt) bleibt es leer
  function layout(spacing) {
    const w = Math.max(container.clientWidth, MIN_W);
    const h = container.clientHeight;
    if (!container.clientWidth || !h) return;
    const id = `${w}x${h}${spacing}`;
    if (id === built) return;
    built = id;
    last = '';
    svg?.remove();

    const right = w - 6;
    // Saitenabstand sh und Rand pad (das Brett ragt um Notenradius plus Ring über die äußeren Saiten, keine Note wird abgeschnitten):
    // 5 sh + 2 pad = Bretthöhe, pad = Radius + RING, Radius = 0,36 sh, höchstens NOTE_R
    const boardH = Math.max(h - NUM_H - 4, 0);
    const sh = Math.max((boardH - 2 * RING) / 5.72, (boardH - 2 * (NOTE_R + RING)) / 5, 0);
    const pad = (boardH - 5 * sh) / 2;
    const stringY = (string) => 2 + pad + string * sh;
    // echt: Abstand zum Sattel = Mensur * (1 - 2^(-n/12)), Bund 22 endet am Rand; gleich: alle Bünde gleich breit
    const span = right - NUT_X;
    const scaleLength = span / (1 - 2 ** (-FRETS / 12));
    const wireX = (n) => NUT_X + (spacing === 'even' ? (n * span) / FRETS : scaleLength * (1 - 2 ** (-n / 12)));
    const noteX = (fret) => (fret === 0 ? NUT_X / 2 : (wireX(fret - 1) + wireX(fret)) / 2);

    svg = el('svg', { viewBox: `0 0 ${w} ${h}`, width: w, height: h, role: 'img', 'aria-label': t('ui.fretboardLabel'), 'data-i18n-label': 'ui.fretboardLabel', class: 'fretboard' }, container);
    el('rect', { class: 'board', x: NUT_X, y: 2, width: right - NUT_X, height: boardH }, svg);
    for (const fret of MARKS) el('rect', { class: 'mark', x: wireX(fret - 1), y: 2, width: wireX(fret) - wireX(fret - 1), height: boardH }, svg);
    for (const fret of MARKS) {
      const ys = fret === 12 ? [1.5, 3.5] : [2.5];
      for (const y of ys) el('circle', { class: 'inlay', cx: noteX(fret), cy: stringY(0) + y * sh, r: 6.5 }, svg);
    }
    for (let fret = 1; fret <= FRETS; fret++) {
      el('line', { class: 'fret-wire', 'data-fret': fret, x1: wireX(fret), x2: wireX(fret), y1: 2, y2: 2 + boardH }, svg);
      const num = el('text', { class: 'fret-num', 'data-fret': fret, x: noteX(fret), y: h - 4 }, svg);
      if (MARKS.includes(fret)) num.textContent = String(fret);
    }
    el('line', { class: 'nut', x1: NUT_X, x2: NUT_X, y1: 2, y2: 2 + boardH }, svg);
    strings.forEach((_, string) => {
      // tiefere Saiten dicker
      el('line', { class: 'string', x1: 4, x2: right, y1: stringY(string), y2: stringY(string), 'stroke-width': 0.8 + string * 0.3 }, svg);
    });

    cells = [];
    strings.forEach((_, string) => {
      for (let fret = 0; fret <= FRETS; fret++) {
        const r = Math.min(NOTE_R, 0.36 * sh, fret === 0 ? OPEN_R : 0.44 * (wireX(fret) - wireX(fret - 1)));
        const g = el('g', { class: 'fret-note', 'data-string': string, 'data-fret': fret, 'data-role': '', hidden: '', style: `--r:${r.toFixed(1)}px`, transform: `translate(${noteX(fret).toFixed(1)} ${stringY(string).toFixed(1)})` }, svg);
        el('circle', { class: 'ring', pathLength: RING_LENGTH }, g);
        el('rect', { class: 'dot' }, g);
        cells.push({ g, text: el('text', {}, g), id: `${string}:${fret}` });
      }
    });
  }

  function paint() {
    const { notes, labels } = view;
    const id = JSON.stringify(view);
    if (!svg || id === last) return;
    last = id;
    const found = new Map(notes.map((n) => [`${n.string}:${n.fret}`, n]));
    for (const { g, text, id: cell } of cells) {
      const n = found.get(cell);
      if (!n) {
        if (!g.hasAttribute('hidden')) g.setAttribute('hidden', '');
        setAttr(g, 'data-role', '');
        continue;
      }
      if (g.hasAttribute('hidden')) g.removeAttribute('hidden');
      setAttr(g, 'data-role', roles(n));
      setText(text, labels === 'degrees' ? n.degree : n.name);
    }
  }

  return {
    // view: { notes (position().fretboard), labels: 'names'|'degrees', spacing: 'real'|'even' }
    update(next) {
      view = next;
      layout(view.spacing);
      paint();
    },
    // Behälter hat eine andere Größe: neu aufbauen und die letzte Ansicht wieder zeichnen
    resize() {
      if (!view) return;
      layout(view.spacing);
      paint();
    },
  };
}

// Inhalt des Griffbrett-Moduls: Titel, Umschalter im Modulkopf, Brett (das SVG baut createFretboard; zu schmal scrollt nur dieser
// Bereich waagerecht, nie die Seite), Legende und Textfassung. Die Zeichen der Legende sind die des Bretts (dekorativ), die Bedeutung
// steht als Text daneben. Die Texte setzt die Seite über data-i18n.
const LEGEND = [['scale', 'ui.legendScale'], ['current', 'ui.legendCurrent'], ['current root', 'ui.legendRoot'], ['current third', 'ui.legendThird'], ['current seventh', 'ui.legendSeventh'], ['next', 'ui.legendNext'], ['both', 'ui.legendBoth'], ['outside', 'ui.legendOutside']];
const MODULE = `
  <h3 class="module-title" id="mod-fretboard-title" data-i18n="mod.fretboard" data-i18n-hint="hint.fretboard"></h3>
  <div class="module-head">
    <div class="chips" role="group" data-i18n-label="ui.labelsGroup">
      <button type="button" class="chip" id="labels-names" data-labels="names" data-i18n="ui.labelNames" data-i18n-hint="hint.labelNames"></button>
      <button type="button" class="chip" id="labels-degrees" data-labels="degrees" data-i18n="ui.labelDegrees" data-i18n-hint="hint.labelDegrees"></button>
    </div>
    <div class="chips" role="group" data-i18n-label="ui.fretsGroup">
      <button type="button" class="chip" id="frets-real" data-frets="real" data-i18n="ui.fretsReal" data-i18n-hint="hint.fretsReal"></button>
      <button type="button" class="chip" id="frets-even" data-frets="even" data-i18n="ui.fretsEven" data-i18n-hint="hint.fretsEven"></button>
    </div>
  </div>
  <div class="fretboard-scroll" id="fretboard" tabindex="0" role="region" data-i18n-label="mod.fretboard"></div>
  <ul class="legend" id="fretboard-legend">${LEGEND.map(([role, text]) => `
    <li><svg viewBox="-16 -16 32 32" aria-hidden="true"><g class="fret-note" data-role="${role}"><circle class="ring" pathLength="${RING_LENGTH}"/><rect class="dot"/></g></svg><span data-i18n="${text}"></span></li>`).join('')}
  </ul>
  <p class="visually-hidden" id="fretboard-text"></p>`;

// Das ganze Modul in `section` (ein leeres <section class="module" id="mod-fretboard">): derselbe Baustein für die Spielseite des
// Generators und die Seite für eigene Tracks der App. Die Wahl der Umschalter gehört dem Aufrufer: `layout()` liefert sie als
// { labels, frets }, `choose(attr, value)` nimmt eine neue entgegen (merken und neu zeichnen). strings, frets: wie createFretboard.
export function createFretboardModule(section, { layout, choose, strings, frets }) {
  section.innerHTML = MODULE;
  const board = createFretboard(section.querySelector('#fretboard'), { strings, frets });
  const chips = [...section.querySelectorAll('[data-labels], [data-frets]')].map((b) => ({ b, attr: 'labels' in b.dataset ? 'labels' : 'frets' }));
  for (const { b, attr } of chips) b.addEventListener('click', () => choose(attr, b.dataset[attr]));
  return {
    // at: was position() gibt (fretboard, name, notes, nextName, nextNotes)
    update(at) {
      const now = layout();
      board.update({ notes: at.fretboard, labels: now.labels, spacing: now.frets });
      for (const { b, attr } of chips) pressed(b, b.dataset[attr] === now[attr]);
      setText(section.querySelector('#fretboard-text'), chordSentence(at));
    },
    resize: board.resize,
  };
}

// Textfassung für Screenreader: "Jetzt: Am (A, C, E). Als Nächstes: Dm (D, F, A)"; ohne folgenden nur der erste Teil, ohne Akkord (die Seite für eigene Tracks) leer
export function chordSentence({ name, notes, nextName, nextNotes }) {
  if (!notes) return '';
  const part = (k, chord, tones) => t(k, { chord, notes: tones.join(', ') });
  return nextNotes ? `${part('ui.fretboardNow', name, notes)}. ${part('ui.fretboardNext', nextName, nextNotes)}` : part('ui.fretboardNow', name, notes);
}
