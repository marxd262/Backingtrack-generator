// The input signals for the amp presets (Helix renders by the user, docs in the output folder's LIESMICH.md): one mono WAV for the guitar-like
// voices and one for the basses, 48 kHz, 24 bit. Each holds, in this order: a click to align the render (its latency), two logarithmic sweeps
// (quiet and loud: the cab's curve and how it changes with drive), sine tones at fixed levels (the drive's curve), then material of our own
// voices rendered dry by btg_render (the app's sound before an amp; each clip at a guitar's DI level). sections.json beside them gives each
// part's start and length in seconds, so the renders can be cut the same way. Beside them, in ../proben, listening material to set each preset by
// ear: per preset its guitar or bass of a suiting style dry (through Helix) and the rest of the band (below).
//   node native/tools/amp-input.mjs [out folder]     default: C:\dev\samples-raw\amp-renders\input
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { trackFor } from './style-ab.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const out = resolve(process.argv[2] ?? 'C:/dev/samples-raw/amp-renders/input');
const RATE = 48000;
const dB = (x) => 10 ** (x / 20);
const DI_PEAK = -6; // dBFS: where a guitar's DI peaks in a DAW; the material is set to it, the tones go below and above
const work = join(out, 'work');
mkdirSync(work, { recursive: true });

// --- the parts ---
const silence = (s) => new Float32Array(Math.round(s * RATE));
function click() { const x = silence(0.5); x[0] = dB(-6); return x; }
// logarithmic sweep from f0 to f1 in `s` seconds at `level` dBFS, 20 ms fades
function sweep(f0, f1, s, level) {
  const n = Math.round(s * RATE), x = new Float32Array(n), k = Math.log(f1 / f0), a = dB(level), fade = 0.02 * RATE;
  for (let i = 0; i < n; i++) {
    const t = i / RATE;
    x[i] = a * Math.sin(((2 * Math.PI * f0 * s) / k) * (Math.exp((t / s) * k) - 1)) * Math.min(1, i / fade, (n - 1 - i) / fade);
  }
  return x;
}
// a sine of `f` Hz for `s` seconds at `level` dBFS, 50 ms fades
function tone(f, s, level) {
  const n = Math.round(s * RATE), x = new Float32Array(n), a = dB(level), fade = 0.05 * RATE;
  for (let i = 0; i < n; i++) x[i] = a * Math.sin((2 * Math.PI * f * i) / RATE) * Math.min(1, i / fade, (n - 1 - i) / fade);
  return x;
}
// a voice of ours, rendered dry (btg_render --dry) on the sample cases' first track with only `layer` on; mono, `seconds` long, peak at DI_PEAK
function material(layer, voice, seconds = 10) {
  const track = JSON.parse(readFileSync(join(repo, 'native/tools/sound-cases/samples.json'), 'utf8'))[0].track;
  for (const l of Object.keys(track.layers)) track.layers[l] = l === layer;
  track.voices[layer] = voice;
  if (layer === 'lead') track.jobs = { ...track.jobs, lead: 'melody' }; // the lead plays only with a job
  const name = `${layer}-${voice.id}-${voice.variant}`;
  const json = join(work, `${name}.json`), wav = join(work, `${name}.wav`), raw = join(work, `${name}.f32`);
  writeFileSync(json, JSON.stringify(track));
  const r = spawnSync(join(repo, 'native/build/core/Release/btg_render.exe'), [json, join(repo, 'native/assets/samples'), wav, String(RATE), '--dry'], { encoding: 'utf8' });
  if (r.status !== 0) throw new Error(`btg_render ${name}: ${r.stderr || r.stdout}`);
  const f = spawnSync('ffmpeg', ['-v', 'error', '-y', '-i', wav, '-t', String(seconds), '-ac', '1', '-af', `afade=t=out:st=${seconds - 0.3}:d=0.3`, '-f', 'f32le', raw]);
  if (f.status !== 0) throw new Error(`ffmpeg ${name}: ${f.stderr}`);
  const b = readFileSync(raw), x = new Float32Array(b.buffer, b.byteOffset, b.length / 4).slice();
  let peak = 0;
  for (const v of x) peak = Math.max(peak, Math.abs(v));
  if (peak < 1e-4) throw new Error(`${name} is silent`);
  const g = dB(DI_PEAK) / peak;
  for (let i = 0; i < x.length; i++) x[i] *= g;
  return { name, x };
}

