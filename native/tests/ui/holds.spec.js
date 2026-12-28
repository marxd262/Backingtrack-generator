// Schlösser an den Feldern der Folge, „Freigeben“ und die Akkordfarbe als Auswahl (Modul „Folge“ im Rack; hold.js, progression-code.js,
// progression-editor.js, chord-color.js). Die Regeln stehen in der Sitzung (toggleHold, releaseHolds, die Würfel; native/PROTOKOLL.md Abschnitt 3);
// gelesen wird, wenn die Seite die Antworten auf ihre Aktionen zeigt. Ausgang jedes Tests: Feintuning offen, Zahl 1 in a-Moll, Dreiklänge, nichts gehalten.
import { test, expect, answered, chooseLanguage, fromSession } from './fixture.js';
import { deleteChord } from './chord-helpers.js';
import de from '../../app/ui/i18n/de.js';
import en from '../../app/ui/i18n/en.js';

const RAW_KEY = /^(ui|hint|tag|style|err|layer|scale|mode|category|view|group|timbre|chord|chordGroup|chordColor|groove|meter|mod|layout|ending|spice|block|richness|why)\.[A-Za-z.]+$/;
const FIELDS = ['pattern', 'layout', 'ending', 'spice', 'color', 'chords'];
const NAMES = { pattern: 'Muster', layout: 'Aufteilung', ending: 'Schluss', spice: 'Würze', color: 'Akkordfarbe', chords: 'Akkorde' };
const COLORS = ['triads', 'sevenths', 'extended', 'power', 'blues', 'groove', 'jazz7', 'jazz'];

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
});

