// Der Baustein „Folge“ mit mehreren Folgen (progression-code.js, progression-editor.js, hints.js; native/PROTOKOLL.md Abschnitt 3 und 5b): die Folgen
// untereinander mit ihren Buchstaben, der Schalter „Folgen“, der Würfel der gewählten Folge, die ganze Zahl in Kopfleiste und Feld, die Akkordzeile der Startseite.
// Die Regeln stehen im Kern; hier zählt, was die Seite daraus zeigt und was sie schickt. Der Start der App würfelt eine Variante mit einer oder zwei Folgen:
// jeder Test stellt Anzahl, Zahl und Form selbst her. Ausgang, wo nichts anderes steht: Feintuning offen, a-Moll, Dreiklänge, Zahl 1-6 (hält alles, auch die Anzahl).
import { test, expect, answered, chooseLanguage, fromSession } from './fixture.js';
import { addChordByName, deleteChord } from './chord-helpers.js';
import { verseChorus } from './progression-helpers.js';
import de from '../../app/ui/i18n/de.js';
import en from '../../app/ui/i18n/en.js';

// ein Schlüssel, der unübersetzt auf der Seite stünde
const RAW_KEY = /^(ui|hint|tag|style|err|layer|scale|mode|category|view|group|timbre|chord|chordGroup|chordColor|groove|meter|mod|layout|ending|spice|block|richness|why)\.[A-Za-z.]+$/;
const LONG = '7.3.1.2-4.0.2.0-5.1.0.0';

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
});

