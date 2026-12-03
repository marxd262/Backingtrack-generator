// Sound check: renders tracks with the native core (btg_render) and compares the render's figures with the figures frozen in the repository.
//   node native/tools/sound-compare.mjs [cases.json ...]            every case of the files (default: all of native/tools/sound-cases/) against its frozen figures
//   node native/tools/sound-compare.mjs --freeze [cases.json ...]   writes the frozen figures from the core's render: the only way they are written;
//                                                                   where a frozen file exists it first compares with it and prints every case's line
//   node native/tools/sound-compare.mjs --self-check                (the measuring itself: must pass, and must catch -2 dB, a treble tilt, a delay ...)
// The frozen figures of native/tools/sound-cases/<file>.json are native/core/tests/golden/sound/<file>.json, one line per case. They were measured on
// the core's render once the web app had been compared with it (the last comparison passed; the two browser quirks were taken out of the core after it,
// on purpose), and they are what holds the sound from then on. A wanted change of the sound is accepted like this: make the change, run --freeze and read
// its output: it compares with the frozen file first and prints each case's line exactly as the comparison does (the cases that moved FAIL, with the figure and
// the difference; NEW and GONE mark cases added to or dropped from the file), then writes. Only the cases you meant may have moved. Review the diff of the
// frozen files (one line per case, hard to read: the output is what says which moved) and commit them together with the change. Never edit a frozen file by hand.
// --freeze refuses a case whose figures hold a NaN or another non-finite value, or whose peak is not below its peakBelow: it says which case and why,
// writes nothing for that case file and exits 1.
// cases.json: array of { name, track, sound?, tuning?, dry?, limiter?, tail?, peakBelow? } (the case files in native/tools/sound-cases/ are the
//   source, edited by hand; the tool that once wrote them from the web app is gone)
//   track  path to a track JSON (relative to cases.json) or the track object
//   sound  timbre overrides like track.timbre ({ master: { brightness: 0.3 } }), laid over the track's own; the core resolves the track's sound itself
//          (btg_render --sound-of-track: resolveTrackTimbre of the core, as the app hands it to the engine)
//   tuning fine values as setTuning takes them ({ 'mix/room': { wet: 0 } }) (btg_render --tuning)
//   dry    no limiter, master.reverb 0, master.echo 0, mix/room wet 0
//   limiter  default true; dry turns it off (false: btg_render --dry)
//   tail   seconds the render rings past the song, default 0.2
//   peakBelow  a bound in dBFS for the render's own largest sample: the case FAILs, with the figure, when that peak is not below it (the plan's
//          "below full scale": 0). Judged whatever the limiter; it does not need a frozen figure.
// Frozen per case (dB are of power, as 10 log10; every figure is rounded to 4 decimals, the correlation to 6, so that a rerun on the same binaries is exact):
//   frames    length of the render in frames (exact)
//   level     mean square of both channels, dBFS
//   balance   right minus left level, dB (null when a channel is silent)
//   peak      the largest sample, dBFS
//   stereo    L/R correlation (null when a channel is silent): a mono layer 1.000, a chorus about 0.83
//   bands     power in the eight octave bands (edges at centre / sqrt 2 and centre * sqrt 2) over the full band's, dB
//   envelope  mean square of each 50 ms window, dBFS
// A case passes when each figure lies within its tolerance of the frozen one (TOLERANCE: only the last bits of another machine are meant to fit in, not a
// change of the sound). A band is not judged when it lies under UNJUDGED_DB in both the frozen figure and the render, nor an envelope window under
// UNJUDGED_WINDOW_DB. Exit code 1 when a case fails (also one that cannot render), has no frozen figures, or when frozen figures exist for a case that is
// not in its file any more (or a frozen file for a case file that is gone), when a case file or a frozen file is not valid JSON (it is named; the other
// files still run), and when there is no case file at all.
import { execFileSync, spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { basename, dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const CASES = join(repo, 'native/tools/sound-cases');
const GOLDEN = join(repo, 'native/core/tests/golden/sound');
const RATE = 48000;
const BANDS = [63, 125, 250, 500, 1000, 2000, 4000, 8000];
const TOLERANCE = { level: 0.01, balance: 0.01, bands: 0.01, envelope: 0.01, peak: 0.01, stereo: 0.001, frames: 0 };
const UNJUDGED_DB = -70; // a band below this (relative to the render's full band) in both the frozen figure and the render is not judged
const UNJUDGED_WINDOW_DB = -100; // an envelope window below this (dBFS) in both is not judged
const WINDOW = 0.05; // envelope window in seconds
const SILENT = 1e-12; // mean square of a channel below which it counts as silent

const db = (x) => 10 * Math.log10(Math.max(x, 1e-30)); // of a power
const signed = (x) => (x < 0 ? '' : '+') + x.toFixed(2);
const round = (x, digits = 4) => Number(x.toFixed(digits)); // a NaN stays NaN

function readWav(file) {
  const wav = readFileSync(file);
  let format, bits, at = 12;
  for (; at + 8 <= wav.length; at += 8 + wav.readUInt32LE(at + 4) + (wav.readUInt32LE(at + 4) & 1)) {
    const id = wav.toString('latin1', at, at + 4), size = wav.readUInt32LE(at + 4);
    if (id === 'fmt ') { format = wav.readUInt16LE(at + 8); bits = wav.readUInt16LE(at + 22); if (wav.readUInt16LE(at + 10) !== 2 || wav.readUInt32LE(at + 12) !== RATE) throw new Error(`${file}: not stereo ${RATE} Hz`); }
    if (id === 'data') {
      const data = wav.subarray(at + 8, at + 8 + size);
      if (format === 3 && bits === 32) return new Float32Array(data.buffer.slice(data.byteOffset, data.byteOffset + size));
      throw new Error(`${file}: unsupported WAV format ${format}/${bits}`);
    }
  }
  throw new Error(`${file}: no data chunk`);
}

// --- rendering ---
const lay = (base, over) => ({ ...base, ...Object.fromEntries(Object.entries(over ?? {}).map(([group, fields]) => [group, { ...base?.[group], ...fields }])) });

function prepareCase(c, baseDir) {
  if (!/^[\w.-]+$/.test(c.name ?? '')) throw new Error(`bad case name: ${JSON.stringify(c.name)}`);
  const track = typeof c.track === 'string' ? JSON.parse(readFileSync(resolve(baseDir, c.track), 'utf8')) : structuredClone(c.track);
  let timbre = lay(track.timbre, c.sound);
  if (c.dry) timbre = lay(timbre, { master: { reverb: 0, echo: 0 } });
  if (c.sound || c.dry) track.timbre = timbre;
  const tuning = c.dry ? lay(c.tuning, { 'mix/room': { wet: 0 } }) : c.tuning;
  const limiter = c.dry ? false : c.limiter !== false;
  if (c.peakBelow !== undefined && !Number.isFinite(c.peakBelow)) throw new Error(`bad peakBelow: ${JSON.stringify(c.peakBelow)}`);
  return { name: c.name, limiter, peakBelow: c.peakBelow ?? null, track, options: { tuning, tail: c.tail ?? 0.2 } };
}

// Throws with the reason; returns the render's samples (interleaved stereo floats).
function renderCase(c) {
  const render = ['native/build/core/Release/btg_render.exe', 'native/build/core/btg_render'].map((p) => join(repo, p)).find(existsSync);
  if (!render) throw new Error('btg_render not built (native/build.ps1)');
  const temp = mkdtempSync(join(tmpdir(), 'btg-compare-'));
  try {
    const trackFile = join(temp, `${c.name}.json`), wavFile = join(temp, `${c.name}.wav`), tuningFile = join(temp, `${c.name}-tuning.json`);
    writeFileSync(trackFile, JSON.stringify(c.track));
    if (c.options.tuning) writeFileSync(tuningFile, JSON.stringify(c.options.tuning));
    try {
      execFileSync(render, [trackFile, join(repo, 'native/assets/samples'), wavFile, String(RATE), '--tail', String(c.options.tail), ...(!c.limiter ? ['--dry'] : []), '--sound-of-track', ...(c.options.tuning ? ['--tuning', tuningFile] : [])], { encoding: 'utf8', stdio: 'pipe' });
    } catch (error) { // btg_render says why on stdout (also on its legitimate exit 1 for a silent render)
      throw new Error(`btg_render: ${[error.stdout, error.stderr].filter(Boolean).join(' ').trim() || error.message}`);
    }
    return readWav(wavFile);
  } finally {
    rmSync(temp, { recursive: true, force: true });
  }
}

// --- figures ---
// in place, radix 2
function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) {
    let bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; }
  }
  for (let len = 2; len <= n; len <<= 1) {
    const wr = Math.cos(-2 * Math.PI / len), wi = Math.sin(-2 * Math.PI / len), half = len / 2;
    for (let i = 0; i < n; i += len) {
      let cr = 1, ci = 0;
      for (let k = 0; k < half; k++) {
        const a = i + k, b = a + half;
        const tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
        [cr, ci] = [cr * wr - ci * wi, cr * wi + ci * wr];
      }
    }
  }
}

