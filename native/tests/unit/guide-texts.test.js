import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import de from '../../app/ui/i18n/de.js';

// Der Anhang des Entwurfs (ein Browser-Skript, legt `Engine` an `self` ab): seine Tabelle TEXTS ist die Vorlage der deutschen Sätze der geführten Akkordauswahl
const g = {};
new Function('self', readFileSync(new URL('../../../docs/superpowers/specs/2026-12-09-akkordauswahl-regeln.js', import.meta.url), 'utf8'))(g);
const { TEXTS } = g.Engine;

test('jeder Satz des Anhangs steht Zeichen für Zeichen in de.js: als guide.<Schlüssel>, mode.* unter seinem Schlüssel; chord.* nur für die Skizze', () => {
  const keys = Object.keys(TEXTS);
  assert.ok(keys.length > 100, 'der Anhang ist geladen');
  for (const key of keys) {
    if (key.startsWith('chord.')) continue; // die App hat ihre eigenen Namen der Akkordarten
    const own = key.startsWith('mode.') ? key : `guide.${key}`;
    assert.equal(de[own], TEXTS[key], own);
  }
});

test('de.js hat keinen guide.*-Satz, den der Anhang nicht kennt (außer den Texten der Bedienelemente)', () => {
  const controls = new Set(['title.add', 'title.change', 'title.changeOnly', 'here', 'remove', 'lastChord', 'groupOf', 'order', 'orderNone', 'outside', 'kinds', 'kindsOf', 'kindOutside', 'kindColour', 'line', 'hear', 'hearAll', 'stop', 'take',
    'pickFirst', 'band', 'chordsOnly', 'bandHint', 'bandName']);
  for (const key of Object.keys(de).filter((k) => k.startsWith('guide.'))) {
    const short = key.slice('guide.'.length);
    assert.ok(short in TEXTS || controls.has(short), key);
  }
});
