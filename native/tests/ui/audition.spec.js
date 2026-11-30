// Task 35a-1: what the audition page (Task 35a-2) sends, here without a page of its own through the generator page's door (session.js): the action
// setTunable, the message `note` and the message `exportTunables` (native/PROTOKOLL.md sections 3 and 7). The path from the action to the sound: a
// fine value of the bass voice changes the level the engine reports for the bass (`engine.peaks`, behind the fader, before the sum's limiter) on the
// audition's note, while the song stands; the note sounds on the bass only.
import { test, expect, fromSession, settled } from './fixture.js';

const KEY = 'bass/sample/finger';

test('Ein Feinwert der Bass-Stimme ändert den Pegel ihres Tons in der Engine; der Ton klingt nur am Bass', async ({ page }) => {
  const act = (action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
  // the loudest report per layer in the 2 s after the note (it is 1.2 s long; 30 reports a second), once the shell has done what came before
  const heard = async () => {
    await settled(page);
    await page.evaluate(async () => {
      const { on, post } = await import('./session.js');
      if (!window.__heard) {
        window.__heard = true;
        on('engine', (m) => { if (window.__most) for (const [k, v] of Object.entries(m.peaks)) window.__most[k] = Math.max(window.__most[k] ?? 0, v); });
      }
      window.__most = {};
      post('note', { layer: 'bass' });
    });
    await page.waitForTimeout(2000);
    return page.evaluate(() => { const m = window.__most; window.__most = null; return m; });
  };
  await act({ action: 'setVoice', layer: 'bass', id: 'sample', variant: 'finger' });
  // the voice's own randomness off (humanDb, humanCents: drawn per note), so that two notes differ by the level alone; the pack has one zone on the key
  await act({ action: 'setTunable', key: KEY, name: 'humanDb', value: 0 });
  await act({ action: 'setTunable', key: KEY, name: 'humanCents', value: 0 });
  await act({ action: 'setTunable', key: KEY, name: 'level', value: 4 }); // the table's value
  const full = await heard();
  await act({ action: 'setTunable', key: KEY, name: 'level', value: 2 });
  const half = await heard();
  console.log(`note of the bass: level 4 ${full.bass}, level 2 ${half.bass} (${half.bass / full.bass}); the other layers ${JSON.stringify(full)} ${JSON.stringify(half)}`);
  expect(full.bass, 'the note at level 4').toBeGreaterThan(0.01);
  for (const peaks of [full, half]) for (const layer of ['drums', 'chords', 'pad', 'lead', 'percussion']) expect(peaks[layer], `the note on ${layer}`).toBe(0);
  expect(half.bass / full.bass, 'level 2 against level 4').toBeCloseTo(0.5, 2);
  // what the page draws from and what it exports
  const level = (await fromSession(page, 'derived')).tunables.find((t) => t.key === KEY).values.find((v) => v.name === 'level');
  expect(level).toEqual({ name: 'level', min: 0.05, max: 8, step: 0.05, value: 4, now: 2, changed: true });
  const file = await page.evaluate(async () => {
    const { on, post } = await import('./session.js');
    const text = new Promise((resolve) => on('exportTunables', (m) => resolve(m.json)));
    post('exportTunables');
    return text;
  });
  expect(JSON.parse(file)).toEqual({ [KEY]: { level: { min: 0.05, max: 8, step: 0.05, value: 2 }, humanDb: { min: 0, max: 3, step: 0.1, value: 0 },
    humanCents: { min: 0, max: 10, step: 0.5, value: 0 } } });
});
