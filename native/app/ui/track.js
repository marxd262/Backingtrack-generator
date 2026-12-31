// Page for a loaded track (track.html). The app decodes and analyses the file and plays it; this page shows
// the result in sync with the playback and sends the user's corrections (the "one" moved, the tempo counted at half or double,
// a chord entered in a bar (bar-chord.js), the key, the scale) to the core, which holds and stores them (native/PROTOKOLL.md section 4d).
// Fretboard, chord wheel, their texts and the remembered choices (language, labels, fret spacing) are the
// generator's own (this folder), so both pages look and behave alike. What the page shows comes from the core: the bars,
// chord changes, repeating parts and the tempo of the analysis with the corrections (the corrections' view, sections 4c and 4d),
// what the fretboard and the wheel show for the chords at the playhead (chordDisplays, section 4b), the lists of the selects
// from tables(). The page looks up by time in the core's lists and draws.
import { createFretboardModule } from './fretboard.js';
import { createWheel } from './wheel.js';
import { loadLayout, saveLayout } from './layout-state.js';
import { layoutStorage, readLang, saveLang } from './page-storage.js'; // the language and the layout's storage, shared with the generator's page
import { t, setLanguage } from './i18n/index.js';
import { countIn, initCountIn } from './count-in.js';
import { session, listen, post, on, correct, holds } from './session.js';
import { initSpaceKey } from './space-key.js';
import { createBarChord } from './bar-chord.js';
import { initHints } from './hints.js';
import TEXT from './track-text.js';

const send = post; // a message to the shell (native/PROTOKOLL.md section 7)
const $ = (id) => document.getElementById(id);
// a text of this page, or of the generator where this page has none
let lang = readLang();
const tr = (key, params) => (Object.hasOwn(TEXT[lang], key) ? TEXT[lang][key].replace(/\{(\w+)\}/g, (m, name) => String(params?.[name] ?? m)) : t(key, params));

let engine = { playing: false, beats: 0, at: 0 };
let track = null;                       // { name, version, seconds, analysis, peaks: Uint8Array, peakRate }
// the core's last answer for the song's corrections (Corrections::view): the scale in force, what the storage says, and its view of the
// analysis with the corrections (trackView's answer): the beats as counted, the tempo's text by the number of beats up to the playhead, the
// bars, the chord changes, the parts; empty until it came for this song
let corrected = null;
let gridBeats = [], tempos = [], bars = [], changes = [], sections = [];
let marks = []; // per bar what stands there, what the analysis reads and what was set by hand (Corrections::chords)
// the bar at a place: the first that ends after it, else the last, as the core finds it (enterChord); -1 without bars
const barAt = (t) => { const n = bars.findIndex((b) => t < b.end); return n < 0 ? bars.length - 1 : n; };
const keyInForce = () => corrected?.fix?.key ?? track.analysis.key; // the one chosen, else the analysis's
function showKey() { // a key chosen again since shows the hand until its answer
  const { root, mode } = keyInForce();
  if (!holds($('key-root'))) $('key-root').value = root === 'C#' ? 'Db' : root; // the analysis's one name the select spells otherwise
  if (!holds($('key-mode'))) $('key-mode').value = mode;
}
let loop = null;                        // { start, end } in seconds
let loopKind = null;                    // 'round' or 'part', the key that set it; null: drawn in the lane, or none
let rate = 1;