const send = (page, action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
const lock = (page, field) => page.locator(`#mod-progression .hold[data-hold="${field}"]`);
const select = (page, id) => page.locator(`#${id}-select`);
const chips = (page) => page.locator('#progression .chip');
const tip = (page) => page.locator('#hint-tip');
const progression = async (page) => { await answered(page); return (await fromSession(page, 'state')).progressions[0]; };
const bars = async (page) => { await answered(page); return (await fromSession(page, 'state')).track.bars; };
/** Der Ausgang: Zahl 1 (Am Am Dm E), Dreiklänge, nichts gehalten. */
async function start(page) {
  await page.locator('#tune-btn').click();
  await expect(page.locator('#rack')).toBeVisible();
  for (const action of [{ action: 'setChordColor', color: 'triads' }, { action: 'enterProgressionCode', text: '1' }, { action: 'releaseHolds' }]) await send(page, action);
  await answered(page);
  await expect(page.locator('#progression-code')).toHaveValue('1.0.0.0');
}
const pressed = async (page) => Object.fromEntries(await Promise.all(FIELDS.map(async (f) => [f, await lock(page, f).getAttribute('aria-pressed')])));
const allOff = Object.fromEntries(FIELDS.map((f) => [f, 'false']));

test('jedes der sechs Felder hat hinter seinem Namen ein Schloss: aus, „<Feld> halten“, Hinweis „Frei“', async ({ page }) => {
  await start(page);
  expect(await pressed(page)).toEqual(allOff);
  for (const field of FIELDS) {
    const button = lock(page, field);
    await expect(button, field).toHaveCount(1);
    await expect(button, field).toHaveAttribute('aria-label', `${NAMES[field]} halten`);
    await expect(button, field).toHaveAttribute('data-i18n-hint', 'hint.holdOff');
    await expect(button, field).toHaveAttribute('aria-description', de['hint.holdOff']);
    // es steht hinter dem Namen seines Felds, in derselben Zeile
    if (field !== 'chords') {
      const same = await button.evaluate((el) => { const row = el.closest('.lbl-row'); return Boolean(row?.querySelector('label.lbl')) && row.querySelector('.hold') === el; });
      expect(same, field).toBe(true);
    }
  }
  await lock(page, 'layout').hover();
  await expect(tip(page)).toHaveText(de['hint.holdOff']);
});

test('„Aufteilung“ auf „breit“ wählen hält sie, die anderen bleiben frei; die Zahl ist 1.1.0.0', async ({ page }) => {
  await start(page);
  await select(page, 'layout').selectOption({ label: 'breit' });
  await answered(page);
  await expect(page.locator('#progression-code')).toHaveValue('1.1.0.0');
  expect(await pressed(page)).toEqual({ ...allOff, layout: 'true' });
  await expect(lock(page, 'layout')).toHaveAttribute('data-i18n-hint', 'hint.holdOn');
  await expect(lock(page, 'layout')).toHaveAttribute('aria-description', de['hint.holdOn']);
  await expect(lock(page, 'pattern')).toHaveAttribute('data-i18n-hint', 'hint.holdOff');
  await lock(page, 'layout').hover();
  await expect(tip(page)).toHaveText(de['hint.holdOn']);
});

test('zwanzigmal gewürfelt: die gehaltene Aufteilung bleibt „breit“, das Muster wechselt', async ({ page }) => {
  await start(page);
  await select(page, 'layout').selectOption({ label: 'breit' });
  await answered(page);
  const patterns = new Set();
  for (let i = 0; i < 20; i++) {
    await page.locator('#roll-progression').click();
    await answered(page);
    const { code, held } = await progression(page);
    expect(code[1], `Wurf ${i + 1}`).toBe(1);
    expect(held.layout).toBe(true);
    patterns.add(code[0]);
  }
  expect(patterns.size).toBeGreaterThan(1);
  await expect(select(page, 'layout')).toHaveValue('1');
});

test('ein Klick auf das Schloss des Musters hält es, ohne dass sich Zahl oder Takte ändern; ein zweiter gibt es frei', async ({ page }) => {
  await start(page);
  const before = { code: await progression(page), bars: await bars(page) };
  await lock(page, 'pattern').click();
  await answered(page);
  expect(await pressed(page)).toEqual({ ...allOff, pattern: 'true' });
  expect((await progression(page)).held.pattern).toBe(true);
  expect((await progression(page)).code).toEqual(before.code.code);
  expect(await bars(page)).toEqual(before.bars);
  await lock(page, 'pattern').click();
  await answered(page);
  expect(await pressed(page)).toEqual(allOff);
  expect((await progression(page)).code).toEqual(before.code.code);
  expect(await bars(page)).toEqual(before.bars);
});

test('alle vier Stellen gehalten, Würfel: „Alles gehalten“ in der Meldung', async ({ page }) => {
  await start(page);
  await send(page, { action: 'enterProgressionCode', text: '1' });
  await answered(page);
  expect(await pressed(page)).toEqual({ ...allOff, pattern: 'true', layout: 'true', ending: 'true', spice: 'true' });
  await page.locator('#roll-progression').click();
  await answered(page);
  await expect(page.locator('#tuning-message')).toHaveText(de['ui.allHeld']);
  expect((await progression(page)).code).toEqual([1, 0, 0, 0]);
});

test('im Fokus ist das Rack verborgen: der Würfel der Kopfleiste sagt „Alles gehalten“ in ihrer Meldung; im Zustand Einstellen nur der Baustein', async ({ page }) => {
  await start(page);
  await send(page, { action: 'enterProgressionCode', text: '1' }); // hält alle Stellen und die Anzahl
  await page.locator('#mode-switch').click();
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'focus');
  await expect(page.locator('#rack')).toBeHidden();
  await page.locator('#play-code-roll').click();
  await answered(page);
  await expect(page.locator('#play-message')).toHaveText(de['ui.allHeld']);
  await expect(page.locator('#play-message')).toBeVisible();
  await page.locator('#mode-switch').click();
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'setup');
  await expect(page.locator('#tuning-message')).toHaveText(de['ui.allHeld']);
  await expect(page.locator('#play-message')).toHaveText('');
});

test('Startseite: „andere Folge“ mit allem gehalten und ein Wechsel der Skalenart mit gehaltenem Muster sagen es in der Meldung der Startseite, auch ein zweites Mal', async ({ page }) => {
  await expect(page.locator('#start')).toBeVisible();
  const message = page.locator('#message');
  await send(page, { action: 'enterProgressionCode', text: '1' });
  await answered(page);
  await page.locator('#new-progression').click();
  await answered(page);
  await expect(message).toHaveText(de['ui.allHeld']);
  // dieselbe Meldung noch einmal: die Zeile steht kurz leer und trägt sie dann wieder, damit die Live-Region sie wieder ansagt
  await message.evaluate((el) => { window.__texts = []; new MutationObserver(() => window.__texts.push(el.textContent)).observe(el, { childList: true, characterData: true, subtree: true }); });
  await page.locator('#new-progression').click();
  await answered(page);
  await expect.poll(() => page.evaluate(() => window.__texts)).toEqual(['', de['ui.allHeld']]);
  // eine andere Skalenart bei gehaltenem Muster
  await send(page, { action: 'setScale', scale: 'minor', from: 'play' });
  await send(page, { action: 'releaseHolds' });
  await send(page, { action: 'toggleHold', field: 'pattern' });
  await answered(page);
  await page.locator('#key-btn').click();
  await page.locator('#scale-chips [data-scale="major"]').click();
  await page.keyboard.press('Escape');
  await answered(page);
  await expect(message).toHaveText(de['ui.modeRerolled']);
});