// --- one file: its parts in order, each followed by a gap, and their places ---
function build(file, parts) {
  const sections = [];
  const chunks = [];
  let at = 0;
  for (const [name, x, gap = 1] of parts) {
    sections.push({ name, start: +(at / RATE).toFixed(4), seconds: +(x.length / RATE).toFixed(4) });
    chunks.push(x, silence(gap));
    at += x.length + Math.round(gap * RATE);
  }
  chunks.push(silence(3)); // room for the last tail
  const n = chunks.reduce((s, c) => s + c.length, 0), all = new Float32Array(n);
  let o = 0;
  for (const c of chunks) { all.set(c, o); o += c.length; }
  // 24-bit PCM, mono
  const data = Buffer.alloc(n * 3);
  for (let i = 0; i < n; i++) data.writeIntLE(Math.max(-8388608, Math.min(8388607, Math.round(all[i] * 8388607))), i * 3, 3);
  const head = Buffer.alloc(44);
  head.write('RIFF', 0); head.writeUInt32LE(36 + data.length, 4); head.write('WAVE', 8); head.write('fmt ', 12);
  head.writeUInt32LE(16, 16); head.writeUInt16LE(1, 20); head.writeUInt16LE(1, 22); head.writeUInt32LE(RATE, 24);
  head.writeUInt32LE(RATE * 3, 28); head.writeUInt16LE(3, 32); head.writeUInt16LE(24, 34); head.write('data', 36); head.writeUInt32LE(data.length, 40);
  writeFileSync(join(out, file), Buffer.concat([head, data]));
  console.log(`${file}: ${(n / RATE).toFixed(1)} s, ${sections.length} parts`);
  return { file, seconds: +(n / RATE).toFixed(4), sections };
}

const LEVELS = [-42, -36, -30, -24, -18, -12, -6, -3]; // dBFS
const steps = (freqs) => freqs.flatMap((f) => LEVELS.map((l) => [`tone ${f} Hz ${l} dBFS`, tone(f, 0.6, l), 0.2]));
const mats = (list) => list.map(([layer, id, variant]) => { const m = material(layer, { id, variant }); return [`material ${m.name}`, m.x]; });

const guitar = build('gitarre-eingang.wav', [
  ['click', click(), 1.5],
  ['sweep 20-20000 Hz -18 dBFS', sweep(20, 20000, 12, -18)],
  ['sweep 20-20000 Hz -6 dBFS', sweep(20, 20000, 12, -6)],
  ...steps([110, 220, 440, 880]),
  ...mats([
    ['chords', 'sample', 'guitar'], ['chords', 'sample', 'funk'], ['chords', 'sample', 'jazz'], ['chords', 'sample', 'muted'],
    ['chords', 'string', 'electric'], ['chords', 'sample', 'steel'], ['chords', 'sample', 'cp80'], ['chords', 'sample', 'wurli'],
    ['chords', 'sample', 'epiano'], ['chords', 'epiano', 'rhodes'], ['lead', 'sample', 'guitar'],
  ]),
]);
const bass = build('bass-eingang.wav', [
  ['click', click(), 1.5],
  ['sweep 20-10000 Hz -18 dBFS', sweep(20, 10000, 12, -18)],
  ['sweep 20-10000 Hz -6 dBFS', sweep(20, 10000, 12, -6)],
  ...steps([41.2, 55, 110, 220]),
  ...mats([
    ['bass', 'sample', 'finger'], ['bass', 'sample', 'pick'], ['bass', 'sample', 'growly'], ['bass', 'sample', 'fashion'],
    ['bass', 'sample', 'meat'], ['bass', 'string', 'finger'],
  ]),
]);
writeFileSync(join(out, 'sections.json'), `${JSON.stringify({ rate: RATE, files: [guitar, bass] }, null, 1)}\n`);