// Power in the eight octave bands (both channels summed) and in the full band.
// One FFT of the whole signal: left in the real part, right in the imaginary part; |XL|^2 + |XR|^2 = (|Z[k]|^2 + |Z[N-k]|^2) / 2.
function bandPower(x) {
  const frames = x.length / 2;
  let n = 1;
  while (n < frames) n <<= 1;
  const re = new Float64Array(n), im = new Float64Array(n);
  for (let i = 0; i < frames; i++) { re[i] = x[2 * i]; im[i] = x[2 * i + 1]; }
  fft(re, im);
  const bands = BANDS.map(() => 0);
  let total = 0;
  for (let k = 0; k <= n / 2; k++) {
    const m = (n - k) % n, p = (re[k] ** 2 + im[k] ** 2 + re[m] ** 2 + im[m] ** 2) / 2, hz = k * RATE / n;
    total += p;
    const band = BANDS.findIndex((c) => hz >= c / Math.SQRT2 && hz < c * Math.SQRT2);
    if (band >= 0) bands[band] += p;
  }
  return { bands, total };
}

const meanSquare = (x) => x.reduce((s, v) => s + v * v, 0) / x.length;
const power = (x, channel) => { let s = 0; for (let i = channel; i < x.length; i += 2) s += x[i] * x[i]; return s / (x.length / 2); };
const peakOf = (x) => { let m = 0; for (let i = 0; i < x.length; i++) m = Math.max(m, Math.abs(x[i])); return m; }; // a NaN stays NaN
const peakDb = (x) => 20 * Math.log10(Math.max(peakOf(x), 1e-15)); // Math.max keeps the NaN

