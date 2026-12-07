// Listening pairs for the richness setting (setRichness, the progression's building blocks): per style one song (no song form, 32 bars, so that
// the progression loops and is heard whole) at richness 0 "einfach", 50 "mitte" and 100 "reich", and with --before also as the app made it
// before the blocks, "vorher". The variant is chosen per style (chooseVariant): the first from START_VARIANT up whose three bars differ; a style
// with none shows its usual form. A pair whose two takes sound the same is not written (LIESMICH.txt says which); a folder of an earlier run is cleared of pairs.
// Each take goes through btg_session and btg_render of its build, the layers as the app plays them.
//   node native/tools/richness-ab.mjs <folder with btg_session.exe and btg_render.exe> <out folder> [--before <folder with the old programs>]
//   node native/tools/richness-ab.mjs --self-test
// The page of native/tools/ab-page.mjs compares two files, so the takes come as pairs <style>_<A>-<B>-vorher.wav (A, left) and
// <style>_<A>-<B>-nachher.wav (B, right): einfach-mitte, mitte-reich and, with --before, vorher-mitte. A take that belongs to
// several pairs is rendered once and hard-linked (copied where that fails). LIESMICH.txt names per take the progression's code and its chords.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { copyFileSync, linkSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { writeAbPage } from './ab-page.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const PACKS = join(repo, 'native/assets/samples');
const music = JSON.parse(readFileSync(join(repo, 'native/core/data/music.json'), 'utf8'));
// the key of the style's group in the realism study (C:/dev/samples-raw/study-generator/realism/make.mjs STYLES), A minor for the others
const KEYS = { funk: { root: 'E', scale: 'minor' }, blues: { root: 'A', scale: 'majorBlues' }, rock: { root: 'E', scale: 'minor' },
  dreamy: { root: 'A', scale: 'minor' }, hardrock: { root: 'E', scale: 'minor' } };
const keyOf = (style) => KEYS[style] ?? { root: 'A', scale: 'minor' };
const TAKES = { vorher: undefined, einfach: 0, mitte: 50, reich: 100 };
const PAIRS = [['einfach', 'mitte'], ['mitte', 'reich'], ['vorher', 'mitte']];
const START_VARIANT = 17, LAST_VARIANT = 80; // the search for a variant whose takes differ
const A = (action, fields = {}) => JSON.stringify({ action, ...fields });

// The variant to take, from [{ variant, bars: [text at richness 0, 50, 100], count: bars at richness 50, old: bars of the old programs' song or
// undefined }] in the order of the search: the first whose three differ pairwise. A style with none (a blues: the blocks do not act on its twelve-bar
// forms) shows its usual form instead: among the variants whose old song and song at 50 have the same bar count (without old programs: the bar count
// most common at 50), the first with the most different takes; the start variant if there is nothing to search.
export function chooseVariant(found) {
  const distinct = (f) => new Set(f.bars).size;
  const all = found.find((f) => distinct(f) === 3);
  if (all) return all.variant;
  const counts = new Map();
  for (const f of found) counts.set(f.count, (counts.get(f.count) ?? 0) + 1);
  const usual = [...counts].reduce((best, c) => (c[1] > (best?.[1] ?? 0) ? c : best), undefined)?.[0];
  const same = found.filter((f) => (f.old === undefined ? f.count === usual : f.old === f.count));
  const pool = same.length ? same : found;
  return pool.reduce((best, f) => (distinct(f) > (best ? distinct(best) : 0) ? f : best), undefined)?.variant ?? START_VARIANT;
}

// "7.3.1.2" from the progression's code in the state; the programs from before the blocks have none
export const codeText = (progression) => (progression?.code ? progression.code.join('.') : 'vorher');

// A bar's chords as root and the kind's symbol, the bar count in beats where it is not the meter's; a bar with two chords in [ ]
export function barsText(bars, meterTop, chords = music.chords) {
  const name = (c) => c.root + chords[c.quality].symbol;
  return bars.map((b) => {
    const text = b.change ? `[${name(b.chord)} ${name(b.change.chord)}]` : name(b.chord);
    return b.beats !== meterTop ? `${text}(${b.beats})` : text;
  }).join(' ');
}

const json =(v) => (typeof v === 'string' ? JSON.parse(v) : v);

// The actions of a song in a style and variant (the old programs do not know setRichness: without a value it is left out).
function stepsOf(style, variant, richness) {
  const key = keyOf(style);
  return [A('start', { variant }), A('setStyle', { style, from: 'start' }), A('setRoot', { root: key.root, from: 'start' }), A('setScale', { scale: key.scale, from: 'start' }),
    A('setFormTemplate', { template: 'off' }), A('setFormTarget', { bars: 32 }), ...(richness === undefined ? [] : [A('setRichness', { value: richness })])];
}

