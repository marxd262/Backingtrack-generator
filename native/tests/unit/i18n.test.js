import { test, beforeEach, after } from 'node:test';
import assert from 'node:assert/strict';
import de from '../../app/ui/i18n/de.js';
import en from '../../app/ui/i18n/en.js';
import { t, setLanguage, getLanguage, detectLanguage } from '../../app/ui/i18n/index.js';
const placeholders = (s) => [...new Set(s.match(/\{\w+\}/g) ?? [])].sort();

// Sprache vor jedem Test und am Ende zurücksetzen, damit die Reihenfolge egal ist
beforeEach(() => setLanguage('de'));
after(() => setLanguage('de'));

test('de und en haben exakt dieselben Schlüssel, alle Werte sind nicht leere Strings', () => {
  assert.deepEqual(Object.keys(de).sort(), Object.keys(en).sort());
  for (const dict of [de, en]) {
    for (const [k, v] of Object.entries(dict)) assert.ok(typeof v === 'string' && v.trim() !== '', k);
  }
});

test('Platzhalter stimmen in beiden Sprachen für jeden Schlüssel überein', () => {
  for (const k of Object.keys(de)) assert.deepEqual(placeholders(de[k]), placeholders(en[k]), k);
});

test('t: Sprachwechsel, Standard de', () => {
  assert.equal(getLanguage(), 'de');
  setLanguage('en');
  assert.equal(getLanguage(), 'en');
  assert.equal(t('ui.go'), 'Go');
  setLanguage('de');
  assert.equal(t('ui.go'), 'Los');
});

test('t: Platzhalter werden ersetzt, fehlende bleiben sichtbar, unbekannter Schlüssel liefert den Schlüssel', () => {
  for (const lang of ['de', 'en']) {
    setLanguage(lang);
    assert.ok(t('err.unknownQuality', { chord: 'C#', bar: 3 }).includes('C#'), lang);
    assert.ok(t('err.unknownQuality', { chord: 'C#', bar: 3 }).includes('3'), lang);
    assert.ok(t('err.unknownQuality', { bar: 3 }).includes('{chord}'), lang);
    assert.ok(!t('err.unknownQuality').includes('undefined'), lang);
  }
  assert.equal(t('does.not.exist'), 'does.not.exist');
  assert.equal(t('does.not.exist', { a: 1 }), 'does.not.exist');
});

test('t: Platzhalter in ui.keyScale', () => {
  assert.equal(t('ui.keyScale', { root: 'A', scale: 'x' }), 'A-x');
});

test('detectLanguage', () => {
  for (const l of ['de', 'de-AT', 'DE']) assert.equal(detectLanguage(l), 'de', l);
  for (const l of [undefined, null, '', 'fr', 'en-US', 42, {}]) assert.equal(detectLanguage(l), 'en', String(l));
});

test('setLanguage wirft RangeError bei unbekannter Sprache', () => {
  assert.throws(() => setLanguage('fr'), RangeError);
  assert.throws(() => setLanguage(undefined), RangeError);
  assert.equal(getLanguage(), 'de');
});
