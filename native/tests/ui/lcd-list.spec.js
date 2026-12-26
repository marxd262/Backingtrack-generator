// Die Liste mit Erklärung an den vier Auswahlen der Folge (lcd-list.js, progression-code.js): öffnen, wählen, Tastatur, Gründe, gesperrte Auswahlen,
// "gewählt, aber ohne Wirkung", Platz im Fenster, Hinweise und Wiedergabe. Ausgang: Feintuning offen, die Zahl 1 in a-Moll mit Dreiklängen.
import { test, expect, answered, chooseLanguage, fromSession } from './fixture.js';
import { addChordByName } from './chord-helpers.js';
import de from '../../app/ui/i18n/de.js';

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.locator('#tune-btn').click();
  await expect(page.locator('#rack')).toBeVisible();
  await send(page, { action: 'setChordColor', color: 'triads' });
  await answered(page);
  await page.locator('#progression-code').fill('1');
  await page.locator('#progression-code').press('Enter');
  await answered(page);
  await expect(page.locator('#progression-code')).toHaveValue('1.0.0.0');
});

const send = (page, action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
const select = (page, kind) => page.locator(`#${kind}-select`);
const list = (page, kind) => page.locator(`.field:has(#${kind}-select) .lcd-list`);
const option = (page, kind, name) => list(page, kind).locator('.lcd-list-option', { has: page.locator('.lcd-list-name', { hasText: new RegExp(`^${name}$`) }) });
const tip = (page) => page.locator('#hint-tip');
const open = async (page, kind) => {
  await select(page, kind).click();
  await expect(list(page, kind)).toBeVisible();
};
const progression = async (page) => ({ code: (await fromSession(page, 'state')).progressions[0].code, chips: await page.locator('#progression .chip').allTextContents() });

test('Klick auf das Display öffnet die Liste, ein Eintrag je Option, der gewählte ist ausgezeichnet und im Bild', async ({ page }) => {
  await open(page, 'layout');
  const count = await select(page, 'layout').locator('option').count();
  await expect(list(page, 'layout')).toHaveAttribute('role', 'listbox');
  await expect(list(page, 'layout')).toHaveAccessibleName('Aufteilung');
  await expect(list(page, 'layout').locator('[role="option"]')).toHaveCount(count);
  await expect(list(page, 'layout').locator('[aria-selected="true"]')).toHaveCount(1);
  await expect(list(page, 'layout').locator('[aria-selected="true"] .lcd-list-name')).toHaveText('schlicht');
  await expect(select(page, 'layout')).toHaveAttribute('aria-expanded', 'true');
  // der gewählte Eintrag, auch ein weit unten stehender, ist beim Öffnen im Bild
  await page.keyboard.press('Escape');
  await expect(list(page, 'layout')).toBeHidden();
  await open(page, 'pattern');
  await page.keyboard.press('End');
  await page.keyboard.press('Enter');
  await answered(page);
  const last = Number(await select(page, 'pattern').locator('option').last().getAttribute('value'));
  expect(last).toBeGreaterThan(1);
  expect((await fromSession(page, 'state')).progressions[0].code[0], 'Enter hat den letzten Eintrag gewählt').toBe(last);
  await open(page, 'pattern');
  const inside = await list(page, 'pattern').evaluate((el) => {
    const a = el.querySelector('[aria-selected="true"]').getBoundingClientRect();
    const b = el.getBoundingClientRect();
    return a.top >= b.top - 1 && a.bottom <= b.bottom + 1;
  });
  expect(inside).toBe(true);
});

test('Eintrag „breit“: Name, Text, acht Takte; die Wahl baut genau sie, schließt die Liste und gibt den Fokus zurück', async ({ page }) => {
  await open(page, 'layout');
  const wide = option(page, 'layout', 'breit');
  await expect(wide.locator('.lcd-list-text')).toHaveText(de['layout.wide.hint']);
  await expect(wide.locator('.lcd-list-extra')).toHaveText('Am │ Am │ Am │ Am │ Dm │ Dm │ E │ E');
  await expect(wide.locator('.lcd-list-why')).toHaveCount(0);
  await wide.click();
  await answered(page);
  await expect(list(page, 'layout')).toBeHidden();
  await expect(select(page, 'layout')).toBeFocused();
  await expect(page.locator('#progression-code')).toHaveValue('1.1.0.0');
  expect((await progression(page)).chips).toEqual(['Am', 'Am', 'Am', 'Am', 'Dm', 'Dm', 'E', 'E']);
  await expect(select(page, 'layout').locator('option:checked')).toHaveText('breit');
});

test('3/4: „schnell“ ist gesperrt und nennt den Grund; ein Klick ändert nichts, mit Pfeil-ab ist er erreichbar', async ({ page }) => {
  await send(page, { action: 'setMeter', meter: '3/4' });
  await answered(page);
  await open(page, 'layout');
  const fast = option(page, 'layout', 'schnell');
  await expect(fast).toHaveAttribute('aria-disabled', 'true');
  await expect(fast.locator('.lcd-list-why')).toHaveText(`${de['ui.whyPrefix']} ${de['why.needsHalf']}`);
  await expect(fast.locator('.lcd-list-extra')).toHaveCount(0);
  await expect(option(page, 'layout', 'breit')).not.toHaveAttribute('aria-disabled', /.*/);
  const before = await progression(page);
  await fast.click({ force: true }); // Playwright wartet sonst auf einen Eintrag ohne aria-disabled
  await page.waitForTimeout(200);
  await expect(list(page, 'layout')).toBeVisible(); // eine Wahl hätte sie geschlossen
  expect(await progression(page)).toEqual(before);
  await expect(page.locator('#progression-code')).toHaveValue('1.0.0.0');
  // mit der Tastatur: von „schlicht“ einmal ab, und der Eintrag ist der aktive
  await page.keyboard.press('Escape');
  await select(page, 'layout').focus();
  await page.keyboard.press('Enter');
  await page.keyboard.press('ArrowDown');
  await page.keyboard.press('ArrowDown');
  await expect(list(page, 'layout')).toHaveAttribute('aria-activedescendant', (await fast.getAttribute('id')));
  await expect(list(page, 'layout')).toBeFocused();
  await page.keyboard.press('Enter');
  await expect(list(page, 'layout')).toBeVisible(); // gesperrt: Enter wählt nicht
  await expect(fast).toHaveAttribute('aria-describedby', /.+/);
});

test('Muster: jeder Eintrag hat eine Akkordzeile und keinen Erklärtext', async ({ page }) => {
  await open(page, 'pattern');
  const code = (await fromSession(page, 'derived')).code.progressions[0]; // Folge A
  const items = list(page, 'pattern').locator('.lcd-list-option');
  await expect(items).toHaveCount(code.options.pattern.length);
  await expect(list(page, 'pattern').locator('.lcd-list-text')).toHaveCount(0);
  await expect(list(page, 'pattern').locator('.lcd-list-extra')).toHaveCount(code.options.pattern.length);
  expect(await list(page, 'pattern').locator('.lcd-list-extra').allTextContents()).toEqual(code.options.pattern.map((p) => p.names.join(' │ ')));
  expect(await list(page, 'pattern').locator('.lcd-list-name').allTextContents()).toEqual(code.options.pattern.map((p) => p.name));
});

test('Schluss, Würze und Aufteilung: jeder Eintrag der Daten hat seinen Erklärtext, deutsch und englisch, und kein roher Schlüssel steht in einer Liste', async ({ page }) => {
  await send(page, { action: 'setMeter', meter: '3/4' }); // damit auch Gründe zu sehen sind
  await answered(page);
  const code = (await fromSession(page, 'derived')).code.progressions[0]; // Folge A
  for (const lang of ['de', 'en']) {
    if (lang === 'en') await chooseLanguage(page, 'en');
    await answered(page);
    for (const kind of ['layout', 'ending', 'spice']) {
      await open(page, kind);
      const entries = list(page, kind).locator('.lcd-list-option');
      await expect(entries, `${lang} ${kind}`).toHaveCount(code.options[kind].length);
      await expect(list(page, kind).locator('.lcd-list-text'), `${lang} ${kind}`).toHaveCount(code.options[kind].length);
      const texts = await list(page, kind).locator('[class^="lcd-list-"]').allTextContents();
      expect(texts.filter((s) => /^[a-z]+(\.[A-Za-z]+)+$/.test(s)), `${lang} ${kind}`).toEqual([]);
      await page.keyboard.press('Escape');
      await expect(list(page, kind)).toBeHidden();
    }
  }
  await expect(page.locator('.field:has(#layout-select) .lbl')).toHaveText('Layout');
});

test('Tastatur: Enter, Leertaste, F4 und Alt+Pfeil öffnen; Pfeile, Pos1 und Ende wandern; Enter wählt; Esc schließt ohne Wahl; Tab schließt', async ({ page }) => {
  const sel = select(page, 'layout');
  const active = async () => (await list(page, 'layout').getAttribute('aria-activedescendant'));
  const activeName = async () => page.locator(`#${await active()} .lcd-list-name`).textContent();
  await sel.focus();
  await page.keyboard.press('Shift+Tab'); // mit der Tastatur dorthin: nach einem Mausklick startet die Leertaste den Song (space-key.js)
  await page.keyboard.press('Tab');
  await expect(sel).toBeFocused();
  for (const keys of ['Enter', 'Space', 'Alt+ArrowDown', 'Alt+ArrowUp', 'F4']) { // F4 und Alt+Pfeil öffnen unter Windows sonst das Fenster des Systems
    await page.keyboard.press(keys);
    await expect(list(page, 'layout'), keys).toBeVisible();
    await expect(list(page, 'layout'), keys).toBeFocused();
    await page.keyboard.press('Escape');
    await expect(list(page, 'layout'), keys).toBeHidden();
    await expect(sel, keys).toBeFocused();
  }
  await page.keyboard.press('Enter');
  expect(await activeName()).toBe('schlicht');
  await page.keyboard.press('ArrowDown');
  expect(await activeName()).toBe('breit');
  await page.keyboard.press('ArrowUp');
  await page.keyboard.press('ArrowUp'); // am Anfang bleibt es
  expect(await activeName()).toBe('schlicht');
  await page.keyboard.press('End');
  expect(await activeName()).toBe('später Wechsel');
  await page.keyboard.press('ArrowDown'); // am Ende bleibt es
  expect(await activeName()).toBe('später Wechsel');
  await page.keyboard.press('Home');
  expect(await activeName()).toBe('schlicht');
  // Esc: keine Wahl
  await page.keyboard.press('ArrowDown');
  await page.keyboard.press('Escape');
  await expect(list(page, 'layout')).toBeHidden();
  await expect(sel).toBeFocused();
  await expect(page.locator('#progression-code')).toHaveValue('1.0.0.0');
  // Tab: schließt, der Fokus bleibt an der Auswahl
  await page.keyboard.press('Enter');
  await page.keyboard.press('ArrowDown');
  await page.keyboard.press('Tab');
  await expect(list(page, 'layout')).toBeHidden();
  await expect(sel).toBeFocused();
  await expect(page.locator('#progression-code')).toHaveValue('1.0.0.0');
  // Leertaste wählt
  await page.keyboard.press('Space');
  await page.keyboard.press('ArrowDown');
  await page.keyboard.press('Space');
  await answered(page);
  await expect(list(page, 'layout')).toBeHidden();
  await expect(page.locator('#progression-code')).toHaveValue('1.1.0.0');
  await expect(sel).toBeFocused();
});

test('geschlossen schalten die Pfeiltasten der Auswahl und die Tasten ‹ › weiter wie bisher, ohne die Liste zu öffnen', async ({ page }) => {
  const sel = select(page, 'layout');
  await sel.focus();
  await page.keyboard.press('ArrowDown');
  await answered(page);
  await expect(page.locator('#progression-code')).toHaveValue('1.1.0.0');
  await page.locator('.lcd-select:has(#layout-select) .lcd-btn').last().click();
  await answered(page);
  await expect(page.locator('#progression-code')).toHaveValue('1.2.0.0');
  await page.locator('.lcd-select:has(#layout-select) .lcd-btn').first().click();
  await answered(page);
  await expect(page.locator('#progression-code')).toHaveValue('1.1.0.0');
  await expect(list(page, 'layout')).toBeHidden();
});

test('eine von Hand geänderte Folge: Aufteilung, Schluss und Würze öffnen sich nicht, das Muster zeigt je Muster seine Akkorde allein', async ({ page }) => {
  await addChordByName(page, 'Am');
  await answered(page);
  await expect.poll(async () => (await fromSession(page, 'derived')).code.progressions[0].edited).toBe(true);
  for (const kind of ['layout', 'ending', 'spice']) {
    await expect(select(page, kind)).toBeDisabled();
    await select(page, kind).click({ force: true }); // ein gesperrtes Select meldet nichts
    await expect(list(page, kind), kind).toBeHidden();
  }
  await open(page, 'pattern');
  const code = (await fromSession(page, 'derived')).code.progressions[0]; // Folge A
  expect(await list(page, 'pattern').locator('.lcd-list-extra').allTextContents()).toEqual(code.options.pattern.map((p) => p.names.join(' │ ')));
  await expect(list(page, 'pattern').locator('.lcd-list-text')).toHaveCount(0);
});

test('gewählt, aber ohne Wirkung: die Hülle trägt „void“, in der Liste hat der gewählte Eintrag seinen Grund', async ({ page }) => {
  await page.locator('#progression-code').fill('1.2.0.0');
  await page.locator('#progression-code').press('Enter');
  await answered(page);
  await expect(page.locator('.lcd-select:has(#layout-select)')).not.toHaveClass(/void/);
  await send(page, { action: 'setMeter', meter: '3/4' });
  await answered(page);
  await expect(page.locator('#progression-code')).toHaveValue('1.2.0.0');
  await expect(page.locator('.lcd-select:has(#layout-select)')).toHaveClass(/void/);
  await expect(page.locator('.lcd-select:has(#ending-select)')).not.toHaveClass(/void/);
  await expect(select(page, 'layout').locator('option:checked')).toHaveText('schnell');
  await open(page, 'layout');
  const fast = option(page, 'layout', 'schnell');
  await expect(fast).toHaveAttribute('aria-selected', 'true');
  await expect(fast.locator('.lcd-list-why')).toHaveText(`${de['ui.whyPrefix']} ${de['why.needsHalf']}`);
  // sein Name in der Liste gedämpft und durchgestrichen wie im geschlossenen Display, ein Eintrag ohne Grund nicht
  const look = (item) => item.locator('.lcd-list-name').evaluate((el) => `${getComputedStyle(el).textDecorationLine} ${getComputedStyle(el).color}`);
  const [chosen, plain] = await Promise.all([look(fast), look(option(page, 'layout', 'breit'))]);
  expect(chosen).toMatch(/^line-through /);
  expect(plain).toMatch(/^none /);
  expect(chosen.replace(/^\S+ /, '')).not.toBe(plain.replace(/^\S+ /, ''));
});

test('1280 × 720: jede offene Liste liegt ganz im Fenster, ist nicht höher als der Platz und scrollt nie waagerecht', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 720 });
  for (const kind of ['pattern', 'layout', 'ending', 'spice']) {
    await select(page, kind).scrollIntoViewIfNeeded();
    await open(page, kind);
    const r = await list(page, kind).evaluate((el) => ({ box: el.getBoundingClientRect().toJSON(), w: innerWidth, h: innerHeight, sx: el.scrollWidth - el.clientWidth }));
    expect(r.box.left, kind).toBeGreaterThanOrEqual(0);
    expect(r.box.top, kind).toBeGreaterThanOrEqual(0);
    expect(r.box.right, kind).toBeLessThanOrEqual(r.w);
    expect(r.box.bottom, kind).toBeLessThanOrEqual(r.h);
    expect(r.sx, kind).toBeLessThanOrEqual(0);
    await page.keyboard.press('Escape');
  }
  // viele Einträge: die Liste des Musters scrollt in sich, wenn sie nicht hineinpasst
  await open(page, 'pattern');
  const scrolls = await list(page, 'pattern').evaluate((el) => ({ over: el.scrollHeight > el.clientHeight, fits: el.getBoundingClientRect().height <= innerHeight }));
  expect(scrolls.fits).toBe(true);
  if (scrolls.over) {
    await page.keyboard.press('End');
    expect(await list(page, 'pattern').evaluate((el) => el.scrollTop)).toBeGreaterThan(0);
    const last = await list(page, 'pattern').evaluate((el) => {
      const a = el.querySelector('.active').getBoundingClientRect();
      const b = el.getBoundingClientRect();
      return a.top >= b.top - 1 && a.bottom <= b.bottom + 1;
    });
    expect(last).toBe(true);
  }
  await page.keyboard.press('Escape');
  // 16 Takte in einer Zeile: sie bricht um, die Liste scrollt nicht waagerecht
  await page.locator('#progression-code').fill('1.1.1');
  await page.locator('#progression-code').press('Enter');
  await answered(page);
  await open(page, 'ending');
  const long = list(page, 'ending').locator('.lcd-list-extra').nth(1);
  const names = (await long.textContent()).split(' │ ');
  expect(names.length).toBe(16);
  const lines = await long.evaluate((el) => Math.round(el.getBoundingClientRect().height / parseFloat(getComputedStyle(el).lineHeight)));
  expect(lines).toBeGreaterThan(1);
  expect(await list(page, 'ending').evaluate((el) => el.scrollWidth - el.clientWidth)).toBeLessThanOrEqual(0);
});

