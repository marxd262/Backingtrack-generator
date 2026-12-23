// How loud each voice an amp plays on reaches its amp in the app, against the level the amp presets were fitted on (docs/superpowers/specs/
// 2026-12-18-pegel-und-nam-design.md, part 1). The presets were fitted to the user's Helix renders of clips of our voices set to a DI peak of
// -6 dBFS (native/tools/amp-input.mjs); in the app a voice reaches its amp at its own level. Per voice: songs of several styles (variant 17,
// 32 bars, as native/tools/style-ab.mjs makes them) with only that layer on and an amp on it, rendered by btg_render --amp-input; the RMS and
// peak at the amp's input, against the RMS of the same voice's clip in the fitting input (sections.json beside it). The difference is the trim
// that brings the voice to the level of the fit (sound.json amps.input, dB per voice). And `level`: the RMS at the amp while the voice plays (its
// rests left out, the mean of the styles, the trim in force), from which the engine knows how much an amp adds to a guitar-like voice (amps.level); the
// guitar presets' own tables (level, gainLevels) come from btg_amp --makeup (docs/superpowers/specs/2026-12-23-schrille-amps-design.md).
//   node native/tools/amp-levels.mjs [--write] [--only <layer>] [--input <folder of gitarre-eingang.wav, bass-eingang.wav, sections.json>]
// --write: puts the levels and the presets' tables into native/core/data/sound.json, and the basses' trims (amps.input; a voice without a clip in the
// fit gets the median); after a change of the trims run it again: the level is measured behind them.
// --only: measures (and writes) that layer's voices only. Measured 2026-12-18: the basses reach their amp 3 to 6 dB hotter than the fit, the
// guitar-like voices 0 to 7 dB quieter; only the basses are trimmed (raising the guitars would drive them harder, against the user's complaint).
import { spawn, spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { availableParallelism, tmpdir } from 'node:os';
import assert from 'node:assert/strict';
import { trackFor } from './style-ab.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const BIN = join(repo, 'native/build/core/Release');
const SOUND = join(repo, 'native/core/data/sound.json');
const STYLES = ['funk', 'blues', 'rock', 'country', 'dreamy', 'reggae'];
const db = (x) => 20 * Math.log10(Math.max(x, 1e-12));
const median = (xs) => { const s = [...xs].sort((a, b) => a - b); return s.length % 2 ? s[(s.length - 1) / 2] : (s[s.length / 2 - 1] + s[s.length / 2]) / 2; };

// the RMS of a mono 24-bit WAV between two times, in dB (the fitting input: 48 kHz, 24 bit, mono, data at 44)
export function sectionRms(wav, start, seconds, rate = 48000) {
  const from = 44 + Math.round(start * rate) * 3, n = Math.round(seconds * rate);
  let sum = 0;
  for (let i = 0; i < n; i++) { const v = wav.readIntLE(from + i * 3, 3) / 8388607; sum += v * v; }
  return db(Math.sqrt(sum / n));
}

if (process.argv[2] === '--self-test') {
  const n = 48000, b = Buffer.alloc(44 + n * 3);
  for (let i = 0; i < n; i++) b.writeIntLE(Math.round(0.5 * Math.sin((2 * Math.PI * 440 * i) / 48000) * 8388607), 44 + i * 3, 3);
  assert.ok(Math.abs(sectionRms(b, 0, 1) - db(0.5 / Math.SQRT2)) < 0.01);
  assert.equal(median([3, 1, 2]), 2);
  console.log('self-test ok');
  process.exit(0);
}

const write = process.argv.includes('--write');
const onlyAt = process.argv.indexOf('--only');
const only = onlyAt > 0 ? process.argv[onlyAt + 1] : null;
const inputAt = process.argv.indexOf('--input');
const input = inputAt > 0 ? process.argv[inputAt + 1] : 'C:/dev/samples-raw/amp-renders/input';
const sections = JSON.parse(readFileSync(join(input, 'sections.json'), 'utf8'));
const fit = {}; // "layer-id-variant" -> RMS dB of its clip in the fitting input
for (const f of sections.files) {
  const wav = readFileSync(join(input, f.file));
  for (const s of f.sections) if (s.name.startsWith('material ')) fit[s.name.slice(9)] = sectionRms(wav, s.start, s.seconds - 0.3);
}

const sound = JSON.parse(readFileSync(SOUND, 'utf8'));
const presets = sound.amps.presets;
const work = join(tmpdir(), 'btg-amp-levels');
mkdirSync(work, { recursive: true });
const rows = [], jobs = [];
for (const [layer, voices] of Object.entries(sound.amps.voices)) {
  if (only && layer !== only) continue;
  const preset = presets.findIndex((p) => p.id === (layer === 'bass' ? 'basswarm' : 'clean'));
  writeFileSync(join(work, `${layer}.tuning.json`), JSON.stringify({ [`amp/${layer}`]: { preset } }));
  for (const key of voices) {
    const row = { layer, key, heard: [] };
    rows.push(row);
    for (const style of STYLES) jobs.push({ row, style });
  }
}
const run = ({ row, style }) => new Promise((done, fail) => {
  const { layer, key } = row, [, id, variant] = key.split('/');
  const dir = join(work, `${key.replaceAll('/', '-')}-${style}`);
  mkdirSync(dir, { recursive: true });
  const steps = [JSON.stringify({ action: 'setVoice', layer, id, variant })];
  if (layer === 'lead') steps.push(JSON.stringify({ action: 'setJob', layer: 'lead', job: 'melody' }));
  const track = trackFor(BIN, dir, style, 17, steps);
  for (const l of Object.keys(track.layers)) track.layers[l] = l === layer;
  const file = join(dir, 'track.json');
  writeFileSync(file, JSON.stringify(track));
  const ran = spawn(join(BIN, 'btg_render.exe'), [file, join(repo, 'native/assets/samples'), join(dir, 'out.wav'), '48000', '--dry', '--layers', '--tuning', join(work, `${layer}.tuning.json`), '--amp-input']);
  let said = '';
  ran.stdout.on('data', (d) => { said += d; });
  ran.stderr.on('data', (d) => { said += d; });
  ran.on('error', fail);
  ran.on('close', (status) => {
    if (status !== 0) return fail(new Error(`btg_render ${key} ${style}: ${said}`));
    const heard = JSON.parse(said.split('\n').find((x) => x.startsWith('amp input: ')).slice(11))[layer];
    if (heard && heard.rms > 0) row.heard.push(heard);
    rmSync(dir, { recursive: true });
    done();
  });
});
await Promise.all(Array.from({ length: Math.max(2, availableParallelism() >> 1) }, async () => { for (let job; (job = jobs.shift());) await run(job); }));
for (const row of rows) {
  const { layer, key, heard } = row, [, id, variant] = key.split('/');
  row.rms = heard.length ? db(Math.sqrt(heard.reduce((q, h) => q + h.rms ** 2, 0) / heard.length)) : NaN;
  row.peak = db(Math.max(0, ...heard.map((h) => h.peak)));
  const playing = heard.map((h) => db(h.playing));
  row.level = playing.reduce((a, b) => a + b, 0) / playing.length;
  row.clip = fit[`${layer}-${id}-${variant}`];
  const now = sound.amps.input?.[key] ?? 0; // the meter hears the trim in force: the new one is it plus what is left
  row.trim = row.clip === undefined ? undefined : now + row.clip - row.rms;
  console.log(`${key.padEnd(30)} app ${row.rms.toFixed(1)} dB RMS, peak ${row.peak.toFixed(1)} dBFS, playing ${row.level.toFixed(1)} dB (${Math.min(...playing).toFixed(1)} to ${Math.max(...playing).toFixed(1)}); trim ${row.trim === undefined ? '–' : row.trim.toFixed(1)} dB`);
}
// a voice without a clip in the fit: the median trim of its kind (guitar-like or bass)
const kindOf = (layer) => (layer === 'bass' ? 'bass' : 'guitar');
const medians = {};
for (const kind of ['guitar', 'bass']) if (rows.some((r) => kindOf(r.layer) === kind)) medians[kind] = median(rows.filter((r) => kindOf(r.layer) === kind && r.trim !== undefined && Number.isFinite(r.trim)).map((r) => r.trim));
console.log(`median trim: ${Object.entries(medians).map(([k, v]) => `${k} ${v.toFixed(1)} dB`).join(', ')}`);
const makeup = spawnSync(join(BIN, 'btg_amp.exe'), ['--makeup'], { encoding: 'utf8' });
if (makeup.status !== 0) throw new Error(`btg_amp --makeup: ${makeup.stdout}${makeup.stderr}`);
if (write) { // in the file's own layout: only the two lists and the presets' numbers change
  let text = readFileSync(SOUND, 'utf8');
  const measured = rows.filter((r) => Number.isFinite(r.rms));
  const list = (name, values) => `"${name}": {\n${Object.entries(values).map(([k, v]) => `      "${k}": ${v}`).join(',\n')}\n    }`;
  const amps = text.indexOf('"amps": {'), at = text.indexOf('    "input": {', amps), end = text.indexOf('    "tags": [', at);
  const input = { ...sound.amps.input, ...Object.fromEntries(measured.filter((r) => r.layer === 'bass').map((r) => [r.key, +(r.trim ?? medians.bass).toFixed(1)])) };
  const level = { ...sound.amps.level, ...Object.fromEntries(measured.filter((r) => r.layer !== 'bass').map((r) => [r.key, +r.level.toFixed(1)])) };
  text = `${text.slice(0, at)}    ${list('input', input)},\n    ${list('level', level)},\n${text.slice(end)}`;
  for (const [id, m] of Object.entries(JSON.parse(makeup.stdout))) {
    const row = new RegExp(`("id": "${id}",\\s+"kind": "\\w+",\\s+"gain": [-0-9.]+,\\s+)"level": [-0-9.]+,\\s+"gainLevels": \\[[-0-9.,\\s\\[\\]]*\\],(\\s+"params")`);
    assert.ok(row.test(text), `sound.json has no preset ${id} in the known layout`);
    text = text.replace(row, `$1"level": ${m.level},\n        "gainLevels": ${JSON.stringify(m.gainLevels)},$2`);
  }
  JSON.parse(text);
  writeFileSync(SOUND, text);
  console.log(`written: amps.input (basses), amps.level and the presets' levels in ${SOUND}`);
}
