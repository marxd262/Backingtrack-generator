// Die Folge anhören, ändern, entfernen (geführte Akkordauswahl, Task 6; Entwurf docs/superpowers/specs/2026-12-09-akkordauswahl-design.md, Abschnitt 5; native/PROTOKOLL.md
// Abschnitt 3, 4 und 7): echte Seite der App. Ein Klick auf einen Akkord der Folge spielt ihn an, ein Doppelklick oder F2 öffnet die Liste zum Ändern, Entf entfernt ihn;
// ein geteilter Takt hat zwei Klickflächen; „▶“ und der Schalter „Band | Akkorde“ stehen in der Fußzeile des Panels. Ausgang: a-Moll, Dreiklänge, die Folge Am F C G (alles
// als Aktionen gesetzt, nichts von der gewürfelten Variante angenommen). Mitgeschrieben wird, was die Seite der Hülle schickt (`window.__rec`). Die App ist stumm:
// Vorschauen laufen und werden gemessen, nichts erreicht die Lautsprecher.
import { test, expect, answered, chooseLanguage, fromSession, settled } from './fixture.js';
import { barsOfA, send, state, record, posts, previews, actions } from './chord-helpers.js';
import de from '../../app/ui/i18n/de.js';
import en from '../../app/ui/i18n/en.js';

const RAW_KEY = /^(ui|guide|hint|mode|chord|chordGroup|chordColor|scale)\.[A-Za-z.]+$/;
const TIMEOUT = 15_000;

test.use({ locale: 'de-DE' });

const pop = (page) => page.locator('#add-pop');
const rows = (page) => page.locator('#add-pop .guide-row');
const row = (page, name) => page.locator('#add-pop .guide-row', { has: page.locator('.guide-name', { hasText: new RegExp(`^${name}$`) }) });
const chips = (page) => page.locator('#progression .chip');
const chip = (page, k) => chips(page).nth(k);
const halves = (page, k) => chip(page, k).locator('.chip-half');
const lock = (page) => page.locator('#mod-progression .hold[data-hold="chords"]');
const engine = (page) => fromSession(page, 'engine');
const title = (page) => pop(page).locator('.guide-title');
const nextFrame = (page) => page.evaluate(() => new Promise((resolve) => requestAnimationFrame(() => requestAnimationFrame(resolve))));

// a-Moll, Dreiklänge, eine Folge aus diesen Akkorden ([Grundton, Art, ob in die zweite Hälfte des letzten Takts]), schnell (200 bpm: ein Takt 1,2 s); danach wird mitgeschrieben
async function begin(page, chords = [['A', 'min'], ['F', 'maj'], ['C', 'maj'], ['G', 'maj']], { tempo = 200 } = {}) {
  for (const a of [{ action: 'setProgressionCount', count: 1 }, { action: 'setRoot', root: 'A', from: 'play' }, { action: 'setScale', scale: 'minor', from: 'play' },
    { action: 'setChordColor', color: 'triads' }, { action: 'setTempo', bpm: tempo, from: 'play' }]) await send(page, a);
  await answered(page);
  // auf einen ganzen Takt herunter (ein geteilter Takt verliert erst seinen zweiten Akkord), dann die Akkorde
  for (;;) {
    const bars = barsOfA((await state(page)).track);
    if (bars.length === 1 && !bars[0].change) break;
    await send(page, { action: 'removeChord', progression: 0, index: 0 });
    await answered(page);
  }
  const [[root, quality]] = chords;
  await send(page, { action: 'replaceChord', progression: 0, index: 0, root, quality });
  for (const [r, q, half] of chords.slice(1)) await send(page, { action: 'addChord', progression: 0, root: r, quality: q, ...(half ? { half: true } : {}) });
  await answered(page);
  await expect(chips(page)).toHaveCount(chords.filter((c) => !c[2]).length);
  await record(page);
}

// eine zweite Folge B (hinter A in track.bars) aus diesen Akkorden, als Aktionen gesetzt wie A in begin(): auf einen ganzen Takt herunter, dann die Akkorde
const chipsB = (page) => page.locator('.prog-chips[data-progression="1"] .chip');
async function withB(page, chords = [['A', 'min'], ['F', 'maj'], ['C', 'maj']]) {
  await send(page, { action: 'setProgressionCount', count: 2 });
  await answered(page);
  for (;;) {
    const { track } = await state(page);
    const bars = track.bars.slice(track.progressions[1].start, track.progressions[1].start + track.progressions[1].length);
    if (bars.length === 1 && !bars[0].change) break;
    await send(page, { action: 'removeChord', progression: 1, index: 0 });
    await answered(page);
  }
  const [[root, quality]] = chords;
  await send(page, { action: 'replaceChord', progression: 1, index: 0, root, quality });
  for (const [r, q] of chords.slice(1)) await send(page, { action: 'addChord', progression: 1, root: r, quality: q });
  await answered(page);
  await expect(chipsB(page)).toHaveCount(chords.length);
}

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.locator('#tune-btn').click();
  await expect(page.locator('#rack')).toBeVisible();
});

// was von #progression an Klassen `role-now` trägt, nacheinander (der Index des Felds mit role-now, -1: keines); `root`: die Zeile der Folge
const watchMarks = (page, selector = '#progression') => page.evaluate((sel) => {
  const fields = () => [...document.querySelectorAll(`${sel} .chip`)];
  const read = () => fields().findIndex((c) => c.classList.contains('role-now'));
  const marks = (window.__marks = [read()]);
  window.__classes = [fields().map((c) => c.className).join('|')];
  new MutationObserver(() => {
    const i = read();
    if (i !== marks.at(-1)) marks.push(i);
    const now = fields().map((c) => c.className).join('|');
    if (now !== window.__classes.at(-1)) window.__classes.push(now);
  }).observe(document.querySelector(sel), { subtree: true, attributes: true, attributeFilter: ['class'], childList: true });
}, selector);

// ab jetzt hält die Tür der Seite jede Nachricht `preview` zurück (`window.__held`); `window.__emit` ist die Tür davor, mit ihr stellt der Test sie wieder her
const holdPreviews = (page) => page.evaluate(() => {
  const backend = window.__JUCE__.backend;
  const emit = (window.__emit = backend.emitEvent);
  window.__held = [];
  backend.emitEvent = (name, data) => (data?.type === 'preview' ? void window.__held.push([name, data]) : emit.call(backend, name, data));
});

test('ein Klick auf einen Akkord spielt ihn einzeln an: eine Vorschau mit Stelle und ohne Akkord, die Liste bleibt zu, nichts wird entfernt', async ({ page }) => {
  await begin(page);
  const before = (await state(page)).track.bars;
  await chip(page, 1).click();
  expect(await previews(page)).toEqual([{ kind: 'chord', progression: 0, at: 1 }]);
  await settled(page);
  await expect(pop(page)).toBeHidden();
  expect((await posts(page, 'chordGuide')).length).toBe(0);
  expect((await posts(page, 'action')).length).toBe(0);
  expect((await state(page)).track.bars).toEqual(before);
  await expect(chips(page)).toHaveText(['Am', 'F', 'C', 'G']);
});

