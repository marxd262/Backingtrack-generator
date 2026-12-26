// Der Reiter „Empfohlen“ im Manager (Entwurf docs/superpowers/specs/2026-12-19-nam-empfehlungen-design.md): die Liste der App (29 Töne von TONE3000)
// als Karten mit Filter nach Klang; „Holen“ lädt einen Ton über load_tone (der nachgebaute Server von TONE3000) in die Gruppe seines Klangs, mit den Tags
// der Liste; ein Ton in der Sammlung zeigt „✓ In der Sammlung“; ein Abbruch lässt die Karte wieder holen, ein Fehler steht oben.
import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { test, expect, chooseLanguage, fromSession } from './fixture.js';

test.use({ locale: 'de-DE' });

const examples = join(import.meta.dirname, '../../build/_deps/nam-src/example_models');
const ex = (n) => readFileSync(join(examples, n), 'utf8');
const manager = (page) => page.locator('#nam-manager');
const card = (page, tone) => manager(page).locator(`.nam-rec-card[data-tone="${tone}"]`);
async function openRecommended(page) {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.locator('#nam-manager-btn').click();
  await page.locator('#nam-tab-rec').click();
  await expect(page.locator('#nam-panel-rec')).toBeVisible();
}

test('eine Karte, deren Bild nicht lädt, zeigt das Amp-Zeichen', async ({ page }) => {
  // ein Bild, das sich nicht lesen lässt (ein abgebrochener Abruf zählte als Fehler der Tests); gilt vor der Umleitung der Tests auf ein leeres Bild
  await page.route('https://assets.tone3000.com/**', (r) => r.fulfill({ status: 200, contentType: 'image/jpeg', body: 'kein Bild' }));
  await openRecommended(page);
  await expect(card(page, '69174').locator('.nam-pic svg')).toHaveCount(1);
});

test('Reiter und Karten: Filter nach Klang mit Anzahl, Pedal, Tags, Link zu TONE3000', async ({ page }) => {
  await openRecommended(page);
  await expect(manager(page).locator('[role=tab]')).toHaveText(['Bibliothek', 'Empfohlen', 'Hinzufügen', 'Einstellungen']);
  await expect(manager(page).locator('.nam-rec-filter')).toHaveText(['Alle 29', 'Clean 4', 'Warm 3', 'Chime 2', 'Crunch 3', 'Drive 4', 'High Gain 4', 'Fuzz 2', 'Bass Warm 3', 'Bass Growl 2', 'Bass Drive 3']);
  await expect(card(page, '106343')).toContainText('mit Pedal: Maxon OD808');
  await expect(card(page, '110434').locator('.nam-tag')).toHaveText(['Warm', 'Crunch']);
  await expect(card(page, '69174')).toContainText('von AmalgamAudio · Lizenz: T3K');
  await expect(card(page, '69174').locator('.nam-rec-listen')).toHaveAttribute('href', 'https://www.tone3000.com/tones/fender-deluxe-reverb-reissue-iconic-clean-a2-69174');
  await manager(page).locator('.nam-rec-filter[data-tag="fuzz"]').click();
  await expect(manager(page).locator('.nam-rec-card')).toHaveCount(2);
  await manager(page).locator('.nam-rec-filter[data-tag="*"]').click();
  await manager(page).locator('.nam-rec-search').fill('klon');
  await expect(manager(page).locator('.nam-rec-card')).toHaveCount(1);
});

test('Holen: in die Gruppe des Klangs mit den Tags der Liste, dann „✓ In der Sammlung“; der nächste ohne Partnerschaftsseite', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock(ex('A2.nam'), 'ok', { 69174: ex('wavenet.nam'), 104093: ex('lstm.nam') }, 0);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await openRecommended(page);
    await card(page, '69174').locator('.nam-rec-get').click();
    await page.locator('#t3k-splash .t3k-go').click();
    await expect(card(page, '69174').locator('.nam-rec-have')).toHaveText('✓ In der Sammlung', { timeout: 20_000 });
    expect(existsSync(join(app.folder, 'nam', 'Clean', 'Testamp 69174.nam'))).toBe(true);
    expect((await fromSession(page, 'derived')).nam.find((e) => e.name === 'Testamp 69174').tags).toEqual(['clean']);
    await card(page, '104093').locator('.nam-rec-get').click();
    await expect(page.locator('#t3k-splash')).toBeHidden();
    await expect(card(page, '104093').locator('.nam-rec-have')).toBeVisible({ timeout: 20_000 });
    expect(mock.log.filter((l) => l.startsWith('GET /files/'))).toHaveLength(2);
  } finally {
    await mock.close();
  }
});

test('Abbruch: die Karte holt wieder, keine Meldung; ein Ton ohne Modell: Meldung; englisch ohne rohe Schlüssel', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const cancel = await startMock(ex('A2.nam'), 'cancel', {}, 0);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: cancel.base });
    await openRecommended(page);
    await card(page, '82521').locator('.nam-rec-get').click();
    await page.locator('#t3k-splash .t3k-go').click();
    await expect(card(page, '82521').locator('.nam-rec-get')).toHaveText('Holen', { timeout: 20_000 });
    await expect(manager(page).locator('.nam-note')).toHaveText('');
  } finally {
    await cancel.close();
  }
  const none = await startMock(ex('A2.nam'), 'noModel', {}, 0);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: none.base });
    await openRecommended(page);
    await card(page, '82521').locator('.nam-rec-get').click();
    await page.locator('#t3k-splash .t3k-go').click();
    await expect(manager(page).locator('.nam-note')).toHaveText('Dieser Tone hat kein NAM-Modell, das die App laden kann.', { timeout: 20_000 });
    await expect(card(page, '82521').locator('.nam-rec-get')).toHaveText('Holen');
    await page.keyboard.press('Escape');
    await chooseLanguage(page, 'en');
    await page.locator('#nam-manager-btn').click();
    await page.locator('#nam-tab-rec').click();
    expect(await manager(page).innerText()).not.toMatch(/\bnam\.[a-z]/);
    await expect(page.locator('#nam-tab-rec')).toHaveText('Recommended');
  } finally {
    await none.close();
  }
});

