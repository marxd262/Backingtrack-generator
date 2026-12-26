// Hinweise der Spielseite (hints.js): nach einer halben Sekunde beim Überfahren, sofort mit dem Tastaturfokus, in einem eigenen Kasten statt
// des Tooltips des Systems. Geprüft an der Taste „½ Takt“ im Fenster von „+“, am Namen der App in der Kopfleiste, am Schalter „Würfel“, an „+“ und an den
// Namen im Modul „Folge“ (mit der Tastatur über das Bedienelement, das sie benennen).
import { test, expect, answered, chooseLanguage } from './fixture.js';
import { openAddPop, oneProgression, toOneChord } from './chord-helpers.js';
import de from '../../app/ui/i18n/de.js';

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.locator('#tune-btn').click();
  await expect(page.locator('#rack')).toBeVisible();
});

const tip = (page) => page.locator('#hint-tip');
const HALF = 'Der nächste Akkord füllt die zweite Hälfte des letzten Takts';
const DICE = 'Wie viele Bausteine der Würfel dazunimmt und wie viele Folgen er dem Song gibt. Gehaltenes bleibt, wie es ist.';
// „½ Takt“ frei, nicht vom gewürfelten Song angenommen: ein ganzer Takt in 4/4 (gesperrt nennt die Taste den Grund statt ihres Hinweises)
async function openHalfFree(page) {
  await toOneChord(page);
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'setMeter', meter: '4/4' }));
  await answered(page);
  await openAddPop(page);
  await expect(page.locator('#add-half')).toBeEnabled();
}
const hoverHalf = async (page) => { await openHalfFree(page); await page.locator('#add-half').hover(); };
/** Mit Tab bis in den Schalter „Würfel“ (der Fokus liegt auf einer Auswahl darin). */
async function tabToDice(page) {
  for (let i = 0; i < 120 && !(await page.evaluate(() => document.activeElement?.closest('#richness') != null)); i++) await page.keyboard.press('Tab');
  await expect(page.locator('#richness input:focus')).toHaveCount(1);
}

// in der Seite gemessen (der Testprozess ist mit vier Apps zu langsam für Zeiten): wann der Zeiger auf das Element kam und wann der Kasten aufging, in ms
const timeHint = (page, selector) => page.evaluate((sel) => {
  const times = (window.__hintTimes = { over: null, open: null });
  document.querySelector(sel).addEventListener('pointerover', () => { times.over ??= performance.now(); });
  document.getElementById('hint-tip').addEventListener('toggle', (e) => { if (e.newState === 'open') times.open ??= performance.now(); });
}, selector);
const hintTimes = (page) => page.evaluate(() => window.__hintTimes);

test('Überfahren: erst nach einer halben Sekunde der Text des Schlüssels; das Element hat kein title', async ({ page }) => {
  await openHalfFree(page);
  await timeHint(page, '#add-half');
  await page.locator('#add-half').hover();
  await expect(tip(page)).toBeVisible();
  const { over, open } = await hintTimes(page);
  expect(open - over, 'vom Überfahren bis zum Kasten').toBeGreaterThanOrEqual(495);
  await expect(tip(page)).toHaveText(HALF);
  await expect(tip(page)).toHaveAttribute('role', 'tooltip');
  await expect(page.locator('#add-half')).not.toHaveAttribute('title', /.*/);
  await expect(page.locator('#add-half')).toHaveAttribute('aria-description', HALF);
  for (const sel of ['#play-back', '#richness']) await expect(page.locator(sel)).not.toHaveAttribute('title', /.*/);
});

test('Tastaturfokus: sofort sichtbar; Esc nimmt ihn weg, der Fokus bleibt', async ({ page }) => {
  await tabToDice(page);
  await expect(tip(page)).toBeVisible({ timeout: 300 });
  await expect(tip(page)).toHaveText(DICE);
  await page.keyboard.press('Escape');
  await expect(tip(page)).toBeHidden();
  await expect(page.locator('#richness input:focus')).toHaveCount(1);
});

