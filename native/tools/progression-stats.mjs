// Counts how varied the generated chord progressions are: per style and per kind of scale (A minor, A major), n variants are played through
// btg_session and the bars of each song are summed up: shapes (how many different progressions, a progression being its chords as root and
// length in beats, without the chord kind), top (share of the most frequent one, percent), bars (how often each bar count occurs), split (share of
// bars with a second chord, percent) and outside (share of chords outside the key by the rule of colorChord in native/core/src/harmony.cpp, percent).
// A song can have up to three progressions: these five are counted on its first (A), as before there were several. Beside them: one, two, three
// (share of songs with that many progressions, percent) and silent (share of songs in which a progression is played by no part, percent). And where
// they start: home (share of songs whose A starts on the root of the key, percent) and apart (among the songs with several progressions, the share
// whose B starts on another chord than A, percent; "-" without such songs).
//   node native/tools/progression-stats.mjs <folder with btg_session.exe> [--n 500] [--richness <0..100>] [--out <file.json>]
//   node native/tools/progression-stats.mjs --self-test
// The numbers before and after a change of the generator are the measure of that change: keep the "before" folder of btg_session.exe.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const music = JSON.parse(readFileSync(join(repo, 'native/core/data/music.json'), 'utf8'));
const BATCH = 100; // variants per run of btg_session
const KEY_ROOT = 'A';
const SCALES = ['minor', 'major'];

const PC = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
export const pitchClass = (name) => (PC[name[0]] + [...name.slice(1)].reduce((d, c) => d + (c === '#' ? 1 : c === 'b' ? -1 : 0), 0) + 12) % 12;

// The chords that belong to a key, [{ pc, base }]: the seven degrees on their base quality, in minor also the major chord on the fifth degree.
export function allowedChords(root, scale, modes = music.modes) {
  const m = modes[scale];
  const list = m.steps.map((s, i) => ({ pc: (pitchClass(root) + s) % 12, base: m.qualities[i] }));
  if (scale === 'minor') list.push({ pc: list[4].pc, base: 'maj' });
  return list;
}

// The chords of a bar in playing order, each with its length in beats.
function barChords(bar) {
  if (!bar.change) return [{ ...bar.chord, beats: bar.beats }];
  return [{ ...bar.chord, beats: bar.change.at }, { ...bar.change.chord, beats: bar.beats - bar.change.at }];
}

// The shape of a progression: root and beats of each chord, no chord kind.
export const shapeOf = (bars) => bars.flatMap(barChords).map((c) => `${pitchClass(c.root)}/${c.beats}`).join(' ');

const outsideKey = (chord, allowed, chordsTable) => !allowed.some((a) => a.pc === pitchClass(chord.root) && chordsTable[chord.quality].on.includes(a.base));

// shortcut: a quality missing from chordsTable throws; the generator only writes known ones.
export function summarize(listOfBars, allowed, chordsTable) {
  const shapes = new Map(), bars = {};
  let barCount = 0, split = 0, chordCount = 0, outside = 0;
  for (const song of listOfBars) {
    const s = shapeOf(song);
    shapes.set(s, (shapes.get(s) ?? 0) + 1);
    bars[song.length] = (bars[song.length] ?? 0) + 1;
    for (const bar of song) {
      barCount++;
      split += bar.change ? 1 : 0;
      for (const c of barChords(bar)) { chordCount++; outside += outsideKey(c, allowed, chordsTable) ? 1 : 0; }
    }
  }
  const pct = (a, b, digits = 1) => (b ? Number((100 * a / b).toFixed(digits)) : 0);
  return { shapes: shapes.size, top: pct(Math.max(0, ...shapes.values()), listOfBars.length, 0), bars, split: pct(split, barCount), outside: pct(outside, chordCount) };
}

// What a track says of its progressions: the bars of the first (A), how many there are, and whether one of them is played by no part
// (a part without the field, a part whose index has no progression, and a song without a form play A).
export function songOf(track) {
  const spans = track.progressions ?? [{ start: 0, length: track.bars.length }];
  const played = new Set((track.form?.sections ?? [{}]).map((s) => ((s.progression ?? 0) < spans.length ? s.progression ?? 0 : 0)));
  const starts = spans.map((span) => pitchClass(track.bars[span.start].chord.root)); // a split bar starts with its first chord
  return { bars: track.bars.slice(spans[0].start, spans[0].start + spans[0].length), count: spans.length, silent: spans.some((_, i) => !played.has(i)), starts };
}