const send = (page, action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
const sendAll = async (page, actions) => {
  for (const action of actions) await send(page, action);
  await answered(page);
};
const state = async (page) => { await answered(page); return fromSession(page, 'state'); };
const codes = async (page) => (await state(page)).progressions.map((p) => p.code);
const rows = (page) => page.locator('#progression-list .prog-line');
const letters = (page) => page.locator('#progression-list .prog-letter');
const chipsOf = (page, i) => page.locator(`#progression-list .prog-line[data-progression="${i}"] .prog-grid .chip:not(.add-btn)`);
const lock = (page, field, progression) => page.locator(`#mod-progression .hold[data-hold="${field}"]${progression === undefined ? '' : `[data-progression="${progression}"]`}`);
const field = (page) => page.locator('#progression-code');
const select = (page, id) => page.locator(`#${id}-select`);
const tip = (page) => page.locator('#hint-tip');
const names = (locator) => locator.allTextContents();
const toRack = async (page) => {
  await page.locator('#tune-btn').click();
  await expect(page.locator('#rack')).toBeVisible();
};
/** Ausgang: eine eingegebene Zahl (sie hält alles, auch die Anzahl), a-Moll, Dreiklänge. */
async function start(page, code = '1-6') {
  await sendAll(page, [{ action: 'setRoot', root: 'A', from: 'play' }, { action: 'setScale', scale: 'minor', from: 'play' }, { action: 'setChordColor', color: 'triads' }, { action: 'enterProgressionCode', text: code }]);
  await toRack(page);
  await expect(rows(page)).toHaveCount(code.split('-').length);
}
/** Alles frei, nur die Anzahl bleibt gehalten: zwei Zeilen bleiben, der Würfel ändert den Rest. */
async function freeButCount(page) {
  await sendAll(page, [{ action: 'releaseHolds' }, { action: 'toggleHold', field: 'count' }, { action: 'setRichness', value: 100 }]);
}
/** Die Aktionen, die die Seite von jetzt an schickt (die Antwort der Hülle zählt nicht). */
const record = (page) => page.evaluate(() => {
  window.__sent = [];
  if (window.__recording) return; // einmal einhängen, ein zweites Mal leert nur die Liste
  window.__recording = true;
  const backend = window.__JUCE__.backend;
  const emit = backend.emitEvent.bind(backend);
  backend.emitEvent = (name, data) => { if (data?.type === 'action') window.__sent.push(JSON.parse(data.json)); return emit(name, data); };
});
const sent = (page) => page.evaluate(() => window.__sent);
// ein Takt hat vier Schläge; der Cursor steht im Stand an dem Takt, den die Seite zeigt
const moveCursor = (page, bar) => page.evaluate((beats) => window.__JUCE__.backend.emitEvent('btg', { type: 'cursor', beats }), bar * 4);

test('zwei Zeilen mit den Buchstaben A und B; A ist gewählt, rechts stehen Muster 1 und seine Bausteine, der Würfel trägt „A“', async ({ page }) => {
  await start(page);
  await expect(letters(page)).toHaveText(['A', 'B']);
  await expect(letters(page).nth(0)).toHaveAttribute('aria-checked', 'true');
  await expect(letters(page).nth(1)).toHaveAttribute('aria-checked', 'false');
  expect(await names(chipsOf(page, 0))).toEqual(['Am', 'Am', 'Dm', 'E']);
  expect(await names(chipsOf(page, 1))).toEqual(['Am', 'Dm', 'E', 'Am']);
  await expect(select(page, 'pattern')).toHaveValue('1');
  await expect(page.locator('#roll-letter')).toHaveText('A');
  await expect(field(page)).toHaveValue('1.0.0.0-6.0.0.0');
  // Chips der Folge 0 liegen weiter in #progression, die der anderen in .prog-chips
  await expect(page.locator('#progression .chip')).toHaveCount(4);
  await expect(page.locator('.prog-chips[data-progression="1"] .chip')).toHaveCount(4);
});

test('Namen für Vorleser: bei mehreren Folgen Wahltasten in einer Gruppe mit Namen und je Zeile eine Gruppe „Folge X“; bei einer Folge eine benannte Gruppe und keine Buchstaben', async ({ page }) => {
  await start(page);
  const list = page.locator('#progression-list');
  await expect(list).toHaveAttribute('role', 'radiogroup');
  await expect(list).toHaveAccessibleName(de['ui.chords']);
  await expect(letters(page).nth(0)).toHaveAttribute('role', 'radio');
  await expect(letters(page).nth(0)).toHaveAccessibleName('Folge A');
  await expect(letters(page).nth(1)).toHaveAccessibleName('Folge B');
  await expect(page.locator('#progression')).toHaveAccessibleName('Folge A');
  await expect(page.locator('.prog-chips[data-progression="1"]')).toHaveAccessibleName('Folge B');
  // nur die gewählte Wahltaste ist in der Tabfolge
  await expect(letters(page).nth(0)).toHaveAttribute('tabindex', '0');
  await expect(letters(page).nth(1)).toHaveAttribute('tabindex', '-1');
  // eine Folge: genau eine benannte Gruppe um die Chips, keine Wahltasten, keine Radiogruppe
  await sendAll(page, [{ action: 'setProgressionCount', count: 1 }]);
  await expect(rows(page)).toHaveCount(1);
  await expect(letters(page)).toHaveCount(0);
  await expect(page.locator('#progression-list [role="radiogroup"], #progression-list [role="radio"]')).toHaveCount(0);
  await expect(list).not.toHaveAttribute('role', /.*/);
  await expect(page.locator('#progression')).toHaveAccessibleName(de['ui.chords']);
  expect(await page.locator('#progression-list [role="group"]').count()).toBe(1);
});

test('Klick auf B: rechts stehen die Bausteine von B; „Aufteilung“ ändert nur B, ihr Schloss ist an, zurück auf A ist es dort aus', async ({ page }) => {
  await start(page);
  await letters(page).nth(1).click();
  await expect(letters(page).nth(1)).toHaveAttribute('aria-checked', 'true');
  await expect(select(page, 'pattern')).toHaveValue('6');
  await expect(page.locator('#roll-letter')).toHaveText('B');
  await sendAll(page, [{ action: 'releaseHolds' }]);
  await select(page, 'layout').selectOption({ label: 'breit' });
  await answered(page);
  await expect(field(page)).toHaveValue('1.0.0.0-6.1.0.0');
  expect((await codes(page))).toEqual([[1, 0, 0, 0], [6, 1, 0, 0]]);
  await expect(lock(page, 'layout')).toHaveAttribute('aria-pressed', 'true');
  await letters(page).nth(0).click();
  await expect(select(page, 'layout')).toHaveValue('0');
  await expect(lock(page, 'layout')).toHaveAttribute('aria-pressed', 'false');
  const { progressions } = await state(page);
  expect(progressions.map((p) => p.held.layout)).toEqual([false, true]);
});

test('die Schlösser der Bausteine gelten der gewählten Folge (data-progression), das der Akkorde je Zeile', async ({ page }) => {
  await start(page);
  await sendAll(page, [{ action: 'releaseHolds' }]);
  await record(page);
  await letters(page).nth(1).click();
  await lock(page, 'ending').click();
  await lock(page, 'chords', 0).click();
  await lock(page, 'count').click();
  await answered(page);
  expect(await sent(page)).toEqual([{ action: 'toggleHold', field: 'ending', progression: 1 }, { action: 'toggleHold', field: 'chords', progression: 0 }, { action: 'toggleHold', field: 'count' }]);
  const { progressions, held } = await state(page);
  expect(progressions.map((p) => p.held.ending)).toEqual([false, true]);
  expect(progressions.map((p) => p.held.chords)).toEqual([true, false]);
  expect(held.count).toBe(true);
  await expect(lock(page, 'chords', 0)).toHaveAttribute('aria-pressed', 'true');
  await expect(lock(page, 'chords', 1)).toHaveAttribute('aria-pressed', 'false');
});

test('eine Folge ohne Zahl: die vier Schlösser der Bausteine sind gesperrt statt wirkungslos, das der Akkorde nicht', async ({ page }) => {
  await start(page);
  await letters(page).nth(1).click();
  for (const f of ['pattern', 'layout', 'ending', 'spice']) await expect(lock(page, f), f).toBeEnabled();
  // so meldet es der Kern für eine Folge, die ein Profil ohne Zahl brachte
  await page.evaluate(async () => {
    const { session } = await import('./session.js');
    const next = structuredClone(session.state);
    next.progressions[1].code = null;
    window.__JUCE__.backend.emitByBackend('state', JSON.stringify({ json: JSON.stringify(next) }));
  });
  for (const f of ['pattern', 'layout', 'ending', 'spice']) await expect(lock(page, f), f).toBeDisabled();
  // ein Schloss, das sich nicht klicken lässt, verspricht keinen Klick: es trägt den Hinweis des gesperrten Felds, zu dem es gehört
  for (const f of ['pattern', 'layout', 'ending', 'spice']) {
    await expect(lock(page, f), f).toHaveAttribute('data-i18n-hint', 'hint.blocksLocked');
    await expect(lock(page, f), f).toHaveAttribute('aria-description', de['hint.blocksLocked']);
  }
  await expect(lock(page, 'chords', 1)).toBeEnabled();
  await expect(lock(page, 'chords', 1)).toHaveAttribute('data-i18n-hint', /^hint\.hold(On|Off)$/);
  await expect(lock(page, 'count')).toBeEnabled();
  await letters(page).nth(0).click();
  for (const f of ['pattern', 'layout', 'ending', 'spice']) {
    await expect(lock(page, f), f).toBeEnabled();
    await expect(lock(page, f), f).toHaveAttribute('data-i18n-hint', /^hint\.hold(On|Off)$/);
  }
  // eine von Hand geänderte Folge, die noch ihre Zahl hat: ihre Auswahlen sind gesperrt und zeigen keinen Wert, die Schlösser ebenso
  await sendAll(page, [{ action: 'enterProgressionCode', text: '1-6' }, { action: 'removeChord', index: 0, progression: 0 }]);
  expect((await state(page)).progressions[0].code).toEqual([1, 0, 0, 0]);
  for (const f of ['pattern', 'layout', 'ending', 'spice']) {
    await expect(lock(page, f), f).toBeDisabled();
    await expect(lock(page, f), f).toHaveAttribute('data-i18n-hint', 'hint.blocksLocked');
  }
  await expect(lock(page, 'chords', 0)).toBeEnabled();
});

test('der Würfel im Baustein würfelt nur die gewählte Folge (er schickt ihren Index), der der Kopfleiste alle Folgen (ohne Index) und die Anzahl bleibt', async ({ page }) => {
  await start(page);
  await freeButCount(page); // A ist frei: sie bleibt nur, weil der Würfel im Baustein allein B würfelt
  await letters(page).nth(1).click();
  await expect(page.locator('#roll-progression')).toHaveAttribute('data-i18n-hint', 'hint.rollOne');
  await expect(page.locator('#play-code-roll')).toHaveAttribute('data-i18n-hint', 'hint.roll');
  // die zwei Würfel tun Verschiedenes und tragen verschiedene Namen: im Baustein der der gewählten Folge
  await expect(page.locator('#roll-progression')).toHaveAccessibleName(de['ui.rollLetter'].replace('{letter}', 'B'));
  await expect(page.locator('#play-code-roll')).toHaveAccessibleName(de['ui.rollAll']);
  const [a0] = await codes(page);
  const seen = new Set();
  await record(page);
  for (let i = 0; i < 20; i++) {
    await page.locator('#roll-progression').click();
    const [a, b] = await codes(page);
    expect(a).toEqual(a0);
    seen.add(JSON.stringify(b));
  }
  expect(seen.size, 'B wechselt').toBeGreaterThan(1);
  expect((await sent(page)).every((a) => a.action === 'rollProgression' && a.progression === 1)).toBe(true);
  // die Kopfleiste: beide, 20 Klicks, alles frei bis auf die Anzahl
  await sendAll(page, [{ action: 'releaseHolds' }, { action: 'toggleHold', field: 'count' }]);
  await record(page);
  const as = new Set(), bs = new Set();
  for (let i = 0; i < 20; i++) {
    await page.locator('#play-code-roll').click();
    const [a, b] = await codes(page);
    as.add(JSON.stringify(a));
    bs.add(JSON.stringify(b));
  }
  expect(as.size, 'A wechselt').toBeGreaterThan(1);
  expect(bs.size, 'B wechselt').toBeGreaterThan(1);
  expect((await sent(page)).every((a) => a.action === 'rollProgression' && !('progression' in a))).toBe(true);
  await expect(rows(page)).toHaveCount(2);
});

test('mit einer Folge schickt der Würfel im Baustein Index 0 und trägt keinen Buchstaben', async ({ page }) => {
  await start(page);
  await sendAll(page, [{ action: 'setProgressionCount', count: 1 }, { action: 'releaseHolds' }]);
  await expect(page.locator('#roll-letter')).toHaveText('');
  await expect(page.locator('#roll-progression')).toHaveAccessibleName(de['ui.rollProgression']); // ohne Buchstaben der alte Name
  await record(page);
  await page.locator('#roll-progression').click();
  await answered(page);
  expect(await sent(page)).toEqual([expect.objectContaining({ action: 'rollProgression', progression: 0 })]);
});

test('Pfeiltasten in der Gruppe der Buchstaben wechseln die gewählte Folge; Entf auf einem Akkord von B wählt B und entfernt ihn', async ({ page }) => {
  await start(page);
  await letters(page).nth(0).focus();
  await page.keyboard.press('ArrowRight');
  await expect(letters(page).nth(1)).toHaveAttribute('aria-checked', 'true');
  await expect(letters(page).nth(1)).toBeFocused();
  await expect(letters(page).nth(1)).toHaveAttribute('tabindex', '0');
  await expect(letters(page).nth(0)).toHaveAttribute('tabindex', '-1');
  await expect(select(page, 'pattern')).toHaveValue('6');
  await page.keyboard.press('ArrowLeft');
  await expect(letters(page).nth(0)).toHaveAttribute('aria-checked', 'true');
  await expect(letters(page).nth(0)).toBeFocused();
  await page.keyboard.press('ArrowLeft'); // im Kreis
  await expect(letters(page).nth(1)).toHaveAttribute('aria-checked', 'true');
  await letters(page).nth(0).click();
  await record(page);
  await deleteChord(page, chipsOf(page, 1).nth(1));
  await answered(page);
  await expect(letters(page).nth(1)).toHaveAttribute('aria-checked', 'true');
  expect(await sent(page)).toEqual([{ action: 'removeChord', index: 1, progression: 1 }]);
  await expect(field(page)).toHaveValue('1.0.0.0-*');
  expect(await names(chipsOf(page, 1))).toEqual(['Am', 'E', 'Am']);
  expect(await names(chipsOf(page, 0))).toEqual(['Am', 'Am', 'Dm', 'E']);
  await expect(lock(page, 'chords', 1)).toHaveAttribute('aria-pressed', 'true');
  await expect(lock(page, 'chords', 0)).toHaveAttribute('aria-pressed', 'false');
});

test('„+“ steht hinter dem letzten Chip der gewählten Folge und hängt dort an', async ({ page }) => {
  await start(page);
  const after = async (i) => page.locator('#add-btn').evaluate((add, index) => {
    const row = add.closest('.prog-line');
    const chips = [...row.querySelectorAll('.prog-grid .chip:not(.add-btn)')];
    const [a, l] = [add.getBoundingClientRect(), chips.at(-1).getBoundingClientRect()];
    return { row: Number(row.dataset.progression), index, behind: a.top > l.top ? a.left < l.left : a.left > l.left };
  }, i);
  expect(await after(0)).toMatchObject({ row: 0, behind: true });
  await letters(page).nth(1).click();
  expect(await after(1)).toMatchObject({ row: 1, behind: true });
  await record(page);
  await addChordByName(page, 'Dm');
  await answered(page);
  expect((await sent(page)).at(-1)).toMatchObject({ action: 'addChord', progression: 1 });
  expect(await names(chipsOf(page, 1))).toEqual(['Am', 'Dm', 'E', 'Am', 'Dm']);
  expect(await names(chipsOf(page, 0))).toEqual(['Am', 'Am', 'Dm', 'E']);
  expect((await state(page)).progressions.map((p) => p.held.chords)).toEqual([false, true]);
  expect(await after(1)).toMatchObject({ row: 1, behind: true });
});

test('Schalter „Folgen“: 3 gibt drei Zeilen und hält die Anzahl, 1 lässt eine Zeile ohne Buchstaben; er schickt nur bei einer Änderung; sinkt die Anzahl unter die gewählte Folge, steht A rechts', async ({ page }) => {
  await start(page);
  await sendAll(page, [{ action: 'releaseHolds' }]);
  await expect(lock(page, 'count')).toHaveAttribute('aria-pressed', 'false');
  await record(page);
  await page.locator('#count input[value="2"]').click(); // schon so: nichts zu schicken
  await page.locator('#count input[value="3"]').click();
  await answered(page);
  expect(await sent(page)).toEqual([{ action: 'setProgressionCount', count: 3 }]);
  await expect(rows(page)).toHaveCount(3);
  await expect(letters(page)).toHaveText(['A', 'B', 'C']);
  await expect(page.locator('#count input[value="3"]')).toBeChecked();
  await expect(lock(page, 'count')).toHaveAttribute('aria-pressed', 'true');
  expect((await state(page)).held.count).toBe(true);
  await letters(page).nth(2).click();
  await expect(page.locator('#roll-letter')).toHaveText('C');
  await page.locator('#count input[value="1"]').click();
  await expect(rows(page)).toHaveCount(1);
  await expect(letters(page)).toHaveCount(0);
  await expect(page.locator('#roll-letter')).toHaveText('');
  expect((await field(page).inputValue()).split('-')).toHaveLength(1);
  // war B gewählt und die Anzahl sinkt auf 1, zeigt die rechte Seite A (auch wenn B später wiederkommt)
  await page.locator('#count input[value="2"]').click();
  await expect(letters(page)).toHaveCount(2);
  await letters(page).nth(1).click();
  await page.locator('#count input[value="1"]').click();
  await expect(rows(page)).toHaveCount(1);
  await expect(select(page, 'pattern')).toHaveValue(String((await codes(page))[0][0]));
  await page.locator('#count input[value="2"]').click();
  await expect(letters(page).nth(0)).toHaveAttribute('aria-checked', 'true');
  // das Schloss neben ihm hält die Anzahl, die die Sitzung schon hat, ohne sie zu ändern
  await sendAll(page, [{ action: 'releaseHolds' }]);
  await record(page);
  await lock(page, 'count').click();
  await answered(page);
  expect(await sent(page)).toEqual([{ action: 'toggleHold', field: 'count' }]);
});

test('beim Spielen: der Buchstabe der klingenden Folge trägt „sounding“; im Refrain hat ein Chip von B die Rolle „now“, im letzten Takt davor „next“', async ({ page }) => {
  await start(page);
  await verseChorus(page);
  // die Rollen im Stand am Cursor: Takt 8 ist der erste Takt des Refrains, Takt 7 der letzte der Strophe
  await moveCursor(page, 7);
  await expect(chipsOf(page, 1).first()).toHaveClass(/role-next/);
  expect(await chipsOf(page, 0).evaluateAll((els) => els.map((el) => [...el.classList].find((c) => c.startsWith('role-'))))).toContain('role-now');
  await moveCursor(page, 8);
  await expect(chipsOf(page, 1).first()).toHaveClass(/role-now/);
  await expect(letters(page).nth(0)).not.toHaveClass(/sounding/); // im Stand leuchtet keine
  await page.locator('#play-go').click();
  await expect(letters(page).nth(1)).toHaveClass(/sounding/, { timeout: 10_000 });
  await expect(letters(page).nth(0)).not.toHaveClass(/sounding/);
  await expect(chipsOf(page, 1).first()).toHaveAttribute('aria-current', 'true');
  await page.locator('#play-go').click();
});

test('eine Folge, die kein Teil spielt, ist gedämpft und trägt den Hinweis; ohne Liedform tragen B und C den anderen', async ({ page }) => {
  await start(page, '1-6-16');
  await verseChorus(page); // A und B werden gespielt, C keine Bridge
  const hintOf = (i) => rows(page).nth(i);
  await expect(hintOf(2)).toHaveAttribute('data-i18n-hint', 'hint.silent');
  await expect(hintOf(2)).toHaveClass(/silent/);
  await expect(hintOf(2)).toHaveAttribute('aria-description', de['hint.silent']);
  await expect(hintOf(0)).not.toHaveAttribute('data-i18n-hint', /.*/);
  await expect(hintOf(1)).not.toHaveAttribute('data-i18n-hint', /.*/);
  expect(Number(await chipsOf(page, 2).first().evaluate((el) => getComputedStyle(el).opacity))).toBeLessThan(1);
  expect(await chipsOf(page, 2).first().evaluate((el) => getComputedStyle(el).outlineStyle), 'nicht nur gedämpft').toBe('dashed');
  expect(Number(await chipsOf(page, 0).first().evaluate((el) => getComputedStyle(el).opacity))).toBe(1);
  await chipsOf(page, 2).first().hover();
  await expect(tip(page)).toBeVisible();
  expect(await tip(page).locator('p').allTextContents(), 'der Hinweis des Akkords, dahinter der der Zeile').toEqual([de['hint.chord'], de['hint.silent']]);
  await page.mouse.move(5, 300);
  await sendAll(page, [{ action: 'setFormTemplate', template: 'off' }]);
  for (const i of [1, 2]) {
    await expect(hintOf(i)).toHaveAttribute('data-i18n-hint', 'hint.silentNoForm');
    await expect(hintOf(i)).toHaveClass(/silent/);
  }
  await expect(hintOf(0)).not.toHaveClass(/silent/);
  // Folge C wird gespielt, sobald ein Teil sie hat
  await verseChorus(page);
  await sendAll(page, [{ action: 'editPart', field: 'progression', value: 2 }]);
  await expect(hintOf(2)).not.toHaveClass(/silent/);
  await expect(hintOf(1)).toHaveClass(/silent/);
});

test('Zahl: das Feld zeigt drei Gruppen ganz; eine eingegebene Zahl mit drei Gruppen gibt drei Zeilen; ein gezeigtes „*“ schickt nichts', async ({ page }) => {
  await start(page, LONG);
  await expect(field(page)).toHaveValue(LONG);
  expect(await field(page).evaluate((el) => el.scrollWidth <= el.clientWidth)).toBe(true);
  await expect(field(page)).toHaveAttribute('maxlength', '64');
  await expect(letters(page)).toHaveText(['A', 'B', 'C']);
  // eine Folge von Hand: ihre Gruppe ist „*“; das Feld zeigt sie, und dieselbe Eingabe schickt nichts (der Kern lehnte sie ab)
  await letters(page).nth(1).click();
  await deleteChord(page, chipsOf(page, 1).first());
  await answered(page);
  await expect(field(page)).toHaveValue('7.3.1.2-*-5.1.0.0');
  await record(page);
  await field(page).focus();
  await field(page).press('Enter');
  await field(page).blur();
  await answered(page);
  expect(await sent(page)).toEqual([]);
  const refusals = (await state(page)).refusals;
  // ein geänderter Text mit „*“ geht hin und wird mit dem Hinweis abgelehnt
  await field(page).fill('7.3.1.2-*-4.1.0.0');
  await field(page).press('Enter');
  await answered(page);
  expect((await sent(page)).map((a) => a.action)).toEqual(['enterProgressionCode']);
  expect((await state(page)).refusals).toBe(refusals + 1);
  await expect(page.locator('#tuning-message')).toHaveText(de['ui.codeInvalid']);
  await expect(field(page)).toHaveValue('7.3.1.2-*-5.1.0.0');
});

for (const lang of ['de', 'en']) {
  test(`Kopfleiste von 1280 bis 1600 px (${lang}) mit drei Gruppen: eine Zeile; wo die Zahl gekürzt ist, endet sie auf „…“ und der Hinweis zeigt die ganze`, async ({ page }) => {
    test.setTimeout(120_000);
    await start(page, LONG);
    if (lang === 'en') await chooseLanguage(page, 'en');
    const code = page.locator('#play-code');
    let cut = 0;
    for (const width of [1280, 1360, 1440, 1520, 1600]) {
      await page.setViewportSize({ width, height: 900 });
      await expect.poll(() => page.locator('.play-head').evaluate((el) => el.getBoundingClientRect().height), `${width}`).toBeLessThan(60);
      const text = (await code.textContent()).trim();
      if (text.endsWith('…')) {
        cut++;
        expect(LONG.startsWith(text.slice(0, -1)), `${width}: ${text}`).toBe(true);
        await code.hover();
        await expect(tip(page), `${width}`).toHaveText(LONG);
        await page.mouse.move(5, 300);
        await expect(tip(page)).toBeHidden();
      } else {
        expect(text, `${width}`).toBe(LONG);
        await expect(code).toHaveAttribute('data-i18n-hint', 'hint.codeHead');
      }
      expect(await page.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth), `${width}`).toBe(true);
    }
    expect(cut, 'bei 1280 px reicht der Platz nicht').toBeGreaterThan(0);
    // beim Spielen wird die Leiste nicht zweizeilig
    await page.setViewportSize({ width: 1280, height: 900 });
    await page.locator('#play-go').click();
    await expect(page.locator('#play-position')).toHaveText(/\d+ \S+ \d+$/, { timeout: 10_000 });
    expect(await page.locator('.play-head').evaluate((el) => el.getBoundingClientRect().height)).toBeLessThan(60);
    await page.locator('#play-go').click();
  });
}

