// Fits the general amp presets (native/core/src/amp_model.h) to the user's Helix renders of the input signals of amp-input.mjs, and writes
// listening pairs: the Helix render against the fitted model on our voices.
//   node native/tools/amp-fit.mjs [renders folder] [only preset ...]     default: C:\dev\samples-raw\amp-renders
// Reads <folder>/input (the input files and sections.json) and <folder>/helix (the renders, named as in PRESETS below); writes <folder>/fit/<preset>.json
// (the preset's numbers and how close it came) and <folder>/hoerpaare (the pairs, the page of ab-page.mjs).
//
// The renders of 2026-12-05 were made with the 48 kHz input played at 44.1 kHz (8.8 % slower, every frequency 0.919 times): the amp saw that
// slower signal, and its render is sample for sample against our input's samples. So the fit runs in that domain (RATE 44100: the frequencies
// it finds are the amp's own), and the pairs are written as 48 kHz files: both sides back at the original speed and pitch, Helix and model alike.
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { writeAbPage } from './ab-page.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const [folderArg, ...only] = process.argv.slice(2);
const folder = resolve(folderArg ?? 'C:/dev/samples-raw/amp-renders');
const AMP = join(repo, 'native/build/core/Release/btg_amp.exe');
const RATE = 44100; // the domain of the renders (above)
const fitDir = join(folder, 'fit'), pairs = join(folder, 'hoerpaare'), work = join(fitDir, 'work');
mkdirSync(work, { recursive: true });
mkdirSync(pairs, { recursive: true });

// preset id -> render file, kind (which input), the voices its pair plays (material sections)
const PRESETS = {
  clean: ['clean ( us double black).wav', 'gitarre', ['chords-sample-funk', 'chords-sample-guitar', 'chords-epiano-rhodes']],
  cleanjc: ['clean ( jazz rivet).wav', 'gitarre', ['chords-sample-funk', 'chords-sample-guitar', 'chords-sample-muted']],
  warm: ['warm (us luxe).wav', 'gitarre', ['chords-sample-jazz', 'chords-sample-cp80', 'chords-sample-guitar']],
  chime: ['chime (tb30cc).wav', 'gitarre', ['chords-sample-guitar', 'chords-sample-steel', 'lead-sample-guitar']],
  crunch: ['crunch (tweedman).wav', 'gitarre', ['chords-sample-guitar', 'chords-sample-wurli', 'lead-sample-guitar']],
  drive: ['drive (brit plexi).wav', 'gitarre', ['chords-sample-guitar', 'chords-sample-funk', 'lead-sample-guitar']],
  highgain: ['highgain (tube 808 + brit 2203mv).wav', 'gitarre', ['chords-sample-muted', 'chords-sample-guitar', 'lead-sample-guitar']],
  metal: ['metal (ev panama red).wav', 'gitarre', ['chords-sample-muted', 'chords-sample-guitar', 'chords-string-electric']],
  fuzz: ['fuzz.wav', 'gitarre', ['chords-sample-guitar', 'lead-sample-guitar', 'chords-sample-funk']],
  basswarm: ['bass warm.wav', 'bass', ['bass-sample-meat', 'bass-sample-finger', 'bass-sample-pick']],
  bassgrowl: ['bass growl.wav', 'bass', ['bass-sample-pick', 'bass-sample-finger', 'bass-sample-growly']],
  bassdrive: ['bass drive.wav', 'bass', ['bass-sample-finger', 'bass-sample-pick', 'bass-sample-fashion']],
};

