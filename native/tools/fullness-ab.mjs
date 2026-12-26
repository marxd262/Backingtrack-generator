// Listening pairs for the fullness of the chords (docs/superpowers/specs/2026-12-12-akkordfuelle-design.md): per style the same song (variant 17,
// 32 bars, as native/tools/style-ab.mjs makes it) with a guitar on the chords (the ballad its electric piano, reggae an organ), the middle ("vorher", 50 %) against the left end ("<style>-links",
// 0 %) and against the right end ("<style>-rechts", 100 %), from the build in native/build/core/Release. Writes the WAVs, the page of
// native/tools/ab-page.mjs (with ab-open.cmd) and a LIESMICH.txt. Stops with the pair's name when both takes are the same bytes: there the knob does nothing.
//   node native/tools/fullness-ab.mjs <out folder> [style ...]
import { copyFileSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { writeAbPage } from './ab-page.mjs';
import { CASES, render, trackFor } from './style-ab.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const BIN = join(repo, 'native/build/core/Release');
const ENDS = { links: 0, rechts: 100 };
const A = (action, fields = {}) => JSON.stringify({ action, ...fields });
const voice = (id, variant) => A('setVoice', { layer: 'chords', id, variant });
const GUITAR = voice('sample', 'guitar');
const VOICES = { funk: GUITAR, country: GUITAR, rock: GUITAR, blues: GUITAR, dreamy: voice('sample', 'cp80'), reggae: voice('organ', 'jazz') };
const fullness = (value) => A('setRhythmKnob', { knob: 'fullness', value });

const [outDir, ...only] = process.argv.slice(2);
if (!outDir) { console.error('usage: node native/tools/fullness-ab.mjs <out folder> [style ...]'); process.exit(2); }
mkdirSync(outDir, { recursive: true });
const wav = (style, end, take) => join(outDir, `${style}-${end}-${take}.wav`);
const lines = [];
for (const style of only.length ? only : Object.keys(VOICES)) {
  const middle = trackFor(BIN, outDir, style, 17, [VOICES[style], fullness(50)]); // not the style's start value
  render(BIN, middle, wav(style, 'links', 'vorher'));
  copyFileSync(wav(style, 'links', 'vorher'), wav(style, 'rechts', 'vorher'));
  for (const [end, value] of Object.entries(ENDS)) {
    render(BIN, trackFor(BIN, outDir, style, 17, [VOICES[style], fullness(value)]), wav(style, end, 'nachher'));
    if (readFileSync(wav(style, end, 'vorher')).equals(readFileSync(wav(style, end, 'nachher')))) throw new Error(`${style}-${end}: the fullness changes nothing`);
  }
  const chords = middle.bars.map((b) => `${b.chord.root}${b.chord.quality === 'maj' ? '' : b.chord.quality}`).join(' ');
  lines.push(`${style}: ${CASES[style].root} ${CASES[style].scale}, ${middle.bpm} bpm; ${chords}`);
  console.log(lines.at(-1));
}
writeFileSync(join(outDir, 'LIESMICH.txt'), `Je Stil derselbe Song (Variante 17, 32 Takte) mit einer Gitarre auf der Akkordspur (Ballade: E-Piano, Reggae: Orgel). Vorher: Fülle 50 %. Nachher: „links“ 0 %, „rechts“ 100 %.\n\n${lines.join('\n')}\n`);
writeAbPage(outDir);