const ran = (e) => e.beats + (e.playing && !e.standing ? ((performance.now() - e.at) / 1000) * rate : 0); // one beat of the transport is one second
const seconds = () => Math.min(track ? track.seconds : 0, ran(engine));
// What the page last asked the engine for (playFile, stop, seek), until a report of the engine shows it: an input counts from there, not from the
// report before it, so two quick inputs are two (the messages wait in the shell's queue; the engine reports 30 times a second). A report shows it
// when it plays as asked within a quarter second of the place asked for, run on since; one that never does (a loop moved the place) gives way
// after a second. A wish within half a second of a place a late report could still show (the last report's, the wish before) is `near`: such a
// report would look like it, so only the second ends it (two keys from the last tenth of a bar are two bars). The displays follow the reports.
// shortcut: a message that waits in the shell's queue longer than a second lets the next input count from the report before it again, and a near
// wish lasts its full second even when the engine reached it at once: an input within it counts from the wish, also when the transport moved by
// itself meanwhile (the song's end, a loop's wrap), upgrade: when the engine's report names the last message the shell took
let wished = null; // { playing, beats, at, near, standing }: standing while the count-in is heard
const intended = () => (wished ? Math.min(track.seconds, ran(wished)) : seconds());
function wish(type, fields, playing, beats) {
  send(type, fields);
  const near = [engine, wished].some((e) => e && e.playing === playing && Math.abs(ran(e) - beats) < 0.5);
  wished = { playing, beats, at: performance.now(), near, standing: type === 'playFile' ? countIn() : engine.standing };
}
function seekTo(beats) {
  if (loop && beats >= loop.end) setLoop(null); // the transport would pull a place behind the loop back into it
  wish('seek', { beats }, (wished ?? engine).playing, beats);
  const x = beats * pxPerSec - lane.scrollLeft; // the lane shows every jump: while the song stands it follows nothing, nor just after the mouse wheel
  if (x < 0 || x > lane.clientWidth) lane.scrollLeft = beats * pxPerSec - lane.clientWidth * 0.15;
}
function setLoop(next, kind = null) {
  loop = next;
  loopKind = kind;
  send('loop', loop ?? { start: 0, end: 0 });
  $('loop-off').disabled = !loop;
  for (const id of ['round', 'part']) $(`loop-${id}`).setAttribute('aria-pressed', String(kind === id));
  drawLane();
}
// What a tuner's A has to be to match the song; within 10 cents of 440 Hz it is that (the measured value is no more exact)
const tuningText = (cents) => (Math.abs(cents) < 10 ? '440 Hz' : tr('track.tuned', { hz: Math.round(440 * 2 ** (cents / 1200)), cents: `${cents < 0 ? '−' : '+'}${Math.abs(cents)}` }));
const clock = (s) => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')}`;
// The fretboard module (labels, fret spacing, board, legend) is the generator's, with the choice it remembers:
// names or degrees, real or even frets hold for both pages. Its strings and frets come with tables() (built then).
let layout = loadLayout(layoutStorage);
let boardView = { fretboard: [], name: null, notes: null, nextName: null, nextNotes: null }; // empty until a track is there
let fretboard = null;
const showBoard = () => fretboard?.update(boardView);
const wheel = createWheel($('wheel'), { key: { root: 'A', mode: 'minor' }, wheel: { nodes: [], path: [] }, at: null }, (chord) => editBar(chord.name));
// What the displays show: the core's answer to the page's last question (a late answer to an older one is dropped). The numbers start at this
// load's time, so that an answer to the page before is none here.
const asked = { seq: Date.now() % 1e9, key: null, request: { key: { root: 'A', mode: 'minor' }, scale: 'minorPentatonic', chords: [], current: null, next: null } };
function ask(request) {
  Object.assign(asked, { seq: asked.seq + 1, key: request.key, request });
  send('chordDisplays', { seq: asked.seq, json: JSON.stringify(request) });
}
on('chordDisplays', (m) => {
  if (m.seq !== asked.seq || !m.json) return;
  const answer = JSON.parse(m.json);
  if (track) { boardView = answer; showBoard(); }
  wheel.update({ key: asked.key, wheel: answer.wheel, at: answer.at });
});
// the last question again after every load and every return to the page: an answer that came while the page lay in the browser's history is not
// sent again (the corrections' view comes with the answer to the page's sync, session.js)
addEventListener('pageshow', () => ask(asked.request));

// ---------- bars, chord changes and repeating parts: the core's (the corrections' view) ----------

// The view comes with a song's analysis, with the answer to the page's sync and to every input that changed the corrections. Drawn is a view of the
// song the page shows (the shell names its track's version; an answer to an input sent for the song before belongs to that one).
on('corrections', (m) => {
  if (!m.json || (track && m.version !== track.version)) return; // nothing changed, or another song's: the page keeps what it shows
  corrected = JSON.parse(m.json);
  marks = JSON.parse(m.chords || '[]');
  $('bar-chord').disabled = !marks.length;
  if (corrected.scale && !holds($('scale'))) $('scale').value = corrected.scale; // a scale chosen again since shows the hand until its answer
  if (track) showKey();
  showStorage();
  let legend;
  ({ beats: gridBeats, tempo: tempos, bars, changes, sections, legend } = corrected.view ?? { beats: [], tempo: [], bars: [], changes: [], sections: [], legend: [] });
  $('sections').replaceChildren(...legend.map(({ name, pattern, count, places }) => {
    const button = Object.assign(document.createElement('button'), { type: 'button', textContent: `${name}:  ${pattern.join(' | ')}   (${count}×)` });
    button.dataset.name = name;
    // the next place this pattern plays, from the playhead on (from the place last sought: two quick clicks are two places)
    button.addEventListener('click', () => seekTo(places.find((t) => t > intended() + 0.5) ?? places[0]));
    return button;
  }));
  shown.tempo = null; // draw() writes the tempo at the playhead
  shown.state = null;
  loopAgain();
  drawLane();
});
// What the storage of the corrections says (PROTOKOLL.md section 4d): could not be read, damaged or of a newer version (kept before the next save), not saved
function showStorage() {
  const { tracks, version, notStored } = corrected?.storage ?? {};
  const text = [tracks && tr(`ui.storage.tracks.${tracks}`, { version }), notStored && tracks !== 'unreadable' && tr('ui.storage.tracks.notStored')].filter(Boolean).join(' ');
  $('track-storage').hidden = !text;
  if ($('track-storage').textContent !== text) $('track-storage').textContent = text;
}
// An input: the core applies it to the song the page shows (`version`) and answers with the view. A select whose last input changed nothing or was
// refused (sent for the song before, the shell had the next one already) shows the page's view again
const fixTrack = (action, control) => track && correct(action, control, { version: track.version }).then((json) => {
  if (json || !control || holds(control)) return;
  if (control === $('scale') && corrected?.scale) $('scale').value = corrected.scale;
  showKey();
});
// a chord into the bar of the place last sought (the core finds the bar): a seek and an entry at once are two
const editBar = (chord) => fixTrack({ action: 'enterChord', at: intended(), chord });
// The window for a bar's chord: for the bar at the place t, and with `hit` (a double click in the lane) for the half hit there, where the halves differ
const barChord = createBarChord($('bar-pop'), { tr, enter: (action) => fixTrack(action) });
function openBar(t, source, hit = false) {
  const n = barAt(t), { start, beats } = bars[n], entry = marks[n];
  const split = hit && entry.now.length > 1 && entry.now[1] !== entry.now[2];
  barChord.open({ bar: n + 1, part: split ? (t < beats[beats.length / 2] ? 1 : 2) : 0, entry, roots: corrected.barChords.slice(0, 12), at: start, source });
}
// ... opened in the lane it stands over the bar, as far as the lane shows it
function openInLane(t, hit) {
  if (!marks.length) return;
  const { left, right, top, height } = lane.getBoundingClientRect(), at = left + bars[barAt(t)].start * pxPerSec - lane.scrollLeft;
  Object.assign($('bar-spot').style, { left: `${Math.min(right, Math.max(left, at))}px`, top: `${top}px`, height: `${height}px` });
  openBar(t, $('bar-spot'), hit);
}