// ---------- audio files ----------
function load(file) { // mono (L+R)/2, float, at the file's own samples (no resampling)
  const r = spawnSync('ffmpeg', ['-v', 'error', '-i', file, '-af', 'pan=mono|c0=0.5*c0+0.5*c1', '-f', 'f32le', '-'], { maxBuffer: 2 ** 30 });
  if (r.status !== 0) throw new Error(`ffmpeg ${file}: ${r.stderr}`);
  return new Float32Array(r.stdout.buffer.slice(r.stdout.byteOffset, r.stdout.byteOffset + r.stdout.length));
}
function writeWav(file, x, rate) { // 24-bit mono
  const data = Buffer.alloc(x.length * 3);
  for (let i = 0; i < x.length; i++) data.writeIntLE(Math.max(-8388608, Math.min(8388607, Math.round(x[i] * 8388607))), i * 3, 3);
  const h = Buffer.alloc(44);
  h.write('RIFF', 0); h.writeUInt32LE(36 + data.length, 4); h.write('WAVE', 8); h.write('fmt ', 12); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20);
  h.writeUInt16LE(1, 22); h.writeUInt32LE(rate, 24); h.writeUInt32LE(rate * 3, 28); h.writeUInt16LE(3, 32); h.writeUInt16LE(24, 34); h.write('data', 36);
  h.writeUInt32LE(data.length, 40);
  writeFileSync(file, Buffer.concat([h, data]));
}
// the model on x: one preset or a list (then a list of outputs)
let runs = 0;
function amp(params, x) {
  const p = join(work, 'p.json'), i = join(work, 'in.f32'), o = join(work, 'out.f32');
  writeFileSync(p, JSON.stringify(params));
  writeFileSync(i, Buffer.from(x.buffer, x.byteOffset, x.length * 4));
  const r = spawnSync(AMP, [p, i, o, String(RATE)], { encoding: 'utf8' });
  if (r.status !== 0) throw new Error(`btg_amp: ${r.stdout}${r.stderr}`);
  runs++;
  const b = readFileSync(o), y = new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length));
  return Array.isArray(params) ? params.map((_, k) => y.subarray(k * x.length, (k + 1) * x.length)) : y;
}

// ---------- spectra ----------
function fft(re, im) { // in place, length a power of two
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) {
    let bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; }
  }
  for (let len = 2; len <= n; len <<= 1) {
    const a = (-2 * Math.PI) / len, wr = Math.cos(a), wi = Math.sin(a);
    for (let i = 0; i < n; i += len) {
      let cr = 1, ci = 0;
      for (let k = 0; k < len / 2; k++) {
        const ur = re[i + k], ui = im[i + k], vr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci, vi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr;
        re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
        const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
      }
    }
  }
}
// the frequencies of the curve (Hz, log spaced) and of the check (third octaves), per kind: the guitar's sweep reaches 18 kHz in the renders'
// domain, the bass's 9 kHz (above it a curve would only be noise); the ends of a curve count less (EDGES)
const RANGES = { gitarre: { grid: [40, 15000], thirds: [63, 10000], edges: [70, 11000] }, bass: { grid: [30, 8000], thirds: [40, 5000], edges: [35, 6000] } };
let GRID, THIRDS, EDGES;
function setRange(kind) {
  const r = RANGES[kind];
  GRID = Array.from({ length: 160 }, (_, i) => r.grid[0] * (r.grid[1] / r.grid[0]) ** (i / 159));
  THIRDS = [];
  for (let f = r.thirds[0]; f <= r.thirds[1] * 1.01; f *= 2 ** (1 / 3)) THIRDS.push(f);
  EDGES = r.edges;
}
// the transfer of x to y in dB on GRID, smoothed over 1/6 octave
function transfer(x, y) {
  let n = 1;
  while (n < x.length) n <<= 1;
  const xr = new Float64Array(n), xi = new Float64Array(n), yr = new Float64Array(n), yi = new Float64Array(n);
  xr.set(x); yr.set(y);
  fft(xr, xi); fft(yr, yi);
  return GRID.map((f) => {
    const a = Math.max(1, Math.floor((f * 2 ** (-1 / 12) * n) / RATE)), b = Math.min(n / 2, Math.ceil((f * 2 ** (1 / 12) * n) / RATE));
    let num = 0, den = 0;
    for (let k = a; k <= b; k++) { num += yr[k] ** 2 + yi[k] ** 2; den += xr[k] ** 2 + xi[k] ** 2; }
    return 10 * Math.log10((num + 1e-20) / (den + 1e-20));
  });
}
// long-term level per third octave of THIRDS (dB), for the check on the material
function thirds(x) {
  let n = 1;
  while (n < x.length) n <<= 1;
  const re = new Float64Array(n), im = new Float64Array(n);
  re.set(x);
  fft(re, im);
  return THIRDS.map((f) => {
    let s = 0;
    for (let k = Math.floor((f * 2 ** (-1 / 6) * n) / RATE); k <= Math.ceil((f * 2 ** (1 / 6) * n) / RATE); k++) s += re[k] ** 2 + im[k] ** 2;
    return 10 * Math.log10(s + 1e-20);
  });
}
function goertzel(x, from, to, f) { // amplitude of f over x[from, to)
  const w = (2 * Math.PI * f) / RATE, c = 2 * Math.cos(w);
  let s1 = 0, s2 = 0;
  for (let i = from; i < to; i++) { const s = x[i] + c * s1 - s2; s2 = s1; s1 = s; }
  return (2 * Math.sqrt(Math.max(0, s1 * s1 + s2 * s2 - c * s1 * s2))) / (to - from);
}

