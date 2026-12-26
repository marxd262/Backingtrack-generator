// Streifen der Songform und Einstellungen des gewählten Teils auf der Spielseite (echte Seite der App).
// Portiert aus tests/e2e/form-strip.spec.js: die App lädt ihre Seite; den Zustand liest der Test aus state() der Sitzung, wenn die Seite die
// Antworten auf ihre Aktionen zeigt; eine Form, die die Web-App in ihren Zustand schrieb, bringt hier ein Profil mit dem Teil Songform, das die
// Seite aufnimmt und lädt (ihre Tür); AudioContexts und Instrumentensätze zählt count-helpers.js; die Sprache wählt die Leiste der App.
// Ausgelassen (die Sitzung hält nie eine Form, die keine ist: kein Weg führt sie zur Seite; docs/archiv/native/UEBERGABE-bis-2026-12-03.md, Abschnitt „Oberflächen-Tests gegen
// die App (Task 33)“, „Ausgelassene Tests“): „defekte Form im
// Zustand …“ und „Neu würfeln bei defekter Form …“; von „Fokus: …“ der letzte Schritt, der die Einstellungen mit einer defekten Form verschwinden ließ.
import { test, expect, answered, chooseLanguage, fromSession, settled } from './fixture.js';
import { recordPositions, positionsSince, shownBar, expectContinuous, sets, contexts, countContexts } from './count-helpers.js';
import { oneProgression } from './chord-helpers.js';
import { verseChorus } from './progression-helpers.js';
import de from '../../app/ui/i18n/de.js';
import en from '../../app/ui/i18n/en.js';

const RAW_KEY = /\b(ui|form|group)\.[A-Za-z.]+\b/;
const BAR_TIMEOUT = 10_000;

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await countContexts(page);
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.locator('#tune-btn').click();
  await expect(page.locator('#play')).toBeVisible();
  await expect(page.locator('#rack')).toBeVisible(); // Feintuning öffnet den Zustand Einstellen
});

const strip = (page) => page.locator('#form-strip');
const parts = (page) => page.locator('#form-strip [role="option"]');
const position = (page) => page.locator('#play-position');
// Zustand der Sitzung, wenn die Seite die Antworten auf ihre Aktionen zeigt (die Web-App las ihr eigenes Modul, das sofort galt)
const state = async (page) => { await answered(page); return fromSession(page, 'state'); };
const form = async (page) => (await state(page)).track.form ?? null;
const trackLength = async (page) => (await state(page)).track.length;
const sum = (f) => f.sections.reduce((s, x) => s + x.bars, 0);
const types = (f) => f.sections.map((s) => s.type);
// Form setzen (Teile als [Typ, Takte, Zusatz]): die Web-App schrieb sie in ihren Zustand (Vorlage Pop, nicht Auto, die Regler wie sie stehen);
// hier ist es ein Profil nur mit dem Teil Songform, das die Seite über ihre Tür aufnimmt und lädt (importProfile, loadProfile).
// shortcut: die Zielgröße folgt dabei der Länge (die nächste aus TARGET_SIZES, writeSession), wo die Web-App 96 setzte; kein Test hier liest sie,
// ein Würfeln würfelt für sie, upgrade: wenn ein Test die Zielgröße 96 neben einer gesetzten Form braucht (setFormTarget würfelt die Form neu;
// eine Aktion, die nur die Zielgröße setzt, hat die Sitzung nicht)
async function setForm(page, list) {
  await page.evaluate(async (items) => {
    const { session, send } = await import('./session.js');
    const sections = items.map(([type, bars, extra]) => ({ type, bars, ...extra }));
    const form = { template: 'pop', auto: false, feel: { ...session.state.formFeel }, sections };
    const text = JSON.stringify({ format: 'backingtrack-profile', version: 2, name: 'Form', parts: { form: { form } } });
    await send({ action: 'profileSelect', key: 'session' }); // aufnehmen geht bei der Sitzung (das zuletzt aufgenommene Profil ist gewählt)
    await send({ action: 'importProfile', from: 'text', text, ids: [crypto.randomUUID()] });
    await send({ action: 'loadProfile' }); // das aufgenommene Profil ist gewählt
  }, list);
  await answered(page);
}
const FORM96 = [['intro', 4], ['verse', 12], ['build', 8], ['chorus', 16], ['verse', 16], ['break', 8], ['chorus', 24], ['outro', 8]];
const pick = async (page, i) => { await parts(page).nth(i).click(); await answered(page); };
const setVariant = async (page, n) => {
  await page.evaluate((seed) => {
    const input = document.getElementById('variant');
    input.value = String(seed);
    input.dispatchEvent(new Event('change', { bubbles: true }));
  }, n);
  await answered(page);
};
const slider = (page, id) => page.locator(`#${id}`);
// eine Taste, ein Klick oder eine Auswahl, die eine Aktion schickt, und die Antwort darauf
const acted = async (page, done) => { await done; await answered(page); };

test('Streifen zeigt die Teile der Form der Reihe nach, Breite proportional zu den Takten, Höhe nach Pegel, Farbe nach Typ', async ({ page }) => {
  await setForm(page, FORM96);
  await expect(strip(page)).toBeVisible();
  await expect(parts(page)).toHaveCount(8);
  expect(await parts(page).locator('.form-part-name').allTextContents()).toEqual(['Intro', 'Strophe', 'Aufbau', 'Refrain', 'Strophe', 'Break', 'Refrain', 'Outro']);
  expect(await parts(page).locator('.form-part-bars').allTextContents()).toEqual(['4', '12', '8', '16', '16', '8', '24', '8']);
  const boxes = await parts(page).evaluateAll((els) => els.map((el) => { const r = el.getBoundingClientRect(); return { x: r.x, w: r.width, h: r.height }; }));
  const total = boxes.reduce((s, b) => s + b.w, 0);
  const bars = [4, 12, 8, 16, 16, 8, 24, 8];
  boxes.forEach((b, i) => expect(Math.abs(b.w - (bars[i] / 96) * total), `Teil ${i}`).toBeLessThanOrEqual(2));
  // lückenlos nebeneinander in Reihenfolge
  for (let i = 1; i < boxes.length; i++) expect(Math.abs(boxes[i].x - (boxes[i - 1].x + boxes[i - 1].w))).toBeLessThanOrEqual(2);
  // Refrain am höchsten (0 dB), Break, Intro niedriger
  expect(boxes[3].h).toBeGreaterThan(boxes[1].h);
  expect(boxes[1].h).toBeGreaterThan(boxes[5].h);
  expect(boxes[1].h).toBeGreaterThan(boxes[0].h);
  // Farbe nach Typ: Refrain, Strophe, Aufbau, Break, Intro, Outro verschieden
  const colors = await parts(page).evaluateAll((els) => els.map((el) => getComputedStyle(el).backgroundColor));
  expect(new Set([colors[0], colors[1], colors[2], colors[3], colors[5], colors[7]]).size).toBe(6);
  expect(colors[1]).toBe(colors[4]);
});

test('Streifen liegt auf derselben Takt-Achse wie die Leinwand der Spuren (linke und rechte Kante)', async ({ page }) => {
  await setForm(page, FORM96);
  const edges = await page.evaluate(() => {
    const e = (sel) => { const r = document.querySelector(sel).getBoundingClientRect(); return { left: r.left, right: r.right }; };
    const first = document.querySelector('#form-strip [role="option"]').getBoundingClientRect();
    const last = document.querySelector('#form-strip [role="option"]:last-child').getBoundingClientRect();
    return { strip: e('#form-strip'), canvas: e('#lanes'), first: first.left, last: last.right };
  });
  expect(Math.abs(edges.strip.left - edges.canvas.left)).toBeLessThanOrEqual(1);
  expect(Math.abs(edges.strip.right - edges.canvas.right)).toBeLessThanOrEqual(1);
  expect(Math.abs(edges.first - edges.canvas.left)).toBeLessThanOrEqual(1);
  expect(Math.abs(edges.last - edges.canvas.right)).toBeLessThanOrEqual(1);
});

test('Streifen ist eine Listbox: Optionen, genau eine ausgewählt und im Tab-Stopp (roving tabindex), Beschriftung nennt Name, Takte, Bereich', async ({ page }) => {
  await setForm(page, FORM96);
  await oneProgression(page); // der Start würfelt eine oder zwei Folgen; bei zwei nennt der Name des Refrains seine Folge B
  await expect(strip(page)).toHaveAttribute('role', 'listbox');
  await expect(strip(page)).toHaveAttribute('aria-label', 'Teile des Songs');
  expect(await parts(page).evaluateAll((els) => els.map((el) => el.getAttribute('aria-selected')))).toEqual(['true', ...Array(7).fill('false')]);
  expect(await parts(page).evaluateAll((els) => els.map((el) => el.tabIndex))).toEqual([0, ...Array(7).fill(-1)]);
  await expect(parts(page).nth(3)).toHaveAttribute('aria-label', 'Refrain, 16 Takte, Takte 25 bis 40');
  await expect(page.getByRole('option', { name: 'Intro, 4 Takte, Takte 1 bis 4' })).toHaveCount(1);
});