function envelope(x) {
  const size = Math.round(WINDOW * RATE) * 2, out = [];
  for (let i = 0; i + size <= x.length; i += size) out.push(round(db(meanSquare(x.subarray(i, i + size)))));
  return out;
}

// What is frozen (see the head).
function figures(x) {
  const [l, r] = [power(x, 0), power(x, 1)];
  let ll = 0, rr = 0, lr = 0;
  for (let i = 0; i < x.length; i += 2) { ll += x[i] * x[i]; rr += x[i + 1] * x[i + 1]; lr += x[i] * x[i + 1]; }
  const silent = l < SILENT || r < SILENT, { bands, total } = bandPower(x);
  return {
    frames: x.length / 2, level: round(db(meanSquare(x))), balance: silent ? null : round(db(r) - db(l)), peak: round(peakDb(x)),
    stereo: silent ? null : round(lr / Math.sqrt(ll * rr), 6), bands: bands.map((p) => round(db(p / total))), envelope: envelope(x),
  };
}

// Every figure outside its tolerance (frozen, found, difference) and the largest difference seen per kind of figure.
// peakBelow is the case's own bound: not a comparison, judged as it is.
function compare(frozen, found, peakBelow = null) {
  const bad = [], max = {};
  const test = (group, label, a, b) => {
    const d = (a === null) !== (b === null) ? NaN : a === null ? 0 : b - a; // a figure that is null on one side only is a difference
    if (Number.isFinite(d)) max[group] = Math.max(max[group] ?? 0, Math.abs(d));
    if (!(Math.abs(d) <= TOLERANCE[group])) bad.push({ group, label, frozen: a, found: b, diff: d }); // a NaN fails on its own
  };
  for (const group of ['frames', 'level', 'balance', 'peak', 'stereo']) test(group, group, frozen[group], found[group]);
  // a frozen figure of another length than the render's (cut short, or too long) must not pass on what is left
  if (frozen.bands.length !== BANDS.length) bad.push({ group: 'bands', label: 'number of bands', frozen: frozen.bands.length, found: BANDS.length, diff: BANDS.length - frozen.bands.length });
  if (frozen.envelope.length !== found.envelope.length) bad.push({ group: 'envelope', label: 'number of envelope windows', frozen: frozen.envelope.length, found: found.envelope.length, diff: found.envelope.length - frozen.envelope.length });
  frozen.bands.slice(0, BANDS.length).forEach((a, i) => { if (!(a < UNJUDGED_DB && found.bands[i] < UNJUDGED_DB)) test('bands', `band ${BANDS[i]} Hz`, a, found.bands[i]); });
  const windows = Math.min(frozen.envelope.length, found.envelope.length);
  for (let i = 0; i < windows; i++) {
    const [a, b] = [frozen.envelope[i], found.envelope[i]];
    if (!(a < UNJUDGED_WINDOW_DB && b < UNJUDGED_WINDOW_DB)) test('envelope', `envelope window ${i} (${(i * WINDOW).toFixed(2)} s)`, a, b);
  }
  const above = peakBelow !== null && !(found.peak < peakBelow); // a NaN fails
  const failed = Object.fromEntries([...Object.keys(TOLERANCE), 'peakBelow'].map((g) => [g, bad.some((x) => x.group === g) || (g === 'peakBelow' && above)]));
  return { bad, max, failed, peakBelow, found, pass: !Object.values(failed).some(Boolean) };
}