test('Platz: drei Folgen zu je acht Takten bei 1600 px, jede in einer Zeile, die Liste scrollt höchstens um die Kosten der zweiten Zeile der Fußzeile; 32 Takte bei 1280 px: nur die Liste scrollt, senkrecht', async ({ page }) => {
  await page.setViewportSize({ width: 1600, height: 900 });
  await start(page, '1.1-6.1-16.1');
  expect((await state(page)).progressions.length).toBe(3);
  const scrolls = () => page.evaluate(() => {
    const over = (el) => ({ y: el.scrollHeight - el.clientHeight, x: el.scrollWidth - el.clientWidth });
    return { module: over(document.getElementById('mod-progression')), list: over(document.getElementById('progression-list')) };
  });
  for (const [i, { length }] of (await state(page)).track.progressions.entries()) {
    expect(length, `Folge ${i}`).toBeLessThanOrEqual(8);
    expect(await chipsOf(page, i).evaluateAll((els) => new Set(els.map((el) => Math.round(el.getBoundingClientRect().top))).size), `Folge ${i}`).toBe(1);
  }
  const fit = await scrolls();
  expect(fit.module.y).toBeLessThanOrEqual(0);
  // Gemessen bei 1600 px (Fenster 1600 × 900): Die Spalte der Akkorde ist nur 372 px breit; Akkordfarbe, Folgen und „▶“ mit dem Schalter brauchen mehr als eine Zeile, die Fußzeile
  // bricht um und ist dann 123 statt 65 px hoch (+58 px: die zweite Zeile 49 px und der Abstand). Das Modul hat eine feste Höhe, die Liste gibt die 58 px ab und scrollt bei drei
  // Folgen zu je acht Takten (mit „+“ in der zweiten Zeile) um 42 px. Das ist gewollt (senkrecht darf sie, waagerecht nie); die Grenze ist eine Zeile der Liste (44 px und 4 px
  // Abstand = 48 px), mehr dürfte der Umbruch nicht kosten.
  expect(fit.list.y).toBeLessThanOrEqual(48);
  expect(fit.list.x).toBeLessThanOrEqual(0);
  // eine Folge von Hand auf 32 Takte
  await page.setViewportSize({ width: 1280, height: 900 });
  await letters(page).nth(1).click();
  const room = 32 - (await state(page)).track.progressions[1].length;
  await sendAll(page, Array.from({ length: room }, () => ({ action: 'addChord', root: 'A', quality: 'min', progression: 1 })));
  await expect(chipsOf(page, 1)).toHaveCount(32);
  const full = await scrolls();
  expect(full.list.y, 'die Liste scrollt senkrecht').toBeGreaterThan(0);
  expect(full.list.x).toBeLessThanOrEqual(0);
  expect(full.module.y).toBeLessThanOrEqual(0);
  expect(full.module.x).toBeLessThanOrEqual(0);
  expect(await page.locator('#progression-list').evaluate((el) => getComputedStyle(el).overflowY)).toBe('auto');
  expect(await page.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth)).toBe(true);
  expect(await page.locator('#rack .module').evaluateAll((els) => els.filter((el) => el.scrollHeight > el.clientHeight || el.scrollWidth > el.clientWidth).map((el) => el.id))).toEqual([]);
});

