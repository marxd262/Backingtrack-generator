// The frozen expectations of the guided chord choice (docs/superpowers/specs/2026-12-09-akkordauswahl-design.md, "Prüfung"): the annex
// 2026-12-09-akkordauswahl-regeln.js computes the candidates of every case, and native/core/tests/golden/guide.json keeps per case its input and the
// FNV-1a checksum (32 bits) of its canonical text. The core builds the same text from chordGuide (test_logic.cpp, block "guide").
//   node native/tools/guide-golden.mjs              writes native/core/tests/golden/guide.json
//   node native/tools/guide-golden.mjs --show <n>   prints the canonical text of case n (from 0), to compare with what the logic test prints
//   node native/tools/guide-golden.mjs --self-test  checks the form of the text on two fixed cases
// The canonical text: one line per candidate, the key's then those from outside, each in its order:
//   <pitch class> <base> <group> | <words> | <paragraphs>[ | <kinds>, only in a case without a chord before and after]
// A reason is key(name=value,...) with its values sorted by name (a reason without values its key alone), the key as the app's (guide.<key>; mode.* and
// chord.* as they are); a value that is a reason in the same form. Words and the reasons of a paragraph are joined by "+", paragraphs by "/". A tone is
// its pitch class, a chord name the pitch class of its root and the rest of the name (Am: 9m); a list's entries are joined by spaces. A kind is
// <kind>:<pitch classes of its tones>:<pitch classes of its tones outside the scale>:<paragraphs>, the kinds joined by ";". Degrees and the spelling
// of tones are left out: the core writes both itself.
import assert from 'node:assert/strict';
import { readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const music = JSON.parse(readFileSync(join(repo, 'native/core/data/music.json'), 'utf8'));
const g = {};
new Function('self', readFileSync(join(repo, 'docs/superpowers/specs/2026-12-09-akkordauswahl-regeln.js'), 'utf8'))(g);
const { Engine } = g;
const OUT = join(repo, 'native/core/tests/golden/guide.json');

const TONES = new Set(['fromRoot', 'toRoot', 'tone', 'third', 'fifth', 'tonicNote', 'root', 'tones']);
const NAMES = new Set(['from', 'to', 'name', 'tonic', 'target', 'chord']);
const appKey = (key) => (key.startsWith('mode.') || key.startsWith('chord.') ? key : `guide.${key}`);
const pc = (tone) => String(Engine.pcOf(tone));
const chord = (name) => {
  const [, root, rest] = name.match(/^([A-G][#b]*)(.*)$/);
  return pc(root) + rest;
};
const value = (name, v) => {
  if (v && typeof v === 'object' && !Array.isArray(v)) return reason(v);
  if (TONES.has(name)) return Array.isArray(v) ? v.map(pc).join(' ') : pc(v);
  if (NAMES.has(name)) return chord(v);
  throw new Error(`no canonical form for the value ${name}`);
};
const reason = (r) => appKey(r.key) + (r.params ? `(${Object.keys(r.params).sort().map((n) => `${n}=${value(n, r.params[n])}`).join(',')})` : '');
const paragraphs = (explain) => explain.map((p) => p.map(reason).join('+')).join('/');
const kind = (t) => `${t.id}:${t.tones.map(pc).join(' ')}:${t.out.map(pc).join(' ')}:${paragraphs(t.explain)}`;

// a chord of a case as the core takes it: { root, quality } of an annex candidate, or null
const asChord = (x) => (x ? { root: x.root, quality: x.q } : null);
const find = (key, c) => {
  if (!c) return null;
  const { inKey, outside } = Engine.chordsOf(key);
  return [...inKey, ...outside].find((x) => x.root === c.root && x.q === c.quality);
};
export function canonical({ key, before, after, loop }) {
  const { inKey, outside } = Engine.candidates(key, find(key, before), find(key, after), loop);
  const kinds = !before && !after;
  return [...inKey, ...outside].map((x) => `${x.pc} ${x.q} ${x.group} | ${x.words.map(reason).join('+')} | ${paragraphs(x.explain)}${kinds ? ` | ${x.types.map(kind).join(';')}` : ''}`).join('\n');
}
const fnv32 = (text) => {
  let h = 0x811c9dc5;
  for (const b of Buffer.from(text, 'utf8')) { h ^= b; h = Math.imul(h, 0x01000193) >>> 0; }
  return h.toString(16).padStart(8, '0');
};

// every root of music.json with every mode; before none and each candidate; after none (looping only), the key's first and fourth chord, each looping and not
export function cases() {
  const out = [];
  for (const root of music.roots)
    for (const mode of Object.keys(music.modes)) {
      const key = { root, mode };
      const { inKey, outside } = Engine.chordsOf(key);
      for (const before of [null, ...inKey, ...outside])
        for (const [after, loop] of [[null, true], [inKey[0], true], [inKey[0], false], [inKey[3], true], [inKey[3], false]])
          out.push({ key, before: asChord(before), after: asChord(after), loop });
    }
  return out;
}

function selfTest() {
  assert.equal(fnv32(''), '811c9dc5');
  assert.equal(fnv32('foobar'), 'bf9cf968');
  const alone = canonical({ key: { root: 'A', mode: 'minor' }, before: null, after: null, loop: true }).split('\n');
  assert.equal(alone.length, 10); // eight in the key, two from outside
  assert.equal(alone[0].split(' | ').slice(0, 3).join(' | '), '9 min home | guide.word.home | guide.role.tonic(key=guide.keyName(mode=mode.minor,root=9),name=9m)');
  assert.ok(alone[0].split(' | ')[3].startsWith('min:'), 'the first kind of Am is min');
  assert.ok(alone.every((line) => line.split(' | ').length === 4), 'a case without neighbours has the kinds');
  const e = alone.find((line) => line.startsWith('4 maj '));
  assert.ok(e.includes('dom7:4 8 11 2::guide.kind.head(kind=chord.dom7,name=47,tones=4 8 11 2)+guide.sound.dom7/guide.fits.same(chord=4)/guide.fits.dominant(tonic=9m)'), e);
  const between = canonical({ key: { root: 'A', mode: 'minor' }, before: { root: 'F', quality: 'maj' }, after: { root: 'A', quality: 'min' }, loop: true }).split('\n');
  assert.equal(between[0], '4 maj tension | guide.word.tension | guide.step.stepDown(from=5,stay=guide.stay.none,to=4)/guide.borrowed.lead(name=4,third=8,tonic=9m,tonicNote=9)/guide.next.loop(tail=guide.tail.resolves,to=9m)');
  assert.ok(between.every((line) => line.split(' | ').length === 3), 'a case with neighbours has no kinds');
  assert.equal(between.map((line) => line.split(' ').slice(0, 3).join(' ')).join(','),
    '4 maj tension,4 min tension,9 min home,0 maj home,7 maj move,2 min move,5 maj move,11 dim tension,10 maj outside,2 maj outside');
  console.log('guide-golden self-test: ok');
}

const args = process.argv.slice(2);
if (args[0] === '--self-test') selfTest();
else if (args[0] === '--show') {
  const c = cases()[Number(args[1])];
  if (!c) { console.error(`no case ${args[1]}`); process.exit(2); }
  console.log(JSON.stringify(c));
  console.log(canonical(c));
} else {
  const all = cases().map((c) => ({ ...c, sum: fnv32(canonical(c)) }));
  writeFileSync(OUT, `{ "cases": [\n${all.map((c) => JSON.stringify(c)).join(',\n')}\n] }\n`);
  console.log(`${all.length} cases written to ${OUT}`);
}
