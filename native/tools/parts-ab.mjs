// Listening pairs for several progressions in a song: per style one song with a song form, once with one progression ("vorher": the count set
// to 1, every part plays A) and once as the dice gives it at the knob's middle ("nachher": two progressions, the chorus plays B); and two songs
// with three progressions (the knob at "reich", a form with a bridge) against the same song with one. The variant is chosen per song: the first
// from START_VARIANT up whose song has the wanted number of progressions and none that no part plays.
// Each take goes through btg_session and btg_render of the build, the layers as the app plays them.
//   node native/tools/parts-ab.mjs <folder with btg_session.exe and btg_render.exe> <out folder>
//   node native/tools/parts-ab.mjs <folder with the programs> <out folder> --before <folder with the programs from before>
//   node native/tools/parts-ab.mjs --self-test
// With --before the pairs show where the chorus starts (the patterns that do not start on the tonic): per style the first variant whose song
// of the old programs has two progressions that both sound. "vorher" is that song (B starts like A). "nachher" keeps its verse (the old codes
// entered into the new programs) and takes as chorus the first roll of B's own dice whose B starts on another chord than A; how often the dice
// does that by itself is what native/tools/progression-stats.mjs counts, not these pairs. Three more pairs (<style>-strophe) take the first
// variant whose verse itself starts elsewhere with the new programs, against the same variant of the old ones.
// Writes <name>-vorher.wav and <name>-nachher.wav, the page of native/tools/ab-page.mjs (with ab-open.cmd) and a LIESMICH.txt that names per
// take the code, the form with the letter of the progression each part plays, and the chords of each progression.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import de from '../app/ui/i18n/de.js';
import { writeAbPage } from './ab-page.mjs';
import { pitchClass, songOf } from './progression-stats.mjs';
import { barsText } from './richness-ab.mjs';
import { CASES } from './style-ab.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const PACKS = join(repo, 'native/assets/samples');
const START_VARIANT = 17, LAST_VARIANT = 200; // the search for a variant with the wanted progressions
const LETTERS = 'ABC';
// the songs: every style with two progressions as the knob's middle gives them, and two with three (the knob at "reich", a longer form for a bridge)
const SONGS = [...Object.keys(CASES).map((style) => ({ name: style, style, count: 2, bars: 32 })),
  ...['rock', 'dreamy'].map((style) => ({ name: `${style}-drei`, style, count: 3, richness: 100, bars: 64 }))];
const A = (action, fields = {}) => JSON.stringify({ action, ...fields });
const json = (v) => (typeof v === 'string' ? JSON.parse(v) : v);

// The actions of a song: the size of the form first, then the start page's way (variant, style, key) and the knob, so that the dice gives the
// number of progressions the form can play; `one` sets the count to 1 at the end.
function stepsOf({ style, richness, bars }, variant, one = false) {
  const key = CASES[style];
  return [A('start', { variant }), A('setFormTarget', { bars }), A('setStyle', { style, from: 'start' }), A('setRoot', { root: key.root, from: 'start' }),
    A('setScale', { scale: key.scale, from: 'start' }), ...(richness === undefined ? [] : [A('setRichness', { value: richness })]),
    ...(one ? [A('setProgressionCount', { count: 1 })] : [])];
}

function runSession(bin, work, steps, events = true) {
  const file = join(work, 'steps.json'), out = join(work, 'out.json');
  writeFileSync(file, JSON.stringify(steps));
  const ran = spawnSync(join(bin, 'btg_session.exe'), [file, out, ...(events ? [] : ['--no-events'])], { encoding: 'utf8', maxBuffer: 2 ** 29 });
  if (ran.status !== 0) throw new Error(`btg_session failed: ${ran.stdout}${ran.stderr}`);
  return JSON.parse(readFileSync(out, 'utf8'));
}

