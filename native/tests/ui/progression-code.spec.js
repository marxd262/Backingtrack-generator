// Die Folge aus Bausteinen auf der Seite (Modul "Folge", Startseite, Display bei langer Folge) und die Anzeigen bei einem Akkord außerhalb der Tonart.
// Die Regeln stehen in der Sitzung (rollProgression, setProgressionCode, enterProgressionCode, setRichness; native/PROTOKOLL.md Abschnitt 3);
// gelesen wird, wenn die Seite die Antworten auf ihre Aktionen zeigt. Jeder Test stellt zuerst eine bekannte Folge her: 7 im Feld, in a-Moll.
import { test, expect, answered, chooseLanguage, fromSession } from './fixture.js';
import { addChordByName, openAddPop } from './chord-helpers.js';
import de from '../../app/ui/i18n/de.js';

// ein Schlüssel, der unübersetzt auf der Seite stünde: die Präfixe der Seite und die der Bausteine der Folge
const RAW_KEY = /^(ui|tag|style|err|layer|scale|mode|category|view|group|timbre|chord|chordGroup|chordColor|groove|meter|mod|layout|ending|spice|block|richness)\.[A-Za-z.]+$/;

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
});

const field = (page) => page.locator('#progression-code');
const chips = (page) => page.locator('#progression button');
const sessionSend = (page, action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
const setup = async (page) => {
  await page.locator('#tune-btn').click();
  await expect(page.locator('#rack')).toBeVisible();
};
const enter = async (page, text) => {
  await field(page).fill(text);
  await field(page).press('Enter');
  await answered(page);
};
// die bekannte Folge: Muster 7, sonst nichts (in a-Moll vier Akkorde)
async function known(page) {
  await setup(page);
  await enter(page, '7');
  await expect(field(page)).toHaveValue('7.0.0.0');
}
const progressions = async (page) => (await fromSession(page, 'state')).progressions[0];
const select = (page, id) => page.locator(`#${id}-select`);
// eine Stellung des Schalters "Würfel": 0 einfach, 50 mittel, 100 reich
const dice = (page, value) => page.locator(`#richness input[value="${value}"]`);

test('Würfel: würfelt die Folge neu und lässt Variante und Form, wie sie sind', async ({ page }) => {
  await known(page);
  const variant = await page.locator('#play-variant').textContent();
  const form = (await fromSession(page, 'state')).track.form;
  // die eingegebene Zahl hält alle vier Stellen: der Würfel ändert nichts und sagt es
  expect((await progressions(page)).held).toEqual({ pattern: true, layout: true, ending: true, spice: true, chords: false });
  await page.locator('#roll-progression').click();
  await answered(page);
  expect((await progressions(page)).code).toEqual([7, 0, 0, 0]);
  expect((await fromSession(page, 'state')).notice).toBe('ui.allHeld');
  await expect(page.locator('#tuning-message')).toHaveText(de['ui.allHeld']);
  // freigegeben würfelt er
  await sessionSend(page, { action: 'releaseHolds' });
  await answered(page);
  await page.locator('#roll-progression').click();
  await answered(page);
  const after = await progressions(page);
  expect(after.held).toEqual({ pattern: false, layout: false, ending: false, spice: false, chords: false });
  expect(Number.isInteger(after.roll) && after.roll >= 1 && after.roll <= 9999).toBe(true);
  await expect(page.locator('#play-variant')).toHaveText(variant);
  expect((await fromSession(page, 'state')).track.form).toEqual(form);
});

test('Aufteilung "breit": acht Chips, die Zahl steht im Feld', async ({ page }) => {
  await known(page);
  await expect(chips(page)).toHaveCount(4);
  await select(page, 'layout').selectOption({ label: 'breit' });
  await answered(page);
  await expect(chips(page)).toHaveCount(8);
  await expect(field(page)).toHaveValue('7.1.0.0');
});

test('Würfel-Schalter auf "einfach" nach einem Würfel: die Bausteine stehen auf "schlicht", der Schalter bleibt nach dem Neuladen auf "einfach"', async ({ page }) => {
  await known(page);
  await page.locator('#roll-progression').click();
  await dice(page, 0).check();
  await answered(page);
  expect((await fromSession(page, 'state')).richness).toBe(0);
  for (const id of ['layout', 'ending', 'spice']) await expect(select(page, id), id).toHaveValue('0');
  await page.reload();
  await expect(dice(page, 0)).toBeChecked();
});

test('Würfel-Schalter: drei Stellungen, am Anfang "mittel"; jede Wahl schickt genau ein setRichness und wird gemerkt, auch mit der Pfeiltaste; nach dem Laden gilt der gemerkte Wert', async ({ page }) => {
  await setup(page);
  await expect(page.locator('#richness')).toHaveAccessibleName('Würfel');
  expect(await page.locator('#richness label').allTextContents()).toEqual(['einfach', 'mittel', 'reich']);
  await expect(dice(page, 50)).toBeChecked();
  // jedes gesendete setRichness zählen (die Seite schickt über window.__JUCE__.backend.emitEvent, session.js post)
  await page.evaluate(() => {
    const backend = window.__JUCE__.backend;
    const emit = backend.emitEvent.bind(backend);
    window.richnessSent = 0;
    backend.emitEvent = (name, data) => { if (data?.type === 'action' && JSON.parse(data.json).action === 'setRichness') window.richnessSent++; return emit(name, data); };
  });
  await dice(page, 100).check();
  await answered(page);
  expect((await fromSession(page, 'state')).richness).toBe(1);
  expect(await page.evaluate(() => window.richnessSent)).toBe(1);
  expect(await page.evaluate(() => localStorage.getItem('backingtrack.richness'))).toBe('100');
  // Pfeiltaste: eine Stellung zurück, wieder genau eine Aktion
  await dice(page, 100).press('ArrowLeft');
  await answered(page);
  await expect(dice(page, 50)).toBeChecked();
  expect((await fromSession(page, 'state')).richness).toBe(0.5);
  expect(await page.evaluate(() => window.richnessSent)).toBe(2);
  expect(await page.evaluate(() => localStorage.getItem('backingtrack.richness'))).toBe('50');
  // die App behält ihre Sitzung über ein Neuladen; ein anderer gemerkter Wert wird nach dem Laden geschickt
  await page.evaluate(() => localStorage.setItem('backingtrack.richness', '0'));
  await page.reload();
  await expect.poll(async () => (await fromSession(page, 'state')).richness).toBe(0);
  await expect(dice(page, 0)).toBeChecked();
});

test('Würfel-Schalter: bei einem Wert zwischen den Stellungen (ein Werkzeug schickt jeden von 0 bis 100) zeigt er die nächste', async ({ page }) => {
  await setup(page);
  for (const [value, stop] of [[10, 0], [30, 50], [80, 100]]) {
    await sessionSend(page, { action: 'setRichness', value });
    await answered(page);
    await expect(dice(page, stop), `${value}`).toBeChecked();
  }
  // ein gemerkter Wert zwischen den Stellungen gilt nach dem Laden als die nächste: die Sitzung bekommt 0 statt 20
  await page.evaluate(() => localStorage.setItem('backingtrack.richness', '20'));
  await page.reload();
  await expect.poll(async () => (await fromSession(page, 'state')).richness).toBe(0);
  await expect(dice(page, 0)).toBeChecked();
});

test('Feld: 7.0.1 ergibt acht Chips; 99, abc und leer werden gemeldet, die Chips bleiben, das Feld zeigt wieder die Zahl', async ({ page }) => {
  await known(page);
  await enter(page, '7.0.1');
  await expect(chips(page)).toHaveCount(8);
  const shown = await field(page).inputValue();
  expect(shown).toBe('7.0.1.0');
  for (const text of ['99', 'abc', '']) {
    const { refusals } = await fromSession(page, 'state');
    await enter(page, text);
    expect((await fromSession(page, 'state')).refusals, `"${text}"`).toBe(refusals + 1);
    await expect(page.locator('#tuning-message'), `"${text}"`).toHaveText(de['ui.codeInvalid']);
    await expect(chips(page)).toHaveCount(8);
    await expect(field(page)).toHaveValue(shown);
  }
  // eine eingefügte Zahl mit geschütztem Leerzeichen außen gilt
  await enter(page, ' 7.1 ');
  await expect(field(page)).toHaveValue('7.1.0.0');
});

// Muster, die nicht zu Hause beginnen (Spec 2026-12-09-muster-anfang): eines ohne Gewicht im Stil lässt sich von Hand wählen, gehalten bleibt es beim Würfeln stehen
test('Muster 20 in a-Moll bei Funk (dort ohne Gewicht): Chips Dm F Am G, Zahl 20.0.0.0; gehalten lässt der Würfel es über 10 Klicks stehen; 25 gibt es nicht', async ({ page }) => {
  await setup(page);
  for (const action of [{ action: 'setStyle', style: 'funk', from: 'play' }, { action: 'setRoot', root: 'A', from: 'play' }, { action: 'setScale', scale: 'minor', from: 'play' },
    { action: 'setChordColor', color: 'triads' }]) await sessionSend(page, action);
  await enter(page, '1'); // eine Folge
  await sessionSend(page, { action: 'releaseHolds' });
  await sessionSend(page, { action: 'setProgressionCount', count: 1 });
  await answered(page);
  await select(page, 'pattern').selectOption('20');
  await answered(page);
  await expect(chips(page)).toHaveText(['Dm', 'F', 'Am', 'G']);
  await expect(field(page)).toHaveValue('20.0.0.0');
  expect((await progressions(page)).held.pattern).toBe(true);
  for (let i = 1; i <= 10; i++) {
    await page.locator('#roll-progression').click();
    await answered(page);
    expect((await progressions(page)).code[0], `Klick ${i}`).toBe(20);
    // der Würfel hatte etwas Freies zu würfeln (er wurde nicht abgewiesen)
    if (i === 1) expect((await fromSession(page, 'state')).notice).not.toBe('ui.allHeld');
  }
  const { refusals } = await fromSession(page, 'state');
  await enter(page, '25');
  expect((await fromSession(page, 'state')).refusals).toBe(refusals + 1);
  await expect(page.locator('#tuning-message')).toHaveText(de['ui.codeInvalid']);
});

test('nach einem Akkord von Hand steht im Feld "bearbeitet" als Platzhalter, der Wert ist leer', async ({ page }) => {
  await known(page);
  await addChordByName(page, 'Am');
  await answered(page);
  await expect(field(page)).toHaveValue('');
  await expect(field(page)).toHaveAttribute('placeholder', de['ui.codeEdited']);
  await expect.poll(async () => (await fromSession(page, 'derived')).code.progressions[0].edited).toBe(true);
});

test('bearbeitete Folge: die drei Bausteine sind gesperrt, das Muster zeigt "–"; ein Muster gibt n.0.0.0 und die Folge ist nicht mehr bearbeitet', async ({ page }) => {
  await known(page);
  await enter(page, '7.1');
  await expect(field(page)).toHaveValue('7.1.0.0');
  await addChordByName(page, 'Am');
  await answered(page);
  for (const id of ['layout', 'ending', 'spice']) await expect(select(page, id), id).toBeDisabled();
  await expect(select(page, 'pattern')).toHaveValue('');
  await expect(select(page, 'pattern').locator('option:checked')).toHaveText('–');
  // gesendet wird das Muster allein: die Aufteilung "breit" der alten Zahl kommt nicht zurück
  await select(page, 'pattern').selectOption('7');
  await answered(page);
  expect((await progressions(page)).code).toEqual([7, 0, 0, 0]);
  expect((await fromSession(page, 'derived')).code.progressions[0].edited).toBe(false);
  await expect(field(page)).toHaveValue('7.0.0.0');
  for (const id of ['layout', 'ending', 'spice']) await expect(select(page, id), id).toBeEnabled();
});

test('lange Folge: 32 Akkorde sprengen die Seite nicht, das Display bleibt, der spielende Takt trägt aria-current, auch nach Takt 12', async ({ page }) => {
  test.setTimeout(90_000);
  await known(page);
  const { MAX_CHORDS } = await fromSession(page, 'tables');
  await openAddPop(page);
  const am = page.locator('#add-qualities button', { hasText: /^Am$/ });
  while ((await chips(page).count()) < MAX_CHORDS) {
    await page.locator('#add-btn').scrollIntoViewIfNeeded(); // „+“ wandert mit der Folge in weitere Zeilen, das Fenster mit ihm
    await am.click();
    await answered(page);
  }
  await page.locator('#add-pop').evaluate((el) => el.hidePopover());
  await expect(chips(page)).toHaveCount(MAX_CHORDS);
  expect(await page.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth)).toBe(true);
  const lcd = await page.locator('#now-lcd').boundingBox();
  expect(lcd.height, 'das Display behält seine Größe').toBeGreaterThan(80);
  // die Takte unter dem Display scrollen in sich (now-display.spec.js prüft das genauer)
  const prog = page.locator('#now-bars');
  expect(await prog.evaluate((el) => el.scrollHeight > el.clientHeight && getComputedStyle(el).overflowY === 'auto')).toBe(true);

  // die Folge läuft in jedem Teil von vorn: ein Teil von 32 Takten, damit Takt 14 der Akkord 14 ist
  while ((await fromSession(page, 'state')).track.form.sections.length > 1) await sessionSend(page, { action: 'deletePart' });
  await sessionSend(page, { action: 'editPart', field: 'bars', value: MAX_CHORDS });
  await page.locator('#play-go').click();
  await expect(page.locator('#progression [aria-current="true"]')).toHaveCount(1, { timeout: 10_000 });
  await page.evaluate(() => window.__JUCE__.backend.emitEvent('btg', { type: 'cursor', beats: 4 * 14 }));
  await expect.poll(() => chips(page).evaluateAll((els) => els.findIndex((el) => el.getAttribute('aria-current') === 'true')), { timeout: 10_000 }).toBeGreaterThanOrEqual(12);
  // der Chip des spielenden Takts liegt im Kasten der Takte unter dem Display, nicht außerhalb
  await expect.poll(() => prog.evaluate((box) => {
    const now = [...box.children].findIndex((el) => el.className.includes('role-now'));
    const [a, b] = [box.children[now].getBoundingClientRect(), box.getBoundingClientRect()];
    return now >= 0 && a.top >= b.top - 1 && a.bottom <= b.bottom + 1;
  }), { timeout: 10_000 }).toBe(true);
  await page.locator('#play-go').click();
});

