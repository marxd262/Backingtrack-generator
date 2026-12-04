// Wellenform und Cursor der Spielseite (wave.js): die Hülle rendert den Song im Hintergrund ab dem Cursor und schickt den Stand; Klick, Ziehen und
// Pfeiltasten setzen den Cursor; im Stand startet Los dort, beim Spielen springt ein Klick hin.
import { test, expect, answered, fromSession } from './fixture.js';
import { beatAt } from '../../app/ui/wave.js';

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.locator('#tune-btn').click();
  await expect(page.locator('#wave')).toBeVisible();
});

const engine = (page) => fromSession(page, 'engine');
const totalBeats = async (page) => (await fromSession(page, 'lanes')).beats;
// ein Klick mitten auf den Schlag `beat` (x über die Breite ist der ganze Song), in der Mitte der Höhe
async function clickAt(page, id, beat, total) {
  const box = await page.locator(id).boundingBox();
  await page.locator(id).click({ position: { x: (box.width * (beat + 0.5)) / total, y: box.height / 2 } });
}

test('die Hülle rendert den ganzen Song: je 10 ms ein Wert, am Ende keiner offen und nicht alles still', async ({ page }) => {
  await expect.poll(async () => (await fromSession(page, 'wave'))?.done, { timeout: 60_000 }).toBe(true);
  const wave = await page.evaluate(async () => { const { session } = await import('./session.js'); return { seconds: session.wave.seconds, n: session.wave.peaks.length, open: session.wave.peaks.filter((p) => p === 255).length, loud: session.wave.peaks.filter((p) => p > 10).length }; });
  expect(wave.n).toBe(Math.round(wave.seconds * 100));
  expect(wave.open).toBe(0);
  expect(wave.loud).toBeGreaterThan(wave.n / 2);
});

test('Klick in die Wellenform setzt den Cursor auf den Schlag darunter; Los startet dort, Stopp lässt ihn stehen', async ({ page }) => {
  await answered(page);
  const total = await totalBeats(page);
  const want = beatAt(0.5, total);
  await clickAt(page, '#wave', want, total);
  await expect.poll(async () => (await engine(page)).cursor).toBeCloseTo(want, 0);
  await page.locator('#play-go').click();
  await expect.poll(async () => (await engine(page)).playing).toBe(true);
  const beats = (await engine(page)).beats;
  expect(beats).toBeGreaterThanOrEqual(want - 0.01);
  expect(beats).toBeLessThan(want + 8);
  await page.locator('#play-go').click();
  await expect.poll(async () => (await engine(page)).playing).toBe(false);
  expect((await engine(page)).cursor).toBeCloseTo(want, 0);
});

test('beim Spielen springt ein Klick in den Verlauf an die Stelle', async ({ page }) => {
  await answered(page);
  const total = await totalBeats(page);
  await page.locator('#play-go').click();
  await expect.poll(async () => { const e = await engine(page); return e.playing && !e.standing; }).toBe(true);
  const want = beatAt(0.75, total);
  await clickAt(page, '#lanes', want, total);
  await expect.poll(async () => (await engine(page)).beats, { timeout: 5_000 }).toBeGreaterThanOrEqual(want);
  expect((await engine(page)).beats).toBeLessThan(want + 8);
  await page.locator('#play-go').click();
});

test('Pfeiltasten auf der Wellenform: ein Takt weiter und zurück, Pos1 und Ende; der Schieber nennt den Takt', async ({ page }) => {
  await answered(page);
  const total = await totalBeats(page);
  const bars = (await fromSession(page, 'lanes')).events.filter((e) => e.type === 'chord' && !e.beat).length;
  const perBar = total / bars;
  const wave = page.locator('#wave');
  await wave.focus();
  await page.keyboard.press('ArrowRight');
  await expect.poll(async () => (await engine(page)).cursor).toBe(perBar);
  await expect(wave).toHaveAttribute('aria-valuenow', '2');
  await expect(wave).toHaveAttribute('aria-valuetext', `Takt 2 von ${bars}`);
  await page.keyboard.press('End');
  await expect.poll(async () => (await engine(page)).cursor).toBe((bars - 1) * perBar);
  await page.keyboard.press('ArrowLeft');
  await expect.poll(async () => (await engine(page)).cursor).toBe((bars - 2) * perBar);
  await page.keyboard.press('Home');
  await expect.poll(async () => (await engine(page)).cursor).toBe(0);
});

test('ein neuer Song rendert vom Cursor aus: das erste Stück liegt am Cursor, nicht am Anfang', async ({ page }) => {
  await expect.poll(async () => (await fromSession(page, 'wave'))?.done, { timeout: 60_000 }).toBe(true);
  const total = await totalBeats(page);
  const cursor = beatAt(0.6, total);
  await clickAt(page, '#wave', cursor, total);
  await expect.poll(async () => (await engine(page)).cursor).toBeCloseTo(cursor, 0);
  // das erste Stück des neuen Songs, sobald es kommt
  await page.evaluate(async () => {
    const { session, listen } = await import('./session.js');
    const before = session.wave.number;
    window.__firstWave = null;
    listen((what) => {
      if (what !== 'wave' || session.wave.number === before || window.__firstWave) return;
      const first = session.wave.peaks.findIndex((p) => p !== 255);
      if (first >= 0) window.__firstWave = { first, open: session.wave.peaks.filter((p) => p === 255).length };
    });
  });
  await page.locator('#tuning-tempo').fill('110');
  await expect.poll(() => page.evaluate(() => window.__firstWave), { timeout: 30_000 }).not.toBeNull();
  const first = await page.evaluate(() => window.__firstWave);
  const at = Math.floor(((cursor * 60) / 110) * 100); // der Wert am Cursor beim neuen Tempo
  expect(first.first).toBeGreaterThanOrEqual(at - 2);
  expect(first.open).toBeGreaterThan(0); // der Anfang fehlt noch
});
