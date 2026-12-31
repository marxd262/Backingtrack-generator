// The page's only door to the app's shell (native/PROTOKOLL.md section 7): it keeps the last texts the shell sent (the session's state, derived, tables,
// profiles, the position, the lanes; the engine's reports and the voices' state), tells its listeners what changed, and sends the page's actions and
// the transport's messages. No other module of the page talks to window.__JUCE__.
const backend = window.__JUCE__.backend;
const listeners = new Set();

export const session = {
  tables: null, state: null, derived: null, profiles: null, position: null,
  change: null, // the flags of the last answer to an action (null after one without)
  lanes: null, // { number, bpm, beats, events }: the events at the tempo bpm, the loop's length in beats
  voices: null, // Engine::voiceStatus per layer ("ready", "silent", "error: ...")
  reported: null, // derived().voices as they were when the voices' state last came
  voicesDue: false, // an answer's engine call sets voices or the track: its voices' state follows before the next answer
  // "layer id/variant" of every voice the engine reported ready since this load: such a pack is ready again at once (voices-panel.js voiceLoad).
  // shortcut: holds while the engine keeps every pack it read, upgrade: when the engine drops packs, the shell says which are loaded
  loaded: new Set(),
  engine: { playing: false, standing: false, beats: 0, cursor: 0, bpm: 120, peaks: {}, device: 'unbekannt', at: 0 }, // device fehlt: kein Audiogerät
  undo: false, redo: false, // the song has a step back, one forth (undo.js)
  // the waveform of the session's song as far as the shell has rendered it ({ number, seconds, rate, peaks: Uint8Array, done }; 255: not yet),
  // and the one before it (a new song: shown faintly where the new one is not rendered yet)
  wave: null, waveBefore: null,
  exporting: null, // { phase, progress, error } of the export that runs or ended last (exportAv); null: none, or its end was seen
};

/** fn(what) after the shell sent something new: 'tables', 'state', 'profiles', 'position', 'lanes', 'wave', 'voices', 'exporting', 'playing' (the transport started or
 *  stopped, its lead ended, or a preview of the chord choice began or ended: engine.preview), 'language' (with the language the app's strip chose). */
export const listen = (fn) => listeners.add(fn);
const tell = (what, value) => { for (const fn of listeners) fn(what, value); };

/** A message to the shell other than an action: playSession, stop, seek, loop, language (section 7). */
export const post = (type, fields = {}) => backend.emitEvent('btg', { type, ...fields });

// Every action has a number; the shell's answer names the number of the action it answers. A step the shell drops because the next one replaces it
// gets no answer of its own: the newer one's answer covers it. The numbers start at this load's time (in ms, below 2^31 for the shell's int), and
// an answer to a number at or below that start belongs to the page loaded before: it releases nothing here.
const first = Date.now() % 1e9;
let sent = first;
const held = new Map(); // control -> the number of the last action it sent
const waiting = []; // { n, resolve } of send()
let starting = null; // { n, resolve } of start()
let answered = []; // the resolves of an answer whose profiles follow it

/** An action (section 3). `control`: the element that sent it; it shows the hand, not the session, until the answer to this or a newer action
 *  has come (a fader being dragged does not jump back to an older answer). Resolves with the state that answers it, after the profiles that come
 *  with it. */
export function send(action, control) {
  const n = ++sent;
  if (control) held.set(control, n);
  post('action', { json: JSON.stringify(action), seq: n });
  return new Promise((resolve) => waiting.push({ n, resolve }));
}
/** The control still shows the hand: an action it sent is not answered yet. */
export const holds = (control) => held.has(control);
// an answer to the number n covers every number before it (the shell's one queue answers in the order the page sent)
const release = (n) => { for (const [control, last] of held) if (last <= n) held.delete(control); };

const corrected = new Map(); // number -> resolve of correct()
/** An input of the own songs' page (section 5b): an action of the core's corrections, numbered and held like send() (`fields`: the message's
 *  others, `version` of the track it is for). Resolves with the answer's text: the corrections' view, empty when it changed nothing. */
export function correct(action, control, fields = {}) {
  const n = ++sent;
  if (control) held.set(control, n);
  post('fix', { json: JSON.stringify(action), seq: n, ...fields });
  return new Promise((resolve) => corrected.set(n, resolve));
}

/** "Los": the shell plays the session's song from its cursor, after a count-in when asked for one. Resolves with the engine's first report of this start (its `run` is the start's number):
 *  `playing` false and `error` when the start failed. */
export function start(countIn = false) {
  const n = ++sent;
  post('playSession', { seq: n, countIn });
  return new Promise((resolve) => { starting = { n, resolve }; });
}