// The first variant whose song has the wanted progressions, all of them played: one session runs every candidate.
function variantOf(bin, work, song) {
  const variants = Array.from({ length: LAST_VARIANT - START_VARIANT + 1 }, (_, i) => START_VARIANT + i);
  const per = stepsOf(song, 0).length;
  const records = runSession(bin, work, variants.flatMap((variant) => stepsOf(song, variant)), false);
  return variants.find((_, i) => { const s = songOf(json(records[(i + 1) * per - 1].state).track); return s.count === song.count && !s.silent; });
}

// The track of a run as the app plays it, and the session's state at that step: the last step that gave a track (the run's last record is its
// storage, and an action that changes nothing gives none).
function lastOf(records) {
  const last = records.filter((r) => r.track).at(-1);
  const state = json(last.state), track = json(last.track);
  track.layers = state.track.layers; // track() has every layer on, the user's switches are the state's
  return { track, state };
}

// The take of a song's variant.
const takeOf = (bin, work, song, variant, one) => lastOf(runSession(bin, work, stepsOf(song, variant, one)));

// Does B start on another chord than A (two progressions that both sound)?
export function startsElsewhere(track) {
  const s = songOf(track);
  return s.count === 2 && !s.silent && s.starts[1] !== s.starts[0];
}

const APART_ROLLS = 40; // how many rolls of B's dice are tried for a B that starts elsewhere

// The old song's verse with a chorus of the new dice: the old codes entered (they hold everything), the four places of B let go, then B's own
// dice: the first roll from the variant up whose B starts elsewhere than A. Undefined when none does (a blues: its forms start on the I).
function apartTake(bin, work, song, variant, old) {
  const entered = [...stepsOf(song, variant), A('enterProgressionCode', { text: codeText(old.state.progressions) })];
  // the new programs must build the old song from its codes, or the pair would compare two verses
  assert.deepEqual(lastOf(runSession(bin, work, entered)).state.track.bars, old.state.track.bars, `${song.name}: the old codes give other bars in the new programs`);
  const free = ['pattern', 'layout', 'ending', 'spice'].map((field) => A('toggleHold', { field, progression: 1 }));
  for (let roll = variant; roll < variant + APART_ROLLS; roll++) {
    const take = lastOf(runSession(bin, work, [...entered, ...free, A('rollProgression', { roll, progression: 1 })]));
    if (startsElsewhere(take.track)) return { ...take, roll };
  }
  return undefined;
}

// The first variant whose song has two progressions that both sound and a verse that does not start on the key's root.
function awayVariant(bin, work, song) {
  const variants = Array.from({ length: LAST_VARIANT - START_VARIANT + 1 }, (_, i) => START_VARIANT + i);
  const per = stepsOf(song, 0).length, home = pitchClass(CASES[song.style].root);
  const records = runSession(bin, work, variants.flatMap((variant) => stepsOf(song, variant)), false);
  return variants.find((_, i) => { const s = songOf(json(records[(i + 1) * per - 1].state).track); return s.count === 2 && !s.silent && s.starts[0] !== home; });
}

// "7.3.1.2-4.0.2.0": the code of the song, a progression without a code as "*"
export const codeText = (progressions) => progressions.map((p) => (p.code ? p.code.join('.') : '*')).join('-');

// "Strophe A 8 · Refrain B 8": every part with the letter of the progression it plays and its bars
export function formText(track) {
  const count = track.progressions?.length ?? 1;
  return (track.form?.sections ?? []).map((s) => `${de[`form.part.${s.type}`] ?? s.type} ${LETTERS[(s.progression ?? 0) < count ? s.progression ?? 0 : 0]} ${s.bars}`).join(' · ');
}

// ["A: Am F C G", "B: ..."]: the chords of every progression
export function chordsText(track) {
  const spans = track.progressions ?? [{ start: 0, length: track.bars.length }];
  return spans.map((p, i) => `${LETTERS[i]}: ${barsText(track.bars.slice(p.start, p.start + p.length), Number(track.meter[0]))}`);
}

function render(bin, track, wav) {
  const file = wav.replace(/\.wav$/, '.track.json');
  writeFileSync(file, JSON.stringify(track));
  const ran = spawnSync(join(bin, 'btg_render.exe'), [file, PACKS, wav, '--layers'], { encoding: 'utf8' });
  if (ran.status !== 0) throw new Error(`btg_render failed: ${ran.stdout}${ran.stderr}`);
}

