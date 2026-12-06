// Listening pairs of fitted amp presets with less (or more) gain: the model's input to the saturation and the sag moved by `dB` (drive −dB,
// sag threshold +dB), its small-signal sound and level kept (its curve has a slope of 1 at rest). Against the Helix render, on the preset's voices.
//   node native/tools/amp-gain.mjs <out folder> <preset>:<dB>[,<dB>...] ...      e.g. clean:-6,-12 cleanjc:-6,-12
// Reads C:\dev\samples-raw\amp-renders (fit/<preset>.json from amp-fit.mjs, input, helix); pairs <preset><dB>-vorher (Helix) / -nachher (model).
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { writeAbPage } from './ab-page.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const root = 'C:/dev/samples-raw/amp-renders', RATE = 44100;
const [outArg, ...specs] = process.argv.slice(2);
const out = resolve(outArg), work = join(out, 'work');
mkdirSync(work, { recursive: true });
const load = (f) => { const r = spawnSync('ffmpeg', ['-v', 'error', '-i', f, '-af', 'pan=mono|c0=0.5*c0+0.5*c1', '-f', 'f32le', '-'], { maxBuffer: 2 ** 30 }); return new Float32Array(r.stdout.buffer.slice(r.stdout.byteOffset, r.stdout.byteOffset + r.stdout.length)); };
function writeWav(file, x) { // 24-bit mono at 48 kHz: back at the original speed (amp-fit.mjs)
  const d = Buffer.alloc(x.length * 3);
  for (let i = 0; i < x.length; i++) d.writeIntLE(Math.max(-8388608, Math.min(8388607, Math.round(x[i] * 8388607))), i * 3, 3);
  const h = Buffer.alloc(44);
  h.write('RIFF', 0); h.writeUInt32LE(36 + d.length, 4); h.write('WAVE', 8); h.write('fmt ', 12); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(1, 22);
  h.writeUInt32LE(48000, 24); h.writeUInt32LE(144000, 28); h.writeUInt16LE(3, 32); h.writeUInt16LE(24, 34); h.write('data', 36); h.writeUInt32LE(d.length, 40);
  writeFileSync(file, Buffer.concat([h, d]));
}
const sections = JSON.parse(readFileSync(join(root, 'input/sections.json'), 'utf8'));
const VOICES = { gitarre: ['chords-sample-funk', 'chords-sample-guitar', 'chords-epiano-rhodes'], bass: ['bass-sample-finger', 'bass-sample-pick', 'bass-sample-meat'] };
for (const spec of specs) {
  const [id, list] = spec.split(':');
  const fit = JSON.parse(readFileSync(join(root, 'fit', `${id}.json`), 'utf8'));
  const kind = id.startsWith('bass') ? 'bass' : 'gitarre', file = sections.files.find((f) => f.file.startsWith(kind));
  const x = load(join(root, 'input', file.file)), y = load(join(root, 'helix', fit.render));
  const offsets = list.split(',').map(Number);
  const params = offsets.map((dB) => ({ ...fit.params, drive: fit.params.drive + dB, sagThreshold: fit.params.sagThreshold - dB }));
  writeFileSync(join(work, 'p.json'), JSON.stringify(params));
  writeFileSync(join(work, 'in.f32'), Buffer.from(x.buffer));
  const r = spawnSync(join(repo, 'native/build/core/Release/btg_amp.exe'), [join(work, 'p.json'), join(work, 'in.f32'), join(work, 'out.f32'), String(RATE)], { encoding: 'utf8' });
  if (r.status !== 0) throw new Error(r.stdout + r.stderr);
  const b = readFileSync(join(work, 'out.f32')), all = new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length));
  const mats = VOICES[kind].map((v) => file.sections.find((s) => s.name === `material ${v}`));
  const cut = (src, shift) => {
    const gap = Math.round(0.5 * RATE), parts = mats.map((s) => src.subarray(Math.round(s.start * 48000) + shift, Math.round(s.start * 48000) + shift + Math.round(s.seconds * 48000)));
    const z = new Float32Array(parts.reduce((n, p) => n + p.length + gap, 0));
    let k = 0;
    for (const p of parts) { z.set(p, k); k += p.length + gap; }
    return z;
  };
  offsets.forEach((dB, k) => {
    const name = `${id}${dB}`;
    // the model at the Helix render's loudness (mean square over the clips): a louder side sounds better, the pair is about the sound
    const helix = cut(y, fit.latency), model = cut(all.subarray(k * x.length, (k + 1) * x.length), 0);
    const ms = (z) => z.reduce((q, v) => q + v * v, 0) / z.length, g = Math.sqrt(ms(helix) / ms(model));
    for (let i = 0; i < model.length; i++) model[i] *= g;
    writeWav(join(out, `${name}-vorher.wav`), helix);
    writeWav(join(out, `${name}-nachher.wav`), model);
    console.log(`${name}: drive ${params[k].drive.toFixed(1)} dB, sag over ${params[k].sagThreshold.toFixed(1)} dB`);
  });
}
rmSync(work, { recursive: true, force: true });
writeAbPage(out);