test('in 3/4 ist der Eintrag "schnell" der Aufteilung gesperrt', async ({ page }) => {
  await known(page);
  await page.locator('#meter-chips [data-meter="3/4"]').click();
  await answered(page);
  const off = (text) => page.locator('#layout-select option', { hasText: text }).evaluate((o) => o.disabled);
  expect(await off('schnell')).toBe(true);
  expect(await off('breit')).toBe(false);
});

// die Namen in „Tonart“ und „Folge“ und der Schlüssel ihres Hinweises (Texte: Spec „Hinweise an den Namen“, i18n/de.js)
const NAMES = [
  ['label[for="key-select"]', 'hint.key'], ['label[for="scale-select"]', 'hint.scale'], ['#progression-title', 'hint.chords'], ['#color-title', 'hint.chordColor'],
  ['label[for="pattern-select"]', 'hint.pattern'], ['#roll-progression', 'hint.rollOne'], ['label[for="layout-select"]', 'hint.layout'], ['label[for="ending-select"]', 'hint.ending'],
  ['label[for="spice-select"]', 'hint.spice'], ['#richness-title', 'ui.diceHint'], ['#count-title', 'hint.count'], ['label[for="progression-code"]', 'hint.code'],
];
const tip = (page) => page.locator('#hint-tip');