// The share of songs with one, two and three progressions, of songs with a progression that no part plays, of songs whose A starts on the root of
// the key (home) and, among the songs with several progressions, of those whose B starts on another chord than A (apart, null without such songs), percent.
export function countsOf(songs, keyRoot) {
  const pct = (n, of = songs.length) => (of ? Number((100 * n / of).toFixed(1)) : 0);
  const [one, two, three] = [1, 2, 3].map((c) => pct(songs.filter((s) => s.count === c).length));
  const several = songs.filter((s) => s.starts.length > 1);
  return {
    one, two, three, silent: pct(songs.filter((s) => s.silent).length),
    home: pct(songs.filter((s) => s.starts[0] === pitchClass(keyRoot)).length),
    apart: several.length ? pct(several.filter((s) => s.starts[1] !== s.starts[0]).length, several.length) : null,
  };
}

const A = (action, fields = {}) => JSON.stringify({ action, ...fields });

// The songs (songOf) of variants first..last of a style and scale, from one run of btg_session.
function songsOfBatch(bin, work, style, scale, first, last, richness) {
  const steps = [], at = [];
  for (let n = first; n <= last; n++) {
    steps.push(A('start', { variant: n }), A('setStyle', { style, from: 'start' }), A('setRoot', { root: KEY_ROOT, from: 'start' }), A('setScale', { scale, from: 'start' }));
    if (richness !== undefined) steps.push(A('setRichness', { value: richness })); // invalid before phase 1: it changes nothing
    at.push(steps.length - 1);
  }
  const stepsFile = join(work, 'steps.json'), outFile = join(work, 'out.json');
  writeFileSync(stepsFile, JSON.stringify(steps));
  const ran = spawnSync(join(bin, 'btg_session.exe'), [stepsFile, outFile, '--no-events'], { encoding: 'utf8', maxBuffer: 2 ** 28 });
  if (ran.status !== 0) throw new Error(`btg_session failed: ${ran.stdout}${ran.stderr}`);
  const records = JSON.parse(readFileSync(outFile, 'utf8'));
  return at.map((k) => songOf(JSON.parse(records[k].state).track));
}

export function collect(bin, n, richness) {
  const work = mkdtempSync(join(tmpdir(), 'progression-stats-'));
  try {
    const result = {};
    for (const style of music.styles.map((s) => s.id)) {
      for (const scale of SCALES) {
        const songs = [];
        for (let first = 1; first <= n; first += BATCH) songs.push(...songsOfBatch(bin, work, style, scale, first, Math.min(n, first + BATCH - 1), richness));
        (result[style] ??= {})[scale] = { ...summarize(songs.map((s) => s.bars), allowedChords(KEY_ROOT, scale), music.chords), ...countsOf(songs, KEY_ROOT) };
      }
    }
    return result;
  } finally { rmSync(work, { recursive: true, force: true }); }
}

