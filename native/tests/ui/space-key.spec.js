// Die Leertaste startet und stoppt den Song des Generators (space-key.js; auf der Seite der eigenen Songs prüft es track-page.spec.js).
import { test, expect, answered, fromSession } from './fixture.js';

test.use({ locale: 'de-DE' });

const playing = (page, on = true) => expect.poll(async () => (await fromSession(page, 'engine'))?.playing).toBe(on);
const variant = async (page) => (await fromSession(page, 'state')).track.seed;

test.beforeEach(async ({ page }) => { await expect(page.locator('#go')).toHaveText(/\S/); });

test('auf der Startseite startet sie den Song, auf der Spielseite stoppt und startet sie ihn', async ({ page }) => {
  await page.keyboard.press('Space');
  await playing(page);
  await expect(page.locator('#play-title')).toBeFocused();
  await page.keyboard.press('Space');
  await playing(page, false);
  await page.keyboard.press('Space');
  await playing(page);
});

test('nach einem Mausklick stoppt sie, statt die Taste noch einmal auszulösen; mit der Tastatur gewählt löst sie die Taste aus', async ({ page }) => {
  await page.locator('#go').click();
  await playing(page);
  await page.locator('#variant-next').click();
  await answered(page);
  const rolled = await variant(page);
  await page.keyboard.press('Space');
  await playing(page, false);
  await answered(page);
  expect(await variant(page)).toBe(rolled);
  await page.locator('#mode-switch').click();
  await page.locator('#complexity').focus();
  await page.keyboard.press('Space');
  await playing(page);
  await page.locator('#variant-prev').focus();
  await page.keyboard.press('Tab');
  await page.keyboard.press('Shift+Tab');
  await expect(page.locator('#variant-prev')).toBeFocused();
  await page.keyboard.press('Space');
  await answered(page);
  expect(await variant(page)).not.toBe(rolled);
  expect((await fromSession(page, 'engine')).playing).toBe(true);
});

test('nach einem Mausklick zählt nur Tab als Tastatur: Esc und andere Tasten ändern nichts daran, ein angeklickter Umschalter startet, ein Liedteil auch', async ({ page }) => {
  const seen = () => page.evaluate(() => window.__up);
  await page.evaluate(() => addEventListener('keyup', (e) => { if (e.code === 'Space') window.__up = e.defaultPrevented; }));
  await page.locator('#go').click();
  await playing(page);
  await page.locator('#play-export').click();
  await page.keyboard.press('Escape'); // der Fokus liegt wieder auf „Exportieren“
  await expect(page.locator('#play-export')).toBeFocused();
  await page.keyboard.press('Space');
  await playing(page, false);
  await expect(page.locator('#export-dialog')).toBeHidden();
  expect(await seen(), 'das Loslassen öffnete sonst eine angeklickte Liste').toBe(true);
  await page.locator('#variant-next').click();
  await answered(page);
  const rolled = await variant(page);
  await page.keyboard.press('Alt');
  await page.keyboard.press('Space');
  await playing(page);
  expect(await variant(page)).toBe(rolled);
  await page.locator('#mode-switch').click();
  await page.locator('label:has(input[name="richness"][value="50"])').click();
  await expect.poll(() => page.evaluate(() => document.activeElement.type)).toBe('radio');
  await page.keyboard.press('Space');
  await playing(page, false);
  await page.locator('#form-strip [role="option"]').nth(1).click();
  await page.keyboard.press('Space');
  await playing(page);
});

test('gehalten schaltet sie einmal; in einem Textfeld schreibt sie, und solange ein Dialog offen ist, gehört sie ihm', async ({ page }) => {
  await page.keyboard.press('Space');
  await playing(page);
  await page.keyboard.down('Space');
  await page.keyboard.down('Space'); // die Wiederholung einer gehaltenen Taste
  await page.keyboard.up('Space');
  await playing(page, false);
  await answered(page);
  expect((await fromSession(page, 'engine')).playing).toBe(false);
  await page.locator('#play-go').click();
  await playing(page);
  await page.locator('#play-go').click();
  await playing(page, false);
  await page.locator('#play-back').click();
  await page.locator('#variant').click();
  await page.keyboard.press('Space');
  await page.locator('#go').click();
  await playing(page);
  await page.locator('#play-export').click();
  await expect(page.locator('#export-dialog')).toBeVisible();
  await page.locator('#export-dialog').click({ position: { x: 3, y: 3 } }); // auf den Rand: der Fokus liegt auf dem Dialog selbst oder auf der Seite
  await page.keyboard.press('Space');
  await answered(page);
  expect((await fromSession(page, 'engine')).playing).toBe(true);
});