test('ein Doppelklick öffnet die Liste zum Ändern mit genau einer Vorschau: „F ersetzen (nach Am)“, die Zeile F steht hier und ist gewählt, die Tasten sind frei', async ({ page }) => {
  await begin(page);
  await chip(page, 1).dblclick();
  await expect(rows(page).first()).toBeVisible();
  expect((await previews(page)).length, 'der zweite Klick spielt nicht noch einmal').toBe(1);
  expect((await posts(page, 'chordGuide')).map((p) => p.json)).toEqual([{ progression: 0, at: 1 }]);
  await expect(title(page)).toHaveText('F ersetzen (nach Am)');
  await expect(pop(page)).toHaveAccessibleName('F ersetzen (nach Am)');
  await expect(row(page, 'F')).toHaveAttribute('aria-pressed', 'true');
  await expect(row(page, 'F').locator('.guide-here')).toHaveText('steht hier');
  await expect(pop(page).locator('.guide-here')).toHaveCount(1);
  await expect(page.locator('#add-pop .guide-row[aria-pressed="true"]')).toHaveCount(1);
  for (const id of ['#guide-hear', '#guide-hear-all', '#guide-take']) {
    await expect(page.locator(id)).toBeEnabled();
    await expect(page.locator(id)).toHaveAccessibleDescription('');
  }
  await expect(page.locator('#guide-line')).toHaveText('Am · F · C · G');
  await expect(page.locator('#guide-line .guide-new')).toHaveText('F');
  await expect(page.locator('#add-half'), '„½ Takt“ gibt es beim Ändern nicht').toHaveCount(0);
  expect((await posts(page, 'action')).length).toBe(0);
});

test('in der Liste G wählen und „Übernehmen“: replaceChord an der Stelle, die Folge Am G C G, das Schloss der Akkorde ist danach zu', async ({ page }) => {
  await begin(page);
  await send(page, { action: 'releaseHolds' });
  await answered(page);
  await expect(lock(page)).toHaveAttribute('aria-pressed', 'false');
  await chip(page, 1).dblclick();
  await expect(rows(page).first()).toBeVisible();
  await row(page, 'G').click();
  expect((await previews(page)).at(-1)).toEqual({ kind: 'chord', progression: 0, at: 1, chord: { root: 'G', quality: 'maj' } });
  await expect(page.locator('#guide-line')).toHaveText('Am · G · C · G');
  await page.locator('#guide-take').click();
  expect(await actions(page, 'replaceChord')).toEqual([{ action: 'replaceChord', root: 'G', quality: 'maj', progression: 0, index: 1 }]);
  await expect(pop(page)).toBeHidden();
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'G', 'C', 'G']);
  await expect(lock(page)).toHaveAttribute('aria-pressed', 'true');
});

test('F2 öffnet dieselbe Liste; „Entfernen“ in ihr nimmt den Akkord weg', async ({ page }) => {
  await begin(page);
  await chip(page, 1).focus();
  await page.keyboard.press('F2');
  await expect(title(page)).toHaveText('F ersetzen (nach Am)');
  await expect(row(page, 'F')).toHaveAttribute('aria-pressed', 'true');
  expect((await previews(page)).length, 'F2 spielt nichts an').toBe(0);
  await expect(page.locator('#guide-remove')).toHaveText('Entfernen');
  await expect(page.locator('#guide-remove')).toBeEnabled();
  await page.locator('#guide-remove').click();
  expect(await actions(page, 'removeChord')).toEqual([{ action: 'removeChord', index: 1, progression: 0 }]);
  await expect(pop(page)).toBeHidden();
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'C', 'G']);
});

test('„Entfernen“ in der Liste mit der Tastatur: der Fokus bleibt in der Folge, am letzten Akkord auf dem neuen letzten, in der Mitte auf dem Akkord, der nun dort steht', async ({ page }) => {
  await begin(page);
  // der letzte Akkord: F2, „Entfernen“ (die Taste mit dem Fokus, Enter)
  await chip(page, 3).focus();
  await page.keyboard.press('F2');
  await expect(title(page)).toHaveText('G ersetzen (nach C)');
  await page.locator('#guide-remove').focus();
  await page.keyboard.press('Enter');
  await expect(pop(page)).toBeHidden();
  await expect(chips(page)).toHaveText(['Am', 'F', 'C']);
  await expect(chip(page, 2)).toBeFocused();
  // einer in der Mitte: der Fokus liegt auf dem Akkord, der jetzt an der Stelle steht
  await chip(page, 1).focus();
  await page.keyboard.press('F2');
  await expect(title(page)).toHaveText('F ersetzen (nach Am)');
  await page.locator('#guide-remove').focus();
  await page.keyboard.press('Enter');
  await expect(pop(page)).toBeHidden();
  await expect(chips(page)).toHaveText(['Am', 'C']);
  await expect(chip(page, 1)).toBeFocused();
  await expect(chip(page, 1)).toHaveText('C');
  // der einzige Akkord bleibt: „Entfernen“ ist gesperrt, auch wenn man es versucht
  await chip(page, 1).focus();
  await page.keyboard.press('Delete');
  await expect(chips(page)).toHaveText(['Am']);
  await chip(page, 0).focus();
  await page.keyboard.press('F2');
  await expect(page.locator('#guide-remove')).toBeDisabled();
  expect((await actions(page, 'removeChord')).length).toBe(3);
});

test('Entf entfernt den Akkord, der Fokus bleibt in der Folge; am einzigen Akkord tut Entf nichts, und „Entfernen“ in der Liste ist gesperrt und sagt warum', async ({ page }) => {
  await begin(page);
  await chip(page, 2).focus();
  await page.keyboard.press('Delete');
  await expect(chips(page)).toHaveText(['Am', 'F', 'G']);
  await expect(chip(page, 2)).toBeFocused();
  await page.keyboard.press('Delete'); // der letzte: der Fokus geht auf den neuen letzten
  await expect(chips(page)).toHaveText(['Am', 'F']);
  await expect(chip(page, 1)).toBeFocused();
  await page.keyboard.press('Delete');
  await expect(chips(page)).toHaveText(['Am']);
  await expect(chip(page, 0)).toBeFocused();
  expect((await actions(page, 'removeChord')).map((a) => a.index)).toEqual([2, 2, 1]);
  await page.keyboard.press('Delete');
  await settled(page);
  expect((await actions(page, 'removeChord')).length, 'am einzigen Akkord geht nichts los').toBe(3);
  await expect(chips(page)).toHaveText(['Am']);
  await expect(chip(page, 0)).toBeEnabled();
  // „Entfernen“ der Liste: gesperrt, mit dem Grund; der Titel ohne Nachbarn
  await chip(page, 0).dblclick();
  await expect(rows(page).first()).toBeVisible();
  await expect(title(page)).toHaveText('Am ersetzen');
  const remove = page.locator('#guide-remove');
  await expect(remove).toBeDisabled();
  await expect(remove).toHaveAttribute('data-i18n-hint', 'guide.lastChord');
  await expect(remove).toHaveAccessibleDescription(de['guide.lastChord']);
  expect(de['guide.lastChord']).toBe('Die Folge braucht mindestens einen Akkord.');
});

