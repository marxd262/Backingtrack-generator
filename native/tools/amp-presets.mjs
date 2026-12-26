// Writes sound.json's `amps` (native/core/src/amp_model.h) from the fitted presets: per preset its numbers (fit/<preset>.json of amp-fit.mjs),
// the gain it starts with (fit/gain-defaults.json, the user's ears), the level that puts it as loud as the dry voice, and the level that keeps a
// turned gain as loud (both measured by btg_amp on our voices of the input files: the mean square over every material of its kind); and the
// voices an amp plays on (the guitars, the electric pianos, the lead guitar; the basses).
// Afterwards run native/tools/amp-levels.mjs --write: the levels here are of 2026-12-06, by plain RMS at the level of the fit; that tool sets them by ear.
//   node native/tools/amp-presets.mjs [renders folder]     default: C:\dev\samples-raw\amp-renders
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const root = resolve(process.argv[2] ?? 'C:/dev/samples-raw/amp-renders');
const RATE = 44100; // the fit's domain (amp-fit.mjs)
const ORDER = { guitar: ['clean', 'cleanjc', 'warm', 'chime', 'crunch', 'drive', 'highgain', 'metal', 'fuzz'], bass: ['basswarm', 'bassgrowl', 'bassdrive'] };
const OFFSETS = [-24, -12, 0, 12, 24]; // dB of gain around the start
const work = join(root, 'fit', 'work-presets');
mkdirSync(work, { recursive: true });
const load = (f) => { const r = spawnSync('ffmpeg', ['-v', 'error', '-i', f, '-f', 'f32le', '-'], { maxBuffer: 2 ** 30 }); return new Float32Array(r.stdout.buffer.slice(r.stdout.byteOffset, r.stdout.byteOffset + r.stdout.length)); };
const sections = JSON.parse(readFileSync(join(root, 'input/sections.json'), 'utf8'));
const defaults = JSON.parse(readFileSync(join(root, 'fit/gain-defaults.json'), 'utf8'));
const dB = (z) => 10 * Math.log10(z.reduce((q, v) => q + v * v, 0) / z.length + 1e-30);
const presets = [];
for (const [kind, ids] of Object.entries(ORDER)) {
  const file = sections.files.find((f) => f.file.startsWith(kind === 'bass' ? 'bass' : 'gitarre'));
  const x = load(join(root, 'input', file.file));
  // the materials only, joined (the model runs on them as on the whole file: each clip after its own silence)
  const mats = file.sections.filter((s) => s.name.startsWith('material '));
  const parts = mats.map((s) => x.subarray(Math.round(s.start * 48000), Math.round((s.start + s.seconds + 1) * 48000)));
  const input = new Float32Array(parts.reduce((n, p) => n + p.length, 0));
  let o = 0;
  for (const p of parts) { input.set(p, o); o += p.length; }
  const dry = dB(input);
  for (const id of ids) {
    const fit = JSON.parse(readFileSync(join(root, 'fit', `${id}.json`), 'utf8'));
    const start = defaults[id] ?? 0;
    const runs = OFFSETS.map((d) => ({ ...fit.params, gain: start + d }));
    writeFileSync(join(work, 'p.json'), JSON.stringify(runs));
    writeFileSync(join(work, 'in.f32'), Buffer.from(input.buffer));
    const r = spawnSync(join(repo, 'native/build/core/Release/btg_amp.exe'), [join(work, 'p.json'), join(work, 'in.f32'), join(work, 'out.f32'), String(RATE)], { encoding: 'utf8' });
    if (r.status !== 0) throw new Error(r.stdout + r.stderr);
    const b = readFileSync(join(work, 'out.f32')), all = new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length));
    const levels = OFFSETS.map((_, k) => dB(all.subarray(k * input.length, (k + 1) * input.length)));
    const at0 = levels[OFFSETS.indexOf(0)];
    presets.push({
      id, kind, gain: start, level: +(dry - at0).toFixed(2),
      gainLevels: OFFSETS.map((d, k) => [d, +(at0 - levels[k]).toFixed(2)]),
      params: fit.params,
    });
    console.log(`${id.padEnd(10)} gain ${start} dB, level ${(dry - at0).toFixed(1)} dB, at gain ${OFFSETS.join('/')}: ${OFFSETS.map((d, k) => (at0 - levels[k]).toFixed(1)).join('/')} dB`);
  }
}
rmSync(work, { recursive: true, force: true });
const music = JSON.parse(readFileSync(join(repo, 'native/core/data/music.json'), 'utf8'));
const keys = (layer, ids, keep) => Object.entries(music.voices[layer]).flatMap(([id, variants]) => (ids.includes(id) ? variants.filter(keep).map((v) => `${layer}/${id}/${v}`) : []));
const voices = {
  chords: keys('chords', ['sample', 'string', 'epiano'], () => true),
  lead: keys('lead', ['sample'], (v) => v === 'guitar'),
  bass: keys('bass', ['sample', 'string'], () => true),
};
const soundPath = join(repo, 'native/core/data/sound.json');
const sound = JSON.parse(readFileSync(soundPath, 'utf8'));
sound.amps = { voices, presets };
writeFileSync(soundPath, `${JSON.stringify(sound, null, 2)}\n`);
console.log(`sound.json amps: ${presets.length} presets; voices ${Object.entries(voices).map(([l, v]) => `${l} ${v.length}`).join(', ')}`);