test('Tastatur: Pfeile, Pos1, Ende wählen den Teil, Enter und Leertaste wählen den fokussierten, Tab führt zu den Einstellungen', async ({ page }) => {
  await setForm(page, FORM96);
  const selected = async () => { await answered(page); return parts(page).evaluateAll((els) => els.findIndex((el) => el.getAttribute('aria-selected') === 'true')); };
  await parts(page).nth(0).focus();
  await page.keyboard.press('ArrowRight');
  expect(await selected()).toBe(1);
  await expect(parts(page).nth(1)).toBeFocused();
  await expect(page.locator('#part-chip')).toHaveAttribute('title', 'Strophe, Takte 5 bis 16');
  await page.keyboard.press('End');
  expect(await selected()).toBe(7);
  await page.keyboard.press('ArrowRight'); // am Ende bleibt es
  expect(await selected()).toBe(7);
  await page.keyboard.press('ArrowLeft');
  expect(await selected()).toBe(6);
  await page.keyboard.press('Home');
  expect(await selected()).toBe(0);
  await parts(page).nth(4).focus(); // programmatisch fokussiert, nicht gewählt
  expect(await selected()).toBe(0);
  await page.keyboard.press('Enter');
  expect(await selected()).toBe(4);
  await parts(page).nth(5).focus();
  await page.keyboard.press(' ');
  expect(await selected()).toBe(5);
  await expect(page.locator('#part-chip')).toHaveAttribute('title', 'Break, Takte 57 bis 64');
  // nach dem Streifen die Wellenform (der Cursor), dann die Einstellungen (die Spurnamen sind nur Anzeige, die Tasten ‹ › am Display keine Tab-Halte)
  await page.keyboard.press('Tab');
  await expect(page.locator('#wave')).toBeFocused();
  await page.keyboard.press('Tab');
  await expect(page.locator('#part-type')).toBeFocused();
  await page.keyboard.press('Tab');
  await expect(page.locator('#part-shorter')).toBeFocused();
});

test('Auswahl per Klick hebt den Teil hervor und zeigt dessen Einstellungen', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 3);
  await expect(parts(page).nth(3)).toHaveAttribute('aria-selected', 'true');
  await expect(parts(page).nth(3)).toHaveCSS('outline-style', 'solid');
  await expect(parts(page).nth(0)).toHaveCSS('outline-style', 'none');
  await expect(page.locator('#part-type')).toHaveValue('chorus');
  await expect(page.locator('#part-len-out')).toHaveText('16 Takte');
  await expect(page.locator('#part-crash')).toHaveAttribute('aria-pressed', 'true'); // Refrain: Crash als Standard
  await pick(page, 1);
  await expect(page.locator('#part-crash')).toHaveAttribute('aria-pressed', 'false');
  expect((await form(page)).sections.every((s) => !s.locked), 'Auswahl allein sperrt nichts').toBe(true);
});

// Zwei Folgen (die Zahl 1-6 hält auch ihre Anzahl) und eine Form aus Strophe (A) und Refrain (B) zu je acht Takten, beide Teile gesperrt
async function twoProgressions(page) {
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'enterProgressionCode', text: '1-6' }));
  await verseChorus(page);
}
const partProg = (page) => page.locator('#part-prog');
const blocks = async (page) => (await answered(page), (await fromSession(page, 'derived')).form.blocks);

test('Folge am Teil: bei zwei Folgen trägt jeder Teil den Buchstaben seiner Folge und nennt sie im Namen für Vorleser, bei einer keinen', async ({ page }) => {
  await twoProgressions(page);
  const letters = parts(page).locator('.part-letter');
  await expect(letters).toHaveText(['A', 'B']);
  await expect(parts(page).nth(0)).toHaveAttribute('aria-label', new RegExp(de['ui.progressionLetter'].replace('{letter}', 'A')));
  await expect(parts(page).nth(1)).toHaveAttribute('aria-label', new RegExp(`${de['ui.progressionLetter'].replace('{letter}', 'B')}, ${de['form.locked']}$`));
  await expect(parts(page).nth(1)).toHaveAttribute('title', await parts(page).nth(1).getAttribute('aria-label'));
  // der Buchstabe sitzt oben links im Teil
  const box = await parts(page).nth(1).evaluate((el) => {
    const r = (e) => e.getBoundingClientRect().toJSON();
    return { part: r(el), letter: r(el.querySelector('.part-letter')) };
  });
  expect(box.letter.left).toBeGreaterThanOrEqual(box.part.left);
  expect(box.letter.top).toBeGreaterThanOrEqual(box.part.top);
  expect(box.letter.right).toBeLessThan(box.part.left + box.part.width / 2);
  await oneProgression(page);
  await expect(parts(page).locator('.part-letter:visible')).toHaveCount(0);
  for (let i = 0; i < 2; i++) expect(await parts(page).nth(i).getAttribute('aria-label')).not.toContain(de['ui.progressionLetter'].replace('{letter}', ''));
});

for (const width of [1280, 1600]) {
  test(`Buchstabe am Teil (${width} px): deckt weder den Namen noch die Takte, bei gewähltem und nicht gewähltem Teil, auch bei einem Teil mit 2 Takten`, async ({ page }) => {
    await page.setViewportSize({ width, height: 900 });
    await setForm(page, [['intro', 4], ['verse', 16], ['chorus', 2], ['verse', 16], ['outro', 2]]);
    await page.evaluate(async () => (await import('./session.js')).send({ action: 'enterProgressionCode', text: '1-6' })); // zwei Folgen: der Refrain spielt B
    await answered(page);
    await expect(parts(page).locator('.part-letter')).toHaveText(['A', 'A', 'B', 'A', 'A']);
    const height = () => page.evaluate(() => ({ strip: document.getElementById('form-strip').getBoundingClientRect().height, page: document.documentElement.scrollHeight, wide: document.documentElement.scrollWidth - document.documentElement.clientWidth }));
    const before = await height();
    for (let i = 0; i < 5; i++) {
      await pick(page, i);
      const boxes = await parts(page).evaluateAll((els) => els.map((el) => {
        const r = (e) => e.getBoundingClientRect();
        const l = r(el.querySelector('.part-letter'));
        return ['.form-part-name', '.form-part-bars'].map((sel) => {
          const b = r(el.querySelector(sel));
          return { sel, hit: l.left < b.right && b.left < l.right && l.top < b.bottom && b.top < l.bottom, letter: l.width };
        });
      }));
      boxes.forEach((row, k) => row.forEach((b) => expect(b.hit, `Teil ${k} (gewählt ${i}): Buchstabe auf ${b.sel}`).toBe(false)));
    }
    // der Streifen wird nicht höher, die Seite nicht größer
    expect(await height()).toEqual(before);
    expect(before.wide).toBe(0);
  });
}

test('Feld „Folge“: zeigt die Folge des gewählten Teils und bietet nur die Folgen des Songs; eine Wahl ändert den Buchstaben am Teil und sperrt den Teil', async ({ page }) => {
  await twoProgressions(page);
  await pick(page, 1);
  await expect(page.locator('label[for="part-prog"]')).toHaveText(de['form.insp.progression']);
  expect(await partProg(page).locator('option').allTextContents()).toEqual(['A', 'B']);
  await expect(partProg(page)).toBeEnabled();
  await expect(partProg(page)).toHaveValue('1');
  await pick(page, 0);
  await expect(partProg(page)).toHaveValue('0');
  await pick(page, 1);
  await page.locator('#part-lock').click(); // frei, damit die Wahl den Teil sichtbar sperrt
  await answered(page);
  expect((await form(page)).sections[1].locked).toBe(false);
  await partProg(page).selectOption('0');
  await answered(page);
  expect((await blocks(page)).map((b) => b.progression)).toEqual([0, 0]);
  expect((await form(page)).sections.map((s) => s.locked)).toEqual([true, true]);
  await expect(parts(page).locator('.part-letter')).toHaveText(['A', 'A']);
  await expect(page.locator('#part-lock')).toHaveAttribute('aria-pressed', 'true');
  await expect(partProg(page)).toHaveValue('0');
  // der Strophe die Folge B: nur dieser Teil wechselt
  await pick(page, 0);
  await partProg(page).selectOption('1');
  await answered(page);
  expect((await blocks(page)).map((b) => b.progression)).toEqual([1, 0]);
  await expect(parts(page).locator('.part-letter')).toHaveText(['B', 'A']);
  // eine dritte Folge steht zur Wahl, sobald der Song sie hat
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'setProgressionCount', count: 3 }));
  await answered(page);
  expect(await partProg(page).locator('option').allTextContents()).toEqual(['A', 'B', 'C']);
  await partProg(page).selectOption('2');
  await answered(page);
  expect((await blocks(page))[0].progression).toBe(2);
  await expect(parts(page).locator('.part-letter')).toHaveText(['C', 'A']);
  await chooseLanguage(page, 'en');
  await expect(page.locator('label[for="part-prog"]')).toHaveText(en['form.insp.progression']);
  expect(en['form.insp.progression']).not.toBe(de['form.insp.progression']);
});

