// "Weiterwürfeln" (docs/superpowers/plans/2026-12-26-weiterwuerfeln.md; native/PROTOKOLL.md Abschnitt 7): das Fenster im Modul „Tonart“, der Übergang in den
// nächsten Song, die Ansage davor und der Weg zurück. Die letzten Takte eines Songs bei 200 BPM laufen wirklich, stumm.
import { test, expect, answered, fromSession, settled } from './fixture.js';
import de from '../../app/ui/i18n/de.js';

test.use({ locale: 'de-DE' });

const send = (page, action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
const post = (page, type, fields = {}) => page.evaluate(async ([t, f]) => (await import('./session.js')).post(t, f), [type, fields]);
const state = (page) => fromSession(page, 'state');
const engine = (page) => fromSession(page, 'engine');
const songOf = (s) => ({ style: s.style, key: s.track.key, scale: s.scale, bpm: s.track.bpm, seed: s.track.seed });
const said = (s) => de['ui.rollNext'].replace('{style}', de[`style.${s.style}`]).replace('{key}', `${s.key.root}-${de[`scale.${s.scale}`]}`).replace('{bpm}', s.bpm);
const BEATS = 96; // 24 Takte 4/4, die kleinste Zielgröße

test.beforeEach(async ({ page }) => {
  await expect(page.locator('#go')).toHaveText(/\S/);
  for (const a of [{ action: 'start', variant: 5 }, { action: 'setFormTemplate', template: 'off' }, { action: 'setFormTarget', bars: 24 }, { action: 'setTempo', bpm: 200, from: 'start' }]) await send(page, a);
  await answered(page);
  expect((await state(page)).loopBars).toBe(24);
  await page.locator('#go').click();
  await expect(page.locator('#play-go')).toHaveText(de['ui.stop']);
  // jede Meldung der Engine und jede Ansage, ab jetzt
  await page.evaluate(async () => {
    const { on } = await import('./session.js');
    window.__got = [];
    for (const name of ['engine', 'next', 'state']) on(name, (m) => window.__got.push({ name, m, go: document.getElementById('play-go').textContent }));
  });
});
const got = (page, name) => page.evaluate((n) => window.__got.filter((e) => e.name === n), name);
const nearEnd = async (page, beat = BEATS - 6) => { await post(page, 'cursor', { beats: beat }); await expect.poll(async () => (await engine(page)).beats).toBeGreaterThanOrEqual(beat); };
const nextSong = (page, seed) => expect.poll(async () => (await state(page)).track.seed, { timeout: 10_000 }).not.toBe(seed);

test('das Fenster: an und aus, die fünf Teile, der Topf mit „alle“ und „keine“', async ({ page }) => {
  const button = page.locator('#roll-btn'), pop = page.locator('#roll-pop');
  await expect(button).toHaveAccessibleName('Weiterwürfeln: aus');
  await button.click();
  await expect(pop).toBeVisible();
  await expect(page.locator('#roll-switch')).toBeFocused();
  for (const chip of await pop.locator('[role="group"] .chip').all()) await expect(chip).toHaveAttribute('aria-pressed', 'true');
  await page.locator('#roll-switch').click();
  await expect(button).toHaveAccessibleName('Weiterwürfeln: an');
  await pop.getByRole('button', { name: 'Tempo', exact: true }).click();
  await answered(page);
  await pop.getByRole('button', { name: 'Country', exact: true }).click();
  await answered(page);
  expect((await state(page)).rollOn).toEqual({ on: true, keep: ['tempo'], without: ['country'] });
  await expect(pop.getByRole('button', { name: 'Tempo', exact: true })).toHaveAttribute('aria-pressed', 'false');
  await page.locator('#roll-none').click();
  await answered(page);
  await expect(page.locator('#roll-styles [aria-pressed="true"]')).toHaveCount(0);
  await page.locator('#roll-all').click();
  await answered(page);
  expect((await state(page)).rollOn.without).toEqual([]);
  await page.evaluate(() => { for (const chip of [...document.querySelectorAll('#roll-styles .chip')].slice(0, 3)) chip.click(); }); // schneller, als die Sitzung antwortet
  await answered(page);
  expect((await state(page)).rollOn.without).toHaveLength(3);
  await expect(page.locator('#roll-back')).toBeDisabled();
});

test('der Song endet nach einem Durchlauf, der angesagte beginnt von vorn, die Taste bleibt „Stopp“; „Voriger Song“ geht zurück und wieder vor', async ({ page }) => {
  await send(page, { action: 'setRollOn', on: true });
  const first = songOf(await state(page));
  await nearEnd(page, BEATS - 14);
  await expect(page.locator('#roll-next')).toHaveText(/^Gleich: /);
  const text = await page.locator('#roll-next').textContent();
  await nextSong(page, first.seed);
  const second = songOf(await state(page));
  expect(text).toBe(said(second));
  expect(second.style).not.toBe(first.style);
  await expect(page.locator('#play-style')).toHaveText(de[`style.${second.style}`]);
  await expect.poll(async () => { const e = await engine(page); return e.playing && !e.standing && e.beats > 1 && e.beats < 8 && e.bpm === second.bpm; }).toBe(true);
  await expect(page.locator('#roll-next')).toHaveText('');
  expect((await engine(page)).cursor, 'der nächste Song beginnt auch nach einem Stopp vorn').toBe(0);
  const reports = await got(page, 'engine');
  expect(reports.every((e) => e.m.playing && e.go === de['ui.stop'])).toBe(true);
  expect(Math.max(...reports.map((e) => e.m.beats))).toBeLessThanOrEqual(BEATS + 1e-6); // nicht in die Wiederholung hinein
  await page.locator('#roll-back').click();
  await answered(page);
  expect(songOf(await state(page))).toEqual(first);
  await expect.poll(async () => { const e = await engine(page); return e.playing && e.bpm; }).toBe(200);
  await page.locator('#roll-back').click();
  await answered(page);
  expect(songOf(await state(page))).toEqual(second);
});

test('der Einzähler zählt nur den ersten Song vor, die folgenden schließen ohne ihn an', async ({ page }) => {
  await send(page, { action: 'setRollOn', on: true });
  await page.locator('#play-go').click();
  await page.locator('#play-count-in').click();
  await page.evaluate(() => {
    window.__stood = [];
    let since = null;
    window.__JUCE__.backend.addEventListener('engine', (m) => {
      if (m.playing && m.standing) since ??= performance.now();
      else if (since !== null) { window.__stood.push((performance.now() - since) / 1000); since = null; }
    });
  });
  await page.locator('#play-go').click();
  await expect.poll(() => page.evaluate(() => window.__stood.length)).toBe(1);
  const { seed } = songOf(await state(page));
  await nearEnd(page);
  await nextSong(page, seed);
  await expect.poll(async () => { const e = await engine(page); return e.playing && !e.standing && e.beats > 1 && e.beats < 8; }).toBe(true);
  const [first, ...later] = await page.evaluate(() => window.__stood);
  expect(first, 'vier Schläge bei 200').toBeGreaterThan(1.1);
  expect(Math.max(0, ...later)).toBeLessThan(0.9);
});

test('ohne „Weiterwürfeln“ wiederholt sich der Song, auch wenn es kurz vor dem Ende ausgeht', async ({ page }) => {
  await send(page, { action: 'setRollOn', on: true });
  const { seed } = songOf(await state(page));
  await nearEnd(page, BEATS - 8);
  await expect(page.locator('#roll-next')).toHaveText(/^Gleich: /);
  await send(page, { action: 'setRollOn', on: false });
  await expect(page.locator('#roll-next')).toHaveText('');
  await expect.poll(async () => (await engine(page)).beats).toBeGreaterThan(BEATS + 2);
  expect((await state(page)).track.seed).toBe(seed);
});

test('ein Stopp kurz vor dem Ende bleibt ein Stopp, und eine Vorschau löst nichts aus', async ({ page }) => {
  await send(page, { action: 'setRollOn', on: true });
  const { seed } = songOf(await state(page));
  await nearEnd(page, BEATS - 3);
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText(de['ui.go']);
  await post(page, 'preview', { json: JSON.stringify({ kind: 'chord', at: 0 }), seq: 7 });
  await expect.poll(async () => (await engine(page)).preview).toBe(7);
  await expect.poll(async () => (await engine(page)).playing).toBe(false);
  await settled(page);
  expect((await state(page)).track.seed).toBe(seed);
  await expect(page.locator('#play-go')).toHaveText(de['ui.go']);
});

test('eine Änderung in den letzten Takten gilt: die Ansage folgt ihr, und so kommt der Song', async ({ page }) => {
  await send(page, { action: 'setRollOn', on: true });
  const first = songOf(await state(page));
  await nearEnd(page, BEATS - 14);
  await expect(page.locator('#roll-next')).toHaveText(/^Gleich: /);
  await send(page, { action: 'setRollOn', keep: ['style', 'key', 'tempo'] });
  await expect(page.locator('#roll-next')).toHaveText(said(first));
  await nextSong(page, first.seed);
  expect(songOf(await state(page))).toEqual({ ...first, seed: expect.any(Number) });
});

test('zurückgespult gilt das Ende wieder', async ({ page }) => {
  await send(page, { action: 'setRollOn', on: true });
  const { seed } = songOf(await state(page));
  await nearEnd(page, BEATS - 5);
  await post(page, 'cursor', { beats: 4 });
  await expect.poll(async () => (await engine(page)).beats).toBeLessThan(12);
  await expect(page.locator('#roll-next')).toHaveText('');
  expect((await state(page)).track.seed).toBe(seed);
  await nearEnd(page, BEATS - 2);
  await nextSong(page, seed);
});

test('auf der Seite der eigenen Songs würfelt nichts weiter', async ({ page }) => {
  await send(page, { action: 'setRollOn', on: true });
  const { seed } = songOf(await state(page));
  await nearEnd(page, BEATS - 5);
  const goTo = (file) => page.goto(new URL(`/app/${file}`, page.url()).href);
  await goTo('track.html');
  await page.waitForTimeout(3000); // länger als der Rest des Songs
  await goTo('index.html');
  await expect(page.locator('#go')).toHaveText(/\S/);
  expect((await state(page)).track.seed).toBe(seed);
  expect((await engine(page)).playing).toBe(false);
});

test('in der Hörprobe wiederholt sich der Song', async ({ page }) => { // dort stellt man seinen Klang ein
  await send(page, { action: 'setRollOn', on: true });
  const { seed } = songOf(await state(page));
  await page.goto(new URL('/app/audition.html', page.url()).href);
  await page.locator('#go').click();
  await expect.poll(async () => (await engine(page)).playing).toBe(true);
  await nearEnd(page, BEATS - 5);
  await expect.poll(async () => (await engine(page)).beats).toBeGreaterThan(BEATS + 2);
  expect((await state(page)).track.seed).toBe(seed);
});

test('„Voriger Song“ bringt auch den Würfel zurück: nach dem Neuladen der Seite sind die Akkorde noch dieselben', async ({ page }) => {
  await send(page, { action: 'rollOn', variant: 42, style: 0.2, tempo: 0.3, scale: 0.7, root: 0.5 });
  await page.locator('#mode-switch').click(); // das Rack, der Song läuft
  await page.locator('#richness input[value="100"]').check({ force: true });
  await answered(page);
  expect((await state(page)).richness).toBe(1);
  await page.locator('#roll-back').click();
  await answered(page);
  const { richness, track } = await state(page);
  expect(richness).toBe(0.5);
  await page.reload();
  await expect(page.locator('#go')).toHaveText(/\S/);
  await answered(page);
  const now = await state(page);
  expect([now.richness, now.track.progression]).toEqual([0.5, track.progression]);
});