test('solange die Liste einer Auswahl offen ist, erscheint an ihr kein Hinweis; geschlossen schon', async ({ page }) => {
  const field = page.locator('.field:has(#layout-select)');
  await field.evaluate((el) => { el.dataset.i18nHint = 'ui.diceHint'; });
  await field.locator('.lcd-select').hover(); // der Name hat seinen eigenen Hinweis, das Display den des Feldes
  await expect(tip(page)).toBeVisible();
  await expect(tip(page)).toHaveText(de['ui.diceHint']);
  await page.mouse.move(640, 400);
  await expect(tip(page)).toBeHidden();
  await open(page, 'layout');
  await expect(tip(page)).toBeHidden();
  await option(page, 'layout', 'breit').hover(); // die Liste liegt im Feld: auch auf ihr kommt kein Hinweis
  await page.waitForTimeout(900);
  await expect(tip(page)).toBeHidden();
  await page.keyboard.press('Escape');
  await expect(list(page, 'layout')).toBeHidden();
  await field.locator('.lcd-select').hover();
  await expect(tip(page)).toBeVisible();
});

test('Hinweis am Namen der Auswahl: bei geschlossener Liste erscheint er, solange sie offen ist nicht', async ({ page }) => {
  const label = page.locator('label[for="layout-select"]');
  await label.hover();
  await expect(tip(page)).toHaveText(de['hint.layout']);
  await page.mouse.move(640, 400);
  await expect(tip(page)).toBeHidden();
  await open(page, 'layout');
  // ein Punkt des Namens, den die offene Liste nicht verdeckt (sie hängt an der Auswahl darunter und kann über den Namen reichen)
  const free = await label.evaluate((el) => {
    const r = el.getBoundingClientRect();
    for (let y = r.top + 1; y < r.bottom; y += 1) for (let x = r.left + 1; x < r.right; x += 2) if (el.contains(document.elementFromPoint(x, y))) return { x, y };
    return null;
  });
  expect(free, 'ein Punkt des Namens neben der Liste').not.toBeNull();
  await page.mouse.move(free.x, free.y);
  await page.waitForTimeout(900);
  await expect(tip(page)).toBeHidden();
  await page.keyboard.press('Escape');
  await expect(list(page, 'layout')).toBeHidden();
  await page.mouse.move(640, 400);
  await label.hover();
  await expect(tip(page)).toHaveText(de['hint.layout']);
});