test('jeder Name in „Tonart“ und „Folge“ hat seinen Hinweis: überfahren zeigt den Text der Sprachdatei', async ({ page }) => {
  await known(page);
  for (const [selector, key] of NAMES) {
    expect(de[key], key).toMatch(/\S/);
    const name = page.locator(selector);
    await name.scrollIntoViewIfNeeded();
    await name.hover();
    await expect(tip(page), key).toHaveText(de[key]);
    await expect(name, key).toHaveAttribute('aria-description', de[key]);
    await page.mouse.move(5, 300); // weg: der nächste Hinweis kommt wieder nach der halben Sekunde
    await expect(tip(page), key).toBeHidden();
  }
  // ein Name mit Hinweis ist punktiert unterstrichen, der Absatz neben der Zahl ist weg
  await expect(page.locator('label[for="layout-select"]')).toHaveCSS('text-decoration-style', 'dotted');
  await expect(page.locator('#progression-code-hint')).toHaveCount(0);
});

test('bei einer von Hand geänderten Folge zeigt das Feld jeder gesperrten Auswahl den Hinweis der Sperre, mit der Maus und mit dem Tastaturfokus; entsperrt ist er weg', async ({ page }) => {
  await known(page);
  const lockedField = (id) => page.locator(`.field:has(#${id}-select)`);
  for (const id of ['layout', 'ending', 'spice']) { // ohne Sperre hat das Feld keinen Hinweis und ist nicht fokussierbar
    await expect(lockedField(id), id).not.toHaveAttribute('data-i18n-hint', /.*/);
    await expect(lockedField(id), id).not.toHaveAttribute('tabindex', /.*/);
  }
  await addChordByName(page, 'Am');
  await answered(page);
  await expect(page.locator('#progression-code')).toHaveValue('');
  for (const id of ['layout', 'ending', 'spice']) {
    await expect(select(page, id), id).toBeDisabled();
    await expect(lockedField(id), id).toHaveAttribute('data-i18n-hint', 'hint.blocksLocked');
    await lockedField(id).locator('.lcd-select').hover({ position: { x: 40, y: 10 } }); // auf das gesperrte Display
    await expect(tip(page), id).toHaveText(de['hint.blocksLocked']);
    await page.mouse.move(5, 300);
    await expect(tip(page), id).toBeHidden();
  }
  // Tastatur: Tab erreicht das Feld, der Hinweis steht sofort; der Name darin behält seinen eigenen
  await select(page, 'pattern').focus();
  for (const id of ['layout', 'ending', 'spice']) {
    for (let i = 0; i < 6 && !(await page.evaluate((sel) => document.activeElement?.matches(sel), `.field:has(#${id}-select)`)); i++) await page.keyboard.press('Tab');
    await expect(lockedField(id), id).toBeFocused();
    await expect(tip(page), id).toHaveText(de['hint.blocksLocked'], { timeout: 400 });
  }
  await page.keyboard.press('Escape');
  await expect(tip(page)).toBeHidden();
  await page.locator('label[for="spice-select"]').hover();
  await expect(tip(page)).toHaveText(de['hint.spice']);
  // ein Würfel entsperrt (die Akkorde von Hand sind gehalten: erst freigeben): der Hinweis geht aus dem Feld, auch ein sichtbarer verschwindet, während der
  // Zeiger auf dem Feld ruht
  await page.mouse.move(5, 300);
  await lockedField('layout').locator('.lcd-select').hover({ position: { x: 40, y: 10 } });
  await expect(tip(page)).toHaveText(de['hint.blocksLocked']);
  await sessionSend(page, { action: 'releaseHolds' });
  await sessionSend(page, { action: 'rollProgression', roll: 5 });
  await answered(page);
  await expect(tip(page)).toBeHidden();
  for (const id of ['layout', 'ending', 'spice']) {
    await expect(lockedField(id), id).not.toHaveAttribute('data-i18n-hint', /.*/);
    await expect(lockedField(id), id).not.toHaveAttribute('tabindex', /.*/);
    await expect(lockedField(id), id).not.toHaveAttribute('aria-description', /.*/);
  }
});

