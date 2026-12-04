// Labels for a jam-track video from its chord display, in the format of C:\dev\samples-raw\analysis-tests\LIESMICH-labels.txt.
// Two steps, because someone has to read the chord names once:
//   node native/tools/video-labels.mjs <video> <out.json> [--region x,y,w,h] [--from s] [--to s] [--dark]
//   node native/tools/video-labels.mjs <video> <out.json> --cells x,y,w,h,columns,rows [--from s] [--to s]
//       for a chart whose current cell is highlighted (a colour or a box): the cells of the grid are the groups (one name each)
//       reads the display 8 times a second and sorts the pictures by the picture of the chord name; writes one cut-out per
//       picture into <out>.groups/ and names.json there, with "?" for every group
//   (a person or an agent writes the chord name of each cut-out into names.json, "-" for one without a chord)
//   node native/tools/video-labels.mjs <video> <out.json> --names [--title t] [--source url] [--key "E minor"] [--scale "E Aeolian"] [--bpm n]
//       writes the label
//   node native/tools/video-labels.mjs --self-test
// --region: where the chord name is, in pixels of a 1920x1080 picture (scaled to the video's size); the default is the
// chord circle of Elevated Jam Tracks. --dark: the chord name is dark on a light box (Backing Tracks Center, Jam Track Lab); without it
// such pictures all fall into one group. Needs ffmpeg. The videos stay outside the repository.
import { execFileSync } from 'node:child_process';
import { strict as assert } from 'node:assert';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';

const FPS = 8, W = 64, H = 48, WHITE = 215, SAME = 0.15, FADE = 0.25;

// The chord changes in a run of pictures, `fps` a second: `frames` holds a chord name per picture, or '-' for a
// picture without one (a cross-fade between two chords, or no display). A change sits where its cross-fade begins,
// unless the gap is longer than a cross-fade (FADE s): then where the chord's first picture is. Returns
// { chords: [{ t, chord }], until } with `until` the end of the last chord's pictures.
export function changesFrom(frames, fps) {
  const chords = [];
  let blankFrom = null, until = 0;
  frames.forEach((name, f) => {
    if (name === '-') { blankFrom ??= f; return; }
    const at = blankFrom !== null && (f - blankFrom) / fps <= FADE ? blankFrom / fps : f / fps;
    blankFrom = null;
    if (chords.at(-1)?.chord !== name) chords.push({ t: at, chord: name });
    until = (f + 1) / fps;
  });
  return { chords, until };
}

// The highlighted cell of a chart from each cell's distance to its usual colour (RGB, 0 to 441): the farthest, if it is far (HIGHLIGHT) and
// clearly farther than the next (CLEAR times); else -1.
const HIGHLIGHT = 20, CLEAR = 1.6;
export function highlightOf(distances) {
  let best = -1, top = 0, second = 0;
  distances.forEach((d, i) => { if (d > top) { second = top; top = d; best = i; } else if (d > second) second = d; });
  return top >= HIGHLIGHT && top >= CLEAR * second ? best : -1;
}

if (process.argv.includes('--self-test')) {
  assert.deepEqual(changesFrom(['A', 'A', '-', 'B', 'B', 'B', '-', 'A'], 8),
    { chords: [{ t: 0, chord: 'A' }, { t: 0.25, chord: 'B' }, { t: 0.75, chord: 'A' }], until: 1 });
  // a long stretch without a display before the first chord is no cross-fade: the chord starts with its picture
  assert.deepEqual(changesFrom([...Array(20).fill('-'), 'A', 'A'], 8), { chords: [{ t: 2.5, chord: 'A' }], until: 2.75 });
  // the same chord on both sides of a cross-fade is no change; the display ending ends the labels
  assert.deepEqual(changesFrom(['A', '-', 'A', 'A', '-', '-', '-', '-'], 8), { chords: [{ t: 0, chord: 'A' }], until: 0.5 });
  // a chart whose current cell is highlighted: the cell far off its usual colour, clearly more than the next; none when no cell stands out
  assert.equal(highlightOf([3, 60, 5, 4]), 1);
  assert.equal(highlightOf([3, 30, 25, 4]), -1); // two alike: no clear highlight (a cross-fade, a page change)
  assert.equal(highlightOf([3, 8, 5, 4]), -1);   // nothing stands out
  console.log('video-labels self-test: ok');
  process.exit(0);
}