test('ein Klick auf den Namen öffnet die Liste nicht, ein Klick auf das Display schon; bei offener Liste schließt der Klick auf den Namen sie nur', async ({ page }) => {
  const label = page.locator('label[for="layout-select"]');
  await label.click();
  await page.waitForTimeout(300);
  await expect(list(page, 'layout')).toBeHidden();
  await expect(select(page, 'layout')).toBeFocused(); // der Name gibt den Fokus an die Auswahl wie sonst
  await open(page, 'layout');
  await label.click({ force: true });
  await page.waitForTimeout(300);
  await expect(list(page, 'layout')).toBeHidden();
});

test('ein Klick ohne Maus (Vorleser, Skript) öffnet die Liste; ein Druck auf das Display, woanders losgelassen, lässt den nächsten Klick auf den Namen nicht öffnen', async ({ page }) => {
  await select(page, 'layout').evaluate((el) => el.click());
  await expect(list(page, 'layout')).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(list(page, 'layout')).toBeHidden();
  const box = await select(page, 'layout').boundingBox();
  await page.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
  await page.mouse.down();
  await page.mouse.move(640, 60);
  await page.mouse.up();
  await expect(list(page, 'layout')).toBeHidden();
  await page.locator('label[for="layout-select"]').click();
  await page.waitForTimeout(300);
  await expect(list(page, 'layout')).toBeHidden();
  await expect(select(page, 'layout')).toBeFocused();
});