const SHOWN = 3; // lines of one kind of figure a failing case prints
function line(name, m) {
  const largest = Object.entries(m.max).map(([g, d]) => `${g} ${g === 'frames' ? d : d.toFixed(4)}`).join(', ');
  let text = `${name}  ${m.found.frames} frames  ${m.pass ? 'PASS' : 'FAIL'}  largest difference: ${largest}`;
  if (m.peakBelow !== null) text += m.failed.peakBelow ? `\n    PEAK ${signed(m.found.peak)} dBFS NOT BELOW ${m.peakBelow}` : `  (peak below ${m.peakBelow})`;
  const shown = {};
  for (const x of m.bad) {
    shown[x.group] = (shown[x.group] ?? 0) + 1;
    if (shown[x.group] <= SHOWN) text += `\n    ${x.label}: frozen ${x.frozen}, found ${x.found}, difference ${Number.isFinite(x.diff) ? signed(x.diff) : x.diff}`;
  }
  for (const [g, n] of Object.entries(shown)) if (n > SHOWN) text += `\n    ... and ${n - SHOWN} more ${g} figures outside their tolerance`;
  return text;
}

// --- cases ---
const frozenText = (frozen) => `{\n${Object.entries(frozen).map(([name, f]) => ` ${JSON.stringify(name)}: ${JSON.stringify(f)}`).join(',\n')}\n}\n`;
const worse = (all, max) => { for (const [g, d] of Object.entries(max)) all[g] = Math.max(all[g] ?? 0, d); };

// Renders and (frozen given) compares one case after the other; a case that cannot render, or has no frozen figures, prints FAILED and counts as failed.
// frozen null: only the figures are made. With freeze, a frozen file is compared the same way, but a case it has no figures for prints NEW and a frozen
// case that is not in the file prints GONE: both are what a freeze is for, not failures. Returns { results: [{ name, figures, peakBelow, m?, error? }], orphans }.
function runCases(raw, baseDir, frozen, freeze = false) {
  const results = [], seen = new Set();
  for (const [i, entry] of raw.entries()) {
    const name = entry?.name ?? `case-${i}`;
    try {
      if (seen.has(name)) throw new Error('two cases of this name');
      seen.add(name);
      const c = prepareCase(entry, baseDir), found = figures(renderCase(c));
      if (!frozen) { results.push({ name, figures: found, peakBelow: c.peakBelow }); continue; }
      if (!frozen[name] && freeze) { console.log(`${name}  ${found.frames} frames  NEW: no frozen figures yet`); results.push({ name, figures: found, peakBelow: c.peakBelow }); continue; }
      if (!frozen[name]) throw new Error('no frozen figures (--freeze)');
      const m = compare(frozen[name], found, c.peakBelow);
      console.log(line(name, m));
      results.push({ name, figures: found, peakBelow: c.peakBelow, m });
    } catch (error) {
      const reason = String(error?.message ?? error).replace(/\s+/g, ' ').slice(0, 400);
      console.log(`${name}  FAILED: ${reason}  FAIL`);
      results.push({ name, error: reason });
    }
  }
  const orphans = Object.keys(frozen ?? {}).filter((name) => !seen.has(name));
  for (const name of orphans) console.log(freeze ? `${name}  GONE: frozen figures for a case that is not in the file (dropped)` : `${name}  FAILED: frozen figures for a case that is not in the file  FAIL`);
  return { results, orphans };
}