test('ein entfernter Akkord hält die Akkorde; Aufteilung, Schluss und Würze sind gesperrt wie heute, das Muster nicht', async ({ page }) => {
  await start(page);
  await expect(chips(page)).toHaveCount(4);
  await deleteChord(page, chips(page).first());
  await answered(page);
  await expect(chips(page)).toHaveCount(3);
  expect(await pressed(page)).toEqual({ ...allOff, chords: 'true' });
  for (const id of ['layout', 'ending', 'spice']) await expect(select(page, id), id).toBeDisabled();
  await expect(select(page, 'pattern')).toBeEnabled();
  // die Farbe ist frei, aber gehaltene Akkorde lassen sie stehen: ihr Schloss sagt es
  await expect(lock(page, 'color')).toHaveAttribute('data-i18n-hint', 'hint.holdColorWaits');
});

test('„Freigeben“ ist ohne Gehaltenes gesperrt; mit Gehaltenem löst ein Klick alle Schlösser, Zahl, Takte und Akkordfarbe bleiben', async ({ page }) => {
  await start(page);
  const release = page.locator('#release-holds');
  await expect(release).toHaveText('Freigeben');
  await expect(release).toBeDisabled();
  await expect(release).toHaveAttribute('aria-description', de['hint.releaseNone']); // gesperrt sagt der Hinweis, warum
  await select(page, 'layout').selectOption({ label: 'breit' });
  await lock(page, 'pattern').click();
  await page.locator('#color-select').selectOption('sevenths');
  await answered(page);
  const held = await pressed(page);
  expect(Object.values(held).filter((v) => v === 'true').length).toBeGreaterThanOrEqual(3);
  await expect(release).toBeEnabled();
  await expect(release).toHaveAttribute('data-i18n-hint', 'hint.release');
  const before = { state: await progression(page), bars: await bars(page), color: (await fromSession(page, 'state')).chordColor };
  await release.click();
  await answered(page);
  expect(await pressed(page)).toEqual(allOff);
  await expect(release).toBeDisabled();
  expect((await progression(page)).code).toEqual(before.state.code);
  expect(await bars(page)).toEqual(before.bars);
  expect((await fromSession(page, 'state')).chordColor).toBe(before.color);
  await expect(page.locator('#color-select')).toHaveValue('sevenths');
});

test('Akkordfarbe: eine Auswahl mit acht Einträgen, ihre Liste erklärt jeden; eine Wahl färbt die Takte um und hält die Farbe, ein Stilwechsel lässt sie', async ({ page }) => {
  await start(page);
  const colorSelect = page.locator('#color-select');
  expect(await colorSelect.locator('option').evaluateAll((os) => os.map((o) => o.value))).toEqual(COLORS);
  expect(await colorSelect.locator('option').allTextContents()).toEqual(COLORS.map((id) => de[`chordColor.${id}`]));
  await expect(page.locator('#chord-color button.chip')).toHaveCount(0); // die Tasten sind weg
  // die Liste: je Eintrag Name und Erklärung
  await colorSelect.click();
  const list = page.locator('.lcd-select:has(#color-select) .lcd-list');
  await expect(list).toBeVisible();
  expect(await list.locator('.lcd-list-name').allTextContents()).toEqual(COLORS.map((id) => de[`chordColor.${id}`]));
  expect(await list.locator('.lcd-list-text').allTextContents()).toEqual(COLORS.map((id) => de[`chordColor.${id}.hint`]));
  await page.keyboard.press('Escape');
  await expect(list).toBeHidden();
  // eine Wahl: Am wird Am7, die Farbe ist gehalten
  expect(await chips(page).allTextContents()).toEqual(expect.arrayContaining([expect.stringMatching(/^Am/)]));
  await colorSelect.selectOption('sevenths');
  await answered(page);
  await expect(chips(page).first()).toHaveText(/^Am7/);
  expect((await fromSession(page, 'state')).chordColorFromStyle).toBe(false);
  await expect(lock(page, 'color')).toHaveAttribute('aria-pressed', 'true');
  // ein Stilwechsel: die Farbe steht noch
  await send(page, { action: 'setStyle', style: 'rock', from: 'play' });
  await answered(page);
  expect((await fromSession(page, 'state')).chordColor).toBe('sevenths');
  await expect(colorSelect).toHaveValue('sevenths');
  await expect(lock(page, 'color')).toHaveAttribute('aria-pressed', 'true');
  // die freien Felder würfelt der Stil neu (Würze „sus2 zu Hause“ gibt Asus2); die Akkorde sind weiter Septakkorde
  expect((await chips(page).allTextContents()).every((name) => /7|m7b5|sus2/.test(name))).toBe(true);
});

