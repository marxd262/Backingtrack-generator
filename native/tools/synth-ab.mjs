// Listening pairs for the Model D synth's factory presets (docs/superpowers/plans/2026-12-20-synth-model-d.md, Task 7): per preset the same line
// twice, first on the sampled voice it would replace (bass: finger, lead: guitar), then on the preset, at the same level (native/tools/synth-levels.mjs
// set it). Bass on a Funk song, lead on a Psych song (variant 17, 32 bars, as native/tools/style-ab.mjs makes them), only that layer on, dry.
//   node native/tools/synth-ab.mjs [<folder>]   (default: .superpowers/synth-ab in the repository, with its page index.html)
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { tmpdir } from 'node:os';
import { trackFor } from './style-ab.mjs';
import { tuningValues } from './synth-levels.mjs';
import { writeAbPage } from './ab-page.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const BIN = join(repo, 'native/build/core/Release');
const out = resolve(process.argv[2] ?? join(repo, '.superpowers/synth-ab'));
const { values: specs, presets } = JSON.parse(readFileSync(join(repo, 'native/core/data/sound.json'), 'utf8')).synth;
const work = join(tmpdir(), 'btg-synth-ab');
mkdirSync(work, { recursive: true });
mkdirSync(out, { recursive: true });
const songs = { bass: trackFor(BIN, work, 'funk'), lead: trackFor(BIN, work, 'psych') };
const render = (layer, voice, tuning, wav) => {
  const track = structuredClone(songs[layer]);
  track.voices = { ...track.voices, [layer]: voice };
  track.layers = Object.fromEntries(Object.keys(track.layers).map((l) => [l, l === layer]));
  if (layer === 'lead') track.jobs = { ...track.jobs, lead: 'melody' };
  const file = join(work, 'track.json'), tuningFile = join(work, 'tuning.json');
  writeFileSync(file, JSON.stringify(track));
  writeFileSync(tuningFile, JSON.stringify(tuning));
  const ran = spawnSync(join(BIN, 'btg_render.exe'), [file, join(repo, 'native/assets/samples'), wav, '48000', '--dry', '--layers', '--tuning', tuningFile], { encoding: 'utf8' });
  if (ran.status !== 0) throw new Error(`btg_render ${wav}: ${ran.stdout}${ran.stderr}`);
};
for (const p of presets.filter((x) => songs[x.kind])) { // bass and lead
  const name = `${p.kind}-${p.id}`;
  render(p.kind, p.kind === 'bass' ? { id: 'sample', variant: 'finger' } : { id: 'sample', variant: 'guitar' }, {}, join(out, `${name}-vorher.wav`));
  render(p.kind, { id: 'modeld', variant: 'mono' }, { [`synth/${p.kind}`]: tuningValues(p.values, specs) }, join(out, `${name}-nachher.wav`));
  console.log(name);
}
writeFileSync(join(out, 'LIESMICH.txt'), [
  'Die Werk-Presets des Synths nach Model-D-Art, je Preset dieselbe Linie zweimal, gleich laut:',
  '  Vorher: die Sample-Stimme, die es ersetzen würde (Bass: Finger-Bass, Lead: Gitarre),',
  '  Nachher: das Preset.',
  'Bass auf einem Funk-Song, Lead auf einem Psych-Song, nur diese Schicht, ohne Hall.',
  'Gefragt: Welche Presets klingen gut, welche sollen raus oder anders klingen?',
].join('\n'));
writeAbPage(out);
console.log(`page: ${join(out, 'index.html')}`);
