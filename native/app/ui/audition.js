// The audition page (audition.html): the voice and variant of each instrument (the generator's voices panel, with the voices it hides), a note of
// each layer that has one, the fine values of the sound as sliders, and their export. It draws what the session answers (derived().tunables,
// derived().voices, state, tables()) and sends what the user does (setVoice, setTunable, resetTunables as actions; note and exportTunables as
// messages; playSession and stop for the song), native/PROTOKOLL.md sections 3, 4 and 7. It holds no values: a slider that is being moved shows the
// hand until the answer to its last step has come (session.js holds()), then the session's value.
import { t, setLanguage } from './i18n/index.js';
import { session, listen, send, post, on, start, holds } from './session.js';
import { $, setText, setAttr } from './dom.js';
import { readLang, saveLang } from './page-storage.js';
import { syncLcdSelects } from './lcd-select.js';
import { initVoices, voiceLoad } from './voices-panel.js';

const el = (tag, props = {}) => Object.assign(document.createElement(tag), props);
const NOTE_LAYERS = ['bass', 'chords', 'pad', 'lead']; // the layers the shell's `note` plays (it ignores the others)

let lang = readLang();
// Every face the page uses is loaded before it draws its first text (its texts come with the answer to sync, and a face asked for only then, such as
// Barlow 600 for the bold headings and the go button, would still be loading when the page is ready or a test ends). A load that does not settle
// within FONTS_WAIT_MS does not keep the page blank: it draws then with what is there.
const FONTS_WAIT_MS = 3000;
let fontsLoaded = false;
Promise.race([Promise.all(['400 16px Barlow', '500 16px Barlow', '600 16px Barlow', '400 14px "Share Tech Mono"'].map((face) => document.fonts.load(face))),
  new Promise((done) => setTimeout(done, FONTS_WAIT_MS))]).catch(() => {}).then(() => { fontsLoaded = true; render(); });
let starting = false; // "Los" sent, the engine has not reported the start yet: a second click does nothing (as on the generator's page)
let stopped = false; // "Stopp" sent, the engine has not reported that it stands yet: a click until then starts
let startFailed = false; // the last start did not play, until the next start
let said = null; // { key, params } of the line under the buttons (an export's, a reset's), until the next input of the page

// Like the other pages: the language is the strip's choice, the page's own keys do not exist here.
function setLang(next) {
  lang = next;
  saveLang(lang);
  post('language', { lang });
  render();
}
listen((what, value) => {
  if (what === 'tables' && !built) build();
  if (what === 'language' && (value === 'de' || value === 'en')) setLang(value);
  else if (what === 'playing') { if (!playing()) stopped = false; render(); } // as app.js: the report that it stands ends "Stopp" sent
  else render();
});
addEventListener('load', () => post('language', { lang }));

const say = (key, params) => { said = key ? { key, params } : null; render(); };
// What the export field shows is the values as they were: a change of a fine value or a voice empties it (and the line under the buttons)
const stale = () => { $('export-text').value = ''; say(null); };

// ---------- the song: the session's, as on the generator's page ----------
// shortcut: this is app.js's start and stop logic copied (it lives in that module's scope with the rest of the generator page, which cannot be
// required without building that page), upgrade: when app.js's play logic is a module of its own, then both pages use it

const playing = () => session.engine.playing;
$('go').addEventListener('click', async () => {
  if (starting) return;
  if (playing() && !stopped) {
    post('stop');
    stopped = true;
    render();
    return;
  }
  starting = true;
  startFailed = false;
  render();
  const report = await start();
  starting = false;
  stopped = false;
  startFailed = !report.playing;
  render();
});

// ---------- built once, when the tables are there ----------

let built = null; // { renderVoices }
const groups = new Map(); // key of a table of derived().tunables -> { box, rows: [{ box, input, out, note }] }

function build() {
  for (const layer of session.tables.VOICE_LAYERS) {
    const box = el('section', { className: 'module instrument' });
    box.dataset.layer = layer;
    box.setAttribute('aria-labelledby', `inst-title-${layer}`);
    const title = el('h3', { className: 'module-title', id: `inst-title-${layer}` });
    title.dataset.i18n = `layer.${layer}`;
    box.append(title, el('div', { className: 'inst-voice' }));
    if (NOTE_LAYERS.includes(layer)) {
      const note = el('button', { type: 'button', className: 'chip', id: `note-${layer}` });
      note.dataset.i18n = 'audition.note';
      note.addEventListener('click', () => post('note', { layer }));
      box.append(note);
    }
    $('voices').append(box);
  }
  built = { renderVoices: initVoices({ hidden: true, timbreHint: false }) }; // the voices the generator hides are offered here
}

