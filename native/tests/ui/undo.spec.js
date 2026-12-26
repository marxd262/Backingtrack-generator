// „Rückgängig“ für den ganzen Song: die Tasten über den Spuren, die Taste der Startseite, Strg+Z und Strg+Y. Was ein Schritt ist und dass alles
// wiederkommt, prüft der Kern (native/core/tests/test_undo.cpp).
import { test, expect, answered, fromSession } from './fixture.js';
import { openSetup, chooseStyle, currentStyle } from './style-helpers.js';

test.use({ locale: 'de-DE' });

const undo = (page) => page.locator('#undo');
const redo = (page) => page.locator('#redo');
const variant = async (page) => { await answered(page); return (await fromSession(page, 'state')).track.seed; };

test('Tasten: ein gewählter Stil kommt zurück und wieder; ohne Schritt sind sie gesperrt; die Wiedergabe läuft weiter', async ({ page }) => {
  await openSetup(page);
  await page.locator('#play-go').click();
  await expect(undo(page)).toBeDisabled();
  await expect(redo(page)).toBeDisabled();
  const before = await currentStyle(page);
  await chooseStyle(page, 'reggae');
  await expect(undo(page)).toBeEnabled();
  await undo(page).click();
  await expect(undo(page)).toBeDisabled();
  await expect(redo(page)).toBeFocused();
  expect(await currentStyle(page)).toBe(before);
  await redo(page).click();
  await expect(redo(page)).toBeDisabled();
  expect(await currentStyle(page)).toBe('reggae');
  expect((await fromSession(page, 'engine')).playing).toBe(true);
});

test('Strg+Z, Strg+Y und Strg+Umschalt+Z; in einem Textfeld und in einem offenen Fenster gehören sie nicht dem Song', async ({ page }) => {
  const first = await variant(page);
  await page.locator('#new-variant').click();
  const second = await variant(page);
  expect(second).not.toBe(first);
  await page.keyboard.press('Control+z');
  expect(await variant(page)).toBe(first);
  await page.keyboard.press('Control+y');
  expect(await variant(page)).toBe(second);
  await page.keyboard.press('Control+z');
  await page.keyboard.press('Control+Shift+Z');
  expect(await variant(page)).toBe(second);
  await page.locator('#variant').focus();
  await page.keyboard.press('Control+z');
  expect(await variant(page)).toBe(second);
  await page.locator('#key-btn').click();
  await expect(page.locator('#key-pop')).toBeVisible();
  await page.locator('#key-label').click(); // eine leere Stelle: der Fokus verlässt das Fenster, offen bleibt es
  await page.keyboard.press('Control+z');
  expect(await variant(page)).toBe(second);
  await page.keyboard.press('Escape');
  await expect(page.locator('#key-pop')).toBeHidden();
  await page.keyboard.press('Control+z');
  expect(await variant(page)).toBe(first);
});

test('ein gemerkter Würfel ist beim Laden kein Schritt, und zurückgenommen bleibt er es', async ({ page }) => {
  await openSetup(page);
  const richness = async () => { await answered(page); return (await fromSession(page, 'state')).richness; };
  await page.locator('#richness input[value="100"]').check({ force: true });
  expect(await richness()).toBe(1);
  await undo(page).click();
  expect(await richness()).toBe(0.5);
  await page.reload();
  await expect(page.locator('#go')).toHaveText(/\S/);
  expect(await richness()).toBe(0.5);
  await page.evaluate(() => localStorage.setItem('backingtrack.richness', '0')); // als hätte ein früherer Start ihn gemerkt
  await page.reload();
  await expect(page.locator('#go')).toHaveText(/\S/);
  expect(await richness()).toBe(0);
  await expect(page.locator('#start-undo')).toBeHidden();
});

test('Startseite: die Taste steht nur da, wenn es etwas zurückzunehmen gibt', async ({ page }) => {
  await expect(page.locator('#start-undo')).toBeHidden();
  const first = await variant(page);
  await page.locator('#surprise').click();
  await expect(page.locator('#start-undo')).toHaveText('rückgängig');
  await page.locator('#start-undo').click();
  await expect(page.locator('#start-undo')).toBeHidden();
  await expect(page.locator('#new-variant')).toBeFocused();
  expect(await variant(page)).toBe(first);
});

test('ein gezogener Regler ist ein Schritt, nach einer Pause der nächste', async ({ page }) => {
  await openSetup(page);
  const tempo = () => fromSession(page, 'state').then((s) => s.track.bpm);
  const drag = (values) => page.evaluate((list) => { for (const v of list) { const el = document.getElementById('tuning-tempo'); el.value = String(v); el.dispatchEvent(new Event('input', { bubbles: true })); } }, values);
  const before = await tempo();
  await drag([120, 125, 130]);
  await answered(page);
  await page.waitForTimeout(1200); // die Hand ruht (PluginProcessor::act)
  await drag([140, 150]);
  await expect.poll(tempo).toBe(150);
  await undo(page).click();
  await expect.poll(tempo).toBe(130);
  await undo(page).click();
  await expect.poll(tempo).toBe(before);
  await expect(undo(page)).toBeDisabled();
});