test('Feld „Folge“ bei einer Folge: gesperrt, zeigt A, und sein Hinweis sagt, warum, und erreicht man mit der Tastatur', async ({ page }) => {
  await twoProgressions(page);
  await oneProgression(page);
  await pick(page, 0);
  await expect(partProg(page)).toBeDisabled();
  expect(await partProg(page).locator('option').allTextContents()).toEqual(['A']);
  await expect(partProg(page)).toHaveValue('0');
  const field = partProg(page).locator('xpath=ancestor::div[contains(@class,"field")]');
  await expect(field).toHaveAttribute('data-i18n-hint', 'hint.partProgressionOne');
  await expect(field).toHaveAttribute('aria-description', de['hint.partProgressionOne']);
  await expect(partProg(page)).toHaveAttribute('aria-description', de['hint.partProgressionOne']);
  await expect(field).toHaveAttribute('tabindex', '0');
  await expect(field).toHaveAccessibleName(de['form.insp.progression']);
  await page.locator('label[for="part-prog"]').hover();
  await expect(page.locator('#hint-tip')).toHaveText(de['hint.partProgressionOne'], { timeout: 3000 });
  // mit zwei Folgen ist das Feld wieder bedienbar und liegt nicht mehr im Tab-Stopp als Gruppe
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'setProgressionCount', count: 2 }));
  await answered(page);
  await expect(partProg(page)).toBeEnabled();
  await expect(field).not.toHaveAttribute('tabindex', /.*/);
  await expect(field).not.toHaveAttribute('role', /.*/);
  await expect(field).toHaveAttribute('data-i18n-hint', 'hint.partProgression'); // der Hinweis erklärt es auch dann
  await expect(partProg(page)).toHaveAccessibleDescription(de['hint.partProgression']); // und die Auswahl selbst trägt ihn für Vorleser (am Feld ohne Rolle liest ihn keiner)
});

test('Inspektor mit dem Feld „Folge“: bei 1280 × 720 scrollt er nicht waagerecht, die Seite auch nicht', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 720 });
  await twoProgressions(page);
  await pick(page, 1);
  for (const lang of ['de', 'en']) {
    await chooseLanguage(page, lang);
    await expect(partProg(page)).toBeVisible();
    expect(await page.evaluate(() => {
      const insp = document.getElementById('form-insp');
      return { insp: insp.scrollWidth - insp.clientWidth, page: document.documentElement.scrollWidth - document.documentElement.clientWidth };
    }), lang).toEqual({ insp: 0, page: 0 });
    const r = await partProg(page).evaluate((el) => el.closest('.lcd-select').getBoundingClientRect().toJSON());
    expect(r.height, lang).toBeGreaterThanOrEqual(24);
    expect(r.width, lang).toBeGreaterThanOrEqual(24);
  }
});

test('Anschlag je Teil: zupfen, anschlagen oder gemischt; „wie der Stil“ nimmt den eigenen Wert zurück', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 1);
  const attack = page.locator('#part-attack');
  expect(await attack.locator('option').evaluateAll((os) => os.map((o) => o.value))).toEqual(['auto', 'strum', 'pick', 'mix']);
  expect(await attack.locator('option').allTextContents()).toEqual(['wie der Stil', 'anschlagen', 'zupfen', 'gemischt (Eins anschlagen, Rest zupfen)']);
  await expect(attack).toHaveValue('auto');
  await attack.selectOption('pick');
  await answered(page);
  expect((await form(page)).sections[1].attack).toBe('pick');
  expect((await form(page)).sections[1].locked, 'eine Einstellung sperrt den Teil').toBe(true);
  await expect(attack).toHaveValue('pick');
  await pick(page, 2);
  await expect(attack).toHaveValue('auto'); // ein anderer Teil zeigt seinen eigenen
  await pick(page, 1);
  await attack.selectOption('auto');
  await answered(page);
  expect((await form(page)).sections[1].attack).toBeUndefined();
  await chooseLanguage(page, 'en');
  await expect(page.locator('label[for="part-attack"]')).toHaveText('Attack');
  expect(await attack.locator('option').allTextContents()).toEqual(['as the style', 'strum', 'pick', 'mixed (strum the one, pick the rest)']);
});

test('Typ ändern sperrt den Teil und nur ihn; die Typ-Auswahl enthält nur die feste Liste', async ({ page }) => {
  await setForm(page, FORM96);
  expect(await page.locator('#part-type option').evaluateAll((os) => os.map((o) => o.value))).toEqual(['intro', 'verse', 'build', 'chorus', 'bridge', 'break', 'outro']);
  await pick(page, 1);
  await page.locator('#part-type').selectOption('chorus');
  const f = await form(page);
  expect(f.sections[1]).toMatchObject({ type: 'chorus', bars: 12, locked: true });
  expect(f.sections.filter((s) => s.locked)).toHaveLength(1);
  await expect(parts(page).nth(1).locator('.form-part-name')).toHaveText('Refrain');
  await expect(parts(page).nth(1)).toHaveClass(/\blocked\b/);
  await expect(parts(page).nth(1)).toHaveAttribute('aria-label', /gesperrt$/);
  await expect(page.locator('#part-lock')).toHaveAttribute('aria-pressed', 'true');
  expect(await trackLength(page)).toBe(96);
});

test('Sperren schaltet nur die Sperre um', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 2);
  await page.locator('#part-lock').click();
  expect((await form(page)).sections[2]).toEqual({ type: 'build', bars: 8, locked: true });
  await page.locator('#part-lock').click();
  expect((await form(page)).sections[2].locked).toBe(false);
  await expect(page.locator('#part-lock')).toHaveAttribute('aria-pressed', 'false');
});

test('Länge ändern passt die Gesamtlänge, die Beschriftung des Teils und "Takt n von …" an', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 1);
  await page.locator('#part-longer').click();
  expect(await trackLength(page)).toBe(97);
  expect(sum(await form(page))).toBe(97);
  await expect(page.locator('#part-len-out')).toHaveText('13 Takte');
  await expect(parts(page).nth(1).locator('.form-part-bars')).toHaveText('13');
  await expect(parts(page).nth(1)).toHaveAttribute('aria-label', /^Strophe, 13 Takte, Takte 5 bis 17/);
  await expect(page.locator('#part-chip')).toHaveAttribute('title', 'Strophe, Takte 5 bis 17');
  expect((await form(page)).sections[1].locked).toBe(true);
  await page.locator('#part-shorter').click();
  await page.locator('#part-shorter').click();
  expect(await trackLength(page)).toBe(95);
  // laufende Wiedergabe: genau ein Neustart an gleicher Stelle, die Zeile nennt die neue Länge
  await acted(page, page.locator('#tuning-tempo').fill('200'));
  await page.locator('#play-go').click();
  await expect.poll(() => shownBar(page), { timeout: BAR_TIMEOUT }).toBeGreaterThanOrEqual(2);
  await recordPositions(page); // die Aufzeichnung beginnt vor dem Lesen des Takts (die Web-App las erst): ein Taktwechsel dazwischen fehlte ihr sonst
  const before = await shownBar(page);
  await page.locator('#part-longer').click();
  await expect(position(page)).toHaveText(/^Takt \d+ von 96$/, { timeout: BAR_TIMEOUT });
  await settled(page); // der Neustart ist getan: wo er beginnt, steht bis hier in der Taktzeile
  await expectContinuous(page, before, 'Länge');
  expect(await sets(page)).toBe(2);
  expect(await contexts(page)).toBe(1);
  await page.locator('#play-go').click();
});

test('Länge: Stepper endet bei 1 und 64 Takten', async ({ page }) => {
  await setForm(page, [['verse', 2], ['chorus', 63]]);
  await pick(page, 0);
  await acted(page, page.locator('#part-shorter').click());
  await expect(page.locator('#part-len-out')).toHaveText('1 Takt');
  await expect(page.locator('#part-shorter')).toBeDisabled();
  await pick(page, 1);
  await acted(page, page.locator('#part-longer').click());
  await expect(page.locator('#part-len-out')).toHaveText('64 Takte');
  await expect(page.locator('#part-longer')).toBeDisabled();
  await expect(page.locator('#form-note')).toHaveText('Ein Teil hat höchstens 64 Takte.');
});

