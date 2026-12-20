// Listening pairs for the amps' level (docs/superpowers/specs/2026-12-18-pegel-und-nam-design.md, part 1), each the same song (variant 17, 32 bars,
// as native/tools/style-ab.mjs makes it) with the whole band and the amps the style chooses:
//   <style>-bass: the bass's amp before and after the bass voices' input trims (sound.json amps.input): the old programs against the new
//   <style>-clean: the chords' clean amp at its gain as it is ("vorher") and 6 dB lower ("nachher"), both from the new programs
// Writes the WAVs, the page of native/tools/ab-page.mjs (with ab-open.cmd) and a LIESMICH.txt.
//   node native/tools/amp-ab.mjs <folder with the old btg_session.exe and btg_render.exe> <out folder>
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { writeAbPage } from './ab-page.mjs';
import { CASES } from './style-ab.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const NEW = join(repo, 'native/build/core/Release');
const PACKS = join(repo, 'native/assets/samples');
const A = (action, fields = {}) => JSON.stringify({ action, ...fields });

// the track and the tuning the app hands its engine for this style, from btg_session in `bin` (the amps as profiles.cpp ampTuning makes them)
function songFor(bin, work, style, extra = []) {
  const c = CASES[style];
  const steps = [A('start', { variant: 17 }), A('setStyle', { style, from: 'start' }), A('setRoot', { root: c.root, from: 'start' }), A('setScale', { scale: c.scale, from: 'start' }),
    A('setFormTarget', { bars: 32 }), ...extra];
  writeFileSync(join(work, `${style}.steps.json`), JSON.stringify(steps));
  const out = join(work, `${style}.out.json`);
  const ran = spawnSync(join(bin, 'btg_session.exe'), [join(work, `${style}.steps.json`), out, '--no-events'], { encoding: 'utf8' });
  if (ran.status !== 0) throw new Error(`btg_session failed: ${ran.stdout}${ran.stderr}`);
  const records = JSON.parse(readFileSync(out, 'utf8'));
  const pick = (field) => { const v = records.filter((r) => r[field]).at(-1)[field]; return typeof v === 'string' ? JSON.parse(v) : v; };
  const state = pick('state'), track = pick('track');
  track.layers = state.track.layers; // the layers as the app plays them
  const presets = JSON.parse(readFileSync(join(repo, 'native/core/data/sound.json'), 'utf8')).amps.presets;
  const tuning = {};
  for (const [layer, a] of Object.entries(state.amps ?? {})) {
    const at = presets.findIndex((p) => p.id === a.preset);
    if (at < 0) continue;
    tuning[`amp/${layer}`] = { preset: at, gain: ((a.gain ?? 0.5) - 0.5) * 48, tone: ((a.tone ?? 0.5) - 0.5) * 24, mix: layer === 'bass' ? a.mix ?? 0.5 : 1 };
  }
  return { track, tuning, amps: state.amps };
}

function render(bin, song, wav) {
  const t = wav.replace(/\.wav$/, '.track.json'), u = wav.replace(/\.wav$/, '.tuning.json');
  writeFileSync(t, JSON.stringify(song.track));
  writeFileSync(u, JSON.stringify(song.tuning));
  const ran = spawnSync(join(bin, 'btg_render.exe'), [t, PACKS, wav, '48000', '--tuning', u, '--layers'], { encoding: 'utf8' });
  if (ran.status !== 0) throw new Error(`btg_render failed: ${ran.stdout}${ran.stderr}`);
}

const [oldBin, outDir] = process.argv.slice(2);
if (!oldBin || !outDir) { console.error('usage: node native/tools/amp-ab.mjs <old bin folder> <out folder>'); process.exit(2); }
mkdirSync(outDir, { recursive: true });
const lines = [];
for (const style of ['dreamy', 'country', 'reggae', 'rock', 'hardrock', 'psych']) {
  const before = songFor(oldBin, outDir, style), after = songFor(NEW, outDir, style);
  render(oldBin, before, join(outDir, `${style}-bass-vorher.wav`));
  render(NEW, after, join(outDir, `${style}-bass-nachher.wav`));
  lines.push(`${style}-bass: Bass-Amp ${after.amps.bass.preset}, Stimme ${after.track.voices.bass.variant}; vorher ohne, nachher mit dem Eingangsabgleich`);
  console.log(lines.at(-1));
}
for (const style of ['funk', 'reggae']) {
  const as = songFor(NEW, outDir, style), lower = songFor(NEW, outDir, style, [A('setAmpKnob', { layer: 'chords', knob: 'gain', value: 38 })]);
  render(NEW, as, join(outDir, `${style}-clean-vorher.wav`));
  render(NEW, lower, join(outDir, `${style}-clean-nachher.wav`));
  lines.push(`${style}-clean: Akkord-Amp ${as.amps.chords.preset}, Stimme ${as.track.voices.chords.variant}; vorher Gain wie heute, nachher 6 dB weniger`);
  console.log(lines.at(-1));
}
writeFileSync(join(outDir, 'LIESMICH.txt'), `Je Stil derselbe Song (Variante 17, 32 Takte), ganze Band.\n\n${lines.join('\n')}\n`);
writeAbPage(outDir);