test('lange Namen (C♯m7♭5 in passender Tonart) und ein geteilter Takt bleiben im Feld ihres Chips, in jeder Folge', async ({ page }) => {
  await start(page);
  await sendAll(page, [{ action: 'setRoot', root: 'F#', from: 'play' }, { action: 'setScale', scale: 'minor', from: 'play' }, { action: 'releaseHolds' }]);
  const { chordOptions } = await fromSession(page, 'derived');
  const long = chordOptions.flatMap((o) => o.qualities.map((q) => ({ root: o.root, quality: q, name: o.names[q] }))).sort((a, b) => b.name.length - a.name.length);
  expect(long[0].name.length).toBeGreaterThanOrEqual(6);
  await letters(page).nth(1).click();
  await sendAll(page, [{ action: 'addChord', root: long[0].root, quality: long[0].quality, progression: 1 }, { action: 'addChord', root: long[1].root, quality: long[1].quality, half: true, progression: 1 },
    { action: 'addChord', root: long[0].root, quality: long[0].quality, progression: 0 }]);
  for (const i of [0, 1]) {
    const fits = await chipsOf(page, i).evaluateAll((els) => els.map((el) => {
      const [b, g] = [el.getBoundingClientRect(), el.closest('.prog-grid').getBoundingClientRect()];
      return { text: el.textContent, inside: b.left >= g.left - 1 && b.right <= g.right + 1, noOverflow: el.scrollWidth <= el.clientWidth + 1 };
    }));
    for (const f of fits) expect(f, `Folge ${i}`).toMatchObject({ inside: true, noOverflow: true });
  }
  expect((await names(chipsOf(page, 1))).some((n) => n.includes(' '))).toBe(true); // der geteilte Takt
});