test('Pegel, Dichte, Übergang und Crash wirken live ohne Neustart; "Standard" bis zum Setzen, Zurücksetzen holt ihn zurück', async ({ page }) => {
  test.setTimeout(90_000);
  await setForm(page, [['intro', 4], ['verse', 44], ['chorus', 48]]);
  await pick(page, 1);
  await expect(page.locator('#part-level-out')).toHaveText('Standard (−3 dB)');
  await expect(page.locator('#part-level')).toHaveValue('-3');
  await expect(page.locator('#part-level-reset')).toBeDisabled();
  await expect(page.locator('#part-density-out')).toHaveText('Standard (−15 %)');
  await acted(page, page.locator('#tuning-tempo').fill('200'));
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  await expect.poll(() => shownBar(page), { timeout: BAR_TIMEOUT }).toBeGreaterThanOrEqual(2);
  await recordPositions(page);
  expect(await sets(page)).toBe(1);

  const live = async (label, change) => {
    // erst leeren, dann den Takt lesen (die Web-App in umgekehrter Folge): ein Taktwechsel dazwischen fehlte sonst der Aufzeichnung
    await positionsSince(page);
    const before = await shownBar(page);
    await change();
    await settled(page); // die Engine hat getan, was die Änderung auslöst (ein Neustart käme nach der Antwort)
    await expectContinuous(page, before, label);
    expect(await sets(page), `${label}: kein neuer Instrumentensatz`).toBe(1);
    expect(await contexts(page), label).toBe(1);
    await expect(page.locator('#play-go')).toHaveText('Stopp');
  };
  await live('Pegel', () => slider(page, 'part-level').fill('-12'));
  let f = await form(page);
  expect(f.sections[1]).toMatchObject({ level: -12, locked: true });
  await expect(page.locator('#part-level-out')).toHaveText('−12 dB');
  await expect(page.locator('#part-level-reset')).toBeEnabled();
  await live('Dichte', () => slider(page, 'part-density').fill('40'));
  f = await form(page);
  expect(f.sections[1].density).toBeCloseTo(0.4);
  await expect(page.locator('#part-density-out')).toHaveText('40 %');
  await live('Übergang', () => page.locator('#part-transition').selectOption('stop'));
  expect((await form(page)).sections[1].transition).toBe('stop');
  await live('Crash', () => page.locator('#part-crash').click());
  expect((await form(page)).sections[1].crash).toBe(true);
  await live('Zurücksetzen', () => page.locator('#part-level-reset').click());
  f = await form(page);
  expect(f.sections[1]).not.toHaveProperty('level');
  expect(f.sections[1].locked).toBe(true);
  await expect(page.locator('#part-level-out')).toHaveText('Standard (−3 dB)');
  // Höhe des Blocks folgt dem Pegel
  const height = () => parts(page).nth(1).evaluate((el) => el.getBoundingClientRect().height);
  const standard = await height();
  await acted(page, slider(page, 'part-level').fill('-24'));
  expect(await height()).toBeLessThan(standard);
  await page.locator('#play-go').click();
});

test('Neu würfeln lässt gesperrte Teile unverändert und ändert die anderen', async ({ page }) => {
  await setVariant(page, 5);
  await pick(page, 0);
  await page.locator('#part-lock').click();
  const locked = (await form(page)).sections[0];
  const seen = new Set();
  for (let i = 0; i < 5; i++) {
    await page.locator('#form-roll').click();
    const f = await form(page);
    expect(f.sections[0], `Wurf ${i}`).toEqual(locked);
    expect(sum(f)).toBe(await trackLength(page));
    seen.add(JSON.stringify(f.sections.slice(1)));
  }
  expect(seen.size, 'andere Teile ändern sich').toBeGreaterThan(1);
  await expect(parts(page).first()).toHaveClass(/\blocked\b/);
});

test('Neu würfeln bei laufender Wiedergabe: derselbe Takt läuft weiter, ein AudioContext', async ({ page }) => {
  test.setTimeout(90_000);
  await acted(page, page.locator('#tuning-tempo').fill('200'));
  await page.locator('#play-go').click();
  await expect.poll(() => shownBar(page), { timeout: BAR_TIMEOUT }).toBeGreaterThanOrEqual(2);
  await recordPositions(page); // erst aufzeichnen, dann den Takt lesen (die Web-App in umgekehrter Folge)
  const before = await shownBar(page);
  await page.locator('#form-roll').click();
  await settled(page); // der Neustart am Takt ist getan
  await expectContinuous(page, before, 'Neu würfeln');
  expect(await contexts(page)).toBe(1);
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  await page.locator('#play-go').click();
});

test('Der letzte verbleibende Teil lässt sich nicht löschen', async ({ page }) => {
  await setForm(page, [['verse', 8], ['chorus', 8]]);
  await pick(page, 1);
  await expect(page.locator('#part-delete')).toBeEnabled();
  await page.locator('#part-delete').click();
  expect(types(await form(page))).toEqual(['verse']);
  expect(await trackLength(page)).toBe(8);
  await expect(parts(page)).toHaveCount(1);
  await expect(page.locator('#part-delete')).toBeDisabled();
  await expect(page.locator('#form-note')).toHaveText('Der letzte Teil bleibt stehen.');
  await page.locator('#part-delete').click({ force: true });
  expect(types(await form(page))).toEqual(['verse']);
});

test('Löschen entfernt den gewählten Teil, die Auswahl rückt nach und die Länge folgt', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 7);
  await page.locator('#part-delete').click();
  expect(await trackLength(page)).toBe(88);
  await expect(parts(page)).toHaveCount(7);
  await expect(parts(page).nth(6)).toHaveAttribute('aria-selected', 'true');
  await expect(page.locator('#part-chip')).toHaveAttribute('title', 'Refrain, Takte 65 bis 88');
});

test('Nach links und nach rechts: Teil und Auswahl wandern, an den Rändern gesperrt', async ({ page }) => {
  await setForm(page, [['intro', 4], ['verse', 8], ['chorus', 8]]);
  await expect(page.locator('#part-left')).toBeDisabled();
  await pick(page, 1);
  await page.locator('#part-left').click();
  expect(types(await form(page))).toEqual(['verse', 'intro', 'chorus']);
  await expect(parts(page).nth(0)).toHaveAttribute('aria-selected', 'true');
  expect((await form(page)).sections.map((x) => x.locked ?? false), 'der verschobene Teil ist gesperrt, die anderen nicht').toEqual([true, false, false]);
  await expect(page.locator('#part-left')).toBeDisabled();
  await page.locator('#part-right').click();
  await page.locator('#part-right').click();
  expect(types(await form(page))).toEqual(['intro', 'chorus', 'verse']);
  await expect(parts(page).nth(2)).toHaveAttribute('aria-selected', 'true');
  await expect(page.locator('#part-right')).toBeDisabled();
  await expect(page.locator('#part-right')).not.toBeFocused(); // der Fokus ging nicht verloren: auf den gewählten Teil
  await expect(parts(page).nth(2)).toBeFocused();
  expect(await trackLength(page)).toBe(20);
});

test('Kopie: gleicher Teil direkt dahinter, gesperrt, gewählt; Länge wächst', async ({ page }) => {
  await oneProgression(page); // der Refrain spielt A und trägt kein Feld `progression`
  await setForm(page, [['intro', 4], ['verse', 8], ['chorus', 8]]);
  await pick(page, 1);
  await page.locator('#part-copy').click();
  const f = await form(page);
  expect(f.sections).toEqual([{ type: 'intro', bars: 4 }, { type: 'verse', bars: 8 }, { type: 'verse', bars: 8, locked: true }, { type: 'chorus', bars: 8 }]);
  expect(await trackLength(page)).toBe(28);
  await expect(parts(page).nth(2)).toHaveAttribute('aria-selected', 'true');
});

test('Teil hinzufügen: Strophe mit 8 Takten am Ende, gesperrt und gewählt', async ({ page }) => {
  await setForm(page, [['intro', 4], ['chorus', 8]]);
  await page.locator('#form-add').click();
  const f = await form(page);
  expect(f.sections.at(-1)).toEqual({ type: 'verse', bars: 8, locked: true });
  expect(await trackLength(page)).toBe(20);
  await expect(parts(page).nth(2)).toHaveAttribute('aria-selected', 'true');
  await expect(page.locator('#part-chip')).toHaveAttribute('title', 'Strophe, Takte 13 bis 20');
});

test('Grenzen: bei 64 Teilen sind Hinzufügen und Kopie gesperrt, der Grund steht da; bei 512 Takten ebenso', async ({ page }) => {
  await setForm(page, Array.from({ length: 64 }, () => ['verse', 1]));
  await expect(parts(page)).toHaveCount(64);
  await expect(page.locator('#form-add')).toBeDisabled();
  await expect(page.locator('#part-copy')).toBeDisabled();
  await expect(page.locator('#form-note')).toContainText('Höchstens 64 Teile.');
  await setForm(page, Array.from({ length: 8 }, () => ['verse', 64]));
  await expect(page.locator('#form-add')).toBeDisabled();
  await expect(page.locator('#part-copy')).toBeDisabled();
  await expect(page.locator('#part-longer')).toBeDisabled();
  await expect(page.locator('#form-note')).toContainText('Höchstens 512 Takte insgesamt.');
});