// The take-over, once the page can send: what this page kept in the WebView's storage up to Task TC-2 (btg.track.<name>.<seconds>) goes to the core.
// Removed is what the core took or holds already; a key it could not take (failed) is sent again at the next load, one that is no correction
// (damaged) stays as the user's text.
try {
  const entries = Object.fromEntries(Object.keys(localStorage).filter((key) => key.startsWith('btg.track.')).map((key) => [key, localStorage.getItem(key)]));
  if (Object.keys(entries).length) {
    correct({ action: 'importLegacy', entries }).then((json) => {
      for (const [key, said] of Object.entries((json && JSON.parse(json).legacy) ?? {})) if (said === 'taken' || said === 'stored') localStorage.removeItem(key);
    }).catch(() => {}); // the storage refused: the keys are sent again at the next load
  }
} catch { /* no storage of the page: nothing to take over */ }

// The bar whose round and part the keys "Wiederholen" are for. A last bar the song's end cuts off, in a part of its own, is none: it belongs to the bar before
function repeated(t) {
  const n = barAt(t), bar = bars[n], before = bars[n - 1];
  return before && n === bars.length - 1 && bar.part !== before.part && bar.beats.length < before.beats.length ? before : bar;
}
// What the key `kind` repeats at the place t; null where it repeats nothing
function stretch(kind, t) {
  const { part, turn } = repeated(t) ?? {}, section = sections[part];
  if (!section || (kind === 'round' && !section.pattern)) return null;
  const round = bars.filter((b) => b.part === part && b.turn === turn);
  return kind === 'part' ? { start: section.start, end: section.end } : { start: round[0].start, end: round.at(-1).end };
}
function repeat(kind) { // the place lies in it already: the song plays on without a jump
  const next = stretch(kind, intended());
  if (next) setLoop(next, kind);
}
// After a new view the lit key repeats what lies in the loop's middle now; where that is nothing, the loop stays as if drawn by hand
function loopAgain() {
  if (!loopKind) return;
  const next = stretch(loopKind, (loop.start + loop.end) / 2);
  if (next?.start !== loop.start || next.end !== loop.end) setLoop(next ?? loop, next && loopKind);
}

// ---------- the lane: parts, chords, waveform, bar lines; scrolls and zooms in itself ----------

const lane = $('lane'), canvas = $('lane-canvas'), ctx = canvas.getContext('2d');
let pxPerSec = 20, followAfter = 0, drag = null; // drag: { x, t, moved, loop (the one before) }
let ROWS = { parts: [0, 18], chords: [18, 30], wave: [48, 100], ruler: [148, 22] }, laneHeight = 170;
const css = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();
const timeAt = (clientX) => (lane.scrollLeft + clientX - lane.getBoundingClientRect().left) / pxPerSec;
const beatNear = (t) => track.analysis.beats.reduce((best, b) => (Math.abs(b - t) < Math.abs(best - t) ? b : best), 0);