test('Startseite: „A: Am – Am – Dm – E · B: Am – Dm – E – Am“, „andere Folge“ würfelt alle Folgen (ohne Index); mit einer Folge die Akkorde ohne Buchstaben', async ({ page }) => {
  await sendAll(page, [{ action: 'setRoot', root: 'A', from: 'play' }, { action: 'setScale', scale: 'minor', from: 'play' }, { action: 'setChordColor', color: 'triads' }, { action: 'enterProgressionCode', text: '1-6' }]);
  await expect(page.locator('#start')).toBeVisible();
  await expect(page.locator('#chords')).toHaveText('A: Am – Am – Dm – E · B: Am – Dm – E – Am');
  await sendAll(page, [{ action: 'releaseHolds' }]);
  await record(page);
  await page.locator('#new-progression').click();
  await answered(page);
  expect(await sent(page)).toEqual([expect.objectContaining({ action: 'rollProgression' })]);
  expect('progression' in (await sent(page))[0]).toBe(false);
  await sendAll(page, [{ action: 'setProgressionCount', count: 1 }, { action: 'setChordColor', color: 'triads' }, { action: 'enterProgressionCode', text: '1' }]);
  await expect(page.locator('#chords')).toHaveText('Am – Am – Dm – E');
  await sendAll(page, [{ action: 'enterProgressionCode', text: LONG }]);
  await expect(page.locator('#chords')).toContainText('C: ');
  await expect(page.locator('#start-code')).toHaveText(LONG);
});

