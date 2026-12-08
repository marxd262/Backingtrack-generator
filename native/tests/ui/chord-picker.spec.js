// Zweistufige Akkordauswahl der Spielseite (echte Seite der App): erst der Grundton, dann die Akkordart.
// Portiert aus tests/e2e/chord-picker.spec.js: die App lädt ihre Seite; das Register (CHORDS) aus tables() der Sitzung, die Grundtöne von
// A-Dorisch (chordOptions) als Werte; gelesen wird, wenn die Seite die Antworten auf ihre Aktionen zeigt; die Sprache wählt die Leiste der App.
import { test, expect, answered, chooseLanguage, fromSession } from './fixture.js';
import { addChordByName, openAddPop, openQualityGroup } from './chord-helpers.js';

const RAW_KEY = /^(ui|tag|style|err|layer|scale|mode|category|view|group|timbre|chord|chordGroup|chordColor|groove|meter)\.[A-Za-z.]+$/;

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.locator('#tune-btn').click();
  await expect(page.locator('#play')).toBeVisible();
  await expect(page.locator('#rack')).toBeVisible(); // Feintuning öffnet den Zustand Einstellen
  await openAddPop(page); // die Auswahl ist ein Popover am + im Modul Folge
});

const roots = (page) => page.locator('#add-roots button');
const root = (page, name) => page.locator('#add-roots button', { hasText: new RegExp(`^${name}$`) });
const quality = (page, name) => page.locator('#add-qualities button', { hasText: new RegExp(`^${name}$`) });
const enabled = async (page) => { await answered(page); return page.locator('#add-qualities button:not([disabled])').allTextContents(); };
const progression = (page) => page.locator('#progression button');
// gelesen, wenn die Seite die Antworten auf ihre Aktionen zeigt (die Seite der Web-App zeichnet sofort)
const shown = async (page) => { await answered(page); return progression(page).allTextContents(); };
const count = async (page) => { await answered(page); return progression(page).count(); };
const chordCount = async (page) => Object.keys((await fromSession(page, 'tables')).CHORDS).length;

test('A-Moll: sieben Grundtöne, A gewählt, nur die dort erlaubten Akkordarten aktiv', async ({ page }) => {
  expect(await roots(page).allTextContents()).toEqual(['A', 'B', 'C', 'D', 'E', 'F', 'G']);
  await expect(root(page, 'A')).toHaveAttribute('aria-pressed', 'true');
  await expect(page.locator('#add-roots button[aria-pressed="true"]')).toHaveCount(1);
  expect(await enabled(page)).toEqual(['Am', 'Asus2', 'Asus4', 'A5', 'Am7', 'Am6', 'Am9']);
  for (const name of ['A', 'Aaug', 'A7', 'Amaj7', 'Am7b5']) await expect(quality(page, name), name).toBeDisabled();
});

test('deaktivierte Akkordarten sehen anders aus als aktive und bieten keinen Klick-Zeiger', async ({ page }) => {
  const look = (name) => quality(page, name).evaluate((el) => {
    const s = getComputedStyle(el);
    return { color: s.color, border: s.borderTopStyle, cursor: s.cursor };
  });
  const on = await look('Am');
  const off = await look('A');
  expect(off.color).not.toBe(on.color);
  expect(off.cursor).not.toBe(on.cursor);
  expect(off.border).not.toBe(on.border);
});

test('Akkordarten stehen in Gruppen, alle offen (keine Klappgruppen mehr), jede Art hat einen Chip', async ({ page }) => {
  const chords = await chordCount(page);
  await expect(page.locator('#add-qualities button')).toHaveCount(chords);
  const summaries = page.locator('#add-qualities details > summary');
  expect(await summaries.allTextContents()).toEqual(['Dreiklänge', 'Septakkorde', 'Erweiterungen']);
  expect(await page.locator('#add-qualities details').evaluateAll((els) => els.map((el) => el.open))).toEqual([true, true, true]);
  await expect(page.locator('#add-qualities button:visible')).toHaveCount(chords);
});

test('E in A-Moll vereint Moll- und Dur-Arten; Klick auf eine Art hängt den Akkord an', async ({ page }) => {
  await root(page, 'E').click();
  await expect(root(page, 'E')).toHaveAttribute('aria-pressed', 'true');
  const on = await enabled(page);
  for (const name of ['E', 'Em', 'E7', 'E9', 'Emaj7', 'Em7', 'Esus4', 'E5']) expect(on, name).toContain(name);
  const before = await shown(page);
  await openQualityGroup(page, 'min7');
  await quality(page, 'Em7').click();
  expect(await shown(page)).toEqual([...before, 'Em7']);
  await expect(page.locator('#tuning-message')).toHaveText('');
});

test('B ist die verminderte Stufe: Bdim, B5, Bm7b5 und Bdim7', async ({ page }) => {
  await root(page, 'B').click();
  expect(await enabled(page)).toEqual(['Bdim', 'B5', 'Bm7b5', 'Bdim7']);
});

test('Tastatur: Enter wählt den Grundton und fügt eine Art an, der Fokus bleibt auf dem Chip', async ({ page }) => {
  await root(page, 'E').focus();
  await page.keyboard.press('Enter');
  await expect(root(page, 'E')).toHaveAttribute('aria-pressed', 'true');
  const before = await shown(page);
  await openQualityGroup(page, 'dom7');
  await quality(page, 'E7').focus();
  await page.keyboard.press('Enter');
  expect(await shown(page)).toEqual([...before, 'E7']);
  await expect(quality(page, 'E7')).toBeFocused();
});