test('Englisch: in den neuen Elementen steht kein roher Schlüssel', async ({ page }) => {
  await known(page);
  await chooseLanguage(page, 'en');
  await expect(page.locator('#mod-progression .module-title')).toHaveText('Progression');
  await answered(page);
  const texts = await page.evaluate(() => {
    const out = [];
    for (const el of document.querySelectorAll('#mod-progression, #new-progression, #start-code-wrap')) {
      for (const node of [el, ...el.querySelectorAll('*')]) {
        out.push(...[...node.childNodes].filter((n) => n.nodeType === 3).map((n) => n.textContent.trim()));
        for (const attr of ['aria-label', 'title', 'placeholder']) out.push(node.getAttribute(attr) ?? '');
        if (node.tagName === 'OPTION') out.push(node.textContent);
      }
    }
    return out.filter(Boolean);
  });
  expect(texts.length).toBeGreaterThan(10);
  expect(texts.filter((s) => RAW_KEY.test(s))).toEqual([]);
  // jede Aufteilung, jeder Schluss, jede Würze hat ein englisches Wort
  const code = (await fromSession(page, 'derived')).code.progressions[0]; // Folge A
  for (const kind of ['layout', 'ending', 'spice']) {
    const words = await select(page, kind).locator('option').allTextContents();
    expect(words, kind).toHaveLength(code.options[kind].length);
    expect(new Set(words).size, kind).toBe(words.length);
  }
  await expect(select(page, 'layout').locator('option').first()).toHaveText('plain');
});