// ---------- the filters' magnitude, as amp_model.cpp builds them (RBJ) ----------
function biquad(t, hz, gain, q) {
  const w0 = (2 * Math.PI * Math.min(Math.max(hz, 1), 0.49 * RATE)) / RATE, c = Math.cos(w0), s = Math.sin(w0), Q = Math.max(0.05, q), A = 10 ** (gain / 40);
  if (t === 'lp' || t === 'hp') {
    const al = s / (2 * Q), b0 = t === 'lp' ? (1 - c) / 2 : (1 + c) / 2;
    return [b0, t === 'lp' ? 1 - c : -(1 + c), b0, 1 + al, -2 * c, 1 - al];
  }
  if (t === 'peak') { const al = s / (2 * Q); return [1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A]; }
  const al = (s / 2) * Math.SQRT2, r = 2 * Math.sqrt(A) * al;
  if (t === 'lowshelf') return [A * (A + 1 - (A - 1) * c + r), 2 * A * (A - 1 - (A + 1) * c), A * (A + 1 - (A - 1) * c - r), A + 1 + (A - 1) * c + r, -2 * (A - 1 + (A + 1) * c), A + 1 + (A - 1) * c - r];
  return [A * (A + 1 + (A - 1) * c + r), -2 * A * (A - 1 + (A + 1) * c), A * (A + 1 + (A - 1) * c - r), A + 1 - (A - 1) * c + r, 2 * (A - 1 - (A + 1) * c), A + 1 - (A - 1) * c - r];
}
function magDb(filters, f) {
  let db = 0;
  for (const { type, hz, gain = 0, q = 0.707 } of filters) {
    const [b0, b1, b2, a0, a1, a2] = biquad(type, hz, gain, q), w = (2 * Math.PI * f) / RATE;
    const br = b0 + b1 * Math.cos(w) + b2 * Math.cos(2 * w), bi = -b1 * Math.sin(w) - b2 * Math.sin(2 * w);
    const ar = a0 + a1 * Math.cos(w) + a2 * Math.cos(2 * w), ai = -a1 * Math.sin(w) - a2 * Math.sin(2 * w);
    db += 10 * Math.log10((br * br + bi * bi) / (ar * ar + ai * ai));
  }
  return db;
}

// ---------- fitting the box: hp, lp, up to 8 peaks and a gain to the measured curve ----------
function fitBox(target) {
  const weight = GRID.map((f) => (f < EDGES[0] || f > EDGES[1] ? 0.4 : 1)); // the ends of the sweep count less
  let box = { filters: [{ type: 'hp', hz: 70, q: 0.7 }, { type: 'lp', hz: 6000, q: 0.7 }], gain: 0 };
  const error = (b) => GRID.reduce((s, f, i) => s + weight[i] * (magDb(b.filters, f) + b.gain - target[i]) ** 2, 0) / GRID.length;
  // the knobs of a box: [get, set, step, min, max]
  const knobs = (b) => [
    [() => b.gain, (v) => { b.gain = v; }, 3, -80, 80],
    ...b.filters.flatMap((f) => [
      [() => Math.log2(f.hz), (v) => { f.hz = 2 ** v; }, 0.5, Math.log2(20), Math.log2(19000)],
      [() => Math.log2(f.q), (v) => { f.q = 2 ** v; }, 0.5, Math.log2(0.3), Math.log2(8)],
      ...(f.type === 'peak' ? [[() => f.gain, (v) => { f.gain = v; }, 3, -24, 24]] : []),
    ]),
  ];
  const refine = (b, rounds = 7) => {
    let e = error(b);
    for (let r = 0; r < rounds; r++) {
      const scale = 0.5 ** r;
      for (let pass = 0; pass < 3; pass++) for (const [get, set, step, min, max] of knobs(b)) {
        for (const dir of [1, -1]) {
          const v = get(), next = Math.min(max, Math.max(min, v + dir * step * scale));
          set(next);
          const en = error(b);
          if (en < e) e = en; else set(v);
        }
      }
    }
    return e;
  };
  refine(box);
  for (let k = 0; k < 8; k++) { // a peak where the curve misses most
    const res = GRID.map((f, i) => target[i] - magDb(box.filters, f) - box.gain);
    let at = 0;
    for (let i = 0; i < GRID.length; i++) if (weight[i] * Math.abs(res[i]) > weight[at] * Math.abs(res[at])) at = i;
    if (Math.abs(res[at]) < 0.5) break;
    box.filters.push({ type: 'peak', hz: GRID[at], gain: Math.max(-24, Math.min(24, res[at])), q: 1.5 });
    refine(box);
  }
  const e = refine(box, 9);
  return { box, rmsDb: Math.sqrt(e) };
}

