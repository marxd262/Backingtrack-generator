// Der Schlag unter dem Zeiger in Wellenform und Verlauf: x über die Breite ist der ganze Song.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { beatAt } from '../../app/ui/wave.js';

test('beatAt: ganze Schläge ab 0, der Rand bleibt im Song', () => {
  assert.equal(beatAt(0, 128), 0);
  assert.equal(beatAt(0.5, 128), 64);
  assert.equal(beatAt(0.999, 128), 127);
  assert.equal(beatAt(1, 128), 127); // ganz rechts: der letzte Schlag, nicht hinter dem Ende
  assert.equal(beatAt(-0.2, 128), 0);
  assert.equal(beatAt(1.3, 128), 127);
});