const args = process.argv.slice(2);
const option = (name, fallback) => { const i = args.indexOf(`--${name}`); return i < 0 ? fallback : args.splice(i, 2)[1]; };
const flag = (name) => { const i = args.indexOf(`--${name}`); if (i >= 0) args.splice(i, 1); return i >= 0; };
const named = flag('names');
const dark = flag('dark'); // dark letters on a light box (Backing Tracks Center, Jam Track Lab): the ink is what is below DARK
const DARK = 90;
// a chart whose current cell is highlighted: x,y,w,h of the whole grid (1920x1080 pixels, scaled like --region), its columns and rows
const cellsArg = option('cells', null);
const regionArg = option('region', '940,230,260,170'), from = Number(option('from', '0')), to = option('to', null);
const title = option('title', null), source = option('source', null), keyArg = option('key', null), scale = option('scale', null), bpmArg = option('bpm', null);
const [video, out] = args;
if (!video || !out) throw new Error('usage: video-labels.mjs <video> <out.json> [--region x,y,w,h] [--from s] [--to s] | --names [...] | --self-test');
const groupsDir = `${out}.groups`;
const ffmpeg = (a, options = {}) => execFileSync('ffmpeg', ['-v', 'error', '-y', ...a], { maxBuffer: 1 << 30, ...options });
const width = Number(execFileSync('ffprobe', ['-v', 'error', '-select_streams', 'v:0', '-show_entries', 'stream=width', '-of', 'csv=p=0', video], { encoding: 'utf8' }).trim());
const [x, y, w, h] = regionArg.split(',').map((v) => Math.round(Number(v) * width / 1920));
const seek = [...(from ? ['-ss', String(from)] : []), ...(to ? ['-to', String(to)] : [])];