test('Wegfahren schließt, auf den Hinweis fahren hält ihn; Drücken schließt; immer nur einer', async ({ page }) => {
  await page.locator('#play-back').hover();
  await expect(tip(page)).toHaveText('Zur Startseite');
  await page.mouse.move(640, 500);
  await expect(tip(page)).toBeHidden();

  await page.locator('#play-back').hover();
  await expect(tip(page)).toBeVisible();
  const box = await tip(page).boundingBox();
  await page.mouse.move(box.x + box.width / 2, box.y + box.height / 2, { steps: 6 }); // über den Abstand zwischen Element und Hinweis hinweg
  await page.waitForTimeout(300);
  await expect(tip(page)).toBeVisible();

  await page.locator('#richness').scrollIntoViewIfNeeded(); // sonst scrollt hover() das Rack und schließt den Hinweis
  await page.locator('#richness').hover(); // ein anderes Element: der Hinweis wechselt, es bleibt einer
  await expect(tip(page)).toHaveText(DICE);
  expect(await page.locator('[role="tooltip"]').count()).toBe(1);

  await page.locator('#play-back').hover();
  await expect(tip(page)).toBeVisible();
  await page.mouse.down(); // ein Klick auf das Element schließt ihn (er führt zur Startseite, die Taste kommt wieder hoch)
  await expect(tip(page)).toBeHidden();
  await page.mouse.up();
});

test('Scrollen im Rack schließt ihn, Scrollen daneben nicht', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 520 });
  const richness = page.locator('#richness');
  await richness.scrollIntoViewIfNeeded();
  await richness.hover();
  await expect(tip(page)).toBeVisible();
  // ein Bereich, der das Element nicht enthält (die Kopfleiste scrollt nicht mit): kein Grund zu schließen
  await page.locator('#hint-tip').evaluate((el) => el.dispatchEvent(new Event('scroll')));
  await expect(tip(page)).toBeVisible();
  const scrolled = await page.locator('#rack').evaluate((el) => { el.scrollTop += 40; return el.scrollHeight > el.clientHeight; });
  expect(scrolled).toBe(true);
  await expect(tip(page)).toBeHidden();
});

test('im offenen Fenster von „+“ liegt der Hinweis von „½ Takt“ darüber', async ({ page }) => {
  await hoverHalf(page);
  await expect(tip(page)).toBeVisible();
  await expect(page.locator('#add-pop')).toBeVisible(); // das Fenster bleibt offen
  expect(await tip(page).evaluate((el) => {
    const r = el.getBoundingClientRect();
    return document.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2) === el;
  })).toBe(true);
});

test('ragt nicht aus dem Fenster und ist höchstens 17 rem breit; auch ein später entstandenes Element hat einen', async ({ page }) => {
  // die Taste ganz rechts auf der Spielseite bekommt den Hinweis erst jetzt
  const last = (await page.evaluateHandle(() => [...document.querySelectorAll('#play button')].filter((b) => b.offsetParent)
    .sort((a, b) => b.getBoundingClientRect().right - a.getBoundingClientRect().right)[0])).asElement();
  await last.evaluate((el) => { el.dataset.i18nHint = 'ui.diceHint'; });
  await last.scrollIntoViewIfNeeded();
  await last.hover();
  await expect(tip(page)).toBeVisible();
  const { box, view, rem } = await tip(page).evaluate((el) => ({ box: el.getBoundingClientRect().toJSON(), view: innerWidth, rem: parseFloat(getComputedStyle(document.documentElement).fontSize) }));
  expect(box.left).toBeGreaterThanOrEqual(0);
  expect(box.right).toBeLessThanOrEqual(view);
  expect(box.width).toBeLessThanOrEqual(17 * rem + 0.5);
  expect(box.top).toBeGreaterThanOrEqual(0);
});

test('bei laufender Wiedergabe bleibt ein sichtbarer Hinweis dasselbe Element über drei Schläge', async ({ page }) => {
  await page.locator('#tuning-tempo').fill('200');
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  await page.locator('#richness').scrollIntoViewIfNeeded();
  await page.locator('#richness').hover();
  await expect(tip(page)).toBeVisible();
  await tip(page).evaluate((el) => { el.dataset.mark = 'da'; });
  await page.waitForTimeout(1200); // 200 bpm: ein Schlag dauert 0,3 s
  await expect(tip(page)).toBeVisible();
  await expect(tip(page)).toHaveAttribute('data-mark', 'da');
  await expect(tip(page)).toHaveText(DICE);
  await page.locator('#play-go').click();
});

test('ändert oder verliert das Element seinen Hinweis, während er steht, geht er weg und zeigt nicht den alten Text', async ({ page }) => {
  const dice = page.locator('#richness');
  await dice.scrollIntoViewIfNeeded();
  await dice.hover();
  await expect(tip(page)).toHaveText(DICE);
  await dice.evaluate((el) => { el.dataset.i18nHint = 'ui.addHalfHint'; });
  await expect(tip(page)).toBeHidden();
  await page.mouse.move(5, 300);
  await dice.hover();
  await expect(tip(page)).toHaveText(HALF);
  await dice.evaluate((el) => el.removeAttribute('data-i18n-hint'));
  await expect(tip(page)).toBeHidden();
  await page.waitForTimeout(700); // auch der noch wartende (nach dem Überfahren, vor der halben Sekunde) erscheint nicht mehr
  await expect(tip(page)).toBeHidden();
  await dice.evaluate((el) => { el.dataset.i18nHint = 'ui.diceHint'; });
  await page.mouse.move(5, 300);
  await dice.hover();
  await dice.evaluate((el) => el.removeAttribute('data-i18n-hint'));
  await page.waitForTimeout(800);
  await expect(tip(page)).toBeHidden();
});