test('ein Schloss, das nicht greift: Zahl 6.0.2, danach 3/4: die Auswahl „Schluss“ trägt void, ihr Schloss ist an', async ({ page }) => {
  await start(page);
  await send(page, { action: 'enterProgressionCode', text: '6.0.2' });
  await answered(page);
  const ending = page.locator('.lcd-select:has(#ending-select)');
  await expect(ending).not.toHaveClass(/void/);
  await expect(lock(page, 'ending')).toHaveAttribute('aria-pressed', 'true');
  await send(page, { action: 'setMeter', meter: '3/4' });
  await answered(page);
  await expect(ending).toHaveClass(/void/);
  await expect(lock(page, 'ending')).toHaveAttribute('aria-pressed', 'true');
  await expect(select(page, 'ending')).toHaveValue('2');
});

test('Tastatur: jedes Schloss ist mit Tab erreichbar, Leertaste und Enter schalten es, der Fokus bleibt; Trefferfläche mindestens 24 × 24 px', async ({ page }) => {
  await start(page);
  await page.locator('#key-select').focus();
  const locks = [...FIELDS, 'count']; // dazu das Schloss der Anzahl neben der Akkordfarbe
  const seen = new Set();
  for (let i = 0; i < 80 && seen.size < locks.length; i++) {
    await page.keyboard.press('Tab');
    const field = await page.evaluate(() => document.activeElement?.closest('.hold')?.dataset.hold);
    if (field) seen.add(field);
  }
  expect([...seen].sort()).toEqual([...locks].sort());
  for (const field of locks) {
    const button = lock(page, field);
    // die Trefferfläche zuerst, ohne Fokus: mit ihm stünde der Hinweis (mit seinem Rand) über der Taste
    await page.evaluate(() => document.activeElement?.blur());
    await expect(tip(page)).toBeHidden();
    await button.evaluate((el) => el.scrollIntoView({ block: 'center' })); // mitten im Bild: der Rand des Racks schneidet die Trefferfläche nicht an
    const box = await button.boundingBox();
    // die Ecken eines Quadrats von 24 px um die Mitte: die Fläche reicht von -12 bis unter +12 (eine Breite über 23,99 px ist in den 1/64 px des Layouts 24)
    const corners = await button.evaluate((el, [x, y]) => [[-12, -12], [11.99, -12], [-12, 11.99], [11.99, 11.99]].map(([dx, dy]) => document.elementFromPoint(x + dx, y + dy) === el), [box.x + box.width / 2, box.y + box.height / 2]);
    expect(corners, `${field}: Trefferfläche 24 × 24 px`).toEqual([true, true, true, true]);
    await button.focus();
    for (const key of ['Space', 'Enter']) {
      const before = await button.getAttribute('aria-pressed');
      await page.keyboard.press(key);
      await answered(page);
      await expect(button, `${field} ${key}`).toHaveAttribute('aria-pressed', before === 'true' ? 'false' : 'true');
      await expect(button, `${field} ${key} Fokus`).toBeFocused();
    }
  }
});

for (const [width, height] of [[1600, 960], [1280, 960]]) {
  test(`${width} px: acht Chips stehen in einer Zeile, „+“ als neuntes Feld in der zweiten; kein Baustein des Racks scrollt in sich, mit acht und mit zwölf Takten`, async ({ page }) => {
    await page.setViewportSize({ width, height });
    await start(page);
    await send(page, { action: 'enterProgressionCode', text: '1.1' });
    await answered(page);
    await expect(chips(page)).toHaveCount(8);
    const tops = await chips(page).evaluateAll((els) => els.map((el) => Math.round(el.getBoundingClientRect().top)));
    expect(new Set(tops).size, 'eine Zeile').toBe(1);
    expect(await page.locator('#add-btn').evaluate((el) => Math.round(el.getBoundingClientRect().top))).toBeGreaterThan(tops[0]);
    const inside = () => page.locator('#rack .module').evaluateAll((els) => els.map((el) => ({ id: el.id, y: el.scrollHeight - el.clientHeight, x: el.scrollWidth - el.clientWidth })).filter((m) => m.y > 0 || m.x > 0));
    expect(await inside(), 'acht Takte').toEqual([]);
    await send(page, { action: 'setStyle', style: 'blues', from: 'play' });
    await answered(page);
    for (let i = await chips(page).count(); i < 12; i++) await send(page, { action: 'addChord', root: 'A', quality: 'min' });
    await answered(page);
    await expect(chips(page)).toHaveCount(12);
    expect(await inside(), 'zwölf Takte').toEqual([]);
  });
}