function selfTest() {
  const bar = (root, quality) => ({ chord: { root, quality }, beats: 4 });
  const track = { meter: ['4', '4'], bars: [bar('A', 'min'), bar('F', 'maj'), bar('D', 'min'), bar('E', 'maj')], progressions: [{ start: 0, length: 2 }, { start: 2, length: 2 }],
    form: { sections: [{ type: 'verse', bars: 8 }, { type: 'chorus', bars: 8, progression: 1 }, { type: 'bridge', bars: 4, progression: 2 }] } };
  assert.equal(codeText([{ code: [7, 3, 1, 2] }, { code: null }]), '7.3.1.2-*');
  assert.equal(formText(track), 'Strophe A 8 · Refrain B 8 · Bridge A 4'); // an index without a progression plays A
  assert.deepEqual(chordsText(track), ['A: Am F', 'B: Dm E']);
  assert.deepEqual(chordsText({ meter: ['4', '4'], bars: track.bars }), ['A: Am F Dm E']);
  assert.equal(formText({ bars: track.bars }), '');
  // B starts elsewhere: two progressions that both sound, on different roots
  const two = { ...track, form: { sections: [{ type: 'verse', bars: 8 }, { type: 'chorus', bars: 8, progression: 1 }] } };
  assert.equal(startsElsewhere(two), true); // A on A, B on D
  assert.equal(startsElsewhere({ ...two, bars: [bar('A', 'min'), bar('F', 'maj'), bar('A', 'min7'), bar('E', 'maj')] }), false); // both on A
  assert.equal(startsElsewhere({ ...two, form: { sections: [{ type: 'verse', bars: 8 }] } }), false); // B is played by no part
  assert.equal(startsElsewhere({ meter: ['4', '4'], bars: track.bars }), false); // one progression
  console.log('parts-ab self-test ok');
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  if (args.includes('--self-test')) { selfTest(); process.exit(0); }
  const at = args.indexOf('--before'), before = at < 0 ? undefined : args[at + 1];
  const [bin, outDir] = args.filter((a, i) => !a.startsWith('--') && args[i - 1] !== '--before');
  if (!bin || !outDir || (at >= 0 && !before)) { console.error('usage: node native/tools/parts-ab.mjs <folder with the programs> <out folder> [--before <folder with the programs from before>]'); process.exit(2); }
  mkdirSync(outDir, { recursive: true });
  const work = mkdtempSync(join(tmpdir(), 'parts-ab-'));
  const lines = [];
  const say = (name, side, take, binOf) => {
    render(binOf, take.track, join(outDir, `${name}-${side}.wav`));
    lines.push(`  ${side.padEnd(8)} Zahl ${codeText(take.state.progressions)}`, `           Form: ${formText(take.track)}`, ...chordsText(take.track).map((c) => `           ${c}`));
  };
  if (before) {
    try {
      for (const style of Object.keys(CASES)) { // where the chorus starts: the old song, and its verse with a chorus of the new dice
        const song = { name: style, style, count: 2, bars: 32 }, key = CASES[style], variant = variantOf(before, work, song), from = lines.length;
        const old = variant === undefined ? undefined : takeOf(before, work, song, variant, false);
        const now = old && apartTake(bin, work, song, variant, old);
        if (!now) {
          lines.push(`${style}: ${old ? `Variante ${variant}: In ${APART_ROLLS} Würfen des Würfels von B beginnt kein Refrain woanders als die Strophe (beim Blues beginnen die Zwölftaktformen auf der I).` : `In den Varianten ${START_VARIANT} bis ${LAST_VARIANT} hat kein Song der alten Programme zwei klingende Folgen.`} Kein Paar.`);
        } else {
          lines.push(`${style}: Variante ${variant}, ${key.root} ${key.scale}, ${old.track.bpm} bpm; im Nachher ist B der Wurf ${now.roll} seines Würfels`);
          say(style, 'vorher', old, before);
          say(style, 'nachher', now, bin);
        }
        console.log(lines.slice(from).join('\n'));
      }
      for (const style of ['dreamy', 'rock', 'funk']) { // a verse that itself starts elsewhere, against the same variant of the old programs
        const song = { name: `${style}-strophe`, style, count: 2, bars: 32 }, key = CASES[style], variant = awayVariant(bin, work, song), from = lines.length;
        if (variant === undefined) {
          lines.push(`${song.name}: In den Varianten ${START_VARIANT} bis ${LAST_VARIANT} beginnt keine Strophe mit zwei klingenden Folgen woanders als zu Hause. Kein Paar.`);
        } else {
          lines.push(`${song.name}: Variante ${variant}, ${key.root} ${key.scale}; dieselbe Variante vorher und nachher (zwei verschiedene Songs)`);
          say(song.name, 'vorher', takeOf(before, work, song, variant, false), before);
          say(song.name, 'nachher', takeOf(bin, work, song, variant, false), bin);
        }
        console.log(lines.slice(from).join('\n'));
      }
    } finally { rmSync(work, { recursive: true, force: true }); }
    writeFileSync(join(outDir, 'LIESMICH.txt'), `Wo der Refrain beginnt. Je Stil ein Song mit Liedform, zweimal mit derselben Strophe (Folge A): "Vorher" mit dem Refrain (Folge B) von bisher, der auf demselben Akkord beginnt wie die Strophe; "Nachher" mit einem Refrain des neuen Würfels, der woanders beginnt. Gezeigt ist der erste Wurf, bei dem das so ist; wie oft der Würfel das von selbst tut, steht in der Zählung, nicht hier.\nDie drei Paare "…-strophe" zeigen etwas anderes: eine Variante, deren Strophe selbst nicht zu Hause beginnt ("Nachher"), neben derselben Variante von bisher ("Vorher"); das sind zwei verschiedene Songs.\nJe Probe: die Zahl, dann die Form (Liedteil, Buchstabe seiner Folge, Takte), dann die Akkorde jeder Folge; [X Y] ist ein Takt mit zwei Akkorden, (n) ein Takt von n Schlägen.\n\n${lines.join('\n')}\n`);
    writeAbPage(outDir);
    process.exit(0);
  }
  try {
    for (const song of SONGS) {
      const key = CASES[song.style], variant = variantOf(bin, work, song), from = lines.length;
      if (variant === undefined) {
        lines.push(`${song.name}: In den Varianten ${START_VARIANT} bis ${LAST_VARIANT} gibt es zu diesem Stil keinen Song mit ${song.count} Folgen, die alle klingen. Kein Paar.`);
      } else {
        const takes = { vorher: takeOf(bin, work, song, variant, true), nachher: takeOf(bin, work, song, variant, false) };
        assert.equal(songOf(takes.vorher.track).count, 1);
        assert.equal(songOf(takes.nachher.track).count, song.count);
        lines.push(`${song.name}: Variante ${variant}, ${key.root} ${key.scale}, ${takes.nachher.track.bpm} bpm`);
        for (const [side, take] of Object.entries(takes)) say(song.name, side, take, bin);
      }
      console.log(lines.slice(from).join('\n'));
    }
  } finally { rmSync(work, { recursive: true, force: true }); }
  writeFileSync(join(outDir, 'LIESMICH.txt'), `Je Stil derselbe Song (dieselbe Variante, mit Liedform) zweimal: "Vorher" mit einer Folge (jeder Liedteil spielt A), "Nachher" mit den Folgen, die der Würfel in der Stellung "mittel" liefert (der Refrain spielt B). Die zwei Paare "…-drei" haben im "Nachher" drei Folgen (Stellung "reich", eine Bridge spielt C).\nJe Probe: die Zahl, dann die Form (Liedteil, Buchstabe seiner Folge, Takte), dann die Akkorde jeder Folge; [X Y] ist ein Takt mit zwei Akkorden, (n) ein Takt von n Schlägen.\n\n${lines.join('\n')}\n`);
  writeAbPage(outDir);
}