// Die Namen (label, h4) bekommen nie den Fokus: ein Bedienelement ohne eigenen Hinweis zeigt mit dem Tastaturfokus den seines Namens, am Namen, und trägt ihn als
// Beschreibung (ein Vorleser sagt die des Elements mit dem Fokus an)
test('Tastatur: Tab auf „Aufteilung“ zeigt sofort den Hinweis ihres Namens am Namen, die Auswahl trägt ihn; Enter öffnet die Liste und nimmt ihn weg', async ({ page }) => {
  await page.locator('#pattern-select').focus();
  await page.keyboard.press('Tab'); // der Würfel
  await page.keyboard.press('Tab'); // das Schloss der Aufteilung
  await page.keyboard.press('Tab');
  await expect(page.locator('#layout-select')).toBeFocused();
  await expect(tip(page)).toBeVisible({ timeout: 300 });
  await expect(tip(page)).toHaveText(de['hint.layout']);
  await expect(page.locator('#layout-select')).toHaveAttribute('aria-description', de['hint.layout']);
  const [box, name] = await Promise.all([tip(page).boundingBox(), page.locator('label[for="layout-select"]').boundingBox()]);
  expect(Math.abs(box.x - name.x), 'der Kasten steht am Namen').toBeLessThanOrEqual(0.5);
  await page.keyboard.press('Enter');
  await expect(page.locator('.field:has(#layout-select) .lcd-list')).toBeVisible();
  await expect(tip(page)).toBeHidden();
  await page.waitForTimeout(700);
  await expect(tip(page)).toBeHidden();
  await page.keyboard.press('Escape');
});

test('Tastatur: ein Akkord der Folge zeigt seinen eigenen Hinweis (die drei Wege), „+“ den von „Akkorde“; solange das Fenster von „+“ offen ist, keinen', async ({ page }) => {
  await oneProgression(page); // mit mehreren Folgen steht ein Buchstabe vor dem Schloss, die Chips sind dann Gruppen „Folge X“
  await page.locator('#scale-select').focus();
  await page.keyboard.press('Tab'); // das Schloss der Akkorde
  await page.keyboard.press('Tab');
  await expect(page.locator('#progression button').first()).toBeFocused();
  await expect(tip(page)).toBeVisible({ timeout: 300 });
  await expect(tip(page)).toHaveText(de['hint.chord']);
  await expect(page.locator('#progression button').first()).toHaveAttribute('aria-description', de['hint.chord']);
  await expect(page.locator('#progression')).toHaveAttribute('aria-description', de['hint.chords']);
  await page.locator('#progression button').last().focus();
  await page.keyboard.press('Tab');
  await expect(page.locator('#add-btn')).toBeFocused();
  await expect(tip(page)).toBeVisible({ timeout: 300 });
  await expect(tip(page)).toHaveText(de['hint.chords']);
  await expect(page.locator('#add-btn')).toHaveAttribute('aria-description', de['hint.chords']);
  await page.keyboard.press('Enter');
  await expect(page.locator('#add-pop')).toBeVisible();
  await expect(page.locator('#add-btn')).toHaveAttribute('aria-expanded', 'true');
  await page.locator('#add-btn').hover(); // die Liste hat den Fokus auf ihrer ersten Zeile (deren Erklärung kommt sofort); „+“ zeigt, solange sie offen ist, keinen Hinweis
  await page.waitForTimeout(900);
  await expect(tip(page)).toBeHidden();
});

test('ein Mausklick in das Feld der Zahl zeigt seinen Hinweis nicht sofort (ein Textfeld ist immer :focus-visible)', async ({ page }) => {
  await timeHint(page, '#progression-code');
  await page.locator('#progression-code').click();
  await expect(page.locator('#progression-code')).toBeFocused();
  await page.waitForTimeout(900);
  const { over, open } = await hintTimes(page); // der Druck nimmt auch den wartenden des Überfahrens weg
  expect(open === null || open - over >= 495, JSON.stringify({ over, open })).toBe(true);
});