test('geteilter Takt „F G“: zwei Klickflächen im Feld von der Größe der anderen; jede lässt sich für sich anhören, ändern und entfernen', async ({ page }) => {
  await begin(page, [['A', 'min'], ['F', 'maj'], ['G', 'maj', true]]);
  await expect(chips(page)).toHaveText(['Am', 'F G']);
  await expect(halves(page, 0)).toHaveCount(0);
  await expect(halves(page, 1)).toHaveText(['F', 'G']);
  expect(await halves(page, 1).evaluateAll((els) => els.map((el) => el.dataset.half))).toEqual(['0', '1']);
  // das Feld ist so breit und hoch wie ein ungeteiltes
  const [whole, split] = await Promise.all([chip(page, 0).boundingBox(), chip(page, 1).boundingBox()]);
  expect([split.width, split.height]).toEqual([whole.width, whole.height]);
  expect(whole.height).toBe(44);
  // jede Hälfte trägt Namen und Stufe
  const names = (await fromSession(page, 'position')).progressions[0][1];
  const [nameF, nameG] = names.name.split(' ');
  const [degreeF, degreeG] = names.degree.split(' ');
  await expect(halves(page, 1).first()).toHaveAccessibleName(de['ui.hearChord'].replace('{chord}', nameF).replace('{degree}', degreeF));
  await expect(halves(page, 1).last()).toHaveAccessibleName(de['ui.hearChord'].replace('{chord}', nameG).replace('{degree}', degreeG));
  // anhören: die zweite Hälfte
  await halves(page, 1).last().click();
  expect(await previews(page)).toEqual([{ kind: 'chord', progression: 0, at: 1, half: 1 }]);
  // ändern: die erste Hälfte
  await halves(page, 1).first().dblclick();
  await expect(rows(page).first()).toBeVisible();
  expect((await posts(page, 'chordGuide')).map((p) => p.json)).toEqual([{ progression: 0, at: 1, half: 0 }]);
  expect((await previews(page)).length).toBe(1 + 1);
  expect((await previews(page)).at(-1)).toEqual({ kind: 'chord', progression: 0, at: 1, half: 0 });
  await expect(title(page)).toHaveText('F ersetzen (nach Am)');
  await expect(row(page, 'F')).toHaveAttribute('aria-pressed', 'true');
  await row(page, 'C').click();
  await expect(page.locator('#guide-line')).toHaveText('Am · C G');
  await page.locator('#guide-take').click();
  expect(await actions(page, 'replaceChord')).toEqual([{ action: 'replaceChord', root: 'C', quality: 'maj', progression: 0, index: 1, half: 0 }]);
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'C G']);
  // entfernen: die erste Hälfte, die zweite füllt den Takt, der Fokus bleibt an der Stelle
  await halves(page, 1).first().focus();
  await page.keyboard.press('Delete');
  expect(await actions(page, 'removeChord')).toEqual([{ action: 'removeChord', index: 1, progression: 0, half: 0 }]);
  await expect(chips(page)).toHaveText(['Am', 'G']);
  await expect(halves(page, 1)).toHaveCount(0);
  await expect(chip(page, 1)).toBeFocused();
  const after = await chip(page, 1).boundingBox();
  expect([after.width, after.height]).toEqual([whole.width, whole.height]);
});

// Die Klickflächen eines geteilten Takts dürfen schmaler als 44 px sein (je ein halbes Feld breit, das Feld behält seine Größe); ihre Höhe muss mindestens 44 px sein.
// Der geteilte Takt ist mit Aktionen gesetzt, nicht von der gewürfelten Folge abhängig.
for (const [width, height] of [[1280, 900], [360, 800]]) {
  test(`geteilter Takt bei ${width} px: beide Hälften mindestens 44 px hoch, zusammen so breit wie ein ungeteiltes Feld`, async ({ page }) => {
    await begin(page, [['A', 'min'], ['F', 'maj'], ['G', 'maj', true]]);
    await page.setViewportSize({ width, height });
    await nextFrame(page);
    await expect(halves(page, 1)).toHaveCount(2);
    const [whole, split, first, second] = await Promise.all([chip(page, 0).boundingBox(), chip(page, 1).boundingBox(), halves(page, 1).first().boundingBox(), halves(page, 1).last().boundingBox()]);
    expect(first.height, 'erste Hälfte').toBeGreaterThanOrEqual(43.5);
    expect(second.height, 'zweite Hälfte').toBeGreaterThanOrEqual(43.5);
    expect(first.width + second.width, 'die Hälften zusammen').toBeGreaterThanOrEqual(whole.width - 1);
    expect(first.width + second.width, 'die Hälften zusammen').toBeLessThanOrEqual(whole.width + 1);
    expect([split.width, split.height], 'das Feld des geteilten Takts').toEqual([whole.width, whole.height]);
    expect(first.x + first.width, 'nebeneinander').toBeLessThanOrEqual(second.x + 0.5);
  });
}

// Erst anhören, gleich danach der Doppelklick: der Browser zählt drei Klicks in einer Folge. Der zweite öffnet die Liste, der dritte liegt auf dem Akkord neben der Liste
// und schließt sie wie jeder Klick daneben; sie muss danach offen stehen, für den Akkord des ersten Klicks. Die Klicks kommen wie von Hand (mit ihrer Zahl), der dritte, wenn
// die Liste da ist.
for (const [what, chords, target, heading, place] of [
  ['ein ganzes Feld', undefined, (page) => chip(page, 1), 'F ersetzen (nach Am)', { progression: 0, at: 1 }],
  ['die linke Hälfte eines geteilten Takts', [['A', 'min'], ['F', 'maj'], ['G', 'maj', true]], (page) => halves(page, 1).first(), 'F ersetzen (nach Am)', { progression: 0, at: 1, half: 0 }],
]) {
  test(`ein Klick zum Anhören und gleich der Doppelklick auf ${what}: nach dem dritten Klick steht die Liste offen, nichts ist geändert`, async ({ page }) => {
    await begin(page, chords);
    const box = await target(page).boundingBox();
    const [x, y] = [box.x + box.width / 2, box.y + box.height / 2];
    await page.mouse.move(x, y);
    for (const clickCount of [1, 2]) {
      await page.mouse.down({ clickCount });
      await page.mouse.up({ clickCount });
    }
    await expect(title(page)).toHaveText(heading);
    // der Zeiger liegt neben der Liste: der dritte Klick trifft den Akkord
    expect(await pop(page).evaluate((el, [px, py]) => { const r = el.getBoundingClientRect(); return px >= r.left && px <= r.right && py >= r.top && py <= r.bottom; }, [x, y])).toBe(false);
    await page.mouse.down({ clickCount: 3 });
    await page.mouse.up({ clickCount: 3 });
    await settled(page);
    await expect(title(page)).toHaveText(heading);
    await expect(rows(page).first()).toBeVisible();
    expect((await posts(page, 'chordGuide')).at(-1).json).toEqual(place);
    // nur der erste Klick spielte an; nichts ist ersetzt oder entfernt
    expect(await previews(page)).toEqual([{ kind: 'chord', ...place }]);
    expect(await actions(page, 'replaceChord')).toEqual([]);
    expect(await actions(page, 'removeChord')).toEqual([]);
  });
}