if (!named && cellsArg) {
  // each cell's mean colour 8 times a second; the highlighted cell (highlightOf) is the group, the last group "no cell" is named "-"
  const [gx, gy, gw, gh, cols, rows] = cellsArg.split(',').map(Number);
  const k = width / 1920, [X, Y, GW, GH] = [gx, gy, gw, gh].map((v) => Math.round(v * k));
  const CW = 8, CH = 6, n = cols * rows, rowBytes = cols * CW * 3;
  const raw = ffmpeg([...seek, '-i', video, '-vf', `fps=${FPS},crop=${GW}:${GH}:${X}:${Y},scale=${cols * CW}:${rows * CH},format=rgb24`, '-f', 'rawvideo', '-']);
  const per = rowBytes * rows * CH, count = raw.length / per;
  const means = []; // frame -> cell -> [r, g, b]
  for (let f = 0; f < count; f++) {
    const cells = Array.from({ length: n }, () => [0, 0, 0]);
    for (let py = 0; py < rows * CH; py++)
      for (let px = 0; px < cols * CW; px++) {
        const o = f * per + py * rowBytes + px * 3, c = Math.floor(py / CH) * cols + Math.floor(px / CW);
        for (let ch = 0; ch < 3; ch++) cells[c][ch] += raw[o + ch] / (CW * CH);
      }
    means.push(cells);
  }
  const median = (v) => [...v].sort((a, b) => a - b)[v.length >> 1];
  const usual = Array.from({ length: n }, (_, c) => [0, 1, 2].map((ch) => median(means.map((m) => m[c][ch]))));
  const frames = means.map((cells) => { const h = highlightOf(cells.map((rgb, c) => Math.hypot(...rgb.map((v, ch) => v - usual[c][ch])))); return h < 0 ? n : h; });
  const groups = Array.from({ length: n + 1 }, () => ({ count: 0 }));
  for (let f = 0, run = 0; f < count; f++) {
    const group = groups[frames[f]];
    group.count++;
    group.first ??= f;
    run = f > 0 && frames[f] === frames[f - 1] ? run + 1 : 1;
    if (run > (group.run ?? 0)) { group.run = run; group.middle = f - Math.floor(run / 2); }
  }
  mkdirSync(groupsDir, { recursive: true });
  for (let c = 0; c < n; c++) {
    if (!groups[c].count) continue;
    const cw = GW / cols, chh = GH / rows, pad = Math.round(10 * k);
    ffmpeg(['-ss', String(from + groups[c].middle / FPS), '-i', video, '-frames:v', '1', '-vf',
      `crop=${Math.round(cw + 2 * pad)}:${Math.round(chh + 2 * pad)}:${Math.max(0, Math.round(X + (c % cols) * cw - pad))}:${Math.max(0, Math.round(Y + Math.floor(c / cols) * chh - pad))}`,
      join(groupsDir, `group_${c}.png`)]);
  }
  writeFileSync(join(groupsDir, 'frames.json'), JSON.stringify({ from, fps: FPS, frames }));
  const names = Object.fromEntries(groups.map((g, c) => [c, c === n ? '-' : g.count ? '?' : '-']));
  writeFileSync(join(groupsDir, 'names.json'), `${JSON.stringify(names, null, 1)}\n`);
  console.log(groups.map((g, c) => `${c === n ? 'no cell' : `cell ${c}`}: ${g.count} pictures`).join('\n'));
  console.log(`name the highlighted cells in ${join(groupsDir, 'names.json')} (cut-outs group_N.png there), then run again with --names`);
} else if (!named) {
  const raw = ffmpeg([...seek, '-i', video, '-vf', `fps=${FPS},crop=${w}:${h}:${x}:${y},scale=${W}:${H},format=gray`, '-f', 'rawvideo', '-']);
  const count = raw.length / (W * H);
  const groups = []; // { picture, first }
  const frames = [];
  for (let f = 0; f < count; f++) {
    const p = raw.subarray(f * W * H, (f + 1) * W * H).map((v) => (dark ? (v < DARK ? 1 : 0) : v > WHITE ? 1 : 0));
    let g = groups.findIndex((group) => {
      let diff = 0, white = 0;
      for (let i = 0; i < p.length; i++) { diff += p[i] ^ group.picture[i]; white += p[i] | group.picture[i]; }
      return white === 0 || diff / white < SAME;
    });
    if (g < 0) { g = groups.length; groups.push({ picture: p, first: f, count: 0 }); }
    groups[g].count++;
    frames.push(g);
  }
  // the cut-out from the middle of a group's longest run: its first picture may be part of a cross-fade
  for (let f = 0, run = 0; f < count; f++) {
    run = f > 0 && frames[f] === frames[f - 1] ? run + 1 : 1;
    const group = groups[frames[f]];
    if (run > (group.run ?? 0)) { group.run = run; group.middle = f - Math.floor(run / 2); }
  }
  mkdirSync(groupsDir, { recursive: true });
  const pad = Math.round(40 * width / 1920);
  groups.forEach((group, g) => ffmpeg(['-ss', String(from + group.middle / FPS), '-i', video, '-frames:v', '1', '-vf',
    `crop=${w + 2 * pad}:${h + 2 * pad}:${Math.max(0, x - pad)}:${Math.max(0, y - pad)}`, join(groupsDir, `group_${g}.png`)]));
  writeFileSync(join(groupsDir, 'frames.json'), JSON.stringify({ from, fps: FPS, frames }));
  writeFileSync(join(groupsDir, 'names.json'), `${JSON.stringify(Object.fromEntries(groups.map((_, g) => [g, '?'])), null, 1)}\n`);
  console.log(groups.map((group, g) => `group ${g}: ${group.count} pictures, first at ${(from + group.first / FPS).toFixed(2)} s`).join('\n'));
  console.log(`name the groups in ${join(groupsDir, 'names.json')} (cut-outs group_N.png there), then run again with --names`);
} else {
  const { from: start, fps, frames } = JSON.parse(readFileSync(join(groupsDir, 'frames.json'), 'utf8'));
  const names = JSON.parse(readFileSync(join(groupsDir, 'names.json'), 'utf8'));
  const unnamed = Object.entries(names).filter(([, n]) => n === '?').map(([g]) => g);
  if (unnamed.length) throw new Error(`groups without a name in names.json: ${unnamed.join(', ')}`);
  const { chords, until } = changesFrom(frames.map((g) => names[g]), fps);
  for (const c of chords) c.t = +(start + c.t).toFixed(3);
  // the bar from the usual length of a chord (4/4), halved while longer than 4 s (chords of two bars)
  const lengths = chords.slice(1).map((c, i) => c.t - chords[i].t).filter((d) => d >= 1).sort((a, b) => a - b);
  let bar = lengths[Math.floor(lengths.length / 2)] ?? 0;
  while (bar > 4) bar /= 2;
  const [keyRoot, keyMode] = (keyArg ?? '').split(' ');
  const label = {
    title: title ?? basename(video).replace(/\.[^.]+$/, ''),
    ...(source ? { source } : {}),
    ...(keyArg ? { key: { root: keyRoot, mode: keyMode } } : {}),
    ...(scale ? { scale } : {}),
    bpm: bpmArg ? Number(bpmArg) : bar ? Math.round(240 / bar) : null,
    ...(bpmArg ? {} : { bpmFrom: 'the usual length of a chord in the display, read as a bar of 4/4; the video names no tempo' }),
    meter: [4, 4],
    chordsFrom: 'chord display of the video, read 8 times a second by the picture of the chord name (native/tools/video-labels.mjs); times are when the display changes',
    chordsUntil: +(start + until).toFixed(3),
    chords,
  };
  if (existsSync(out)) { const old = JSON.parse(readFileSync(out, 'utf8')); if (old.heldOut) label.heldOut = true; }
  writeFileSync(out, `${JSON.stringify(label, null, 1)}\n`);
  console.log(`${chords.length} chords, ${label.chordsUntil} s, bpm ${label.bpm} -> ${out}`);
}