// --- listening material for setting each preset by ear (../proben): per preset a song of a style that suits it (style-ab.mjs trackFor, 32 bars),
// its guitar or bass dry and mono at the DI level (through Helix) and the rest of the band as the app plays it (stereo, beside it in the DAW) ---
const proben = join(out, '..', 'proben');
mkdirSync(proben, { recursive: true });
const CORE = join(repo, 'native/build/core/Release');
function renderTrack(track, wav, dry) {
  const json = wav.replace(/\.wav$/, '.json');
  writeFileSync(json, JSON.stringify(track));
  const r = spawnSync(join(CORE, 'btg_render.exe'), [json, join(repo, 'native/assets/samples'), wav, String(RATE), ...(dry ? ['--dry'] : [])], { encoding: 'utf8' });
  if (r.status !== 0) throw new Error(`btg_render ${wav}: ${r.stderr || r.stdout}`);
}
function probe(name, style, layer, voice) {
  const track = trackFor(CORE, work, style);
  track.voices[layer] = voice;
  const solo = structuredClone(track), band = structuredClone(track);
  for (const l of Object.keys(solo.layers)) solo.layers[l] = l === layer;
  band.layers[layer] = false;
  renderTrack(solo, join(work, `${name}-solo.wav`), true);
  renderTrack(band, join(work, `${name}-band.wav`), false);
  // the solo to the DI level (its peak at DI_PEAK), mono, 24 bit; the band as it is, 24 bit
  const peak = spawnSync('ffmpeg', ['-i', join(work, `${name}-solo.wav`), '-af', 'pan=mono|c0=0.5*c0+0.5*c1,volumedetect', '-f', 'null', '-'], { encoding: 'utf8' }).stderr.match(/max_volume: (-?[\d.]+) dB/);
  const gain = DI_PEAK - Number(peak[1]);
  for (const [from, to, args] of [[`${name}-solo.wav`, `${name}-trocken.wav`, ['-af', `pan=mono|c0=0.5*c0+0.5*c1,volume=${gain}dB`]], [`${name}-band.wav`, `${name}-band.wav`, []]]) {
    const f = spawnSync('ffmpeg', ['-v', 'error', '-y', '-i', join(work, from), ...args, '-c:a', 'pcm_s24le', join(proben, to)]);
    if (f.status !== 0) throw new Error(`ffmpeg ${to}: ${f.stderr}`);
  }
  console.log(`proben/${name}: ${style} (${track.bpm} bpm), ${layer} ${voice.id}/${voice.variant}`);
}
const G = (variant) => ({ id: 'sample', variant });
for (const [name, style, variant] of [['gitarre-clean', 'funk', 'funk'], ['gitarre-warm', 'blues', 'jazz'], ['gitarre-chime', 'psych', 'guitar'],
  ['gitarre-crunch', 'blues', 'guitar'], ['gitarre-drive', 'rock', 'guitar'], ['gitarre-highgain', 'hardrock', 'muted'], ['gitarre-metal', 'poppunk', 'muted'],
  ['gitarre-fuzz', 'psych', 'guitar']]) probe(name, style, 'chords', G(variant));
for (const [name, style, variant] of [['bass-warm', 'blues', 'meat'], ['bass-growl', 'rock', 'pick'], ['bass-drive', 'hardrock', 'finger']]) probe(name, style, 'bass', G(variant));
rmSync(work, { recursive: true, force: true });