// Liegt die Liste nach dem Doppelklick unter dem Zeiger (am Rand des Fensters deckt sie den Akkord zu), trifft ein weiterer Klick derselben Folge eine ihrer Tasten:
// er drückt nichts, und die Liste bleibt, wie sie ist (sie öffnet nicht neu). Der Klick mit der Zahl 3 kommt hier als Ereignis an die Taste (wo die Liste liegt, hängt
// am Fenster).
test('die Liste liegt nach dem Doppelklick unter dem Zeiger: ein weiterer Klick derselben Folge drückt in ihr keine Taste; der nächste neue Klick gilt', async ({ page }) => {
  await begin(page);
  await chip(page, 1).dblclick();
  await expect(title(page)).toHaveText('F ersetzen (nach Am)');
  for (const id of ['guide-hear', 'guide-hear-all', 'guide-take', 'guide-remove']) {
    await page.locator(`#${id}`).evaluate((el) => el.dispatchEvent(new MouseEvent('click', { bubbles: true, cancelable: true, detail: 3 })));
  }
  await settled(page);
  await expect(title(page)).toHaveText('F ersetzen (nach Am)');
  expect((await posts(page, 'chordGuide')).length, 'die Liste ist einmal gefragt, nicht neu geöffnet').toBe(1);
  expect(await previews(page)).toEqual([{ kind: 'chord', progression: 0, at: 1 }]);
  expect(await actions(page, 'replaceChord')).toEqual([]);
  expect(await actions(page, 'removeChord')).toEqual([]);
  await expect(chips(page)).toHaveText(['Am', 'F', 'C', 'G']);
  // ein neuer Klick (die Zahl 1) drückt wieder
  await page.locator('#guide-hear').click();
  expect((await previews(page)).length).toBe(2);
});

// Wo die Liste zum Ändern steht: unter ihrem Akkord, sonst rechts, sonst links von ihm; über ihn legt sie sich nur, wenn nirgends Platz ist. Im Fenster mit Rack passt sie
// rechts nur neben die linken Takte der Zeile: an den rechten steht sie links. Gemessen an jedem der acht Takte, mit den Abständen von placeNear (8 px zum Akkord, 12 px
// zum Rand des Fensters).
test('die Liste zum Ändern deckt ihren Akkord nicht zu, solange unter, rechts oder links von ihm Platz ist: an den rechten Takten der Zeile steht sie links', async ({ page }) => {
  const four = [['A', 'min'], ['F', 'maj'], ['C', 'maj'], ['G', 'maj']];
  await begin(page, [...four, ...four]);
  const places = [];
  for (let k = 0; k < 8; k++) {
    await chip(page, k).focus();
    await page.keyboard.press('F2');
    await expect(title(page)).toHaveText(/ersetzen/);
    await nextFrame(page);
    places.push(await chip(page, k).evaluate((el) => {
      const [a, p] = [el.getBoundingClientRect(), document.getElementById('add-pop').getBoundingClientRect()];
      const room = { below: a.bottom + 8 + p.height <= innerHeight - 12, right: a.right + 8 + p.width <= innerWidth - 12, left: a.left - 8 - p.width >= 12 };
      return {
        is: p.top >= a.bottom ? 'below' : p.left >= a.right ? 'right' : p.right <= a.left ? 'left' : 'over',
        expected: ['below', 'right', 'left'].find((side) => room[side]) ?? 'over',
        inside: p.left >= 0 && p.top >= 0 && p.right <= innerWidth && p.bottom <= innerHeight,
        chord: [Math.round(a.left), Math.round(a.right)], list: [Math.round(p.left), Math.round(p.right)],
      };
    }));
    await page.keyboard.press('Escape');
    await expect(pop(page)).toBeHidden();
  }
  expect(places.map((p) => p.is), JSON.stringify(places)).toEqual(places.map((p) => p.expected));
  expect(places.every((p) => p.inside), 'ganz im Fenster').toBe(true);
  expect(places.map((p) => p.is), 'der Fall „links“ kommt bei dieser Fensterbreite vor').toContain('left');
});

test('Entf auf der zweiten Hälfte nimmt nur diese weg; der Takt ist danach der erste Akkord', async ({ page }) => {
  await begin(page, [['A', 'min'], ['F', 'maj'], ['G', 'maj', true]]);
  await halves(page, 1).last().focus();
  await page.keyboard.press('Delete');
  expect(await actions(page, 'removeChord')).toEqual([{ action: 'removeChord', index: 1, progression: 0, half: 1 }]);
  await expect(chips(page)).toHaveText(['Am', 'F']);
  await expect(chip(page, 1)).toBeFocused();
});

test('ein Akkord, den die Regeln nicht kennen (die Zahl 1.0.0.3 setzt A7 hinter Am): seine Zeile steht oben mit „steht hier“ und „von einem Baustein“, „Übernehmen“ ändert nichts', async ({ page }) => {
  for (const a of [{ action: 'setProgressionCount', count: 1 }, { action: 'setRoot', root: 'A', from: 'play' }, { action: 'setScale', scale: 'minor', from: 'play' },
    { action: 'setChordColor', color: 'triads' }, { action: 'setProgressionCode', code: [1, 0, 0, 3], progression: 0 }]) await send(page, a);
  await answered(page);
  const bars = barsOfA((await state(page)).track);
  const bar = bars.findIndex((b) => b.change?.chord.quality === 'dom7' && b.change.chord.root === 'A');
  expect(bar, 'die Zahl setzt A7 in die zweite Hälfte eines Takts').toBeGreaterThanOrEqual(0);
  await record(page);
  const before = await state(page);
  await halves(page, bar).last().dblclick();
  await expect(rows(page).first()).toBeVisible();
  const first = rows(page).first();
  await expect(first.locator('.guide-name')).toHaveText('A7');
  await expect(first.locator('.guide-here')).toHaveText('steht hier');
  await expect(first.locator('.guide-word')).toHaveText('von einem Baustein');
  await expect(first).toHaveAttribute('aria-pressed', 'true');
  await expect(first).toHaveAttribute('data-group', 'outside');
  // die Zeile nennt ihre Gruppe in Worten (das kurze Wort „von einem Baustein“ tut es nicht), im Hinweis und in der Beschreibung
  const group = `${de['guide.groupOf'].replace('{group}', de['guide.group.outside'])}\n\n`;
  expect(await first.getAttribute('data-hint-text')).toMatch(new RegExp(`^${group}`));
  await expect(first).toHaveAccessibleDescription(new RegExp(`^${group.trim()} `));
  await expect(pop(page).locator('.guide-here')).toHaveCount(1);
  await expect(page.locator('#guide-hear')).toBeEnabled();
  await page.locator('#guide-take').click();
  expect(await actions(page, 'replaceChord')).toEqual([{ action: 'replaceChord', root: 'A', quality: 'dom7', progression: 0, index: bar, half: 1 }]);
  await expect(pop(page)).toBeHidden();
  await settled(page);
  expect(await state(page)).toEqual(before);
});