function setZoom(next, anchorTime = seconds(), anchorX = lane.clientWidth / 2) {
  if (!track) return;
  const fit = lane.clientWidth / track.seconds;
  pxPerSec = Math.min(400, Math.max(fit, next));
  $('lane-spacer').style.width = `${Math.ceil(track.seconds * pxPerSec)}px`;
  lane.scrollLeft = anchorTime * pxPerSec - anchorX;
  drawLane();
}
function drawLane() {
  const width = lane.clientWidth, ratio = devicePixelRatio || 1;
  laneHeight = lane.clientHeight; // set by the page's style; the room under it is not the lane's
  ROWS = { parts: [0, 18], chords: [18, 30], wave: [48, laneHeight - 70], ruler: [laneHeight - 22, 22] };
  if (canvas.width !== Math.round(width * ratio) || canvas.height !== Math.round(laneHeight * ratio)) {
    canvas.width = Math.round(width * ratio);
    canvas.height = Math.round(laneHeight * ratio);
    canvas.style.width = `${width}px`;
    canvas.style.height = `${laneHeight}px`;
  }
  ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
  ctx.fillStyle = css('--lcd');
  ctx.fillRect(0, 0, width, laneHeight);
  if (!track) return;
  const from = lane.scrollLeft / pxPerSec, to = from + width / pxPerSec, x = (t) => (t - from) * pxPerSec;
  const now = seconds(), ink = css('--lcd-ink'), ink2 = css('--lcd-ink-2'), pink = css('--pink'), teal = css('--teal');
  ctx.textBaseline = 'middle';
  // loop
  if (loop) { ctx.fillStyle = 'rgba(24, 162, 166, 0.28)'; ctx.fillRect(x(loop.start), 0, (loop.end - loop.start) * pxPerSec, laneHeight); }
  // waveform: the loudest sample of every 10 ms, mirrored
  const [waveY, waveH] = ROWS.wave, mid = waveY + waveH / 2;
  ctx.fillStyle = ink;
  for (let px = 0; px < width; px++) {
    const a = Math.floor((from + px / pxPerSec) * track.peakRate), b = Math.max(a + 1, Math.floor((from + (px + 1) / pxPerSec) * track.peakRate));
    let peak = 0;
    for (let i = a; i < b && i < track.peaks.length; i++) if (track.peaks[i] > peak) peak = track.peaks[i];
    const h = Math.max(1, (peak / 255) * waveH);
    ctx.globalAlpha = (from + px / pxPerSec) < now ? 0.45 : 1; // played part dimmer
    ctx.fillRect(px, mid - h / 2, 1, h);
  }
  ctx.globalAlpha = 1;
  // bar lines and numbers
  ctx.font = `11px ${css('--mono')}`;
  const step = Math.max(1, Math.ceil(46 / ((bars[1]?.end - bars[1]?.start || 2) * pxPerSec)));
  bars.forEach((bar, n) => {
    if (bar.end < from || bar.start > to) return;
    ctx.fillStyle = 'rgba(185, 242, 107, 0.25)';
    ctx.fillRect(Math.round(x(bar.start)), waveY, 1, waveH + ROWS.ruler[1]);
    if (n % step === 0) { ctx.fillStyle = ink; ctx.fillText(String(n + 1), x(bar.start) + 3, ROWS.ruler[0] + 11); }
  });
  // chords above the waveform, at their place
  ctx.font = `600 14px ${css('--sans')}`;
  const current = changes.findLastIndex((c) => c.t <= now + 0.01);
  changes.forEach((c, i) => {
    const end = changes[i + 1]?.t ?? track.seconds;
    if (end < from || c.t > to) return;
    const left = x(c.t), w = (end - c.t) * pxPerSec;
    ctx.fillStyle = i === current ? pink : i === current + 1 ? teal : '#fff';
    ctx.fillRect(left + 1, ROWS.chords[0] + 2, Math.max(1, w - 2), ROWS.chords[1] - 4);
    if (w > 16) { ctx.fillStyle = '#111'; ctx.fillText(c.chord, Math.max(left, 0) + 5, ROWS.chords[0] + ROWS.chords[1] / 2 + 1, Math.max(8, w - 8)); }
  });
  // ... with a line under what was set by hand: the whole bar, or its half
  ctx.fillStyle = '#111';
  marks.forEach(({ hand }, n) => {
    const { start, end, beats } = bars[n];
    if (end < from || start > to || !hand[0]) return;
    const half = beats[beats.length / 2], a = hand[1] === false ? half : start, b = hand[2] === false ? half : end;
    ctx.fillRect(x(a) + 3, ROWS.chords[0] + ROWS.chords[1] - 5, Math.max(1, (b - a) * pxPerSec - 6), 3);
  });
  // parts
  ctx.font = `11px ${css('--mono')}`;
  for (const { start, end, name, pattern } of sections) { // a part that does not repeat has no pattern
    if (end < from || start > to) continue;
    ctx.fillStyle = pattern ? 'rgba(111, 227, 230, 0.22)' : 'rgba(255, 255, 255, 0.08)';
    ctx.fillRect(x(start) + 1, 1, (end - start) * pxPerSec - 2, ROWS.parts[1] - 3);
    ctx.fillStyle = ink2;
    ctx.fillText(pattern ? `${name}  ${pattern.join(' | ')}` : name, Math.max(x(start), 0) + 5, 9, Math.max(10, x(end) - Math.max(x(start), 0) - 8));
  }
  // playhead
  ctx.fillStyle = pink;
  ctx.fillRect(Math.round(x(now)) - 1, 0, 2, laneHeight);
}