test('360 px: kein waagerechtes Scrollen, die Felder der Folge (vier je Zeile) bleiben im Fenster und mindestens 44 px groß, Schlösser bleiben bedienbar', async ({ page }) => {
  await page.setViewportSize({ width: 360, height: 800 });
  await start(page);
  await send(page, { action: 'enterProgressionCode', text: '1.1' });
  await answered(page);
  expect(await page.evaluate(() => document.documentElement.scrollWidth)).toBeLessThanOrEqual(360);
  expect(await page.locator('#mod-progression').evaluate((el) => el.scrollWidth - el.clientWidth)).toBeLessThanOrEqual(0);
  for (const box of await Promise.all([...(await chips(page).elementHandles()), ...(await page.locator('#add-btn').elementHandles())].map((h) => h.boundingBox()))) {
    expect(box.x + box.width).toBeLessThanOrEqual(360);
    expect(box.width, 'untereinander vier Felder je Zeile, mindestens 44 px breit').toBeGreaterThanOrEqual(44);
    expect(box.height).toBeGreaterThanOrEqual(44);
  }
  for (const field of FIELDS) {
    await lock(page, field).scrollIntoViewIfNeeded();
    const box = await lock(page, field).boundingBox();
    expect(box.x + box.width, field).toBeLessThanOrEqual(360);
  }
});

test('bei laufender Wiedergabe bleibt ein sichtbarer Hinweis an einem Schloss über drei Schläge stehen', async ({ page }) => {
  await start(page);
  await page.locator('#tuning-tempo').fill('200');
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  await lock(page, 'pattern').scrollIntoViewIfNeeded();
  await lock(page, 'pattern').hover();
  await expect(tip(page)).toBeVisible();
  await tip(page).evaluate((el) => { el.dataset.mark = 'da'; });
  await page.waitForTimeout(1200); // 200 bpm: ein Schlag dauert 0,3 s
  await expect(tip(page)).toBeVisible();
  await expect(tip(page)).toHaveAttribute('data-mark', 'da');
  await expect(tip(page)).toHaveText(de['hint.holdOff']);
  await page.locator('#play-go').click();
});

test('Englisch: kein Text des Bausteins ist ein roher Schlüssel, die Schlösser und die Liste der Farben sind übersetzt', async ({ page }) => {
  await start(page);
  await chooseLanguage(page, 'en');
  await expect(page.locator('#release-holds')).toHaveText(en['ui.release']);
  await expect(lock(page, 'color')).toHaveAttribute('aria-label', 'Hold Chord colour');
  await expect(lock(page, 'pattern')).toHaveAttribute('aria-description', en['hint.holdOff']);
  expect(await page.locator('#color-select option').allTextContents()).toEqual(COLORS.map((id) => en[`chordColor.${id}`]));
  await page.locator('#color-select').click();
  const list = page.locator('.lcd-select:has(#color-select) .lcd-list');
  expect(await list.locator('.lcd-list-text').allTextContents()).toEqual(COLORS.map((id) => en[`chordColor.${id}.hint`]));
  await page.keyboard.press('Escape');
  const texts = await page.locator('#mod-progression').evaluate((root) => [...root.querySelectorAll('*')].flatMap((el) => [
    ...[...el.childNodes].filter((n) => n.nodeType === 3).map((n) => n.textContent), el.getAttribute('aria-label'), el.getAttribute('aria-description'), el.getAttribute('title'),
  ]).filter(Boolean).map((s) => s.trim()));
  for (const text of texts) expect(RAW_KEY.test(text), text).toBe(false);
  await send(page, { action: 'toggleHold', field: 'ending' });
  await answered(page);
  await expect(lock(page, 'ending')).toHaveAttribute('aria-description', en['hint.holdOn']);
});