function runSession(bin, work, steps) {
  const file = join(work, 'steps.json'), out = join(work, 'out.json');
  writeFileSync(file, JSON.stringify(steps));
  const ran = spawnSync(join(bin, 'btg_session.exe'), [file, out, '--no-events'], { encoding: 'utf8', maxBuffer: 2 ** 29 });
  if (ran.status !== 0) throw new Error(`btg_session failed: ${ran.stdout}${ran.stderr}`);
  return JSON.parse(readFileSync(out, 'utf8'));
}

// The variant of a style whose takes differ: one session runs all candidates (a setRichness after a setRichness redraws the same roll, as a new start does),
// one more session of the old programs gives the bar counts of their songs.
function variantOf(bin, before, work, style) {
  const richnesses = [0, 50, 100], found = [], variants = Array.from({ length: LAST_VARIANT - START_VARIANT + 1 }, (_, i) => START_VARIANT + i);
  const records = runSession(bin, work, variants.flatMap((variant) => [...stepsOf(style, variant), ...richnesses.map((value) => A('setRichness', { value }))]));
  const old = before && runSession(before, work, variants.flatMap((variant) => stepsOf(style, variant)));
  const per = 6 + richnesses.length;
  for (const [i, variant] of variants.entries()) {
    const bars = richnesses.map((_, k) => json(records[i * per + 6 + k].state).track.bars);
    found.push({ variant, bars: bars.map((b) => JSON.stringify(b)), count: bars[1].length, old: old ? json(old[i * 6 + 5].state).track.bars.length : undefined });
  }
  return chooseVariant(found);
}

// The song of a take after the actions, from btg_session in `bin`: the track as the app plays it, the state's progression and bars.
function songOf(bin, work, style, variant, richness) {
  const last = runSession(bin, work, stepsOf(style, variant, richness)).filter((r) => r.track).at(-1);
  const state = json(last.state), track = json(last.track);
  track.layers = state.track.layers; // track() has every layer on, the user's switches are the state's
  return { track, bars: state.track.bars, code: codeText(state.progressions?.[0]) };
}

function render(bin, track, wav) {
  const file = wav.replace(/\.wav$/, '.track.json');
  writeFileSync(file, JSON.stringify(track));
  const ran = spawnSync(join(bin, 'btg_render.exe'), [file, PACKS, wav, '--layers'], { encoding: 'utf8' });
  if (ran.status !== 0) throw new Error(`btg_render failed: ${ran.stdout}${ran.stderr}`);
}