function selfTest() {
  const bar = (root, quality, beats = 4, change) => ({ chord: { root, quality }, beats, ...(change ? { change } : {}) });
  const am = [bar('A', 'min'), bar('F', 'maj'), bar('G', 'maj'), bar('A', 'min')];
  const am7 = [bar('A', 'min7'), bar('F', 'maj7'), bar('G', 'dom7'), bar('A', 'min7')];
  assert.equal(shapeOf(am), shapeOf(am7));
  assert.notEqual(shapeOf(am), shapeOf([bar('A', 'min'), bar('G', 'maj'), bar('F', 'maj'), bar('A', 'min')]));
  assert.notEqual(shapeOf([bar('A', 'min', 4, { at: 2, chord: { root: 'G', quality: 'maj' } })]), shapeOf([bar('A', 'min', 4)]));
  assert.equal(shapeOf([bar('Bb', 'maj')]), shapeOf([bar('A#', 'maj')]));
  const cMajor = allowedChords('C', 'major'), aMinor = allowedChords('A', 'minor');
  const other = [bar('A', 'min'), bar('G', 'maj'), bar('F', 'maj'), bar('A', 'min')];
  const s = summarize([am, am7, other], aMinor, music.chords);
  assert.deepEqual([s.shapes, s.top, s.bars, s.split, s.outside], [2, 67, { 4: 3 }, 0, 0]);
  const withSplit = [bar('A', 'min'), bar('F', 'maj'), bar('G', 'maj', 4, { at: 2, chord: { root: 'A', quality: 'min' } }), bar('A', 'min')];
  assert.equal(summarize([withSplit], aMinor, music.chords).split, 25);
  const out = (root, quality, allowed) => summarize([[bar(root, quality)]], allowed, music.chords).outside;
  assert.equal(out('E', 'dom7', cMajor), 100);
  assert.equal(out('F', 'min', cMajor), 100);
  assert.equal(out('G', 'dom7', cMajor), 0);
  assert.equal(out('E', 'maj', aMinor), 0);
  assert.equal(out('A', 'sus2', aMinor), 0);
  assert.equal(out('C#', 'maj', aMinor), 100);
  // the second chord of a bar counts as a chord of its own
  assert.equal(summarize([[bar('C', 'maj', 4, { at: 2, chord: { root: 'E', quality: 'dom7' } })]], cMajor, music.chords).outside, 50);
  assert.equal(summarize([[bar('C#', 'maj', 4, { at: 2, chord: { root: 'E', quality: 'dom7' } })]], cMajor, music.chords).outside, 100);
  // a song's progressions: one without the list; two of which the chorus plays the second; a second that no part plays; an index without a progression plays A
  const two = { bars: [...am, ...am.slice(1), bar('A', 'min')],progressions: [{ start: 0, length: 4 }, { start: 4, length: 4 }] };
  const part = (type, progression) => ({ type, bars: 8, ...(progression === undefined ? {} : { progression }) });
  assert.deepEqual(songOf({ bars: am }), { bars: am, count: 1, silent: false, starts: [9] });
  assert.deepEqual(songOf({ ...two, form: { sections: [part('verse'), part('chorus', 1)] } }), { bars: am, count: 2, silent: false, starts: [9, 5] });
  // a bar split in two starts with its first chord
  assert.deepEqual(songOf({ bars: [bar('F', 'maj', 4, { at: 2, chord: { root: 'A', quality: 'min' } })] }).starts, [5]);
  assert.equal(songOf({ ...two, form: { sections: [part('verse'), part('verse', 0)] } }).silent, true);
  assert.equal(songOf({ ...two, form: { sections: [part('verse'), part('bridge', 2)] } }).silent, true);
  assert.equal(songOf(two).silent, true); // no form: only A plays
  // four songs in A: one starts on F; two have two progressions, one of them starting elsewhere than A
  const counts = countsOf([{ count: 1, silent: false, starts: [9] }, { count: 2, silent: false, starts: [9, 5] }, { count: 2, silent: true, starts: [9, 9] }, { count: 1, silent: false, starts: [5] }], 'A');
  assert.deepEqual(counts, { one: 50, two: 50, three: 0, silent: 25, home: 75, apart: 50 });
  assert.equal(countsOf([{ count: 1, silent: false, starts: [9] }], 'A').apart, null); // no song with several progressions
  console.log('progression-stats self-test ok');
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  if (args.includes('--self-test')) { selfTest(); process.exit(0); }
  const value = (flag) => { const i = args.indexOf(flag); return i < 0 ? undefined : args[i + 1]; };
  const bin = args.find((a, i) => !a.startsWith('--') && !['--n', '--richness', '--out'].includes(args[i - 1]));
  if (!bin) { console.error('usage: node native/tools/progression-stats.mjs <folder with btg_session.exe> [--n 500] [--richness <0..100>] [--out <file.json>]'); process.exit(2); }
  const n = Number(value('--n') ?? 500), richness = value('--richness') === undefined ? undefined : Number(value('--richness'));
  const result = collect(resolve(bin), n, richness);
  console.log('style      scale  shapes  top%  split%  outside%  one%  two%  three%  silent%  home%  apart%  bars');
  for (const [style, scales] of Object.entries(result)) {
    for (const [scale, r] of Object.entries(scales)) console.log(`${style.padEnd(10)} ${scale.padEnd(6)} ${String(r.shapes).padStart(6)} ${String(r.top).padStart(5)} ${String(r.split).padStart(7)} ${String(r.outside).padStart(9)} ${String(r.one).padStart(5)} ${String(r.two).padStart(5)} ${String(r.three).padStart(7)} ${String(r.silent).padStart(8)} ${String(r.home).padStart(6)} ${String(r.apart ?? '-').padStart(7)}  ${JSON.stringify(r.bars)}`);
  }
  if (value('--out')) writeFileSync(value('--out'), JSON.stringify({ n, richness: richness ?? null, result }, null, 1));
}
