// Writes the reference of the logic test (native/core/tests/test_logic.cpp) from the web app in the working tree (src/, read only):
//   node native/tools/export-logic.mjs <outDir>   -> <outDir>/logic-001.json, logic-002.json, ...: lists of { fn, in, out }, and
//                                                    <outDir>/logic.json: the manifest { total, chunks: [{ file, count }] } that names them in order
// One add() per function; later tasks append their functions here and in test_logic.cpp.
import { mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const outDir = process.argv[2];
if (!outDir) { console.log('usage: export-logic.mjs <outDir>'); process.exit(2); }
const src = join(resolve(dirname(fileURLToPath(import.meta.url)), '../..'), 'src');
const load = (file) => import(pathToFileURL(join(src, file)).href);
const { DEFAULT_TIMBRE, completeTimbre } = await load('core/timbre.js');
const { masterParams, drumParams, bassParams, chordParams, padParams } = await load('audio/voice-params.js');
const { fxChainParams } = await load('audio/fx-params.js');
const { modParams } = await load('audio/mod-fx.js');
const { brightnessHz } = await load('audio/voices/sample-zones.js');

const cases = [];
const add = (fn, call, inputs) => { for (const input of inputs) cases.push({ fn, in: input, out: call(input) }); };
const STEPS = [0, 0.25, 0.5, 0.75, 1];
// every field of the group at every step, the others at DEFAULT_TIMBRE
const sweep = (group) => Object.keys(DEFAULT_TIMBRE[group]).flatMap((field) => STEPS.map((v) => ({ ...DEFAULT_TIMBRE[group], [field]: v })));

// Task 16: the sound model
add('completeTimbre', completeTimbre, [{}, null, [], 'text',
  { master: { brightness: 0.2, width: 1.5, echo: -1, reverb: '0.3', roomSize: null, extra: 1 }, chords: [0.1], pad: null, nope: { a: 1 } },
  { drums: { room: 0.75 }, bass: { cutoff: 0 }, lead: { fuzz: 1 } }]);
add('masterParams', masterParams, sweep('master'));
add('drumParams', drumParams, sweep('drums'));
add('bassParams', bassParams, sweep('bass'));
add('chordParams', chordParams, sweep('chords'));
add('padParams', padParams, sweep('pad'));
add('fxChainParams', ({ timbre, layer }) => fxChainParams(timbre, layer), ['bass', 'chords', 'pad', 'lead'].flatMap((layer) =>
  ['fuzz', 'overdrive', 'distortion'].flatMap((field) => STEPS.map((v) => ({ timbre: { fuzz: 0, overdrive: 0, distortion: 0, [field]: v }, layer })))));
add('modParams', ({ timbre, bpm }) => modParams(timbre, bpm), [20, 60, 100, 120, 400].flatMap((bpm) =>
  ['vibrato', 'chorus'].flatMap((field) => STEPS.map((v) => ({ timbre: { vibrato: 0, chorus: 0, [field]: v }, bpm })))));
add('brightnessHz', brightnessHz, [...Array.from({ length: 11 }, (_, i) => i / 10), null]);

// Fix round 1 (appended, the cases above keep their places): inputs that act together or lie outside what the knobs give.
// fxChainParams: cab = mix(max), not a sum, so two and three knobs up at different values; -1, 2, null and a missing knob count as
// clamped, 1, 0 and 0. modParams: both knobs up; the bpm null, missing (the default 100) and not a number. brightnessHz: the clamp, and non-numbers.
const FX_MIXES = [{ fuzz: 0.3, overdrive: 0.7, distortion: 0 }, { fuzz: 0.02, overdrive: 0.01, distortion: 0.03 }, { fuzz: 0.9, overdrive: 0.4, distortion: 0.6 },
  { fuzz: 0.05, overdrive: 0.5, distortion: 0.2 }, { fuzz: -1, overdrive: 2, distortion: null }, { fuzz: null, overdrive: -0.5, distortion: 1.5 }, {}];
add('fxChainParams', ({ timbre, layer }) => fxChainParams(timbre, layer), ['bass', 'chords', 'pad', 'lead'].flatMap((layer) => FX_MIXES.map((timbre) => ({ timbre, layer }))));
add('modParams', ({ timbre, bpm }) => modParams(timbre, bpm), [
  ...[20, 60, 100, 120, 400].map((bpm) => ({ timbre: { vibrato: 0.3, chorus: 0.6 }, bpm })),
  ...[null, undefined, 'fast'].flatMap((bpm) => [{ timbre: { vibrato: 0.5, chorus: 0.5 }, bpm }, { timbre: { vibrato: 0, chorus: 0 }, bpm }]),
  { timbre: { vibrato: -1, chorus: 2 }, bpm: 80 }, { timbre: { vibrato: 2, chorus: null }, bpm: 80 }, { timbre: {}, bpm: 80 }]);
add('brightnessHz', brightnessHz, [-1, 2, 1e300, 0.05, 0.45, 0.49, 0.5, 0.51, 'text', NaN, Infinity]);

// Task 14: the noise of the reverb and of the room (nodes.js noiseBuffer), summarised: length, sum of squares per channel, five samples
const { noiseBuffer } = await load('audio/nodes.js');
const { createRng } = await load('core/rng.js');
const context = (sampleRate) => ({ sampleRate, createBuffer: (channels, length) => {
  const data = Array.from({ length: channels }, () => new Float32Array(length));
  return { length, numberOfChannels: channels, getChannelData: (c) => data[c] };
} });
const summary = (buffer, channels) => {
  const square = (d) => { let s = 0; for (const x of d) s += x * x; return s; };
  const at = [0, 1, 2, 1000, buffer.length - 1];
  return { length: buffer.length, sumSquares: Array.from({ length: channels }, (_, c) => square(buffer.getChannelData(c))),
    at: Object.fromEntries(at.map((i) => [i, Array.from({ length: channels }, (_, c) => buffer.getChannelData(c)[i])])) };
};
add('noiseBuffer', ({ label, seconds, channels, decay, sampleRate }) => summary(noiseBuffer(context(sampleRate), createRng(1).fork(label), seconds, channels, decay), channels),
  [44100, 48000, 96000].flatMap((sampleRate) => [{ label: 'reverb', seconds: 2, channels: 2, decay: 3, sampleRate },
    ...[0.15, 0.4, 1].map((seconds) => ({ label: 'room', seconds, channels: 2, decay: 6.9 / seconds, sampleRate }))]));

// Task 18: the layer profiles of the distortion chain, whole (the chain reads ref, distHp, toneHz and the cabinet; fxChainParams the trims)
const { LAYER_FX } = await load('audio/fx-params.js');
add('LAYER_FX', (layer) => LAYER_FX[layer], Object.keys(LAYER_FX));
// Task 18 (the two minors of Task 16): a layer without a chain throws in the web (LAYER_FX[layer] is undefined); the case's output is
// { threw: true }, which the core's function writes when it throws std::invalid_argument. And the order of the timbre's fields.
add('fxChainThrows', (layer) => { try { fxChainParams({ fuzz: 0.5 }, layer); return { threw: false }; } catch (error) { return { threw: error instanceof TypeError }; } },
  ['drums', 'percussion', 'bass', 'lead']);
add('timbreFields', (timbre) => ({ names: Object.entries(timbre).flatMap(([group, fields]) => Object.keys(fields).map((field) => `${group}.${field}`)),
  defaults: Object.values(timbre).flatMap((fields) => Object.values(fields)) }), [DEFAULT_TIMBRE]);

// Task 19: the constants of the modulation chain, whole (modParams reads vibCents and chorusLevel, the chain the rest)
const { MOD } = await load('audio/mod-fx.js');
add('MOD', () => MOD, [null]);

// Task 20: the noise of the synth voices, synth.js 60 (noiseBuffer(ctx, createRng(1).fork('noise'), 1): one second, mono, no decay), the
// buffer Engine::prepare makes for its rate as Tones::noise
add('noiseBuffer', ({ label, seconds, channels, decay, sampleRate }) => summary(noiseBuffer(context(sampleRate), createRng(1).fork(label), seconds, channels, decay), channels),
  [44100, 48000, 96000].map((sampleRate) => ({ label: 'noise', seconds: 1, channels: 1, decay: 0, sampleRate })));

// Task 22: synth.js 231 (ownChorus, not exported), whether a layer's chosen voice makes the chorus itself, for every layer and every voice
// id of the registry (the key with the id's first variant)
const { VOICES } = await load('core/voices.js');
add('ownsChorus', ({ layer, id }) => VOICES[layer][id].uses.includes(`${layer}.chorus`),
  Object.keys(VOICES).flatMap((layer) => Object.keys(VOICES[layer]).map((id) => ({ layer, id, variant: VOICES[layer][id].variants[0] }))));

// Task 24: the string model (string-model.js renderString), summarised as noiseBuffer: length, sum of squares, samples at places that hold
// the start, the attack noise, the body of the note, the samples around noteEnd, the release, the last sample before stop, stop and the last.
// Both voices' fine values (their params at the neutral timbre) at midi 28 to 88, the velocity steps 0, 3/8 and 1, the durs 0.05, 0.5 and 3.5,
// 44.1, 48 and 96 kHz, rotated so that every midi comes 6 times (once per voice and rate) and every other value 12 times, every velocity
// with every dur (36 cases, seeds 1 to 36); then on the bass's values every param at both ends of
// RANGES (string-model.js 25 to 27, not exported: written out here; pluckPos 0, pickupPos 0 and body 0 are the branches), every param
// beyond both ends (the clamp: so the core's ranges are proven, not this copy), STRING_DEFAULTS with dur and vel left out, three seeds of
// the range the voice draws from (Math.floor(rng.next() * 2 ** 31)), and a dur longer than `seconds`.
const { renderString, STRING_DEFAULTS } = await load('audio/string-model.js');
const { tunedValue } = await load('audio/voices/tunables.js');
const STRING_PARAMS = ['pluckPos', 'brightness', 'decay', 'excite', 'stiffness', 'pickupPos', 'pickupLp', 'body'];
const RANGES = { pluckPos: [0, 0.5], brightness: [0, 1], decay: [0.05, 10], excite: [0, 1], stiffness: [0, 1], pickupPos: [0, 0.5], pickupLp: [200, 20000], body: [0, 1] };
const fineOf = (key) => Object.fromEntries(STRING_PARAMS.map((n) => [n, tunedValue(key, n, {})]));
const placesOf = ({ seconds, dur, sampleRate }) => { // as renderString computes length, noteEnd and stop
  const length = Math.ceil(seconds * sampleRate), noteEnd = Math.round((Number.isFinite(dur) ? dur : seconds) * sampleRate);
  const stop = Math.min(length, noteEnd + Math.ceil(11.6 * 0.02 * sampleRate));
  const at = [0, 1, 2, Math.round(0.002 * sampleRate), Math.round(0.03 * sampleRate), Math.floor(noteEnd / 2), noteEnd - 1, noteEnd, noteEnd + 1,
    noteEnd + Math.round(0.05 * sampleRate), stop - 1, stop, length - 1];
  return [...new Set(at.filter((i) => i >= 0 && i < length))].sort((a, b) => a - b);
};
const stringCase = (input) => ({ ...input, at: placesOf(input) });
const MIDIS = [28, 40, 52, 64, 76, 88], VELS = [0, 0.375, 1], DURS = [0.05, 0.5, 3.5], RATES = [44100, 48000, 96000];
const KEYS = ['bass/string/finger', 'chords/string/electric'], BASE = { midi: 40, seconds: 0.8, dur: 0.5, vel: 1, sampleRate: 48000, seed: 1 };
const stringCases = Array.from({ length: 36 }, (_, i) => {
  const dur = DURS[Math.floor(i / 3) % 3];
  return stringCase({ midi: MIDIS[Math.floor(i / 2) % 6], seconds: dur + 0.3, dur, vel: VELS[i % 3], sampleRate: RATES[Math.floor(i / 12)], seed: 1 + i, params: fineOf(KEYS[i % 2]) });
});
for (const [name, [lo, hi]] of Object.entries(RANGES)) for (const v of [lo, hi]) stringCases.push(stringCase({ ...BASE, params: { ...fineOf(KEYS[0]), [name]: v } }));
stringCases.push(stringCase({ ...BASE, params: Object.fromEntries(Object.entries(RANGES).map(([n, [lo]]) => [n, lo - 1])) }));
stringCases.push(stringCase({ ...BASE, params: Object.fromEntries(Object.entries(RANGES).map(([n, [, hi]]) => [n, hi * 2])) }));
stringCases.push(stringCase({ midi: 52, seconds: 0.6, sampleRate: 48000, seed: 1, params: { ...STRING_DEFAULTS } }));
for (const seed of [7, 1234567890, 2147483647]) stringCases.push(stringCase({ ...BASE, seed, params: fineOf(KEYS[1]) }));
stringCases.push(stringCase({ ...BASE, seconds: 0.4, dur: 0.9, params: fineOf(KEYS[0]) }));
add('renderString', ({ at, ...input }) => {
  const out = renderString(input);
  let sumSquares = 0;
  for (const x of out) sumSquares += x * x;
  return { length: out.length, sumSquares, at: Object.fromEntries(at.map((i) => [i, out[i]])) };
}, stringCases);

// Task 25: the track check (track.js, voices.js, layers.js, form.js, music.js, chords.js).
// normalizeTrack and validateTrack take the track as TEXT (the core's functions do): the case's `in` is the text, the web gets JSON.parse of
// it (null when it is no JSON). The core's outputs are texts too; the test parses them. A helper that throws in the web has the output
// { threw: true } (the core throws std::invalid_argument); normalizeForm's `undefined` is { undefined: true }, else { value }.
const { parityTracks } = await import(new URL('./export-events.mjs', import.meta.url).href);
const { normalizeTrack, validateTrack } = await load('core/track.js');
const { completeVoices } = await load('core/voices.js');
const { completeJobs, LAYERS } = await load('core/layers.js');
const { normalizeForm, checkForm, chordIndex } = await load('core/form.js');
const { allowedChords, chordOptions } = await load('core/music.js');
const { chordName, CHORDS } = await load('core/chords.js');
const { GROOVES } = await load('core/grooves.js');

const parse = (text) => { try { return JSON.parse(text); } catch { return null; } };
const texts = (values) => values.map((v) => JSON.stringify(v));
const seenTexts = new Set();
const trackCases = (list) => { // each text once; the same list goes to both functions
  const unique = [...new Set(list)].filter((text) => !seenTexts.has(text));
  unique.forEach((text) => seenTexts.add(text));
  add('validateTrack', (text) => validateTrack(parse(text)), unique);
  add('normalizeTrack', (text) => normalizeTrack(parse(text)), unique);
};
const attempt = (call) => (input) => { try { return call(input); } catch { return { threw: true }; } };

// The mutation corpus: every mutation of a JSON value. Each field (nested ones too) is replaced in turn by each of REPLACEMENTS; of an
// array, the array itself (as a field of its parent, or the value itself), its first and its last element are replaced and only these two
// are walked into. A later task reuses it on another kind of value.
const REPLACEMENTS = [null, 0, -1, 1e9, '', 'x', [], {}, true];
function mutations(value) {
  const out = REPLACEMENTS.map((r) => structuredClone(r));
  const replaceAt = (path, r) => {
    const copy = structuredClone(value);
    const parent = path.slice(0, -1).reduce((node, key) => node[key], copy);
    parent[path.at(-1)] = structuredClone(r);
    return copy;
  };
  const walk = (node, path) => {
    const keys = Array.isArray(node) ? [...new Set([0, node.length - 1])].filter((i) => i >= 0 && i < node.length) : Object.keys(node);
    for (const key of keys) {
      for (const r of REPLACEMENTS) out.push(replaceAt([...path, key], r));
      if (node[key] !== null && typeof node[key] === 'object') walk(node[key], [...path, key]);
    }
  };
  if (value !== null && typeof value === 'object') walk(value, []);
  return out;
}

// 1. every track of the parity set: valid, and normalised
const bySize = (list) => [...list].sort((a, b) => JSON.stringify(a).length - JSON.stringify(b).length);
const fieldCount = (v) => (v !== null && typeof v === 'object' ? Object.values(v).reduce((n, x) => n + fieldCount(x), 0) : 1);
if (parityTracks.some((t) => validateTrack(t).length)) throw new Error('a track of the parity set is not valid');
trackCases(parityTracks.map((t) => JSON.stringify(t)));

// 2. the mutation corpus on three small tracks of the parity set: plain bars; a form with sections; every optional field of the format
// (the parity set has no section with `locked` and none with all of level, density, crash, and no `template`: the third track, the one of the set with the most
// fields, is completed with them)
const plain = bySize(parityTracks.filter((t) => !t.form))[0];
const formed = bySize(parityTracks.filter((t) => t.form?.sections?.length))[0];
const widest = [...parityTracks].sort((a, b) => fieldCount(b) - fieldCount(a) || JSON.stringify(a).length - JSON.stringify(b).length)[0];
const full = structuredClone(widest);
Object.assign(full, { groove: Object.keys(GROOVES)[0], complexity: 0.7, loose: 0.3, ornaments: 0.25 });
Object.assign(full.form, { template: 'pop', auto: false });
Object.assign(full.form.sections[0], { level: -3, density: 0.2, crash: true, transition: 'roll', locked: false });
full.tags = { ...full.tags, rhythm: ['swing'], mood: ['dark'] };
if (validateTrack(full).length) throw new Error(`the full track is not valid: ${JSON.stringify(validateTrack(full))}`);
for (const base of [plain, formed, full]) trackCases(texts(mutations(base)));

// 3. by hand: values that are not tracks, every code at its edges, and what the web does with the odd (arrays count as objects in track.js)
const BARS = [{ chord: { root: 'A', quality: 'min' }, beats: 4 }, { chord: { root: 'D', quality: 'min7' }, beats: 4 }, { chord: { root: 'E', quality: 'dom7' }, beats: 4 }];
const TRACK = { key: { root: 'A', mode: 'minor' }, bpm: 100, length: 8, bars: BARS };
const SECTION = { type: 'verse', bars: 8 };
const GOOD_FORM = { sections: [{ type: 'intro', bars: 2 }, { type: 'chorus', bars: 4, level: -2, density: 0.5, transition: 'fill', crash: true, locked: false }], feel: { dynamics: 1.3 } };
const withField = (field, value) => ({ ...TRACK, [field]: value });
const WEIRD = [null, 0, 1, -1, 1e9, 0.5, '', 'x', true, false, [], {}, [0], ['x'], [[]], [{}], { a: 1 }];
const hand = [
  ...WEIRD, [1, 2, 3], [{ bpm: 100 }], Array.from({ length: 600 }, () => 0), [TRACK], {}, TRACK,
  // bpm, length: the edges, strings, other types
  ...[19.99, 20, 20.5, 399.99, 400, 400.01, '100', null, true, [], {}, 1e9, -1, 0].map((v) => withField('bpm', v)),
  ...[0, 1, 2.5, 8, 512, 513, -3, '8', null, true, [], {}, 1e9, 1e300].map((v) => withField('length', v)),
  // meter: supported, unsupported, and every shape that join() prints differently
  ...[[4, 4], [3, 4], [6, 8], [12, 8], [5, 4], [4.0, 4], [2, 4], [7, 8], [4, 4, 4], [4], [], '4/4', 4, true, {}, [null, 4], [4, null], [null, null], ['a', 'b'], [true, false], [{}, 4],
    [[1, 2], 3], [[], []], [[[1, 2], [3]], 'x'], [1.5, 4], [1e21, 4], [1e-7, 4], [0.1, 0.25], [-0, 4], [-1, 4], [123456789012, 4], ['', ''], [{ a: 1 }, [null, 1]]].map((v) => withField('meter', v)),
  // groove, complexity, loose, ornaments
  ...[...Object.keys(GROOVES), '', 'nope', 'Straight', 'toString', '__proto__', 'constructor', 5, true, [], {}, ['straight']].map((v) => withField('groove', v)),
  ...['complexity', 'loose', 'ornaments'].flatMap((f) => [0, 1, 0.5, -0.001, 1.001, '0.5', true, [], {}, 1e9, -1e9].map((v) => withField(f, v))),
  // voices: every shape of the entry and of the whole
  ...[{}, [], 'x', 5, true, { drums: 'sample' }, { drums: 'nope' }, { drums: null }, { drums: 5 }, { drums: [] }, { drums: ['sample'] }, { drums: {} }, { drums: { id: null } },
    { drums: { variant: 'classic' } }, { drums: { id: 'sample', variant: 'brushes' } }, { drums: { id: 'sample', variant: 'zzz' } }, { drums: { id: 'sample', variant: null } },
    { drums: { id: 'sample', variant: 5 } }, { drums: { id: 5, variant: 5 } }, { drums: { id: 'synth', variant: 'brushes' } }, { drums: { id: true } }, { drums: { id: [] } }, { drums: { id: {}, variant: [] } },
    { chords: { id: 'sample', variant: 'organ' } }, { chords: { id: 'organ', variant: 'organ' } }, { chords: 'sample/organ' }, { chords: { id: 'sample/organ' } },
    { nope: 1 }, { nope: null }, { nope: { id: 'x' } }, { nope: { id: 7 } }, { nope: [] }, { nope: true }, { nope: {} }, { bass: 'toString' }, { bass: { id: 'constructor' } }, { bass: { id: 'string', variant: 'finger' } },
    { bass: 'string', pad: 'x', lead: { id: 'sample', variant: 'sax' }, percussion: { id: 'synth' }, chords: 'epiano' }].map((v) => withField('voices', v)),
  // jobs
  ...[{}, [], 'x', 5, true, { lead: 'riff' }, { lead: 'nope' }, { lead: null }, { lead: 5 }, { lead: [] }, { lead: {} }, { lead: true }, { percussion: 'cowbell', lead: 'off' }, { drums: 'x' }, { drums: null },
    { nope: 'x' }, { nope: null }, { nope: 5 }, { nope: [] }, { nope: {} }, { bass: 1 }, { pad: false }, { toString: 'x' }].map((v) => withField('jobs', v)),
  // form
  ...[GOOD_FORM, {}, [], 'x', 5, true, { sections: [] }, { sections: 'x' }, { sections: {} }, { sections: [SECTION], feel: 'x' }, { sections: [SECTION], feel: [] }, { sections: [SECTION], feel: { dynamics: 1.31 } },
    { sections: [SECTION], feel: { structure: 'x', pauses: -1, randomness: 2, dynamics: null } }, { sections: [SECTION], template: 5, auto: 'yes' },
    { sections: [null] }, { sections: [5] }, { sections: [[]] }, { sections: ['x'] }, { sections: [{}] }, { sections: [{ type: 'verse' }] }, { sections: [{ type: 'nope', bars: 0 }, { type: 7, bars: 65 }, { type: 'verse', bars: 1.5 }, { type: 'verse', bars: '3' }] },
    { sections: [{ ...SECTION, level: -25 }, { ...SECTION, level: 1 }, { ...SECTION, density: -2 }, { ...SECTION, density: 2 }, { ...SECTION, transition: 'x' }, { ...SECTION, crash: 'yes' }, { ...SECTION, locked: 1 }] },
    { sections: [{ ...SECTION, level: null, density: null, transition: null, crash: null, locked: null }] }, { sections: [{ ...SECTION, level: '1', density: [], transition: 5, crash: [], locked: {} }] },
    { sections: Array.from({ length: 64 }, () => ({ type: 'verse', bars: 8 })) }, { sections: Array.from({ length: 65 }, () => ({ type: 'verse', bars: 1 })) },
    { sections: Array.from({ length: 9 }, () => ({ type: 'verse', bars: 64 })) }, { sections: Array.from({ length: 8 }, () => ({ type: 'verse', bars: 64 })) }, { sections: [{ type: 'verse', bars: 1e308 }, { type: 'verse', bars: 1e308 }] },
    { sections: [{ ...SECTION, extra: 1 }], extra: 2, template: 'pop', auto: true, feel: { dynamics: 0.2, extra: 3 } }].map((v) => withField('form', v)),
  // key
  ...[{}, [], null, 'A', 5, true, { root: 'A' }, { mode: 'minor' }, { root: 'H', mode: 'minor' }, { root: 'A', mode: 'nope' }, { root: 'A', mode: 'toString' }, { root: 'A', mode: '__proto__' }, { root: 'A', mode: 5 },
    { root: 'a', mode: 'minor' }, { root: 'A#', mode: 'minor' }, { root: 'Bb', mode: 'dorian' }, { root: 'E#', mode: 'major' }, { root: 'A\n', mode: 'minor' }, { root: 'Cb', mode: 'major' }, { root: 'F#', mode: 'lydian' }, { root: ['A'], mode: 'minor' }].map((v) => withField('key', v)),
  // tags
  ...[{}, [], 'x', 5, true, { drums: ['driving'] }, { drums: ['nope'] }, { drums: 'driving' }, { drums: null }, { drums: 5 }, { drums: {} }, { drums: [5, null, [], {}, true, '', 'x', 'dry'] }, { nope: [] }, { nope: ['x'] }, { nope: 5 },
    { mood: ['dark'], bass: ['x'], rhythm: 'swing', drums: ['dry', 'heavy'], zzz: [1] }, { toString: [] }].map((v) => withField('tags', v)),
  // bars
  ...[[], {}, 'x', 5, true, null, [null], [5], ['x'], [[]], [{}], [{ chord: null }], [{ chord: [] }], [{ chord: 'A' }], [{ chord: {} }], [{ chord: { root: 5 } }], [{ chord: { root: 'A' } }, 7],
    [{ chord: { root: 'A', quality: 'nope' }, beats: 4 }], [{ chord: { root: 'A', quality: 5 }, beats: 4 }], [{ chord: { root: 'A', quality: null }, beats: 4 }], [{ chord: { root: 'A', quality: [] }, beats: 4 }],
    [{ chord: { root: 'A', quality: {} }, beats: 4 }], [{ chord: { root: 'A', quality: true }, beats: 4 }], [{ chord: { root: 'A', quality: 1e21 }, beats: 4 }], [{ chord: { root: 'A', quality: 0.1 }, beats: 4 }],
    [{ chord: { root: 'A', quality: 'toString' }, beats: 4 }], [{ chord: { root: 'A', quality: '__proto__' }, beats: 4 }], [{ chord: { root: 'X', quality: 'min' }, beats: 4 }], [{ chord: { root: 'A', quality: 'min' } }],
    [{ chord: { root: 'A', quality: 'min' }, beats: 0 }], [{ chord: { root: 'A', quality: 'min' }, beats: 16 }], [{ chord: { root: 'A', quality: 'min' }, beats: 17 }], [{ chord: { root: 'A', quality: 'min' }, beats: 1.5 }],
    [{ chord: { root: 'A', quality: 'min' }, beats: '4' }], [{ chord: { root: 'A', quality: 'min' }, beats: null }], [{ chord: { root: 'A', quality: 'min' }, beats: -0.5 }], [{ chord: { root: 'A', quality: 'min' }, beats: [] }],
    [{ chord: { root: 'C', quality: 'maj' }, beats: 4 }, { chord: { root: 'F#', quality: 'dim' }, beats: 4 }, { chord: { root: 'E', quality: 'maj' }, beats: 4 }, { chord: { root: 'E', quality: 'min' }, beats: 4 },
      { chord: { root: 'A', quality: 'sus4' }, beats: 4 }, { chord: { root: 'B', quality: 'm7b5' }, beats: 4 }, { chord: { root: 'G', quality: 'power' }, beats: 4 }, { chord: { root: 'Db', quality: 'maj' }, beats: 4 }, { chord: { root: 'a', quality: 'min' }, beats: 4 }],
    ...Object.keys(CHORDS).map((quality) => ['A', 'E', 'B', 'C', 'F#'].map((root) => ({ chord: { root, quality }, beats: 4 })))].map((v) => withField('bars', v)),
  // the other fields of normalizeTrack: defaults, null counting as missing, strings and arrays that spread into layers
  { bars: BARS }, { ...TRACK, meter: null, layers: null, jobs: null, tags: null, seed: null, form: null }, { ...TRACK, seed: 0, tags: [], layers: 'ab' }, { ...TRACK, layers: [true, false] }, { ...TRACK, layers: 5 },
  { ...TRACK, layers: { drums: false, nope: 1, pad: null, lead: 'x' } }, { ...TRACK, jobs: { lead: null, percussion: 'cowbell', nope: 1, drums: null } }, { ...TRACK, jobs: 'x' }, { ...TRACK, jobs: [] },
  { ...TRACK, form: { sections: [{ type: 'intro', bars: 2.5 }, { type: 'verse', bars: 6 }] } }, { ...TRACK, length: 3, form: GOOD_FORM }, { ...TRACK, form: { sections: [{ type: 'nope', bars: 4 }] } },
  { ...TRACK, form: { sections: [{ type: 'verse', bars: 4, junk: 1, level: null }], template: 'pop', feel: null } }, { ...TRACK, form: 5 }, { ...TRACK, form: 0 }, { ...TRACK, form: '' }, { ...TRACK, form: false },
];
trackCases(texts(hand));

// 4. texts that are no track as JSON, and what JSON.parse does with the text: the order of keys, a key twice, numbers beyond a double, white space
const good = JSON.stringify({ ...TRACK, tags: { drums: ['dry'] }, voices: { drums: 'sample' }, jobs: { lead: 'riff' } });
trackCases(['', ' ', '{', '}', 'nope', 'null', 'undefined', 'NaN', "{'a':1}", '{"a":1,}', '[1,]', '01', '{"bpm":01}', '1.', '.5', '-', '{"a" 1}', '"x', '﻿{}', '﻿' + good,
  good.slice(0, good.length - 1), good.slice(0, 40), good.slice(0, good.indexOf('"bars"') + 12), `${good} x`, `${good}{}`, `\n\t ${good}\r\n `, '{\n"bpm" : 100 ,\t"length":8}', '[]', '[1,2,3]', '5', '"x"', 'true', 'false', '{}', '[[],[]]',
  // the order of keys (integer-like keys first, ascending; the others as written) reaches the list of validate
  '{"tags":{"zz":[],"b":5,"10":[],"2":[1],"1":{},"a":["x"],"4294967294":5,"4294967295":5,"01":5,"-1":5},"voices":{"x":1,"10":2,"9":{"id":3},"bass":"nope","1":null,"drums":5,"pad":[]},"jobs":{"b":1,"2":2,"1":3,"lead":"x","percussion":"y"}}',
  '{"voices":{"lead":"nope","nope":1,"drums":"x"},"jobs":{"percussion":"x","lead":"y","nope":"z"},"tags":{"mood":["x"],"drums":["y"],"nope":[]}}',
  // a key twice: the last value, at the first one's place
  '{"bpm":"a","bpm":100,"tags":{"x":1,"drums":["dry"],"x":["y"]},"voices":{"drums":"x","bass":"y","drums":"sample"}}', '{"bars":[],"bars":' + JSON.stringify(BARS) + ',"key":{"root":"A","mode":"minor"},"bpm":100,"length":8}',
  // numbers: beyond a double, exponents, integers written as decimals, minus zero, beyond 2^53
  '{"bpm":1e999}', '{"bpm":-1e999,"length":1E3}', '{"bpm":1e-999}', '{"bpm":1.0E+2,"length":8.0}', '{"bpm":-0,"length":-0.0}', '{"bpm":12345678901234567890,"length":9007199254740993}', '{"bpm":123456789012345678901234567890}',
  '{"bpm":0.1,"length":1e2,"bars":[{"chord":{"root":"A","quality":"min"},"beats":4.0}]}', '{"complexity":1e-7,"loose":1e21,"ornaments":0.30000000000000004}', '{"meter":[4.0,4e0]}', '{"meter":[1e21,4]}',
  '{"bars":[{"chord":{"root":"A","quality":1e21},"beats":4},{"chord":{"root":"A","quality":1e-7},"beats":4},{"chord":{"root":"A","quality":123456789012345680000},"beats":4},{"chord":{"root":"A","quality":-0},"beats":4},{"chord":{"root":"A","quality":1.5e300},"beats":4}]}',
  // strings: escapes, other scripts, a key that is __proto__, an empty key
  '{"groove":"\\u0073traight","bpm":"\\ud83d\\ude00 \\u00e4\\n\\"x\\\\"}', '{"__proto__":{"bpm":100},"bpm":"x"}', '{"":1,"tags":{"":[],"a":5}}', '{"layers":"\\u00e4b\\u20ac","bpm":1}', '{"layers":"x","jobs":{"lead":"\\u00e4"}}',
  '{"__proto__":5,"layers":{"__proto__":false}}', '{"tags":{"__proto__":[1]},"voices":{"__proto__":1},"jobs":{"__proto__":1}}',
].concat([
  // an array as the track: its length is the array's length
  '[1,2,3]', '[{"bpm":100}]', JSON.stringify(Array.from({ length: 513 }, () => 1)), '[[],[]]', '[null]',
]));

// 4b. the reader's numbers, in a valid track. `bpm` (out of range for all of them: validateTrack shows it in `params`) and the unknown field `extra`
// (normalizeTrack copies it to its output unchanged) hold the parsed double, which the test compares bit for bit (a difference, however small, is not identical).
const NUMBERS = ['0.1', '0.30000000000000004', '1e21', '1e-7', '5e-324', '4.9e-324', '2.2250738585072011e-308', '1.7976931348623157e308', '1.7976931348623159e308', '9007199254740993',
  '123456789012345678901234567890', '123456789'.repeat(45).slice(0, 400), '1'.padEnd(400, '0'), `0.${'1'.repeat(398)}`, `1.${'0'.repeat(398)}1`, '1e400', '-1e400', '1e999', '1e-400', '-1e-400', '-0', '-0.0', '0e0', '-0e0', '1E5', '1e+5',
  '1.5E-3', '100', '100.0', '1e2', '4.35', '0.000001', '1e-6', '123456.789e3', '-5e-324', '2e-324', '3e-324', '2.4703282292062328e-324', '9007199254740992', '9007199254740991', '18014398509481985', '-9007199254740993'];
const numberTrack = (n) => `{"key":{"root":"A","mode":"minor"},"bpm":${n},"length":8,"extra":${n},"bars":[{"chord":{"root":"A","quality":"min"},"beats":4}]}`;
trackCases(NUMBERS.map(numberTrack));
// where the sign of an overflow, and of a zero, can be read: String(-Infinity) in a meter's message and in a chord's name (the sign of -0 never shows: String(-0) is "0")
trackCases(['1e999', '-1e999', '1e400', '-1e400', '-0', '-0.0', '-1e-400'].flatMap((n) => [
  `{"meter":[${n},4]}`, `{"bars":[{"chord":{"root":"A","quality":${n}},"beats":${n}}],"length":${n}}`]));
// texts that JSON.parse refuses, in a track and alone; and what it accepts that a stricter reader might not
const goodTrack = numberTrack('100');
trackCases(['{"bpm":+1}', '{"bpm":01}', '{"bpm":.5}', '{"bpm":1.}', '{"bpm":1e}', '{"bpm":-}', '{"bpm":1e+}', '{"bpm":-01}', '{"bpm":1.e5}', '{"bpm":--1}', '{"bpm":0x10}', '{"bpm":Infinity}', '{"bpm":NaN}', '{"bpm":1 2}',
  '+1', '01', '.5', '1.', '1e', '-', '-1', '0', '1e5', '"\\x41"', '{"bpm":"\\x41"}', '{"bpm":"a\tb"}', '{"bpm":"a\nb"}', 'tru', 'nul', 'fals', 'truee', '{"bpm":tru}', '{"bpm":"\\u12"}', '{"bpm":"\\u12G4"}', '{"bpm":"\\u00e4\\u00C4"}',
  `${goodTrack}\u0000`, `${goodTrack}\u0000${goodTrack}`, `${goodTrack},`, `${goodTrack} ${goodTrack}`, '{"bpm":1,}', '{"bpm":1,"length":8,}', '{"bars":[1,]}', '{"bars":[,1]}', '{,}', '{"bpm":1,,"length":2}', '{"bpm"}', '{"bpm":}', '{:1}', '{1:1}', '{bpm:1}',
  "{'bpm':1}", "{\"bpm\":'a'}", '{"bpm":"a}', '{"bpm":"a\\"}', '{"bpm":1}}', '[}', '{]', '{"a":[{"b":[]}]}', '[]]', '{"bpm":"\\/\\b\\f\\n\\r\\t\\\\"}',
  // a key twice (the last value, at the first one's place), a valid surrogate pair, and the pair with a lone half before it
  '{"bpm":1,"extra":2,"bpm":3}', '{"extra":1,"extra":{"a":1},"extra":[2]}', '{"bpm":"\\ud83d\\ude00","extra":"\\uD83D\\uDE00x\\ud83d\\ude00"}', '{"bars":[{"chord":{"root":"A\\ud83d\\ude00","quality":"min"},"beats":4}]}',
  '{"layers":"\\u00e4\\u20ac"}']);
// nesting: an unknown field nested exactly 64 levels deep in a valid track (the track's own object is level 1, so 63 more) equals the web; 65 does not (test_logic.cpp checks it)
const nested = (levels, inner) => `${'['.repeat(levels)}${inner}${']'.repeat(levels)}`;
trackCases([`{"key":{"root":"A","mode":"minor"},"bpm":100,"length":8,"extra":${nested(63, '1')},"bars":[{"chord":{"root":"A","quality":"min"},"beats":4}]}`,
  `{"key":{"root":"A","mode":"minor"},"bpm":100,"length":8,"extra":${'{"a":'.repeat(63)}1${'}'.repeat(63)},"bars":[{"chord":{"root":"A","quality":"min"},"beats":4}]}`,
  `{"key":{"root":"A","mode":"minor"},"bpm":${nested(63, '1')},"length":8,"bars":[{"chord":{"root":"A","quality":"min"},"beats":4}]}`,
  `{"key":{"root":"A","mode":"minor"},"bpm":100,"length":8,"meter":${nested(63, '4')},"bars":[{"chord":{"root":"A","quality":"min"},"beats":4}]}`]);

// 5. the helpers, each with inputs of its own
const REGISTER = Object.fromEntries(Object.entries(VOICES).map(([layer, ids]) => [layer, Object.fromEntries(Object.entries(ids).map(([id, v]) => [id, v.variants]))]));
const voiceInputs = [null, 0, 'x', true, [], [{ drums: 'sample' }], {}, { nope: 1 }, { drums: null }, { drums: 5 }, { drums: [] }, { drums: ['sample'] }, { drums: {} }, { drums: { id: null } }, { drums: { variant: 'brushes' } },
  { drums: { id: 'sample', variant: 'zzz' } }, { drums: { id: 'sample', variant: null } }, { drums: { id: 'sample', variant: 5 } }, { drums: { id: 'sample', variant: [] } }, { drums: { id: 'synth', variant: 'brushes' } },
  { drums: { id: 'nope', variant: 'classic' } }, { drums: { id: 5 } }, { drums: { id: ['sample'] } }, { drums: 'toString' }, { drums: { id: '__proto__' } }, { drums: { id: 'sample', variant: 'constructor' } },
  // the removed voice chords sample/organ (a sample over the whole range, since 2026-11-15 the tonewheel organ) gets its successor organ/jazz; no other pair does
  { chords: { id: 'sample', variant: 'organ' } }, { chords: { id: 'sample', variant: 'organ', extra: 1 } }, { chords: { id: 'organ', variant: 'organ' } }, { chords: { id: 'organ' } }, { chords: 'organ' },
  { chords: 'sample/organ' }, { chords: { id: 'sample/organ', variant: 'jazz' } }, { bass: { id: 'sample', variant: 'organ' } }, { drums: { id: 'sample', variant: 'organ' } }, { chords: { id: 'epiano', variant: 'organ' } },
  Object.fromEntries(Object.keys(REGISTER).map((layer) => [layer, { id: 'sample', variant: REGISTER[layer].sample[0] }])), Object.fromEntries(Object.keys(REGISTER).map((layer) => [layer, 'synth'])),
  // the whole register: every layer, every voice, as text, as a record without a variant and with each variant
  ...Object.entries(REGISTER).flatMap(([layer, ids]) => Object.entries(ids).flatMap(([id, variants]) => [{ [layer]: id }, { [layer]: { id } }, ...variants.map((variant) => ({ [layer]: { id, variant } }))]))];
add('completeVoices', completeVoices, voiceInputs);

const JOBS = Object.fromEntries(Object.entries(LAYERS).filter(([, l]) => l.jobs).map(([id, l]) => [id, l.jobs]));
add('completeJobs', completeJobs, [null, 0, 'x', true, [], ['riff'], {}, { nope: 1 }, { lead: null }, { lead: 5 }, { lead: [] }, { lead: {} }, { lead: 'nope' }, { lead: 'riff' }, { percussion: 'riff' }, { lead: 'cowbell', percussion: 'riff' },
  { lead: 'melody', percussion: 'congas', drums: 'x', bass: 'y' }, { toString: 'x' },
  ...Object.entries(JOBS).flatMap(([layer, jobs]) => jobs.map((job) => ({ [layer]: job })))]);

const SEC = { type: 'verse', bars: 8 };
const formInputs = [null, 0, 5, 'x', '', true, false, [], [SEC], {}, { sections: [] }, { sections: null }, { sections: 'x' }, { sections: {} }, { sections: [SEC] }, { sections: [SEC], feel: null },
  { sections: [SEC], feel: 'x' }, { sections: [SEC], feel: 5 }, { sections: [SEC], feel: [] }, { sections: [SEC], feel: {} }, { sections: [SEC], feel: { structure: 0.1, dynamics: 1.3, pauses: 0, randomness: 1 } },
  { sections: [SEC], feel: { structure: 1.01 } }, { sections: [SEC], feel: { dynamics: 1.31 } }, { sections: [SEC], feel: { dynamics: -0.01 } }, { sections: [SEC], feel: { pauses: 'x' } }, { sections: [SEC], feel: { randomness: null } },
  { sections: [SEC], feel: { structure: null, dynamics: 0.2, extra: 9 } }, { sections: [SEC], feel: { structure: [], pauses: {}, randomness: true } },
  { sections: [null] }, { sections: [5] }, { sections: [[]] }, { sections: ['x'] }, { sections: [{}] }, { sections: [{ type: 'verse' }] }, { sections: [{ bars: 4 }] }, { sections: [{ type: 'nope', bars: 4 }] }, { sections: [{ type: 7, bars: 4 }] },
  ...[0, 1, 64, 65, 1.5, -1, '3', null, 1e9, true].map((bars) => ({ sections: [{ type: 'verse', bars }] })),
  ...[-24, -25, 0, 1, null, '1', -0.5, true].map((level) => ({ sections: [{ ...SEC, level }] })), ...[-1, 1, -1.01, 1.01, null, '0', 0].map((density) => ({ sections: [{ ...SEC, density }] })),
  ...['none', 'fill', 'roll', 'stop', 'x', null, 5].map((transition) => ({ sections: [{ ...SEC, transition }] })), ...[true, false, null, 'yes', 1, []].flatMap((v) => [{ sections: [{ ...SEC, crash: v }] }, { sections: [{ ...SEC, locked: v }] }]),
  { sections: [{ type: 'x', bars: 0, level: 5, density: 5, transition: 'x', crash: 'x', locked: 'x' }, { type: 'y', bars: 0, level: 5 }] },
  { sections: [{ type: 'x', bars: 0 }], feel: 'x' }, { sections: [{ ...SEC, junk: 1, level: null }], template: 'pop', auto: true, extra: 1 }, { sections: [SEC], template: 5, auto: 'yes' }, { sections: [SEC], template: null, auto: null },
  { sections: Array.from({ length: 64 }, () => SEC) }, { sections: Array.from({ length: 65 }, () => ({ ...SEC, bars: 1 })) }, { sections: Array.from({ length: 9 }, () => ({ type: 'verse', bars: 64 })) },
  { sections: Array.from({ length: 8 }, () => ({ type: 'verse', bars: 64 })) }, { sections: [{ type: 'verse', bars: 64 }, ...Array.from({ length: 8 }, () => ({ type: 'verse', bars: 64 })), { type: 'x', bars: 0 }] },
  { sections: [{ type: 'verse', bars: 1e308 }, { type: 'verse', bars: 1e308 }] }, { sections: [{ type: 'verse', bars: 64 }, null, 'x', { type: 'verse', bars: 64 }] },
  { sections: Array.from({ length: 70 }, () => ({ type: 'x', bars: 0 })), feel: { dynamics: 9 } },
  ...['intro', 'verse', 'build', 'chorus', 'bridge', 'break', 'outro'].map((type) => ({ sections: [{ type, bars: 4 }] }))];
add('checkForm', (form) => { const found = []; checkForm(form, (code, params) => found.push({ code, params })); return found; }, formInputs);
add('normalizeForm', (form) => { const r = normalizeForm(form); return r === undefined ? { undefined: true } : { value: r }; }, formInputs);

const NOTES = ['C', 'D', 'E', 'F', 'G', 'A', 'B'].flatMap((n) => [n, `${n}#`, `${n}b`]);
const MODE_IDS = ['minor', 'major', 'dorian', 'phrygian', 'lydian', 'mixolydian'];
const keyInputs = [...NOTES.flatMap((root) => MODE_IDS.map((mode) => ({ root, mode }))), { root: 'A', mode: 'minor', extra: 1 },
  null, 0, 'A', [], ['A', 'minor'], true, {}, { root: 'A' }, { mode: 'minor' }, { root: 'H', mode: 'minor' }, { root: 'a', mode: 'minor' }, { root: 'A', mode: 'nope' }, { root: 'A', mode: 'toString' }, { root: 'A', mode: '__proto__' },
  { root: 'A', mode: 'constructor' }, { root: 'A', mode: 5 }, { root: 5, mode: 'minor' }, { root: 'A#b', mode: 'minor' }, { root: 'A\n', mode: 'minor' }, { root: ['A'], mode: 'minor' }, { root: null, mode: 'minor' }];
add('allowedChords', attempt(allowedChords), keyInputs);
add('chordOptions', attempt(chordOptions), keyInputs);

const chordInputs = [...Object.keys(CHORDS).flatMap((quality) => ['A', 'C#', 'Bb', 'E'].map((root) => ({ root, quality }))), { root: 'A', quality: 'nope' }, { root: 'A' }, { quality: 'maj' }, { root: 5, quality: 'min' }, { root: null, quality: 'maj' },
  { root: ['x'], quality: 'dim' }, { root: 'A', quality: null }, { root: 'A', quality: 5 }, { root: 'A', quality: ['min'] }, { root: 'A', quality: [['dom7']] }, { root: 'A', quality: {} }, { root: 'A', quality: true },
  ...['toString', 'constructor', '__proto__', 'hasOwnProperty', 'valueOf', 'isPrototypeOf', 'propertyIsEnumerable', 'toLocaleString', '__defineGetter__', '__lookupSetter__'].map((quality) => ({ root: 'A', quality })),
  null, 0, 'x', [], {}, [1, 2], { root: 'A', quality: 'maj', extra: 1 }, { root: 1e21, quality: 'min7' }, { root: 0.1, quality: 'maj' }, { root: '', quality: 'min' }, { root: 'Cb', quality: 'maj7' }];
add('chordName', attempt(chordName), chordInputs);

// Task 26: harmony and the data of the displays (progressions.js, harmony.js, tags.js, timeline.js, fretboard.js). A function that throws in
// the web has the output { threw: true } (attempt); an argument that a case leaves out is undefined in the web, null in the core.
const { progressionFor } = await load('core/progressions.js');
const { colorChord, colorProgression, CHORD_COLORS } = await load('core/harmony.js');
const { STYLE_PRESETS, styleChordColor } = await load('core/tags.js');
const { chordTimeline } = await load('core/timeline.js');
const { fretboardNotes, nextDistinctChord, progressionRoles, romanDegree, beatsUntilChange, degreeLabel } = await load('core/fretboard.js');
const { SCALES } = await load('core/music.js');

const ROOTS = ['C', 'Db', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B']; // naturals, flats and a sharp: every pitch class, both spellings
const SEEDS = Array.from({ length: 50 }, (_, i) => i + 1);
const ALL_KEYS = ROOTS.flatMap((root) => MODE_IDS.map((mode) => ({ root, mode })));
const A_MINOR = { root: 'A', mode: 'minor' };
const bar = (root, quality, beats = 4) => ({ chord: { root, quality }, beats });
const BAD_KEYS = [null, 0, 'A', [], {}, { root: 'A' }, { mode: 'minor' }, { root: 'H', mode: 'minor' }, { root: 'A', mode: 'nope' }, { root: 'A', mode: 'toString' }, { root: 'a', mode: 'minor' }, { root: ['A'], mode: 'minor' }];

// progressionFor: 12 roots times 6 modes times seeds 1 to 50; the seed beyond what a 32-bit integer holds (>>> 0), a fraction, below zero, left out; keys it throws for
add('progressionFor', attempt(({ key, seed }) => progressionFor(key, seed)), [
  ...ALL_KEYS.flatMap((key) => SEEDS.map((seed) => ({ key, seed }))),
  ...[0, -1, 1.5, 2 ** 32 + 7, 2 ** 32 - 1, 2 ** 53].map((seed) => ({ key: A_MINOR, seed })), { key: A_MINOR },
  // a mode that is a list of one text is a mode for the key's lookups but not for `mode === 'minor'`: no dominant added, and a degree 7 is no chord ({...undefined})
  ...SEEDS.slice(0, 12).map((seed) => ({ key: { root: 'A', mode: ['minor'] }, seed })),
  ...BAD_KEYS.map((key) => ({ key, seed: 1 }))]);

// colorProgression: each of those results in each of the four colours, with beats and one more field that stay; then what its map and spread do with odd bars
const barsOf = (chords, seed) => chords.map((chord, i) => ({ chord, beats: [4, 2, 6, 3][(seed + i) % 4], ...(seed % 7 === 0 && { note: 'x' }) }));
const GOOD_BARS = [bar('A', 'min'), bar('E', 'maj7'), { chord: { root: 'D', quality: 'min', extra: 1 }, beats: 2, label: 'x' }];
add('colorProgression', attempt(({ bars, color, key }) => colorProgression(bars, color, key)), [
  ...ALL_KEYS.flatMap((key) => SEEDS.flatMap((seed) => { const bars = barsOf(progressionFor(key, seed), seed); return CHORD_COLORS.map((color) => ({ bars, color, key })); })),
  ...[null, 0, 'x', true, {}, { 0: bar('A', 'min'), length: 1 }].map((bars) => ({ bars, color: 'triads', key: A_MINOR })), { color: 'triads', key: A_MINOR },
  ...[[], [null], [0], [5], [true], ['ab'], [[1]], [[]], [{}], [{ chord: null }], [{ beats: 4 }], [{ chord: 5 }], [{ chord: 'Am' }], [{ chord: [] }], [bar('A', 'min'), null], [null, bar('A', 'min')],
    [{ chord: { root: 'A', quality: 'min' }, beats: 4, chord2: 1 }], GOOD_BARS].flatMap((bars) => ['sevenths', 'power'].map((color) => ({ bars, color, key: A_MINOR }))),
  ...['nope', '', 'toString', null, 5].map((color) => ({ bars: GOOD_BARS, color, key: A_MINOR })),
  ...BAD_KEYS.map((key) => ({ bars: GOOD_BARS, color: 'extended', key })), { bars: GOOD_BARS, color: 'extended' }]);

// colorChord alone: every quality of the register, in every colour, in a key of each mode (and spellings), on the roots of the key (the dominant too),
// on roots that are no step or are the same step spelled the other way (C# and Db), and on one that is no note; then the guards
const COLOR_KEYS = [A_MINOR, { root: 'C', mode: 'major' }, { root: 'D', mode: 'dorian' }, { root: 'E', mode: 'phrygian' }, { root: 'F', mode: 'lydian' }, { root: 'G', mode: 'mixolydian' },
  { root: 'Bb', mode: 'major' }, { root: 'F#', mode: 'minor' }, { root: 'Eb', mode: 'dorian' }];
const colorCases = COLOR_KEYS.flatMap((key) => [...new Set([...allowedChords(key).map((c) => c.root), 'C#', 'Gb', 'H'])]
  .flatMap((root) => Object.keys(CHORDS).flatMap((quality) => CHORD_COLORS.map((color) => ({ chord: { root, quality }, color, key })))));
const CHORD_GUARDS = [null, 0, 5, 'x', 'Am', [], [1], {}, { root: 'E' }, { quality: 'maj' }, { root: 'E', quality: 'nope' }, { root: 'E', quality: 'toString' }, { root: 'E', quality: '__proto__' },
  { root: 'E', quality: 'constructor' }, { root: 'E', quality: 5 }, { root: 'E', quality: null }, { root: 'E', quality: ['maj'] }, { root: 'E', quality: ['dom7'] }, { root: 'E', quality: {} }, { root: 'E', quality: true },
  { root: 'H', quality: 'maj' }, { root: 'e', quality: 'maj' }, { root: 5, quality: 'maj' }, { root: null, quality: 'maj' }, { root: ['E'], quality: 'maj' }, { root: '', quality: 'maj' }, { root: 'Ex', quality: 'maj' },
  { root: 'E', quality: 'maj', extra: 1, voicing: [1, 2] }, { root: 'E', quality: 'dom7', extra: 1 }, { root: 'F#', quality: 'power', extra: 1 }, { root: 'B', quality: 'dim', beats: 4 }];
add('colorChord', attempt(({ chord, color, key }) => colorChord(chord, color, key)), [
  ...colorCases,
  ...CHORD_GUARDS.flatMap((chord) => ['triads', 'sevenths', 'extended', 'power'].flatMap((color) => [A_MINOR, { root: 'C', mode: 'major' }].map((key) => ({ chord, color, key })))),
  ...['nope', '', 'toString', '__proto__', 'constructor', 'hasOwnProperty', 'TRIADS', 5, null, true, [], ['sevenths'], ['nope'], {}].map((color) => ({ chord: { root: 'E', quality: 'maj' }, color, key: A_MINOR })),
  { chord: { root: 'E', quality: 'maj' }, key: A_MINOR },
  ...BAD_KEYS.flatMap((key) => [{ chord: { root: 'E', quality: 'maj' }, color: 'sevenths', key }, { chord: { root: 'A', quality: 'min' }, color: 'power', key }]),
  { chord: { root: 'E', quality: 'maj' }, color: 'sevenths' }, { color: 'sevenths', key: A_MINOR },
  ...['minor', 'major', 'dorian'].flatMap((mode) => [{ chord: { root: 'E', quality: 'maj' }, color: 'extended', key: { root: 'A', mode: [mode] } }, { chord: { root: 'E', quality: 'maj' }, color: 'extended', key: { root: 'A', mode } }])]);

// styleChordColor: every style and one that is none, seeds 1 to 50, without and with variety; seeds the 32-bit conversion touches
const STYLE_IDS = [...STYLE_PRESETS.map((p) => p.id), 'nope', 'toString', null];
add('styleChordColor', attempt(({ style, seed, variety }) => styleChordColor(STYLE_PRESETS.find((p) => p.id === style), seed, variety)), [
  ...STYLE_IDS.flatMap((style) => SEEDS.flatMap((seed) => [false, true].map((variety) => ({ style, seed, variety })))),
  ...['blues', 'hardrock', 'funk'].flatMap((style) => [0, -1, 1.5, 2 ** 32 + 7, 2 ** 32 - 1].map((seed) => ({ style, seed, variety: true }))), { style: 'blues', variety: true }, { style: 'blues', seed: 3 }]);

// chordTimeline: a spread of the parity tracks (each of the ten combinations of meter and form: the first, the middle and the last; the shortest and the
// longest, the slowest and the fastest tempo, the bars of unequal length, every 40th), the guards of checkedTrack by hand and the mutation corpus on two of them
const pickIndex = new Set();
const combos = {};
parityTracks.forEach((t, i) => { (combos[`${t.meter}|${!!t.form}`] ??= []).push(i); });
for (const list of Object.values(combos)) [list[0], list[Math.floor(list.length / 2)], list.at(-1)].forEach((i) => pickIndex.add(i));
const argBy = (f, sign) => parityTracks.reduce((best, t, i) => (sign * f(t) > sign * f(parityTracks[best]) ? i : best), 0);
[...[1, -1].flatMap((s) => [argBy((t) => t.length, s), argBy((t) => t.bpm, s)]), ...parityTracks.map((t, i) => i).filter((i) => parityTracks[i].bars.some((b) => b.beats !== parityTracks[i].bars[0].beats)).slice(0, 4),
  ...parityTracks.map((t, i) => i).filter((i) => parityTracks[i].length === 512), ...parityTracks.map((t, i) => i).filter((i) => i % 40 === 0)].forEach((i) => pickIndex.add(i));
const TL = { key: A_MINOR, bpm: 100, length: 8, bars: [bar('A', 'min'), bar('D', 'min7'), bar('E', 'dom7')] };
const TL_FORM = { sections: [{ type: 'intro', bars: 2 }, { type: 'verse', bars: 6 }, { type: 'chorus', bars: 4 }] };
const tlWith = (fields) => ({ ...TL, ...fields });
const timelineHand = [
  null, 0, 'x', true, [], [1, 2, 3], {}, TL, { ...TL, extra: 1, seed: null, tags: null }, tlWith({ length: 1 }), tlWith({ length: 3 }), tlWith({ length: 512 }), tlWith({ length: 513 }), tlWith({ length: 0 }), tlWith({ length: 1.5 }), tlWith({ length: null }),
  tlWith({ length: undefined }), ...[19.99, 20, 20.5, 399.9, 400, 400.01, '100', null, 0].map((bpm) => tlWith({ bpm })),
  ...[[3, 4], [6, 8], [12, 8], [5, 4], [4, 4], [2, 4], [7, 8], null, 'x'].map((meter) => tlWith({ meter })),
  tlWith({ bars: [bar('A', 'min', 1), bar('D', 'min7', 16), bar('E', 'dom7', 3)] }), tlWith({ bars: [bar('A', 'min', 0)] }), tlWith({ bars: [bar('A', 'min', 17)] }), tlWith({ bars: [bar('A', 'min', 1.5)] }),
  tlWith({ bars: [] }), tlWith({ bars: [bar('A', 'nope')] }), tlWith({ bars: [bar('F#', 'maj')] }), tlWith({ bars: [bar('H', 'min')] }), tlWith({ bars: [null] }), tlWith({ bars: [bar('A', 'min')], length: 5 }),
  tlWith({ bars: [{ chord: { root: 'A', quality: 'min', extra: 1, voicing: [3, 4] }, beats: 4 }, bar('E', 'maj')] }), tlWith({ key: { root: 'H', mode: 'minor' } }), tlWith({ key: undefined }),
  tlWith({ form: TL_FORM }), tlWith({ form: TL_FORM, length: 99 }), tlWith({ form: { sections: [{ type: 'verse', bars: 8 }] } }), tlWith({ form: { sections: [{ type: 'verse', bars: 1 }, { type: 'chorus', bars: 1 }] }, bars: [bar('A', 'min'), bar('D', 'min7'), bar('E', 'dom7')] }),
  tlWith({ form: { sections: [{ type: 'verse', bars: 2 }, { type: 'chorus', bars: 7 }] }, bars: [bar('A', 'min', 2), bar('D', 'min7', 6), bar('E', 'dom7', 3)], meter: [6, 8], bpm: 63.7 }),
  tlWith({ form: null }), tlWith({ form: {} }), tlWith({ form: { sections: [] } }), tlWith({ form: { sections: [{ type: 'nope', bars: 4 }] } }), tlWith({ form: 'x' }), tlWith({ form: [] }),
  { ...TL, voices: { drums: 'sample' }, tags: { drums: ['driving'] }, jobs: { lead: 'riff' }, layers: [true, false], groove: 'nope' }, { ...TL, groove: 'waltz', meter: [4, 4] }, { ...TL, complexity: 2 },
  { ...TL, bars: [bar('A', 'min', 7), bar('E', 'dom7', 9), bar('D', 'min7', 11)], bpm: 133.3, length: 11 },
];
add('chordTimeline', attempt(chordTimeline), [...[...pickIndex].sort((a, b) => a - b).map((i) => parityTracks[i]), ...timelineHand, ...mutations(plain), ...mutations(formed)]);

// fretboardNotes: A minor, all 17 scales with every chord of the key as the current one (no next chord), as the next one (no current chord) and
// as the current one with the following chord next, in the standard tuning and in drop D, with the standard 22 frets and with 12; four more keys
// (the spellings, a mode each) with the following chord next; every quality of the register as the current chord; then the guards
const CHORDS_A = allowedChords(A_MINOR);
const DROP_D = [62, 59, 55, 50, 45, 38], BASS = [43, 38, 33, 28];
const SCALE_IDS = Object.keys(SCALES);
const noteCases = (key, setups, scales = SCALE_IDS) => scales.flatMap((scale) => allowedChords(key).flatMap((chord, i, list) => setups.flatMap((setup) => [
  { key, scale, current: chord, ...setup }, { key, scale, next: chord, ...setup }, { key, scale, current: chord, next: list[(i + 1) % list.length], ...setup }])));
const fretCases = [
  // all scales on the standard board (every scale's pitch classes, every chord as current and next: the flags scale, current, next, root); the tuning and the fret count change
  // only the pitch offset and the loop bound, no branch, so the drop D tuning and 12 frets run on two scales (a pentatonic one and the widest, altered)
  ...noteCases(A_MINOR, [{}]),
  ...noteCases(A_MINOR, [{ frets: 12 }, { tuning: DROP_D }, { tuning: DROP_D, frets: 12 }], ['minorPentatonic', 'altered']),
  ...[{ root: 'C', mode: 'major' }, { root: 'Bb', mode: 'dorian' }, { root: 'F#', mode: 'lydian' }, { root: 'Eb', mode: 'mixolydian' }, { root: 'E', mode: 'phrygian' }]
    .flatMap((key) => SCALE_IDS.flatMap((scale) => allowedChords(key).map((chord, i, list) => ({ key, scale, current: chord, next: list[(i + 1) % list.length] })))),
  ...['A', 'C#', 'F'].flatMap((root) => Object.keys(CHORDS).flatMap((quality) => [{ key: A_MINOR, scale: 'minorPentatonic', current: { root, quality }, next: { root: 'E', quality } }])),
];
const NOTE_BASE = { key: A_MINOR, scale: 'minor', current: { root: 'A', quality: 'min' }, next: { root: 'D', quality: 'min' } };
const fretGuards = [
  null, 5, 'x', [], ...BAD_KEYS.map((key) => ({ ...NOTE_BASE, key })), { ...NOTE_BASE, key: undefined }, { scale: 'minor' }, {},
  ...['nope', '', 'toString', '__proto__', 'constructor', 5, null, true, ['major'], ['nope'], {}, 'Minor'].map((scale) => ({ ...NOTE_BASE, scale })), { ...NOTE_BASE, scale: undefined },
  ...[null, 0, 5, 'x', 'Am', [], {}, { root: 'A' }, { quality: 'min' }, { root: 'H', quality: 'min' }, { root: 'A', quality: 'nope' }, { root: 'A', quality: 'toString' }, { root: 5, quality: 'min' }, { root: ['A'], quality: 'min' }, { root: 'A', quality: ['min'] },
    { root: 'Gb', quality: 'min' }, { root: 'C#', quality: 'maj' }, { root: 'A', quality: 'min', extra: 1 }].flatMap((chord) => [{ ...NOTE_BASE, current: chord }, { ...NOTE_BASE, next: chord }]),
  { key: A_MINOR, scale: 'minor' }, { key: A_MINOR, scale: 'minor', current: null, next: null },
  ...[[], [40], [64, 59, 55, 50, 45, 40, 35], BASS, [100, -5, 12, 0], [64, 64], undefined, null, 'abc', 5, {}, true].flatMap((tuning) => [{ ...NOTE_BASE, tuning }, { ...NOTE_BASE, tuning, frets: 5 }]),
  ...[0, 1, 5, 11, 12, 13, 24, 36, -1, 2.5, 0.5, null, undefined].map((frets) => ({ ...NOTE_BASE, frets })),
];
add('fretboardNotes', attempt(fretboardNotes), [...fretCases, ...fretGuards]);

// nextDistinctChord and progressionRoles: bars that change at the start, in the middle, at the last bar, never (one chord, the same chord twice, the same
// chord under two spellings), by the quality only; with a bar that is no chord or has an unusable root; each with lengths below, at and above the bars,
// every barIndex, no form, a form (the parts start again), a form that is not valid and what is no form
const BARSETS = [
  [bar('A', 'min'), bar('D', 'min'), bar('E', 'maj'), bar('A', 'min')], [bar('A', 'min')], [bar('A', 'min'), bar('A', 'min')], [bar('A', 'min'), bar('A', 'min'), bar('A', 'min'), bar('E', 'maj')],
  [bar('E', 'maj'), bar('A', 'min'), bar('A', 'min'), bar('A', 'min')], [bar('C#', 'min'), bar('Db', 'min'), bar('F', 'maj')], [bar('A', 'min'), bar('A', 'min7'), bar('A', 'min')],
  [bar('A', 'min'), bar('H', 'min')], [bar('A', 'min'), { beats: 4 }], [{ beats: 4 }], [bar('A', 'nope'), bar('A', 'nope'), bar('A', 'toString')], [bar('A', 'min'), bar('F#', 'dim'), bar('B', 'maj'), bar('C', 'maj'), bar('G', 'maj')],
  [bar('A', 'min'), null, bar('E', 'maj')], [bar('A', 'min', 2), bar('D', 'min', 6), bar('E', 'maj', 3)],
  // a quality that is not there (the same, undefined === undefined) and one that is an object (two of them are two objects, a bar met again is the same one)
  [{ chord: { root: 'A' }, beats: 4 }, { chord: { root: 'A' }, beats: 4 }, bar('A', 'min')], [{ chord: { root: 'A', quality: {} }, beats: 4 }, { chord: { root: 'A', quality: {} }, beats: 4 }],
  [{ chord: { root: 'A', quality: null }, beats: 4 }, { chord: { root: 'A', quality: null }, beats: 4 }, { chord: { root: 'A', quality: 1 }, beats: 4 }, { chord: { root: 'A', quality: 1.0 }, beats: 4 }],
];
const FORMS = [undefined, null, { sections: [{ type: 'verse', bars: 3 }, { type: 'chorus', bars: 5 }] }, { sections: [{ type: 'verse', bars: 8 }] }, { sections: [{ type: 'verse', bars: 2 }, { type: 'bridge', bars: 2 }, { type: 'chorus', bars: 7 }] },
  { sections: [] }, { sections: [{ type: 'nope', bars: 3 }] }, 'x', []];
// (the full product of the usual lengths, indexes and the forms that are valid; then the odd lengths and indexes with every kind of form)
const LENGTHS = [1, 2, 3, 4, 5, 8, 9, 16], ODD_LENGTHS = [0, 1.5, -1, '4', null, undefined];
const INDEXES = [null, 0, 1, 2, 3, 4, 7, 8, 15, 100], ODD_INDEXES = [undefined, -1, 1.5, '1', 1e9];
const product = (...lists) => lists.reduce((rows, list) => rows.flatMap((row) => list.map((v) => [...row, v])), [[]]);
add('nextDistinctChord', attempt(({ bars, length, barIndex, form }) => nextDistinctChord(bars, length, barIndex, form)), [
  ...product(BARSETS, LENGTHS, INDEXES, [undefined, FORMS[2], FORMS[3]]).map(([bars, length, barIndex, form]) => ({ bars, length, barIndex, form })),
  ...product(BARSETS, ODD_LENGTHS, [1], FORMS).map(([bars, length, barIndex, form]) => ({ bars, length, barIndex, form })),
  ...product(BARSETS, [4], ODD_INDEXES, FORMS).map(([bars, length, barIndex, form]) => ({ bars, length, barIndex, form })),
  ...[null, undefined, {}, 'abc', 5, [], true].map((bars) => ({ bars, length: 4, barIndex: 1 })), { length: 4, barIndex: 1 }]);
const PLAYED = [undefined, null, 0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 100, -1, -3, 1.5];
add('progressionRoles', attempt(({ track, bar }) => progressionRoles(track, bar)), [
  ...product(BARSETS, [undefined, 1, 3, 4, 5, 8, 16], FORMS.slice(0, 5), PLAYED).map(([bars, length, form, at]) => ({ track: { bars, length, form }, bar: at })),
  ...product(BARSETS.slice(0, 6), [0, 2, 9, null], [undefined, FORMS[2], FORMS[6]], [null, 0, 3, 8]).map(([bars, length, form, at]) => ({ track: { bars, length, form }, bar: at })),
  ...[null, undefined, 0, 'x', {}, { length: 4 }, { bars: null }, { bars: {} }, { bars: 'abc', length: 4 }, { bars: [], length: 4 }, { bars: [], length: 1 }, { bars: [], length: 0 }].map((track) => ({ track, bar: 0 })), { bar: 1 }]);

// romanDegree and degreeLabel: every quality on every root in keys of every mode and spelling; the guards: chords outside the key (that is the same here), roots that are no note,
// the names every object has (CHORDS['toString'] is not undefined: the web throws), no chord, no key. degreeLabel: 12 keys, pitch classes from -13 to 25
const ROMAN_KEYS = [A_MINOR, { root: 'C', mode: 'major' }, { root: 'D', mode: 'dorian' }, { root: 'F#', mode: 'phrygian' }, { root: 'Bb', mode: 'lydian' }, { root: 'Eb', mode: 'mixolydian' }];
add('romanDegree', attempt(({ key, chord }) => romanDegree(key, chord)), [
  ...ROMAN_KEYS.flatMap((key) => ROOTS.concat(['C#', 'D#', 'G#', 'A#', 'Cb', 'E#']).flatMap((root) => Object.keys(CHORDS).map((quality) => ({ key, chord: { root, quality } })))),
  ...[...CHORD_GUARDS, { root: 'A', quality: 'hasOwnProperty' }, { root: 'A', quality: 'valueOf' }, { root: 'A', quality: 'isPrototypeOf' }, { root: 'A', quality: '__defineGetter__' }, { root: 'A', quality: 'propertyIsEnumerable' }, { root: 'A', quality: 'toLocaleString' },
    { root: 'A', quality: ['min7'] }, { root: 'A', quality: ['toString'] }, { root: 'A', quality: 'min7', extra: 1 }].map((chord) => ({ key: A_MINOR, chord })),
  ...BAD_KEYS.map((key) => ({ key, chord: { root: 'A', quality: 'min' } })), { chord: { root: 'A', quality: 'min' } }, { key: A_MINOR }, {}]);
add('degreeLabel', attempt(({ key, pc }) => degreeLabel(key, pc)), [
  ...ROOTS.concat(['C#', 'F#', 'A#', 'E#', 'Cb']).flatMap((root) => Array.from({ length: 39 }, (_, i) => ({ key: { root, mode: 'major' }, pc: i - 13 }))),
  ...[0, 5, 11, 12, -12, 24, 1e9, -1e9].map((pc) => ({ key: { root: 'A', mode: 'nope' }, pc })),
  ...BAD_KEYS.map((key) => ({ key, pc: 3 })), { pc: 3 }, { key: { root: 'A' }, pc: 3 }]);

// beatsUntilChange: the tracks of the display (bars of unequal length, a form, a change at the first and at the last bar, one chord throughout, a length that is no
// multiple of the bars), at tempos from 20 to 400; times before 0, at 0, around every bar's start (a hair before and after: the rounding up has a slack of 1e-9),
// inside the bars, after the end, over several loops; then what throws (no bars, no length)
const BT = (bars, length, bpm, form) => ({ bars, length, bpm, ...(form && { form }) });
const FORM_3_5 = { sections: [{ type: 'verse', bars: 3 }, { type: 'chorus', bars: 5 }] };
const BTRACKS = [
  BT(BARSETS[0], 4, 100), BT(BARSETS[0], 8, 120.5), BT(BARSETS[0], 6, 20), BT(BARSETS[0], 7, 400), BT(BARSETS[1], 4, 100), BT(BARSETS[1], 1, 100), BT(BARSETS[2], 5, 77), BT(BARSETS[3], 4, 90), BT(BARSETS[3], 9, 90.25),
  BT(BARSETS[4], 4, 140), BT(BARSETS[4], 3, 140), BT(BARSETS[5], 3, 100), BT(BARSETS[6], 6, 64), BT(BARSETS[11], 5, 133.3), BT(BARSETS[11], 12, 61), BT(BARSETS[13], 4, 100), BT(BARSETS[13], 10, 150), BT(BARSETS[13], 3, 99),
  BT(BARSETS[0], 8, 100, FORM_3_5), BT(BARSETS[13], 8, 110, FORM_3_5), BT(BARSETS[3], 8, 100, FORM_3_5), BT(BARSETS[1], 8, 100, FORM_3_5), BT(BARSETS[0], 14, 123, FORMS[4]), BT(BARSETS[11], 10, 77, FORMS[3]),
  BT(BARSETS[0], 8, 100, FORMS[5]), BT(BARSETS[0], 8, 100, FORMS[8]),
];
const OFFSETS = [-1e-10, 0, 1e-10, 0.3, 1, 1.5, 2.0000000004, 2.9999999994]; // in beats from a bar's start
const timesOf = (t) => { // the starts of the bars as the function sums them
  const dur = (i) => (t.bars[chordIndex(t, i)].beats * 60) / t.bpm;
  let start = 0;
  const starts = Array.from({ length: t.length + 1 }, (_, i) => { const s = start; start += i < t.length ? dur(i) : 0; return s; });
  return { starts, loop: starts.at(-1) };
};
const untilCases = BTRACKS.flatMap((track) => {
  const { starts, loop } = timesOf(track);
  const secs = [-loop * 0.5, -0.001, -loop, 0, 1e-12, loop, loop * 2.5, 1e6, ...starts.flatMap((s) => OFFSETS.map((o) => s + (o * 60) / track.bpm))];
  return [...new Set([...secs, ...[-1, 2, 7].flatMap((k) => starts.slice(1, 4).map((s) => s + k * loop))])].map((songSec) => ({ track, songSec }));
});
add('beatsUntilChange', attempt(({ track, songSec }) => beatsUntilChange(track, songSec)), [...untilCases,
  ...[null, undefined, {}, { length: 4, bpm: 100 }, { bars: [], length: 4, bpm: 100 }, { bars: BARSETS[0], length: 0, bpm: 100 }, { bars: BARSETS[0], length: -1, bpm: 100 }, { bars: BARSETS[7], length: 4, bpm: 100 },
    { bars: BARSETS[8], length: 4, bpm: 100 }, { bars: BARSETS[9], length: 2, bpm: 100 }, { bars: BARSETS[0], bpm: 100 }, { bars: BARSETS[0], length: null, bpm: 100 },
    ...[0.5, 1, 1.5, 2.5, 4.5, 5].map((length) => ({ bars: BARSETS[0], length, bpm: 100 })), { bars: [], length: 0, bpm: 100 }].flatMap((track) => [0, 3.3, 5].map((songSec) => ({ track, songSec })))]);

// Task 27: rolling and editing a song form (form-roll.js, form-ui.js). What a case holds is JSON: the web is given the value of the text (roundtrip), so a field that is
// `undefined` is missing. Where `undefined` is the point (editPart's reset of a field, setLocked's value) the case says { $undefined: true } and the web gets the real thing.
// A function that throws in the web has the output { threw: true }.
const { rollForm, resolveTemplate, TEMPLATE_IDS, STYLE_TEMPLATE, TARGET_SIZES } = await load('core/form-roll.js');
const { limits, editPart, setLocked, addPart, copyPart, deletePart, movePart } = await load('ui/form-ui.js');
const { PART_TYPES, TRANSITIONS } = await load('core/form-types.js');
const roundtrip = (value) => (value === undefined ? undefined : JSON.parse(JSON.stringify(value)));

// rollForm. 1. The product: the five templates and auto, the nine styles and an unknown one, the seven target sizes, the structure at 0, 0.6 and 1, seeds 1 to 20; each a second
// time with the first roll as `previous`, every third part (the offset follows the seed) locked.
const roll = (args) => { const input = roundtrip(args); const out = rollForm(input); cases.push({ fn: 'rollForm', in: input, out }); return out; };
const lockEvery = (form, step, offset) => ({ ...form, sections: form.sections.map((s, i) => ((i + offset) % step === 0 ? { ...s, locked: true } : s)) });
const rollTwice = (args, seed) => { const first = roll(args); roll({ ...args, previous: lockEvery(first, 3, seed % 3) }); };
const ROLL_TEMPLATES = ['auto', ...TEMPLATE_IDS];
for (const template of ROLL_TEMPLATES) for (const style of [...Object.keys(STYLE_TEMPLATE), 'nope']) for (const targetBars of TARGET_SIZES) for (const structure of [0, 0.6, 1])
  for (let seed = 1; seed <= 20; seed++) rollTwice({ template, style, targetBars, feel: { structure }, seed }, seed);
// 2. The development tags, each alone and together (and one twice), on a thinner product: both styles that decide nothing (an unknown one, where the tag picks the template, and psych)
const DEV_SETS = [['buildsSlowly'], ['fullFromStart'], ['withBreakouts'], ['buildsSlowly', 'fullFromStart'], ['buildsSlowly', 'withBreakouts'], ['fullFromStart', 'withBreakouts'],
  ['buildsSlowly', 'fullFromStart', 'withBreakouts'], ['withBreakouts', 'withBreakouts', 'buildsSlowly']];
for (const template of ROLL_TEMPLATES) for (const style of ['nope', 'psych']) for (const development of DEV_SETS) for (const targetBars of [24, 48, 96, 192]) for (const structure of [0.6, 1])
  for (let seed = 1; seed <= 5; seed++) rollTwice({ template, style, targetBars, feel: { structure }, seed, tags: { development } }, seed);
// 3. What a branch needs that the product does not reach: arguments of every kind (each field alone, the others as BASE), and a previous form of every kind
const ROLL_BASE = { template: 'pop', style: 'funk', targetBars: 48, seed: 3 };
[null, 0, 'x', true, [], {}, [ROLL_BASE], { template: 'pop', targetBars: 96 }].forEach(roll);
const rollWith = (fields, seeds = [3]) => seeds.forEach((seed) => roll({ ...ROLL_BASE, seed, ...fields }));
[undefined, null, 'auto', 'nope', '', 5, true, [], {}, ['pop'], 'Pop', 'toString', 'jam', 'blues'].forEach((template) => rollWith({ template }, [1, 2, 3]));
[undefined, null, 5, '', 'nope', 'toString', '__proto__', 'constructor', 'hasOwnProperty', ['funk'], {}, true, ...Object.keys(STYLE_TEMPLATE)].forEach((style) => rollWith({ template: 'auto', style }, [1, 2]));
[undefined, null, 'x', '48', true, [], {}, 0, -5, 10, 24, 28, 30, 40, 48.5, 80, 112, 144, 160, 1000, 1e308, -1e308, 5e-324, 24.0000001].forEach((targetBars) =>
  ['auto', 'pop', 'blues'].forEach((template) => rollWith({ template, targetBars }, [1, 2])));
[undefined, null, 0, 'x', true, [], [0.5], {}, { structure: -1 }, { structure: 2 }, { structure: 0.3 }, { structure: 1e308 }, { structure: '0.8' }, { structure: null }, { structure: true }, { dynamics: 1.3 },
  { dynamics: 5 }, { dynamics: -3 }, { pauses: 0.1, randomness: 0.9 }, { structure: 0.45, dynamics: 0.2, pauses: 1, randomness: 0 }, { structure: 0.3, extra: 1 }, { structure: [0.5] }].forEach((feel) =>
  ['pop', 'rock', 'blues'].forEach((template) => rollWith({ template, feel }, [1, 2, 3, 4])));
[undefined, null, 0, 1, -1, 1.5, 0.5, -0.5, 2 ** 31, 2 ** 32, 2 ** 32 + 7, 2 ** 32 - 1, 4294967296.5, 2 ** 53, -(2 ** 53), 1e300, -1e300, 1e308, '5', true, [], [5], {}, '', 'x'].forEach((seed) =>
  ['auto', 'rock'].forEach((template) => roll({ ...ROLL_BASE, template, targetBars: 96, seed })));
[undefined, null, 5, 'x', [], {}, { development: null }, { development: 'buildsSlowly' }, { development: {} }, { development: [] }, { development: [5, null, 'x', ['buildsSlowly'], {}, true] }, { development: ['buildsSlowly', 5] },
  { development: ['toString', 'constructor', '__proto__', 'hasOwnProperty'] }, { development: ['buildsSlowly', 'buildsSlowly'] }, { development: ['fullFromStart', 'buildsSlowly'] }, { development: ['buildsSlowly'], mood: ['x'] }].forEach((tags) =>
  ['auto', 'pop'].forEach((template) => ['nope', 'funk'].forEach((style) => rollWith({ template, style, tags }, [1, 2]))));
// every single part locked, the last, the first and the last, two next to each other, every second, all, none: of forms of every template, with the same template and another one
for (const [t, template] of ['jam', 'pop', 'buildDrop', 'blues', 'rock'].entries()) for (const targetBars of [32, 96]) for (let seed = 1; seed <= 6; seed++) {
  const args = { template, targetBars, seed, feel: { structure: 0.6 } };
  const first = roll(args);
  const n = first.sections.length, all = Array.from({ length: n }, (_, i) => i);
  const patterns = [...all.slice(0, 12).map((i) => [i]), [n - 1], [0, n - 1], [1, 2], all, all.filter((i) => i % 2), [], [n - 2, n - 1]];
  for (const locks of patterns) {
    const previous = { ...first, sections: first.sections.map((s, i) => (locks.includes(i) ? { ...s, locked: true } : s)) };
    for (const other of [template, ROLL_TEMPLATES[(t + 2) % 6]]) roll({ ...args, template: other, previous });
  }
}
const locked = (type, bars, extra) => ({ type, bars, locked: true, ...extra });
const PREVIOUS = [
  { sections: Array.from({ length: 64 }, () => locked('verse', 8)) }, // 64 locked parts, 512 bars
  { sections: Array.from({ length: 64 }, () => locked('verse', 64)) }, // each valid, together 4096 bars
  { sections: Array.from({ length: 70 }, () => locked('verse', 4)) }, // beyond the parts: the web reads 64 of them
  { sections: Array.from({ length: 9 }, () => locked('chorus', 64)) },
  { sections: [locked('outro', 8), locked('intro', 4), locked('bridge', 4), locked('chorus', 8)] },
  { sections: [locked('intro', 4)] }, { sections: [locked('outro', 4)] }, { sections: [locked('bridge', 8)] }, { sections: [locked('break', 8), locked('build', 4)] },
  { sections: [locked('verse', 8, { level: -3, density: 0.5, transition: 'roll', crash: true, junk: 1 }), locked('chorus', 8, { level: null, density: null, transition: null })], feel: { structure: 0.1 }, template: 'blues', auto: true },
  { sections: [locked('nope', 8), locked('verse', 0), locked('verse', 65), locked('verse', 2.5), locked('verse', 8, { level: 5 }), locked('verse', 8, { transition: 'x' }), locked('verse', 8, { crash: 1 }),
    locked('verse', 8, { density: -2 }), locked('verse', 8, { locked: 'yes' }), { type: 'verse', bars: 8, locked: 'true' }, { type: 'verse', bars: 8, locked: 1 }, { type: 'verse', bars: 8 }, locked('chorus', 8)] },
  { sections: [null, 5, 'x', [], { locked: true }, locked('verse', 8)] }, { sections: 'x' }, { sections: {} }, { sections: null }, [], 'x', 5, true, {}, null,
  // one part longer than a small target allows (nothing is left to take away), two bridges (a guard rail the roll cannot mend), parts so short that the draw falls far under the target
  { sections: [locked('verse', 64)] }, { sections: [locked('chorus', 64)] }, { sections: [locked('verse', 32)] },
  { sections: [locked('verse', 8), locked('chorus', 8), locked('bridge', 4), locked('chorus', 8), locked('bridge', 4), locked('chorus', 8)] },
  { sections: [locked('verse', 1)] }, { sections: [locked('verse', 4)] }, { sections: [locked('verse', 2), locked('chorus', 2)] }, { sections: [locked('intro', 2), locked('verse', 4), locked('chorus', 4)] },
];
for (const previous of PREVIOUS) for (const template of [...TEMPLATE_IDS]) for (const targetBars of [24, 96, 192]) for (const feel of [undefined, { structure: 0 }]) rollWith({ template, targetBars, previous, feel }, [1, 2]);
// previous forms of random parts, locked or not (a small generator of its own: the cases must not change from run to run): the draw falls under the target or far above it, and the fit has to grow parts
let lcg = 12345;
const random = () => { lcg = (Math.imul(lcg, 1664525) + 1013904223) >>> 0; return lcg / 4294967296; };
const choose = (list) => list[Math.floor(random() * list.length)];
for (let i = 0; i < 2000; i++) {
  const sections = Array.from({ length: 1 + Math.floor(random() * 10) }, () => ({ type: choose(PART_TYPES), bars: choose([1, 2, 3, 4, 8, 12, 16, 32, 64]), locked: random() < 0.75 }));
  roll({ template: choose(TEMPLATE_IDS), targetBars: choose(TARGET_SIZES), seed: 1 + Math.floor(random() * 50), feel: { structure: choose([0, 0.3, 0.6, 1]) }, previous: { sections } });
}

// Inputs that make a branch of form-roll.js matter, which random forms reach rarely or not at all. They are found by probes: copies of form-roll.js outside src/ (written to a temporary
// directory), one that counts how often the type search of assignTypes runs into its budget, and for each other branch one without it. The first inputs of a fixed stream (or list)
// of candidates on which the copy without the branch answers otherwise than the real function are kept: a core without the branch fails on them. The export fails if a family finds too few.
// The branches: the cut of a previous form to 64 parts, the bridge, the fit and the unit growth at 64 parts, the `ok` of the score, the filler of 8 bars, the growth of a main part.
const probeDirectory = mkdtempSync(join(tmpdir(), 'btg-probe-'));
const probeSource = readFileSync(join(src, 'core/form-roll.js'), 'utf8').replace(/from '(\.\/[^']+)'/g, (match, path) => `from '${pathToFileURL(join(src, 'core', path)).href}'`);
const probeVariant = async (name, swaps) => {
  let text = probeSource;
  for (const [from, to] of swaps) {
    if (!text.includes(from)) throw new Error(`form-roll.js no longer has "${from}": the probe "${name}" cannot be made`);
    text = text.replace(from, to);
  }
  writeFileSync(join(probeDirectory, `${name}.mjs`), text);
  return import(pathToFileURL(join(probeDirectory, `${name}.mjs`)).href);
};
globalThis.btgBudgetOverruns = 0;
const counting = await probeVariant('counting', [['if (++nodes > SEARCH_BUDGET) return false;', 'if (++nodes > SEARCH_BUDGET) { globalThis.btgBudgetOverruns++; return false; }']]);
const WITHOUT = {
  cut: [['.slice(0, FORM_LIMITS.parts)', '']],
  bridgeParts: [['sections.length >= FORM_LIMITS.parts ||', '']],
  rangeParts: [['diff > 0 && items.length < FORM_LIMITS.parts', 'diff > 0']],
  unitParts: [['if (!unit || items.length >= FORM_LIMITS.parts) return;', 'if (!unit) return;']],
  scoreOk: [[' + (ok ? 0 : 1) }', ' }']],
  fillerOptions: [['lengthOptions([PHRASE, 2 * FILLER_BARS])', 'lengthOptions([PHRASE, FILLER_BARS])']],
  mainFirst: [['const c = room.some(isMain) ? room.filter(isMain) : room;', 'const c = room;']],
};
const variants = {};
for (const [name, swaps] of Object.entries(WITHOUT)) variants[name] = await probeVariant(name, swaps);
rmSync(probeDirectory, { recursive: true, force: true });
const stream = (seed) => { // a stream of its own for each family: the cases do not change from run to run
  let state = seed;
  const next = () => { state = (Math.imul(state, 1664525) + 1013904223) >>> 0; return state / 4294967296; };
  return { next, choose: (list) => list[Math.floor(next() * list.length)] };
};
const TEMPLATE_NAMES = [...TEMPLATE_IDS];
const find = (what, wanted, make, tries, hit) => {
  const found = [];
  let tried = 0;
  for (; tried < tries && found.length < wanted; tried++) {
    const args = make();
    if (hit(roundtrip(args))) found.push(args);
  }
  console.log(`  ${found.length} inputs ${what}: ${tried} candidates tried`);
  if (found.length < wanted) throw new Error(`only ${found.length} of ${wanted} inputs ${what} in ${tries} tries: form-roll.js has changed?`);
  return found;
};
const findOverruns = (wanted, make, tries) => find('run the type search into its budget', wanted, make, tries, (args) => { const before = globalThis.btgBudgetOverruns; counting.rollForm(args); return globalThis.btgBudgetOverruns > before; });
const findKills = (branch, wanted, make, tries) => find(`tell the roll without "${branch}" from the roll`, wanted, make, tries, (args) => JSON.stringify(variants[branch].rollForm(roundtrip(args))) !== JSON.stringify(rollForm(roundtrip(args))));
{
  // 1. up to 24 parts, about one in five locked: the type search of assignTypes ends at its budget of 3000 nodes (one roll of such an input ends it up to 60 times)
  const { next, choose } = stream(424242);
  const overruns = findOverruns(24, () => ({ template: choose(TEMPLATE_NAMES), targetBars: choose(TARGET_SIZES), seed: 1 + Math.floor(next() * 50), feel: { structure: choose([0, 0.3, 0.6, 1]) },
    previous: { sections: Array.from({ length: 1 + Math.floor(next() * 24) }, () => ({ type: choose(PART_TYPES), bars: choose([1, 2, 3, 4, 8, 12, 16, 32, 64]), locked: next() < 0.2 })) } }), 40000);
  if (new Set(overruns.map((a) => a.template)).size < 3 || new Set(overruns.map((a) => a.targetBars)).size < 3) throw new Error('the inputs of the search budget are of too few templates or targets');
  overruns.forEach(roll);
}
{
  // 2. the limits of 64 parts, in a previous form of 20 to 70 places, most of them locked, 1 to 4 bars: the fit meets exactly 64 parts with bars still to add (fitInRange, and
  // fitAnyLength for a unit: blues), a bridge would be the 65th part, and a locked part stands beyond the 64th place (the cut of lockedParts)
  const { next, choose } = stream(31337);
  const make = (lengths, shares) => () => {
    const mixed = next() < 0.5, lockedShare = choose(shares);
    const sections = Array.from({ length: choose(lengths) }, (_, i) => ({ type: mixed ? choose(['intro', 'verse', 'build', 'chorus', 'break', 'outro']) : i % 2 ? 'chorus' : 'verse', bars: choose([1, 1, 2, 3, 4]), locked: next() < lockedShare }));
    return { template: choose(TEMPLATE_NAMES), targetBars: choose([64, 96, 128, 192]), seed: 1 + Math.floor(next() * 50), feel: { structure: choose([0, 0.3, 0.6, 1]) }, previous: { sections } };
  };
  const nearly64 = make([20, 30, 40, 50, 55, 58, 60, 62, 63, 64], [0.5, 0.8, 0.95, 1]);
  findKills('rangeParts', 3, nearly64, 40000).forEach(roll);
  findKills('unitParts', 4, nearly64, 40000).forEach(roll);
  // (verses and choruses of 1 or 2 bars, template pop or rock: the only ones with a bridge)
  const bridgeForms = ['pop', 'rock'].flatMap((template) => [50, 52, 54, 56, 57, 58, 59, 60, 61, 62, 63, 64].flatMap((places) => [128, 192].flatMap((targetBars) =>
    Array.from({ length: 6 }, (_, i) => i + 1).flatMap((seed) => [1, 2].map((bars) => ({ template, targetBars, seed, previous: { sections: Array.from({ length: places }, (_, i) => locked(i % 2 ? 'chorus' : 'verse', bars)) } }))))));
  let candidate = 0;
  findKills('bridgeParts', 3, () => bridgeForms[candidate++], bridgeForms.length).forEach(roll);
  const cutForm = () => ({ template: choose(['pop', 'rock']), targetBars: choose([96, 128]), seed: 1 + Math.floor(next() * 50), feel: { structure: choose([0.6, 1]) },
    previous: { sections: Array.from({ length: choose([65, 66, 70]) }, (_, i) => ({ type: i % 2 ? 'chorus' : 'verse', bars: choose([1, 1, 2]), locked: next() < choose([0.8, 0.9, 0.95]) })) } });
  findKills('cut', 6, cutForm, 40000).forEach(roll);
}
{
  // 3. one to three locked parts of a kind that does not fit where it stands (a bridge, an intro or an outro in the middle, a break), among free ones: the type search fails
  // while the guard rails count no fault and the length is right
  // (the shapes: places, and the locked parts of them as [place, type, bars]; every shape with the three templates, four targets, structure 0.6 and 1, seeds 1 to 50)
  const SHAPES = [[4, [[1, 'chorus', 48], [3, 'bridge', 12]]], [6, [[2, 'intro', 24], [3, 'intro', 8], [5, 'bridge', 24]]], [10, [[1, 'intro', 48], [4, 'break', 8]]],
    [13, [[0, 'chorus', 16], [1, 'verse', 4], [2, 'outro', 3], [5, 'break', 2]]], [6, [[5, 'outro', 1]]]];
  const candidates = SHAPES.flatMap(([places, locks]) => ['buildDrop', 'rock', 'pop'].flatMap((template) => [32, 48, 64, 96].flatMap((targetBars) => [0.6, 1].flatMap((structure) =>
    Array.from({ length: 50 }, (_, i) => ({ template, targetBars, seed: i + 1, feel: { structure },
      previous: { sections: Array.from({ length: places }, (_, place) => { const lock = locks.find(([at]) => at === place); return lock ? { type: lock[1], bars: lock[2], locked: true } : { type: 'verse', bars: 8, locked: false }; }) } }))))));
  let candidate = 0;
  findKills('scoreOk', 5, () => candidates[candidate++], candidates.length).forEach(roll);
}
{
  // 4. one locked outro of 1 bar behind four to nine places: the draw has fewer parts than there are places before it, so the places are filled with fillers of 8 bars, and the fit has bars to add
  const candidates = [4, 5, 6, 7, 8, 9].flatMap((places) => ['buildDrop', 'rock', 'pop'].flatMap((template) => [32, 48, 64, 96, 128].flatMap((targetBars) => [0.6, 1].flatMap((structure) =>
    Array.from({ length: 50 }, (_, i) => ({ template, targetBars, seed: i + 1, feel: { structure },
      previous: { sections: Array.from({ length: places }, (_, place) => (place === places - 1 ? { type: 'outro', bars: 1, locked: true } : { type: 'verse', bars: 8, locked: false })) } }))))));
  let candidate = 0;
  findKills('fillerOptions', 3, () => candidates[candidate++], candidates.length).forEach(roll);
}
{
  // 5. the fit has to grow parts, and has a main part (verse, chorus) and another one to choose from: one to four locked parts, any type, any length
  const { next, choose } = stream(2468);
  // (build & drop has the parts of every kind: the build and the break are no main parts)
  findKills('mainFirst', 6, () => ({ template: 'buildDrop', targetBars: choose([64, 96, 128, 192]), seed: 1 + Math.floor(next() * 50), feel: { structure: choose([0, 0.3, 0.6]) },
    previous: { sections: Array.from({ length: 1 + Math.floor(next() * 3) }, () => ({ type: choose(PART_TYPES), bars: choose([2, 3, 4, 6, 8, 12, 16, 24, 32]), locked: true })) } }), 20000).forEach(roll);
}
// The budget again, by hand: the input of the review (ten free parts before a locked part of 64 bars; the roll ends the search 63 times) and its family: n free parts, then a locked break or
// build of 64 bars, rock and pop, targets 48, 96 and 192, seeds 1 to 5
const FREE_TYPES = ['break', 'build', 'outro', 'outro', 'outro', 'build', 'intro', 'outro', 'bridge', 'break'];
roll({ template: 'rock', targetBars: 96, seed: 18, feel: { structure: 1 }, previous: { sections: [...[4, 4, 32, 32, 32, 12, 16, 12, 16, 4].map((bars, i) => ({ type: FREE_TYPES[i], bars })), locked('break', 64)] } });
for (const n of [6, 8, 10, 12]) for (const last of ['break', 'build']) for (const template of ['rock', 'pop']) for (const targetBars of [48, 96, 192]) for (let seed = 1; seed <= 5; seed++)
  roll({ template, targetBars, seed, feel: { structure: 1 }, previous: { sections: [...Array.from({ length: n }, (_, i) => ({ type: FREE_TYPES[i % 10], bars: 4 })), locked(last, 64)] } });
// The limits of 64 parts in rolling: a previous of 66 locked parts of 1 to 3 bars, the last two free (the web reads 64 of the parts; the roll appends behind the 64th); each template at 192 bars
// with 64 locked parts of 1 bar (the draw is appended behind the last lock and only the final cut to 64 parts removes it), the parts all verses and alternating verse and chorus
roll({ template: 'rock', targetBars: 128, seed: 18, feel: { structure: 0.6 }, previous: { sections: Array.from({ length: 66 }, (_, i) => ({ type: i % 2 ? 'chorus' : 'verse', bars: 1 + (i % 3), locked: i < 64 })) } });
for (const template of TEMPLATE_IDS) for (let seed = 1; seed <= 3; seed++) for (const alternating of [false, true])
  roll({ template, targetBars: 192, seed, previous: { sections: Array.from({ length: 64 }, (_, i) => locked(alternating && i % 2 ? 'chorus' : 'verse', 1)) } });
// blues: locked parts that leave the total 1 to 11 bars from a multiple of its unit of 12 (the total is the target within 5 or 6 bars)
for (const targetBars of TARGET_SIZES) for (const at of [0, 1, 2]) for (let bars = 1; bars <= 11; bars++) for (let seed = 1; seed <= 3; seed++)
  roll({ template: 'blues', targetBars, seed, previous: { sections: Array.from({ length: at + 1 }, (_, i) => (i === at ? locked('verse', bars) : { type: 'verse', bars: 12 })) } });

// resolveTemplate: the template (or auto), the style and the tags, each of every kind
const RT_STYLES = [undefined, null, ...Object.keys(STYLE_TEMPLATE), 'nope', '', 5, 'toString', '__proto__', 'constructor', 'hasOwnProperty', ['funk'], {}, true];
const RT_TAGS = [undefined, null, 5, 'x', [], {}, { development: ['buildsSlowly'] }, { development: ['fullFromStart'] }, { development: ['buildsSlowly', 'fullFromStart'] }, { development: ['withBreakouts'] },
  { development: ['withBreakouts', 'buildsSlowly'] }, { development: 'buildsSlowly' }, { development: [5, 'buildsSlowly'] }, { development: null }, { development: {} }];
for (const template of [undefined, null, 'auto', ...TEMPLATE_IDS, 'nope', '', 5, true, [], {}, ['pop'], 'Pop', 'AUTO', 'toString', '__proto__']) for (const style of RT_STYLES) for (const tags of RT_TAGS) {
  const input = roundtrip({ template, style, tags });
  cases.push({ fn: 'resolveTemplate', in: input, out: resolveTemplate(input.template, input.style, input.tags) });
}

// The editing. A case is { form, index, patch | locked | dir }; the web gets the form as JSON and the patch and `locked` as they are (with their `undefined`s)
const CALLS = { limits: ({ form, index }) => limits(form, index), editPart: ({ form, index, patch }) => editPart(form, index, patch), setLocked: ({ form, index, locked }) => setLocked(form, index, locked),
  addPart: ({ form }) => addPart(form), copyPart: ({ form, index }) => copyPart(form, index), deletePart: ({ form, index }) => deletePart(form, index), movePart: ({ form, index, dir }) => movePart(form, index, dir) };
const edit = (fn, input) => {
  const encoded = { ...input };
  if (input.patch) encoded.patch = Object.fromEntries(Object.entries(input.patch).map(([k, v]) => [k, v === undefined ? { $undefined: true } : v]));
  if ('locked' in input && input.locked === undefined) encoded.locked = { $undefined: true };
  let out;
  try { out = CALLS[fn]({ ...input, form: roundtrip(input.form) }); } catch { out = { threw: true }; }
  cases.push({ fn, in: encoded, out });
};
// 30 rolled forms, a fixed choice over the templates, styles, sizes and seeds; the odd ones with every third part locked
const EDIT_FORMS = Array.from({ length: 30 }, (_, i) => {
  const form = rollForm({ template: ROLL_TEMPLATES[i % 6], style: Object.keys(STYLE_TEMPLATE)[i % 9], targetBars: TARGET_SIZES[(i * 3) % 7], seed: 1 + i * 7, feel: { structure: [0.6, 1, 0.3][i % 3] } });
  return i % 2 ? lockEvery(form, 3, i % 3) : form;
});
const patchesFor = (part) => [
  ...[...PART_TYPES, 'x', null, undefined, 5].map((type) => ({ type })),
  ...[1, 2, part.bars - 1, part.bars + 1, 64, 65, 0, -1, 2.5, 0.4, 1e9, null, undefined].map((bars) => ({ bars })),
  ...[-24, -25, -3.3, 0, 1, null, 'x', undefined].map((level) => ({ level })), ...[-1, -2, 0.5, 1, 2, null, '0.5', undefined].map((density) => ({ density })),
  ...[...TRANSITIONS, 'x', null, undefined].map((transition) => ({ transition })), ...[true, false, 'x', null, undefined].map((crash) => ({ crash })),
  {}, { locked: true }, { foo: 1 }, { type: 'chorus', bars: 12, level: -2, density: 0.3, transition: 'roll', crash: true }, { level: undefined, density: undefined }, { type: 'bridge', transition: undefined },
  { bars: 7, extra: 1 }, { type: 'verse', bars: null }, { bars: 4, level: 'x' },
];
const OUTSIDE = (n) => [-1, n, n + 1, 1.5, 1e9, -0.5]; // an index that is no part
for (const form of EDIT_FORMS) {
  const n = form.sections.length;
  form.sections.forEach((part, index) => {
    for (const patch of patchesFor(part)) edit('editPart', { form, index, patch });
    for (const locked of [true, false, undefined, null, 1, 'x']) edit('setLocked', { form, index, locked });
    for (const dir of [-1, 1, 0, 2, -2, 1.5, 1e9]) edit('movePart', { form, index, dir });
    for (const fn of ['copyPart', 'deletePart', 'limits']) edit(fn, { form, index });
  });
  edit('addPart', { form });
  for (const index of OUTSIDE(n)) {
    for (const fn of ['copyPart', 'deletePart', 'limits']) edit(fn, { form, index });
    edit('setLocked', { form, index, locked: true }); edit('editPart', { form, index, patch: { type: 'chorus' } });
    for (const dir of [1, -1]) edit('movePart', { form, index, dir });
  }
}
// the limits: 64 parts, a part of 64 bars, 512 bars, the room for one more part of 8 bars to the bar, the first and the last part, the only part
const sec = (type, bars, extra) => ({ type, bars, ...extra });
const formOf = (sections) => ({ template: 'pop', auto: false, feel: { structure: 0.6, dynamics: 0.6, pauses: 0.4, randomness: 0.5 }, sections });
const times = (n, make) => Array.from({ length: n }, (_, i) => make(i));
const LIMIT_FORMS = [
  formOf(times(64, (i) => sec(i % 2 ? 'chorus' : 'verse', 8, i % 3 === 0 ? { locked: true } : {}))), // 64 parts, 512 bars
  formOf(times(64, () => sec('verse', 1))), // 64 parts, 64 bars
  formOf([...times(63, () => sec('verse', 1)), sec('chorus', 64)]), // 64 parts, 127 bars, one of 64
  formOf([...times(62, () => sec('verse', 8)), sec('chorus', 7)]), // 63 parts, 503 bars: room for 8 (511)
  formOf([...times(62, () => sec('verse', 8)), sec('chorus', 8)]), // 504 bars: room for exactly 8
  formOf([...times(62, () => sec('verse', 8)), sec('chorus', 9)]), // 505 bars: none
  formOf(times(8, () => sec('verse', 64))), // 512 bars in 8 parts of 64
  formOf([...times(7, () => sec('verse', 64)), sec('outro', 63)]), // 511 bars
  formOf([...times(7, () => sec('verse', 64)), sec('outro', 62)]), // 510 bars
  formOf([sec('verse', 64)]), formOf([sec('verse', 1)]), formOf([sec('verse', 8, { locked: true })]), formOf([sec('intro', 2), sec('outro', 2)]),
  formOf(times(65, () => sec('verse', 1))), // beyond the parts of a valid form
];
const LIMIT_PATCHES = (part) => [{ bars: part.bars + 1 }, { bars: part.bars - 1 }, { bars: 64 }, { bars: 1 }, { type: 'chorus' }, { level: -5 }, { level: undefined }, {}];
for (const form of LIMIT_FORMS) {
  const n = form.sections.length;
  form.sections.forEach((part, index) => {
    for (const patch of LIMIT_PATCHES(part)) edit('editPart', { form, index, patch });
    for (const locked of [true, false]) edit('setLocked', { form, index, locked });
    for (const dir of [-1, 1]) edit('movePart', { form, index, dir });
    for (const fn of ['copyPart', 'deletePart', 'limits']) edit(fn, { form, index });
  });
  edit('addPart', { form });
  for (const index of OUTSIDE(n)) for (const fn of ['copyPart', 'deletePart', 'limits']) edit(fn, { form, index });
}
// parts that are no parts, forms that are none: what the web does with them (a form without a list of parts throws)
const ODD_FORMS = [
  { sections: [{ type: 'verse' }] }, { sections: [{ type: 'verse', bars: 8 }, null, { type: 'chorus', bars: 8 }] }, { sections: [5, 'x', [], {}, 0, '', false] }, { sections: [{ type: 'verse', bars: 8 }], feel: { dynamics: 9 } },
  { sections: [{ type: 'verse', bars: 8, level: 5 }] }, { sections: [{ type: 'nope', bars: 8 }] }, { sections: [{ type: 'verse', bars: 1.5 }] }, { sections: [{ type: 'verse', bars: null }] },
  { sections: [{ type: 'verse', bars: 8 }], extra: 1, template: 'pop', auto: true, feel: null }, { sections: [{ type: 'verse', bars: 8 }] }, { sections: [] }, { sections: [{ type: 'verse', bars: 600 }] },
  { sections: [{ type: 'verse', bars: 8, locked: 'yes' }, { type: 'chorus', bars: 8, locked: null }] }, { sections: [{ type: 'verse', bars: 8, level: -3, density: 0.2, transition: 'roll', crash: true, extra: 1 }] },
  null, undefined, 0, 'x', true, [], {}, { sections: null }, { sections: undefined }, [{ type: 'verse', bars: 8 }],
];
for (const form of ODD_FORMS) for (const index of [0, 1, 2, 5, -1])
  for (const input of [{ patch: { type: 'chorus' } }, { patch: { bars: 4 } }, { patch: { level: -3 } }, { patch: { transition: 'roll' } }, { patch: {} }, { patch: { level: undefined } }]) edit('editPart', { form, index, ...input });
for (const form of ODD_FORMS) for (const index of [0, 1, 2, -1]) {
  for (const fn of ['copyPart', 'deletePart', 'limits']) edit(fn, { form, index });
  for (const locked of [true, undefined, null]) edit('setLocked', { form, index, locked });
  for (const dir of [-1, 1, 0]) edit('movePart', { form, index, dir });
}
for (const form of ODD_FORMS) edit('addPart', { form });

// Task 28: the sound model's logic (timbre.js, voices.js, tags.js, ui/tag-effects.js, ui/organ-tuning.js). resolveTimbre and resolveTrackTimbre sum in the
// order the tags are named, which a json value in the test would sort: their `in` is the TEXT of the tags or of the track, and where the web throws (an unknown
// tag) the output is { threw: true } (attempt). The other functions never throw in the web on what the cases hold (the export fails if one does); a field a case
// leaves out is undefined in the web, null in the core.
const { TAG_CATEGORIES, isSoundOnlyChange } = await load('core/tags.js');
const { resolveTimbre, resolveTrackTimbre } = await load('core/timbre.js');
const { usesTimbreField } = await load('core/voices.js');
const { isValidForm } = await load('core/form.js');
const { tagEffect } = await load('ui/tag-effects.js');
const { organTuning, presetDrive, LESLIE_MODES, DEFAULT_ORGAN } = await load('ui/organ-tuning.js');
const { TIMBRE_EFFECTS } = await load('core/timbre-effects.js');

const TAG_LIST = TAG_CATEGORIES.flatMap((c) => c.tags.map((tag) => ({ category: c.id, tag })));
const ALL_TAG_IDS = TAG_LIST.map((t) => t.tag);
const EMPTY_TAGS = Object.fromEntries(TAG_CATEGORIES.map((c) => [c.id, []]));
const FULL_TAGS = Object.fromEntries(TAG_CATEGORIES.map((c) => [c.id, [...c.tags]]));
const tagsWithout = (tags, tag) => Object.fromEntries(Object.entries(tags).map(([c, list]) => [c, list.filter((x) => x !== tag)]));
const alone = ({ category, tag }) => ({ [category]: [tag] });
// 200 random sets from a fixed seed: some categories, in a random order, each with some of its tags in a random order, now and then one tag twice (the sum goes in the order named)
const tagRng = createRng(2028).fork('tag-sets');
const shuffled = (list) => {
  const a = [...list];
  for (let i = a.length - 1; i > 0; i--) { const j = Math.floor(tagRng.next() * (i + 1)); [a[i], a[j]] = [a[j], a[i]]; }
  return a;
};
const randomTags = () => Object.fromEntries(shuffled(TAG_CATEGORIES.filter(() => tagRng.next() < 0.75))
  .map((c) => [c.id, shuffled(c.tags.filter(() => tagRng.next() < 0.45)).concat(tagRng.next() < 0.1 ? c.tags.slice(0, 1) : [])]));
const RANDOM_TAGS = Array.from({ length: 200 }, randomTags);
const BAD_TAG_SETS = [[], [[]], ['x'], 'x', '', 5, 0, true, false, { nope: [] }, { nope: ['driving'] }, { drums: ['nope'] }, { drums: ['punchy'] }, { drums: 'driving' }, { drums: '' }, { drums: 5 }, { drums: null },
  { drums: {} }, { drums: [5] }, { drums: [null] }, { drums: [['driving']] }, { drums: ['driving'], nope: [] }, { mood: ['dark'], drums: 'x' }, { toString: [] }, { 1: [] }, { drums: ['toString'] },
  { drums: ['driving'], bass: ['nope'] }, { drums: [''] }];

// resolveTimbre: every tag alone, every style's tags, the 200 random sets, nothing, all, a tag twice (also in another order), what the web throws on
add('resolveTimbre', attempt((text) => resolveTimbre(JSON.parse(text))), texts([...TAG_LIST.map(alone), ...STYLE_PRESETS.map((p) => p.tags), ...RANDOM_TAGS, {}, null, EMPTY_TAGS, FULL_TAGS,
  { drums: ['driving', 'driving'] }, { mood: ['dark', 'warm'], synths: ['warm'] }, { synths: ['warm'], mood: ['dark', 'warm'] }, { mood: ['warm', 'dark'] },
  { padSound: ['airy', 'glassy', 'thick', 'airy'] }, { drumSound: ['punchy', 'boomy', 'snappy', 'crisp', 'roomy'], mood: ['dark'], chordSound: ['ringing', 'mellow', 'biting'] },
  { chordSound: ['mellow', 'ringing'] }, { chordSound: ['ringing', 'mellow'] }, { mood: ['bright'], bassSound: ['sub', 'round'] }, { bassSound: ['round', 'sub'], mood: ['bright'] },
  ...BAD_TAG_SETS]));

// resolveTrackTimbre: a track of each style, the parity set's tracks as they are and with variety off; seeds 1 to 10, variety on and off, with and without tags; the knobs set by hand
const SPREAD = [...new Map(parityTracks.map((t) => [JSON.stringify(t.tags), t])).values()]; // the first track of each distinct set of tags
const FIELD_PATHS = Object.entries(DEFAULT_TIMBRE).flatMap(([group, fields]) => Object.keys(fields).map((field) => [group, field]));
const levelOf = (group, v) => Object.fromEntries(Object.keys(DEFAULT_TIMBRE[group]).map((field) => [field, v]));
const KNOB_SETS = [
  ...FIELD_PATHS.flatMap(([group, field]) => [0, 0.5, 1].map((v) => ({ [group]: { [field]: v } }))), // one knob
  ...Object.keys(DEFAULT_TIMBRE).flatMap((group) => [0, 0.5, 1].map((v) => ({ [group]: levelOf(group, v) }))), // a group
  ...[0, 0.5, 1].map((v) => Object.fromEntries(Object.keys(DEFAULT_TIMBRE).map((group) => [group, levelOf(group, v)]))), // all 47
  ...[0, 1, 2].map((offset) => { // every third knob, the values going 0, 0.5, 1
    const out = {};
    FIELD_PATHS.forEach(([group, field], i) => { if (i % 3 === offset) (out[group] ??= {})[field] = [0, 0.5, 1][i % 9 === offset ? 0 : i % 9 === offset + 3 ? 1 : 2]; });
    return out;
  }),
  { drums: { snareTone: 1, hatBright: 0 }, bass: { cutoff: 0.5 }, master: { echo: 0 } }, // knobs the drift moves
];
const noTags = (t) => Object.fromEntries(Object.entries(t).filter(([key]) => key !== 'tags'));
const trackTexts = texts;
add('resolveTrackTimbre', attempt((text) => resolveTrackTimbre(JSON.parse(text))), [...new Set([
  ...trackTexts(parityTracks),
  ...trackTexts(parityTracks.map((t) => ({ ...t, variety: false }))),
  ...trackTexts(SPREAD.flatMap((t) => Array.from({ length: 10 }, (_, i) => i + 1).flatMap((seed) => [true, false].flatMap((variety) =>
    [{ ...t, seed, variety }, { ...noTags(t), seed, variety: true }])))),
  ...trackTexts(SPREAD.flatMap((t) => KNOB_SETS.map((timbre) => ({ ...t, timbre })))),
  ...trackTexts(SPREAD.slice(0, 5).flatMap((t) => KNOB_SETS.map((timbre) => ({ ...t, variety: false, timbre })))),
  ...trackTexts(KNOB_SETS.map((timbre) => ({ ...noTags(SPREAD[0]), timbre }))),
  ...trackTexts(RANDOM_TAGS.flatMap((tags, i) => [{ tags, variety: true, seed: i + 1 }, { tags, variety: false, seed: i + 1 }, { tags, variety: true, seed: i + 1, timbre: KNOB_SETS[(i * 7) % KNOB_SETS.length] }])),
])]);
// the edges: what is no track, the seed of every kind, `variety` of every kind, tags that throw, a timbre of every shape
const SOUND = { tags: { drums: ['driving'], drumSound: ['punchy'], mood: ['dark'], padSound: ['airy'] } };
const SEED_KINDS = [0, 1, -1, 1.5, 2 ** 32, 2 ** 32 + 7, 2 ** 32 - 1, 2 ** 53, 1e300, -1e300, 0.1, 123456789, 'x', '5', '', null, true, false, [], [5], {}];
const BAD_TIMBRES = [null, 0, 'x', [], [0.5], {}, { drums: null }, { drums: 'x' }, { drums: [] }, { drums: { kickPunch: '0.5' } }, { drums: { kickPunch: null } }, { drums: { kickPunch: true } },
  { drums: { kickPunch: [] } }, { drums: { kickPunch: {} } }, { drums: { kickPunch: -1, kickLength: 2, snareTone: 1e308, snareSnap: -1e308 } }, { drums: { kickPunch: 0.3 }, nope: { a: 1 }, bass: { nope: 1, cutoff: 0.2 } },
  { chords: [0.1] }, { chords: { length: 0.9, brightness: 0.1 } }, { master: { echo: 0, reverb: 1, width: 0.25, roomSize: 0.75, roomWet: 0.1, brightness: 2 } }, { toString: { a: 1 }, drums: { constructor: 1 } },
  { lead: { fuzz: 0.2, overdrive: 0.4, distortion: 0.6, vibrato: 0.8, chorus: 1 } }];
add('resolveTrackTimbre', attempt((text) => resolveTrackTimbre(JSON.parse(text))), texts([
  null, 0, 1, 'x', '', true, false, [], [SOUND], {}, { tags: null }, { tags: {} }, { variety: true }, { variety: true, seed: 5 }, { tags: [] }, { tags: 'x' }, { tags: { nope: ['x'] }, variety: true, seed: 1 },
  { tags: { drums: ['nope'] } }, { ...SOUND, tags: { drums: ['punchy'] } }, { ...SOUND, tags: 5 },
  ...SEED_KINDS.flatMap((seed) => [{ ...SOUND, variety: true, seed }, { ...SOUND, variety: false, seed }]),
  ...[true, false, null, 0, 1, 'true', 'yes', [], [true], {}].map((variety) => ({ ...SOUND, variety, seed: 3 })), { ...SOUND, variety: true },
  ...BAD_TIMBRES.flatMap((timbre) => [{ ...SOUND, timbre }, { ...SOUND, variety: true, seed: 9, timbre }]),
]));

// usesTimbreField: every voice of the register on its layer against each of the 47 paths, the removed voice, voices the register does not know, voices missing, paths of every kind
const PATHS = FIELD_PATHS.map(([group, field]) => `${group}.${field}`);
const VOICE_CASES = Object.entries(VOICES).flatMap(([layer, ids]) => Object.entries(ids).map(([id, v]) => ({ layer, id, variant: v.variants[0] })));
const REMOVED = { chords: { id: 'sample', variant: 'organ' } };
const ALL_SYNTH = Object.fromEntries(Object.keys(VOICES).map((layer) => [layer, 'synth']));
const ALL_SAMPLE = Object.fromEntries(Object.keys(VOICES).map((layer) => [layer, { id: 'sample', variant: VOICES[layer].sample.variants[0] }]));
const ODD_VOICES = [null, 0, 'x', true, [], {}, { nope: 1 }, { chords: 'nope' }, { chords: { id: 'organ', variant: 'zzz' } }, { chords: { id: 'organ' } }, { drums: 5 }, { bass: ['string'] }, { pad: { id: 'sample', variant: 'warm' } },
  { drums: 'toString' }, { chords: { id: 'sample', variant: 'organ', extra: 1 } }, { chords: 'sample/organ' }, { bass: 'string', chords: 'string' }];
const ODD_PATHS = ['x', '', 'drums', 'bass', 'drums.', '.room', '.', 'drums.room.x', 'bass.fuzz.x', 'master.echo', 'master', 'lead.fuzz', 'lead.x', 'percussion.x', 'percussion.fuzz', 'Drums.room', 'constructor', 'toString.x',
  '__proto__.x', 'drums.fuzz', 'pad.chorus', 'chords.chorus', 'chords.vibrato', 'chords.overdrive', 'bass.distortion', 'drums.vibrato', 'chords.length.x', 'chords.nope', 'nope.room', 'drums room', 'drums,room',
  null, 5, 1.5, true, false, [], ['drums.room'], ['drums', 'room'], [['bass.cutoff']], {}, { room: 1 }];
add('usesTimbreField', ({ voices, path }) => usesTimbreField(voices, path), [
  ...VOICE_CASES.flatMap(({ layer, id, variant }) => PATHS.map((path) => ({ voices: { [layer]: { id, variant } }, path }))),
  ...VOICE_CASES.flatMap(({ layer, id }) => PATHS.filter((p) => p.startsWith(`${layer}.`)).map((path) => ({ voices: { [layer]: id }, path }))),
  ...PATHS.flatMap((path) => [ALL_SYNTH, ALL_SAMPLE, REMOVED, { chords: 'organ' }, { bass: 'string', chords: 'string' }].map((voices) => ({ voices, path }))),
  ...ODD_VOICES.flatMap((voices) => PATHS.map((path) => ({ voices, path }))), ...PATHS.map((path) => ({ path })),
  ...ODD_PATHS.flatMap((path) => [undefined, ALL_SYNTH, ALL_SAMPLE, { chords: 'organ' }].map((voices) => ({ voices, path }))), { voices: ALL_SYNTH }, {},
]);

// isSoundOnlyChange: each tag added and removed alone against an empty and a full set, every pair of tags, 200 random pairs, equal sets and sets in another order, and what is no set of tags
const RANDOM_PAIRS = Array.from({ length: 200 }, (_, i) => {
  const prev = randomTags();
  if (i % 2) return { prev, next: randomTags() };
  const next = structuredClone(prev), cat = TAG_CATEGORIES[Math.floor(tagRng.next() * TAG_CATEGORIES.length)];
  const list = (next[cat.id] ??= []), tag = cat.tags[Math.floor(tagRng.next() * cat.tags.length)];
  if (list.includes(tag)) next[cat.id] = list.filter((x) => x !== tag); else list.push(tag);
  return { prev, next };
});
const SHAPES = [null, 0, 5, 'x', '', true, false, [], [[]], [['punchy']], [['driving']], [['punchy'], ['sub']], [[], []], {}, { a: [] }, { a: 'x' }, { a: null }, { a: 5 }, { a: {} }, { a: ['punchy'] }, { a: [5] },
  { a: [null] }, { a: [true] }, { a: ['1'] }, { a: [1] }, { a: [['punchy']] }, { a: [['sub']] }, { a: [[]] }, { a: [{}] }, { a: [['x', 'y']] }, { a: ['punchy'], b: 'x' }, { a: ['punchy'], b: ['sub'] }, { b: ['punchy'], a: ['sub'] },
  { a: ['punchy', 'sub'] }, { a: ['punchy'] , b: ['punchy'] }, { nope: ['punchy'] }, { drums: ['punchy'] }, { drumSound: ['punchy'] }, { drumSound: ['punchy', 'punchy'] }, { 1: ['punchy'] }, { toString: ['punchy'] }];
// (a list that both sides share is one object in the web's Set, two in the file: the call gets the case as the file holds it)
add('isSoundOnlyChange', (input) => { const { prev, next } = JSON.parse(JSON.stringify(input)); return isSoundOnlyChange(prev, next); }, [
  ...TAG_LIST.flatMap((t) => [{ prev: EMPTY_TAGS, next: alone(t) }, { prev: alone(t), next: EMPTY_TAGS }, { prev: {}, next: alone(t) }, { prev: alone(t), next: {} },
    { prev: tagsWithout(FULL_TAGS, t.tag), next: FULL_TAGS }, { prev: FULL_TAGS, next: tagsWithout(FULL_TAGS, t.tag) }, { prev: EMPTY_TAGS, next: EMPTY_TAGS }, { prev: alone(t), next: alone(t) },
    { prev: FULL_TAGS, next: FULL_TAGS }, { prev: EMPTY_TAGS, next: FULL_TAGS }, { prev: FULL_TAGS, next: EMPTY_TAGS }]),
  ...TAG_LIST.flatMap((a) => TAG_LIST.map((b) => ({ prev: alone(a), next: alone(b) }))),
  ...RANDOM_PAIRS, ...STYLE_PRESETS.flatMap((p) => [{ prev: p.tags, next: EMPTY_TAGS }, { prev: EMPTY_TAGS, next: p.tags }, { prev: p.tags, next: { ...p.tags, drumSound: [...p.tags.drumSound, 'roomy'] } },
    { prev: p.tags, next: { ...p.tags, drumSound: [...p.tags.drumSound, 'driving'] } }]),
  { prev: { drumSound: ['punchy', 'snappy'] }, next: { drumSound: ['snappy', 'punchy'] } }, { prev: { drumSound: ['punchy'], mood: ['dark'] }, next: { mood: ['dark'], drumSound: ['punchy'] } },
  { prev: { drumSound: ['punchy', 'punchy'] }, next: { drumSound: ['punchy'] } }, { prev: { drumSound: ['punchy'], bassSound: ['punchy'] }, next: { drumSound: ['punchy'] } },
  { prev: { drums: ['loose'], mood: ['dark'] }, next: { drums: [], mood: ['dark'] } }, { prev: { drums: ['loose'] }, next: { mood: ['dark'] } }, { prev: { mood: ['dreamy'] }, next: {} }, { prev: { mood: ['dark'] }, next: { mood: ['dreamy'] } },
  { prev: { development: ['withBreakouts'] }, next: {} }, { prev: { development: ['withBreakouts'] }, next: { development: ['buildsSlowly'] } }, { prev: {}, next: { nope: ['punchy'] } }, { prev: { nope: ['punchy'] }, next: { other: ['sub'] } },
  { prev: { a: ['x'] }, next: {} }, { prev: { a: ['toString'] }, next: {} }, { prev: { a: ['constructor'] }, next: { a: ['__proto__'] } }, { prev: {}, next: { a: ['hasOwnProperty'] } },
  ...SHAPES.flatMap((shape) => [{ prev: shape, next: {} }, { prev: {}, next: shape }, { prev: shape, next: shape }, { prev: shape, next: { drumSound: ['punchy'] } }, { prev: { drumSound: ['punchy'] }, next: shape },
    { prev: shape, next: EMPTY_TAGS }, { prev: EMPTY_TAGS, next: shape }]),
  { prev: {} }, { next: {} }, {}, { prev: null, next: null }, { prev: { drumSound: ['punchy'] } }, { next: { drumSound: ['punchy'] } },
]);

// tagEffect: every tag against tracks without a form, with a valid one and with one that is not, with voices that use the knobs a tag moves and voices that do not, with a knob set by hand, and odd tags
const FORM_OK = { sections: [{ type: 'intro', bars: 2 }, { type: 'chorus', bars: 4 }] };
const FORM_BAD = { sections: [{ type: 'nope', bars: 4 }] };
if (!isValidForm(FORM_OK) || isValidForm(FORM_BAD) || isValidForm({}) || isValidForm(null)) throw new Error('the forms of the tagEffect cases are not what they claim');
const EFFECT_FORMS = [{}, { form: FORM_OK }, { form: FORM_BAD }, { form: null }, { form: 'x' }, { form: { sections: [] } }, { form: { sections: [{ type: 'verse', bars: 8 }], feel: { dynamics: 0.5 } } }];
const VOICE_SETS = [{}, { voices: ALL_SYNTH }, { voices: ALL_SAMPLE }, { voices: { bass: 'string', chords: 'string' } }, { voices: { chords: 'epiano', pad: 'sample' } }, { voices: { chords: 'organ' } },
  { voices: { drums: 'synth', bass: 'sample', chords: { id: 'sample', variant: 'organ' }, pad: 'synth' } }, { voices: null }, { voices: 'x' }];
const EFFECT_TAGS = [...ALL_TAG_IDS, 'nope', '', 'toString', 'constructor', '__proto__', 'hasOwnProperty', null, 5, true, ['punchy'], ['driving'], [['sub']], {}, { punchy: 1 }];
const KNOB_VALUES = [0.3, 0, 1, null, '0.5', [], {}, false];
const ODD_TIMBRES = ['x', [], 'abc', 5, null, true, [0.5], {}, { drums: 'x' }, { drums: [] }, { drums: null }, { chords: [] }, { chords: 'abc' }, { chords: {} }, { chords: { length: 0 } }, { chords: { length: null } }, { chords: 5 },
  { chords: [1, 2] }, { chords: { brightness: 0.5 } }, { master: { brightness: 0.2 } }, { nope: { a: 1 } },
  // a group that is a text or a list has members of its own: `length`, and a text has `sub` (bass.sub)
  { bass: 'abc' }, { bass: [] }, { bass: '' }, { pad: 'abc' }, { drums: 'abc' }, { master: [1] }, { chords: '' }, { bass: 5 }, { bass: true }, { chords: false }];
const EFFECT_PATHS = [...new Set(Object.values(TIMBRE_EFFECTS).flatMap((fx) => Object.keys(fx)))];
add('tagEffect', ({ tag, track }) => tagEffect(tag, track), [
  ...EFFECT_TAGS.flatMap((tag) => EFFECT_FORMS.flatMap((form) => VOICE_SETS.map((voices) => ({ tag, track: { ...form, ...voices } })))),
  ...ALL_TAG_IDS.flatMap((tag) => Object.keys(TIMBRE_EFFECTS[tag] ?? {}).flatMap((path) => {
    const [group, field] = path.split('.');
    return KNOB_VALUES.flatMap((value) => [{}, { voices: ALL_SYNTH }, { voices: ALL_SAMPLE }].map((voices) => ({ tag, track: { ...voices, timbre: { [group]: { [field]: value } } } })));
  })),
  ...EFFECT_TAGS.flatMap((tag) => ODD_TIMBRES.flatMap((timbre) => [{}, { voices: ALL_SYNTH }].map((voices) => ({ tag, track: { ...voices, timbre } })))),
  ...EFFECT_PATHS.flatMap((path) => { // a knob of another path than the tag moves: it blocks nothing; every tag, one other knob set
    const [group, field] = path.split('.');
    return ['punchy', 'dark', 'warm', 'ringing'].map((tag) => ({ tag, track: { timbre: { [group]: { [field]: 0.4 } }, voices: ALL_SYNTH } }));
  }),
  ...EFFECT_TAGS.flatMap((tag) => [null, 0, 'x', [], true, [FORM_OK], { form: [FORM_OK] }].map((track) => ({ tag, track }))), { tag: 'punchy' }, { track: {} }, {},
  ...ALL_TAG_IDS.map((tag) => ({ tag, track: { form: FORM_OK, voices: ALL_SYNTH, timbre: { drums: { kickPunch: 0.1, room: 0.9 }, bass: { cutoff: 0 } } } })),
]);

// organTuning: every Leslie mode (and ones that are none) against every drive, the default organ, a missing organ, what is no organ; presetDrive: every preset and what is none
const DRIVES = [null, 0, 0.25, 0.5, 0.75, 1, -0.0001, 1.0001, 2, -1, 1e-300, 0.1, '0.5', '', true, false, [], [0.5], {}];
const LESLIES = [...LESLIE_MODES, 'x', '', 'Slow', 'AUTO', null, 0, 1, true, ['slow'], ['auto'], ['off', 'fast'], {}, 'toString', 'constructor', 'hasOwnProperty'];
add('organTuning', organTuning, [DEFAULT_ORGAN, {}, null, 0, 'x', true, [], [DEFAULT_ORGAN], { drive: 0.5 }, { leslie: 'fast' }, { extra: 1 }, { leslie: 'slow', drive: 0.3, extra: 1 }, { leslie: 'auto', drive: null }, { leslie: undefined, drive: undefined },
  ...LESLIES.flatMap((leslie) => DRIVES.map((drive) => ({ leslie, drive })))]);
add('presetDrive', presetDrive, [...VOICES.chords.organ.variants, 'nope', '', null, 5, true, 'toString', 'Jazz', ['rock'], ['gospel', 'x'], {}, [], 'chords/organ/jazz', '__proto__']);

// Task 29: the session (native/core/src/session.cpp) against session-reference.mjs (state.js itself and the handlers' rules, native/PROTOKOLL.md). One case per
// sequence of actions: `in` the action texts, `out` per action { change, state, track, sound, tuning } (`track`: what the web hands its player). 1. 200 sequences of
// 30 actions from a fixed seed, each beginning with start; the draws look at the reference's state so that most actions are valid (a part of the form, a chord of the
// key, an organ to set), about one in eight is spoiled (a field missing, of another type or out of range, an unknown name, no JSON), and now and then an action sends
// the value its control shows (a repeat). 2. One sequence per action at its limits, and one of texts that are no action. The export prints how often each action came,
// how many of them the reference refused and how many were repeats.
{
  const ref = await import(new URL('./session-reference.mjs', import.meta.url).href);
  const { SCALE_NAMES } = await load('core/music.js');
  const { METERS, meterKey, groovesFor } = await load('core/grooves.js');
  const { jobsFor, LAYER_IDS, completeJobs } = await load('core/layers.js');
  const { MIX_NAMES } = await load('audio/mix.js');
  const { VOICE_LAYERS } = await load('core/voices.js');
  const { formChoice } = await load('ui/state.js');
  const stats = Object.fromEntries(ref.ACTION_NAMES.map((name) => [name, { count: 0, refused: 0, repeat: 0 }]));
  let noAction = 0; // texts without the name of an action
  const special = { failing: 0, restarts: 0, probes: 0, places: 0 }; // Task 30b: steps whose storage fails, new sessions on the same storage, export probes; places asked of position
  // what follows a new session: start, start and a resume that restores, start and a resume refused (no offer), a resume, something else
  const afterRestart = { start: 0, 'start, resume': 0, 'start, resume refused': 0, resume: 0, other: 0 };
  // Task 30b: a step is an action text; { action, fail?: 'false' | 'throw', failReads?: 'throw' }, the action with a storage whose every write fails (the core's Storage
  // returns false or throws; the web's setItem throws) or whose every read throws; { restart: true, stored?, failReads? }, a new session on the same storage (the
  // reference loads as a fresh page), after `stored` (name -> text, null removes it) replaced the stored texts, with reads that find nothing ('none') or throw ('throw')
  // if `failReads`; { probe: [key, name] }, what exportFile gives.
  const runStep = (step) => {
    if (typeof step === 'string') return ref.apply(step);
    if (step.probe) return 'probe';
    if (step.restart) {
      for (const [name, text] of Object.entries(step.stored ?? {})) ref.storage.set(name, text);
      ref.storage.failReads(step.failReads ?? false);
      try { ref.reload(); } finally { ref.storage.failReads(false); }
      return 'restart';
    }
    ref.storage.failWrites(Boolean(step.fail));
    ref.storage.failReads(step.failReads ?? false);
    try { return ref.apply(step.action); } finally { ref.storage.failWrites(false); ref.storage.failReads(false); }
  };
  // FNV-1a, 64 bits, of the text's UTF-8 bytes, in hexadecimal (two halves of 32 bits: prime 2^40 + 0x1b3)
  const fnv = (text) => {
    let hi = 0xcbf29ce4, lo = 0x84222325;
    for (const b of Buffer.from(text, 'utf8')) {
      lo = (lo ^ b) >>> 0;
      const p = lo * 0x1b3;
      hi = (hi * 0x1b3 + lo * 0x100 + Math.floor(p / 4294967296)) >>> 0;
      lo = p >>> 0;
    }
    return hi.toString(16).padStart(8, '0') + lo.toString(16).padStart(8, '0');
  };
  // every list of the tree in the order of sortItems (PROTOKOLL.md section 4 says state() gives the tree in the view's order)
  const { sortItems } = await load('core/profile-tree.js');
  const sorted = (items) => { const s = sortItems(items); return s.every((n, i) => n === items[i]) && items.every((n) => n.type !== 'folder' || sorted(n.items)); };
  // Fix wave of Phase 6 (M5): the order of an object's keys at every level, as a text ({"key":<order of its value>,...}, [<order of each entry>], nothing for a value),
  // of track() and state().track: the generator sums the tags' effects in the order of the keys of the track's text.
  const keyOrder = (v) => (Array.isArray(v) ? `[${v.map(keyOrder).join(',')}]`
    : v !== null && typeof v === 'object' ? `{${Object.keys(v).map((k) => `${JSON.stringify(k)}:${keyOrder(v[k])}`).join(',')}}` : '');
  // Fix wave of Phase 6 (I3): the places of the playback at which the step asks position(beats), from the reference's state: the start of a bar and a place inside it
  // (another bar at each step, the first at the first step), the last beat before the next change of chord and a hair before it (where the countdown's slack of 1e-9
  // decides), beyond the loop's end, and a negative place.
  const { loopBars } = await load('ui/position.js');
  const { chordIndex } = await load('core/form.js');
  const { noteToPc } = await load('core/music.js');
  const placesOf = (k) => {
    const { track } = ref.current().state;
    const length = loopBars(track);
    const starts = [0];
    for (let i = 0; i < length; i++) starts.push(starts[i] + track.bars[chordIndex(track, i)].beats);
    const loop = starts[length];
    const b = (k * 7) % length;
    const chordAt = (i) => track.bars[chordIndex(track, i % length)].chord;
    const same = (x, y) => noteToPc(x.root) === noteToPc(y.root) && x.quality === y.quality;
    let change = null;
    for (let step = 1; step < length && change === null; step++) if (!same(chordAt(b), chordAt(b + step))) change = b + step < length ? starts[b + step] : loop + starts[b + step - length];
    return [starts[b], starts[b] + 0.5, ...(change === null ? [] : [change - 1, change - 1 - 1e-12]), loop + starts[b] + 0.25, -1.5];
  };
  // Per step: { change, state, track, sound, tuning, keys, position }, `profiles` (what profiles() gives) when it differs from what the step before had (as the page reads
  // it only when it changed: with 1,000 nodes it is 170 KB), `writes` (the storage's writes of the step: [name, text, took]) if there were any, and what exportFile gives
  // for the selected row with the name "Export" when it differs from what the step before had: the text, or for the session its fnv (its file is captureParts of what
  // state() holds field by field; in full it would double the reference). `keys`: the order of the keys of track() and state().track; `position`: per place of the step
  // (the case's `at`) the fnv of JSON.stringify of what position gives (in full the fretboard alone would double the reference). A probe step has only { probe }. The
  // case is { in: { steps, at } }. The test makes the same record by the same rules.
  const nameOf = (step) => { try { return JSON.parse(typeof step === 'string' ? step : step.action ?? 'null')?.action; } catch { return undefined; } };
  // Task 32a: `derived` per step, the fields of what derived() gives whose text differs from what the step before had (all at the first step; the test keeps the same
  // record), as a list of [field, text] in their order, the text JSON.stringify's: the test compares texts, so the number format and the order of keys count (fix round 1).
  // In full at every step it would double the reference, and most steps change a field or two
  const sequence = (steps) => {
    ref.reset();
    let shown = null, shownView = null;
    const shownDerived = {};
    const results = [];
    const at = [];
    const out = steps.map((step, k) => {
      const result = runStep(step);
      results.push(result);
      const text = typeof step === 'string' ? step : step.action;
      if (result === 'probe') { special.probes++; at.push([]); return { probe: ref.exportText(...step.probe) }; }
      if (result === 'restart') special.restarts++;
      else {
        if (typeof step !== 'string') special.failing++;
        let name;
        try { name = JSON.parse(text)?.action; } catch { /* no JSON */ }
        if (typeof name === 'string' && Object.hasOwn(stats, name)) { stats[name].count++; if (result !== 'applied') stats[name][result]++; } else noAction++;
      }
      if (!sorted(ref.current().tree.items)) throw new Error('a list of the tree is not in the order of sortItems');
      const rec = ref.record();
      rec.keys = { track: keyOrder(rec.track), state: keyOrder(rec.state.track) };
      at.push(placesOf(k));
      rec.position = at[k].map((beats) => fnv(JSON.stringify(ref.position(beats))));
      special.places += at[k].length;
      const writes = ref.storage.takeWrites();
      if (writes.length) rec.writes = writes;
      const changed = Object.entries(ref.derived()).map(([field, value]) => [field, JSON.stringify(value)]).filter(([field, text]) => {
        if (shownDerived[field] === text) return false;
        shownDerived[field] = text;
        return true;
      });
      if (changed.length) rec.derived = changed;
      const selection = rec.profiles.selection;
      const view = JSON.stringify(rec.profiles);
      if (view === shownView) delete rec.profiles; else shownView = view;
      const file = ref.exportText(selection, 'Export');
      if (file !== shown) {
        shown = file;
        if (selection === 'session') rec.exportHash = fnv(file); else rec.export = file;
      }
      return rec;
    });
    steps.forEach((step, i) => {
      if (results[i] !== 'restart') return;
      const [a, b] = [nameOf(steps[i + 1]), nameOf(steps[i + 2])];
      afterRestart[a === 'start' ? (b === 'resume' ? (results[i + 2] === 'applied' ? 'start, resume' : 'start, resume refused') : 'start') : a === 'resume' ? 'resume' : 'other']++;
    });
    cases.push({ fn: 'session', in: { steps, at }, out });
  };
  const act = (action, fields = {}) => JSON.stringify({ action, ...fields });
  const st = () => ref.current().state;
  const parts = () => st().track.form?.sections?.length ?? 0;
  const part = () => st().track.form?.sections?.[ref.current().selected]; // the selected part
  const FROM = ['start', 'play'];
  const STYLES = STYLE_PRESETS.map((p) => p.id);
  const FEEL_TOP = { structure: 100, dynamics: 130, pauses: 100, randomness: 100 };
  const GROUPS = Object.keys(DEFAULT_TIMBRE);

  // 1. the random sequences
  const R = createRng(2029).fork('session-sequences');
  const any = (list) => list[Math.floor(R.next() * list.length)];
  const between = (lo, hi) => lo + Math.floor(R.next() * (hi - lo + 1));
  // Task 30b: what the draws of the profile actions need
  const { PART_IDS } = await load('core/profile-parts.js');
  const { parseFile } = await load('core/profile.js');
  const { find, moveTargets, countNodes } = await load('core/profile-tree.js');
  const NAME_POOL = ['Funk', 'funk', 'Rock', 'Übung', 'übung', 'Funk 2', 'Funk 02', 'Funk 10', 'A', 'a', '  Mitte  ', 'x'.repeat(60), 'Ordner', 'Ordner (2)', '__proto__', '', '   ', 'Straße', 'Strasse'];
  const ownNodes = (items = ref.current().tree.items) => items.flatMap((n) => [n, ...(n.type === 'folder' ? ownNodes(n.items) : [])]);
  let idCount = 0; // fresh ids of a sequence: the shell's crypto.randomUUID
  // a fresh id mostly; now and then one the tree has, a reserved one or an empty one (`fresh` 1: always fresh)
  const idDraw = (fresh = 0.94) => (R.next() < fresh || !ownNodes().length ? `id${++idCount}` : any(['', 'session', 'mine', 'factory', 'factory:x', any(ownNodes()).id]));
  // the parts' boxes: none, all, a choice in their order; `form` only with a form (its box is disabled without), now and then without one anyway
  const partsDraw = () => {
    const r = R.next();
    const ok = PART_IDS.filter((id) => id !== 'form' || st().track.form || R.next() < 0.1);
    return r < 0.08 ? [] : r < 0.3 ? ok : ok.filter(() => R.next() < 0.5);
  };
  // damaged texts of a file: no JSON, cut off, another format, a newer version, no parts, the text of a list
  const BROKEN_FILES = [() => 'kein JSON', (t) => t.slice(0, Math.floor(t.length / 2)), (t) => t.replace('backingtrack-', 'other-'), (t) => t.replace(/"version": \d+/, '"version": 99'),
    (t) => t.replace('"parts"', '"teile"'), (t) => `[${t}]`, () => '{}', () => 'null'];
  const DRAW = {
    start: () => ({ variant: between(1, 9999) }),
    newVariant: () => ({ variant: between(1, 9999) }),
    stepVariant: () => ({ dir: any([-1, 1]) }),
    enterVariant: () => ({ variant: any([1, 9999, between(1, 9999)]) }),
    setRoot: () => ({ root: any(ROOTS), from: any(FROM) }),
    setScale: () => ({ scale: any(SCALE_NAMES), from: any(FROM) }),
    setStyle: () => ({ style: any(STYLES), from: any(FROM) }),
    setTempo: () => ({ bpm: any([40, 200, between(40, 200)]), from: any(FROM) }),
    surprise: () => ({ variant: between(1, 9999), style: R.next(), tempo: R.next(), scale: R.next(), root: R.next() }),
    toggleTag: () => { const c = any(TAG_CATEGORIES); return { category: c.id, tag: any(c.tags) }; },
    addChord: () => { const o = any(chordOptions(st().track.key)); return { root: o.root, quality: any(o.qualities) }; },
    removeChord: () => ({ index: between(0, st().track.bars.length - 1) }),
    setChordColor: () => ({ color: any(CHORD_COLORS) }),
    setMeter: () => ({ meter: any(Object.keys(METERS)) }),
    setGroove: () => ({ groove: any(R.next() < 0.85 ? groovesFor(meterKey(st().track.meter)) : Object.keys(GROOVES)) }),
    setRhythmKnob: () => ({ knob: any(['complexity', 'loose', 'ornaments']), value: any([0, 100, between(0, 100)]) }),
    setFormTemplate: () => ({ template: any(['auto', 'auto', ...TEMPLATE_IDS, 'off']) }),
    setFormTarget: () => ({ bars: any(TARGET_SIZES) }),
    setFormFeel: () => { const knob = any(Object.keys(FEEL_TOP)); return { knob, value: any([0, FEEL_TOP[knob], between(0, FEEL_TOP[knob])]) }; },
    releaseStructure: () => ({}),
    selectPart: () => ({ index: between(0, Math.max(0, parts() - 1)) }),
    editPart: () => {
      const bars = part()?.bars ?? 8;
      const field = any(['type', 'transition', 'crash', 'level', 'density', 'bars']);
      const value = { type: () => any(PART_TYPES), transition: () => any(TRANSITIONS), crash: () => any([true, false]), level: () => any([-24, 0, between(-24, 0), null]),
        density: () => any([-100, 100, between(-100, 100), null]), bars: () => any([1, 64, between(1, 16), bars - 1, bars + 1]) }[field]();
      return { field, value };
    },
    toggleLock: () => ({}),
    deletePart: () => ({}),
    movePart: () => ({ dir: any([-1, 1]) }),
    copyPart: () => ({}),
    addPart: () => ({}),
    rerollForm: () => ({}),
    setLevel: () => ({ channel: any(MIX_NAMES), value: any([0, 100, between(0, 100)]) }),
    setPan: () => ({ layer: any(LAYER_IDS), value: any([-100, 100, between(-100, 100)]) }),
    toggleMute: () => ({ layer: any(LAYER_IDS) }),
    toggleAllVoices: () => ({}),
    setVoice: () => {
      const layer = any(VOICE_LAYERS), id = layer === 'chords' && R.next() < 0.5 ? 'organ' : any(Object.keys(VOICES[layer])); // every voice, the hidden string models too: setVoice takes them (the audition page chooses them)
      return { layer, id, variant: any(VOICES[layer][id].variants) };
    },
    setJob: () => { const layer = any(['lead', 'percussion']); return { layer, job: any(jobsFor(layer)) }; },
    setTimbre: () => { const group = any(GROUPS); return { group, field: any(Object.keys(DEFAULT_TIMBRE[group])), value: any([0, 100, between(0, 100)]) }; },
    resetTimbre: () => ({ group: R.next() < 0.7 && Object.keys(st().track.timbre).length ? any(Object.keys(st().track.timbre)) : any(GROUPS) }),
    setLeslie: () => ({ mode: any(LESLIE_MODES) }),
    setOrganDrive: () => ({ value: any([null, 0, 100, between(0, 100)]) }),
    // Task 30b: the profile window and the last session (ids: fresh ones mostly, now and then one in use or reserved; names: a pool with ties of case and number)
    profileSelect: () => ({ key: any(ref.current().rows).key }),
    profileToggle: () => ({ key: any(ref.current().rows.filter((r) => r.expandable)).key }),
    saveProfile: () => ({ name: any(NAME_POOL), folder: R.next() < 0.6 ? null : any([null, ...ownNodes().filter((n) => n.type === 'folder').map((n) => n.id)]), parts: partsDraw(), id: idDraw() }),
    overwriteProfile: () => ({ parts: partsDraw() }),
    renameNode: () => ({ name: any(NAME_POOL) }),
    addFolder: () => ({ name: any(NAME_POOL), id: idDraw() }),
    moveNode: () => {
      const parentOf = (id) => find(ref.current().tree, id)?.parent?.id ?? null;
      const movable = ownNodes().map((n) => ({ id: n.id, targets: moveTargets(ref.current().tree, n.id).map((t) => t.id).filter((t) => t !== parentOf(n.id)) })).filter((m) => m.targets.length);
      if (movable.length && R.next() < 0.85) { const m = any(movable); return { id: m.id, target: any(m.targets) }; }
      const node = any([...ownNodes(), { id: 'nope' }]);
      return { id: node.id, target: any([null, parentOf(node.id), node.id, 'nope']) };
    },
    deleteNode: () => ({}),
    loadProfile: () => ({}),
    copyFactory: () => ({ name: any(['Funk-Rock', 'Psychedelic', 'Funk', 'Blues']), id: idDraw() }),
    importProfile: () => {
      const rows = ref.current().rows.map((r) => r.key).filter((k) => k !== 'factory');
      const good = ref.exportText(any(rows), any(['Import', 'Funk', 'Sicherung']));
      const text = R.next() < 0.8 ? good : any(BROKEN_FILES)(good);
      const read = parseFile(text);
      const need = read.ok ? (read.node.backup ? read.node.items.reduce((s, n) => s + 1 + (n.type === 'folder' ? countNodes(n) : 0), 0) : 1 + (read.node.type === 'folder' ? countNodes(read.node) : 0)) : 0;
      const ids = Array.from({ length: Math.max(0, R.next() < 0.05 ? need - 1 : need + between(0, 3)) }, () => idDraw(1));
      if (R.next() < 0.06) ids.splice(between(0, ids.length), 0, idDraw(0)); // one the tree has, a reserved or an empty one
      return R.next() < 0.7 ? { from: 'text', text, ids } : { from: 'file', text, size: Buffer.byteLength(text, 'utf8'), ids };
    },
    undoProfile: () => ({}),
    reloadProfiles: () => ({}),
    rememberSession: () => ({ bar: between(0, 400), at: 1700000000000 + between(0, 1e9) }),
    resume: () => ({ playing: R.next() < 0.5 ? null : { bar: between(0, 400), at: 1700000000000 + between(0, 1e9) } }),
  };
  // the value the control shows (PROTOKOLL.md section 1): a repeat. Plain fields (no event in the web), and two derived ones (groove, rhythm knobs) that act as before
  const { grooveIdFor } = await load('core/grooves.js');
  const SHOWN = {
    setRoot: () => ({ root: st().track.key.root, from: 'play' }),
    setScale: () => ({ scale: st().scale, from: 'play' }),
    setStyle: () => ({ style: st().style, from: 'play' }),
    setTempo: () => ({ bpm: st().track.bpm, from: any(FROM) }),
    setFormTemplate: () => ({ template: formChoice() }),
    setFormTarget: () => ({ bars: st().track.form ? st().formTarget : st().track.length }),
    setFormFeel: () => { const knob = any(Object.keys(FEEL_TOP)); return { knob, value: Math.round((st().track.form?.feel ?? st().formFeel)[knob] * 100) }; },
    editPart: () => { const field = any(['type', 'bars']); return { field, value: part()?.[field] ?? 8 }; },
    setLevel: () => { const channel = any(MIX_NAMES); return { channel, value: Math.round(st().mix[channel] * 100) }; },
    setPan: () => { const layer = any(LAYER_IDS); return { layer, value: Math.round(st().pan[layer] * 100) }; },
    setVoice: () => { const layer = any(VOICE_LAYERS); return { layer, id: st().track.voices[layer].id, variant: st().track.voices[layer].variant }; },
    setJob: () => { const layer = any(['lead', 'percussion']); return { layer, job: completeJobs(st().track.jobs)[layer] }; },
    setLeslie: () => ({ mode: st().organ.leslie }),
    setGroove: () => ({ groove: grooveIdFor(st().track) }),
    setRhythmKnob: () => { const knob = any(['complexity', 'loose', 'ornaments']); return { knob, value: Math.round((st().track[knob] ?? 0.5) * 100) }; },
  };
  const BAD = [null, 'nope', -1, 10000, 0.5, 1.5, true, [], {}, '1', 101, -101, 1e9];
  const spoil = (action) => {
    const text = JSON.stringify(action), keys = Object.keys(action).filter((k) => k !== 'action'), how = R.next();
    if (how < 0.35 && keys.length) { const copy = { ...action }; delete copy[any(keys)]; return JSON.stringify(copy); }
    if (how < 0.75 && keys.length) return JSON.stringify({ ...action, [any(keys)]: any(BAD) });
    if (how < 0.85) return JSON.stringify({ ...action, action: any(['nope', action.action.toLowerCase(), `${action.action}s`, 5, null]) });
    return any([text.slice(0, Math.floor(text.length / 2)), `[${text}]`, `${text}x`, '', 'null', JSON.stringify(action.action)]);
  };
  // the actions of Task 32a have sequences of their own (below): the random sequences stay as they were
  const NAMES = ref.ACTION_NAMES.filter((n) => !['start', 'profileDrag', 'importLegacy'].includes(n));
  const FORM_ACTIONS = ['setFormFeel', 'releaseStructure', 'selectPart', 'editPart', 'toggleLock', 'deletePart', 'movePart', 'copyPart', 'addPart', 'rerollForm'];
  // Task 30b: the window's buttons stand for one kind of row (PROTOKOLL.md section 3); a visible row of one of the kinds, after opening its folder if need be
  const NEEDS = { saveProfile: ['session'], overwriteProfile: ['profile'], renameNode: ['profile', 'folder'], addFolder: ['folder', 'mine'], deleteNode: ['profile', 'folder'],
    loadProfile: ['factory', 'profile'], copyFactory: ['factory'], importProfile: ['session', 'folder', 'mine'] };
  const kindOf = (key) => (key === 'factory' ? 'factory-folder' : key.startsWith('factory:') ? 'factory' : ['session', 'mine'].includes(key) ? key : find(ref.current().tree, key)?.node.type);
  const rowOf = (kinds) => { const rows = ref.current().rows.filter((r) => kinds.includes(kindOf(r.key))); return rows.length ? any(rows).key : null; };
  const WRITING = ['saveProfile', 'overwriteProfile', 'renameNode', 'addFolder', 'moveNode', 'deleteNode', 'copyFactory', 'importProfile', 'undoProfile', 'loadProfile', 'rememberSession', 'resume',
    'setLevel', 'setPan']; // the actions that write (PROTOKOLL.md section 3a)
  for (let n = 0; n < 200; n++) {
    ref.reset();
    idCount = 0;
    const texts = [];
    // the draws read the state the sequence reaches; sequence() plays it again
    const push = (step) => { if (texts.length < 30) { texts.push(step); runStep(step); ref.storage.takeWrites(); } };
    push(act('start', DRAW.start()));
    while (texts.length < 30) {
      const name = R.next() < 0.01 ? 'start' : any(NAMES);
      // an organ action finds the organ (a form action a form) only after the right choice: mostly make that first, as a user would
      if ((name === 'setLeslie' || name === 'setOrganDrive') && st().track.voices.chords.id !== 'organ' && R.next() < 0.75) push(act('setVoice', { layer: 'chords', id: 'organ', variant: any(VOICES.chords.organ.variants) }));
      else if (FORM_ACTIONS.includes(name) && !st().track.form && R.next() < 0.6) push(act('setFormTemplate', { template: 'auto' }));
      else if (FORM_ACTIONS.includes(name) && st().track.form && R.next() < 0.03) push(act('setFormTemplate', { template: 'off' })); // now and then the form is gone
      else if (name === 'resetTimbre' && !Object.keys(st().track.timbre).length && R.next() < 0.75) {
        const group = any(['bass', 'chords', 'pad', 'lead', 'master']); // knobs every voice uses: the distortion chain, the master group
        push(act('setTimbre', { group, field: group === 'master' ? any(Object.keys(DEFAULT_TIMBRE.master)) : 'fuzz', value: between(0, 100) }));
      }
      // the strip's actions edit the selected part: mostly another one is chosen first, as a user would
      if (['editPart', 'toggleLock', 'deletePart', 'movePart', 'copyPart'].includes(name) && st().track.form && R.next() < 0.4) push(act('selectPart', DRAW.selectPart()));
      // Task 30b: the row a button needs is mostly chosen first, its folder opened first if it is closed; "Weitermachen" needs a last session; an own entry to change or
      // move is mostly made first, a folder to move into too
      const save = () => { if (ref.current().kind !== 'session') push(act('profileSelect', { key: 'session' })); push(act('saveProfile', { ...DRAW.saveProfile(), id: idDraw(1) })); };
      if (['overwriteProfile', 'renameNode', 'deleteNode', 'moveNode'].includes(name) && !ownNodes().length && R.next() < 0.8) save();
      if (name === 'moveNode' && !ownNodes().some((n) => n.type === 'folder') && R.next() < 0.8) { push(act('profileSelect', { key: 'mine' })); push(act('addFolder', { name: any(NAME_POOL), id: idDraw(1) })); }
      if (NEEDS[name] && !NEEDS[name].includes(ref.current().kind) && R.next() < 0.7) {
        const closed = NEEDS[name].includes('factory') && !ref.current().open.includes('factory') ? 'factory' : !ref.current().open.includes('mine') && ownNodes().length ? 'mine' : null;
        if (closed && R.next() < 0.8) push(act('profileToggle', { key: closed }));
        const row = rowOf(NEEDS[name]);
        if (row) push(act('profileSelect', { key: row }));
      }
      if (name === 'resume' && !ref.current().last && R.next() < 0.75) push(act('rememberSession', DRAW.rememberSession()));
      // "Erneut lesen" stands only after profiles.json could not be read: mostly a new session on a storage whose reads throw comes first
      if (name === 'reloadProfiles' && ref.current().problems.profiles !== 'unreadable' && R.next() < 0.6) { push({ restart: true, failReads: 'throw' }); push(act('start', DRAW.start())); }
      const action = { action: name, ...(SHOWN[name] && R.next() < 0.15 ? SHOWN[name]() : DRAW[name]()) };
      const text = R.next() < 0.125 ? spoil(action) : JSON.stringify(action);
      // the storage fails at this step: mostly where the action writes; "Erneut lesen" now and then on a storage that still cannot be read
      if (name === 'reloadProfiles' && R.next() < 0.3) push({ action: text, failReads: 'throw' });
      else push(R.next() < (WRITING.includes(name) ? 0.25 : 0.03) ? { action: text, fail: any(['false', 'throw']) } : text);
      if (R.next() < 0.015) { // the app starts again on the same storage: the shell sends start, the user now and then "Weitermachen"
        push({ restart: true, ...(R.next() < 0.2 ? { failReads: any(['none', 'throw']) } : {}) });
        push(act('start', DRAW.start()));
        if (R.next() < 0.5) push(act('resume', DRAW.resume()));
      }
    }
    sequence(texts);
  }

  // 2. one sequence per action at its limits
  const on = (name, values, field, extra = {}) => values.map((v) => act(name, { ...extra, [field]: v }));
  const chordsOf = () => chordOptions(st().track.key).flatMap((o) => o.qualities.map((quality) => ({ root: o.root, quality })));
  const LIMITS = {
    start: [...on('start', [1, 9999, 0, 10000, -1, 2.5, '7', null, true], 'variant'), act('start'), act('start', { variant: 5000 })],
    newVariant: [...on('newVariant', [1, 9999, 0, 10000, -1, 2.5, null, '5'], 'variant'), act('newVariant')],
    stepVariant: [act('stepVariant', { dir: -1 }), act('stepVariant', { dir: 1 }), act('stepVariant', { dir: 1 }), ...on('stepVariant', [0, 2, -2, '1', null, 0.5], 'dir'), act('stepVariant'),
      act('start', { variant: 9999 }), act('stepVariant', { dir: 1 }), act('stepVariant', { dir: -1 })],
    enterVariant: [...on('enterVariant', [1, 9999, 0, 10000, -5, 3.0, 4.5, '12', true, null], 'variant'), act('enterVariant')],
    // the last root is B from the play page: B again from there is a repeat (the own chord stays), from the start page it derives the progression anew
    setRoot: [...ROOTS.map((root, i) => act('setRoot', { root, from: FROM[i % 2] })), ...on('setRoot', ['H', 'c', 'A#', 5, null], 'root', { from: 'play' }),
      ...on('setRoot', ['x', 'Start', null], 'from', { root: 'A' }), act('setRoot', { root: 'A' }), act('setRoot', { from: 'play' }),
      act('addChord', { root: 'B', quality: 'min' }), act('setRoot', { root: 'B', from: 'play' }), act('setRoot', { root: 'B', from: 'start' })],
    setScale: [...SCALE_NAMES.map((scale, i) => act('setScale', { scale, from: FROM[i % 2] })), ...on('setScale', ['nope', 'Major', 7, null], 'scale', { from: 'play' }), act('setScale', { scale: 'major' }),
      act('setScale', { scale: SCALE_NAMES.at(-1), from: 'play' }), act('setScale', { scale: SCALE_NAMES.at(-1), from: 'start' })],
    setStyle: [...STYLES.flatMap((style) => FROM.map((from) => act('setStyle', { style, from }))), ...on('setStyle', ['nope', 'Funk', 3, null], 'style', { from: 'play' }), act('setStyle', { style: 'rock' }),
      act('toggleTag', { category: 'mood', tag: 'dark' }), act('setStyle', { style: STYLES.at(-1), from: 'play' }), act('setStyle', { style: STYLES.at(-1), from: 'start' })],
    // the last tempo is 120: from the start page again it is a repeat (no mark), so surprise still draws the tempo
    setTempo: [...FROM.flatMap((from) => on('setTempo', [40, 200, 39, 201, 100.5, '100', null, 120], 'bpm', { from })), act('setTempo', { bpm: 90 }), act('setTempo', { bpm: 120, from: 'start' }),
      act('surprise', { variant: 7, style: 0.5, tempo: 0.5, scale: 0.5, root: 0.5 })],
    surprise: [act('surprise', { variant: 1, style: 0, tempo: 0, scale: 0, root: 0 }), act('surprise', { variant: 9999, style: 0.9999999999999999, tempo: 0.9999999999999999, scale: 0.9999999999999999, root: 0.9999999999999999 }),
      ...['style', 'tempo', 'scale', 'root'].flatMap((field) => [1, -0.1, '0.5', null].map((v) => act('surprise', { variant: 5, style: 0.5, tempo: 0.5, scale: 0.5, root: 0.5, [field]: v }))),
      act('surprise', { variant: 0, style: 0.5, tempo: 0.5, scale: 0.5, root: 0.5 }), act('surprise', { variant: 5, style: 0.5, tempo: 0.5, scale: 0.5 }),
      act('setRoot', { root: 'E', from: 'play' }), act('surprise', { variant: 17, style: 0.3, tempo: 0.7, scale: 0.2, root: 0.8 }), // a choice of the play page is no mark
      act('setRoot', { root: 'E', from: 'start' }), act('surprise', { variant: 18, style: 0.3, tempo: 0.7, scale: 0.2, root: 0.8 }), act('setStyle', { style: 'blues', from: 'start' }),
      act('surprise', { variant: 19, style: 0.6, tempo: 0.1, scale: 0.9, root: 0.1 }), act('setTempo', { bpm: 61, from: 'start' }), act('surprise', { variant: 20, style: 0.6, tempo: 0.1, scale: 0.9, root: 0.1 }),
      act('enterVariant', { variant: 4242 }), act('surprise', { variant: 21, style: 0.6, tempo: 0.1, scale: 0.9, root: 0.1 }), act('setMeter', { meter: '6/8' }),
      act('surprise', { variant: 22, style: 0.6, tempo: 0.99, scale: 0.9, root: 0.1 })],
    toggleTag: [...TAG_CATEGORIES.flatMap((c) => c.tags.map((tag) => act('toggleTag', { category: c.id, tag }))), ...TAG_CATEGORIES.flatMap((c) => c.tags.map((tag) => act('toggleTag', { category: c.id, tag }))).reverse(),
      act('toggleTag', { category: 'drums', tag: 'nope' }), act('toggleTag', { category: 'nope', tag: 'dry' }), act('toggleTag', { category: 'bass', tag: 'dry' }), act('toggleTag', { category: 'drums' }), act('toggleTag', { tag: 'dry' })],
  };
  // the rest need the state on the way: built step by step
  const build = (steps) => { const out = []; ref.reset(); for (const step of steps) for (const text of [].concat(typeof step === 'function' ? step() : step)) { out.push(text); runStep(text); } return out; };
  LIMITS.addChord = build([...Array.from({ length: 6 }, () => () => { const c = chordsOf(); return act('addChord', c[(st().track.bars.length * 7) % c.length]); }),
    act('addChord', { root: 'H', quality: 'maj' }), act('addChord', { root: 'A', quality: 'nope' }), act('addChord', { root: 'A' }), act('addChord', { root: 'C#', quality: 'maj' }), act('addChord', { root: 5, quality: 'maj' }),
    () => act('addChord', chordsOf().at(-1)), act('setRoot', { root: 'F#', from: 'play' }), () => chordsOf().slice(0, 9).map((c) => act('addChord', c))]);
  LIMITS.removeChord = build([() => act('removeChord', { index: st().track.bars.length }), act('removeChord', { index: -1 }), act('removeChord', { index: '0' }), act('removeChord', { index: 0.5 }), act('removeChord'),
    () => act('removeChord', { index: st().track.bars.length - 1 }), ...Array.from({ length: 8 }, () => act('removeChord', { index: 0 }))]);
  LIMITS.setChordColor = build([...CHORD_COLORS.map((color) => act('setChordColor', { color })), () => act('addChord', chordsOf()[1]), ...CHORD_COLORS.map((color) => act('setChordColor', { color })),
    act('setStyle', { style: 'hardrock', from: 'play' }), act('newVariant', { variant: 77 }), act('setChordColor', { color: 'extended' }), act('newVariant', { variant: 78 }), ...on('setChordColor', ['nope', 'Triads', 1, null], 'color')]);
  LIMITS.setMeter = build([...['3/4', '6/8', '12/8', '5/4', '4/4', '4/4', '6/8'].map((meter) => act('setMeter', { meter })), act('setTempo', { bpm: 77, from: 'play' }),
    ...['4/4', '12/8', '3/4', '6/8'].map((meter) => act('setMeter', { meter })), act('setTempo', { bpm: 40, from: 'play' }), act('setMeter', { meter: '4/4' }), act('setTempo', { bpm: 200, from: 'play' }), act('setMeter', { meter: '12/8' }),
    act('setMeter', { meter: '4/4' }), ...on('setMeter', ['7/8', '4/4 ', 4, ['4', '4'], null], 'meter'), act('setStyle', { style: 'poppunk', from: 'play' }), act('setMeter', { meter: '6/8' }), act('setStyle', { style: 'dreamy', from: 'start' })]);
  LIMITS.setGroove = build([...Object.keys(METERS).flatMap((meter) => [act('setMeter', { meter }), ...groovesFor(meter).map((groove) => act('setGroove', { groove }))]),
    act('setGroove', { groove: 'straight' }), ...on('setGroove', ['nope', 5, null], 'groove'), act('setMeter', { meter: '3/4' }), act('setGroove', { groove: 'waltzRock' })]);
  LIMITS.setRhythmKnob = build(['complexity', 'loose', 'ornaments'].flatMap((knob) => on('setRhythmKnob', [0, 100, 50, 101, -1, 50.5, '50', null], 'value', { knob })).concat(act('setRhythmKnob', { knob: 'nope', value: 5 })));
  // repeats: 'auto' at the start and the second 'off'; 'jam' again after a lock and after a reroll keeps the lock and formSalt
  LIMITS.setFormTemplate = build([...['auto', ...TEMPLATE_IDS, 'off', 'off', 'auto', 'jam'].map((template) => act('setFormTemplate', { template })), ...on('setFormTemplate', ['nope', 'Auto', 5, null], 'template'),
    act('toggleLock'), act('setFormTemplate', { template: 'jam' }), act('rerollForm'), act('setFormTemplate', { template: 'jam' }), act('setFormTemplate', { template: 'pop' })]);
  // repeats: 96 at the start, 192 without a form (the length), 24 with the blues form
  LIMITS.setFormTarget = build([act('setFormTarget', { bars: 96 }), ...TARGET_SIZES.map((bars) => act('setFormTarget', { bars })), act('setFormTemplate', { template: 'off' }), act('setFormTarget', { bars: 192 }),
    ...TARGET_SIZES.map((bars) => act('setFormTarget', { bars })), ...on('setFormTarget', [100, '96', 0, null], 'bars'), act('setFormTemplate', { template: 'blues' }), act('setFormTarget', { bars: 24 }), act('setFormTarget', { bars: 24 })]);
  LIMITS.setFormFeel = build([...Object.entries(FEEL_TOP).flatMap(([knob, top]) => on('setFormFeel', [0, top, top + 1, -1, 50.5, '5', null, 37, 37], 'value', { knob })), act('setFormFeel', { knob: 'nope', value: 5 }),
    act('releaseStructure'), act('setFormTemplate', { template: 'off' }), act('setFormFeel', { knob: 'dynamics', value: 80 }), act('setFormTemplate', { template: 'pop' })]);
  LIMITS.releaseStructure = build([...[0, 100, 30, 60].flatMap((value) => [act('setFormFeel', { knob: 'structure', value }), act('releaseStructure')]), act('setFormTemplate', { template: 'off' }), act('releaseStructure'),
    act('setFormTemplate', { template: 'rock' }), act('releaseStructure')]);
  const last = () => parts() - 1;
  const select = (index) => act('selectPart', { index });
  // the selection: every part, out of range and of other types; kept when the form goes and clamped when a form with fewer parts comes; a click on it again
  LIMITS.selectPart = build([select(0), () => select(last()), () => select(parts()), select(-1), select('0'), select(1.5), act('selectPart'), act('setFormTarget', { bars: 192 }), () => select(last()),
    act('setFormTarget', { bars: 24 }), act('setFormTarget', { bars: 192 }), () => select(3), act('setFormTemplate', { template: 'off' }), select(0), act('setFormTemplate', { template: 'jam' }), () => select(last()),
    act('setFormTemplate', { template: 'off' }), act('setFormTarget', { bars: 24 }), act('setFormTemplate', { template: 'pop' }), select(0), select(0), act('newVariant', { variant: 1234 }), () => select(last()),
    act('surprise', { variant: 3, style: 0.1, tempo: 0.1, scale: 0.1, root: 0.1 }), act('start', { variant: 77 })]);
  LIMITS.editPart = build([select(0),
    ...[[-24, 0, -25, 1, -3.5, '0', null, null], [-100, 100, 101, -101, 0.5, '1', null, null]].flatMap((values, k) => values.map((value) => act('editPart', { field: k ? 'density' : 'level', value }))),
    () => act('editPart', { field: 'type', value: part().type }), ...PART_TYPES.map((value) => act('editPart', { field: 'type', value })), act('editPart', { field: 'type', value: PART_TYPES.at(-1) }),
    () => select(last()), ...TRANSITIONS.map((value) => act('editPart', { field: 'transition', value })), select(0),
    ...[true, false, 'true', null].map((value) => act('editPart', { field: 'crash', value })), ...[1, 1, 64, 0, 65, 2.5, '8', null, 8, 8].map((value) => act('editPart', { field: 'bars', value })),
    act('editPart', { field: 'locked', value: true }), act('editPart', { field: 'bars' }), act('editPart', { index: 3, field: 'bars', value: 5 }), // an index is no field of editPart: the selected part
    () => Array.from({ length: parts() }, (_, index) => [select(index), act('editPart', { field: 'bars', value: 64 })]).flat(), select(0), act('editPart', { field: 'bars', value: 63 }), act('editPart', { field: 'bars', value: 64 }),
    act('setFormTemplate', { template: 'off' }), act('editPart', { field: 'bars', value: 4 })]);
  LIMITS.toggleLock = build([act('toggleLock'), () => select(last()), act('toggleLock'), select(0), act('toggleLock'), act('toggleLock', { index: 2 }), act('setFormTemplate', { template: 'off' }), act('toggleLock')]);
  LIMITS.deletePart = build([() => select(last()), act('deletePart'), act('deletePart'), select(1), ...Array.from({ length: 12 }, () => act('deletePart')), act('setFormTemplate', { template: 'pop' }), () => select(last()),
    act('deletePart'), select(0), act('deletePart'), act('setFormTemplate', { template: 'off' }), act('deletePart')]);
  LIMITS.movePart = build([select(0), act('movePart', { dir: -1 }), act('movePart', { dir: 1 }), act('movePart', { dir: 1 }), act('movePart', { dir: 1 }), () => select(last()), act('movePart', { dir: 1 }),
    act('movePart', { dir: -1 }), act('movePart', { dir: -1 }), ...on('movePart', [2, 0, '1', null], 'dir'), act('movePart')]);
  LIMITS.copyPart = build([select(0), act('editPart', { field: 'bars', value: 64 }), ...Array.from({ length: 9 }, () => act('copyPart')), () => select(last()), act('copyPart'),
    act('setFormTemplate', { template: 'jam' }), act('setFormTarget', { bars: 24 }), select(0), act('editPart', { field: 'bars', value: 1 }), ...Array.from({ length: 70 }, () => act('copyPart'))]);
  LIMITS.addPart = build([...Array.from({ length: 70 }, () => act('addPart')), act('setFormTarget', { bars: 24 }), select(0), act('editPart', { field: 'bars', value: 1 }), ...Array.from({ length: 70 }, () => act('addPart'))]);
  LIMITS.rerollForm = build([act('rerollForm'), act('rerollForm'), act('rerollForm'), act('newVariant', { variant: 3 }), act('rerollForm'), () => Array.from({ length: parts() }, (_, index) => [select(index), act('toggleLock')]).flat(),
    act('rerollForm'), select(0), act('toggleLock'), act('rerollForm'), act('setFormTemplate', { template: 'off' }), act('rerollForm')]);
  // repeats: 100 % at the start, the last value again; the panorama's defaults (chords 30 %), the last value again
  LIMITS.setLevel = build([act('setLevel', { channel: 'master', value: 100 }), ...MIX_NAMES.flatMap((channel) => on('setLevel', [0, 100, 100], 'value', { channel })),
    ...on('setLevel', [101, -1, 50.5, '5', null], 'value', { channel: 'bass' }), ...on('setLevel', ['nope', 5], 'channel', { value: 5 })]);
  LIMITS.setPan = build([act('setPan', { layer: 'chords', value: 30 }), ...LAYER_IDS.flatMap((layer) => on('setPan', [-100, 100, 0, 0], 'value', { layer })), ...on('setPan', [101, -101, 0.5, '5', null], 'value', { layer: 'pad' }),
    act('setPan', { layer: 'master', value: 5 })]);
  LIMITS.toggleMute = build([...LAYER_IDS.flatMap((layer) => [act('toggleMute', { layer }), act('toggleMute', { layer })]), ...LAYER_IDS.map((layer) => act('toggleMute', { layer })), act('toggleMute', { layer: 'master' }), act('toggleMute')]);
  LIMITS.toggleAllVoices = build([act('toggleAllVoices'), act('toggleAllVoices'), act('toggleAllVoices'), act('setVoice', { layer: 'chords', id: 'sample', variant: 'guitar' }), act('toggleAllVoices'),
    act('setVoice', { layer: 'pad', id: 'synth', variant: 'classic' }), act('toggleAllVoices'), act('toggleAllVoices')]);
  LIMITS.setVoice = build([() => act('setVoice', { layer: 'drums', ...st().track.voices.drums }), // a repeat
    ...VOICE_LAYERS.flatMap((layer) => Object.keys(VOICES[layer]).flatMap((id) => VOICES[layer][id].variants.map((variant) => act('setVoice', { layer, id, variant })))),
    () => act('setVoice', { layer: 'percussion', ...st().track.voices.percussion }),
    // a string voice for bass and for chords (hidden in the generator's select, valid here), then the state has that voice's table of fine values (derived().tunables, compared at each step) and back
    act('setVoice', { layer: 'bass', id: 'string', variant: 'finger' }), act('setVoice', { layer: 'chords', id: 'string', variant: 'electric' }), act('setVoice', { layer: 'bass', id: 'string', variant: 'finger' }),
    act('setVoice', { layer: 'bass', id: 'sample', variant: 'finger' }), act('setVoice', { layer: 'chords', id: 'sample', variant: 'guitar' }),
    act('setVoice', { layer: 'chords', id: 'sample', variant: 'organ' }), act('setVoice', { layer: 'bass', id: 'sample', variant: 'nope' }), act('setVoice', { layer: 'master', id: 'synth', variant: 'classic' }),
    act('setVoice', { layer: 'bass', id: 'toString', variant: 'classic' }), act('setVoice', { layer: 'bass', id: 'synth' })]);
  LIMITS.setJob = build([act('setJob', { layer: 'lead', job: jobsFor('lead')[0] }), ...['lead', 'percussion'].flatMap((layer) => jobsFor(layer).map((job) => act('setJob', { layer, job }))),
    act('setJob', { layer: 'percussion', job: jobsFor('percussion').at(-1) }), act('setJob', { layer: 'drums', job: 'off' }), act('setJob', { layer: 'lead', job: 'nope' }), act('setJob', { layer: 'lead' })]);
  LIMITS.setTimbre = build([...[0, 100].flatMap((value) => GROUPS.flatMap((group) => Object.keys(DEFAULT_TIMBRE[group]).map((field) => act('setTimbre', { group, field, value })))), act('toggleAllVoices'),
    ...[0, 100].flatMap((value) => GROUPS.flatMap((group) => Object.keys(DEFAULT_TIMBRE[group]).map((field) => act('setTimbre', { group, field, value })))),
    ...on('setTimbre', [101, -1, 50.5, '5', null], 'value', { group: 'master', field: 'echo' }), act('setTimbre', { group: 'nope', field: 'echo', value: 5 }), act('setTimbre', { group: 'master', field: 'nope', value: 5 }),
    act('setTimbre', { group: 'percussion', field: 'room', value: 5 }), act('setTimbre', { group: 'master', field: 'toString', value: 5 })]);
  LIMITS.resetTimbre = build([...GROUPS.map((group) => act('resetTimbre', { group })), act('toggleAllVoices'), ...GROUPS.map((group) => act('setTimbre', { group, field: Object.keys(DEFAULT_TIMBRE[group])[0], value: 20 })),
    ...GROUPS.map((group) => act('resetTimbre', { group })), ...GROUPS.map((group) => act('resetTimbre', { group })), act('resetTimbre', { group: 'nope' }), act('resetTimbre')]);
  LIMITS.setLeslie = build([act('setLeslie', { mode: 'fast' }), act('setVoice', { layer: 'chords', id: 'organ', variant: 'jazz' }), act('setLeslie', { mode: 'auto' }), ...LESLIE_MODES.map((mode) => act('setLeslie', { mode })),
    act('setLeslie', { mode: LESLIE_MODES.at(-1) }),
    ...on('setLeslie', ['x', 'Fast', 1, null], 'mode'), act('setVoice', { layer: 'chords', id: 'sample', variant: 'guitar' }), act('setLeslie', { mode: 'slow' })]);
  LIMITS.setOrganDrive = build([act('setOrganDrive', { value: 50 }), act('setVoice', { layer: 'chords', id: 'organ', variant: 'rock' }), act('setOrganDrive', { value: null }), act('setOrganDrive', { value: 0 }),
    act('setOrganDrive', { value: null }), act('setOrganDrive', { value: 100 }), act('setOrganDrive', { value: null }), ...on('setOrganDrive', [101, -1, 50.5, '50'], 'value'), act('setOrganDrive'),
    ...VOICES.chords.organ.variants.flatMap((variant) => [act('setVoice', { layer: 'chords', id: 'organ', variant }), act('setOrganDrive', { value: null }), act('setOrganDrive', { value: 35 }), act('setOrganDrive', { value: null })]),
    act('setLeslie', { mode: 'off' }), act('setOrganDrive', { value: null })]);
  // Task 30b: the profile window and the last session at their limits, each change of the tree also with a storage that refuses and one that throws
  let lid = 0;
  const nid = () => `L${++lid}`;
  const sel = (key) => act('profileSelect', { key });
  const tog = (key) => act('profileToggle', { key });
  const fail = (text, how = 'false') => ({ action: text, fail: how });
  const probe = (key, name) => ({ probe: [key, name] });
  const ALL = [...PART_IDS];
  const save = (name, extra = {}) => act('saveProfile', { name, folder: null, parts: ALL, id: nid(), ...extra });
  const folderAdd = (name, extra = {}) => act('addFolder', { name, id: nid(), ...extra });
  const idsFor = (n) => Array.from({ length: n }, nid);
  const imp = (text, n, extra = {}) => act('importProfile', { from: 'text', text, ids: idsFor(n), ...extra });
  const idOf = (name) => ownNodes().find((n) => n.name === name)?.id ?? 'nope'; // an own entry by its name, in the reference's state on the way
  const tiny = (name, seed = 1) => ({ type: 'profile', name, parts: { variant: { seed } } });
  const backupText = (items) => JSON.stringify({ format: 'backingtrack-folder', version: 1, name: 'Sicherung', backup: true, items });
  const folderText = (name, items) => JSON.stringify({ format: 'backingtrack-folder', version: 1, name, items });
  const profileText = (name) => JSON.stringify({ format: 'backingtrack-profile', version: 2, name, parts: { tempo: { bpm: 120, meter: [4, 4] }, variant: { seed: 7, variety: true } } });
  const chain = (n, inner) => (n === 0 ? inner : [{ type: 'folder', name: `T${n}`, items: chain(n - 1, inner) }]);
  const MAX = Number.MAX_SAFE_INTEGER;
  LIMITS.profileSelect = build([sel('session'), sel('factory'), sel('mine'), sel('factory:funk'), sel('factory:poppunk'), tog('factory'), sel('factory:funk'), tog('factory'),
    ...on('profileSelect', ['nope', 'Session', '', 5, null, ['mine'], 'factory:nope'], 'key'), act('profileSelect'),
    sel('session'), save('A'), () => sel(idOf('A')), sel('session'), tog('mine'), () => sel(idOf('A')), tog('mine'),
    sel('mine'), folderAdd('F'), folderAdd('G'), () => tog(idOf('F')), () => sel(idOf('G')), () => tog(idOf('F')), () => sel(idOf('G')),
    act('deleteNode'), sel('session'), sel('session'), act('undoProfile'), sel('mine')]);
  LIMITS.profileToggle = build([tog('factory'), tog('factory'), tog('mine'), tog('mine'), ...on('profileToggle', ['session', 'factory:funk', 'nope', '', 5, null], 'key'), act('profileToggle'),
    sel('mine'), folderAdd('F'), () => tog(idOf('F')), () => tog(idOf('F')), sel('session'), save('P'), () => tog(idOf('P')), tog('mine'), () => tog(idOf('F')), tog('mine'),
    tog('factory'), tog('mine'), tog('factory')]);
  // a save selects the new profile (and the session box is gone): the session is chosen again before each save that is meant to count
  const ss = (name, extra) => [sel('session'), save(name, extra)];
  LIMITS.saveProfile = build([save('Funk'), ...ss('funk'), ...ss(' Funk 2 '), ...ss('Funk 10'), ...ss('x'.repeat(60)), ...ss('y'.repeat(61)), save('a\nb'), save('a\rb'), save(''), save('   '),
    save('P1', { parts: [] }), save('P2', { parts: ['tempo', 'harmony'] }), save('P3', { parts: ['tempo', 'tempo'] }), save('P4', { parts: ['nope'] }), save('P5', { parts: 'harmony' }),
    save('P6', { parts: ['tempo'] }), ...ss('P7', { parts: ['mixer', 'variant'] }), sel('session'),
    save('P8', { id: '' }), save('P8', { id: 'session' }), save('P8', { id: 'factory:x' }), save('P8', { id: 'mine' }), () => save('P8', { id: idOf('Funk') }), save('P8', { id: 5 }),
    save('P9', { folder: 'nope' }), () => save('P9', { folder: idOf('Funk') }), act('saveProfile', { name: 'Q', parts: ALL, id: nid() }),
    sel('mine'), folderAdd('Ordner'), save('Q'), sel('session'), () => save('Q', { folder: idOf('Ordner') }), sel('session'), () => save('q', { folder: idOf('Ordner') }), save('q'),
    sel('session'), fail(save('Kaputt')), fail(save('Kaputt'), 'throw'), save('Kaputt'),
    act('setFormTemplate', { template: 'off' }), sel('session'), save('R', { parts: ['harmony', 'form'] }), save('R', { parts: ALL.filter((p) => p !== 'form') }),
    sel('mine'), ...Array.from({ length: 8 }, (_, i) => folderAdd(`D${i + 1}`)), sel('session'), () => save('Tief', { folder: idOf('D8'), parts: ['tempo'] }),
    () => save('Tief', { folder: idOf('D7'), parts: ['tempo'] })]);
  LIMITS.overwriteProfile = build([save('P', { parts: ['tempo'] }), act('overwriteProfile', { parts: [] }), act('setTempo', { bpm: 150, from: 'play' }), act('overwriteProfile', { parts: ['tempo', 'mixer'] }),
    ...on('overwriteProfile', [['mixer', 'tempo'], ['nope'], 'tempo', null, ['tempo', 'tempo']], 'parts'), act('overwriteProfile'),
    fail(act('overwriteProfile', { parts: ['variant'] })), act('undoProfile'), act('overwriteProfile', { parts: ALL }), act('undoProfile'),
    sel('session'), act('overwriteProfile', { parts: ['tempo'] }), act('setFormTemplate', { template: 'off' }), () => sel(idOf('P')), act('overwriteProfile', { parts: ['form'] }),
    act('overwriteProfile', { parts: ALL.filter((p) => p !== 'form') }), sel('mine'), folderAdd('F'), act('overwriteProfile', { parts: ['tempo'] })]);
  LIMITS.renameNode = build([save('A'), act('renameNode', { name: '' }), act('renameNode', { name: '   ' }), act('renameNode', { name: 'B' }), act('renameNode', { name: 'b' }), sel('session'), save('C'),
    act('renameNode', { name: 'B' }), act('renameNode', { name: ' b ' }), act('renameNode', { name: 'x'.repeat(60) }), act('renameNode', { name: 'x'.repeat(61) }), act('renameNode', { name: 'a\nb' }),
    act('renameNode', { name: 5 }), act('renameNode'), fail(act('renameNode', { name: 'Z' })), fail(act('renameNode', { name: 'Z' }), 'throw'), act('renameNode', { name: 'Z' }),
    sel('mine'), folderAdd('F'), act('renameNode', { name: 'Funk 10' }), sel('mine'), act('renameNode', { name: 'X' }), sel('session'), act('renameNode', { name: 'X' }), sel('factory:funk'), act('renameNode', { name: 'X' })]);
  LIMITS.addFolder = build([sel('mine'), folderAdd('F'), folderAdd('f'), sel('mine'), folderAdd('f'), folderAdd(''), folderAdd('x'.repeat(61)), folderAdd('a\rb'),
    folderAdd('G', { id: '' }), folderAdd('G', { id: 'factory' }), () => folderAdd('G', { id: idOf('F') }), act('addFolder', { name: 'G' }),
    fail(folderAdd('G')), fail(folderAdd('G'), 'throw'), folderAdd('G'),
    sel('mine'), ...Array.from({ length: 8 }, (_, i) => folderAdd(`D${i + 1}`)), folderAdd('D9'), sel('session'), folderAdd('S'), save('P'), folderAdd('S')]);
  // "a" in F1 beside "A" at the top: A into F1 becomes "A (2)"
  LIMITS.moveNode = build([save('A'), sel('mine'), folderAdd('F1'), folderAdd('F2'), sel('session'), () => save('a', { folder: idOf('F1') }),
    () => act('moveNode', { id: idOf('A'), target: idOf('F1') }), () => act('moveNode', { id: idOf('A (2)'), target: idOf('F1') }), () => act('moveNode', { id: idOf('A (2)'), target: null }), () => act('moveNode', { id: idOf('F1'), target: idOf('F2') }), () => act('moveNode', { id: idOf('F1'), target: idOf('F1') }),
    () => act('moveNode', { id: idOf('A (2)'), target: 'nope' }), act('moveNode', { id: 'nope', target: null }), () => act('moveNode', { id: idOf('A (2)') }),
    () => act('moveNode', { id: idOf('A (2)'), target: idOf('A (2)') }), () => act('moveNode', { id: idOf('a'), target: null }),
    act('moveNode', { id: 5, target: null }),
    () => fail(act('moveNode', { id: idOf('F2'), target: null })), () => fail(act('moveNode', { id: idOf('F2'), target: null }), 'throw'), () => act('moveNode', { id: idOf('F2'), target: null }), act('undoProfile'),
    sel('mine'), ...['C1', 'C2', 'C3', 'C4', 'C5'].map((n) => folderAdd(n)), sel('mine'), ...['E1', 'E2', 'E3', 'E4'].map((n) => folderAdd(n)),
    () => act('moveNode', { id: idOf('C1'), target: idOf('E4') }), () => act('moveNode', { id: idOf('C1'), target: idOf('E3') }), act('undoProfile')]);
  LIMITS.deleteNode = build([act('deleteNode'), save('P'), act('deleteNode'), act('undoProfile'), sel('mine'), folderAdd('F'), folderAdd('G'), sel('session'), () => save('Q', { folder: idOf('G') }),
    () => sel(idOf('F')), act('deleteNode'), act('undoProfile'), () => sel(idOf('Q')), act('deleteNode'),
    fail(act('deleteNode')), fail(act('deleteNode'), 'throw'), act('deleteNode'), act('undoProfile'), act('undoProfile'), sel('mine'), act('deleteNode'), sel('factory:funk'), act('deleteNode')]);
  LIMITS.loadProfile = build([act('loadProfile'), save('Alles'), act('newVariant', { variant: 4321 }), act('setTempo', { bpm: 77, from: 'play' }), act('setMeter', { meter: '6/8' }),
    act('setLevel', { channel: 'bass', value: 30 }), act('setPan', { layer: 'bass', value: -40 }), act('setVoice', { layer: 'chords', id: 'organ', variant: 'jazz' }), act('setLeslie', { mode: 'fast' }),
    act('setFormTemplate', { template: 'jam' }), () => sel(idOf('Alles')), act('loadProfile'), fail(act('loadProfile')),
    sel('session'), save('Tempo', { parts: ['tempo'] }), act('setMeter', { meter: '4/4' }), () => sel(idOf('Tempo')), act('loadProfile'),
    sel('session'), save('Laenge', { parts: ['rhythm'] }), act('setFormTarget', { bars: 24 }), () => sel(idOf('Laenge')), act('loadProfile'), act('setFormTemplate', { template: 'off' }), act('loadProfile'),
    ...STYLES.flatMap((style) => [sel(`factory:${style}`), act('loadProfile')]), act('setFormTemplate', { template: 'auto' }), sel('factory:dreamy'), act('loadProfile'),
    sel('mine'), act('loadProfile'), sel('factory'), act('loadProfile')]);
  LIMITS.copyFactory = build([sel('factory:funk'), act('copyFactory', { name: 'Funk-Rock', id: nid() }), sel('factory:funk'), act('copyFactory', { name: 'Funk-Rock', id: nid() }), sel('factory:funk'),
    act('copyFactory', { name: 'funk-rock', id: nid() }), sel('factory:blues'), act('copyFactory', { name: '', id: nid() }), act('copyFactory', { name: 'x'.repeat(61), id: nid() }),
    act('copyFactory', { name: 'B', id: 'session' }), act('copyFactory', { name: 'B' }),
    fail(act('copyFactory', { name: 'Blues', id: nid() })), fail(act('copyFactory', { name: 'Blues', id: nid() }), 'throw'), act('copyFactory', { name: 'Blues', id: nid() }),
    sel('session'), act('copyFactory', { name: 'X', id: nid() }), sel('factory'), act('copyFactory', { name: 'X', id: nid() }), tog('factory'), sel('factory:rock')]);
  // an import of one profile selects it (and the import box is gone): "mine" is chosen again after each
  LIMITS.importProfile = build([imp(profileText('Eins'), 1), sel('session'), imp(profileText('Eins'), 1),
    sel('mine'), imp(folderText('Ordner', [tiny('a'), tiny('b'), { type: 'folder', name: 'Innen', items: [tiny('c')] }]), 5), imp(backupText([tiny('x'), tiny('y')]), 2),
    imp('kein JSON', 1), imp('{"format":"other","version":1}', 1), imp(profileText('Neu').replace('"version":2', '"version":99'), 1), sel('mine'), imp(folderText('Leer', []), 1),
    imp(JSON.stringify({ format: 'backingtrack-profile', version: 2, name: 'Teile', parts: { tempo: { bpm: 999 }, nope: 1, variant: { seed: 3 } } }), 1), sel('mine'),
    imp(folderText('Tief', chain(9, [tiny('ganz unten')])), 12),
    act('importProfile', { from: 'file', text: profileText('Datei'), size: Buffer.byteLength(profileText('Datei')), ids: idsFor(1) }), sel('mine'),
    act('importProfile', { from: 'file', text: profileText('Gross'), size: 5000001, ids: idsFor(1) }), act('importProfile', { from: 'file', text: profileText('Genau'), size: 5000000, ids: idsFor(1) }),
    sel('mine'), act('importProfile', { from: 'file', text: null, size: 10, ids: idsFor(1) }), act('importProfile', { from: 'text', text: null, ids: idsFor(1) }),
    act('importProfile', { from: 'file', text: profileText('X'), ids: idsFor(1) }), act('importProfile', { from: 'url', text: profileText('X'), ids: idsFor(1) }), act('importProfile', { from: 'text', text: profileText('X') }),
    act('importProfile', { from: 'text', text: profileText('X'), ids: ['', 'a'] }), act('importProfile', { from: 'text', text: profileText('X'), ids: ['d', 'd'] }),
    act('importProfile', { from: 'text', text: profileText('X'), ids: ['session'] }), () => act('importProfile', { from: 'text', text: profileText('X'), ids: [idOf('Eins')] }),
    act('importProfile', { from: 'text', text: profileText('X'), ids: idsFor(1001) }), imp(folderText('Kurz', [tiny('k1'), tiny('k2')]), 2),
    fail(imp(profileText('Kaputt'), 1)), fail(imp(profileText('Kaputt'), 1), 'throw'), act('undoProfile'),
    () => sel(idOf('Eins')), imp(profileText('Z'), 1), sel('factory:funk'), imp(profileText('Z'), 1), () => tog(idOf('Ordner')), () => sel(idOf('Innen')), imp(profileText('Hinein'), 1),
    sel('mine'), () => imp(backupText(Array.from({ length: 1001 }, (_, i) => tiny(`N${i}`))), 1000 - countNodes(ref.current().tree)),
    imp(profileText('Voll'), 1), sel('session'), save('Voll'), sel('mine'), folderAdd('Voll'), act('undoProfile')]);
  LIMITS.undoProfile = build([act('undoProfile'), save('A'), act('undoProfile'), sel('mine'), folderAdd('F'), sel('session'), save('B'),
    () => act('moveNode', { id: idOf('B'), target: idOf('F') }), act('undoProfile'), act('undoProfile'), () => sel(idOf('A')), act('deleteNode'), sel('session'), act('undoProfile'),
    () => sel(idOf('A')), act('overwriteProfile', { parts: ['tempo'] }), act('renameNode', { name: 'A2' }), act('undoProfile'),
    sel('mine'), imp(profileText('I'), 1), fail(act('undoProfile')), fail(act('undoProfile'), 'throw'), act('undoProfile'), sel('mine'), imp(profileText('J'), 1), { restart: true }, act('start', { variant: 5 }), act('undoProfile')]);
  // Fix wave of Phase 6 (F1, PROTOKOLL.md section 3a): after a profiles.json that could not be read every change of the tree is refused and writes nothing (what does not
  // change it acts as always) until "Erneut lesen" reads it; a damaged one is kept once as profiles.damaged.json before the first write of the tree, and a failing write of
  // that refuses the change; damaged and unreadable session.json and mix.json, writes of them that fail and then hold; reads that find nothing
  LIMITS.reloadProfiles = build([act('reloadProfiles'), save('A'), sel('mine'), folderAdd('F'), { restart: true, failReads: 'throw' }, act('start', { variant: 3 }),
    sel('session'), save('B'), sel('mine'), folderAdd('G'), sel('factory:funk'), act('copyFactory', { name: 'Funk', id: nid() }), sel('mine'), imp(profileText('I'), 1),
    sel('session'), save('Leer', { parts: [] }), act('setLevel', { channel: 'bass', value: 20 }), act('rememberSession', { bar: 2, at: 3 }),
    { action: act('reloadProfiles'), failReads: 'throw' }, sel('session'), save('C'), act('reloadProfiles', { extra: 1 }), act('reloadProfiles'),
    sel('session'), save('D'), () => sel(idOf('A')), act('deleteNode'), act('undoProfile'),
    { restart: true, stored: { 'profiles.json': 'kaputt' } }, act('start', { variant: 4 }), sel('session'), fail(save('E')), fail(save('E'), 'throw'), save('E'), sel('session'), save('F'),
    { restart: true, stored: { 'profiles.json': '{"items":5}', 'session.json': '{"parts":5}', 'mix.json': '[1]' } }, act('start', { variant: 5 }), act('resume', { playing: null }),
    sel('mine'), folderAdd('H'), fail(act('setLevel', { channel: 'drums', value: 30 })), act('setLevel', { channel: 'drums', value: 31 }), fail(act('rememberSession', { bar: 1, at: 2 }), 'throw'),
    act('rememberSession', { bar: 1, at: 3 }), { restart: true, failReads: 'none' }, act('start', { variant: 6 }), act('reloadProfiles'),
    { restart: true, failReads: 'throw' }, act('rememberSession', { bar: 4, at: 5 }), { action: act('reloadProfiles'), failReads: 'none' }, sel('mine'), folderAdd('K')]);
  LIMITS.rememberSession = build([act('rememberSession', { bar: 0, at: 0 }), act('rememberSession', { bar: 95, at: 1 }), act('rememberSession', { bar: 96, at: 2 }), act('rememberSession', { bar: 1000003, at: MAX }),
    ...on('rememberSession', [-1, 1.5, '3', null], 'bar', { at: 5 }), ...on('rememberSession', [-1, 2.5, '3', null], 'at', { bar: 5 }), act('rememberSession', { bar: 5 }), act('rememberSession', { at: 5 }),
    act('setFormTemplate', { template: 'off' }), act('setFormTarget', { bars: 24 }), act('rememberSession', { bar: 50, at: 6 }), act('setFormTemplate', { template: 'blues' }), act('rememberSession', { bar: 50, at: 7 }),
    // after the failed writes the offer is the last entry in memory, and the stored one after a restart
    fail(act('rememberSession', { bar: 9, at: 8 })), fail(act('rememberSession', { bar: 10, at: 9 }), 'throw'), { restart: true }, act('start', { variant: 6 }), act('resume', { playing: null }),
    act('rememberSession', { bar: 3, at: 10 }), { restart: true, failReads: 'throw' }, act('start', { variant: 7 }), act('resume', { playing: null }), { restart: true }]);
  LIMITS.resume = build([act('resume', { playing: null }), act('rememberSession', { bar: 40, at: 100 }), act('newVariant', { variant: 222 }), act('setLevel', { channel: 'master', value: 20 }),
    act('resume', { playing: null }), act('newVariant', { variant: 333 }), act('resume', { playing: { bar: 12, at: 200 } }), act('resume', { playing: null }),
    ...on('resume', [5, 'x', [], {}, { bar: 1 }, { bar: -1, at: 1 }, { bar: 1, at: 1.5 }], 'playing'), act('resume'),
    fail(act('resume', { playing: { bar: 7, at: 300 } })), fail(act('resume', { playing: null }), 'throw'), { restart: true }, act('resume', { playing: null }),
    act('start', { variant: 8 }), act('newVariant', { variant: 9 }), act('resume', { playing: null }), act('newVariant', { variant: 10 })]);
  // Task 32a: dragging a row (the rule of profiles.js 246-249): an entry at the top with no folder to go to (no target), a folder that holds eight levels (no target),
  // the deepest of eight folders (every folder above its own), a profile in it; a drop (moveNode) and every other change of the tree end the drag, a change that is not
  // stored does not, and neither does `start`; a new session has none
  const drag = (key) => act('profileDrag', { key });
  LIMITS.profileDrag = build([drag(null), ...on('profileDrag', ['mine', 'session', 'factory', 'factory:funk', 'nope', '', 5, ['a']], 'key'), act('profileDrag'),
    save('A'), () => drag(idOf('A')), drag(null), sel('mine'), folderAdd('F'), () => drag(idOf('A')), () => drag(idOf('F')),
    sel('mine'), ...Array.from({ length: 8 }, (_, i) => folderAdd(`D${i + 1}`)), () => drag(idOf('D1')), () => drag(idOf('D8')), () => drag(idOf('D7')),
    sel('session'), () => save('Tief', { folder: idOf('D7'), parts: ['tempo'] }), () => drag(idOf('Tief')), () => drag(idOf('A')),
    () => act('moveNode', { id: idOf('A'), target: idOf('D8') }), () => drag(idOf('A')), act('start', { variant: 9 }), sel('session'), fail(save('Kaputt')), fail(save('Kaputt'), 'throw'),
    () => act('moveNode', { id: idOf('A'), target: null }), () => drag(idOf('D8')), act('undoProfile'), () => drag(idOf('F')), () => sel(idOf('F')), act('deleteNode'),
    () => drag(idOf('D2')), act('setLevel', { channel: 'bass', value: 33 }), { restart: true }, () => drag(idOf('D3')), sel('mine'), imp(profileText('I'), 1), () => drag(idOf('D3')),
    { restart: true, failReads: 'throw' }, act('start', { variant: 10 }), () => drag(idOf('D3')), act('reloadProfiles'), () => drag(idOf('D3')), drag(null), drag(null)]);
  // Task 32a: the take-over of the old page's texts (importLegacy): the texts of a session of the web, into a storage that holds none of them, again (nothing), each into a
  // storage that holds the others, texts the readers find damaged or an old flat list, a storage whose writes fail or whose reads throw, a profiles.json that was unreadable
  const legacy = (profiles, session, mix) => act('importLegacy', { profiles, session, mix });
  const NONE = { restart: true, stored: { 'profiles.json': null, 'session.json': null, 'mix.json': null } };
  let old = {};
  LIMITS.importLegacy = build([legacy(null, null, null), act('importLegacy'), act('importLegacy', { profiles: 5, session: null, mix: null }), act('importLegacy', { profiles: null, session: null }),
    act('importLegacy', { profiles: null, session: [], mix: null }), save('A'), sel('mine'), folderAdd('F'), sel('session'), () => save('B', { folder: idOf('F') }),
    act('setLevel', { channel: 'drums', value: 40 }), act('setPan', { layer: 'bass', value: -50 }), act('rememberSession', { bar: 7, at: 1700000000000 }),
    () => { old = { profiles: ref.storage.text('profiles.json'), session: ref.storage.text('session.json'), mix: ref.storage.text('mix.json') }; return NONE; }, act('start', { variant: 2 }),
    () => legacy(old.profiles, old.session, old.mix), () => legacy(old.profiles, old.session, old.mix), act('resume', { playing: null }),
    NONE, act('start', { variant: 3 }), () => legacy(old.profiles, null, null), () => legacy(old.profiles, old.session, old.mix),
    () => ({ restart: true, stored: { 'profiles.json': null, 'session.json': old.session, 'mix.json': null } }), act('start', { variant: 4 }), () => legacy(old.profiles, '{"parts":5}', old.mix),
    // fix round 1: the app's own session.json and mix.json stored but damaged: not taken, and said failed (doubtful), not stored
    { restart: true, stored: { 'profiles.json': null, 'session.json': '{"parts":5}', 'mix.json': '[1]' } }, act('start', { variant: 12 }), () => legacy(null, old.session, old.mix),
    NONE, act('start', { variant: 5 }), legacy('kein JSON', 'x', '[1]'), legacy('{"items":5}', '{"parts":{}}', '5'), legacy('[]', null, '{"master":0.5,"pan":{"lead":0.25}}'),
    NONE, act('start', { variant: 6 }), () => legacy(JSON.stringify([{ name: 'Alt', profile: { format: 'backingtrack-profile', version: 1, track: { key: { root: 'A', mode: 'minor' }, bpm: 96,
      bars: [{ chord: { root: 'A', quality: 'min' }, beats: 4 }], seed: 3, length: 8 } } }]), null, null),
    NONE, act('start', { variant: 7 }), () => fail(legacy(old.profiles, old.session, old.mix)), () => fail(legacy(null, old.session, old.mix), 'throw'), () => legacy(old.profiles, old.session, old.mix),
    NONE, act('start', { variant: 8 }), () => ({ action: legacy(old.profiles, old.session, old.mix), failReads: 'throw' }), () => ({ action: legacy(old.profiles, old.session, old.mix), failReads: 'none' }),
    { ...NONE, failReads: 'throw' }, act('start', { variant: 9 }), () => legacy(old.profiles, old.session, old.mix), act('reloadProfiles'), () => legacy(old.profiles, null, null),
    () => ({ restart: true, stored: { 'profiles.json': 'kaputt' } }), act('start', { variant: 11 }), () => legacy(old.profiles, null, null), sel('session'), save('C'), drag(null)]);
  if (ref.ACTION_NAMES.some((name) => !LIMITS[name])) throw new Error(`no sequence at the limits for ${ref.ACTION_NAMES.filter((name) => !LIMITS[name])}`);
  for (const name of ref.ACTION_NAMES) sequence(LIMITS[name]);
  // Task 30b: new sessions on the same storage: what the sequence wrote, an earlier text of the same sequence, texts that are missing, damaged or of the old format, reads that fail
  let early = null, entry = null;
  const OLD_TRACK = { key: { root: 'A', mode: 'minor' }, bpm: 96, bars: [['A', 'min'], ['D', 'min'], ['E', 'maj'], ['A', 'min']].map(([root, quality]) => ({ chord: { root, quality }, beats: 4 })),
    tags: { development: ['fullFromStart'] }, timbre: { master: { echo: 0.2 } }, seed: 42, variety: true, length: 48, voices: { chords: { id: 'sample', variant: 'organ' } } };
  const OLD_LIST = JSON.stringify([{ name: ' Alt ', profile: { format: 'backingtrack-profile', version: 1, track: OLD_TRACK, scale: 'blues', style: 'funk', chordColor: 'sevenths', chordColorFromStyle: false, mix: { drums: 0.5 } } },
    { name: '', profile: { format: 'backingtrack-profile', version: 1, track: OLD_TRACK } }, { name: 'Kaputt', profile: 5 }, { name: 'Alt', profile: { format: 'backingtrack-profile', version: 1, track: OLD_TRACK } }]);
  const TREES = ['kein JSON', '{"items":5}', '[]', 'null', '{"version":2,"items":[]}', OLD_LIST,
    JSON.stringify({ version: 2, items: [tiny('Ohne Id'), { id: 'session', ...tiny('Reserviert', 2) }, { id: 'a', type: 'folder', name: 'Doppelt', items: [] }, { id: 'a', ...tiny('Doppelt', 3) },
      { id: '', type: 'folder', name: '  ', items: [{ id: '1', ...tiny('Eins', 4) }, { id: 3, ...tiny('Zahl', 5) }] }, { id: '2', type: 'note', name: 'x' }, { type: 'profile', name: 'Leer', parts: {} },
      { id: 'lang', ...tiny(`${'n'.repeat(70)}`, 6) }] }),
    JSON.stringify({ version: 2, items: chain(9, [tiny('unten')]) }), JSON.stringify({ version: 2, items: Array.from({ length: 1001 }, (_, i) => ({ id: `k${i}`, ...tiny(`K${i}`) })) })];
  const NEWER = JSON.stringify({ version: 99, items: [{ id: 'n', type: 'profile', name: 'Neu', color: 'rot', parts: { tempo: { bpm: 100, meter: [4, 4], neu: 1 }, zukunft: { x: 1 } } },
    { id: 'o', type: 'folder', name: 'Ordner', neu: true, items: [] }], extra: 1 }); // Task 32e
  const RESTARTS = [
    build([save('Erst'), () => { early = ref.storage.text('profiles.json'); return sel('mine'); }, folderAdd('F'), sel('session'), save('Zweit'), act('setLevel', { channel: 'drums', value: 35 }),
      act('setPan', { layer: 'lead', value: -60 }), act('newVariant', { variant: 77 }), act('rememberSession', { bar: 33, at: 1700000000000 }), act('newVariant', { variant: 78 }),
      { restart: true }, act('start', { variant: 11 }), act('resume', { playing: null }), act('newVariant', { variant: 79 }), { restart: true, failReads: 'throw' }, act('start', { variant: 12 }),
      act('resume', { playing: null }), { restart: true, failReads: 'none' }, { restart: true }, act('start', { variant: 13 }),
      () => ({ restart: true, stored: { 'profiles.json': early } }), sel('mine'), folderAdd('G'), { restart: true, stored: { 'profiles.json': null, 'session.json': null, 'mix.json': null } },
      act('start', { variant: 14 }), act('resume', { playing: null }), act('setLevel', { channel: 'bass', value: 10 }), { restart: true }, act('start', { variant: 15 })]),
    build(TREES.flatMap((text, i) => [{ restart: true, stored: { 'profiles.json': text } }, act('start', { variant: 20 + i }), sel('mine'), folderAdd('Neu'), { restart: true }])),
    build([act('setLevel', { channel: 'pad', value: 40 }), act('rememberSession', { bar: 20, at: 5 }), () => { entry = JSON.parse(ref.storage.text('session.json')); return act('newVariant', { variant: 5 }); },
      // each stored entry: offered or not, then start and "Weitermachen" (a bar beyond the loop starts at its last bar, app.js 233; without an offer the resume is refused)
      ...[(e) => ({ ...e, bar: 500 }), (e) => ({ ...e, bar: -1, at: 'x' }), (e) => ({ ...e, bar: 2.5, at: 1.5 }), (e) => ({ ...e, parts: { ...e.parts, harmony: { ...e.parts.harmony, scale: undefined } } })]
        .flatMap((change, i) => [() => ({ restart: true, stored: { 'session.json': JSON.stringify(change(entry)) } }), act('start', { variant: 40 + i }), act('resume', { playing: null })]),
      ...['x', '{"parts":{}}', JSON.stringify({ parts: { tempo: { bpm: 100 } }, bar: 3 }), 'null', '[]', '{"parts":5}']
        .flatMap((text, i) => [{ restart: true, stored: { 'session.json': text } }, act('start', { variant: 50 + i }), act('resume', { playing: null })]),
      ...['x', '[1,2]', '5', '{"bass":2,"drums":0.25,"pan":{"bass":-3,"lead":0.5}}', '{"master":0.5}', '{"pan":null}']
        .flatMap((text, i) => [{ restart: true, stored: { 'mix.json': text, 'session.json': null } }, act('start', { variant: 60 + i })]),
      { restart: true, stored: { 'mix.json': null } }, act('resume', { playing: null })]),
    build([probe('session', 'Aktuelle Sitzung'), probe('mine', 'Meine Profile'), probe('factory', 'x'), probe('factory:funk', 'Funk-Rock'), probe('factory:nope', 'x'), probe('nope', 'x'), probe('', 'x'),
      save('P'), () => probe(idOf('P'), 'egal'), sel('mine'), folderAdd('Leer'), () => probe(idOf('Leer'), 'x'), probe('mine', 'Meine Profile'), probe('session', 'Name mit "Zeichen" \\ und \n Zeile')]),
    // Task 32e, the user's decision of 2026-11-24 ("sichern, melden und dann überschreiben klingt gut"): a stored tree of version 99 with fields and a part this version does
    // not know is read as far as this version knows it and named with its version; the first change keeps its text as profiles.newer.json, then writes version 2 (a keep
    // that fails or throws refuses the change, the next keeps and writes), a second keeps nothing, a new session on the result names nothing; read again after an
    // unreadable start; importLegacy while it is named and once kept (failed), and of a newer text into an empty storage (taken, named, kept); a newer text that is
    // damaged, a version that is a text, 2 and 2.5
    build([{ restart: true, stored: { 'profiles.json': NEWER } }, act('start', { variant: 70 }), sel('mine'), fail(folderAdd('A')), fail(folderAdd('A'), 'throw'), folderAdd('A'),
      sel('session'), save('B'), { restart: true }, act('start', { variant: 71 }), sel('session'), save('C'),
      { restart: true, stored: { 'profiles.json': NEWER, 'profiles.newer.json': null }, failReads: 'throw' }, act('start', { variant: 72 }), act('reloadProfiles'), sel('session'), save('D'),
      { restart: true, stored: { 'profiles.json': NEWER } }, legacy(NEWER, null, null), sel('session'), save('E'), legacy(NEWER, null, null),
      { restart: true, stored: { 'profiles.json': null, 'profiles.newer.json': null } }, act('start', { variant: 73 }), legacy(NEWER, null, null), sel('session'), save('F'),
      ...['{"version":99,"items":5}', '{"version":"99","items":[]}', '{"version":2,"items":[]}', '{"version":2.5,"items":[]}']
        .flatMap((text, i) => [{ restart: true, stored: { 'profiles.json': text, 'profiles.newer.json': null } }, act('start', { variant: 74 + i }), sel('session'), save(`G${i}`)])]),
  ];
  for (const steps of RESTARTS) sequence(steps);
  // Fix wave of Phase 6 (F4): the web's two notices, fields of state() now. "Folge voll" (notice, refusals): set by addChord at 8 chords, kept by the actions that do not
  // clear it and by a repeat, cleared by each action that clears it in the web. "alle gesperrt" (rollNote): set by "Neu würfeln" with every part locked, kept by the
  // others (also a new form whose locks fell), cleared by each action of the strip (also one form-ui.js gives no result for) and by "Neu würfeln" when it rolls.
  const fill = () => () => { const c = chordsOf(); return Array.from({ length: Math.max(0, 8 - st().track.bars.length) }, (_, i) => act('addChord', c[(i * 5) % c.length])); };
  const full = () => [fill(), () => act('addChord', chordsOf()[0])];
  const other = (list, now) => list.find((x) => x !== now);
  const lockAll = () => () => (st().track.form?.sections ?? []).flatMap((s, i) => (s.locked ? [] : [act('selectPart', { index: i }), act('toggleLock')]));
  const NOTICES = [
    build([...full(), () => act('addChord', chordsOf()[1]), act('setTempo', { bpm: 101, from: 'play' }), act('toggleTag', { category: TAG_CATEGORIES[0].id, tag: TAG_CATEGORIES[0].tags[0] }),
      () => act('setRoot', { root: st().track.key.root, from: 'play' }), () => act('setRoot', { root: other(ROOTS, st().track.key.root), from: 'play' }),
      ...full(), () => act('setScale', { scale: other(SCALE_NAMES, st().scale), from: 'play' }), ...full(), act('newVariant', { variant: 31 }), ...full(), act('stepVariant', { dir: 1 }),
      ...full(), act('enterVariant', { variant: 32 }), ...full(), act('surprise', { variant: 33, style: 0.1, tempo: 0.2, scale: 0.3, root: 0.4 }), ...full(), act('start', { variant: 34 }),
      ...full(), act('setChordColor', { color: CHORD_COLORS[1] }), ...full(), () => act('setStyle', { style: other(STYLES, st().style), from: 'play' }), ...full(), act('removeChord', { index: 0 }),
      ...full(), sel('factory:funk'), act('loadProfile'), sel('session'), save('N'), ...full(), () => sel(idOf('N')), act('loadProfile'),
      act('rememberSession', { bar: 1, at: 2 }), ...full(), act('resume', { playing: null })]),
    build([lockAll(), act('rerollForm'), act('setTempo', { bpm: 99, from: 'play' }), act('setFormFeel', { knob: 'dynamics', value: 40 }), act('rerollForm'), act('selectPart', { index: 0 }),
      act('rerollForm'), () => act('editPart', { field: 'type', value: part().type }), () => act('editPart', { field: 'type', value: other(PART_TYPES, part().type) }),
      lockAll(), act('rerollForm'), act('movePart', { dir: -1 }), lockAll(), act('rerollForm'), act('copyPart'), lockAll(), act('rerollForm'), act('addPart'),
      lockAll(), act('rerollForm'), act('deletePart'), lockAll(), act('rerollForm'), act('toggleLock'), lockAll(), act('rerollForm'),
      () => act('setFormTarget', { bars: other(TARGET_SIZES, st().formTarget) }), act('rerollForm'), lockAll(), act('rerollForm'), act('start', { variant: 35 })]),
  ];
  for (const steps of NOTICES) sequence(steps);
  // Task 32a: dragging in the profile window, 30 sequences of 30 steps from a fork of their own (the random sequences above stay as they were): folders and profiles made
  // anywhere in the tree (deeper and deeper), drags of an own entry, of rows that are no entry and ends, drops onto a target the reference names, moves the drag did not
  // offer, changes of the tree while a drag is on (undo, delete, a save that is not stored)
  const D = createRng(2029).fork('drag-sequences');
  const anyD = (list) => list[Math.floor(D.next() * list.length)];
  for (let n = 0; n < 30; n++) {
    const steps = [];
    ref.reset();
    const push = (step) => { if (steps.length < 30) { steps.push(step); runStep(step); ref.storage.takeWrites(); } };
    const fresh = () => `d${n}-${steps.length}`;
    push(act('start', { variant: 100 + n }));
    while (steps.length < 30) {
      const r = D.next(), own = ownNodes(), folders = own.filter((x) => x.type === 'folder'), now = ref.current().drag;
      if (r < 0.2) { push(sel(folders.length && D.next() < 0.8 ? anyD(folders).id : 'mine')); push(act('addFolder', { name: `O${steps.length}`, id: fresh() })); }
      else if (r < 0.32) { push(sel('session')); push(act('saveProfile', { name: `P${steps.length}`, folder: folders.length && D.next() < 0.7 ? anyD(folders).id : null, parts: ['tempo'], id: fresh() })); }
      else if (r < 0.62) push(drag(D.next() < 0.1 ? null : own.length && D.next() < 0.9 ? anyD(own).id : anyD(['mine', 'session', 'factory', 'nope'])));
      else if (r < 0.8 && now?.targets.length) { const to = anyD(now.targets); push(act('moveNode', { id: now.key, target: to === 'mine' ? null : to })); push(drag(null)); }
      else if (r < 0.86 && own.length) push(act('moveNode', { id: anyD(own).id, target: folders.length && D.next() < 0.8 ? anyD(folders).id : null }));
      else if (r < 0.9) push(act('undoProfile'));
      else if (r < 0.94 && own.length) { push(sel(anyD(own).id)); push(act('deleteNode')); }
      else if (r < 0.97) { push(sel('session')); push(fail(act('saveProfile', { name: 'Nicht', folder: null, parts: ['tempo'], id: fresh() }))); }
      else push(drag(null));
    }
    sequence(steps);
  }
  // Task 32a: the constants the page lists and labels (tables()), as JSON.stringify's text: the order of the keys is the page's order of chips, voices and knobs
  cases.push({ fn: 'tables', in: null, out: JSON.stringify(ref.tables()) });
  // Task 32c: what the displays of the own songs' page show for a chord in a key (chordDisplays), as JSON.stringify's text, against the reference: the old page's lines
  // (track.js, mirrored) and the web's functions. Every root the analysis names and its modes (major, minor, dorian) with every scale of the page's select; every root with
  // chords of every kind the analysis names, as the chord that sounds, the next one and the part's (in the key and outside it); no chord that sounds, no next one, no chords,
  // names that are no chords, other modes and spellings, keys and scales that are none, texts that are no request
  {
    const { SCALES, allowedChords: allowedIn } = await load('core/music.js');
    const { chordName } = await load('core/chords.js');
    const ROOT_NAMES = ['C', 'C#', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B']; // analysis.cpp chordName
    const SUFFIXES = ['', 'm', 'dim', 'aug', 'sus2', 'sus4', '5', '7', 'maj7', 'm7', 'm7b5', 'dim7', '6', 'm6', 'add9', '9', 'm9']; // analysis.cpp chordName, every kind
    const before = cases.length;
    const display = (request) => { const text = typeof request === 'string' ? request : JSON.stringify(request); cases.push({ fn: 'chordDisplays', in: text, out: ref.chordDisplays(text) }); };
    let k = 0;
    for (const mode of ['major', 'minor', 'dorian']) for (const root of ROOT_NAMES) for (const scale of Object.keys(SCALES)) {
      const inKey = allowedIn({ root, mode }).map(chordName), j = k++;
      const other = (n) => ROOT_NAMES[(j + 5 * n) % 12] + SUFFIXES[(7 * j + 3 * n) % 17];
      display({ key: { root, mode }, scale, chords: [inKey[j % inKey.length], inKey[(j + 3) % inKey.length], other(1), other(2)],
        current: j % 2 ? inKey[(j + 1) % inKey.length] : other(0), next: j % 3 ? other(3) : inKey[(j + 2) % inKey.length] });
    }
    const KEYS = ['major', 'minor', 'dorian'].flatMap((mode) => ROOT_NAMES.map((root) => ({ root, mode })));
    for (let r = 0; r < 12; r++) for (let s = 0; s < 17; s++) {
      const j = r * 17 + s, key = KEYS[j % KEYS.length];
      display({ key, scale: Object.keys(SCALES)[j % 17], chords: [ROOT_NAMES[r] + SUFFIXES[s], ...allowedIn(key).map(chordName)], current: ROOT_NAMES[r] + SUFFIXES[s], next: ROOT_NAMES[(r + 7) % 12] + SUFFIXES[(s + 5) % 17] });
    }
    const A = { root: 'A', mode: 'minor' };
    for (const [current, next] of [[null, 'C'], ['Am', null], [null, null], ['', ''], [undefined, undefined], ['Am', 'Am'], ['Am7', 'Am'], ['E7', 'E']]) display({ key: A, scale: 'minorPentatonic', chords: ['Am', 'C', 'G'], current, next });
    for (const chords of [[], undefined, 'Am', null, { 0: 'Am' }]) display({ key: A, scale: 'minorPentatonic', chords, current: 'Am', next: 'E7' });
    for (const name of ['N', 'H7', 'x', '', ' Am', 'am', 'A\nm', 'Am\n', 'A\rm', 'A m', 'A ', 5, null, true, {}, ['Am'], 'Cconstructor', 'C__proto__', 'CtoString', 'Cmaj9', 'A7#9', 'C/E', 'Ammaj7', 'Asus', 'Bbb', 'G##', 'E#', 'Cb', 'Ä', '€', 'A€'])
      display({ key: A, scale: 'minor', chords: [name, 'Am', name], current: name, next: name });
    display({ key: { root: 'C', mode: 'major' }, scale: 'major', chords: ['C', 'F#', 'Bbm7', 'Ebaug'], current: 'F#', next: 'Bbm7' }); // outside the key: no node, tones outside the scale
    for (const key of [null, 'A', { root: 'H', mode: 'minor' }, { root: 'A', mode: 'aeolian' }, { root: 'A' }, { mode: 'minor' }, { root: 'A', mode: 'toString' }, { root: 'a', mode: 'minor' }, [], 5, { root: 'A', mode: 'minor', extra: 1 }])
      display({ key, scale: 'minor', chords: ['Am'], current: 'Am', next: 'C' });
    for (const scale of ['nope', null, 5, 'toString', '__proto__', '']) display({ key: A, scale, chords: ['Am'], current: 'Am', next: 'C' });
    display({ key: A, chords: ['Am'], current: 'Am', next: 'C' }); // no scale
    for (const text of ['', 'x', '[]', 'null', '5', '"Am"', '{}', '{"key":{"root":"A","mode":"minor"}}', '{"key":{"root":"A","mode":"minor"},"key":{"root":"C","mode":"major"},"scale":"major","current":"C"}']) display(text);
    for (const mode of ['phrygian', 'lydian', 'mixolydian']) for (const root of ['C', 'F#', 'Bb']) display({ key: { root, mode }, scale: 'major', chords: ['C', 'Dm', 'G7'], current: 'Dm', next: 'G7' });
    for (const root of ['Db', 'D#', 'Gb', 'G#', 'A#', 'Cb', 'E#', 'Fb', 'B#']) display({ key: { root, mode: 'minor' }, scale: 'minorPentatonic', chords: [`${root}m`, 'E'], current: `${root}m`, next: 'E7' });
    console.log(`chordDisplays: ${cases.length - before} cases`);
  }
  // Task 32f: what the own songs' page shows of a song's analysis and the corrections (trackView), as JSON.stringify's text, against the reference: the page's lines (track.js
  // at 2f33cc8, copied into session-reference.mjs). Synthetic analyses as btg::toJson writes them, seeded. Each case below that names a branch reaches it: `reaches` holds
  // on the reference's answer, and the export stops when it does not. Then seeded songs of every kind, one of ten minutes at 180 bpm, and requests that are not valid.
  {
    const V = createRng(2032).fork('track-view');
    const before = cases.length;
    const ms = (x) => Math.round(x * 1000) / 1000; // analysis.cpp toJson: times to the millisecond
    const ROOT_NAMES = ['C', 'C#', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B'];
    const KEYS = [...ROOT_NAMES, ...ROOT_NAMES.map((n) => `${n}m`)]; // 24 chords that plain() tells apart
    // `progression`: per bar its chord, or the list of its beats' chords; `pickup`: beats before the first "one" (with the first bar's chord); `pushed`: the bars whose first
    // chord comes an eighth before their first beat. The chords as the analysis writes them: one per change, with its end
    const analysisOf = ({ progression, per = 4, bpm = 120, meter = `${per}/4`, pickup = 0, pushed = [], jitter = 0.008, chords }) => {
      const beat = 60 / bpm, first = [progression[0]].flat()[0];
      const names = [...Array(pickup).fill(first), ...progression.flatMap((c) => (Array.isArray(c) ? c : Array(per).fill(c)))];
      const beats = names.map((_, k) => ms(0.3 + k * beat + (V.next() - 0.5) * jitter));
      const bars = progression.map((_, m) => pickup + m * per);
      const found = [];
      names.forEach((name, k) => {
        if (k > 0 && name === names[k - 1]) return;
        const early = pushed.some((m) => pickup + m * per === k);
        found.push({ t: ms(beats[k] - (early ? beat / 2 : 0)), chord: name });
      });
      found.forEach((c, k) => { c.end = found[k + 1]?.t ?? ms(beats.at(-1) + beat); });
      return { bpm: Math.round(bpm * 10) / 10, beatsPerBar: per, meter, beat1: bars[0] ?? 0, bars, tuningCents: 0, key: { root: 'A', mode: 'minor' }, scale: 'minorPentatonic', beats, chords: chords ?? found };
    };
    const request = (a, fix = {}) => JSON.stringify({ analysis: a, seconds: ms((a.beats.at(-1) ?? 0) + 0.5), shift: 0, edits: {}, ...fix });
    const view = (name, text, reaches) => {
      const out = ref.trackView(text);
      if (reaches && !reaches(out === '' ? null : JSON.parse(out))) throw new Error(`trackView: the case "${name}" does not reach its branch: ${out.slice(0, 300)}`);
      cases.push({ fn: 'trackView', in: text, out });
    };
    const times = (list, n) => Array.from({ length: n }, () => list).flat();
    const P4 = ['Am', 'F', 'C', 'G'];
    const song = analysisOf({ progression: times(P4, 4) });
    // the count: every tempo (none, 1 and texts count as none) with every pickup (0 and 2: an even first bar, 1 and 3: an odd one) and shift (both directions, with and
    // without the short first bar; the extra start before the first one when bars[0] + shift reaches a bar)
    for (const pickup of [0, 1, 2, 3]) {
      const a = analysisOf({ progression: times(P4, 4), pickup });
      for (const tempo of [undefined, 0.5, 2, 1, '2', null]) for (const shift of [0, 1, -1, 3, -3, 5, -6, 4]) view(`count ${pickup} ${tempo} ${shift}`, request(a, { tempo, shift }));
    }
    view('half, an odd first bar', request(analysisOf({ progression: times(P4, 4), pickup: 1 }), { tempo: 0.5 }), (v) => v.beats.length === 32 && v.bars.length === 8 && v.bars[0].beats.length === 4);
    view('half, an even first bar', request(analysisOf({ progression: times(P4, 4), pickup: 2 }), { tempo: 0.5 }), (v) => v.bars[0].beats.length === 1 && v.beats.length === 33);
    view('double', request(song, { tempo: 2 }), (v) => v.beats.length === 127 && v.bars.length === 32);
    view('shift on, a short first bar', request(song, { shift: 1 }), (v) => v.bars[0].beats.length === 1 && v.bars[1].first === 1);
    view('shift back', request(song, { shift: -1 }), (v) => v.bars[0].beats.length === 3 && v.bars[1].first === 3);
    view('shift with a pickup: a start before the first one', request(analysisOf({ progression: times(P4, 4), pickup: 2 }), { shift: 3 }), (v) => v.bars[1].first === 1 && v.bars[2].first === 5);
    // the parts: periods 1 (held four bars; held three is none), 2, 3, 4, 6 before 3, 8, 12, 24; a long pattern that is a short one played twice; a misread bar
    const first = (v) => v.sections[0];
    view('held four bars', request(analysisOf({ progression: ['C', 'C', 'C', 'C', 'Dm', 'E', 'F#m', 'Ab'] })), (v) => first(v).pattern?.length === 1 && first(v).repeats === 4);
    view('held three bars', request(analysisOf({ progression: ['C', 'C', 'C', 'Dm', 'E', 'F#m', 'Ab', 'Bb'] })), (v) => first(v).pattern === null);
    view('period 2', request(analysisOf({ progression: times(['Am', 'E'], 4) })), (v) => first(v).pattern?.length === 2 && first(v).repeats === 4);
    view('period 3', request(analysisOf({ progression: times(['C', 'F', 'G'], 3), per: 3 })), (v) => first(v).pattern?.length === 3);
    view('period 4', request(song), (v) => first(v).pattern?.length === 4 && first(v).repeats === 4 && v.sections.length === 1);
    view('period 6 before 3', request(analysisOf({ progression: times(['C', 'F', 'G', 'C', 'F', 'Am'], 3) })), (v) => first(v).pattern?.length === 6);
    view('period 12 before 6 and 3', request(analysisOf({ progression: times(['C', 'F', 'G', 'C', 'F', 'Am'], 4) })), (v) => first(v).pattern?.length === 12);
    view('period 8', request(analysisOf({ progression: times(KEYS.slice(0, 8), 2) })), (v) => first(v).pattern?.length === 8);
    view('period 12', request(analysisOf({ progression: times(KEYS.slice(0, 12), 2) })), (v) => first(v).pattern?.length === 12);
    view('period 24', request(analysisOf({ progression: times(KEYS, 2), bpm: 180 })), (v) => first(v).pattern?.length === 24);
    view('a short pattern played twice', request(analysisOf({ progression: times(P4, 8) })), (v) => first(v).pattern?.length === 4 && first(v).repeats === 8);
    const misread = times(P4, 4);
    misread[9] = 'Dm';
    view('a misread bar', request(analysisOf({ progression: misread })), (v) => v.sections.length === 1 && first(v).pattern.join() === 'Am,F,C,G');
    view('free bars next to each other', request(analysisOf({ progression: ['C', 'Dm', 'E', 'F#m', 'Ab', 'Bb', ...times(['Am', 'E'], 3)] })), (v) => first(v).pattern === null && first(v).end === v.bars[4].end); // the sixth free bar opens a pattern of two (a miss forgiven)
    view('the same pattern from another of its bars', request(analysisOf({ progression: [...times(P4, 2), 'D', 'D', 'D', 'D', ...times(['C', 'G', 'Am', 'F'], 2)] })),
      (v) => v.sections.length === 3 && v.sections[2].name === first(v).name && v.sections[1].name !== first(v).name);
    const eight = KEYS.slice(0, 8), twoOff = [...eight.slice(0, 6), 'Bm', 'Bbm'], threeOff = [...eight.slice(0, 5), 'Bm', 'Bbm', 'Am'];
    view('a quarter of the bars different', request(analysisOf({ progression: [...times(eight, 2), 'Gm', 'Gm', 'Gm', 'Gm', ...times(twoOff, 2), 'Dm', 'Dm', 'Dm', 'Dm', ...times(threeOff, 2)] })),
      (v) => v.sections[2].name === first(v).name && v.sections[4].name !== first(v).name);
    // more than eight patterns (the legend takes the eight that fill most, in the order they first appear) and more than 26 (the letters go on past Z, and past U+007F)
    const blocks = [3, 1, 4, 1, 5, 2, 6, 2, 7, 3].map((n, k) => times([KEYS[(2 * k) % 24], KEYS[(2 * k + 1) % 24]], n + 1));
    view('more than eight patterns', request(analysisOf({ progression: blocks.flat() })), (v) => v.sections.filter((s) => s.pattern).length === 10 && v.legend.length === 8);
    view('more than 26 patterns', request(analysisOf({ progression: Array.from({ length: 70 }, (_, k) => times([`X${k}`], 4)).flat(), bpm: 200 })),
      (v) => v.sections.at(-1).name === String.fromCharCode(65 + 69) && v.legend.length === 8);
    // names: those plain() does not read (N, empty), names that look like numbers (Object.keys puts array indices first: "3" before "7", "1" before "01", "9" before "10"),
    // and an empty bar (unsorted bar starts at double tempo), whose main chord is undefined, counted as "undefined" like a chord of that name
    view('names plain does not read', request(analysisOf({ progression: ['N', 'N', 'N', 'N', '', '', '', '', 'Am', ['N', '', 'Am', 'Am'], 'H7', 'am'] })), (v) => v.sections.some((s) => s.pattern?.[0] === 'N'));
    view('names like numbers, a bar', request(analysisOf({ progression: times([['7', '7', '3', '3'], '3'], 4) })), (v) => first(v).pattern?.length === 1 && first(v).repeats === 8);
    view('names like numbers, a pattern', request(analysisOf({ progression: ['Am', 'F', '10', 'G', 'Am', 'F', '9', 'G', ['01', '01', '1', '1'], '1'] })), (v) => first(v).pattern?.[2] === '9');
    view('an empty bar', request({ ...analysisOf({ progression: times(['undefined', 'C'], 4) }), bars: [0, 1, 4, 5, 8, 12, 16, 17, 20, 24, 28] }, { tempo: 2 }), (v) => v.bars.some((b) => b.beats.length === 0));
    // a pushed chord (its change an eighth before its beat), entered chords (one on a key that is no bar, one on the short first bar, one inside an analysis chord: the next
    // bar's change is on its beat, as that chord began before the beat before), /8 meters, fewer than ten beats, beats at the same time, no chords, one bar, no bars
    view('a pushed chord', request(analysisOf({ progression: times(P4, 4), pushed: [1, 5, 9] })), (v) => v.changes[1].t < v.bars[1].start && v.changes[1].chord === 'F');
    view('entered chords', request(analysisOf({ progression: times(['Am', 'Am', 'F', 'G'], 4), pickup: 2 }), { edits: { 0: 'C', 2: 'Dm', 999: 'E', 18: 'Bb' } }),
      (v) => v.bars[0].label === 'C' && v.bars[1].label === 'Dm' && v.changes.some((c) => c.t === v.bars[2].start && c.chord === 'Am'));
    for (const [per, meter, bpm] of [[6, '6/8', 240], [12, '12/8', 300], [3, '3/8', 180]])
      view(`meter ${meter}`, request(analysisOf({ progression: times(['Am', 'E'], 4), per, meter, bpm, jitter: 0 })), (v) => v.tempo[12] === `${Math.round(bpm / 3)} bpm · ${meter}`);
    const twelve = analysisOf({ progression: ['Am', 'C', 'G', 'E'], per: 3 });
    for (const beats of [8, 9, 10]) view(`${beats} beats`, request({ ...twelve, beats: twelve.beats.slice(0, beats) }), (v) => v.tempo.length === (beats > 9 ? beats + 1 : 0));
    view('beats at the same time', request({ ...song, beats: song.beats.map((t, k) => (k < 12 ? 0.5 : t)) }), (v) => v.tempo[0] === 'Infinity bpm · 4/4');
    view('no chords', request({ ...song, chords: [] }), (v) => v === null);
    view('no chords and no beats', request({ ...song, chords: [], beats: [], bars: [] }), (v) => v.bars.length === 0 && v.sections.length === 0);
    view('no chords, every bar entered', request({ ...analysisOf({ progression: ['Am', 'C'] }), chords: [] }, { edits: { 0: 'Am', 4: 'C' } }), (v) => v.changes.length === 2);
    view('one bar', request(analysisOf({ progression: ['Am'] })), (v) => v.bars.length === 1 && v.sections.length === 1 && v.tempo.length === 0);
    view('one bar, the half tempo', request(analysisOf({ progression: ['Am'] }), { tempo: 0.5 }), (v) => v.beats.length === 2);
    view('no bars', request({ ...song, bars: [] }), (v) => v.bars.length === 1);
    view('no bars, the half tempo', request({ ...song, bars: [] }, { tempo: 0.5 }), (v) => v.beats.length === 0 && v.bars.length === 0);
    view('no bars, the one moved', request({ ...song, bars: [] }, { shift: 1 }), (v) => v.bars.length === 1); // grid.bars[0] + shift is NaN: no start before the first one
    view('no chord yet at the first beats: the first of the list', request({ ...song, chords: [{ t: 5, chord: 'E' }, { t: 3, chord: 'Am' }] }), (v) => v.changes[0].chord === 'E' && v.changes[0].t === 5);
    // seeded songs: sections of every period with repeats, misreads, bars of two chords, pushed chords, pickups, meters; each with a correction the page can hold
    const SUFFIX = ['', 'm', '7', 'm7', 'maj7', 'sus4', '5', 'dim'];
    for (let n = 0; n < 80; n++) {
      const per = V.pick([4, 4, 4, 3, 6, 12, 5, 2]), pool = Array.from({ length: 6 }, () => V.pick(ROOT_NAMES) + V.pick(SUFFIX)), progression = [];
      while (progression.length < 24 + V.int(0, 60)) {
        const period = V.pick([1, 1, 2, 3, 4, 4, 6, 8, 8, 12, 16, 24]), pattern = Array.from({ length: period }, () => V.pick(pool)), repeats = V.int(1, 4);
        for (let r = 0; r < repeats; r++) for (const c of pattern) progression.push(V.next() < 0.05 ? V.pick(pool) : V.next() < 0.1 ? [...Array(per - 1).fill(c), V.pick(pool)] : c);
      }
      const a = analysisOf({ progression, per, meter: `${per}/${per % 3 === 0 && per > 3 ? 8 : 4}`, bpm: V.int(60, 200), pickup: V.int(0, per - 1),
        pushed: Array.from({ length: V.int(0, 4) }, () => V.int(1, progression.length - 1)) });
      const edits = Object.fromEntries(Array.from({ length: V.int(0, 3) }, () => [a.bars[V.int(0, a.bars.length - 1)] + V.int(0, 1), V.pick(KEYS)]));
      view(`seeded ${n}`, request(a, { shift: V.int(-3, 3), tempo: V.pick([undefined, undefined, 0.5, 2]), edits }));
    }
    // ten minutes at 180 bpm: 1800 beats, 450 bars, a form of free bars, verses, a bridge and choruses, misreads, bars of two chords and pushed chords
    const form = [['Am', 'C', 'G', 'F'], ['Am', 'F', 'C', 'G', 'Am', 'F', 'E', 'E'], ['Dm', 'F', 'G', 'C', 'Dm', 'F', 'Bb', 'E'], ['C', 'G', 'Am', 'F']];
    const long = ['Am', 'E7', 'Am', 'G'];
    while (long.length < 450) {
      const part = form[V.int(0, 3)];
      for (let r = V.int(2, 4); r > 0 && long.length < 450; r--) for (const c of part) if (long.length < 450) long.push(V.next() < 0.02 ? V.pick(KEYS) : V.next() < 0.05 ? [c, c, c, V.pick(part)] : c);
    }
    const tenMinutes = analysisOf({ progression: long, bpm: 180, pushed: Array.from({ length: 40 }, () => V.int(1, 449)) });
    view('ten minutes at 180 bpm', request(tenMinutes), (v) => v.beats.length === 1800 && v.bars.length === 450);
    view('ten minutes at 180 bpm, corrected', request(tenMinutes, { shift: 1, edits: { 101: 'Dm', 205: 'C' } }), (v) => v.bars.length === 451);
    // requests that are not valid: no JSON, no object, an analysis without beats or of a wrong type in any field the page reads, corrections of a wrong type, a name
    // every object has; and the edges that are valid (an empty edits object, beats of the same time, a bar start beyond the beats)
    const fields = JSON.parse(request(song));
    const without = (path) => { const r = structuredClone(fields); const [o, k] = path.length === 1 ? [r, path[0]] : [r.analysis, path[1]]; delete o[k]; return JSON.stringify(r); };
    const set = (path, value) => { const r = structuredClone(fields); if (path.length === 1) r[path[0]] = value; else r.analysis[path[1]] = value; return JSON.stringify(r); };
    for (const text of ['', 'x', '[]', 'null', '5', '"a"', '{}', '{"analysis":null}', `${request(song)}x`]) view('not valid', text, (v) => v === null);
    for (const path of [['analysis'], ['seconds'], ['shift'], ['edits'], ['a', 'beats'], ['a', 'bars'], ['a', 'beatsPerBar'], ['a', 'meter'], ['a', 'chords']]) view(`without ${path}`, without(path), (v) => v === null);
    for (const [path, value] of [[['analysis'], []], [['seconds'], '200'], [['shift'], 0.5], [['shift'], '1'], [['edits'], []], [['edits'], { 4: 5 }], [['edits'], { 4: 'constructor' }],
      [['edits'], { 4: null }], [['a', 'beats'], 'x'], [['a', 'beats'], [0.5, '1']], [['a', 'beats'], [1, 0.5]], [['a', 'bars'], [0, 4.5]], [['a', 'bars'], [-4, 0]], [['a', 'bars'], ['0']],
      [['a', 'beatsPerBar'], 0], [['a', 'beatsPerBar'], 2.5], [['a', 'beatsPerBar'], '4'], [['a', 'meter'], 4], [['a', 'chords'], {}], [['a', 'chords'], [{ chord: 'Am' }]],
      [['a', 'chords'], [{ t: 0, chord: 5 }]], [['a', 'chords'], [{ t: 0, chord: 'toString' }]], [['a', 'chords'], [{ t: 0, chord: '__proto__' }]], [['a', 'chords'], ['Am']]])
      view(`${path} ${JSON.stringify(value)}`, set(path, value), (v) => v === null);
    for (const [path, value] of [[['edits'], {}], [['tempo'], 'half'], [['a', 'bars'], [0, 4, 2000]], [['a', 'chords'], [{ t: 0, chord: 'Hm' }, { t: 3, chord: 'valueOf2' }]]]) view(`${path} ${JSON.stringify(value)}`, set(path, value), (v) => v !== null);
    console.log(`trackView: ${cases.length - before} cases`);

    // Task TC-1: the corrections (Corrections, PROTOKOLL.md section 4d) against the page's rules (session-reference.mjs corrections): sequences of loads and actions, per
    // step of an action whether the corrections changed, and per step the view's text. Each rule and each pair of rules in both orders on a song with every correction in
    // force; the bar a chord is entered in, at places before the first bar, on a bar's end and just before it, after the last, with each tempo and the "one" moved; songs kept
    // apart by name and by length; actions that are not valid; seeded sequences. Each case that names what it reaches holds it on the reference's answers.
    const C = createRng(2033).fork('corrections');
    const fromCorrections = cases.length;
    const loaded = (a, name = 'song.mp3', seconds = ms((a.beats.at(-1) ?? 0) + 0.5)) => ({ load: { name, seconds, analysis: JSON.stringify(a) } });
    const act = (action, fields = {}) => JSON.stringify({ action, ...fields });
    const play = (name, steps, reaches) => {
      const c = ref.corrections();
      const out = steps.map((s) => {
        if (typeof s !== 'string') { c.load(s.load.name, s.load.seconds, s.load.analysis); return { view: c.view() }; }
        const changed = c.apply(s);
        return { changed, view: c.view() };
      });
      const views = out.map((o) => JSON.parse(o.view));
      if (reaches && !reaches(views, out)) throw new Error(`corrections: the case "${name}" does not reach what it names: ${out.at(-1).view.slice(0, 300)}`);
      cases.push({ fn: 'corrections', in: steps, out });
    };
    const SCALE_IDS = ref.tables().SCALES;
    const tune = analysisOf({ progression: times(P4, 2), pickup: 1 }); // eight bars and a short first one
    const RULES = {
      enterChord: (k) => act('enterChord', { at: 1.4 + k, chord: KEYS[5 + k] }),
      oneBack: () => act('oneBack'), oneOn: () => act('oneOn'), tempoHalf: () => act('tempoHalf'), tempoDouble: () => act('tempoDouble'),
      setScale: (k) => act('setScale', { scale: SCALE_IDS[3 + k] }),
      reset: () => act('reset'),
    };
    // each rule and each pair in both orders (a rule twice with the same value: the select's scale reports no change), after every correction is in force
    const prelude = [loaded(tune), act('setScale', { scale: SCALE_IDS[1] }), act('tempoDouble'), act('oneOn'), act('enterChord', { at: 2.2, chord: 'C' })];
    play('the prelude', prelude, (v) => v.at(-1).fix.tempo === 2 && v.at(-1).fix.shift === 1 && Object.keys(v.at(-1).fix.edits).length === 1 && v.at(-1).fix.scale === SCALE_IDS[1]);
    for (const [first, one] of Object.entries(RULES)) {
      play(`rule ${first}`, [...prelude, one(0)]);
      for (const [second, other] of Object.entries(RULES)) play(`rules ${first}, ${second}`, [...prelude, one(0), other(first === second ? 0 : 1)]);
    }
    play('half after double counts as found, double after half too', [...prelude, act('tempoHalf'), act('tempoHalf'), act('tempoDouble'), act('tempoDouble')],
      (v) => v[5].fix.tempo === 1 && v[6].fix.tempo === 0.5 && v[7].fix.tempo === 1 && v[8].fix.tempo === 2);
    play('the analysis\'s scale chosen: no change', [loaded(tune), act('setScale', { scale: tune.scale }), act('setScale', { scale: SCALE_IDS[2] }), act('setScale', { scale: tune.scale }), act('reset'), act('setScale', { scale: tune.scale })],
      (v, out) => out[1].changed === false && out[3].changed === true && v[3].fix.scale === tune.scale && out[5].changed === false);
    // the bar found: with each tempo and the "one" moved, at places before the first bar, on and just before a bar's end, inside, after the last
    const sixteen = analysisOf({ progression: times(P4, 4), pickup: 1 }); // eight bars at half the tempo
    for (const tempo of [[], ['tempoHalf'], ['tempoDouble']]) for (const shift of [[], ['oneOn'], ['oneBack'], ['oneOn', 'oneOn', 'oneOn']]) {
      const setup = [loaded(sixteen), ...tempo.map((x) => act(x)), ...shift.map((x) => act(x))];
      const probe = ref.corrections();
      probe.load(setup[0].load.name, setup[0].load.seconds, setup[0].load.analysis);
      setup.slice(1).forEach((s) => probe.apply(s));
      const bars = JSON.parse(probe.view()).view.bars, last = bars.at(-1);
      const places = [[-1, 0], [0, 0], [bars[0].start - 0.01, 0], [bars[0].end - 1e-9, 0], [bars[0].end, 1], [(bars[2].start + bars[2].end) / 2, 2], [bars[3].end, 4], [last.start, bars.length - 1],
        [last.end - 1e-9, bars.length - 1], [last.end, bars.length - 1], [last.end + 5, bars.length - 1], [1e9, bars.length - 1]];
      play(`the bar found, tempo ${tempo}, the "one" ${shift}`, [...setup, ...places.map(([at], k) => act('enterChord', { at, chord: KEYS[k] }))],
        (v) => places.every(([, bar], k) => v[setup.length + k].fix.edits[bars[bar].first] === KEYS[k]));
    }
    // songs kept apart: by name, by the length in whole seconds (two lengths that round alike are one song); corrections read back when a song comes again
    const other = analysisOf({ progression: times(['Dm', 'G'], 4) });
    play('songs kept apart', [loaded(tune, 'a.mp3', 40.2), act('oneOn'), act('enterChord', { at: 3, chord: 'E' }), loaded(other, 'b.mp3', 40.2), act('tempoDouble'), loaded(tune, 'a.mp3', 40.2),
      loaded(tune, 'a.mp3', 41), act('setScale', { scale: SCALE_IDS[4] }), loaded(tune, 'a.mp3', 39.6), loaded(tune, 'b.mp3', 40.2), loaded(tune, 'a.mp3', 40.8)],
    (v) => v[5].fix.shift === 1 && v[5].fix.edits && Object.keys(v[5].fix.edits).length === 1 && v[6].fix.shift === 0 && v[8].fix.shift === 1 && v[9].fix.tempo === 2 && v[10].fix.scale === SCALE_IDS[4]);
    // not valid: before a song, texts that are no action, unknown actions, fields of another kind; a song whose analysis has no chords (no bars: no chord can be entered)
    play('not valid', [act('oneOn'), act('enterChord', { at: 1, chord: 'C' }), act('setScale', { scale: SCALE_IDS[2] }), act('reset'), act('tempoHalf'), loaded(tune), '', 'x', '[]', 'null', '5', '"oneOn"', '{}',
      act('nope'), act('toString'), act('__proto__'), act('OneOn'), '{"action":5}', '{"action":null}', act('enterChord', { chord: 'C' }), act('enterChord', { at: '1', chord: 'C' }), act('enterChord', { at: 1 }),
      act('enterChord', { at: null, chord: 'C' }), act('enterChord', { at: 1, chord: 5 }), act('enterChord', { at: 1, chord: null }), act('enterChord', { at: 1, chord: 'toString' }),
      act('enterChord', { at: 1, chord: '__proto__' }), act('enterChord', { at: 1, chord: ['C'] }), act('setScale', {}), act('setScale', { scale: 'nope' }), act('setScale', { scale: 5 }),
      act('setScale', { scale: 'toString' }), act('setScale', { scale: null }), act('oneOn', { extra: [1, { a: 2 }] }), act('enterChord', { at: 1.5, chord: '' }), act('enterChord', { at: 1.5, chord: 'N' }),
      loaded({ ...tune, chords: [] }, 'none.mp3'), act('enterChord', { at: 1, chord: 'C' }), act('oneOn'), act('setScale', { scale: SCALE_IDS[2] })],
    (v, out) => out.slice(0, 5).every((o) => o.changed === false) && v[0].fix === null && out.filter((o) => o.changed).length === 5 && v.at(-1).view === null);
    // seeded: two or three songs, corrections of every kind, now and then a song again or an action that is not valid
    const songs = [tune, other, analysisOf({ progression: times(['Am', 'C', 'G', 'E'], 3), per: 3, meter: '3/4', pickup: 2 }), analysisOf({ progression: times(P4, 3), pushed: [1, 5] })];
    const KINDS = ['enterChord', 'enterChord', 'enterChord', 'oneBack', 'oneOn', 'tempoHalf', 'tempoDouble', 'setScale', 'reset', 'load', 'nope'];
    for (let n = 0; n < 24; n++) {
      const pool = songs.slice(0, C.int(2, 4)), steps = [loaded(pool[0], 's0.mp3')];
      let song = pool[0];
      for (let k = 0; k < 20; k++) {
        const kind = C.pick(KINDS);
        if (kind === 'load') { const s = C.int(0, pool.length - 1); song = pool[s]; steps.push(loaded(song, `s${s}.mp3`)); }
        else if (kind === 'enterChord') steps.push(act('enterChord', { at: C.int(-2, Math.ceil(song.beats.at(-1)) + 2) + C.pick([0, 0.25, 0.5]), chord: C.pick([...KEYS, 'N', 'C7', 'Gmaj7']) }));
        else if (kind === 'setScale') steps.push(act('setScale', { scale: C.pick([...SCALE_IDS, song.scale, 'nope']) }));
        else steps.push(act(kind));
      }
      play(`seeded ${n}`, steps);
    }
    console.log(`corrections: ${cases.length - fromCorrections} cases`);
  }
  // texts that are no action, and the reader's edges (track.cpp's Reader, JSON.parse's rules): a key twice (the last value), a field more (not read), a byte order
  // mark (no JSON), a lone surrogate in a field not read, a field nested so that the text is 64 levels deep (the reader's limit, see PROTOKOLL.md: deeper is no JSON there)
  sequence(['', ' ', 'x', '{', '}', '[]', '5', 'null', 'true', '"start"', '{}', '{"action":5}', '{"action":null}', '{"action":"nope"}', '{"action":"toString"}', '{"action":"__proto__"}', '{"action":"constructor"}',
    '{"action":"Start","variant":1}', '{"action":"setTempo","bpm":"x","bpm":120,"from":"play"}', '{"action":"setTempo","bpm":121,"from":"play","extra":[1,{"a":2}]}', '{"action":"setTempo","bpm":1.22e2,"from":"play"}',
    '{"action":"setTempo","bpm":123,"from":"play"}x', ' {"action":"setTempo","bpm":124,"from":"play"} ', '{"action":"setTempo","bpm":125,"from":"pl\\u0061y"}', `${'['.repeat(5000)}${']'.repeat(5000)}`,
    `{"action":"setTempo","bpm":126,"from":"play","deep":${'['.repeat(63)}${']'.repeat(63)}}`, '{"action":"setTempo","bpm":127,"from":"play",}', '{"action":"setTempo","bpm":1e999,"from":"play"}',
    '﻿{"action":"setTempo","bpm":128,"from":"play"}', '{"action":"setTempo","bpm":129,"from":"play","x":"\\ud800"}', '{"action":"setTempo","bpm":130,"from":"\\ud800"}']);
  const total = Object.values(stats).reduce((n, s) => n + s.count, 0);
  const sum = (key) => Object.values(stats).reduce((n, s) => n + s[key], 0);
  console.log(`session: ${cases.filter((c) => c.fn === 'session').length} sequences, ${total} actions (${sum('refused')} refused, ${sum('repeat')} repeats) and ${noAction} texts that name no action;`
    + ` ${special.failing} steps with a failing storage, ${special.restarts} new sessions on the same storage (followed by ${Object.entries(afterRestart).map(([k, n]) => `${k} ${n}`).join(', ')}),`
    + ` ${special.probes} export probes, ${special.places} places asked of position`);
  for (const [name, s] of Object.entries(stats)) {
    console.log(`  ${name.padEnd(18)} ${String(s.count).padStart(5)}  refused ${String(s.refused).padStart(4)} (${Math.round((100 * s.refused) / Math.max(1, s.count))} %)  repeats ${String(s.repeat).padStart(4)}`);
  }
}

// Task 30a: the profiles (native/core/src/profiles.cpp, profile_tree.cpp): the cases are in export-logic-profiles.mjs (the inputs of the four tests of tests/core, the mutation
// corpora, the broken files, the limits, the store, the order of names). It prints how many cases it made for what.
{
  const { profileCases } = await import(new URL('./export-logic-profiles.mjs', import.meta.url).href);
  const before = cases.length;
  const counts = await profileCases({ cases, load, mutations, ref: await import(new URL('./session-reference.mjs', import.meta.url).href) });
  console.log(`profiles: ${cases.length - before} cases (${Object.entries(counts).map(([name, n]) => `${name} ${n}`).join(', ')})`);
}

// Task 31: what the app's shell sends the page for its lanes (native/PROTOKOLL.md section 7, generator.h): laneKey (ui/lanes.js 10), byte for byte, of every track of
// the parity set and of tracks without its optional fields; buildEvents as eventsJson writes it (compared as values), for tracks whose events together have every field.
{
  const { laneKey } = await load('ui/lanes.js');
  const { buildEvents } = await load('core/events.js');
  const bare = parityTracks.slice(0, 20).map(({ groove, complexity, loose, ornaments, form, variety, ...rest }) => rest);
  add('laneKey', (text) => laneKey(JSON.parse(text)), [...parityTracks, ...bare].map((t) => JSON.stringify(t)));
  const FIELDS = ['t', 'bar', 'type', 'beat', 'chord', 'name', 'kind', 'index', 'layer', 'midi', 'vel', 'dur', 'art', 'artSemi', 'artTime', 'artRate', 'strum', 'strumUp', 'leslie', 'swell', 'ring'];
  const seen = new Set(), picked = [];
  for (const t of parityTracks) {
    if (FIELDS.every((f) => seen.has(f))) break;
    const keys = new Set(buildEvents(t).flatMap((e) => Object.entries(e).filter(([, v]) => v !== undefined).map(([k]) => k)));
    if ([...keys].some((k) => !seen.has(k))) { picked.push(t); keys.forEach((k) => seen.add(k)); }
  }
  const missing = FIELDS.filter((f) => !seen.has(f));
  if (missing.length) throw new Error(`no track of the parity set has events with ${missing.join(', ')}`);
  add('eventsJson', (text) => buildEvents(JSON.parse(text)), picked.map((t) => JSON.stringify(t)));
  // Task 31, fix round 1: the beat at which a bar begins (generator.h barStart), the start bar's sum of src/audio/play.js 39-46 in beats, on the normalized
  // track with the web's chordIndex; a bar outside the loop is play()'s RangeError ({ threw: true }). Every 4th track of the parity set (all meters, with
  // and without a form), at the first, second, middle and last bar and just outside.
  const { normalizeTrack } = await load('core/track.js');
  const { chordIndex } = await load('core/form.js');
  const starts = parityTracks.filter((t, i) => i % 4 === 0).flatMap((t) => {
    const length = normalizeTrack(t).length;
    return [0, 1, Math.floor(length / 2), length - 1, length, -1].map((bar) => ({ text: JSON.stringify(t), bar }));
  });
  add('barStart', ({ text, bar }) => {
    const t = normalizeTrack(JSON.parse(text));
    if (!(Number.isInteger(bar) && bar >= 0 && bar < t.length)) return { threw: true };
    let beats = 0;
    for (let i = 0; i < bar; i++) beats += t.bars[chordIndex(t, i)].beats;
    return beats;
  }, starts);
  console.log(`lanes: laneKey of ${parityTracks.length + bare.length} tracks, eventsJson of ${picked.length} tracks (fields ${[...seen].join(', ')}), barStart ${starts.length} cases `
    + `(meters ${[...new Set(parityTracks.filter((t, i) => i % 4 === 0).map((t) => JSON.stringify(normalizeTrack(t).meter)))].join(' ')})`);
}

// The cases go to chunk files (logic-001.json, ...: each a JSON list of cases, a new one begun once the current passes CHUNK_BYTES), so that the
// test never holds the whole reference; logic.json is the manifest: { total, chunks: [{ file, count }] } in the order of the cases.
const CHUNK_BYTES = 16e6;
mkdirSync(outDir, { recursive: true });
for (const name of readdirSync(outDir)) if (/^logic(-\d+)?\.json$/.test(name)) rmSync(join(outDir, name)); // chunks of an earlier run
const chunks = [];
let pending = [], pendingBytes = 0;
const flush = () => {
  if (!pending.length) return;
  const file = `logic-${String(chunks.length + 1).padStart(3, '0')}.json`;
  writeFileSync(join(outDir, file), `[${pending.join(',')}]`);
  chunks.push({ file, count: pending.length });
  pending = [];
  pendingBytes = 0;
};
for (const c of cases) {
  const text = JSON.stringify(c);
  pending.push(text);
  pendingBytes += text.length + 1;
  if (pendingBytes >= CHUNK_BYTES) flush();
}
flush();
writeFileSync(join(outDir, 'logic.json'), JSON.stringify({ total: cases.length, chunks }));
console.log(`logic.json: ${cases.length} cases of ${new Set(cases.map((c) => c.fn)).size} functions in ${chunks.length} chunks`);