test('Startseite: "andere Folge" würfelt nur die Folge, die Zahl steht in der Zeile der Variante', async ({ page }) => {
  await known(page);
  await page.locator('#play-back').click();
  await expect(page.locator('#start')).toBeVisible();
  const variant = await page.locator('#variant').inputValue();
  await sessionSend(page, { action: 'releaseHolds' }); // die eingegebene Zahl hält alle vier Stellen und die Anzahl
  await sessionSend(page, { action: 'setProgressionCount', count: 1 }); // die Anzahl frei würfelte „andere Folge“ auch: dann zwei Folgen und in der Zeile „*-…“
  await answered(page);
  const before = await progressions(page);
  await page.locator('#new-progression').click();
  await answered(page);
  const after = await progressions(page);
  expect(after.roll).not.toBe(before.roll);
  expect(after.held).toEqual({ pattern: false, layout: false, ending: false, spice: false, chords: false });
  await expect(page.locator('#variant')).toHaveValue(variant);
  const { code } = await fromSession(page, 'derived');
  expect(code.text).not.toBeNull();
  await expect(page.locator('#start-code')).toHaveText(code.text);
  // eine Folge von Hand: keine Zahl in der Zeile
  await page.locator('#tune-btn').click();
  await addChordByName(page, 'Am');
  await answered(page);
  await page.locator('#play-back').click();
  await expect(page.locator('#start-code')).toHaveText('');
});