test('Ohne Form: Streifen und Einstellungen weg, ein Hinweis steht da; mit Vorlage kommt der Streifen zurück', async ({ page }) => {
  await acted(page, page.locator('#form-template').selectOption('off'));
  await expect(strip(page)).toBeHidden();
  await expect(page.locator('#form-insp')).toBeHidden();
  await expect(page.locator('#form-bar')).toBeHidden();
  await expect(page.locator('#form-hint')).toBeVisible();
  await expect(page.locator('#form-hint')).toContainText('Ohne Form läuft der Song als Schleife.');
  await acted(page, page.locator('#form-template').selectOption('pop'));
  await expect(strip(page)).toBeVisible();
  await expect(page.locator('#form-hint')).toBeHidden();
  await expect(page.locator('#form-bar')).toBeVisible();
});

test('Sprachwechsel beschriftet Streifen, Teilnamen, Einstellungen und Knöpfe neu', async ({ page }) => {
  await setForm(page, FORM96);
  await oneProgression(page); // der Start würfelt eine oder zwei Folgen; bei zwei nennt der Name des Refrains seine Folge B
  await pick(page, 3);
  await chooseLanguage(page, 'en');
  await expect(page.locator('#form-roll')).toHaveAccessibleName('Roll again');
  await expect(page.locator('#form-add')).toHaveAccessibleName('Add part');
  await expect(strip(page)).toHaveAttribute('aria-label', 'Song parts');
  expect(await parts(page).locator('.form-part-name').allTextContents()).toEqual(['Intro', 'Verse', 'Build', 'Chorus', 'Verse', 'Break', 'Chorus', 'Outro']);
  await expect(parts(page).nth(3)).toHaveAttribute('aria-label', 'Chorus, 16 bars, bars 25 to 40');
  await expect(page.locator('#part-chip')).toHaveAttribute('title', 'Chorus, bars 25 to 40');
  await expect(page.locator('label[for="part-type"]')).toHaveText('Type');
  await expect(page.locator('#part-len-out')).toHaveText('16 bars');
  await expect(page.locator('#part-level-out')).toHaveText('Default (0 dB)');
  await expect(page.locator('#part-density-out')).toHaveText('Default (20%)');
  await expect(page.locator('#part-lock')).toHaveText('Lock');
  expect(await page.locator('#part-transition option').allTextContents()).toEqual(['none', 'Fill', 'Roll', 'Stop']);
  expect(await page.locator('#part-type option').allTextContents()).toEqual(['Intro', 'Verse', 'Build', 'Chorus', 'Bridge', 'Break', 'Outro']);
  for (const id of ['part-delete', 'part-left', 'part-right', 'part-copy']) await expect(page.locator(`#${id}`)).toHaveAccessibleName(/^(Delete|Move left|Move right|Duplicate)$/);
  expect(await page.locator('.lanes').innerText()).not.toMatch(RAW_KEY);
  await chooseLanguage(page, 'de');
  await expect(page.locator('#form-roll')).toHaveAccessibleName('Neu würfeln');
  await expect(parts(page).nth(3).locator('.form-part-name')).toHaveText('Refrain');
});

test('Wiedergabe: der spielende Teil trägt aria-current, wechselt mit der Position und der Streifen schreibt sonst nichts ins DOM', async ({ page }) => {
  test.setTimeout(90_000);
  await setForm(page, [['intro', 3], ['verse', 3], ['chorus', 50]]);
  await expect(page.locator('#form-strip [aria-current]')).toHaveCount(0);
  await acted(page, page.locator('#tuning-tempo').fill('200'));
  await page.locator('#play-go').click();
  // der Takt, der spielt: der der Sitzung (position().bar, im Durchlauf), sobald die Taktzeile einen zeigt (die Web-App: state.current); der Teil
  // dazu nach sectionAt der Web-App (src/core/form.js 34–44) für diese Form als Werte: Takte 0–2 Intro, 3–5 Strophe, 6–55 Refrain
  const playing = () => page.evaluate(async () => {
    const { session } = await import('./session.js');
    const current = [...document.querySelectorAll('#form-strip [role="option"]')].findIndex((el) => el.getAttribute('aria-current') === 'true');
    const bar = /^Takt \d+ von/.test(document.getElementById('play-position').textContent) ? session.position.bar : null;
    return { current, want: bar === null ? -1 : bar < 3 ? 0 : bar < 6 ? 1 : 2, bar };
  });
  const seen = new Set();
  await expect.poll(async () => { const r = await playing(); if (r.bar !== null) { expect(r.current).toBe(r.want); seen.add(r.current); } return seen.size; }, { timeout: 30_000, intervals: [150] }).toBeGreaterThanOrEqual(3);
  // im Refrain (50 Takte) ändert sich am Streifen und an den Einstellungen nichts mehr
  await page.evaluate(() => {
    window.__mutations = 0;
    new MutationObserver((list) => { window.__mutations += list.length; }).observe(document.querySelector('#form-strip'), { subtree: true, attributes: true, childList: true, characterData: true });
    new MutationObserver((list) => { window.__mutations += list.length; }).observe(document.querySelector('#form-insp'), { subtree: true, attributes: true, childList: true, characterData: true });
  });
  const before = await shownBar(page);
  await expect.poll(() => shownBar(page), { timeout: BAR_TIMEOUT }).toBeGreaterThanOrEqual(before + 2);
  expect(await page.evaluate(() => window.__mutations)).toBe(0);
  await page.locator('#play-go').click();
  await expect(page.locator('#form-strip [aria-current]')).toHaveCount(0);
});

test('Verlauf: graue Linien folgen den Teilgrenzen statt alle 8 Takte, ohne Form wieder alle 8', async ({ page }) => {
  await setForm(page, [['intro', 6], ['verse', 10], ['build', 12], ['chorus', 14], ['verse', 18], ['outro', 36]]);
  await settled(page); // der Verlauf der neuen Form kommt nach den Aufrufen der Engine, vor der Antwort auf settled
  const bounds = [6, 16, 28, 42, 60];
  // Pixelprobe in der untersten Zeile (frei von Spuren und Dreiecken): Alpha an den Linien, nicht an 8-Takt-Marken
  const alphaAt = (bar) => page.locator('#lanes').evaluate((c, b) => {
    const bw = c.clientWidth / 96;
    const x = Math.round(b * bw);
    const g = c.getContext('2d');
    const a = (px) => g.getImageData(px, c.height - 2, 1, 1).data[3];
    return Math.max(a(x - 1), a(x));
  }, bar);
  for (const b of bounds) expect(await alphaAt(b), `Teilgrenze bei Takt ${b}`).toBeGreaterThan(0);
  for (const b of [8, 24, 32, 40, 48, 56, 64]) expect(await alphaAt(b), `keine Linie bei Takt ${b}`).toBe(0);
  await page.locator('#form-template').selectOption('off');
  await settled(page);
  expect(await alphaAt(8)).toBeGreaterThan(0);
  expect(await alphaAt(24)).toBeGreaterThan(0);
  expect(await alphaAt(6)).toBe(0);
});

test('Verlauf: nur Fill-Marker sind Dreiecke, die Teilanfänge zeichnen keine', async ({ page }) => {
  await setForm(page, [['intro', 6], ['verse', 10], ['build', 12], ['chorus', 14], ['verse', 18], ['outro', 36]]);
  await settled(page); // die Seite hat den Verlauf der neuen Form (die Web-App rechnete ihn mit buildEvents aus ihrem Zustand)
  const probe = await page.evaluate(async () => {
    const { session } = await import('./session.js');
    const events = session.lanes.events;
    const fills = new Set(events.filter((e) => e.type === 'marker' && e.name === 'fill').map((e) => e.bar));
    const starts = events.filter((e) => e.type === 'marker' && e.name === 'section').map((e) => e.bar);
    const c = document.querySelector('#lanes');
    const bw = c.clientWidth / 96;
    const g = c.getContext('2d');
    // oberste Pixelzeile 2 px links vom Ende eines Takts: Alpha nur, wenn dort ein Dreieck sitzt
    const alpha = (bar) => g.getImageData(Math.floor((bar + 1) * bw) - 2, 1, 1, 1).data[3];
    return { starts, rows: starts.filter((p) => p > 0).map((p) => ({ p, fillBefore: fills.has(p - 1), triBefore: alpha(p - 1) > 0, triAtStart: alpha(p) > 0 })) };
  });
  expect(probe.starts).toEqual([0, 6, 16, 28, 42, 60]);
  expect(probe.rows.some((r) => r.fillBefore)).toBe(true);
  for (const r of probe.rows) {
    expect(r.triBefore, `Takt ${r.p}: Dreieck genau dort, wo ein Fill endet`).toBe(r.fillBefore);
    expect(r.triAtStart, `Takt ${r.p}: der Teilanfang selbst zeichnet kein Dreieck`).toBe(false);
  }
});