test('Englisch: kein Text des Bausteins ist ein roher Schlüssel; Namen und Hinweise der Folgen sind übersetzt', async ({ page }) => {
  await start(page, '1-6-16');
  await verseChorus(page);
  await chooseLanguage(page, 'en');
  await expect(letters(page).nth(0)).toHaveAccessibleName('Progression A');
  await expect(page.locator('#progression-list')).toHaveAccessibleName(en['ui.chords']);
  await expect(page.locator('#count-title')).toHaveText(en['ui.count']);
  await expect(page.locator('#count-title')).toHaveAttribute('aria-description', en['hint.count']);
  await expect(letters(page).nth(0)).toHaveAttribute('aria-description', en['hint.pickProgression']);
  await expect(page.locator('#roll-progression')).toHaveAttribute('aria-description', en['hint.rollOne']);
  await expect(page.locator('#play-code-roll')).toHaveAttribute('aria-description', en['hint.roll']);
  await expect(page.locator('#release-holds')).toHaveAttribute('aria-description', en['hint.release']);
  await expect(rows(page).nth(2)).toHaveAttribute('aria-description', en['hint.silent']);
  const texts = await page.locator('#mod-progression').evaluate((root) => [...root.querySelectorAll('*')].flatMap((el) => [
    ...[...el.childNodes].filter((n) => n.nodeType === 3).map((n) => n.textContent), el.getAttribute('aria-label'), el.getAttribute('aria-description'), el.getAttribute('title'),
  ]).filter(Boolean).map((s) => s.trim()));
  for (const text of texts) expect(RAW_KEY.test(text), text).toBe(false);
  for (const key of ['ui.count', 'hint.count', 'ui.progressionLetter', 'hint.pickProgression', 'hint.rollOne', 'hint.roll', 'hint.silent', 'hint.silentNoForm', 'hint.release']) expect(en[key], key).not.toBe(de[key]);
});