/** fn(message) for each event `name` of the shell (section 7): the own songs' page hears its own (engine, analysis, pong, chordDisplays, corrections) through this door too. */
export const on = (name, fn) => backend.addEventListener(name, fn);
on('tables', (m) => { session.tables = JSON.parse(m.json); tell('tables'); });
on('derived', (m) => { session.derived = JSON.parse(m.json); }); // comes before the state it belongs to, when its text changed
on('state', (m) => {
  session.state = JSON.parse(m.json);
  session.change = m.change ?? null;
  session.undo = m.undo;
  session.redo = m.redo;
  const c = session.change;
  if (c && (c.events || c.voices || c.restart)) session.voicesDue = true;
  const due = [];
  if (typeof m.seq === 'number' && m.seq > first) {
    release(m.seq);
    for (let i = waiting.length - 1; i >= 0; i--) if (waiting[i].n <= m.seq) due.push(waiting.splice(i, 1)[0].resolve);
  }
  tell('state');
  const state = session.state;
  if (c?.profiles) answered.push(...due.map((resolve) => () => resolve(state)));
  else for (const resolve of due) resolve(state);
});
on('profiles', (m) => {
  session.profiles = JSON.parse(m.json);
  tell('profiles');
  const due = answered;
  answered = [];
  for (const resolve of due) resolve();
});
const exports = []; // { key, name, resolve } of exportFile()
/** The text of the file the export buttons give for the row `key` (Session::exportFile, section 3), as it stands after the actions sent before;
 *  empty: no file. */
export function exportFile(key, name) {
  post('export', { key, name });
  return new Promise((resolve) => exports.push({ key, name, resolve }));
}
on('export', (m) => {
  const i = exports.findIndex((e) => e.key === m.key && e.name === m.name);
  if (i >= 0) exports.splice(i, 1)[0].resolve(m.json);
});
const saves = new Map(); // number -> resolve of saveFile()
/** The file of exportFile(key, name), as it stands after the actions sent before, saved by the shell under the name `file` (section 7: a save dialog,
 *  or the tests' folder). Resolves with the shell's answer { result, error }: result 'saved', 'cancelled', 'failed' (error: the system's reason) or
 *  'nothing' (no text, no file). It can take as long as the user looks at the dialog. Numbered as the actions are: an answer to the page loaded
 *  before matches none. */
export function saveFile(key, name, file) {
  const n = ++sent;
  post('saveFile', { key, name, file, seq: n });
  return new Promise((resolve) => saves.set(n, resolve));
}
on('saveFile', (m) => {
  saves.get(m.seq)?.(m);
  saves.delete(m.seq);
});
/** The session's song as MP3 or MP4 (section 7, exportAv), as it stands after the actions sent before: `fields` the format, the settings and the
 *  page's texts for the pictures. What the shell reports of it is session.exporting, until the phase is 'saved', 'cancelled' or 'failed'; the
 *  shell reports an export begun on the page loaded before too. */
export function exportAv(fields) {
  session.exporting = { phase: 'place', progress: 0 }; // until the shell answers: its dialog asks for the file
  post('exportAv', { ...fields, seq: ++sent });
}
on('exportAv', (m) => { session.exporting = m; tell('exporting'); });
on('corrections', (m) => { // before the own songs' page draws it: a control it answers shows the core again
  if (typeof m.seq !== 'number' || m.seq <= first) return;
  release(m.seq);
  corrected.get(m.seq)?.(m.json);
  corrected.delete(m.seq);
});
on('position', (m) => { session.position = JSON.parse(m.json); tell('position'); });
on('events', (m) => { session.lanes = { number: m.number, bpm: m.bpm, beats: m.beats, tail: m.tail, events: JSON.parse(m.json) }; tell('lanes'); });
on('wave', (m) => {
  if (session.wave && session.wave.number !== m.number) session.waveBefore = session.wave;
  session.wave = { number: m.number, seconds: m.seconds, rate: m.rate, done: m.done, peaks: Uint8Array.from(atob(m.peaks), (ch) => ch.charCodeAt(0)) };
  tell('wave');
});
on('voices', (m) => {
  session.voices = m;
  session.reported = session.derived?.voices ?? null;
  for (const [layer, v] of Object.entries(session.reported ?? {})) if (m[layer] === 'ready') session.loaded.add(`${layer} ${v.id}/${v.variant}`);
  session.voicesDue = false;
  tell('voices');
});
on('engine', (m) => {
  const before = session.engine;
  session.engine = { ...m, at: performance.now() };
  if (starting && m.run === starting.n) {
    starting.resolve(session.engine);
    starting = null;
  }
  if (m.playing !== before.playing || m.standing !== before.standing || m.preview !== before.preview || !m.device !== !before.device) tell('playing');
});
on('language', (lang) => tell('language', lang));

/** The transport's place now: the engine's beats, run on at its tempo since its last report (not in the lead, where its clock stands). */
export const beatsNow = () => {
  const e = session.engine;
  return e.beats + (e.playing && !e.standing ? ((performance.now() - e.at) / 1000) * (e.bpm / 60) : 0);
};

// After every load (pageshow comes with the first load too, and when the browser returns to the page from its history with the back key): everything
// the page draws from. Its answer carries its number: a hold of a control from before the return ends with it. `page` says which page this is,
// 'track', 'audition' or (every other file: the generator's) 'generator': the shell's strip follows it, and the sound of the page left stops.
const pageName = ['track', 'audition'].find((name) => location.pathname.endsWith(`/${name}.html`)) ?? 'generator';
addEventListener('pageshow', () => post('sync', { seq: ++sent, page: pageName }));