// Schlussprüfung (2026-12-19): die Auswahl nach einem Holen legt in ihre eigene Gruppe; eine abgelehnte Anfrage und eine geschlossene
// Partnerschaftsseite geben die Karte frei; die Suche aus dem Amp-Fenster, während das Fenster des Managers offen ist, meldet sich zurück;
// „Bei TONE3000 suchen“, während ein Ton unterwegs ist, bricht ihn nicht ab
test('Nach einem Holen legt die Auswahl wieder in ihre Gruppe (ohne Gruppe), nicht in die des geholten Tones', async ({ app }) => {
  test.setTimeout(90_000); // drei Fenster nacheinander, unter der Last des ganzen Laufs über 20 s
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock(ex('A2.nam'), 'ok', { 69174: ex('wavenet.nam') }, 1);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await openRecommended(page);
    await card(page, '69174').locator('.nam-rec-get').click();
    await page.locator('#t3k-splash .t3k-go').click();
    // nach dem Ton kommt die Auswahl; der Server wählt dort einmal (Ton 42)
    await expect.poll(() => existsSync(join(app.folder, 'nam', 'Testamp Crunch.nam')) || existsSync(join(app.folder, 'nam', 'Clean', 'Testamp Crunch.nam')), { timeout: 60_000 }).toBe(true);
    expect(existsSync(join(app.folder, 'nam', 'Testamp Crunch.nam'))).toBe(true);
  } finally {
    await mock.close();
  }
});

test('Eine geschlossene Partnerschaftsseite und eine abgelehnte Anfrage geben die Karte frei; das Amp-Fenster meldet sich zurück', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock(ex('A2.nam'), 'ok', {}, 0);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await openRecommended(page);
    // die Partnerschaftsseite beim ersten Mal geschlossen, ohne „weiter“
    await card(page, '69174').locator('.nam-rec-get').click();
    await page.locator('#t3k-splash .t3k-close').click();
    await expect(card(page, '69174').locator('.nam-rec-get')).toHaveText('Holen');
    // die Auswahl eines Amp-Fensters ist offen (sie antwortet nicht): ein Holen wird abgelehnt, die Karte bleibt frei
    await page.keyboard.press('Escape');
    await page.locator('#tune-btn').click();
    await page.locator('#amp-chip-chords').click();
    await page.locator('#amp-chords-t3k').click();
    await page.locator('#t3k-splash .t3k-go').click();
    await expect.poll(() => mock.log.filter((l) => l.startsWith('authorize select_tone')).length, { timeout: 10_000 }).toBe(1);
    await page.keyboard.press('Escape');
    await page.locator('#play-back').click();
    await page.locator('#nam-manager-btn').click();
    await page.locator('#nam-tab-rec').click();
    await card(page, '69174').locator('.nam-rec-get').click();
    await expect(card(page, '69174').locator('.nam-rec-get')).toHaveText('Holen', { timeout: 10_000 });
  } finally {
    await mock.close();
  }
  const other = await startMock(ex('A2.nam'), 'ok', {}, 0);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: other.base });
    await page.setViewportSize({ width: 1280, height: 900 });
    // das Fenster des Managers ist offen (die Auswahl antwortet nicht); das Amp-Fenster fragt: es meldet sich zurück, der Hinweis bleibt nicht stehen
    await page.evaluate(() => import('./session.js').then((m) => m.post('tone3000', { group: '' })));
    await expect.poll(() => other.log.filter((l) => l.startsWith('authorize select_tone')).length, { timeout: 10_000 }).toBe(1);
    await page.evaluate(() => localStorage.setItem('btg.t3kSplashSeen', '1'));
    await page.locator('#tune-btn').click();
    await page.locator('#amp-chip-chords').click();
    await page.locator('#amp-chords-t3k').click();
    await expect(page.locator('#amp-pop-chords .amp-nam-note')).toHaveText('', { timeout: 10_000 });
  } finally {
    await other.close();
  }
});

test('„Bei TONE3000 suchen“, während ein Ton unterwegs ist, bricht ihn nicht ab', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock(ex('A2.nam'), 'slowLoad', { 69174: ex('wavenet.nam') }, 0);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await openRecommended(page);
    await page.evaluate(() => localStorage.setItem('btg.t3kSplashSeen', '1'));
    await card(page, '69174').locator('.nam-rec-get').click();
    await expect.poll(() => mock.log.some((l) => l.startsWith('authorize load_tone')), { timeout: 10_000 }).toBe(true);
    await page.evaluate(() => import('./session.js').then((m) => m.post('tone3000', { group: '' })));
    await expect(card(page, '69174').locator('.nam-rec-have')).toBeVisible({ timeout: 20_000 });
  } finally {
    await mock.close();
  }
});
