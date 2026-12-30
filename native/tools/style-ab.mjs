// Before/after pairs of the generator, one song per style: the same session actions (start with a variant, style, key, a short form) run
// through btg_session of two builds, and each track rendered by btg_render of the same build. Writes <style>-vorher.wav and
// <style>-nachher.wav, the page of native/tools/ab-page.mjs and a LIESMICH.txt into the folder.
//   node native/tools/style-ab.mjs <folder with the old btg_session.exe and btg_render.exe> <out folder> [style ...]
// The new build is native/build/core/Release. Keep a copy of that folder before a change of the generator: it is the "before".
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { writeAbPage } from './ab-page.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const NEW = join(repo, 'native/build/core/Release');
const PACKS = join(repo, 'native/assets/samples');
// a key that suits each style (most real backing tracks of the study are minor), and one variant for all
export const CASES = {
  funk: { root: 'E', scale: 'dorian' }, psych: { root: 'E', scale: 'minor' }, dreamy: { root: 'A', scale: 'minor' },
  blues: { root: 'A', scale: 'blues' }, rock: { root: 'E', scale: 'minor' }, hardrock: { root: 'E', scale: 'minor' },
  reggae: { root: 'A', scale: 'minor' }, country: { root: 'G', scale: 'major' }, poppunk: { root: 'D', scale: 'major' },
  synthwave: { root: 'A', scale: 'minor' }, ballad: { root: 'A', scale: 'minor' }, lofi: { root: 'A', scale: 'minor' }, metal: { root: 'E', scale: 'minor' }, jazz: { root: 'C', scale: 'major' },
};
const A = (action, fields = {}) => JSON.stringify({ action, ...fields });

// The track the app would play after these actions, from btg_session in `bin`; `extra`: more actions (texts as A gives them) after the fixed ones.
export function trackFor(bin, work, style, variant = 17, extra = []) {
  const c = CASES[style];
  const steps = [A('start', { variant }), A('setStyle', { style, from: 'start' }), A('setRoot', { root: c.root, from: 'start' }), A('setScale', { scale: c.scale, from: 'start' }),
    A('setFormTarget', { bars: 32 }), ...extra];
  writeFileSync(join(work, `${style}.steps.json`), JSON.stringify(steps));
  const out = join(work, `${style}.out.json`);
  const ran = spawnSync(join(bin, 'btg_session.exe'), [join(work, `${style}.steps.json`), out], { encoding: 'utf8' });
  if (ran.status !== 0) throw new Error(`btg_session failed: ${ran.stdout}${ran.stderr}`);
  const t = JSON.parse(readFileSync(out, 'utf8')).filter((r) => r.track).at(-1).track;
  return typeof t === 'string' ? JSON.parse(t) : t;
}

export function render(bin, track, wav) {
  const file = wav.replace(/\.wav$/, '.track.json');
  writeFileSync(file, JSON.stringify(track));
  const ran = spawnSync(join(bin, 'btg_render.exe'), [file, PACKS, wav], { encoding: 'utf8' });
  if (ran.status !== 0) throw new Error(`btg_render failed: ${ran.stdout}${ran.stderr}`);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const [oldBin, outDir, ...only] = process.argv.slice(2);
  if (!oldBin || !outDir) { console.error('usage: node native/tools/style-ab.mjs <old bin folder> <out folder> [style ...]'); process.exit(2); }
  mkdirSync(outDir, { recursive: true });
  const lines = [];
  for (const style of only.length ? only : Object.keys(CASES)) {
    const before = trackFor(oldBin, outDir, style), after = trackFor(NEW, outDir, style);
    render(oldBin, before, join(outDir, `${style}-vorher.wav`));
    render(NEW, after, join(outDir, `${style}-nachher.wav`));
    const chords = (t) => t.bars.map((b) => `${b.chord.root}${b.chord.quality === 'maj' ? '' : b.chord.quality}${b.beats !== Number(t.meter[0]) ? `(${b.beats})` : ''}`).join(' ');
    lines.push(`${style}: ${CASES[style].root} ${CASES[style].scale}, ${before.bpm} -> ${after.bpm} bpm; vorher ${chords(before)}; nachher ${chords(after)}`);
    console.log(lines.at(-1));
  }
  writeFileSync(join(outDir, 'LIESMICH.txt'), `Je Stil derselbe Song (Variante 17, 32 Takte) vor und nach der Änderung am Generator.\n\n${lines.join('\n')}\n`);
  writeAbPage(outDir);
}