test('mit der Tastatur geöffnet: an der Auswahl mit Hinweis (am Feld) bleibt der Kasten verborgen, auch gleich nach Enter', async ({ page }) => {
  const field = page.locator('.field:has(#layout-select)');
  await field.evaluate((el) => { el.dataset.i18nHint = 'ui.diceHint'; });
  await select(page, 'pattern').focus();
  await page.keyboard.press('Tab'); // der Würfel
  await page.keyboard.press('Tab'); // das Schloss der Aufteilung
  await page.keyboard.press('Tab'); // die Aufteilung: mit der Tastatur erreicht, der Fokus zeigt den Hinweis sofort (eine Umschalttaste allein gilt Chromium nicht als Tastatur)
  await expect(select(page, 'layout')).toBeFocused();
  await expect(tip(page)).toBeVisible({ timeout: 300 });
  await page.keyboard.press('Enter');
  await expect(list(page, 'layout')).toBeVisible();
  await expect(select(page, 'layout')).toHaveAttribute('aria-expanded', 'true'); // sofort gesetzt, nicht erst mit dem Ereignis toggle
  await page.waitForTimeout(900);
  await expect(tip(page)).toBeHidden();
  await page.keyboard.press('Escape');
  await expect(list(page, 'layout')).toBeHidden();
  await expect(select(page, 'layout')).toHaveAttribute('aria-expanded', 'false');
});

test('ein Hinweis ohne Text zeigt sich nicht (kein roher Schlüssel)', async ({ page }) => {
  const field = page.locator('.field:has(#ending-select)');
  await field.evaluate((el) => { el.dataset.i18nHint = 'ui.doesNotExist'; });
  await field.locator('.lcd-select').hover();
  await page.waitForTimeout(900);
  await expect(tip(page)).toBeHidden();
});

test('bei laufender Wiedergabe bleibt die offene Liste über drei Schläge offen und an ihrem Ort', async ({ page }) => {
  await page.locator('#tuning-tempo').fill('200');
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  await open(page, 'layout');
  const where = () => list(page, 'layout').evaluate((el) => { el.dataset.mark = 'da'; return el.getBoundingClientRect().toJSON(); });
  const first = await where();
  await page.waitForTimeout(1200); // 200 bpm: ein Schlag dauert 0,3 s
  await expect(list(page, 'layout')).toBeVisible();
  await expect(list(page, 'layout')).toHaveAttribute('data-mark', 'da');
  expect(await where()).toEqual(first);
  await expect(list(page, 'layout').locator('.lcd-list-option')).toHaveCount(9);
  await page.keyboard.press('Escape');
  await page.locator('#play-go').click();
});