test('volle Folge (MAX_CHORDS Akkorde): weitere Auswahl wird abgelehnt und gemeldet', async ({ page }) => {
  const { MAX_CHORDS } = await fromSession(page, 'tables');
  // „+“ liegt als Feld hinter dem letzten Akkord und wandert mit der Folge in weitere Zeilen, das Fenster mit ihm: erst „+“ ins Bild, dann klicken
  const addButton = page.locator('#add-btn');
  while ((await count(page)) < MAX_CHORDS) {
    await addButton.scrollIntoViewIfNeeded();
    await quality(page, 'Am').click();
  }
  await addButton.scrollIntoViewIfNeeded();
  await quality(page, 'Am').click();
  await answered(page); // die volle Folge stünde auch vor der Antwort da
  await expect(page.locator('#tuning-message')).toHaveText(new RegExp(String(MAX_CHORDS)));
  await expect(progression(page)).toHaveCount(MAX_CHORDS);
});

test('anderer Modus: die Grundtöne folgen chordOptions, die Auswahl springt auf den ersten', async ({ page }) => {
  await root(page, 'E').click();
  await page.locator('#scale-select').selectOption('dorian');
  await answered(page);
  // chordOptions({ root: 'A', mode: 'dorian' }) der Web-App (src/core/music.js): die Grundtöne von A-Dorisch in Stufenfolge, als Werte
  expect(await roots(page).allTextContents()).toEqual(['A', 'B', 'C', 'D', 'E', 'F#', 'G']);
  await expect(roots(page).first()).toHaveAttribute('aria-pressed', 'true');
});

test('kein roher Schlüssel in beiden Sprachen, englische Gruppennamen', async ({ page }) => {
  const texts = () => page.locator('#add-chords').evaluate((el) => [...el.querySelectorAll('button, .sub-label, summary')].map((n) => n.textContent.trim()));
  for (const text of await texts()) expect(RAW_KEY.test(text), text).toBe(false);
  await chooseLanguage(page, 'en');
  await expect(page.locator('#add-qualities summary').first()).toHaveText('Triads');
  for (const text of await texts()) expect(RAW_KEY.test(text), text).toBe(false);
});

test('jeder Chip nennt die Akkordart als Hilfetext und im zugänglichen Namen, in beiden Sprachen', async ({ page }) => {
  const am7 = quality(page, 'Am7');
  await expect(am7).toHaveAttribute('title', 'Mollseptakkord');
  await expect(am7).toHaveAttribute('aria-label', 'Am7 (Mollseptakkord) hinzufügen');
  await expect(quality(page, 'A5')).toHaveAttribute('title', 'Powerchord');
  await chooseLanguage(page, 'en');
  await expect(am7).toHaveAttribute('title', 'Minor seventh');
  await expect(am7).toHaveAttribute('aria-label', 'Add Am7 (Minor seventh)');
  for (const q of Object.keys((await fromSession(page, 'tables')).CHORDS)) {
    const title = await page.locator(`#add-qualities button[data-quality="${q}"]`).getAttribute('title');
    expect(title && !title.startsWith('chord.'), q).toBeTruthy();
  }
});

test('½ Takt: der nächste Akkord füllt die zweite Hälfte des letzten Takts, Klick auf den geteilten Chip nimmt ihn wieder weg', async ({ page }) => {
  const half = page.locator('#add-half');
  await quality(page, 'Am').click(); // ein ganzer letzter Takt
  const before = await shown(page);
  await half.click();
  await expect(half).toHaveAttribute('aria-pressed', 'true');
  await root(page, 'C').click();
  await quality(page, 'C').click();
  expect(await shown(page)).toEqual([...before.slice(0, -1), 'Am C']); // kein Akkord mehr, der letzte Takt geteilt
  await expect(half).toBeDisabled(); // er ist schon geteilt
  await expect(half).toHaveAttribute('aria-pressed', 'false');
  const chip = progression(page).last();
  await expect(chip).toHaveAttribute('aria-label', 'C entfernen');
  await chip.click();
  expect(await shown(page)).toEqual(before);
  await expect(half).toBeEnabled();
});

test('helper addChordByName fügt einen Akkord über beide Schritte an', async ({ page }) => {
  const before = await shown(page);
  await addChordByName(page, 'G', '#mod-progression');
  await addChordByName(page, 'Bdim');
  expect(await shown(page)).toEqual([...before, 'G', 'Bdim']);
});

test('360 px: kein waagerechtes Scrollen, alle Chips mindestens 44 px hoch', async ({ page }) => {
  await page.setViewportSize({ width: 360, height: 740 });
  expect(await page.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth)).toBe(true);
  expect(await page.locator('#mod-progression').evaluate((el) => el.scrollWidth <= el.clientWidth)).toBe(true);
  const heights = await page.locator('#add-chords button').evaluateAll((els) => els.map((el) => el.getBoundingClientRect().height));
  expect(heights.length).toBe(7 + (await chordCount(page)) + 1); // sieben Grundtöne, die Akkordarten, „½ Takt“
  for (const h of heights) expect(h).toBeGreaterThanOrEqual(43.5);
});