test('„▶“ spielt die gewählte Folge einmal: eine Vorschau der Folge mit band, „■“ beim Spielen, der klingende Akkord trägt role-now und wandert, am Ende wieder „▶“', async ({ page }) => {
  await begin(page);
  const play = page.locator('#play-progression');
  await expect(play).toHaveText('▶');
  await expect(play).toHaveAccessibleName('Folge anhören');
  await expect(play).toHaveAttribute('data-i18n-hint', 'hint.playProgression');
  await expect(play).toHaveAccessibleDescription(de['hint.playProgression']);
  await watchMarks(page);
  await play.click();
  expect(await previews(page)).toEqual([{ kind: 'progression', progression: 0, band: true }]);
  await expect(play).toHaveText('■');
  await expect(play).toHaveAccessibleName('Anhören beenden');
  await expect.poll(() => page.evaluate(() => window.__marks), { timeout: TIMEOUT }).toEqual([0, 1, 2, 3, 0]);
  await expect(play).toHaveText('▶', { timeout: TIMEOUT });
  expect((await posts(page, 'stop')).length, 'sie endete von selbst').toBe(0);
  expect((await posts(page, 'action')).length).toBe(0);
  // die Felder haben ihre Größe behalten
  expect(await chips(page).evaluateAll((els) => els.map((el) => [el.getBoundingClientRect().height]))).toEqual([[44], [44], [44], [44]]);
});

// Die Seite schickt `preview`, die Hülle bekommt sie nie (der Test hält die Nachricht der Seite zurück: derselbe Weg wie eine Frage, die die Hülle nicht annimmt, die Seite sieht
// in beiden Fällen nie eine Meldung `engine` mit der Nummer). Danach muss die Seite nach ihrer Frist wieder „▶“ zeigen.
test('eine Vorschau, die die Hülle nie meldet: „▶“ zeigt nach der Frist wieder „▶“, auch wenn vorher eine Vorschau lief und endete; ebenso „▶ In der Folge“ in der Liste', async ({ page }) => {
  test.setTimeout(60_000);
  await begin(page);
  // erst eine Vorschau, die läuft und endet (danach steht die Seite im Zustand „nichts klingt“)
  await chip(page, 0).click();
  const seq = (await posts(page, 'preview')).at(-1).seq;
  await expect.poll(async () => (await engine(page)).preview, { timeout: TIMEOUT }).toBe(seq);
  await expect.poll(async () => (await engine(page)).preview, { timeout: TIMEOUT }).toBeUndefined();
  await holdPreviews(page); // die Hülle sieht die Frage nicht
  const play = page.locator('#play-progression');
  await play.click();
  await expect(play).toHaveText('■');
  await expect(play).toHaveAccessibleName('Anhören beenden');
  await expect(play).toHaveText('▶', { timeout: TIMEOUT });
  await expect(play).toHaveAccessibleName('Folge anhören');
  expect((await engine(page)).preview, 'die Hülle hat nichts gespielt').toBeUndefined();
  // dasselbe in der Liste
  await chip(page, 1).dblclick();
  await expect(rows(page).first()).toBeVisible();
  await page.locator('#guide-hear-all').click();
  await expect(page.locator('#guide-hear-all')).toHaveText('■ Stopp');
  await expect(page.locator('#guide-hear-all')).toHaveText('▶ In der Folge', { timeout: TIMEOUT });
  await page.evaluate(() => { window.__JUCE__.backend.emitEvent = window.__emit; }); // die Tür wie vorher
});

// Die Hülle meldet eine Vorschau erst nach der Frist (ihre Schlange stand hinter dem Laden einer Stimme): die Seite hält ihre Nachricht `preview` länger als 2 s zurück
test('eine Vorschau, die die Hülle erst nach der Frist meldet: „▶“ fällt nach 2 s zurück und wird „■“ mit der Markierung, sobald die Hülle sie meldet', async ({ page }) => {
  test.setTimeout(60_000);
  await begin(page);
  await holdPreviews(page);
  await watchMarks(page);
  const play = page.locator('#play-progression');
  await play.click();
  await expect(play).toHaveText('■');
  await expect(play).toHaveText('▶', { timeout: TIMEOUT }); // die Frist gab sie auf
  await page.evaluate(() => {
    const backend = window.__JUCE__.backend;
    backend.emitEvent = window.__emit; // die Tür wie vorher, dann die zurückgehaltene Nachricht
    for (const [name, data] of window.__held.splice(0)) backend.emitEvent(name, data);
  });
  await expect(play).toHaveText('■', { timeout: TIMEOUT });
  await expect(play).toHaveAccessibleName('Anhören beenden');
  await expect.poll(() => page.evaluate(() => window.__marks), { timeout: TIMEOUT }).toEqual([0, 1, 2, 3, 0]);
  await expect(play).toHaveText('▶', { timeout: TIMEOUT });
});

test('„▶“ mit dem Schalter auf „Akkorde“ schickt band: false; ein Klick auf „■“ beendet die Vorschau mit genau einem stop', async ({ page }) => {
  await begin(page, undefined, { tempo: 60 }); // ein Takt 4 s: die Vorschau läuft sicher noch
  await page.locator('input[name="preview-band"][value="chords"]').click();
  await page.locator('#play-progression').click();
  expect((await previews(page)).at(-1)).toEqual({ kind: 'progression', progression: 0, band: false });
  await expect(page.locator('#play-progression')).toHaveText('■');
  await expect.poll(async () => (await engine(page)).preview, { timeout: TIMEOUT }).toBe((await posts(page, 'preview')).at(-1).seq);
  await page.locator('#play-progression').click();
  expect((await posts(page, 'stop')).length).toBe(1);
  await expect(page.locator('#play-progression')).toHaveText('▶');
  await expect.poll(async () => (await engine(page)).preview, { timeout: TIMEOUT }).toBeUndefined();
});