// Begriffe, die Vorwissen brauchen, erklären sich beim Überfahren (Wunsch des Nutzers, 2026-12-07). Ausgenommen ist, was sich selbst erklärt: die Namen der Instrumente
// und der Kanäle im Mixer, Werte, Zurücksetzen, „Teil hinzufügen“, Schieben, Kopieren und Löschen, und die Titel, deren Begriffe darunter schon erklärt sind.
const SELF_EXPLAINING = ['.instrument h3', '#mod-mixer label.lbl', 'output.lbl', '.knob-cell:has(.timbre-reset) .lbl', '#form-add-label', '.push-cell:has(.pair-btns) .lbl', '#form-insp-title',
  '#mod-key-title', '#mod-harmony-title', '#mod-now-title', '#mod-progression-title', '#mod-rhythm-title', '#mod-mixer-title'];
const NAMED_CONTROLS = ['#labels-names', '#labels-degrees', '#frets-real', '#frets-even', '#tags-btn', '#all-voices', '#part-crash', '#part-lock', '#mode-switch', '.amp-chip'];
test('jeder Begriff der Einstellen-Seite hat einen Erklärtext, in beiden Sprachen', async ({ page }) => {
  await page.setViewportSize({ width: 1600, height: 1000 });
  const missing = await page.evaluate(({ skip, named }) => {
    const shown = (n) => n.checkVisibility() && n.getBoundingClientRect().width > 0;
    const terms = [...document.querySelectorAll('#play :is(.lbl, h3.module-title, h4)')].filter((n) => shown(n) && !skip.some((s) => n.matches(s)));
    const controls = named.flatMap((s) => [...document.querySelectorAll(s)]).filter(shown);
    return [...terms, ...controls].filter((n) => !n.closest('[data-i18n-hint]')).map((n) => `${n.id || n.className} „${n.textContent.trim()}“`);
  }, { skip: SELF_EXPLAINING, named: NAMED_CONTROLS });
  expect(missing).toEqual([]);
  // jeder Schlüssel eines Hinweises hat einen Text in beiden Sprachen
  const keys = await page.locator('[data-i18n-hint]').evaluateAll((els) => [...new Set(els.map((el) => el.dataset.i18nHint))]);
  const en = (await import('../../app/ui/i18n/en.js')).default;
  for (const key of keys) expect(typeof de[key] === 'string' && typeof en[key] === 'string', key).toBe(true);
  // auch die Variante auf der Startseite
  await page.reload();
  await expect(page.locator('label[for="variant"]')).toHaveAttribute('data-i18n-hint', /\S/);
});

test('jedes Wort mit Hinweis ist punktiert unterstrichen, auch „Folge“ in der Kopfleiste', async ({ page }) => {
  await page.setViewportSize({ width: 1600, height: 900 });
  await expect(page.locator('#play-code-label')).toBeVisible();
  const lines = await page.locator(':is(.lbl, .play-label)[data-i18n-hint]').evaluateAll((els) => els.map((el) => `${el.id || el.htmlFor} ${getComputedStyle(el).textDecorationLine} ${getComputedStyle(el).textDecorationStyle}`));
  expect(lines.length).toBeGreaterThanOrEqual(11);
  for (const line of lines) expect(line).toMatch(/ underline dotted$/);
  expect(lines.some((line) => line.startsWith('play-code-label '))).toBe(true);
});

// Mit dem echten Zeiger meldet der Browser beim Verbergen das Element darunter (pointerover), und das schließt schon; ohne Zeiger dahinter (das Ereignis allein)
// muss es der Hinweis selbst merken
test('ein Element, das verborgen wird, zeigt keinen Hinweis (nicht in der Ecke des Fensters), und ein stehender geht mit ihm', async ({ page }) => {
  const dice = page.locator('#richness');
  const module = page.locator('#mod-progression');
  await dice.scrollIntoViewIfNeeded();
  const over = () => dice.evaluate((el) => el.dispatchEvent(new PointerEvent('pointerover', { bubbles: true })));
  await over();
  await module.evaluate((el) => { el.style.display = 'none'; }); // während der halben Sekunde
  await page.waitForTimeout(900);
  await expect(tip(page)).toBeHidden();
  await module.evaluate((el) => { el.style.display = ''; });
  await page.evaluate(() => document.body.dispatchEvent(new PointerEvent('pointerover', { bubbles: true }))); // ein anderes Element: der nächste zählt neu
  await over();
  await expect(tip(page)).toHaveText(DICE);
  await module.evaluate((el) => { el.style.display = 'none'; });
  await expect(tip(page)).toBeHidden();
});

test('nach einem Sprachwechsel zeigt ein neu geöffneter Hinweis den englischen Text', async ({ page }) => {
  await chooseLanguage(page, 'en');
  await expect(page.locator('#play-back')).toHaveAttribute('aria-description', 'To start page');
  await page.locator('#play-back').hover();
  await expect(tip(page)).toHaveText('To start page');
});
