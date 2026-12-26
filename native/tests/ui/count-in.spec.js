// Der Einzähler: ein Schalter für jede Seite; nach „Los“ steht der Song einen Takt lang still (dann klickt die Hülle, native/core/tests/test_count_in.cpp) und beginnt dann.
import { test, expect, answered } from './fixture.js';
import { song, trackPage, load, seek } from './track-helpers.js';

test.use({ locale: 'de-DE' });

// wie lange der Transport beim letzten Start stand, in Sekunden, und wo er danach losging
async function watch(page) {
  await page.evaluate(() => {
    window.stood = { from: 0, seconds: 0, starts: 0, last: null };
    window.__JUCE__.backend.addEventListener('engine', (m) => {
      const s = window.stood, now = performance.now(), was = s.last;
      if (m.playing && m.standing && !(was?.playing && was.standing)) { s.from = now; s.place = m.beats; }
      if (was?.playing && was.standing && !m.standing) { s.seconds = (now - s.from) / 1000; if (m.playing) { s.starts++; s.first = m.beats; } }
      s.last = m;
    });
  });
}
const stood = (page) => page.evaluate(() => window.stood);
const standing = (page, is) => page.waitForFunction((on) => window.stood.last && Boolean(window.stood.last.playing && window.stood.last.standing) === on, is, { polling: 20, timeout: 20_000 });

test('Generator: aus beginnt der Song sofort, an zählt er einen Takt vor; Stopp beim Zählen hält an, und die Wahl gilt auf beiden Seiten und nach dem Neuladen', async ({ page }) => {
  await expect(page.locator('#go')).toHaveText(/\S/);
  const start = page.locator('#count-in'), play = page.locator('#play-count-in');
  await expect(start).toHaveText('Einzähler');
  await expect(start).toHaveAttribute('aria-pressed', 'false');
  await page.locator('#tempo-btn').click();
  await page.locator('#tempo').fill('120');
  await page.keyboard.press('Escape');
  await answered(page);
  await watch(page);
  await page.locator('#go').click();
  await expect.poll(async () => (await stood(page)).starts).toBe(1);
  expect((await stood(page)).seconds).toBeLessThan(0.5);
  await page.locator('#play-go').click();
  await play.click();
  await expect(play).toHaveAttribute('aria-pressed', 'true');

  await page.locator('#play-go').click();
  await standing(page, true);
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  await expect.poll(async () => (await stood(page)).starts, { timeout: 10_000 }).toBe(2);
  const counted = await stood(page);
  expect(counted.seconds).toBeGreaterThan(1.9); // vier Schläge bei 120 und der Vorlauf jedes Starts
  expect(counted.seconds).toBeLessThan(2.7);
  expect(counted.first).toBeLessThan(0.5);
  await page.locator('#play-go').click();

  await page.locator('#play-go').click(); // wieder los und beim Zählen angehalten
  await standing(page, true);
  await page.waitForTimeout(700);
  await page.locator('#play-go').click();
  await standing(page, false);
  await page.waitForTimeout(2500);
  expect((await stood(page)).starts).toBe(2);
  await expect(page.locator('#play-go')).toHaveText('Los');

  await page.locator('#play-go').click(); // eine andere Variante, während gezählt wird: von vorn gezählt, dann der neue Song
  await standing(page, true);
  await page.waitForTimeout(1200);
  await page.locator('#variant-next').click();
  await expect.poll(async () => (await stood(page)).starts, { timeout: 10_000 }).toBe(3);
  expect((await stood(page)).seconds).toBeGreaterThan(3.1);
  await page.waitForTimeout(2500); // ein Takt gespielt: der Song ist gemerkt
  await page.locator('#play-go').click();
  await page.locator('#play-back').click();
  await page.locator('#resume').click(); // auch „Weitermachen“ zählt vor, und eine andere Variante dabei lässt die Stelle, wie sie ist
  await standing(page, true);
  const { place } = await stood(page);
  expect(place).toBeGreaterThanOrEqual(4);
  await page.locator('#variant-next').click();
  await answered(page);
  await expect.poll(async () => (await stood(page)).starts, { timeout: 10_000 }).toBe(4);
  expect((await stood(page)).seconds).toBeGreaterThan(1.9);
  expect((await stood(page)).first - place).toBeLessThan(0.5);
  await page.locator('#play-go').click();

  await page.reload();
  await expect(page.locator('#go')).toHaveText(/\S/);
  await expect(page.locator('#count-in')).toHaveAttribute('aria-pressed', 'true');
  await page.goto(new URL('/app/track.html', page.url()).href);
  await expect(page.locator('#count-in')).toHaveAttribute('aria-pressed', 'true');
});