// ---------- fitting the drive: drive, bias, knee and a highpass before it, on the tones at fixed levels ----------
function toneFeatures(y, tones, offset) {
  return tones.map(({ at, n, f }) => {
    const from = offset + at + Math.round(0.2 * RATE), to = from + Math.round(0.3 * RATE);
    return [1, 2, 3, 4, 5, 6].map((h) => 20 * Math.log10(goertzel(y, from, to, f * h) + 1e-9));
  });
}
function driveLoss(model, target) { // mean dB error, the model shifted by the gain that fits best (that becomes `out`)
  const diffs = [];
  for (let t = 0; t < target.length; t++) diffs.push(target[t][0] - model[t][0]);
  const shift = diffs.reduce((a, b) => a + b, 0) / diffs.length;
  let s = 0, n = 0;
  for (let t = 0; t < target.length; t++) {
    const floor = target[t][0] - 50;
    for (let h = 0; h < 6; h++) { s += (h === 0 ? 2 : 1) * Math.abs(Math.max(floor, model[t][h] + shift) - Math.max(floor, target[t][h])); n += h === 0 ? 2 : 1; }
  }
  return { loss: s / n, shift };
}

// ---------- one preset ----------
const sections = JSON.parse(readFileSync(join(folder, 'input/sections.json'), 'utf8'));
const inputs = {};
const summary = [];
for (const [id, [file, kind, voices]] of Object.entries(PRESETS)) {
  if (only.length && !only.includes(id)) continue;
  if (!existsSync(join(folder, 'helix', file))) { console.log(`${id}: no render (${file})`); continue; }
  setRange(kind);
  const spec = sections.files.find((f) => f.file.startsWith(kind));
  inputs[kind] ??= load(join(folder, 'input', spec.file));
  const x = inputs[kind], y = load(join(folder, 'helix', file));
  const sec = (name) => spec.sections.find((s) => s.name === name);
  const span = (s) => [Math.round(s.start * 48000), Math.round(s.seconds * 48000)]; // input samples (48 kHz file), the same index in the render
  // the render's latency: its largest sample within 0.1 s of the click
  let lag = 0;
  for (let i = 0; i < Math.round(0.1 * RATE); i++) if (Math.abs(y[i]) > Math.abs(y[lag])) lag = i;
  const at = (s) => { const [a, n] = span(s); return [a, n]; };
  // 1. the box from the quiet sweep (and half a second of its tail)
  const quiet = spec.sections.find((s) => s.name.startsWith('sweep') && s.name.endsWith('-18 dBFS'));
  const [qa, qn] = at(quiet), tail = Math.round(0.5 * RATE);
  const curve = transfer(x.subarray(qa, qa + qn + tail), y.subarray(qa + lag, qa + lag + qn + tail));
  // 2. the drive. A candidate: highpass and high shelf before the saturation (a bright cap, the tone stack), drive, knee, bias; its box is the
  // quiet curve less the filters before it (so the small-signal sound stays the measured one). Judged on the tones at fixed levels and on the
  // tone colour of the preset's voices (their first 4 s), the gain that fits best becomes `out`.
  const toneSecs = spec.sections.filter((s) => s.name.startsWith('tone '));
  const mats0 = voices.map((v) => spec.sections.find((t) => t.name === `material ${v}`)).filter(Boolean);
  const matLen = Math.round(4 * RATE);
  const evalIn = new Float32Array(toneSecs.reduce((s, t) => s + at(t)[1], 0) + mats0.length * matLen);
  const tones = [], mats = [];
  let o = 0;
  for (const t of toneSecs) {
    const [a, n] = at(t);
    evalIn.set(x.subarray(a, a + n), o);
    tones.push({ at: o, n, f: (Number(t.name.split(' ')[1]) * RATE) / 48000, src: a });
    o += n;
  }
  for (const m of mats0) {
    const [a] = at(m);
    evalIn.set(x.subarray(a, a + matLen), o);
    mats.push({ at: o, target: thirds(y.subarray(a + lag, a + lag + matLen)) });
    o += matLen;
  }
  const target = tones.map((t) => toneFeatures(y, [{ at: 0, f: t.f }], t.src + lag)[0]);
  const preOf = (d) => [{ type: 'hp', hz: d.hp, q: 0.7 }, { type: 'highshelf', hz: d.shelfHz, gain: d.shelfDb }];
  const boxes = new Map(); // the box per filters before the saturation
  const boxOf = (d) => {
    const key = `${d.hp}|${d.shelfHz}|${d.shelfDb}`;
    if (!boxes.has(key)) boxes.set(key, fitBox(curve.map((v, i) => v - magDb(preOf(d), GRID[i]))));
    return boxes.get(key);
  };
  const paramsOf = (d) => ({ pre: preOf(d), post: boxOf(d).box.filters, drive: d.drive, bias: d.bias, knee: d.knee, out: boxOf(d).box.gain,
    sagThreshold: d.sagThreshold, sagRatio: d.sagRatio, sagAttack: d.sagAttack, sagRelease: d.sagRelease });
  const judge = (m) => {
    const t = driveLoss(toneFeatures(m, tones, 0), target);
    let shape = 0, level = 0;
    for (const { at: a, target: h } of mats) {
      const d = thirds(m.subarray(a, a + matLen)).map((v, i) => v - h[i]), mean = d.reduce((p, q) => p + q, 0) / d.length;
      shape += Math.sqrt(d.reduce((p, q) => p + (q - mean) ** 2, 0) / d.length);
      level += Math.abs(mean + t.shift);
    }
    return { loss: 0.5 * t.loss + (2 * shape + 0.5 * level) / mats.length, tones: t.loss, shape: shape / mats.length, shift: t.shift }; // the voices count most
  };
  const evalAll = (cands) => amp(cands.map(paramsOf), evalIn).map(judge);
  // the knobs: start, step, limits; log: searched in octaves. From eight starts (drive 0 to 36 dB, without and with sag) every knob in turn,
  // the steps halving, all starts in one run of btg_amp per knob.
  const KNOBS = {
    drive: [0, 6, 0, 60], knee: [3, 1.5, 1.2, 30, true], bias: [0.15, 0.15, 0, 0.9], hp: [30, 1, 20, 500, true], shelfDb: [0, 6, -30, 24],
    shelfHz: [1200, 1, 300, 6000, true], sagThreshold: [-24, 6, -60, 0], sagRatio: [1, 1, 1, 20, true], sagAttack: [0.01, 1.5, 0.0005, 0.2, true],
    sagRelease: [0.15, 1.5, 0.02, 1, true],
  };
  const clampK = (k, v) => Math.min(KNOBS[k][3], Math.max(KNOBS[k][2], v));
  let starts = [];
  for (const drive of [0, 12, 24, 36]) for (const shelfDb of [-15, 6]) starts.push({ ...Object.fromEntries(Object.entries(KNOBS).map(([k, [v]]) => [k, v])), drive, shelfDb });
  starts = starts.map((d, i) => ({ d, ...evalAll([d])[0] }));
  for (let r = 0; r < 4; r++) for (const k of Object.keys(KNOBS)) {
    const [, step, , , log] = KNOBS[k], st = step * 0.5 ** r;
    const cands = starts.flatMap(({ d }) => [-1, 1].map((dir) => ({ ...d, [k]: clampK(k, log ? d[k] * 2 ** (dir * st) : d[k] + dir * st) })));
    const res = evalAll(cands);
    starts = starts.map((cur, i) => [cur, { d: cands[2 * i], ...res[2 * i] }, { d: cands[2 * i + 1], ...res[2 * i + 1] }].reduce((a, b) => (b.loss < a.loss ? b : a)));
  }
  const best = starts.reduce((a, b) => (b.loss < a.loss ? b : a));
  const { rmsDb } = boxOf(best.d);
  const params = { ...paramsOf(best.d), out: boxOf(best.d).box.gain + best.shift };
  // 3. the check on our voices: the model on the whole input, third-octave levels of each material against the render's
  const all = amp(params, x);
  const checks = spec.sections.filter((s) => s.name.startsWith('material ')).map((s) => {
    const [a, n] = at(s), m = thirds(all.subarray(a, a + n)), h = thirds(y.subarray(a + lag, a + lag + n));
    const d = m.map((v, i) => v - h[i]), mean = d.reduce((p, q) => p + q, 0) / d.length;
    return { voice: s.name.slice(9), levelDb: +mean.toFixed(1), shapeDb: +Math.sqrt(d.reduce((p, q) => p + (q - mean) ** 2, 0) / d.length).toFixed(1) };
  });
  const round = (v) => +v.toFixed(3);
  const out = {
    preset: id, render: file, latency: lag,
    params: { ...params, pre: params.pre.map((f) => ({ ...f, hz: round(f.hz) })), post: params.post.map((f) => ({ ...f, hz: round(f.hz), q: round(f.q), ...(f.gain !== undefined ? { gain: round(f.gain) } : {}) })), drive: round(params.drive), bias: round(params.bias), knee: round(params.knee), out: round(params.out), sagThreshold: round(params.sagThreshold), sagRatio: round(params.sagRatio), sagAttack: +params.sagAttack.toFixed(5), sagRelease: +params.sagRelease.toFixed(4) },
    boxRmsDb: +rmsDb.toFixed(2), toneLossDb: +best.tones.toFixed(2), shapeDb: +best.shape.toFixed(2), material: checks,
  };
  writeFileSync(join(fitDir, `${id}.json`), `${JSON.stringify(out, null, 1)}\n`);
  // 4. the pairs: the voices of this preset, Helix (vorher) against the model (nachher), written at 48 kHz (the original speed and pitch)
  const clip = (src, s, shift) => { const [a, n] = at(s); return src.subarray(a + shift, a + shift + n); };
  const join2 = (parts) => { const gap = Math.round(0.5 * RATE), n = parts.reduce((s, p) => s + p.length + gap, 0), z = new Float32Array(n); let k = 0; for (const p of parts) { z.set(p, k); k += p.length + gap; } return z; };
  const pairMats = voices.map((v) => spec.sections.find((s) => s.name === `material ${v}`)).filter(Boolean);
  writeWav(join(pairs, `${id}-vorher.wav`), join2(pairMats.map((s) => clip(y, s, lag))), 48000);
  writeWav(join(pairs, `${id}-nachher.wav`), join2(pairMats.map((s) => clip(all, s, 0))), 48000);
  const line = `${id.padEnd(10)} box ${out.boxRmsDb} dB, tones ${out.toneLossDb} dB, colour ${out.shapeDb} dB; drive ${out.params.drive} dB, knee ${out.params.knee}, bias ${out.params.bias}, hp ${out.params.pre[0].hz} Hz, shelf ${out.params.pre[1].gain} dB at ${out.params.pre[1].hz} Hz, sag ${out.params.sagRatio}:1 over ${out.params.sagThreshold} dB (${(out.params.sagAttack * 1000).toFixed(1)}/${(out.params.sagRelease * 1000).toFixed(0)} ms); material: ${checks.map((c) => `${c.voice.replace(/^(chords|lead|bass)-/, '')} ${c.levelDb >= 0 ? '+' : ''}${c.levelDb}/${c.shapeDb}`).join(', ')}`;
  console.log(line);
  summary.push(line);
}
writeFileSync(join(fitDir, 'summary.txt'), `${summary.join('\n')}\n`);
rmSync(work, { recursive: true, force: true });
writeAbPage(pairs);
console.log(`btg_amp runs: ${runs}`);
