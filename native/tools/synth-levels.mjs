// How loud each factory preset of the Model D synth plays against the sampled voice it would replace (docs/superpowers/plans/
// 2026-12-20-synth-model-d.md, Task 7): bass against bass/sample/finger, lead against lead/sample/guitar. Per style a song (variant 17, 32 bars, as
// native/tools/style-ab.mjs makes it) with only that layer on (the lead with the job "melody"), rendered dry by btg_render with the real packs
// (native/assets/samples); the RMS over all styles, in dB against the reference voice's.
//   node native/tools/synth-levels.mjs [--write]
// --write: sets each preset's `trim` (dB, not on the front) in native/core/data/sound.json so that it meets its reference; its volume stays the user's.
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { tmpdir } from 'node:os';
import { trackFor } from './style-ab.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const BIN = join(repo, 'native/build/core/Release');
const SOUND = join(repo, 'native/core/data/sound.json');
const STYLES = ['funk', 'rock', 'dreamy', 'reggae', 'blues'];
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

// the sum of squares and the count of a 32-bit float WAV's samples (both channels)
function squares(wav) {
  let at = 12, sum = 0, n = 0;
  while (at + 8 <= wav.length) {
    const id = wav.toString('ascii', at, at + 4), size = wav.readUInt32LE(at + 4);
    if (id === 'data') { for (let i = at + 8; i + 4 <= at + 8 + size; i += 4) { const v = wav.readFloatLE(i); sum += v * v; n++; } break; }
    at += 8 + size + (size % 2);
  }
  return [sum, n];
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const write = process.argv.includes('--write');
  const sound = JSON.parse(readFileSync(SOUND, 'utf8'));
  const { values: specs, presets } = sound.synth;
  const work = join(tmpdir(), 'btg-synth-levels');
  mkdirSync(work, { recursive: true });
  const tracks = Object.fromEntries(STYLES.map((style) => [style, trackFor(BIN, work, style)]));
  const level = (layer, voice, tuning) => {
    let sum = 0, n = 0;
    const tuningFile = join(work, 'tuning.json');
    writeFileSync(tuningFile, JSON.stringify(tuning));
    for (const style of STYLES) {
      const track = structuredClone(tracks[style]);
      track.voices = { ...track.voices, [layer]: voice };
      track.layers = Object.fromEntries(Object.keys(track.layers).map((l) => [l, l === layer]));
      if (layer === 'lead') track.jobs = { ...track.jobs, lead: 'melody' };
      const file = join(work, 'track.json'), wav = join(work, 'out.wav');
      writeFileSync(file, JSON.stringify(track));
      const ran = spawnSync(join(BIN, 'btg_render.exe'), [file, join(repo, 'native/assets/samples'), wav, '48000', '--dry', '--layers', '--tuning', tuningFile], { encoding: 'utf8' });
      // a render quieter than -60 dB counts as failed there (status 1); here it is a level like any other (a preset before it is set)
      if (ran.status !== 0 && !/ frames, /.test(ran.stdout)) throw new Error(`btg_render ${layer} ${style}: ${ran.stdout}${ran.stderr}`);
      const [s, k] = squares(readFileSync(wav));
      sum += s; n += k;
    }
    return db(Math.sqrt(sum / n));
  };
  const reference = { bass: level('bass', { id: 'sample', variant: 'finger' }, {}), lead: level('lead', { id: 'sample', variant: 'guitar' }, {}) };
  console.log(`reference: bass (finger) ${reference.bass.toFixed(1)} dB, lead (guitar) ${reference.lead.toFixed(1)} dB`);
  for (const p of presets) {
    const got = level(p.kind, { id: 'modeld', variant: 'mono' }, { [`synth/${p.kind}`]: tuningValues(p.values, specs) });
    const off = got - reference[p.kind];
    console.log(`${p.id.padEnd(14)} ${p.kind.padEnd(5)} ${off >= 0 ? '+' : ''}${off.toFixed(2)} dB (trim ${p.values.trim} dB)`);
    if (write) p.values.trim = Math.round((p.values.trim - off) * 100) / 100;
  }
  if (write) { // only the presets' trims, in the file's own layout: each preset is one line
    let text = readFileSync(SOUND, 'utf8');
    for (const p of presets) text = text.replace(new RegExp(`(\\{"id":\\s*"${p.id}".*?"trim":\\s*)-?[0-9.]+`), `$1${p.values.trim}`);
    writeFileSync(SOUND, text);
    console.log('written');
  }
}