test('Eigener Song: gezählt wird vor der Abspielstelle in seinem Tempo, halb so schnell doppelt so lang; ein Sprung beim Spielen zählt nicht', async ({ app, page }) => {
  const own = song(app, 'a', 12), beat = 0.6; // 100 bpm
  await trackPage(page);
  await page.locator('#count-in').click();
  await load(page, own);
  await watch(page);
  await seek(page, 5);
  await page.locator('#play').click();
  await standing(page, true);
  await expect(page.locator('#play')).toHaveText('Stopp');
  await expect.poll(async () => (await stood(page)).starts, { timeout: 15_000 }).toBe(1);
  const whole = await stood(page);
  expect(whole.place).toBeCloseTo(5, 1);
  expect(whole.seconds).toBeGreaterThan(3 * beat - 0.1); // drei Abstände und der vom letzten Klick bis zur Abspielstelle
  expect(whole.seconds).toBeLessThan(4.2 * beat + 0.2);
  expect(whole.first - whole.place).toBeLessThan(0.3);
  await page.locator('#lane').press('ArrowRight'); // ein Takt weiter: beim Spielen zählt ein Sprung nicht
  await page.waitForTimeout(500);
  expect((await stood(page)).starts).toBe(1);
  expect((await stood(page)).last.standing).toBe(false);
  await page.locator('#play').click();
  await page.waitForFunction(() => !window.stood.last.playing, null, { polling: 20 });
  await page.locator('#rate').fill('50');
  await page.locator('#play').click();
  await expect.poll(async () => (await stood(page)).starts, { timeout: 20_000 }).toBe(2);
  const slow = await stood(page);
  await page.locator('#play').click();
  await page.waitForFunction(() => !window.stood.last.playing, null, { polling: 20 });
  await page.locator('#rate').fill('100');
  await page.locator('#play').click(); // ein Sprung, während gezählt wird: von vorn gezählt, für die neue Stelle
  await standing(page, true);
  await page.waitForTimeout(1200);
  await page.locator('#lane').press('ArrowRight');
  await expect.poll(async () => (await stood(page)).starts, { timeout: 20_000 }).toBe(3);
  expect((await stood(page)).seconds).toBeGreaterThan(1.2 + 3 * beat - 0.1);
  expect(slow.seconds).toBeGreaterThan(6 * beat - 0.2);
  expect(slow.seconds).toBeLessThan(8.4 * beat + 0.3);
});

for (const width of [1280, 600]) {
  test(`${width} px: der Erklärtext des Schalters steht nicht auf „Los“, auch wenn die Maus vom einen zum anderen fährt`, async ({ page }) => {
    await page.setViewportSize({ width, height: 720 });
    await page.locator('#count-in').hover();
    await expect(page.locator('#hint-tip')).toBeVisible();
    const tip = await page.locator('#hint-tip').boundingBox(), go = await page.locator('#go').boundingBox();
    expect(tip.y >= go.y + go.height || tip.y + tip.height <= go.y || tip.x >= go.x + go.width || tip.x + tip.width <= go.x, 'nothing over the key').toBe(true);
    await page.locator('#go').click({ timeout: 3000 });
    await expect(page.locator('#play-go')).toHaveText('Stopp');
  });
}