// Why --freeze must not write a case, or '': a figure that is not a finite number (balance and stereo are null for a silent channel), or a peak that is not below its bound.
function refusal({ name, figures: f, peakBelow }) {
  const nan = [['frames', f.frames], ['level', f.level], ['peak', f.peak], ['balance', f.balance ?? 0], ['stereo', f.stereo ?? 0]]
    .concat(f.bands.map((v, i) => [`band ${BANDS[i]} Hz`, v]), f.envelope.map((v, i) => [`envelope window ${i}`, v])).filter(([, v]) => !Number.isFinite(v)).map(([g]) => g);
  if (nan.length) return `${name}  REFUSED: not a finite number in ${nan.slice(0, 3).join(', ')}${nan.length > 3 ? ` and ${nan.length - 3} more` : ''}`;
  if (peakBelow !== null && !(f.peak < peakBelow)) return `${name}  REFUSED: peak ${signed(f.peak)} dBFS is not below its peakBelow ${peakBelow}`;
  return '';
}

// A JSON file, or a line that names it and says why not (undefined): a file that is not JSON fails its own file, not the run.
function readJson(file) {
  try { return JSON.parse(readFileSync(file, 'utf8')); } catch (error) { console.log(`${file}: cannot be read as JSON (${String(error.message).slice(0, 200)})  FAIL`); return undefined; }
}

// One case file: compares it with its frozen file (or writes that, with freeze: after comparing, if there is one). Returns { ok, max, results }.
function runFile(file, freeze, goldenDir = GOLDEN) {
  const started = Date.now();
  const golden = join(goldenDir, basename(file));
  console.log(`== ${basename(file)}`);
  const raw = readJson(resolve(file));
  if (raw === undefined) return { ok: false, max: {} };
  if (!Array.isArray(raw) || raw.length === 0) { console.log(`${file}: no cases, nothing was checked  FAIL`); return { ok: false, max: {} }; } // a gate must not pass on nothing
  let frozen = freeze ? null : {};
  if (existsSync(golden)) {
    frozen = readJson(golden);
    if (frozen === undefined) return { ok: false, max: {} };
    if (frozen === null || typeof frozen !== 'object' || Array.isArray(frozen)) { console.log(`${golden}: not a frozen file  FAIL`); return { ok: false, max: {} }; }
  }
  const { results, orphans } = runCases(raw, dirname(resolve(file)), frozen, freeze);
  const max = {};
  results.forEach((r) => r.m && worse(max, r.m.max));
  let ok = results.every((r) => (freeze ? r.figures : r.m?.pass)) && (freeze || orphans.length === 0);
  if (freeze && ok) {
    const refused = results.map(refusal).filter(Boolean);
    refused.forEach((text) => console.log(text));
    ok = refused.length === 0;
    if (!ok) console.log(`${basename(file)}: nothing written`);
  }
  if (freeze && ok) {
    mkdirSync(goldenDir, { recursive: true });
    writeFileSync(golden, frozenText(Object.fromEntries(results.map((r) => [r.name, r.figures]))));
    console.log(`frozen ${results.length} cases -> ${golden}`);
  }
  console.log(`${basename(file)}: ${freeze ? (ok ? results.length : 0) : results.filter((r) => r.m?.pass).length} of ${results.length} ${freeze ? 'frozen' : 'passed'}, ${((Date.now() - started) / 1000).toFixed(1)} s`);
  return { ok, max, results };
}