lane.addEventListener('wheel', (e) => { // the wheel moves the view, never the position in the song
  if (!track) return;
  e.preventDefault();
  if (e.ctrlKey) setZoom(pxPerSec * (e.deltaY < 0 ? 1.25 : 0.8), timeAt(e.clientX), e.clientX - lane.getBoundingClientRect().left);
  else lane.scrollLeft += e.deltaY + e.deltaX;
  followAfter = performance.now() + 4000;
}, { passive: false });
lane.addEventListener('scroll', drawLane);
// Two clicks at one place are for what the first one hit: its jump may have moved the lane under the second
let firstClick = 0;
canvas.addEventListener('mousedown', (e) => {
  if (e.detail === 1) firstClick = timeAt(e.clientX);
  else if (drag) drag.t = firstClick;
});
canvas.addEventListener('dblclick', (e) => {
  const y = e.clientY - canvas.getBoundingClientRect().top;
  if (y >= ROWS.chords[0] && y < ROWS.chords[0] + ROWS.chords[1]) openInLane(firstClick, true);
});
canvas.addEventListener('pointerdown', (e) => { if (track) { drag = { x: e.clientX, t: timeAt(e.clientX), moved: false, loop }; canvas.setPointerCapture(e.pointerId); } });
canvas.addEventListener('pointermove', (e) => {
  if (!drag) return;
  if (Math.abs(e.clientX - drag.x) > 5) drag.moved = true;
  if (!drag.moved) return;
  const [a, b] = [drag.t, timeAt(e.clientX)].sort((p, q) => p - q), [start, end] = [beatNear(a), beatNear(b)];
  loop = end > start && b - a >= (end - start) / 2 ? { start, end } : drag.loop; // less than half of what it would loop is a click that shook
  drawLane();
});
canvas.addEventListener('pointerup', (e) => {
  if (!drag) return;
  if (loop !== drag.loop) { setLoop(loop); seekTo(loop.start); } // a drag sets the loop
  else seekTo(Math.max(0, drag.t)); // a click jumps, also one that shook: the loop before stays
  drag = null;
  drawLane();
});
lane.addEventListener('keydown', (e) => {
  if (e.key === 'F2') { e.preventDefault(); openInLane(intended(), false); return; }
  if (!track || !['ArrowLeft', 'ArrowRight', 'Home'].includes(e.key)) return;
  e.preventDefault();
  const n = barAt(intended()); // from the place last sought: two quick keys are two bars
  const to = e.key === 'Home' ? 0 : bars[Math.min(bars.length - 1, Math.max(0, n + (e.key === 'ArrowRight' ? 1 : -1)))]?.start; // none before the core's answer
  if (to !== undefined) seekTo(to);
});
new ResizeObserver(() => { if (track) setZoom(pxPerSec); else drawLane(); }).observe(lane);

// ---------- controls ----------