test('mit zwei Folgen und B gewählt: „▶“ trägt „B“, die Vorschau nennt Folge 1, in Folge A ändert sich nichts, in B wandert die Markierung', async ({ page }) => {
  await begin(page);
  await send(page, { action: 'setProgressionCount', count: 2 });
  await answered(page);
  for (;;) { // Folge B kurz halten (eine Vorschau von 8 Takten dauerte 10 s)
    const bars = (await state(page)).track;
    if (bars.progressions[1].length <= 3) break;
    await send(page, { action: 'removeChord', progression: 1, index: 0 });
    await answered(page);
  }
  const length = (await state(page)).track.progressions[1].length;
  // die Marke am Anfang, und der erste Liedteil spielt A: kein Akkord von B trägt vor der Vorschau role-now (nicht von der gewürfelten Form angenommen; ohne Form spielt nur A)
  if ((await state(page)).track.form) for (const a of [{ action: 'selectPart', index: 0 }, { action: 'editPart', field: 'progression', value: 0 }]) await send(page, a);
  await page.evaluate(async () => (await import('./session.js')).post('cursor', { beats: 0 }));
  await settled(page);
  expect((await engine(page)).cursor).toBe(0);
  await record(page);
  await page.locator('.prog-letter[data-progression="1"]').click();
  const play = page.locator('#play-progression');
  await expect(play).toHaveText('▶B');
  await expect(play).toHaveAccessibleName('Folge B anhören');
  const rowA = '#progression';
  const rowB = '.prog-chips[data-progression="1"]';
  await watchMarks(page, rowA);
  await page.evaluate((sel) => {
    const fields = () => [...document.querySelectorAll(`${sel} .chip`)];
    const marks = (window.__marksB = [fields().findIndex((c) => c.classList.contains('role-now'))]);
    new MutationObserver(() => { const i = fields().findIndex((c) => c.classList.contains('role-now')); if (i !== marks.at(-1)) marks.push(i); })
      .observe(document.querySelector(sel), { subtree: true, attributes: true, attributeFilter: ['class'] });
  }, rowB);
  await play.click();
  expect(await previews(page)).toEqual([{ kind: 'progression', progression: 1, band: true }]);
  await expect(play).toHaveText('■B');
  await expect.poll(() => page.evaluate(() => window.__marksB), { timeout: TIMEOUT }).toEqual([-1, ...Array.from({ length }, (_, i) => i), -1]);
  await expect(play).toHaveText('▶B', { timeout: TIMEOUT });
  expect(await page.evaluate(() => window.__classes), 'in Folge A ändert sich nichts').toHaveLength(1);
});

test('ein Klick auf einen Akkord der Folge B wählt B und spielt ihn an', async ({ page }) => {
  await begin(page);
  await withB(page); // Folge B nicht von der gewürfelten Variante annehmen: Am, F, C (kein geteilter Takt)
  await expect(chipsB(page)).toHaveText(['Am', 'F', 'C']);
  await record(page);
  await chipsB(page).nth(1).click();
  expect(await previews(page)).toEqual([{ kind: 'chord', progression: 1, at: 1 }]);
  await expect(page.locator('.prog-letter[data-progression="1"]')).toHaveAttribute('aria-checked', 'true');
  await expect(page.locator('#play-progression')).toHaveText('▶B');
});

// Der erste Klick eines Doppelklicks auf einen Akkord von B wählt B: „+“ verlässt seine eigene Zeile unter A, die Zeilen darunter rücken 48 px hoch, und der zweite Klick
// trifft etwas anderes. Der Doppelklick gilt trotzdem dem Akkord, den der erste traf. A hat 8 Takte: breit wie schmal steht „+“ dann allein in einer Zeile
for (const [width, height] of [[1280, 900], [360, 800]]) {
  test(`${width} px: ein Doppelklick auf einen Akkord von B, während A gewählt ist und „+“ allein in seiner Zeile steht, öffnet die Liste für diesen Akkord`, async ({ page }) => {
    await page.setViewportSize({ width, height });
    await begin(page, [['A', 'min'], ['F', 'maj'], ['C', 'maj'], ['G', 'maj'], ['A', 'min'], ['F', 'maj'], ['C', 'maj'], ['G', 'maj']]);
    await withB(page);
    await expect(chipsB(page)).toHaveText(['Am', 'F', 'C']);
    await record(page);
    await expect(page.locator('.prog-letter[data-progression="0"]')).toHaveAttribute('aria-checked', 'true');
    const [plus, last] = await Promise.all([page.locator('#add-btn').boundingBox(), chip(page, 7).boundingBox()]);
    expect(plus.y, '„+“ steht in einer Zeile für sich').toBeGreaterThanOrEqual(last.y + last.height);
    await chipsB(page).nth(1).dblclick();
    await expect(title(page)).toHaveText('F ersetzen (nach Am)');
    expect((await posts(page, 'chordGuide')).map((p) => p.json)).toEqual([{ progression: 1, at: 1 }]);
    expect(await previews(page), 'nur der erste Klick spielt an').toEqual([{ kind: 'chord', progression: 1, at: 1 }]);
    expect((await posts(page, 'action')).length).toBe(0);
  });
}

test('Entf und F2 gehalten: ein wiederholter Tastendruck (repeat) entfernt nichts und öffnet nichts, ein neuer entfernt genau einen Akkord', async ({ page }) => {
  await begin(page);
  await chip(page, 1).focus();
  const key = (name, repeat) => chip(page, 1).evaluate((el, [k, r]) => el.dispatchEvent(new KeyboardEvent('keydown', { key: k, repeat: r, bubbles: true, cancelable: true })), [name, repeat]);
  await key('Delete', true);
  await key('F2', true);
  await settled(page);
  expect((await posts(page, 'action')).length).toBe(0);
  expect((await posts(page, 'chordGuide')).length).toBe(0);
  await expect(chips(page)).toHaveText(['Am', 'F', 'C', 'G']);
  await key('Delete', false);
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'C', 'G']);
  expect(await actions(page, 'removeChord')).toEqual([{ action: 'removeChord', index: 1, progression: 0 }]);
});

test('Folge B von Anfang bis Ende: die Liste an B, den Kandidaten allein und in der Folge mit Band und mit Akkorden anhören, übernehmen, den Song starten; B hält den Akkord', async ({ page }) => {
  test.setTimeout(60_000);
  await begin(page);
  await withB(page);
  await record(page);
  // jede Vorschau, die die Hülle gemeldet hat (sie klang)
  await page.evaluate(async () => {
    window.__heard = [];
    (await import('./session.js')).on('engine', (m) => { if (m.preview !== undefined && !window.__heard.includes(m.preview)) window.__heard.push(m.preview); });
  });
  const heard = async () => {
    const { seq } = (await posts(page, 'preview')).at(-1);
    await expect.poll(() => page.evaluate((s) => window.__heard.includes(s), seq), { timeout: TIMEOUT }).toBe(true);
  };
  const hearAll = page.locator('#guide-hear-all');
  await page.locator('.prog-letter[data-progression="1"]').click();
  await page.locator('#add-btn').click();
  await expect(rows(page).first()).toBeVisible();
  expect((await posts(page, 'chordGuide')).map((p) => p.json)).toEqual([{ progression: 1, addHalf: false }]);
  await expect(title(page)).toHaveText('Nächster Akkord nach C');
  // allein
  await row(page, 'E').click();
  expect((await previews(page)).at(-1)).toEqual({ kind: 'chord', progression: 1, chord: { root: 'E', quality: 'maj' } });
  await heard();
  await expect(page.locator('#guide-line')).toHaveText('Am · F · C · E');
  // in der Folge mit der Band, dann mit den Akkorden allein (jede bis an ihr Ende)
  await hearAll.click();
  expect((await previews(page)).at(-1)).toEqual({ kind: 'progression', progression: 1, chord: { root: 'E', quality: 'maj' }, band: true });
  await heard();
  await expect(hearAll).toHaveText('▶ In der Folge', { timeout: TIMEOUT });
  await page.locator('input[name="guide-band"][value="chords"]').click();
  await hearAll.click();
  expect((await previews(page)).at(-1)).toEqual({ kind: 'progression', progression: 1, chord: { root: 'E', quality: 'maj' }, band: false });
  await heard();
  await expect(hearAll).toHaveText('▶ In der Folge', { timeout: TIMEOUT });
  // übernehmen
  await page.locator('#guide-take').click();
  expect(await actions(page, 'addChord')).toEqual([{ action: 'addChord', root: 'E', quality: 'maj', progression: 1 }]);
  await expect(pop(page)).toBeHidden();
  await answered(page);
  await expect(chipsB(page)).toHaveText(['Am', 'F', 'C', 'E']);
  await expect(chips(page)).toHaveText(['Am', 'F', 'C', 'G']);
  // den Song starten: B hält den Akkord
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp', { timeout: TIMEOUT });
  const { track, progressions } = await state(page);
  const b = track.progressions[1];
  expect(track.bars.slice(b.start, b.start + b.length).at(-1).chord).toEqual({ root: 'E', quality: 'maj' });
  expect(progressions[1].held.chords).toBe(true);
  await expect(chipsB(page)).toHaveText(['Am', 'F', 'C', 'E']);
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Los', { timeout: TIMEOUT });
});