test('360 px: kein waagerechtes Scrollen der Seite, Streifen scrollt in seinem Kasten, Bedienelemente mindestens 44 px', async ({ page }) => {
  await page.setViewportSize({ width: 360, height: 800 });
  await setForm(page, FORM96);
  await expect(strip(page)).toBeVisible();
  await strip(page).scrollIntoViewIfNeeded();
  const m = await page.evaluate(() => {
    const s = document.querySelector('#form-strip');
    return { page: document.documentElement.scrollWidth - document.documentElement.clientWidth, strip: s.scrollWidth, box: s.clientWidth, right: s.getBoundingClientRect().right, canvas: document.querySelector('#lanes').getBoundingClientRect().right };
  });
  expect(m.page).toBe(0);
  expect(m.strip).toBeGreaterThan(m.box); // 96 Takte brauchen mehr als die Breite: scrollt im Kasten
  expect(m.right).toBeLessThanOrEqual(360);
  expect(Math.abs(m.right - m.canvas)).toBeLessThanOrEqual(1);
  const widths = await parts(page).evaluateAll((els) => els.map((el) => el.getBoundingClientRect().width));
  [4, 12, 8, 16, 16, 8, 24, 8].forEach((bars, i) => expect(widths[i], `Teil ${i} mindestens 11 px je Takt`).toBeGreaterThanOrEqual(bars * 11 - 1));
  for (const loc of [parts(page).first(), page.locator('#form-roll'), page.locator('#form-add'), page.locator('#part-type'), page.locator('#part-transition'), page.locator('#part-shorter'), page.locator('#part-longer'),
    page.locator('#part-level'), page.locator('#part-density'), page.locator('#part-level-reset'), page.locator('#part-density-reset'), page.locator('#part-lock'), page.locator('#part-left'), page.locator('#part-right'), page.locator('#part-copy'), page.locator('#part-delete'), page.locator('#part-crash')]) {
    await loc.scrollIntoViewIfNeeded();
    const box = await loc.boundingBox();
    expect(box.height, await loc.evaluate((el) => el.id || el.className)).toBeGreaterThanOrEqual(44);
    expect(box.x + box.width).toBeLessThanOrEqual(360);
  }
  expect(await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth)).toBe(0);
  // ein Teil im scrollenden Streifen per Tastatur erreichbar
  await parts(page).first().focus();
  await acted(page, page.keyboard.press('End'));
  await expect(parts(page).last()).toBeInViewport();
});

const selectedIndexes = async (page) => {
  await answered(page);
  return parts(page).evaluateAll((els) => ({
    selected: els.flatMap((el, i) => (el.getAttribute('aria-selected') === 'true' ? [i] : [])),
    tab: els.flatMap((el, i) => (el.tabIndex === 0 ? [i] : [])),
  }));
};

test('Auswahl bleibt gültig: nach Würfeln, kürzerer Form und Ohne Form genau ein gewählter Teil, Einstellungen passen dazu', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 7);
  await page.locator('#form-roll').click();
  const after = await selectedIndexes(page);
  const count = await parts(page).count();
  expect(after.selected).toHaveLength(1);
  expect(after.tab).toEqual(after.selected);
  expect(after.selected[0]).toBeLessThan(count);
  // kürzere Form: die Auswahl klemmt auf den letzten Teil
  await pick(page, count - 1);
  await setForm(page, [['intro', 4], ['verse', 8], ['chorus', 8]]);
  expect(await selectedIndexes(page)).toEqual({ selected: [2], tab: [2] });
  await expect(page.locator('#part-chip')).toHaveAttribute('title', 'Refrain, Takte 13 bis 20');
  // Länge ändern ändert die Auswahl nicht
  await page.locator('#part-longer').click();
  expect(await selectedIndexes(page)).toEqual({ selected: [2], tab: [2] });
  // Ohne Form und zurück
  await acted(page, page.locator('#form-template').selectOption('off'));
  await page.locator('#form-template').selectOption('pop');
  const back = await selectedIndexes(page);
  expect(back.selected).toHaveLength(1);
  expect(back.tab).toEqual(back.selected);
  await expect(page.locator('#part-chip')).toHaveAttribute('title', /Takte/);
});

test('Ausrichtung auch bei einer schiefen Form (1/1/1/64/1/3/25 Takte) bei 1280 und 601 px', async ({ page }) => {
  const odd = [['intro', 1], ['verse', 1], ['build', 1], ['chorus', 64], ['break', 1], ['verse', 3], ['outro', 25]];
  const bars = odd.map(([, n]) => n);
  for (const width of [1280, 601]) {
    await page.setViewportSize({ width, height: 900 });
    await setForm(page, odd);
    const m = await page.evaluate(() => {
      const c = document.querySelector('#lanes').getBoundingClientRect();
      const strip = document.querySelector('#form-strip');
      const s = strip.getBoundingClientRect();
      const boxes = [...document.querySelectorAll('#form-strip [role="option"]')].map((el) => el.getBoundingClientRect());
      return { cl: c.left, cr: c.right, sl: s.left, sr: s.right, boxes: boxes.map((b) => ({ x: b.x, w: b.width })), scroll: strip.scrollWidth - strip.clientWidth };
    });
    expect(Math.abs(m.sl - m.cl), `${width}: links`).toBeLessThanOrEqual(1);
    expect(Math.abs(m.sr - m.cr), `${width}: rechts`).toBeLessThanOrEqual(1);
    expect(m.scroll, `${width}: kein Scrollen im Streifen`).toBeLessThanOrEqual(0);
    const total = m.boxes.reduce((n, b) => n + b.w, 0);
    m.boxes.forEach((b, i) => expect(Math.abs(b.w - (bars[i] / 96) * total), `${width}: Teil ${i}`).toBeLessThanOrEqual(2));
  }
});

test('Tastatur: Alt, Strg und Meta mit Pfeilen und Pos1 werden nicht verschluckt, ohne Taste schon', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 3);
  // die Seite der App wählt mit der Antwort der Sitzung, nicht sofort: nach jedem Paar der Tasten erst die Antwort (falls eine Taste eine Wahl
  // schickte), dann die Auswahl lesen (die Web-App las sie im selben Zug)
  const option = parts(page).nth(3);
  const send = (key, mods) => option.evaluate((el, [k, m]) => el.dispatchEvent(new KeyboardEvent('keydown', { key: k, bubbles: true, cancelable: true, ...m })), [key, mods]);
  const selected = async () => { await answered(page); return page.evaluate(() => [...document.querySelectorAll('#form-strip [role="option"]')].findIndex((o) => o.getAttribute('aria-selected') === 'true')); };
  const results = { free: [], selected: [] };
  for (const mods of [{ altKey: true }, { ctrlKey: true }, { metaKey: true }]) {
    results.free.push(await send('ArrowLeft', mods), await send('Home', mods));
    results.selected.push(await selected());
  }
  results.plain = await send('ArrowLeft', {}); // false: der Streifen hat die Taste behandelt
  expect(results.free).toEqual(Array(6).fill(true));
  expect(results.selected).toEqual([3, 3, 3]);
  expect(results.plain).toBe(false);
  expect((await selectedIndexes(page)).selected).toEqual([2]);
});

test('Fokus: wird der fokussierte Teil entfernt oder der Knopf gesperrt, geht er auf den gewählten Teil; verschwinden die Einstellungen, auf Neu würfeln', async ({ page }) => {
  await setForm(page, [['intro', 4], ['verse', 8], ['chorus', 8]]);
  await pick(page, 2);
  // Fokus liegt auf dem letzten Teil, der Teil wird gelöscht (Auslösen ohne Fokuswechsel)
  await parts(page).nth(2).focus();
  await acted(page, page.evaluate(() => document.getElementById('part-delete').click()));
  await expect(parts(page)).toHaveCount(2);
  await expect(parts(page).nth(1)).toBeFocused();
  // per Tastatur bis zum letzten Teil löschen: der gesperrte Löschen-Knopf gibt den Fokus ab
  await page.locator('#part-delete').focus();
  await acted(page, page.keyboard.press('Enter'));
  await expect(parts(page)).toHaveCount(1);
  await expect(page.locator('#part-delete')).toBeDisabled();
  await expect(parts(page).first()).toBeFocused();
  // ausgelassen: die Einstellungen verschwinden mit einer defekten Form, während der Fokus darin liegt (die Sitzung hält keine defekte Form)
});

test('Neu würfeln: sind alle Teile gesperrt, steht ein Hinweis da und nichts ändert sich; er verschwindet mit der nächsten Aktion', async ({ page }) => {
  await setForm(page, [['verse', 8, { locked: true }], ['chorus', 8, { locked: true }]]);
  const before = await form(page);
  await page.locator('#form-roll').click();
  await expect(page.locator('#form-note')).toHaveText('Alle Teile sind gesperrt, es gibt nichts zu würfeln.');
  expect(await form(page)).toEqual(before);
  await pick(page, 1);
  await expect(page.locator('#form-note')).toHaveText('');
});

