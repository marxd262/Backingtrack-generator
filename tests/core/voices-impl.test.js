// Die Sample-Stimmen und ihre Packs: Feinwerte, Pack-Zuordnung, Tastenbelegung der Kits. Die Tabellen kommen aus den Daten des Kerns
// (native/core/data), die Pack-Werkzeuge aus scripts/.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { PACKS as SCRIPT_PACKS } from '../../scripts/extract-samples.mjs';
import { SFZ_PACKS } from '../../scripts/import-sfz.mjs';

const data = (name) => JSON.parse(readFileSync(new URL(`../../native/core/data/${name}.json`, import.meta.url), 'utf8'));
const music = data('music'), sound = data('sound');
const VOICE_LAYERS = Object.keys(music.voices);
const VOICES = Object.fromEntries(Object.entries(music.voices).map(([layer, voices]) => [layer, Object.fromEntries(Object.entries(voices).map(([id, variants]) => [id, { variants }]))]));
const TUNABLES = sound.tunables;
const packIdFor = (layer, variant) => sound.packs[`${layer}/sample/${variant}`];
const hitKeysFor = (layer, variant) => sound.hitKeys[`${layer}/sample/${variant}`] ?? sound.hitKeys[layer];

// Task 10: Sample-Varianten für Bass, Akkorde, Lead, Schlagzeug und Percussion
const NEW_SAMPLES = [['bass', 'upright'], ['chords', 'muted'], ['chords', 'jazz'], ['chords', 'funk'], ['chords', 'steel'], ['chords', 'nylon'], ['chords', 'twelve'], ['lead', 'flute'], ['lead', 'sax'], ['lead', 'synth'],
  ...['standard', 'brushes', 'rimshot', 'jazz', 'electronic', '808', 'muldjord', 'legacy'].map((v) => ['drums', v]), ['percussion', 'studio']];

test('jede Sample-Stimme hat einen gemessenen Pegel (level) und ein vorhandenes Pack; Rimshot nutzt das Standard-Kit', () => {
  for (const layer of VOICE_LAYERS) {
    for (const variant of VOICES[layer].sample?.variants ?? []) {
      const key = `${layer}/sample/${variant}`;
      assert.ok(TUNABLES[key]?.level, `${key}: level`);
      assert.ok(Object.hasOwn(SCRIPT_PACKS, packIdFor(layer, variant)) || Object.hasOwn(SFZ_PACKS, packIdFor(layer, variant)), `${key}: Pack ${packIdFor(layer, variant)}`);
    }
  }
  assert.equal(packIdFor('drums', 'rimshot'), 'drums-naked'); // seit 2026-11-16 spielen Standard- und Rimshot-Kit Naked Drums
  assert.equal(packIdFor('drums', 'standard'), 'drums-naked');
  assert.equal(packIdFor('drums', 'legacy'), 'drums-standard'); // das alte MuseScore-Kit als Legacy Drums
  assert.equal(packIdFor('drums', '808'), 'drums-808');
  assert.equal(packIdFor('lead', 'guitar'), 'chords-freepats');
  assert.ok(VOICES.lead.sample.variants.includes('guitar'));
  for (const key of ['bass/sample/upright', 'chords/sample/muted']) assert.ok(TUNABLES[key].decay, `${key}: decay`);
});

// Stufe 1 der natürlicheren Gitarren: Anschlagkurve, Helligkeit nach Anschlag, ohne Endschleife, kleine Zufallsabweichung
const GUITARS = ['guitar', 'muted', 'jazz', 'funk', 'steel', 'nylon', 'twelve', 'freepats', 'freepatsjazz', 'legacyguitar', 'legacyfunk', 'legacyjazz'];

test('Freepats-Gitarren (Stufe 2): im Register, mit Umsetzung, Pack aus der FSBS-Quelle, level, decay und strum', () => {
  for (const [variant, source] of [['freepats', 'fsbs-clean'], ['freepatsjazz', 'fsbs-jazz']]) {
    assert.ok(VOICES.chords.sample.variants.includes(variant), variant);
    assert.equal(packIdFor('chords', variant), `chords-${variant}`);
    assert.equal(SCRIPT_PACKS[`chords-${variant}`]?.source, source, variant);
    const t = TUNABLES[`chords/sample/${variant}`];
    for (const name of ['level', 'decay', 'strum']) assert.ok(t?.[name], `${variant}.${name}`);
    assert.equal(t.strum.value, TUNABLES['chords/sample/guitar'].strum.value, `${variant}.strum`);
  }
});
const REALISM = { velExp: [0.5, 3, 1.6], softHz: [800, 20000, 3500], oneShot: [0, 1, 1], humanCents: [0, 10, 2.5], humanDb: [0, 3, 0.8] };

