// Listening pairs for the rhythm guitar's led shapes (docs/superpowers/specs/2026-12-10-gitarren-stimmfuehrung-design.md): per style whose guitar
// comps on the high strings the same song (variant 17, 32 bars, as native/tools/style-ab.mjs makes it) with a guitar on the chords, once with the
// job "barre" ("vorher") and once "led" ("nachher"), both from the build in native/build/core/Release. Writes <style>-vorher.wav and
// <style>-nachher.wav, the page of native/tools/ab-page.mjs (with ab-open.cmd) and a LIESMICH.txt. Stops with the style's name when both takes
// of a style are the same bytes: there "led" changes nothing.
//   node native/tools/shapes-ab.mjs <out folder>
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { writeAbPage } from './ab-page.mjs';
import { CASES, render, trackFor } from './style-ab.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const BIN = join(repo, 'native/build/core/Release');
const STYLES = ['funk', 'dreamy', 'reggae', 'country'];
const A = (action, fields = {}) => JSON.stringify({ action, ...fields });
const GUITAR = A('setVoice', { layer: 'chords', id: 'sample', variant: 'guitar' });
const LED = A('setJob', { layer: 'chords', job: 'led' });

const outDir = process.argv[2];
if (!outDir) { console.error('usage: node native/tools/shapes-ab.mjs <out folder>'); process.exit(2); }
mkdirSync(outDir, { recursive: true });
const lines = [];
for (const style of STYLES) {
  const before = trackFor(BIN, outDir, style, 17, [GUITAR]), after = trackFor(BIN, outDir, style, 17, [GUITAR, LED]);
  const wavs = [join(outDir, `${style}-vorher.wav`), join(outDir, `${style}-nachher.wav`)];
  render(BIN, before, wavs[0]);
  render(BIN, after, wavs[1]);
  if (readFileSync(wavs[0]).equals(readFileSync(wavs[1]))) throw new Error(`${style}: "led" sounds like "barre", its guitar does not comp on the high strings`);
  const chords = (t) => t.bars.map((b) => `${b.chord.root}${b.chord.quality === 'maj' ? '' : b.chord.quality}${b.beats !== Number(t.meter[0]) ? `(${b.beats})` : ''}`).join(' ');
  lines.push(`${style}: ${CASES[style].root} ${CASES[style].scale}, ${after.bpm} bpm; ${chords(after)}`);
  console.log(lines.at(-1));
}
writeFileSync(join(outDir, 'LIESMICH.txt'), `Je Stil derselbe Song (Variante 17, 32 Takte) mit einer Gitarre auf der Akkordspur: vorher mit Barré-Griffen, nachher geführt.\n\n${lines.join('\n')}\n`);
writeAbPage(outDir);