// What needs the core's lists (the board's strings and frets, the scales) and the mixer's "Gesamt" is built when tables() and state() came
// with the answer to the page's sync; then the app is asked for the loaded track's analysis.
// shortcut: tables() comes with the whole sync (about 1 MB of the session's texts this page ignores), and as sync is queued, hello and so the
// analysis wait behind any queued session job, upgrade: a message for tables() alone when the load of this page is measured as slow
function build() {
  const { STANDARD_TUNING, FRETS, ROOTS, SCALES } = session.tables;
  fretboard = createFretboardModule($('mod-fretboard'), {
    layout: () => layout,
    choose(attr, value) { layout = { ...layout, [attr]: value }; saveLayout(layoutStorage, layout); showBoard(); },
    strings: STANDARD_TUNING,
    frets: FRETS,
  });
  showBoard();
  new ResizeObserver(() => fretboard.resize()).observe($('fretboard'));
  $('scale').append(...SCALES.map((id) => Object.assign(document.createElement('option'), { value: id })));
  $('key-root').append(...ROOTS.map((root) => Object.assign(document.createElement('option'), { value: root, textContent: root })));
  $('key-mode').append(...['major', 'minor', 'dorian'].map((id) => Object.assign(document.createElement('option'), { value: id }))); // the modes the analysis knows
  $('key-root').selectedIndex = $('key-mode').selectedIndex = -1; // no key before a track
  if (corrected?.scale) $('scale').value = corrected.scale; // a view that came before the lists: its scale, now that the select has it
  language(lang);
  setVolume(keptVolume());
  send('hello'); // the app sends the analysis of the loaded track again
}
// the corrections' rules are the core's (PROTOKOLL.md section 4d); a select shows the hand until the answer to its last input
$('bar-chord').addEventListener('click', () => openBar(intended(), $('bar-chord')));
$('scale').addEventListener('change', () => fixTrack({ action: 'setScale', scale: $('scale').value }, $('scale')));
for (const id of ['key-root', 'key-mode']) $(id).addEventListener('change', () => fixTrack({ action: 'setKey', key: { root: $('key-root').value, mode: $('key-mode').value } }, $(id)));
for (const [id, action] of [['one-back', 'oneBack'], ['one-on', 'oneOn'], ['tempo-half', 'tempoHalf'], ['tempo-double', 'tempoDouble'], ['reset-yes', 'reset']]) $(id).addEventListener('click', () => fixTrack({ action }));
// "Korrekturen verwerfen" asks first, when there is one: the entered chords cannot be brought back
function askReset(asking) {
  $('reset').hidden = asking;
  $('reset-ask').hidden = !asking;
}
$('reset').addEventListener('click', () => {
  const { shift, tempo, edits, ...others } = corrected?.fix ?? { edits: {} };
  if (!shift && (tempo ?? 1) === 1 && !Object.keys(edits).length && !Object.keys(others).length) return;
  askReset(true);
  $('reset-no').focus();
});
for (const id of ['reset-yes', 'reset-no']) $(id).addEventListener('click', () => { askReset(false); $('reset').focus(); });
// the picture takes room above the lane; the user may put it away (remembered)
const videoWanted = () => { try { return localStorage.getItem('btg.video') !== 'off'; } catch { return true; } };
function showVideo(on) {
  $('mod-video').hidden = !on;
  $('video-toggle').setAttribute('aria-pressed', String(on));
  if (!on) $('video').pause();
}
$('video').addEventListener('error', () => { $('mod-video').hidden = $('video-toggle').hidden = true; }); // a picture the browser cannot show (.avi, .wmv): none
$('video-toggle').addEventListener('click', () => {
  const on = $('mod-video').hidden;
  try { localStorage.setItem('btg.video', on ? 'on' : 'off'); } catch { /* then it holds until the page closes */ }
  showVideo(on);
});
initCountIn($('count-in'));
initHints();
$('open').addEventListener('click', () => send('openFile'));
// the songs opened last (the shell keeps them, and names those whose file is there)
// An open list stays as it is: no row moves away under the hand. So it is asked for before it opens, when the hand or the focus comes to the button
let recent = [];
const recentOpen = () => $('recent-pop').matches(':popover-open');
on('recent', ({ files }) => { recent = files; if (!recentOpen()) showRecent(); });
for (const type of ['pointerenter', 'focus']) $('recent-btn').addEventListener(type, () => { if (!recentOpen()) send('recent'); });
function showRecent() {
  const files = recent;
  $('recent-btn').hidden = !files.length;
  $('recent-pop').replaceChildren(...files.map(({ name, folder, path }) => {
    const button = Object.assign(document.createElement('button'), { type: 'button', textContent: name });
    button.append(Object.assign(document.createElement('small'), { textContent: folder }));
    button.addEventListener('click', () => { $('recent-pop').hidePopover(); send('loadFile', { path }); });
    return button;
  }));
}
$('recent-pop').addEventListener('toggle', (e) => { if (e.newState === 'open') $('recent-pop').querySelector('button')?.focus(); else showRecent(); });
$('play').addEventListener('click', () => { // starts or stops from what the page last asked for: two quick presses start and stop
  if ((wished ?? engine).playing) { wish('stop', {}, false, intended()); return; }
  const from = intended() >= track.seconds - 0.5 ? loop?.start ?? 0 : intended(); // at the end from the beginning, or from that of the part it repeats
  wish('playFile', { from, rate, countIn: countIn() }, true, from);
});
$('zoom-in').addEventListener('click', () => setZoom(pxPerSec * 1.5));
$('zoom-out').addEventListener('click', () => setZoom(pxPerSec / 1.5));
$('zoom-all').addEventListener('click', () => setZoom(0));
for (const kind of ['round', 'part']) $(`loop-${kind}`).addEventListener('click', () => repeat(kind));
$('loop-off').addEventListener('click', () => setLoop(null));
$('rate').addEventListener('input', () => { rate = Number($('rate').value) / 100; $('rate-out').textContent = `${$('rate').value} %`; send('fileRate', { rate }); });
// The own songs' volume, for every one of them and for this page alone: the mixer belongs to the generator's song. The first time it stands where "Gesamt"
// does; the curve is the same, so the same place is the same loudness.
const VOLUME = 'btg.fileVolume';
function setVolume(percent) {
  $('volume').value = percent;
  $('volume-out').textContent = `${percent} %`;
  send('fileVolume', { volume: percent / 100 });
  try { localStorage.setItem(VOLUME, percent); } catch { /* then it holds until the page closes */ }
}
function keptVolume() {
  let kept = null;
  try { kept = localStorage.getItem(VOLUME); } catch { /* no storage of the page */ }
  return /^\d+$/.test(kept) && Number(kept) <= 100 ? Number(kept) : Math.round(100 * session.state.mix.master);
}
$('volume').addEventListener('input', () => setVolume(Number($('volume').value)));
initSpaceKey(() => {
  if (!track || $('bar-pop').matches(':popover-open')) return false; // in the window the key chooses
  $('play').click();
});