// --- self check: the measuring has to see a quieter bass, a dull or bright top end, a delay, a mono mix ... ---
function tilt(x, hz, gainDb) { // RBJ high shelf, slope 1
  const A = 10 ** (gainDb / 40), w = 2 * Math.PI * hz / RATE, cos = Math.cos(w), alpha = Math.sin(w) / 2 * Math.SQRT2, s = 2 * Math.sqrt(A) * alpha;
  const a0 = (A + 1) - (A - 1) * cos + s;
  const b = [A * ((A + 1) + (A - 1) * cos + s), -2 * A * ((A - 1) + (A + 1) * cos), A * ((A + 1) + (A - 1) * cos - s)].map((v) => v / a0);
  const a = [2 * ((A - 1) - (A + 1) * cos) / a0, ((A + 1) - (A - 1) * cos - s) / a0];
  const out = new Float32Array(x.length);
  for (let c = 0; c < 2; c++) {
    let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (let i = c; i < x.length; i += 2) {
      const y = b[0] * x[i] + b[1] * x1 + b[2] * x2 - a[0] * y1 - a[1] * y2;
      [x2, x1, y2, y1] = [x1, x[i], y1, y]; out[i] = y;
    }
  }
  return out;
}

function selfCheck(out) {
  const funk = { name: 'selfcheck-funk', track: join(repo, 'native/core/tests/track-funk.json'), dry: true };
  const c = prepareCase(funk, repo), native = renderCase(c), ref = figures(native);
  let top = 0, topAt = 0; // the largest sample, raised by 1.5 dB: only the peak notices
  native.forEach((v, i) => { if (Math.abs(v) > top) { top = Math.abs(v); topAt = i; } });
  const only = (m, ...groups) => m.failed && Object.entries(m.failed).every(([g, f]) => f === groups.includes(g));
  const checks = [
    ['as it is', native, 'must PASS with every difference 0', (m) => m.pass && Object.values(m.max).every((d) => d === 0)],
    ['2 dB quieter', native.map((v) => v * 10 ** (-2 / 20)), 'must FAIL on level', (m) => m.failed.level],
    ['+3 dB above 2 kHz', tilt(native, 2000, 3), 'must FAIL on bands', (m) => m.failed.bands],
    ['1 s short', native.subarray(0, native.length - 2 * RATE), 'must FAIL on frames', (m) => m.failed.frames],
    ['left -2 dB, right +2 dB', native.map((v, i) => v * 10 ** ((i % 2 ? 2 : -2) / 20)), 'must FAIL on balance', (m) => m.failed.balance],
    ['with a NaN', native.map((v, i) => (i === 1000 ? NaN : v)), 'must FAIL on level, balance and bands', (m) => m.failed.level && m.failed.balance && m.failed.bands],
    ['peak +1.5 dB (its largest sample)', native.map((v, i) => (i === topAt ? v * 10 ** (1.5 / 20) : v)), 'must FAIL on peak', (m) => m.failed.peak],
    ['100 ms late (same level, same bands)', Float32Array.from({ length: native.length }, (_, i) => native[i - 2 * Math.round(0.1 * RATE)] ?? 0), 'must FAIL on envelope', (m) => m.failed.envelope],
    ['mono (left in both channels)', native.map((v, i) => native[i & ~1]), 'must FAIL on stereo', (m) => m.failed.stereo],
    ['peak 0.1 dB above its bound (peakBelow)', native, 'must FAIL on peakBelow only', (m) => only(m, 'peakBelow'), peakDb(native) - 0.1],
    ['peak 0.1 dB below its bound (peakBelow)', native, 'must PASS', (m) => m.pass && m.peakBelow !== null, peakDb(native) + 0.1],
    ['frozen envelope cut by 5 windows', native, 'must FAIL on envelope', (m) => m.failed.envelope, null, { ...ref, envelope: ref.envelope.slice(0, -5) }],
    ['frozen figures with 7 bands', native, 'must FAIL on bands', (m) => m.failed.bands, null, { ...ref, bands: ref.bands.slice(0, 7) }],
  ];
  let ok = true;
  for (const [what, samples, want, good, peakBelow = null, frozen = ref] of checks) {
    const m = compare(frozen, figures(samples), peakBelow);
    console.log(line(`${c.name} (${what})`, m));
    console.log(`  ${good(m) ? 'ok' : 'WRONG'}: ${want}`);
    ok &&= good(m);
  }
  // the figures survive the frozen file's text, and a case that cannot render must not take the next one with it
  const again = JSON.parse(frozenText({ [c.name]: ref }))[c.name];
  const same = compare(again, figures(native)).pass;
  console.log(`  ${same ? 'ok' : 'WRONG'}: the frozen file's text gives the figures back exactly`);
  ok &&= same;
  console.log('two cases, the first cannot render, and one frozen case that is not in the list:');
  const broken = join(out, 'selfcheck-broken.json');
  writeFileSync(broken, '{ "not": "a track" }');
  const run = runCases([{ name: 'selfcheck-broken', track: broken }, funk, { ...funk, name: 'selfcheck-new' }], repo, { 'selfcheck-funk': ref, 'selfcheck-gone': ref });
  const caught = run.results[0].error && run.results[1].m?.pass && /no frozen/.test(run.results[2].error ?? '') && run.orphans.join() === 'selfcheck-gone';
  console.log(`  ${caught ? 'ok' : 'WRONG'}: must print FAILED for the first, compare the second, FAIL the third (no frozen figures) and the frozen one with no case`);
  ok &&= !!caught;
  // a case's tuning reaches the render: the bass alone, its voice's level 4 -> 2 is -6.02 dB, within 0.1
  const bassTrack = JSON.parse(readFileSync(join(repo, 'native/core/tests/track-funk.json'), 'utf8'));
  bassTrack.layers.drums = false;
  const bass = (name, tuning) => renderCase(prepareCase({ name, track: bassTrack, dry: true, tuning }, repo));
  const drop = db(meanSquare(bass('selfcheck-bass-tuned', { 'bass/sample/finger': { level: 2 } }))) - db(meanSquare(bass('selfcheck-bass', undefined)));
  const reaches = Math.abs(drop + 6.02) <= 0.1;
  console.log(`native level with the tuning minus without: ${signed(drop)} dB (expected -6.02)\n  ${reaches ? 'ok' : 'WRONG'}: tuning must reach the render: the bass is 6.02 dB quieter`);
  // an empty set of cases is no pass: the run exits 1 and says so
  const empty = join(out, 'selfcheck-empty.json');
  writeFileSync(empty, '[]');
  const none = spawnSync(process.execPath, [fileURLToPath(import.meta.url), empty], { encoding: 'utf8' });
  const noCases = none.status === 1 && /no cases/.test(none.stdout);
  console.log(`an empty set of cases: exit ${none.status}, "${none.stdout.trim()}"\n  ${noCases ? 'ok' : 'WRONG'}: must exit 1 and say there were no cases`);
  // --freeze compares before it writes, and refuses what must not be frozen; here in folders of this check's own, never the repository's frozen files
  const said = (fn) => { const log = console.log, lines = []; console.log = (...a) => lines.push(a.join(' ')); try { return { value: fn(), text: lines.join('\n') }; } finally { console.log = log; } };
  const cases = join(out, 'freeze-cases'), golden = join(out, 'freeze-golden'), file = join(cases, 'f.json'), frozenFile = join(golden, 'f.json');
  mkdirSync(cases); mkdirSync(golden);
  const writeCases = (list) => writeFileSync(file, JSON.stringify(list));
  const freezeCase = { name: 'selfcheck-funk', track: funk.track, dry: true };
  let freezeOk = true;
  const verdict = (good, want) => { console.log(`  ${good ? 'ok' : 'WRONG'}: ${want}`); freezeOk &&= !!good; };
  console.log('--freeze with no frozen file, then with a changed sound (bass 6 dB quieter), then refused:');
  writeCases([freezeCase]);
  verdict(runFile(file, true, golden).ok && existsSync(frozenFile), 'must write the frozen file of a case file that had none');
  const kept = readFileSync(frozenFile, 'utf8');
  writeCases([{ ...freezeCase, tuning: { 'bass/sample/finger': { level: 2 } } }, { ...freezeCase, name: 'selfcheck-new' }]);
  const moved = runFile(file, true, golden);
  verdict(moved.ok && moved.results[0].m?.failed.level === true && moved.results[0].m.failed.bands === true && moved.results[1].m === undefined && moved.results[1].figures, 'must compare first (the changed case FAILs on level and bands, the new one has no comparison), write all the same');
  verdict(readFileSync(frozenFile, 'utf8') !== kept && Object.keys(JSON.parse(readFileSync(frozenFile, 'utf8'))).join() === 'selfcheck-funk,selfcheck-new', 'must have written the new figures and the new case');
  const frozenNow = readFileSync(frozenFile, 'utf8');
  writeCases([{ ...freezeCase, peakBelow: peakDb(native) - 0.1 }]);
  const refused = said(() => runFile(file, true, golden));
  verdict(!refused.value.ok && readFileSync(frozenFile, 'utf8') === frozenNow && /selfcheck-funk  REFUSED: peak .* is not below its peakBelow/.test(refused.text), 'must refuse a peak that is not below its peakBelow, name the case, and write nothing');
  const notFinite = refusal({ name: 'selfcheck-nan', figures: figures(native.map((v, i) => (i === 1000 ? NaN : v))), peakBelow: null });
  verdict(/^selfcheck-nan  REFUSED: not a finite number in .*level/.test(notFinite) && refusal({ name: 'x', figures: ref, peakBelow: null }) === '', 'must refuse figures with a NaN, and none that are finite');
  console.log('a frozen file and a case file that are not JSON, and no case file at all:');
  writeCases([freezeCase]);
  writeFileSync(frozenFile, '{ "selfcheck-funk": ');
  const badFrozen = said(() => runFile(file, false, golden));
  verdict(!badFrozen.value.ok && badFrozen.text.includes(frozenFile) && /FAIL/.test(badFrozen.text), 'must name the frozen file with FAIL and count it as failed, not throw');
  writeFileSync(file, '[ { "name"');
  const badCases = said(() => runFile(file, false, golden));
  verdict(!badCases.value.ok && badCases.text.includes(file) && /FAIL/.test(badCases.text), 'must name the case file with FAIL and count it as failed, not throw');
  const noFiles = said(() => runAll([], false, join(out, 'no-such-folder'), golden));
  verdict(!noFiles.value && /no case files/.test(noFiles.text), 'must fail with "no case files" when there is none');
  return ok && reaches && noCases && freezeOk;
}