test('der Schalter „Band | Akkorde“ der Fußzeile und der der Liste zeigen dieselbe Stellung, nach einem Wechsel in jedem der beiden', async ({ page }) => {
  await begin(page);
  const footer = (value) => page.locator(`input[name="preview-band"][value="${value}"]`);
  const list = (value) => page.locator(`input[name="guide-band"][value="${value}"]`);
  await expect(footer('band')).toBeChecked();
  await expect(page.locator('#play-progression')).toBeVisible();
  const group = page.locator('#mod-progression').getByRole('radiogroup', { name: 'Anhören', exact: true });
  await expect(group.getByRole('radio')).toHaveCount(2);
  await expect(group).toHaveAccessibleDescription(de['guide.bandHint']);
  await expect(group.getByRole('radio', { name: 'Akkorde' })).not.toBeChecked();
  await footer('chords').click();
  await page.locator('#add-btn').click();
  await expect(rows(page).first()).toBeVisible();
  await expect(list('chords')).toBeChecked();
  await expect(list('band')).not.toBeChecked();
  await list('band').click();
  await page.keyboard.press('Escape');
  await expect(pop(page)).toBeHidden();
  await expect(footer('band')).toBeChecked();
  await expect(footer('chords')).not.toBeChecked();
});

test('der Song läuft, ein Doppelklick auf einen Akkord: der Song steht („Los“), eine Vorschau, die Liste offen; nach Esc spielt nichts; „Los“ spielt den Song von seiner Marke', async ({ page }) => {
  test.setTimeout(60_000);
  await begin(page, undefined, { tempo: 120 });
  const cursor = (await state(page)).track.bars[0].beats; // die Marke am zweiten Takt
  await page.evaluate(async (beats) => (await import('./session.js')).post('cursor', { beats }), cursor);
  await settled(page);
  expect((await engine(page)).cursor).toBe(cursor);
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp', { timeout: TIMEOUT });
  await expect(page.locator('#play-position')).toHaveText(/^Takt \d+ von \d+$/, { timeout: TIMEOUT });
  await chip(page, 2).dblclick();
  await expect(rows(page).first()).toBeVisible();
  await expect(page.locator('#play-go')).toHaveText('Los', { timeout: TIMEOUT });
  expect((await previews(page)).length).toBe(1);
  await page.keyboard.press('Escape');
  await expect(pop(page)).toBeHidden();
  await expect.poll(async () => (await engine(page)).preview, { timeout: TIMEOUT }).toBeUndefined();
  await settled(page);
  expect((await engine(page)).playing, 'nach Esc spielt nichts').toBe(false);
  await expect(page.locator('#play-go')).toHaveText('Los');
  expect((await engine(page)).cursor).toBe(cursor);
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp', { timeout: TIMEOUT });
  const e = await engine(page);
  expect(e.preview).toBeUndefined();
  expect(e.beats).toBeGreaterThanOrEqual(cursor);
  expect(e.beats).toBeLessThan(cursor + 4 * 4); // ab der Marke (die Meldungen laufen seither weiter), nicht vom Anfang des Songs
});

for (const [lang, texts] of [['de', de], ['en', en]]) {
  test(`jeder Akkord trägt den Hinweis und den Namen ${lang} mit Akkord und Stufe, kein roher Schlüssel`, async ({ page }) => {
    await begin(page);
    await chooseLanguage(page, lang);
    const { progressions } = await fromSession(page, 'position');
    await expect(chip(page, 1)).toHaveAttribute('data-i18n-hint', 'hint.chord');
    for (const [k, { name, degree }] of progressions[0].entries()) {
      const expected = texts['ui.hearChord'].replace('{chord}', name).replace('{degree}', degree);
      await expect(chip(page, k)).toHaveAccessibleName(expected);
      expect(expected).not.toMatch(RAW_KEY);
      await expect(chip(page, k)).toHaveAccessibleDescription(texts['hint.chord']);
    }
    expect(texts['hint.chord']).not.toMatch(RAW_KEY);
    await expect(page.locator('#progression-title')).toHaveAttribute('data-i18n-hint', 'hint.chords');
    await expect(page.locator('#add-btn')).toHaveAccessibleDescription(texts['hint.chords']);
    for (const id of ['#play-progression']) await expect(page.locator(id)).toHaveAccessibleName(texts['ui.playProgression']);
    await expect(page.locator('#mod-progression').getByRole('radiogroup', { name: texts['ui.previewWhat'], exact: true })).toBeVisible();
    // die Hinweise der Wortlaute stehen so im Kasten
    await page.locator('#progression-title').hover();
    await expect(page.locator('#hint-tip')).toHaveText(texts['hint.chords']);
  });
}

test('die Texte: der Hinweis nennt Klick, Doppelklick und Entf, der Hinweis der Akkorde der Folge nennt anhören, ändern und „+“', async () => {
  expect(de['hint.chord']).toBe('Klick: anhören. Doppelklick: ändern. Taste Entf: entfernen.');
  expect(de['ui.hearChord']).toBe('{chord}, Stufe {degree}: anhören');
  expect(de['hint.chords']).toBe('Die Akkorde der Folge, ein Feld je Takt. Klick: anhören, Doppelklick: ändern, + fügt einen an. Unter dem Namen steht die Stufe in der Tonart.');
  expect(de['ui.removeChord']).toBeUndefined();
  expect(en['ui.removeChord']).toBeUndefined();
});

test('mit dem Hinweis zeigt der Tastaturfokus auf einem Akkord sofort „Klick: anhören …“', async ({ page }) => {
  await begin(page);
  await lock(page).focus();
  await page.keyboard.press('Tab');
  await expect(chip(page, 0)).toBeFocused();
  await expect(page.locator('#hint-tip')).toBeVisible({ timeout: 1000 });
  await expect(page.locator('#hint-tip')).toHaveText(de['hint.chord']);
});