test('bei laufender Wiedergabe bleibt die offene Liste einer Auswahl offen (die Seite zeichnet sich je Schlag neu)', async ({ page }) => {
  await start(page);
  await verseChorus(page);
  await letters(page).nth(1).click();
  await page.locator('#play-go').click();
  await expect(page.locator('#play-position')).toHaveText(/\d+ \S+ \d+$/, { timeout: 10_000 });
  await select(page, 'layout').click({ force: true });
  const list = page.locator('.lcd-select:has(#layout-select) .lcd-list');
  await expect(list).toBeVisible();
  await page.waitForTimeout(1500); // gut vier Schläge
  await expect(list).toBeVisible();
  await expect(letters(page).nth(1)).toHaveAttribute('aria-checked', 'true');
  await page.keyboard.press('Escape');
  await page.locator('#play-go').click();
});

test('Tastaturfokus auf dem Schloss der Akkorde und auf dem gewählten Buchstaben der ersten Zeile: der Ring liegt in der Liste und wird nicht abgeschnitten', async ({ page }) => {
  await start(page);
  const ringIn = (target) => target.evaluate((el) => {
    const s = getComputedStyle(el);
    const [b, list] = [el.getBoundingClientRect(), document.getElementById('progression-list').getBoundingClientRect()];
    const out = parseFloat(s.outlineWidth) + parseFloat(s.outlineOffset);
    return { top: b.top - out - list.top, left: b.left - out - list.left, style: s.outlineStyle };
  });
  // zwei Folgen: Tab vom gewählten Buchstaben zum Schloss darunter (mit der Tastatur, damit der Fokus als sichtbar gilt)
  await letters(page).nth(0).focus();
  await page.keyboard.press('Shift+Tab');
  await page.keyboard.press('Tab');
  await expect(letters(page).nth(0)).toBeFocused();
  const letterFocus = await ringIn(letters(page).nth(0));
  await page.keyboard.press('Tab');
  await expect(lock(page, 'chords', 0)).toBeFocused();
  const lockRing = await ringIn(lock(page, 'chords', 0));
  await sendAll(page, [{ action: 'setProgressionCount', count: 1 }]);
  await expect(letters(page)).toHaveCount(0);
  await lock(page, 'chords', 0).focus();
  await page.keyboard.press('Shift+Tab');
  await page.keyboard.press('Tab');
  const lockAlone = await ringIn(lock(page, 'chords', 0));
  for (const [what, r] of [['Schloss', lockRing], ['Schloss der einen Folge', lockAlone], ['Buchstabe', letterFocus]]) {
    expect(r.style, what).not.toBe('none');
    expect(r.top, `${what}: oben nicht abgeschnitten`).toBeGreaterThanOrEqual(0);
    expect(r.left, `${what}: links nicht abgeschnitten`).toBeGreaterThanOrEqual(0);
  }
});
