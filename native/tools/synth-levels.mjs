// How loud each factory preset of the Model D synth plays against the sampled voice it would replace (docs/superpowers/plans/
// 2026-12-20-synth-model-d.md, Task 7): bass against bass/sample/finger, lead against lead/sample/guitar, pad against pad/sample/strings; chords
// against chords/synth/classic, which plays the same notes. Per style a song (variant 17, 32 bars, as
// native/tools/style-ab.mjs makes it) with only that layer on (the lead with the job "melody"), rendered dry by btg_render with the real packs
// (native/assets/samples); per style the loudness (K-weighted, ITU-R BS.1770: a bass whose energy lies below 30 Hz is quiet, whatever its RMS
// says) in LU against the reference voice's, and the mean of the styles.
//   node native/tools/synth-levels.mjs [--write] [--only bass|chords|pad|lead]
// --write: sets each measured preset's `trim` (dB, not on the front) in native/core/data/sound.json so that its mean meets its reference; its
// volume stays the user's. A trim cannot mend a preset whose styles lie far apart (its short notes are lost): that is its filter's to do.
import { spawn } from 'node:child_process';
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { availableParallelism, tmpdir } from 'node:os';
import { trackFor } from './style-ab.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const BIN = join(repo, 'native/build/core/Release');
const SOUND = join(repo, 'native/core/data/sound.json');
const STYLES = ['funk', 'rock', 'dreamy', 'reggae', 'blues'];
const REFERENCE = { bass: { id: 'sample', variant: 'finger' }, chords: { id: 'synth', variant: 'classic' }, pad: { id: 'sample', variant: 'strings' }, lead: { id: 'sample', variant: 'guitar' } };
// LU below the reference: in a song the classic synth plays through the style's amp, which takes that much (2026-12-26, four songs); the Model D plays without
const BELOW = { chords: 1.5 };
const db = (x) => 20 * Math.log10(Math.max(x, 1e-12));

// the synth's values as the player gets them (synth_values.cpp synthTuningValues): a choice as its index, a switch as 0/1
export function tuningValues(values, specs) {
  const out = {};
  for (const s of specs) {
    const v = values[s.key];
    if (s.choices) out[s.key] = Math.max(0, s.choices.indexOf(v ?? s.default));
    else if (s.switch) out[s.key] = (v ?? s.default) ? 1 : 0;
    else out[s.key] = Math.min(s.max, Math.max(s.min, typeof v === 'number' ? v : s.default));
  }
  return out;
}

// the K-weighted level of a 32-bit float WAV at 48 kHz (two channels, no gate), in dB; the filters are BS.1770-4's, tables 1 and 2
export function loudness(wav) {
  let at = 12;
  while (at + 8 <= wav.length && wav.toString('ascii', at, at + 4) !== 'data') { const size = wav.readUInt32LE(at + 4); at += 8 + size + (size % 2); }
  const end = Math.min(wav.length, at + 8 + wav.readUInt32LE(at + 4));
  let sum = 0;
  for (const channel of [0, 4]) {
    let x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0;
    for (let i = at + 8 + channel; i + 4 <= end; i += 8) {
      const x = wav.readFloatLE(i);
      const y = 1.53512485958697 * x - 2.69169618940638 * x1 + 1.19839281085285 * x2 + 1.69065929318241 * y1 - 0.73248077421585 * y2;
      const z = y - 2 * y1 + y2 + 1.99004745483398 * z1 - 0.99007225036621 * z2;
      x2 = x1; x1 = x; y2 = y1; y1 = y; z2 = z1; z1 = z;
      sum += z * z;
    }
  }
  return db(Math.sqrt(sum / ((end - at - 8) / 4)));
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const write = process.argv.includes('--write');
  const only = process.argv.includes('--only') ? process.argv[process.argv.indexOf('--only') + 1] : null;
  const sound = JSON.parse(readFileSync(SOUND, 'utf8'));
  const specs = sound.synth.values, presets = sound.synth.presets.filter((p) => !only || p.kind === only);
  const work = join(tmpdir(), 'btg-synth-levels');
  mkdirSync(work, { recursive: true });
  const tracks = Object.fromEntries(STYLES.map((style) => [style, trackFor(BIN, work, style)]));
  const one = (name, layer, voice, tuning, style) => new Promise((done, fail) => {
    const track = structuredClone(tracks[style]);
    track.voices = { ...track.voices, [layer]: voice };
    track.layers = Object.fromEntries(Object.keys(track.layers).map((l) => [l, l === layer]));
    if (layer === 'lead') track.jobs = { ...track.jobs, lead: 'melody' };
    const file = (ending) => join(work, `${name}-${style}.${ending}`);
    writeFileSync(file('track.json'), JSON.stringify(track));
    writeFileSync(file('tuning.json'), JSON.stringify(tuning));
    const ran = spawn(join(BIN, 'btg_render.exe'), [file('track.json'), join(repo, 'native/assets/samples'), file('wav'), '48000', '--dry', '--layers', '--tuning', file('tuning.json')]);
    let said = '';
    ran.stdout.on('data', (d) => { said += d; });
    ran.stderr.on('data', (d) => { said += d; });
    ran.on('error', fail);
    ran.on('close', (status) => {
      // a render quieter than -60 dB counts as failed there (status 1); here it is a level like any other (a preset before it is set)
      if (status !== 0 && !/ frames, /.test(said)) return fail(new Error(`btg_render ${name} ${style}: ${said}`));
      const level = loudness(readFileSync(file('wav')));
      rmSync(file('wav'));
      done(level);
    });
  });
  const jobs = [];
  for (const [layer, voice] of Object.entries(REFERENCE)) if (!only || layer === only)
    for (const style of STYLES) jobs.push([layer, layer, voice, {}, style]);
  for (const p of presets) for (const style of STYLES) jobs.push([p.id, p.kind, { id: 'modeld', variant: p.kind === 'bass' || p.kind === 'lead' ? 'mono' : 'poly' }, { [`synth/${p.kind}`]: tuningValues(p.values, specs) }, style]);
  const levels = {};
  await Promise.all(Array.from({ length: Math.max(2, availableParallelism() >> 1) }, async () => {
    for (let job; (job = jobs.shift());) (levels[job[0]] ??= {})[job[4]] = await one(...job);
  }));
  console.log(`LU against the reference voice: ${STYLES.join(', ')}`);
  for (const p of presets) {
    const offs = STYLES.map((style) => levels[p.id][style] - levels[p.kind][style] + (BELOW[p.kind] ?? 0)), off = offs.reduce((a, b) => a + b) / offs.length;
    const say = (x) => `${x >= 0 ? '+' : ''}${x.toFixed(1)}`.padStart(6);
    console.log(`${p.id.padEnd(14)} ${p.kind.padEnd(5)} mean ${say(off)}  | ${offs.map(say).join(' ')} (trim ${p.values.trim} dB)`);
    if (write) p.values.trim = Math.round((p.values.trim - off) * 100) / 100;
  }
  if (write) { // only the presets' trims, in the file's own layout: each preset is one line
    let text = readFileSync(SOUND, 'utf8');
    for (const p of presets) text = text.replace(new RegExp(`(\\{"id":\\s*"${p.id}".*?"trim":\\s*)-?[0-9.]+`), `$1${p.values.trim}`);
    writeFileSync(SOUND, text);
    console.log('written');
  }
}