on('engine', (m) => {
  engine = { ...m, at: performance.now() };
  if (wished && ((!wished.near && m.playing === wished.playing && Math.abs(m.beats - ran(wished)) < 0.25) || engine.at - wished.at > 1000)) wished = null;
  const f = m.file ?? {};
  $('loading').hidden = !f.loading && !f.error;
  $('loading-text').textContent = f.loading ? tr('track.loading', { name: f.name ?? '', percent: Math.round(100 * (f.progress ?? 0)) }) : tr('track.error', { error: f.error });
  $('progress').hidden = !f.loading;
  $('loading-close').hidden = f.loading;
  $('progress').value = f.progress ?? 0;
  const title = (f.loading ? f.name : track?.name) ?? tr('track.none'); // the file that loads, else the song the page shows
  if (shown.title !== title) $('title').dataset.hintText = title;
  set('title', title);
  set('track-device', m.device ? '' : tr('err.noDevice'));
});
$('loading-close').addEventListener('click', () => send('trackErrorSeen')); // the shell forgets why the last load failed
// Diagnosis, only when the app runs with BTG_POSITION_LOG=<file>: twice a second the engine says where it is, and
// the page writes that next to the position it shows (half way through the round trip, so the error is at most half
// of it), the age of the engine's last message and how the frames ran.
const probe = { id: null, frames: 0, longest: 0, last: 0, header: false };
setInterval(() => {
  if (!engine.positionLog || !engine.playing || !track) return;
  Object.assign(probe, { id: `p${performance.now()}`, t0: performance.now(), shown0: seconds() });
  send('ping', { id: probe.id });
}, 500);
on('pong', (m) => {
  if (m.id !== probe.id || m.beats === undefined) return;
  const t1 = performance.now(), at = (probe.shown0 + seconds()) / 2, chord = changes.findLast((c) => c.t <= at + 0.01);
  if (!probe.header) send('positionLog', { line: 'engine s\tshown s\tshown behind ms\tround trip ms\tage of engine message ms\tframes\tlongest frame ms\tspeed\tdevice Hz\tbuffer\toutput latency ms\tchord shown\tsince s' });
  probe.header = true;
  send('positionLog', { line: [m.beats.toFixed(3), at.toFixed(3), (1000 * (m.beats - at) / rate).toFixed(1), (t1 - probe.t0).toFixed(1), (t1 - engine.at).toFixed(1), probe.frames, probe.longest.toFixed(1), rate, engine.sampleRate, engine.bufferFrames, engine.outputLatencyMs?.toFixed(1), chord?.chord ?? '-', chord?.t.toFixed(2) ?? '-'].join('\t') });
  Object.assign(probe, { id: null, frames: 0, longest: 0 });
});
on('analysis', (m) => {
  const bytes = atob(m.peaks);
  track = { name: m.name, version: m.version, seconds: m.seconds, analysis: JSON.parse(m.json), peaks: Uint8Array.from(bytes, (c) => c.charCodeAt(0)), peakRate: m.peakRate };
  const a = track.analysis;
  $('tempo').textContent = `${Math.round(a.bpm)} bpm · ${a.meter}`;
  for (const id of ['play', 'one-back', 'one-on', 'tempo-half', 'tempo-double', 'reset', 'zoom-in', 'zoom-out', 'zoom-all', 'key-root', 'key-mode', 'scale', 'rate']) $(id).disabled = false;
  askReset(false);
  barChord.close(); // it was for a bar of the song before
  setLoop(null);
  // a video file: its picture runs along, muted (the sound is the engine's, so speed and loop apply)
  // The file is fetched whole and played from memory: the app's answers cannot be read in parts, and without
  // that a browser cannot jump inside a video.
  $('mod-video').hidden = $('video-toggle').hidden = true;
  URL.revokeObjectURL($('video').src);
  $('video').removeAttribute('src');
  if (m.video) {
    const version = m.version;
    fetch(`/media/video?v=${version}`).then((r) => (r.ok ? r.blob() : Promise.reject(new Error(r.status)))).then((blob) => {
      // another track was loaded meanwhile; or the shell has no picture to give (it answers a path it cannot serve with nothing)
      if (version !== track.version || !blob.size) return;
      $('video').src = URL.createObjectURL(blob);
      $('video-toggle').hidden = false;
      showVideo(videoWanted());
    }).catch(() => {}); // no picture then; the track plays all the same
  }
  wished = null; // what the page asked for on the song before counts for none of this one
  corrected = null;
  showKey();
  gridBeats = tempos = bars = changes = sections = marks = []; // the song without bars, changes and parts until the core's view of it comes (with the analysis)
  $('bar-chord').disabled = true;
  $('sections').replaceChildren();
  shown.state = null;
  // about sixteen bars in view, with the playhead (a song found again after the generator stands where it was left); "Alles" shows the whole track
  setZoom(lane.clientWidth / (16 * 4 * 60 / a.bpm), seconds(), lane.clientWidth * 0.15);
});

// ---------- display: follows the engine's position, writes only what changed ----------