test('Streifen und Einstellungen: Tooltip gleich Beschriftung, Pegel- und Dichte-Ausgabe sprechen nicht mit, ungesetzte Regler blass, Tasten in Reihen', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 1);
  expect(await parts(page).evaluateAll((els) => els.every((el) => el.title && el.title === el.getAttribute('aria-label')))).toBe(true);
  await expect(page.locator('#part-level-out')).toHaveAttribute('aria-live', 'off');
  await expect(page.locator('#part-density-out')).toHaveAttribute('aria-live', 'off');
  await expect(page.locator('#part-len-out')).not.toHaveAttribute('aria-live', 'off');
  await expect(page.locator('#part-level')).toHaveClass(/\bunset\b/);
  await expect(page.locator('.knob:has(#part-level)')).not.toHaveCSS('opacity', '1');
  await acted(page, page.locator('#part-level').fill('-9'));
  await expect(page.locator('#part-level')).not.toHaveClass(/\bunset\b/);
  await expect(page.locator('.knob:has(#part-level)')).toHaveCSS('opacity', '1');
  // Zurücksetzen steht beim Knopf, Crash und Sperre in einer Reihe, schieben und kopieren/löschen in einer
  const rows = await page.evaluate(() => {
    const y = (id) => Math.round(document.getElementById(id).getBoundingClientRect().top);
    return { level: y('part-level'), reset: y('part-level-reset'), lock: y('part-lock'), crash: y('part-crash'), del: y('part-delete'), copy: y('part-copy'), left: y('part-left') };
  });
  expect(Math.abs(rows.reset - rows.level)).toBeLessThanOrEqual(30);
  expect(rows.lock).toBe(rows.crash);
  expect(rows.del).toBe(rows.copy);
  expect(rows.left).toBe(rows.copy);
});

test('Streifen: der spielende Teil trägt einen Balken in Tintenfarbe (genug Kontrast auf jedem Teil)', async ({ page }) => {
  await setForm(page, [['verse', 3], ['chorus', 50]]);
  await acted(page, page.locator('#tuning-tempo').fill('200'));
  await page.locator('#play-go').click();
  await expect(page.locator('#form-strip [aria-current="true"]')).toHaveCount(1, { timeout: BAR_TIMEOUT });
  const bar = await page.locator('#form-strip [aria-current="true"]').evaluate((el) => getComputedStyle(el, '::after').backgroundColor);
  expect(bar).toBe('rgb(42, 42, 42)');
  await page.locator('#play-go').click();
});

// Griff am gewählten Teil ziehen: dxBars Taktbreiten (nach der Breite beim Anfassen) waagerecht, in Schritten; dann die Antwort auf das Loslassen
async function dragGrip(page, dxBars, steps = 10) {
  const grip = await page.locator('.part-grip').boundingBox();
  const selected = await page.locator('#form-strip [aria-selected="true"]').boundingBox();
  const bars = Number(await page.locator('#form-strip [aria-selected="true"] .form-part-bars').textContent());
  const x = grip.x + grip.width / 2;
  const y = grip.y + grip.height / 2;
  await page.mouse.move(x, y);
  await page.mouse.down();
  await page.mouse.move(x + dxBars * (selected.width / bars), y, { steps });
  await page.mouse.up();
  await answered(page);
}

test('Griff: nur am gewählten Teil, an der rechten Kante, und er wandert mit der Auswahl', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 4);
  await expect(page.locator('.part-grip')).toHaveCount(1);
  await expect(page.locator('.part-grip')).toHaveAttribute('data-edge', 'end');
  await expect(page.locator('.part-grip')).toHaveAttribute('aria-hidden', 'true');
  const at = (i) => parts(page).nth(i).locator('.part-grip');
  await expect(at(4)).toHaveCount(1);
  const [grip, option] = await Promise.all([page.locator('.part-grip').boundingBox(), parts(page).nth(4).boundingBox()]);
  expect(Math.abs(grip.x + grip.width - (option.x + option.width))).toBeLessThanOrEqual(1);
  await pick(page, 6);
  await expect(at(6)).toHaveCount(1);
  await expect(at(4)).toHaveCount(0);
  await expect(page.locator('.part-grip')).toHaveCount(1);
});

test('Griff ziehen: der Verse mit 16 Takten um 4 Taktbreiten nach rechts ergibt 20 Takte, gesperrt, Gesamtlänge stimmt', async ({ page }) => {
  await setForm(page, FORM96);
  await pick(page, 4);
  await expect(page.locator('#part-len-out')).toHaveText('16 Takte');
  expect((await form(page)).sections.some((s) => s.locked)).toBe(false);
  await acted(page, page.locator('#tuning-tempo').fill('200'));
  await page.locator('#play-go').click();
  await expect(position(page)).toHaveText(/^Takt \d+ von 96$/, { timeout: BAR_TIMEOUT });
  expect(await sets(page)).toBe(1);
  await dragGrip(page, 4);
  await expect(page.locator('#part-len-out')).toHaveText('20 Takte');
  const f = await form(page);
  expect(f.sections[4]).toMatchObject({ type: 'verse', bars: 20, locked: true });
  expect(f.sections.filter((s) => s.locked)).toHaveLength(1);
  expect(await trackLength(page)).toBe(100);
  await expect(position(page)).toHaveText(/^Takt \d+ von 100$/, { timeout: BAR_TIMEOUT });
  // ein Neustart für das ganze Ziehen, nicht einer je Takt
  expect(await sets(page)).toBe(2);
  expect(await contexts(page)).toBe(1);
  await expect(parts(page).nth(4)).toHaveAttribute('aria-selected', 'true');
  await page.locator('#play-go').click();
});

test('Griff ziehen: rundet auf ganze Takte, Grenzen 1 und 64, Zurückziehen; unter einem halben Takt ändert sich nichts', async ({ page }) => {
  await setForm(page, [['intro', 8], ['verse', 16], ['chorus', 8]]);
  await pick(page, 1);
  await dragGrip(page, 0.4);
  expect((await form(page)).sections[1]).toEqual({ type: 'verse', bars: 16 }); // nichts geändert, auch nicht gesperrt
  await dragGrip(page, -1.6);
  await expect(page.locator('#part-len-out')).toHaveText('14 Takte');
  await dragGrip(page, 1.6);
  await expect(page.locator('#part-len-out')).toHaveText('16 Takte');
  await dragGrip(page, -400);
  await expect(page.locator('#part-len-out')).toHaveText('1 Takt');
  await expect(page.locator('#part-shorter')).toBeDisabled();
  expect(await trackLength(page)).toBe(17);
  await pick(page, 0); // Klicken wählt wieder, der Griff folgt
  await dragGrip(page, 400);
  await expect(page.locator('#part-len-out')).toHaveText('64 Takte');
  expect((await form(page)).sections[0]).toMatchObject({ bars: 64, locked: true });
});

test('Teil wählen färbt nur das Schild "TEIL N" mit der Farbe des Blocks', async ({ page }) => {
  await setForm(page, FORM96);
  const chip = page.locator('#part-chip');
  const bg = (loc) => loc.evaluate((el) => getComputedStyle(el).backgroundColor);
  const clear = 'rgba(0, 0, 0, 0)';
  const panel = await bg(page.locator('#mod-song'));
  const seen = [];
  for (const [i, text] of [[1, 'TEIL 2'], [3, 'TEIL 4'], [5, 'TEIL 6']]) {
    await pick(page, i);
    await expect(chip).toHaveText(text);
    await expect(page.locator('#form-insp-title')).toHaveText(`gewählt: ${text}`);
    await expect(chip).toHaveCSS('color', 'rgb(17, 17, 17)');
    seen.push(await bg(chip));
    if (i !== 5) expect(await bg(chip)).toBe(await bg(parts(page).nth(i))); // der Break ist im Streifen schraffiert, das Schild trägt seine Grundfarbe
    for (const sel of ['#form-insp', '#form-insp-title', '#form-song', '#form-strip', '.insp-displays', '.insp-controls']) expect(await bg(page.locator(sel)), sel).toBe(clear);
    expect(await bg(page.locator('#mod-song'))).toBe(panel);
  }
  expect(new Set(seen).size, 'Strophe, Refrain, Break verschieden').toBe(3);
  await chooseLanguage(page, 'en');
  await expect(chip).toHaveText('PART 6');
  await expect(page.locator('#form-insp-title')).toHaveText('selected: PART 6');
});

test('gesperrter Teil trägt die schwarze Ecke, nicht gesperrte keine', async ({ page }) => {
  await setForm(page, [['intro', 4, { locked: true }], ['verse', 8]]);
  const corner = (i) => parts(page).nth(i).evaluate((el) => { const c = getComputedStyle(el, '::before'); return c.content === 'none' ? null : c.borderRightColor; });
  expect(await corner(0)).toBe('rgb(42, 42, 42)');
  expect(await corner(1)).toBeNull();
});