function selfTest() {
  const bar = (root, quality, beats = 4, change) => ({ chord: { root, quality }, beats, ...(change ? { change } : {}) });
  assert.equal(codeText({ code: [7, 3, 1, 2] }), '7.3.1.2');
  assert.equal(codeText(undefined), 'vorher');
  assert.equal(barsText([bar('A', 'min7'), bar('F', 'maj'), bar('G', 'dom7', 4, { at: 2, chord: { root: 'E', quality: 'min' } }), bar('A', 'min', 3)], 4), 'Am7 F [G7 Em] Am(3)');
  const f = (variant, count, old, ...bars) => ({ variant, bars, count, old });
  assert.equal(chooseVariant([f(17, 4, 4, 'a', 'a', 'a'), f(18, 4, 4, 'a', 'b', 'b'), f(19, 4, 4, 'a', 'b', 'c'), f(20, 4, 4, 'a', 'b', 'c')]), 19);
  // no variant with three different takes: the old song and the song at 50 have the same bar count (the twelve-bar blues), then the most different takes
  assert.equal(chooseVariant([f(17, 4, 12, 'a', 'a', 'b'), f(18, 12, 12, 'a', 'a', 'a'), f(19, 12, 12, 'a', 'a', 'b'), f(20, 12, 12, 'a', 'b', 'b'), f(21, 12, 4, 'a', 'b', 'b')]), 19);
  assert.equal(chooseVariant([f(17, 4, 12, 'a', 'a', 'a'), f(18, 4, 12, 'a', 'a', 'a')]), 17); // none has the same count: all are searched
  // without old programs: the bar count most common at 50
  assert.equal(chooseVariant([f(17, 4, undefined, 'a', 'b', 'b'), f(18, 12, undefined, 'a', 'a', 'a'), f(19, 12, undefined, 'a', 'a', 'b'), f(20, 12, undefined, 'a', 'a', 'a')]), 19);
  assert.equal(chooseVariant([]), START_VARIANT);
  assert.deepEqual(keyOf('blues'), { root: 'A', scale: 'majorBlues' });
  assert.deepEqual(keyOf('reggae'), { root: 'A', scale: 'minor' });
  console.log('richness-ab self-test ok');
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  if (args.includes('--self-test')) { selfTest(); process.exit(0); }
  const at = args.indexOf('--before'), before = at < 0 ? undefined : args[at + 1];
  const [bin, outDir] = args.filter((a, i) => !a.startsWith('--') && args[i - 1] !== '--before');
  if (!bin || !outDir || (at >= 0 && !before)) { console.error('usage: node native/tools/richness-ab.mjs <folder with the programs> <out folder> [--before <folder with the old programs>]'); process.exit(2); }
  mkdirSync(outDir, { recursive: true });
  // the pair files of an earlier run (their names are this tool's; a run without --before must not keep its vorher-mitte)
  for (const f of readdirSync(outDir)) if (/^\w+_(einfach|mitte|reich|vorher)-(einfach|mitte|reich|vorher)-(vorher|nachher)\.wav$/.test(f)) rmSync(join(outDir, f));
  const work = mkdtempSync(join(tmpdir(), 'richness-ab-'));
  const takes = Object.keys(TAKES).filter((t) => t !== 'vorher' || before);
  const lines = [];
  try {
    for (const style of music.styles.map((s) => s.id)) {
      const key = keyOf(style), songs = {}, sounds = {}, variant = variantOf(bin, before, work, style);
      for (const take of takes) {
        const song = songs[take] = songOf(take === 'vorher' ? before : bin, work, style, variant, TAKES[take]);
        const wav = join(work, `${style}-${take}.wav`);
        render(take === 'vorher' ? before : bin, song.track, wav);
        sounds[take] = createHash('md5').update(readFileSync(wav)).digest('hex');
      }
      lines.push(`${style}: Variante ${variant}, ${key.root} ${key.scale}, ${songs.einfach.track.bpm} bpm`);
      for (const [i, take] of takes.entries()) {
        const same = takes.slice(0, i).filter((t) => sounds[t] === sounds[take]);
        lines.push(`  ${take.padEnd(7)} ${songs[take].code.padEnd(8)} ${barsText(songs[take].bars, Number(songs[take].track.meter[0]))}${same.length ? `  (klingt genau wie ${same.join(', ')})` : ''}`);
      }
      const left = [];
      for (const [a, b] of PAIRS.filter(([x, y]) => takes.includes(x) && takes.includes(y))) {
        if (sounds[a] === sounds[b]) { left.push(`${a}-${b}`); continue; } // two takes that sound the same are no pair to listen to
        for (const [side, take] of [['vorher', a], ['nachher', b]]) {
          const from = join(work, `${style}-${take}.wav`), to = join(outDir, `${style}_${a}-${b}-${side}.wav`);
          try { linkSync(from, to); } catch { copyFileSync(from, to); }
        }
      }
      if (new Set([sounds.einfach, sounds.mitte, sounds.reich]).size < 3)
        lines.push(`  Zu diesem Stil gibt es in den Varianten ${START_VARIANT} bis ${LAST_VARIANT} keine, deren drei Proben sich unterscheiden (die Bausteine wirken hier nicht auf die übliche Form; beim Blues nicht auf die Zwölftaktformen): es ist die übliche Form gezeigt.`);
      if (left.length) lines.push(`  Ausgelassen, weil beide Proben gleich klingen: ${left.join(', ')}${left.length === PAIRS.filter(([x, y]) => takes.includes(x) && takes.includes(y)).length ? ' (zu diesem Stil gibt es kein Paar)' : ''}`);
      console.log(lines.slice(lines.findIndex((l) => l.startsWith(`${style}:`))).join('\n'));
    }
  } finally { rmSync(work, { recursive: true, force: true }); }
  writeFileSync(join(outDir, 'LIESMICH.txt'), `Je Stil ein Song ohne Liedform (32 Takte: die Folge läuft in Schleife) bei Reichtum 0 (einfach), 50 (mitte) und 100 (reich); die Variante ist je Stil so gewählt, dass die drei Proben sich unterscheiden, wo der Stil eine solche Variante hat (wo nicht, steht es bei dem Stil); ein Paar aus zwei gleich klingenden Proben ist ausgelassen${before ? '; "vorher" ist dieselbe Variante, wie die App sie vor den Bausteinen machte (meist mit anderem Grundmuster)' : ''}.\nJedes Paar: A (auf der Seite "Vorher", links) ist die erste, B (auf der Seite "Nachher", rechts) die zweite Probe des Namens.\nZeile je Probe: Zahl der Folge, dann ihre Akkorde; [X Y] ist ein Takt mit zwei Akkorden, (n) ein Takt von n Schlägen.\n\n${lines.join('\n')}\n`);
  writeAbPage(outDir);
}