test('Tastatur allein: mit Tab in die Folge, Enter spielt an, F2 öffnet, Esc schließt, Entf entfernt', async ({ page }) => {
  await begin(page);
  await lock(page).focus();
  await page.keyboard.press('Tab');
  await expect(chip(page, 0)).toBeFocused();
  await page.keyboard.press('Enter');
  expect(await previews(page)).toEqual([{ kind: 'chord', progression: 0, at: 0 }]);
  await expect(pop(page)).toBeHidden();
  await page.keyboard.press('F2');
  await expect(title(page)).toHaveText('Am ersetzen (nach G)');
  await page.keyboard.press('Escape');
  await expect(pop(page)).toBeHidden();
  await expect(chip(page, 0)).toBeFocused();
  await page.keyboard.press('Delete');
  await expect(chips(page)).toHaveText(['F', 'C', 'G']);
  await expect(chip(page, 0)).toBeFocused();
  expect(await actions(page, 'removeChord')).toEqual([{ action: 'removeChord', index: 0, progression: 0 }]);
});

test('geteilter Takt mit der Tastatur: Tab erreicht beide Hälften, Enter spielt die fokussierte an, F2 ändert sie', async ({ page }) => {
  await begin(page, [['A', 'min'], ['F', 'maj'], ['G', 'maj', true]]);
  await chip(page, 0).focus();
  await page.keyboard.press('Tab');
  await expect(halves(page, 1).first()).toBeFocused();
  await page.keyboard.press('Tab');
  await expect(halves(page, 1).last()).toBeFocused();
  await page.keyboard.press('Enter');
  expect(await previews(page)).toEqual([{ kind: 'chord', progression: 0, at: 1, half: 1 }]);
  await page.keyboard.press('F2');
  await expect(title(page)).toHaveText('G ersetzen (nach F)');
  expect((await posts(page, 'chordGuide')).at(-1).json).toEqual({ progression: 0, at: 1, half: 1 });
});

test('360 px: nichts scrollt waagerecht, die Fußzeile bricht um, ohne etwas zu verdecken; die Felder behalten ihre Höhe', async ({ page }) => {
  await begin(page, [['A', 'min'], ['F', 'maj'], ['C', 'maj'], ['G', 'maj', true]]);
  await page.setViewportSize({ width: 360, height: 800 });
  await nextFrame(page);
  const view = await page.evaluate(() => ({ scrolls: document.documentElement.scrollWidth > document.documentElement.clientWidth, w: innerWidth }));
  expect(view.scrolls).toBe(false);
  const items = await page.locator('#mod-progression .prog-foot > *').evaluateAll((els) => els.filter((el) => el.getClientRects().length).map((el) => {
    const r = el.getBoundingClientRect();
    return { id: el.id || el.className, left: r.left, right: r.right, top: r.top, bottom: r.bottom };
  }));
  expect(items.map((i) => i.id)).toContain('prog-hear');
  for (const i of items) {
    expect(i.left, i.id).toBeGreaterThanOrEqual(0);
    expect(i.right, i.id).toBeLessThanOrEqual(view.w);
  }
  for (const [a, b] of items.flatMap((x, i) => items.slice(i + 1).map((y) => [x, y]))) {
    const apart = a.right <= b.left + 0.5 || b.right <= a.left + 0.5 || a.bottom <= b.top + 0.5 || b.bottom <= a.top + 0.5;
    expect(apart, `${a.id} und ${b.id} liegen übereinander`).toBe(true);
  }
  const play = await page.locator('#play-progression').boundingBox();
  expect(play.width).toBeGreaterThanOrEqual(43.5);
  expect(play.height).toBeGreaterThanOrEqual(43.5);
  await expect(chips(page)).toHaveText(['Am', 'F', 'C G']); // C und G teilen einen Takt
  expect(await chips(page).evaluateAll((els) => els.map((el) => Math.round(el.getBoundingClientRect().height)))).toEqual([44, 44, 44]);
  // die Liste zum Ändern eines Akkords: Kopf mit Titel und „Entfernen“ im Bild, nichts scrollt waagerecht, beide überdecken sich nicht
  await chip(page, 1).dblclick();
  await expect(rows(page).first()).toBeVisible();
  await nextFrame(page);
  expect(await pop(page).evaluate((el) => el.scrollWidth <= el.clientWidth)).toBe(true);
  expect(await page.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth)).toBe(true);
  const [list, titleBox, remove] = await Promise.all([pop(page).boundingBox(), title(page).boundingBox(), page.locator('#guide-remove').boundingBox()]);
  for (const [name, box] of [['Titel', titleBox], ['Entfernen', remove]]) {
    expect(box.x, name).toBeGreaterThanOrEqual(list.x - 0.5);
    expect(box.x + box.width, name).toBeLessThanOrEqual(list.x + list.width + 0.5);
  }
  expect(remove.height).toBeGreaterThanOrEqual(43.5);
  expect(titleBox.x + titleBox.width <= remove.x + 0.5 || remove.x + remove.width <= titleBox.x + 0.5 || titleBox.y + titleBox.height <= remove.y + 0.5, 'Titel und „Entfernen“ überdecken sich nicht').toBe(true);
});

test('lange Akkordnamen brechen nur vor ihrer Erweiterung um und ragen nirgends aus ihrem Feld, auch in halben Takten', async ({ page }) => {
  await send(page, { action: 'setProgressionCount', count: 1 });
  await begin(page);
  await send(page, { action: 'setRoot', root: 'Eb', from: 'play' }); // zwei Zeichen je Grundton
  await answered(page);
  await send(page, { action: 'replaceChord', progression: 0, index: 0, root: 'Eb', quality: 'min9' });
  for (const [r, q, half] of [['Ab', 'min7', true], ['Gb', 'maj7'], ['Db', 'add9', true], ['F', 'm7b5'], ['Bb', 'min7', true], ['Gb', 'add9'], ['F', 'm7b5']]) {
    await send(page, { action: 'addChord', progression: 0, root: r, quality: q, ...(half ? { half: true } : {}) });
  }
  await answered(page);
  const faults = () => page.evaluate(() => {
    const out = [];
    for (const field of document.querySelectorAll('#progression .chip:not(.chip-split), #progression .chip-half, #now-bars .chip')) {
      if (!field.checkVisibility()) continue;
      const box = field.getBoundingClientRect();
      const walker = document.createTreeWalker(field, NodeFilter.SHOW_TEXT);
      for (let node; (node = walker.nextNode());) {
        const range = document.createRange();
        for (const word of node.data.matchAll(/\S+/g)) { // "add9 Dbm7" in der Anzeige: je Akkord
          range.setStart(node, word.index);
          range.setEnd(node, word.index + word[0].length);
          const lines = [...range.getClientRects()];
          if (lines.length > 1 && !field.closest('#now-bars')) out.push(`${field.textContent}: ${word[0]} in ${lines.length} Zeilen`);
          if (lines.some((r) => r.left < box.left - 0.5 || r.right > box.right + 0.5)) out.push(`${field.textContent}: ${word[0]} ragt heraus (${box.width.toFixed(1)} px)`);
        }
      }
    }
    return out;
  });
  const names = await page.locator('#progression .chip-half').allTextContents();
  expect(names).toContain('Fm7b5');
  expect(names).toContain('Dbadd9');
  for (const width of [780, 960, 1100, 1280, 1281, 1440, 1920]) {
    await page.setViewportSize({ width, height: 900 });
    await nextFrame(page);
    expect.soft(await faults(), `${width} px`).toEqual([]);
  }
});