test('Spurnamen stehen links vor den Spuren, sind nur Anzeige und zeigen Stumm aus dem Mischpult', async ({ page }) => {
  const boxes = await page.evaluate(() => ['#lane-buttons', '#lanes'].map((s) => { const r = document.querySelector(s).getBoundingClientRect(); return { x: r.x, right: r.right, y: r.y }; }));
  expect(boxes[0].right).toBeLessThanOrEqual(boxes[1].x + 1);
  expect(Math.abs(boxes[0].y - boxes[1].y)).toBeLessThanOrEqual(1);
  const first = page.locator('#lane-buttons [data-layer]').first();
  expect(await page.locator('#lane-buttons button, #lane-buttons [tabindex]').count()).toBe(0); // kein Schalter, nicht fokussierbar
  await expect(first).toHaveAttribute('data-muted', 'false');
  await acted(page, first.click({ force: true })); // Klick auf den Namen ändert nichts (auch nicht mit der Antwort, falls er etwas schickte)
  await expect(first).toHaveAttribute('data-muted', 'false');
  const mute = page.locator(`#mixer button[data-mute="${await first.getAttribute('data-layer')}"]`);
  await acted(page, mute.click());
  await expect(first).toHaveAttribute('data-muted', 'true');
  expect(await first.evaluate((el) => getComputedStyle(el).textDecorationLine)).toBe('line-through');
  await acted(page, mute.click());
  await expect(first).toHaveAttribute('data-muted', 'false');
});

// Songteil Bridge (Phase 3)
test('Bridge: als Typ wählbar, eigener Name und eigene Farbe im Streifen und am Schild, spielt ohne Fehler und wird im Profil-Teil Form gemerkt', async ({ page }) => {
  await pick(page, 1);
  await acted(page, page.locator('#part-type').selectOption('bridge'));
  await expect(parts(page).nth(1)).toHaveAttribute('data-type', 'bridge');
  await expect(parts(page).nth(1).locator('.form-part-name')).toHaveText('Bridge');
  await expect(parts(page).nth(1)).toHaveClass(/\blocked\b/); // jede Bearbeitung sperrt den Teil
  await expect(page.locator('#part-chip')).toHaveAttribute('data-type', 'bridge');
  const colors = await parts(page).evaluateAll((els) => Object.fromEntries(els.map((el) => [el.dataset.type, getComputedStyle(el).backgroundColor])));
  expect(new Set(Object.values(colors)).size).toBe(Object.keys(colors).length); // die Bridge teilt ihre Farbe mit keinem anderen Typ
  expect(await page.locator('#part-chip').evaluate((el) => getComputedStyle(el).backgroundColor)).toBe(colors.bridge);
  const form = (await fromSession(page, 'state')).track.form;
  expect(form.sections[1].type).toBe('bridge');
  await settled(page); // der Verlauf des Tracks mit der Bridge ist da (die Web-App rechnete ihn mit buildEvents aus ihrem Zustand)
  // Was die Web-App mit validateTrack, captureParts, sanitizeParts prüfte, über die Tür der Seite mit den Aktionen der Sitzung: den Teil Songform als
  // Profil speichern (captureParts), seine Datei (exportFile) wieder aufnehmen (sanitizeParts: verworfen nennt die Meldung ui.profileSkipped),
  // die Datei des aufgenommenen Profils lesen und es laden (applyParts prüft den Track mit validateTrack: ein Fehler wäre eine Meldung err.*)
  expect(await page.evaluate(async () => {
    const { session, send, exportFile } = await import('./session.js');
    const markers = session.lanes.events.filter((e) => e.type === 'marker' && e.name === 'section').map((e) => e.kind);
    await send({ action: 'profileSelect', key: 'session' });
    await send({ action: 'saveProfile', name: 'Bridge', folder: null, parts: ['form'], id: 'bridge' });
    const file = await exportFile('bridge', 'Bridge');
    await send({ action: 'profileSelect', key: 'session' });
    await send({ action: 'importProfile', from: 'text', text: file, ids: ['bridge-kept'] });
    const skipped = session.profiles.message.find((m) => m.key.startsWith('ui.profileSkipped'))?.params.n ?? 0;
    const kept = JSON.parse(await exportFile('bridge-kept', 'Bridge'));
    await send({ action: 'loadProfile' });
    const errors = session.profiles.message.filter((m) => m.key.startsWith('err.')).length;
    return { errors, skipped, type: kept.parts.form.form.sections[1].type, marker: markers[1] };
  })).toEqual({ errors: 0, skipped: 0, type: 'bridge', marker: 'bridge' });
  await acted(page, page.locator('#tuning-tempo').fill('200'));
  await page.locator('#play-go').click();
  await expect(page.locator('#play-position')).toHaveText(/^Takt \d+ von \d+$/, { timeout: 15_000 });
  await page.locator('#play-go').click();
});

// ---------- Eingaben schneller als die Antwort (Task 33d): jede zählt, wie in der Web-App ----------
// Die Seite der Web-App ändert ihren Zustand mit jeder Eingabe sofort (src/ui/form-strip.js: commit und render, 49–61; choose 66–71); die Seite der
// App zeichnet mit der Antwort der Sitzung. Beide Eingaben kommen hier in einer Aufgabe der Seite: keine Antwort kann dazwischen kommen.

test('Zwei schnelle Klicks auf Crash schalten zweimal um, der Teil steht wieder ohne Crash', async ({ page }) => {
  // die Web-App: jeder Klick schickt das Gegenteil dessen, was die Taste nach dem Klick davor zeigt (form-strip.js 116, gezeigt mit render 197)
  await setForm(page, [['verse', 8], ['chorus', 8]]);
  await pick(page, 0);
  await expect(page.locator('#part-crash')).toHaveAttribute('aria-pressed', 'false'); // Strophe: ohne Crash als Standard
  await acted(page, page.evaluate(() => { const b = document.getElementById('part-crash'); b.click(); b.click(); }));
  expect((await form(page)).sections[0]).toMatchObject({ crash: false, locked: true });
  await expect(page.locator('#part-crash')).toHaveAttribute('aria-pressed', 'false');
});

test('Zwei schnelle Tasten Pfeil rechts wählen zwei Teile weiter', async ({ page }) => {
  // die Web-App: choose setzt Auswahl und Fokus sofort (form-strip.js 66–71), die zweite Taste geht vom neuen Teil aus (104–112)
  await setForm(page, FORM96);
  await parts(page).nth(0).focus();
  await acted(page, page.evaluate(() => {
    for (let k = 0; k < 2; k++) document.activeElement.dispatchEvent(new KeyboardEvent('keydown', { key: 'ArrowRight', bubbles: true, cancelable: true }));
  }));
  expect((await selectedIndexes(page)).selected).toEqual([2]);
  await expect(parts(page).nth(2)).toBeFocused();
});

test('Ein Klick auf länger gleich nach dem Ziehen am Griff zählt vom gezogenen Wert', async ({ page }) => {
  // die Web-App: das Ziehen setzt die Länge schon beim Bewegen (form-strip.js 90–95), der Stepper zählt von ihr (121–123)
  await setForm(page, [['intro', 8], ['verse', 16], ['chorus', 8]]);
  await pick(page, 1);
  await acted(page, page.evaluate(() => {
    const grip = document.querySelector('.part-grip');
    const px = document.querySelector('#form-strip [aria-selected="true"]').getBoundingClientRect().width / 16;
    const r = grip.getBoundingClientRect();
    const [x, y] = [r.x + r.width / 2, r.y + r.height / 2];
    const pointer = (type, cx) => grip.dispatchEvent(new PointerEvent(type, { bubbles: true, cancelable: true, pointerId: 1, pointerType: 'mouse', isPrimary: true, button: 0, buttons: type === 'pointerup' ? 0 : 1, clientX: cx, clientY: y }));
    pointer('pointerdown', x);
    pointer('pointermove', x + 2 * px); // zwei Taktbreiten: 18 Takte
    pointer('pointerup', x + 2 * px);
    document.getElementById('part-longer').click();
  }));
  expect((await form(page)).sections[1].bars).toBe(19);
  expect(await trackLength(page)).toBe(35);
});

test('Kürzer, kürzer, kürzer, länger an einem Teil mit 2 Takten: der Schritt hält bei 1 Takt an, am Ende stehen 2', async ({ page }) => {
  // die Web-App: bei 1 Takt ist kürzer sofort gesperrt (form-strip.js 199), und editPart begrenzt die Länge (src/ui/form-ui.js 92–96)
  await setForm(page, [['verse', 2], ['chorus', 8]]);
  await pick(page, 0);
  await acted(page, page.evaluate(() => {
    const [shorter, longer] = ['part-shorter', 'part-longer'].map((id) => document.getElementById(id));
    shorter.click(); shorter.click(); shorter.click(); longer.click();
  }));
  expect((await form(page)).sections[0].bars).toBe(2);
  await expect(page.locator('#part-len-out')).toHaveText('2 Takte');
});