// --- main ---
// The case files given, or all of casesDir; each against its frozen file in goldenDir. Returns whether everything passed (was written, with freeze).
function runAll(files, freeze, casesDir = CASES, goldenDir = GOLDEN) {
  const all = files.length === 0, list = all ? (existsSync(casesDir) ? readdirSync(casesDir) : []).filter((n) => n.endsWith('.json')).sort().map((n) => join(casesDir, n)) : files;
  const started = Date.now(), max = {};
  let ok = list.length > 0;
  if (!ok) console.log(`${casesDir}: no case files, nothing was checked  FAIL`); // a gate must not pass on nothing
  for (const file of list) {
    const r = runFile(file, freeze, goldenDir);
    ok &&= r.ok;
    worse(max, r.max);
  }
  if (all && !freeze && existsSync(goldenDir)) {
    for (const n of readdirSync(goldenDir).filter((n) => n.endsWith('.json') && !existsSync(join(casesDir, n)))) { console.log(`${n}: frozen figures of a case file that is not there  FAIL`); ok = false; }
  }
  console.log(`${freeze ? 'freeze' : 'comparison'} of ${list.length} files: ${ok ? 'OK' : 'FAILED'}, ${((Date.now() - started) / 1000).toFixed(1)} s${freeze ? '' : `, largest differences: ${Object.entries(max).map(([g, d]) => `${g} ${g === 'frames' ? d : d.toFixed(4)}`).join(', ')}`}`);
  return ok;
}

const args = process.argv.slice(2);
const options = args.filter((a) => a.startsWith('--')), files = args.filter((a) => !a.startsWith('--'));
const self = options.includes('--self-check'), freeze = options.includes('--freeze');
if (options.some((o) => !['--self-check', '--freeze'].includes(o)) || (self && (freeze || files.length))) {
  console.log('usage: sound-compare.mjs [--freeze] [cases.json ...] | --self-check');
  process.exit(2);
}

if (self) {
  const out = mkdtempSync(join(tmpdir(), 'btg-selfcheck-'));
  try { process.exitCode = selfCheck(out) ? 0 : 1; } finally { rmSync(out, { recursive: true, force: true }); }
} else {
  process.exitCode = runAll(files, freeze) ? 0 : 1;
}