// one table of fine values: a heading and a row for each value (min, max and step are the table's, fixed for its key)
function buildGroup(table) {
  const id = `tune-${table.key.replaceAll('/', '-')}`;
  const box = el('section', { className: 'module' });
  box.setAttribute('role', 'group'); // a group with the table's name, not a landmark for each of the tables
  box.setAttribute('aria-labelledby', `${id}-title`);
  box.append(el('h3', { className: 'module-title', id: `${id}-title`, textContent: table.key }));
  const rows = table.values.map(({ name, min, max, step }) => {
    const row = el('div', { className: 'tune' });
    const names = el('div');
    const label = el('label', { className: 'lbl', htmlFor: `${id}-${name}`, textContent: name });
    const note = el('span', { className: 'lbl tune-note', id: `${id}-${name}-note` });
    names.append(label, note);
    const input = el('input', { type: 'range', id: `${id}-${name}`, min, max, step });
    input.setAttribute('aria-describedby', note.id);
    input.setAttribute('aria-label', `${table.key} ${name}`); // the name says which table the value belongs to ("level" is in about 15)
    const out = el('output', { className: 'lcd', htmlFor: input.id });
    out.setAttribute('aria-live', 'off'); // the slider's aria-valuetext says the value; an output would say it at every step
    row.append(names, input, out);
    input.addEventListener('input', () => {
      send({ action: 'setTunable', key: table.key, name, value: Number(input.value) }, input);
      stale(); // renders: the output follows the hand
    });
    box.append(row);
    return { box: row, input, out, note };
  });
  return { box, rows };
}

// ---------- drawing ----------

function renderTunables() {
  const tables = session.derived.tunables;
  const host = $('tunables');
  for (const [key, group] of groups) if (!tables.some((table) => table.key === key)) { group.box.remove(); groups.delete(key); }
  for (const table of tables) {
    if (!groups.has(table.key)) groups.set(table.key, buildGroup(table));
    const { rows } = groups.get(table.key);
    table.values.forEach((v, i) => {
      const { box, input, out, note } = rows[i];
      // a slider that is being moved shows the hand until the answer to its last step is there
      const value = holds(input) ? input.value : String(v.now);
      if (input.value !== value) input.value = value;
      setText(out, value);
      const changed = v.changed ? t('audition.changed', { value: v.value }) : '';
      setText(note, changed);
      setAttr(input, 'aria-valuetext', changed ? `${value} (${changed})` : value);
      setAttr(box, 'data-changed', String(v.changed));
    });
  }
  // the order of the tables only when it differs (moving a slider's element would take its focus)
  const boxes = tables.map((table) => groups.get(table.key).box);
  if (boxes.some((box, i) => host.children[i] !== box) || host.children.length !== boxes.length) host.replaceChildren(...boxes);
}

function render() {
  const { tables, state, derived } = session;
  if (!tables || !state || !derived || !built || !fontsLoaded) return; // until the answer to sync is there and the fonts are
  setLanguage(lang);
  document.documentElement.lang = lang;
  document.title = t('audition.title');
  for (const e of document.querySelectorAll('[data-i18n]')) setText(e, t(e.dataset.i18n));
  for (const e of document.querySelectorAll('[data-i18n-label]')) setAttr(e, 'aria-label', t(e.dataset.i18nLabel));
  for (const layer of NOTE_LAYERS) setAttr($(`note-${layer}`), 'aria-label', t('audition.noteLabel', { layer: t(`layer.${layer}`) }));

  const { track, scale, style } = state;
  setText($('song'), `${t('ui.keyScale', { root: track.key.root, scale: t(`scale.${scale}`) })} · ${t(`style.${style}`)} · ${track.bpm} ${t('ui.bpm')}`);
  const loading = starting && !playing() && tables.VOICE_LAYERS.some((layer) => voiceLoad(layer) === 'loading');
  setText($('go'), t(playing() ? 'ui.stop' : loading ? 'voice.status.loading' : 'ui.go'));
  setAttr($('go'), 'aria-busy', String(loading));
  $('go').classList.toggle('playing', playing());
  setText($('play-message'), [startFailed ? t('err.playFailed') : '', session.engine.device ? '' : t('err.noDevice')].filter(Boolean).join(' '));
  setText($('tools-message'), said ? t(said.key, said.params) : '');

  built.renderVoices();
  renderTunables();
  syncLcdSelects();
}

// ---------- the buttons of the fine values ----------

$('voices').addEventListener('change', stale); // a voice chosen (the selects' change bubbles) changes the tables that the export would give

$('reset').addEventListener('click', async () => {
  await send({ action: 'resetTunables' });
  $('export-text').value = ''; // what it held was the values before
  say('audition.resetDone');
});
// The export, as the profile window's "Kopieren" does it: the session's text (the changed values, in the form of sound.json) goes into the field,
// selected, and to the clipboard; where that refuses, the text stays in the field for a copy by hand. It is answered in order with the actions sent before.
$('export').addEventListener('click', () => post('exportTunables'));
on('exportTunables', async ({ json }) => {
  const text = $('export-text');
  if (json === '{}') { // nothing changed
    text.value = '';
    say('audition.nothing');
    return;
  }
  text.value = json;
  text.select();
  try {
    await navigator.clipboard.writeText(json);
    say('ui.profileCopied');
  } catch {
    text.select();
    say('ui.profileCopyFailed');
  }
});

render();