// Akkord außerhalb der Tonart durch die Seite (Task 9): C-Dur mit der Zahl 3.0.0.3, Würze "Zwischendominante": C E7 | Am
test('3.0.0.3 in C-Dur: der Chip des ersten Takts heißt "C E7", Display und Griffbrett zeigen ihn, "Los" spielt, ein Klick nimmt den E7 weg', async ({ page }) => {
  await setup(page);
  await sessionSend(page, { action: 'setScale', scale: 'major', from: 'play' });
  await sessionSend(page, { action: 'setRoot', root: 'C', from: 'play' });
  await sessionSend(page, { action: 'setChordColor', color: 'triads' }); // die Farbe des Stils hängt an der zufälligen Startvariante (sonst etwa "Cadd9 E7")
  await enter(page, '3.0.0.3');
  await expect(field(page)).toHaveValue('3.0.0.3');
  await expect(chips(page).first()).toHaveText('C E7');
  await expect(page.locator('#message')).toHaveText('');
  await expect(page.locator('#now-bars > span').first()).toHaveText('C E7'); // die Takte unter dem Display
  await expect(page.locator('#fretboard .fret-note[data-string]')).not.toHaveCount(0);

  await page.locator('#play-go').click();
  await expect.poll(async () => (await fromSession(page, 'engine')).playing, { timeout: 10_000 }).toBe(true);
  await expect(page.locator('#now-lcd')).not.toHaveAttribute('data-idle', '', { timeout: 10_000 });
  await page.locator('#play-go').click();
  await expect.poll(async () => (await fromSession(page, 'engine')).playing, { timeout: 10_000 }).toBe(false);

  await chips(page).first().click();
  await answered(page);
  await expect(chips(page).first()).toHaveText('C');
});

test('Griffbrett bei E7 in C-Dur: G# ist ein Akkordton außerhalb der Leiter und steht auf dem Brett', async ({ page }) => {
  await setup(page);
  await sessionSend(page, { action: 'setScale', scale: 'major', from: 'play' });
  await sessionSend(page, { action: 'setRoot', root: 'C', from: 'play' });
  await enter(page, '3.0.0.3');
  await answered(page);
  const { fretboard } = await fromSession(page, 'position');
  const outside = fretboard.filter((n) => !n.scale && (n.current || n.next));
  expect(outside.length, 'Töne außerhalb der Leiter in position().fretboard').toBeGreaterThan(0);
  await page.locator('#labels-names').click().catch(() => {});
  const shown = await page.locator('#fretboard .fret-note[data-role~="outside"]:visible').allTextContents();
  expect(shown.length, 'sichtbare Noten außerhalb der Leiter').toBeGreaterThan(0);
  expect(shown.every((s) => s === 'G#' || s === 'Ab' || s === 'G♯' || s === 'A♭'), shown.join(',')).toBe(true);
});
