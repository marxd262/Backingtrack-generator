// Downloads the model files the app uses into native/models (not in the repository), checked by SHA-256.
//   node native/tools/get-models.mjs
// Beat This! (Foscarin, Schlüter, Widmer, ISMIR 2024): code and weights MIT. The ONNX file is the conversion of the
// "final0" checkpoint published in mosynthkey/beat_this_cpp (MIT), pinned to a commit.
// Basic Pitch (Bittner et al., ICASSP 2022; Spotify): code and weights Apache-2.0. The ONNX file of the ICASSP 2022
// model as the repository ships it (same bytes as in the basic-pitch 0.4.0 package), pinned to a commit.
// shortcut: 83 MB; the small checkpoint converts to 10 MB and tracks our test tracks equally well. Host that one
// when the app ships.
import { createHash } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const models = [{
  file: 'beat_this.onnx',
  url: 'https://raw.githubusercontent.com/mosynthkey/beat_this_cpp/07ab790a9ec2eda8093d52d249e3ec4f0510ee72/onnx/beat_this.onnx',
  sha256: 'c5c1466e08abdb03fdeb50668a06f244b787d564c212490482231a9cfbe9ccbd',
}, {
  file: 'nmp.onnx',
  url: 'https://raw.githubusercontent.com/spotify/basic-pitch/dfb20ef559dff1792e11e022f3f0c7008c1dee6d/basic_pitch/saved_models/icassp_2022/nmp.onnx',
  sha256: '2c3c1d144bfa61ad236e92e169c13535c880469a12a047d4e73451f2c059a0ec',
}];
const dir = resolve(dirname(fileURLToPath(import.meta.url)), '../models');
mkdirSync(dir, { recursive: true });
const sha = (bytes) => createHash('sha256').update(bytes).digest('hex');
for (const model of models) {
  const target = join(dir, model.file);
  if (existsSync(target) && sha(readFileSync(target)) === model.sha256) { console.log(`${model.file}: already there`); continue; }
  const response = await fetch(model.url);
  if (!response.ok) throw new Error(`${model.url}: ${response.status}`);
  const bytes = Buffer.from(await response.arrayBuffer());
  if (sha(bytes) !== model.sha256) throw new Error(`${model.file}: checksum ${sha(bytes)}, expected ${model.sha256}`);
  writeFileSync(target, bytes);
  console.log(`${model.file}: ${(bytes.length / 1e6).toFixed(1)} MB`);
}