test('Gitarren-Samples: die fünf Feinwerte der Natürlichkeit mit ihren Standardwerten; welche anderen Sample-Stimmen sie haben', () => {
  for (const variant of GUITARS) {
    const table = TUNABLES[`chords/sample/${variant}`];
    for (const [name, [min, max, value]] of Object.entries(REALISM)) {
      assert.deepEqual([table[name]?.min, table[name]?.max, table[name]?.value], [min, max, value], `${variant}.${name}`);
    }
  }
  // Klang v2, Schritt 5: Bass und E-Piano haben dieselben Namen (Anschlagkurve usw.), Schlagzeug-Kits und Percussion die Zufallsabweichung je
  // Schlag (humanCents, humanDb, layerSpread; Kits dazu choke); Pad, Orgel und die Lead-Stimmen außer der Gitarre haben nichts davon
  const withCurve = [], withHuman = [];
  for (const layer of VOICE_LAYERS) {
    for (const variant of VOICES[layer].sample?.variants ?? []) {
      const table = TUNABLES[`${layer}/sample/${variant}`];
      if (table?.velExp) withCurve.push(`${layer}/${variant}`);
      if (table?.humanDb) withHuman.push(`${layer}/${variant}`);
      // Kits im Format 2 bringen Round-Robins und Choke mit; sie haben dafür Raum-Mikrofon, Anschlagkurve und den Schalter der Lage je Schlag
      if (layer === 'drums') assert.ok(Object.hasOwn(SFZ_PACKS, packIdFor(layer, variant)) ? table.roomMic && table.velCurve && table.kitPan : table.layerSpread && table.choke, `${layer}/${variant}: Feinwerte des Kits`);
    }
  }
  const others = ['bass/finger', 'bass/pick', 'bass/upright', 'bass/growly', 'bass/fashion', 'bass/meat', 'bass/legacyfinger', 'bass/legacypick', 'chords/epiano', 'chords/wurli', 'chords/cp80', 'lead/guitar']; // die Lead-Gitarre spielt die Freepats-Samples der Akkord-Schicht
  assert.deepEqual(withCurve.sort(), [...GUITARS.map((v) => `chords/${v}`), ...others].sort());
  assert.deepEqual(withHuman.sort(), [...withCurve, ...VOICES.drums.sample.variants.map((v) => `drums/${v}`), ...VOICES.percussion.sample.variants.map((v) => `percussion/${v}`)].sort());
});

test('Clean Guitar: milderer Entzerrer (Standardwerte); die anderen Gitarren ohne Entzerrer (die [legacy]-Clean-Gitarre behält den ihres Packs)', () => {
  const t = TUNABLES['chords/sample/guitar'];
  assert.deepEqual([t.lowDb.value, t.midDb.value, t.midHz.value, t.highDb.value, t.highHz.value], [5, -6, 2400, -4, 2600]);
  for (const variant of GUITARS.slice(1).filter((v) => v !== 'legacyguitar')) assert.ok(!TUNABLES[`chords/sample/${variant}`].midDb, variant);
});

test('Tastenbelegung der Schläge: jede Taste eine Zone in jedem Kit', () => {
  for (const [layer, variant] of NEW_SAMPLES.filter(([l]) => l === 'drums' || l === 'percussion')) {
    const id = packIdFor(layer, variant);
    const { zones, keys } = JSON.parse(readFileSync(new URL(`../../native/assets/samples/${id}.json`, import.meta.url), 'utf8')); // Format 2: Tasten aus dem Pack
    for (const [name, key] of Object.entries(keys ?? hitKeysFor(layer, variant))) {
      assert.ok(zones.some((z) => z.keyLo <= key && key <= z.keyHi), `${layer}/${variant} ${name}: Taste ${key} in ${id}`);
    }
  }
  assert.equal(hitKeysFor('drums', 'rimshot').snare, 37);
  assert.equal(hitKeysFor('drums', 'standard').snare, 38);
});