const shown = {};
const set = (id, text) => { if (shown[id] !== text) { shown[id] = text; $(id).textContent = text; } };
function draw() {
  requestAnimationFrame(draw);
  if (engine.positionLog) { // diagnosis: how the frames run
    const at = performance.now();
    if (probe.last) probe.longest = Math.max(probe.longest, at - probe.last);
    probe.last = at;
    probe.frames++;
  }
  set('play', tr(engine.playing ? 'track.stop' : 'track.start'));
  const here = barAt(seconds());
  set('bar-chord', tr('track.barChord', { bar: here < 0 ? '–' : here + 1, chord: bars[here]?.label ?? '–' }));
  set('tuning', track ? tuningText(track.analysis.tuningCents) : '–');
  if (!track) return;
  const t = seconds();
  const now = changes.findLastIndex((c) => c.t <= t + 0.01), next = changes[now + 1];
  const bar = bars.findIndex((b) => t < b.end), beat = bar >= 0 ? bars[bar].beats.findLastIndex((b) => b <= t + 0.01) : -1;
  const chord = now >= 0 ? changes[now].chord : null;
  set('chord', chord ?? '–');
  set('next', next ? next.chord : '–');
  const up = gridBeats.findLastIndex((b) => b <= t) + 1; // the beats up to the playhead
  const left = next ? Math.max(1, next.beats - up) : 0; // those after it up to the next change; a pushed chord comes before its beat
  set('next-label', !next ? tr('track.next') : left === 1 ? tr('track.nextInOne') : tr('track.nextIn', { n: left }));
  set('position', bar >= 0 ? tr('track.position', { bar: bar + 1, beat: Math.max(1, beat + 1) }) : '–');
  set('time', `${clock(t)} / ${clock(track.seconds)}`);
  if (tempos.length) set('tempo', tempos[up]); // the tempo where the track is now (it may change); none with fewer than ten beats
  // what depends on the chord, the bar and the part: only when one of them changes
  const part = bar >= 0 ? bars[bar].part : -1;
  const state = `${chord}|${next?.chord}|${bar}|${part}|${corrected?.scale}`; // the scale in force: a new one is shown at once, not at the next chord
  if (shown.state !== state) {
    shown.state = state;
    const s = sections[part]; // its pattern, when it repeats
    // the fretboard and the wheel show the core's answer for the chord at the playhead, the next one and the chords of the part, in the key and scale in force (chordDisplays)
    ask({ key: keyInForce(), chords: s ? s.used : [], current: chord, next: next?.chord ?? null });
    set('pattern-label', s?.pattern ? tr('track.patternAt', { name: s.name, turn: bars[bar].turn, repeats: s.repeats }) : tr('track.noPattern'));
    const again = sections[repeated(t)?.part];
    $('loop-part').disabled = !again;
    $('loop-round').disabled = !again?.pattern;
    $('pattern').replaceChildren(...(s?.pattern ?? []).map((p, i) => Object.assign(document.createElement('li'), { textContent: p, className: i === bars[bar].place ? 'on' : '' })));
    [...$('sections').children].forEach((b) => b.classList.toggle('on', b.dataset.name === s?.name));
  }
  if (!$('mod-video').hidden) { // the picture follows the engine: same place, same speed
    const video = $('video');
    if (video.playbackRate !== rate) video.playbackRate = rate;
    const runs = engine.playing && !engine.standing; // not yet while it is counted in
    if (runs && video.paused) video.play().catch(() => {});
    if (!runs && !video.paused) video.pause();
    if (Math.abs(video.currentTime - t) > (engine.playing ? 0.25 : 0.04)) video.currentTime = t;
  }
  // the lane follows the playhead while it plays, unless the user just moved the view
  if (engine.playing && performance.now() > followAfter) {
    const x = t * pxPerSec - lane.scrollLeft;
    if (x > lane.clientWidth * 0.85 || x < 0) lane.scrollLeft = t * pxPerSec - lane.clientWidth * 0.15;
  }
  drawLane();
}

// ---------- language: chosen in the app's strip, the same for every page ----------

function language(next) {
  lang = next;
  barChord.close(); // opened again it speaks the new one
  setLanguage(lang); // the generator's components take their texts from there
  document.documentElement.lang = lang;
  document.title = tr('track.title');
  for (const el of document.querySelectorAll('[data-i18n]')) el.textContent = tr(el.dataset.i18n);
  for (const el of document.querySelectorAll('[data-i18n-label]')) el.setAttribute('aria-label', tr(el.dataset.i18nLabel));
  $('tuning').dataset.hintText = tr('track.tuningHint'); // shown by hints.js
  $('tuning').setAttribute('aria-description', tr('track.tuningHint'));
  for (const option of $('scale').options) option.textContent = tr(`scale.${option.value}`);
  for (const option of $('key-mode').options) option.textContent = tr(`mode.${option.value}`);
  showStorage();
  for (const id of Object.keys(shown)) delete shown[id]; // draw() writes the rest anew
  send('language', { lang }); // the strip shows the choice
}
let built = false;
listen((what, value) => {
  if (!built && session.tables && session.state) { built = true; build(); } // the answer to the page's sync has come whole
  if (what === 'language') { saveLang(value); language(value); }
});
language(lang);
draw();
