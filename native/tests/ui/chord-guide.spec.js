// Die Liste zum Anfügen eines Akkords (geführte Akkordauswahl, chord-guide.js und preview.js; Entwurf docs/superpowers/specs/2026-12-09-akkordauswahl-design.md, Abschnitt 5;
// native/PROTOKOLL.md Abschnitt 4 und 7): echte Seite der App. Ausgang: a-Moll, Dreiklänge, die Folge Am F (alles als Aktionen gesetzt, nichts von der gewürfelten
// Variante angenommen). Mitgeschrieben wird, was die Seite der Hülle schickt (`window.__rec`); die Sätze der Erklärungen prüft der Anhang des Entwurfs (die Regeln als
// Browser-Skript, `candidates`) als Gegenrechnung. Die App ist stumm: Vorschauen laufen und werden gemessen, nichts erreicht die Lautsprecher.
import { readFileSync } from 'node:fs';
import { test, expect, answered, chooseLanguage, fromSession, settled } from './fixture.js';
import { barsOfA, addChordByName, send, state, record, posts, previews, actions } from './chord-helpers.js';
import de from '../../app/ui/i18n/de.js';

// der Anhang des Entwurfs (legt `Engine` an `self` ab): seine Regeln rechnen die Zeilen, die die Seite zeigen muss
const annex = {};
new Function('self', readFileSync(new URL('../../../docs/superpowers/specs/2026-12-09-akkordauswahl-regeln.js', import.meta.url), 'utf8'))(annex);
const { Engine } = annex;

const RAW_KEY = /^(ui|guide|hint|mode|chord|chordGroup|chordColor|scale)\.[A-Za-z.]+$/;
const TIMEOUT = 10_000;

test.use({ locale: 'de-DE' });

const tip = (page) => page.locator('#hint-tip');
// die Gruppe in Worten, mit der jeder Hinweis einer Zeile beginnt
const groupLine = (group) => de['guide.groupOf'].replace('{group}', de[`guide.group.${group}`]);
const pop = (page) => page.locator('#add-pop');
const rows = (page) => page.locator('#add-pop .guide-row');
const row = (page, name) => page.locator('#add-pop .guide-row', { has: page.locator('.guide-name', { hasText: new RegExp(`^${name}$`) }) });
const item = (page, name) => page.locator('#add-pop .guide-item', { has: page.locator('.guide-name', { hasText: new RegExp(`^${name}$`) }) });
const chips = (page) => page.locator('#progression .chip');
const line = (page) => page.locator('#guide-line');

// die Antwort von `chordGuide`, wie die Sitzung sie gibt (über die Tür der Seite, mit einer Nummer, die die Seite nicht kennt)
let number = 7_000_000;
const guide = (page, request) => page.evaluate(([json, seq]) => new Promise((resolve) => {
  window.__JUCE__.backend.addEventListener('chordGuide', (m) => { if (m.seq === seq) resolve(JSON.parse(m.json)); });
  window.__JUCE__.backend.emitEvent('btg', { type: 'chordGuide', json, seq });
}), [JSON.stringify(request), ++number]);

// Die Folge Am F als einzige Folge, a-Moll mit Dreiklängen, schnell (200 bpm: ein Takt 1,2 s)
async function arrange(page, { tempo = 200 } = {}) {
  for (const a of [{ action: 'setProgressionCount', count: 1 }, { action: 'setRoot', root: 'A', from: 'play' }, { action: 'setScale', scale: 'minor', from: 'play' },
    { action: 'setChordColor', color: 'triads' }, { action: 'setTempo', bpm: tempo, from: 'play' }]) await send(page, a);
  await answered(page);
  // auf einen ganzen Takt herunter (ein geteilter Takt verliert erst seinen zweiten Akkord), dann Am und F
  for (;;) {
    const bars = barsOfA((await state(page)).track);
    if (bars.length === 1 && !bars[0].change) break;
    await send(page, { action: 'removeChord', progression: 0, index: 0 });
    await answered(page);
  }
  await send(page, { action: 'replaceChord', progression: 0, index: 0, root: 'A', quality: 'min' });
  await send(page, { action: 'addChord', progression: 0, root: 'F', quality: 'maj' });
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'F']);
}

async function openList(page) {
  await page.locator('#add-btn').click();
  await expect(rows(page).first()).toBeVisible();
}

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.locator('#tune-btn').click();
  await expect(page.locator('#rack')).toBeVisible();
  await arrange(page);
  await record(page);
});

test('„+“ öffnet die Liste: Titel, die Zeilen in der Reihenfolge der Regeln, der Trenner, Gruppe, Stufe, Name und Wort je Zeile', async ({ page }) => {
  await openList(page);
  await expect(page.locator('#add-btn')).toHaveAttribute('aria-expanded', 'true');
  await expect(pop(page).locator('.guide-title')).toHaveText('Nächster Akkord nach F');
  await expect(pop(page).locator('.guide-order')).toHaveText('Oben steht, was nach F am nächsten liegt.');
  expect(await pop(page).locator('.guide-legend .guide-leg').allTextContents()).toEqual(['kommt an', 'führt weiter', 'Spannung', 'von außerhalb']);
  expect(await rows(page).locator('.guide-name').allTextContents()).toEqual(['E', 'Em', 'Am', 'C', 'G', 'Dm', 'F', 'Bdim', 'Bb', 'D']);
  expect(await rows(page).locator('.guide-word').allTextContents()).toEqual(['Spannung', 'Spannung, weich', 'kommt an', 'kommt an, heller', 'führt weiter', 'führt weiter, dunkler', 'bleibt', 'sperrig', 'düster', 'heller']);
  expect(await rows(page).evaluateAll((els) => els.map((el) => el.dataset.group))).toEqual(['tension', 'tension', 'home', 'home', 'move', 'move', 'move', 'tension', 'outside', 'outside']);
  // der Trenner steht zwischen den Zeilen der Tonart und denen von außerhalb
  expect(await pop(page).evaluate((el) => [...el.children].filter((c) => c.matches('.guide-item, .guide-divider')).map((c) => (c.matches('.guide-divider') ? `- ${c.textContent}` : c.querySelector('.guide-name').textContent))))
    .toEqual(['E', 'Em', 'Am', 'C', 'G', 'Dm', 'F', 'Bdim', '- von außerhalb der Tonart', 'Bb', 'D']);
  // Stufe und Name sind die der Sitzung (romanDegree und der Name des Kerns), Wort und Erklärung die Rechnung des Anhangs
  const answer = await guide(page, { progression: 0, addHalf: false });
  expect(answer.before).toBe('F');
  const listed = [...answer.inKey, ...answer.outside];
  expect(await rows(page).locator('.guide-name').allTextContents()).toEqual(listed.map((c) => c.name));
  expect(await rows(page).locator('.guide-deg').allTextContents()).toEqual(listed.map((c) => c.degree));
  const key = { root: 'A', mode: 'minor' };
  const expected = Engine.candidates(key, Engine.known(key, { pc: 5, q: 'maj' }), Engine.known(key, { pc: 9, q: 'min' }), true);
  const oracle = [...expected.inKey, ...expected.outside];
  expect(oracle.map((c) => c.name)).toEqual(listed.map((c) => c.name));
  // der Hinweis nennt zuerst die Gruppe in Worten (wer die Farbe nicht sieht), dann die Absätze des Anhangs
  expect(await rows(page).evaluateAll((els) => els.map((el) => el.dataset.hintText))).toEqual(oracle.map((c, i) => [groupLine(listed[i].group), ...c.text].join('\n\n')));
  expect(await rows(page).locator('.guide-word').allTextContents()).toEqual(oracle.map((c) => c.word));
});

test('bis die Antwort der Sitzung da ist, steht nichts Halbes da; die Liste zeigt sich ganz', async ({ page }) => {
  await page.evaluate(() => { window.__rec.hold = true; });
  await page.locator('#add-btn').click();
  await expect.poll(() => page.evaluate(() => window.__rec.held.length)).toBe(1);
  await expect(pop(page)).toBeHidden();
  await expect(rows(page)).toHaveCount(0);
  await expect(page.locator('#add-btn')).toHaveAttribute('aria-expanded', 'false');
  await page.evaluate(() => window.__rec.release());
  await expect(rows(page)).toHaveCount(10);
  await expect(pop(page)).toBeVisible();
  await expect(pop(page).locator('.guide-title')).toBeVisible();
  await expect(page.locator('#guide-take')).toBeVisible();
});

test('ohne Wahl sind „▶ Akkord“, „▶ In der Folge“ und „Übernehmen“ gesperrt und sagen warum; die Folge zeigt „?“', async ({ page }) => {
  await openList(page);
  for (const id of ['#guide-hear', '#guide-hear-all', '#guide-take']) {
    await expect(page.locator(id)).toBeDisabled();
    await expect(page.locator(id)).toHaveAttribute('data-i18n-hint', 'guide.pickFirst');
    await expect(page.locator(id)).toHaveAccessibleDescription(de['guide.pickFirst']);
  }
  await expect(line(page)).toHaveText('Am · F · ?');
  await expect(page.locator('.guide-line-label')).toHaveText('Folge:');
  await expect(page.locator('#add-pop .guide-row[aria-pressed="true"]')).toHaveCount(0);
});

test('Klick auf E: genau eine Vorschau (kind chord, E als maj), die Folge bleibt, die Tasten sind frei', async ({ page }) => {
  await openList(page);
  const before = await state(page);
  await row(page, 'E').click();
  expect(await previews(page)).toEqual([{ kind: 'chord', progression: 0, chord: { root: 'E', quality: 'maj' } }]);
  await expect(line(page)).toHaveText('Am · F · E');
  await expect(line(page).locator('.guide-new')).toHaveText('E');
  await expect(row(page, 'E')).toHaveAttribute('aria-pressed', 'true');
  for (const id of ['#guide-hear', '#guide-hear-all', '#guide-take']) {
    await expect(page.locator(id)).toBeEnabled();
    await expect(page.locator(id)).not.toHaveAttribute('data-i18n-hint', /.*/);
    await expect(page.locator(id)).toHaveAccessibleDescription('');
  }
  expect((await posts(page, 'action')).length, 'der Klick schickt keine Aktion').toBe(0);
  await settled(page);
  expect((await state(page)).track.bars).toEqual(before.track.bars);
  await expect(chips(page)).toHaveText(['Am', 'F']);
  // „▶ Akkord“ spielt ihn noch einmal
  await page.locator('#guide-hear').click();
  expect((await previews(page)).length).toBe(2);
  expect((await previews(page))[1]).toEqual((await previews(page))[0]);
});

test('mit der Akkordfarbe Septakkorde wählt der Klick auf E die Art E7; unter „Art“ ist sie als Art der Akkordfarbe gekennzeichnet', async ({ page }) => {
  await send(page, { action: 'setChordColor', color: 'sevenths' });
  await answered(page);
  await openList(page);
  await row(page, 'E').click();
  expect((await previews(page)).map((p) => p.chord)).toEqual([{ root: 'E', quality: 'dom7' }]);
  await expect(line(page)).toHaveText(/E7$/);
  await item(page, 'E').locator('.guide-more').click();
  const colour = item(page, 'E').locator('.guide-kind[data-colour]');
  await expect(colour).toHaveCount(1);
  await expect(colour).toHaveText(/^E7/);
  await expect(colour).toHaveAttribute('aria-label', `E7, ${de['chord.dom7']}, ${de['guide.kindColour']}`);
  await expect(colour).toHaveAttribute('aria-pressed', 'true');
});

test('unter den aufgeklappten Arten steht, was der gestrichelte Rand und die Raute bedeuten; jede Zeile erklärt nur die Zeichen, die ihre Arten tragen', async ({ page }) => {
  await send(page, { action: 'setChordColor', color: 'sevenths' });
  await answered(page);
  await openList(page);
  const key = item(page, 'E').locator('.guide-key');
  await expect(key).toBeHidden();
  await item(page, 'E').locator('.guide-more').click();
  await expect(key).toBeVisible();
  await expect(key.locator('.guide-key-out')).toHaveText(de['guide.kindOutside']);
  await expect(key.locator('.guide-key-colour')).toHaveText(de['guide.kindColour']);
  // das Zeichen selbst steht vor dem Text: gestrichelt wie der Rand der Art, die Raute wie an der Art
  expect(await key.locator('.guide-key-out').evaluate((el) => getComputedStyle(el, '::before').borderTopStyle)).toBe('dashed');
  expect(await key.locator('.guide-key-colour').evaluate((el) => getComputedStyle(el, '::before').content)).toBe('"◆"');
  // die Erklärung steht unter den Arten, in ihrer eigenen Zeile
  const last = await item(page, 'E').locator('.guide-kind').last().boundingBox();
  expect((await key.boundingBox()).y).toBeGreaterThanOrEqual(last.y + last.height);
  // die Arten sagen dasselbe schon in ihrem Namen; ein Vorleser hört es nicht doppelt
  await expect(key).toHaveAttribute('aria-hidden', 'true');
  const signs = await pop(page).locator('.guide-item').evaluateAll((items) => items.map((it) => ({
    name: it.querySelector('.guide-name').textContent,
    out: [!!it.querySelector('.guide-kind.guide-out'), !!it.querySelector('.guide-key-out')],
    colour: [!!it.querySelector('.guide-kind[data-colour]'), !!it.querySelector('.guide-key-colour')],
  })));
  expect(signs.length).toBeGreaterThan(7);
  for (const { name, out, colour } of signs) {
    expect(out[1], `${name}: gestrichelt`).toBe(out[0]);
    expect(colour[1], `${name}: Raute`).toBe(colour[0]);
  }
});

test('„Art“ an E: die elf Arten, gestrichelt die mit fremdem Ton; ein Klick auf E7 spielt sie und setzt E7 in die Folge', async ({ page }) => {
  await openList(page);
  const more = item(page, 'E').locator('.guide-more');
  const kinds = item(page, 'E').locator('.guide-kind');
  await expect(kinds.first()).toBeHidden();
  await expect(more).toHaveAttribute('aria-expanded', 'false');
  await expect(more).toHaveAccessibleName('andere Akkordart für E');
  await more.click();
  await expect(more).toHaveAttribute('aria-expanded', 'true');
  expect(await kinds.allTextContents()).toEqual(['E', 'Eaug', 'Esus2', 'Esus4', 'E5', 'E7', 'Emaj7', 'E6', 'Eadd9', 'E9', 'Emaj9']);
  expect(await item(page, 'E').locator('.guide-kind.guide-out').allTextContents()).toEqual(['Esus2', 'Emaj7', 'E6', 'Eadd9', 'E9', 'Emaj9']);
  // der Name der Art: kurz, lang (wie im Fenster von früher), dann ob ein Ton fremd ist
  await expect(item(page, 'E').locator('.guide-kind.guide-out').first()).toHaveAttribute('aria-label', `Esus2, ${de['chord.sus2']}, ${de['guide.kindOutside']}`);
  await expect(item(page, 'E').locator('.guide-kind[data-quality="dom7"]')).toHaveAccessibleName(`E7, ${de['chord.dom7']}`);
  expect(await item(page, 'E').locator('.guide-kind').evaluateAll((els) => els.map((el) => getComputedStyle(el).outlineStyle))).toEqual(['none', 'none', 'dashed', 'none', 'none', 'none', 'dashed', 'dashed', 'dashed', 'dashed', 'dashed']);
  // der Name der Art und ihr Klang stehen im Hinweis und als Beschreibung
  const e7 = item(page, 'E').locator('.guide-kind[data-quality="dom7"]');
  await expect(e7).toHaveAttribute('data-hint-text', /^E7 · Dominantseptakkord \(E, G#, B, D\): Dur mit kleiner Septime/);
  await e7.click();
  expect(await previews(page)).toEqual([{ kind: 'chord', progression: 0, chord: { root: 'E', quality: 'dom7' } }]);
  await expect(line(page)).toHaveText('Am · F · E7');
  await expect(e7).toHaveAttribute('aria-pressed', 'true');
  await expect(row(page, 'E')).toHaveAttribute('aria-pressed', 'true');
});

test('Bdim hat vier Arten: Bdim, B5, Bm7b5 und Bdim7', async ({ page }) => {
  await openList(page);
  await item(page, 'Bdim').locator('.guide-more').click();
  expect(await item(page, 'Bdim').locator('.guide-kind').allTextContents()).toEqual(['Bdim', 'B5', 'Bm7b5', 'Bdim7']);
});

test('„▶ In der Folge“: eine Vorschau der Folge mit E und dem Schalter; „■ Stopp“; der klingende Akkord ist markiert; am Ende wieder „▶ In der Folge“', async ({ page }) => {
  await openList(page);
  await row(page, 'E').click();
  // was in #guide-line markiert war, nacheinander
  await page.evaluate(() => {
    const marks = (window.__marks = []);
    new MutationObserver(() => { const on = document.querySelector('#guide-line .guide-on')?.textContent ?? null; if (on !== null && on !== marks.at(-1)) marks.push(on); })
      .observe(document.getElementById('guide-line'), { subtree: true, childList: true, attributes: true });
  });
  await page.locator('#guide-hear-all').click();
  expect((await previews(page)).slice(1)).toEqual([{ kind: 'progression', progression: 0, chord: { root: 'E', quality: 'maj' }, band: true }]);
  await expect(page.locator('#guide-hear-all')).toHaveText('■ Stopp');
  await expect.poll(() => page.evaluate(() => window.__marks), { timeout: TIMEOUT }).toEqual(['Am', 'F', 'E']);
  await expect(page.locator('#guide-hear-all')).toHaveText('▶ In der Folge', { timeout: TIMEOUT });
  await expect(line(page).locator('.guide-on')).toHaveCount(0);
  await expect(line(page)).toHaveText('Am · F · E');
  expect((await posts(page, 'stop')).length, 'sie endete von selbst').toBe(0);
});

test('Klick auf „■ Stopp“ schickt stop und stellt „▶ In der Folge“ wieder her', async ({ page }) => {
  await send(page, { action: 'setTempo', bpm: 60, from: 'play' }); // ein Takt 4 s: die Vorschau läuft sicher noch
  await answered(page);
  await openList(page);
  await row(page, 'Em').click();
  await page.locator('#guide-hear-all').click();
  await expect(page.locator('#guide-hear-all')).toHaveText('■ Stopp');
  await expect.poll(async () => (await fromSession(page, 'engine')).preview, { timeout: TIMEOUT }).toBe((await posts(page, 'preview')).at(-1).seq);
  await page.locator('#guide-hear-all').click();
  expect((await posts(page, 'stop')).length).toBe(1);
  await expect(page.locator('#guide-hear-all')).toHaveText('▶ In der Folge');
  await expect.poll(async () => (await fromSession(page, 'engine')).preview, { timeout: TIMEOUT }).toBeUndefined();
});

test('der Schalter Band | Akkorde: „Akkorde“ gewählt, die nächste Vorschau der Folge trägt band: false; nach einem Neuladen der Seite steht er noch so', async ({ page }) => {
  test.setTimeout(60_000);
  await openList(page);
  const group = page.getByRole('radiogroup', { name: 'Anhören der Folge' });
  const hearAll = page.locator('#guide-hear-all');
  // erst „Band“, wie der Schalter am Anfang steht (nichts wird geschrieben), bis die Vorschau endet
  await expect(group.getByRole('radio', { name: 'Band' })).toBeChecked();
  await row(page, 'E').click();
  await hearAll.click();
  expect((await previews(page)).at(-1)).toEqual({ kind: 'progression', progression: 0, chord: { root: 'E', quality: 'maj' }, band: true });
  await expect(hearAll).toHaveText('▶ In der Folge', { timeout: TIMEOUT });
  // dann „Akkorde“: der Speicher der WebView hält die Stellung
  await group.locator('input[value="chords"]').click();
  await expect(group.getByRole('radio', { name: 'Akkorde' })).toBeChecked();
  await hearAll.click();
  expect((await previews(page)).at(-1)).toEqual({ kind: 'progression', progression: 0, chord: { root: 'E', quality: 'maj' }, band: false });
  expect(await page.evaluate(() => JSON.parse(localStorage.getItem('backingtrack.layout')).preview)).toBe('chords');
  // die Stellung merkt der Speicher der WebView: ein Neuladen, kein Neustart. Die Folge steht in der Sitzung; sie wird trotzdem wieder durch Aktionen gesetzt
  await page.reload();
  await expect(page.locator('#go')).toHaveText(/\S/);
  if (!(await page.locator('#rack').isVisible())) await page.locator('#tune-btn').click();
  await expect(page.locator('#rack')).toBeVisible();
  await arrange(page);
  await record(page);
  await expect(page.locator('input[name="preview-band"][value="chords"]')).toBeChecked();
  await expect(page.locator('input[name="preview-band"][value="band"]')).not.toBeChecked();
  await openList(page);
  await expect(page.locator('input[name="guide-band"][value="chords"]')).toBeChecked();
  await expect(page.locator('input[name="guide-band"][value="band"]')).not.toBeChecked();
  await row(page, 'E').click();
  await page.locator('#guide-hear-all').click();
  expect((await previews(page)).at(-1)).toEqual({ kind: 'progression', progression: 0, chord: { root: 'E', quality: 'maj' }, band: false });
});

test('„Übernehmen“ schickt addChord mit E7 und schließt die Liste; die Folge wird Am, F, E7', async ({ page }) => {
  await openList(page);
  await item(page, 'E').locator('.guide-more').click();
  await item(page, 'E').locator('.guide-kind[data-quality="dom7"]').click();
  await page.locator('#guide-take').click();
  expect(await actions(page, 'addChord')).toEqual([{ action: 'addChord', root: 'E', quality: 'dom7', progression: 0 }]);
  await expect(pop(page)).toBeHidden();
  await expect(page.locator('#add-btn')).toHaveAttribute('aria-expanded', 'false');
  await expect(page.locator('#add-btn')).toBeFocused();
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'F', 'E7']);
});

test('Doppelklick auf eine Zeile: eine Vorschau, ein addChord, die Liste schließt; ebenso auf eine Art', async ({ page }) => {
  await openList(page);
  await row(page, 'C').dblclick();
  expect((await previews(page)).length, 'der zweite Klick spielt nicht').toBe(1);
  expect(await actions(page, 'addChord')).toEqual([{ action: 'addChord', root: 'C', quality: 'maj', progression: 0 }]);
  await expect(pop(page)).toBeHidden();
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'F', 'C']);
  await openList(page);
  await item(page, 'G').locator('.guide-more').click();
  await item(page, 'G').locator('.guide-kind[data-quality="sus4"]').dblclick();
  expect((await previews(page)).length).toBe(2);
  expect((await actions(page, 'addChord')).at(-1)).toEqual({ action: 'addChord', root: 'G', quality: 'sus4', progression: 0 });
  await expect(pop(page)).toBeHidden();
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'F', 'C', 'Gsus4']);
});

// Bricht #guide-line mit dem gewählten Kandidaten um eine Zeile mehr um, rückt die unten angelegte Liste hoch, und der zweite Klick eines Doppelklicks trifft die Zeile
// darunter. Das Umbrechen hängt an Schrift und Breite; der Test gibt den Fall selbst: der erste Klick auf Am, der zweite (derselbe Doppelklick) auf C
test('ein Doppelklick, dessen zweiter Klick auf einer anderen Zeile landet: er übernimmt, was der erste wählte, und spielt nichts mehr an', async ({ page }) => {
  await openList(page);
  const [first, second] = await Promise.all([row(page, 'Am').boundingBox(), row(page, 'C').boundingBox()]);
  await page.mouse.move(first.x + first.width / 2, first.y + first.height / 2);
  await page.mouse.down({ clickCount: 1 });
  await page.mouse.up({ clickCount: 1 });
  await page.mouse.move(second.x + second.width / 2, second.y + second.height / 2);
  await page.mouse.down({ clickCount: 2 });
  await page.mouse.up({ clickCount: 2 });
  expect(await actions(page, 'addChord')).toEqual([{ action: 'addChord', root: 'A', quality: 'min', progression: 0 }]);
  expect(await previews(page), 'nur der erste Klick spielt an').toEqual([{ kind: 'chord', progression: 0, chord: { root: 'A', quality: 'min' } }]);
  await expect(pop(page)).toBeHidden();
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'F', 'Am']);
});

test('„+“, dann Esc oder ein Klick daneben, bevor die Sitzung antwortet: die Liste öffnet nicht', async ({ page }) => {
  for (const abandon of [() => page.keyboard.press('Escape'), () => page.locator('#mod-progression-title').click()]) {
    await page.evaluate(() => { window.__rec.hold = true; });
    await page.locator('#add-btn').click();
    await expect.poll(() => page.evaluate(() => window.__rec.held.length)).toBe(1);
    await abandon();
    // die Antwort kommt: die Seite hat sie gelesen, wenn der Hörer danach dran ist
    await page.evaluate(() => { window.__answered = new Promise((resolve) => window.__JUCE__.backend.addEventListener('chordGuide', () => setTimeout(resolve, 100))); });
    await page.evaluate(() => window.__rec.release());
    await page.evaluate(() => window.__answered);
    await expect(pop(page)).toBeHidden();
    await expect(rows(page)).toHaveCount(0);
    await expect(page.locator('#add-btn')).toHaveAttribute('aria-expanded', 'false');
  }
});

test('„½ Takt“: die Frage und die Vorschau tragen addHalf, „Übernehmen“ teilt den letzten Takt; in 3/4 ist die Taste gesperrt, mit ihrem Hinweis', async ({ page }) => {
  await openList(page);
  const half = page.locator('#add-half');
  await expect(half).toHaveText('½ Takt');
  await expect(half).toBeEnabled();
  await expect(half).toHaveAttribute('data-i18n-hint', 'ui.addHalfHint');
  await expect(half).toHaveAttribute('aria-pressed', 'false');
  await half.click();
  await expect(half).toHaveAttribute('aria-pressed', 'true');
  expect((await posts(page, 'chordGuide')).at(-1).json).toEqual({ progression: 0, addHalf: true });
  // die Frage ändert die Nachbarn: davor steht der Akkord des letzten Takts (F), nicht ein zweiter
  await expect(pop(page).locator('.guide-title')).toHaveText('Nächster Akkord nach F');
  await row(page, 'C').click();
  expect((await previews(page)).at(-1)).toEqual({ kind: 'chord', progression: 0, addHalf: true, chord: { root: 'C', quality: 'maj' } });
  await expect(line(page)).toHaveText('Am · F C');
  await page.locator('#guide-take').click();
  expect(await actions(page, 'addChord')).toEqual([{ action: 'addChord', root: 'C', quality: 'maj', progression: 0, half: true }]);
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'F C']);
  // der letzte Takt ist geteilt: „½ Takt“ ist gesperrt und sagt warum
  await openList(page);
  await expect(page.locator('#add-half')).toBeDisabled();
  await expect(page.locator('#add-half')).toHaveAttribute('data-i18n-hint', 'ui.addHalfWhy.split');
  await expect(page.locator('#add-half')).toHaveAccessibleDescription(de['ui.addHalfWhy.split']);
  await page.keyboard.press('Escape');
  // 3/4 hat keine Hälfte: gesperrt, mit diesem Grund
  await send(page, { action: 'setMeter', meter: '3/4' });
  await arrange(page);
  await openList(page);
  await expect(page.locator('#add-half')).toBeDisabled();
  await expect(page.locator('#add-half')).toHaveAttribute('data-i18n-hint', 'ui.addHalfWhy.meter');
  await expect(page.locator('#add-half')).toHaveAccessibleDescription(de['ui.addHalfWhy.meter']);
  expect([de['ui.addHalfWhy.split'], de['ui.addHalfWhy.meter']]).toEqual(['Der letzte Takt ist schon geteilt.', 'Diese Taktart hat keinen halben Takt.']);
});

test('Hinweis: über der Zeile E die Gruppe und drei Absätze mit dem Wortlaut des Anhangs, neben der Liste; mit der Tastatur sofort', async ({ page }) => {
  await openList(page);
  const expected = Engine.candidates({ root: 'A', mode: 'minor' }, Engine.known({ root: 'A', mode: 'minor' }, { pc: 5, q: 'maj' }), Engine.known({ root: 'A', mode: 'minor' }, { pc: 9, q: 'min' }), true).inKey[0].text;
  expect(expected.length).toBe(3);
  expect(expected[0]).toMatch(/^F → E: Die Grundtöne sind Nachbarn, /);
  // ein Zeiger auf der Zeile: der Kasten kommt erst nach einer halben Sekunde
  await page.evaluate(() => {
    const times = (window.__hintTimes = { over: null, open: null });
    document.querySelector('#add-pop .guide-row').addEventListener('pointerover', () => { times.over ??= performance.now(); });
    document.getElementById('hint-tip').addEventListener('toggle', (e) => { if (e.newState === 'open') times.open ??= performance.now(); });
  });
  await row(page, 'E').hover();
  await expect(tip(page)).toBeVisible();
  const times = await page.evaluate(() => window.__hintTimes);
  expect(times.open - times.over, 'vom Überfahren bis zum Kasten').toBeGreaterThanOrEqual(495);
  expect(await tip(page).locator('p').allTextContents()).toEqual([groupLine('tension'), ...expected]);
  // neben der Liste, nicht über einer Zeile: rechts davon (sonst links), innerhalb des Fensters
  const [box, list] = await Promise.all([tip(page).boundingBox(), pop(page).boundingBox()]);
  expect(box.x >= list.x + list.width || box.x + box.width <= list.x, `Kasten ${JSON.stringify(box)} neben Liste ${JSON.stringify(list)}`).toBe(true);
  expect(box.y).toBeGreaterThanOrEqual(0);
  expect(box.y + box.height).toBeLessThanOrEqual(900);
  expect(box.width).toBeLessThanOrEqual(21 * 16 + 1);
  // mit der Tastatur: sofort (Pfeil zur nächsten Zeile)
  await page.locator('#add-pop .guide-row').first().focus();
  await page.evaluate(() => {
    const times = (window.__keyTimes = { key: null, open: null });
    addEventListener('keydown', () => { times.key = performance.now(); }, { capture: true, once: true });
    document.getElementById('hint-tip').addEventListener('toggle', (e) => { if (e.newState === 'open') times.open ??= performance.now(); });
  });
  await page.keyboard.press('ArrowDown');
  await expect(row(page, 'Em')).toBeFocused();
  await expect.poll(() => page.evaluate(() => window.__keyTimes.open)).not.toBeNull();
  const keyed = await page.evaluate(() => window.__keyTimes);
  expect(keyed.open - keyed.key, 'vom Tastendruck bis zum Kasten').toBeLessThan(300);
  await expect(tip(page).locator('p')).toHaveCount(4);
});

test('Tastatur allein: öffnen, Pfeile zu C, Enter spielt, Tab bis „Übernehmen“, Enter fügt C an', async ({ page }) => {
  await page.locator('#add-btn').focus();
  await page.keyboard.press('Enter');
  await expect(row(page, 'E')).toBeFocused();
  for (let i = 0; i < 3; i++) await page.keyboard.press('ArrowDown');
  await expect(row(page, 'C')).toBeFocused();
  await page.keyboard.press('Enter');
  expect(await previews(page)).toEqual([{ kind: 'chord', progression: 0, chord: { root: 'C', quality: 'maj' } }]);
  // Tab erreicht „Art“, die Arten und den Fuß
  await page.keyboard.press('Tab');
  await expect(item(page, 'C').locator('.guide-more')).toBeFocused();
  await page.keyboard.press('Enter');
  await page.keyboard.press('Tab');
  await expect(item(page, 'C').locator('.guide-kind').first()).toBeFocused();
  for (let i = 0; i < 60 && !(await page.locator('#guide-take').evaluate((el) => el === document.activeElement)); i++) await page.keyboard.press('Tab');
  await expect(page.locator('#guide-take')).toBeFocused();
  await page.keyboard.press('Enter');
  await expect(pop(page)).toBeHidden();
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'F', 'C']);
});

test('Esc schließt die Liste und beendet eine laufende Vorschau mit genau einem stop', async ({ page }) => {
  await send(page, { action: 'setTempo', bpm: 60, from: 'play' }); // ein Takt 4 s
  await answered(page);
  await page.locator('#add-btn').focus();
  await page.keyboard.press('Enter');
  await expect(row(page, 'E')).toBeFocused();
  await page.keyboard.press('Enter');
  await expect.poll(async () => (await fromSession(page, 'engine')).preview, { timeout: TIMEOUT }).toBe((await posts(page, 'preview')).at(-1).seq);
  await page.keyboard.press('Escape');
  await expect(pop(page)).toBeHidden();
  await expect(page.locator('#add-btn')).toBeFocused();
  expect((await posts(page, 'stop')).length).toBe(1);
  await expect.poll(async () => (await fromSession(page, 'engine')).preview, { timeout: TIMEOUT }).toBeUndefined();
  // eine Liste ohne Vorschau schickt kein stop
  await page.keyboard.press('Enter');
  await expect(rows(page).first()).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(pop(page)).toBeHidden();
  expect((await posts(page, 'stop')).length).toBe(1);
});

test('drei schnelle Klicks auf drei Zeilen: drei Vorschauen, die Folge zeigt die dritte Wahl, keine Taste steht auf „■ Stopp“', async ({ page }) => {
  await openList(page);
  for (const name of ['E', 'Em', 'Am']) await row(page, name).click();
  expect((await previews(page)).map((p) => p.chord.root + p.chord.quality)).toEqual(['Emaj', 'Emin', 'Amin']);
  await expect(line(page)).toHaveText('Am · F · Am');
  await expect(row(page, 'Am')).toHaveAttribute('aria-pressed', 'true');
  await expect(page.locator('#add-pop .guide-row[aria-pressed="true"]')).toHaveCount(1);
  // sofort gelesen, nicht abgewartet: die Frist von 2 s setzte eine falsche Beschriftung sonst zurück, bevor der Test sie sähe
  const label = () => page.locator('#guide-hear-all').evaluate((el) => el.textContent);
  expect(await label()).toBe('▶ In der Folge');
  await expect(page.locator('#guide-hear')).toHaveText('▶ Akkord');
  // und ein Klick auf eine Zeile, während die Folge spielt, ersetzt ihre Vorschau: „▶ In der Folge“ ist wieder da
  await page.locator('#guide-hear-all').click();
  expect(await label()).toBe('■ Stopp');
  await row(page, 'C').click();
  expect(await label()).toBe('▶ In der Folge');
});

test('Tonart oder Skalenart ändern sich bei offener Liste: sie schließt sich, kein Fehler der Seite; ein addChord mit dem alten Kandidaten ändert nichts', async ({ page }) => {
  await openList(page);
  await row(page, 'Bb').click();
  await send(page, { action: 'setScale', scale: 'major', from: 'play' });
  await expect(pop(page)).toBeHidden();
  await expect(page.locator('#add-btn')).toHaveAttribute('aria-expanded', 'false');
  await answered(page);
  const before = (await state(page)).track.bars;
  // Bb gehört in A-Dur nicht zu den Kandidaten: die Sitzung nimmt es nicht
  await send(page, { action: 'addChord', progression: 0, root: 'Bb', quality: 'maj' });
  await answered(page);
  expect((await state(page)).track.bars).toEqual(before);
  // die Folge ändert sich bei offener Liste: sie schließt auch
  await send(page, { action: 'setScale', scale: 'minor', from: 'play' });
  await answered(page);
  await openList(page);
  await send(page, { action: 'removeChord', progression: 0, index: 0 });
  await expect(pop(page)).toBeHidden();
});

test('eine Folge mit MAX_CHORDS Takten: „Übernehmen“ schließt die Liste, die Folge bleibt, die Meldung sagt es', async ({ page }) => {
  const { MAX_CHORDS } = await fromSession(page, 'tables');
  // genau so viele, wie fehlen: erst „Übernehmen“ stößt an die Grenze, die Meldung steht vorher nicht da
  for (let i = barsOfA((await state(page)).track).length; i < MAX_CHORDS; i++) await send(page, { action: 'addChord', progression: 0, root: 'A', quality: 'min' });
  await answered(page);
  await expect(chips(page)).toHaveCount(MAX_CHORDS);
  await expect(page.locator('#tuning-message')).toHaveText('');
  await openList(page);
  await row(page, 'E').click();
  await page.locator('#guide-take').click();
  await expect(pop(page)).toBeHidden();
  await answered(page);
  await expect(page.locator('#tuning-message')).toHaveText(de['ui.progressionFull'].replace('{max}', String(MAX_CHORDS)));
  await expect(chips(page)).toHaveCount(MAX_CHORDS);
});

test('Sprachwechsel bei offener Liste: Titel, Wörter und Tasten englisch, die Wahl bleibt, kein roher Schlüssel', async ({ page }) => {
  await openList(page);
  await row(page, 'E').click();
  await chooseLanguage(page, 'en');
  await expect(pop(page).locator('.guide-title')).toHaveText('Next chord after F');
  await expect(pop(page).locator('.guide-order')).toHaveText('At the top is what lies closest after F.');
  expect(await pop(page).locator('.guide-legend .guide-leg').allTextContents()).toEqual(['comes home', 'moves on', 'tension', 'from outside']);
  await expect(row(page, 'E').locator('.guide-word')).toHaveText('tension');
  await expect(page.locator('#guide-hear')).toHaveText('▶ Chord');
  await expect(page.locator('#guide-hear-all')).toHaveText('▶ In the progression');
  await expect(page.locator('#guide-take')).toHaveText('Take');
  await expect(page.locator('#add-half')).toHaveText('½ bar');
  await expect(pop(page).locator('.guide-divider')).toHaveText('from outside the key');
  await expect(row(page, 'E')).toHaveAttribute('aria-pressed', 'true');
  await expect(line(page)).toHaveText('Am · F · E');
  await expect(page.locator('.guide-line-label')).toHaveText('Progression:');
  await item(page, 'E').locator('.guide-more').click();
  await expect(item(page, 'E').locator('.guide-kind[data-quality="dom7"]')).toHaveAttribute('data-hint-text', /^E7 · Dominant seventh \(E, G#, B, D\): major with a minor seventh: it rubs/);
  expect(await texts(page)).toEqual([]);
  await chooseLanguage(page, 'de');
  await expect(pop(page).locator('.guide-title')).toHaveText('Nächster Akkord nach F');
  await expect(item(page, 'E').locator('.guide-more')).toHaveAttribute('aria-expanded', 'true');
});

// jeder Text der Liste und ihrer Hinweise, der ein roher Schlüssel, ein offener Platzhalter oder leer ist
const texts = (page) => pop(page).evaluate((el, source) => {
  const raw = new RegExp(source);
  const all = [...el.querySelectorAll('*')].flatMap((n) => [[...n.childNodes].filter((c) => c.nodeType === 3).map((c) => c.textContent.trim()).filter(Boolean), n.dataset.hintText, n.getAttribute('aria-label'),
    n.getAttribute('aria-description')].flat().filter(Boolean));
  return all.filter((s) => raw.test(s) || /[{}]|undefined|\bnull\b/.test(s));
}, RAW_KEY.source);

test('beide Sprachen, alle sechs Skalenarten: kein roher Schlüssel in der Liste und ihren Hinweisen, jede Zeile hat ein Wort und eine Erklärung', async ({ page }) => {
  test.setTimeout(120_000);
  const modes = [['A', 'minor'], ['C', 'major'], ['A', 'dorian'], ['E', 'phrygian'], ['F', 'lydian'], ['G', 'mixolydian']];
  for (const lang of ['de', 'en']) {
    await chooseLanguage(page, lang);
    for (const [root, scale] of modes) {
      await send(page, { action: 'setRoot', root, from: 'play' });
      await send(page, { action: 'setScale', scale, from: 'play' });
      await answered(page);
      await openList(page);
      expect(await texts(page), `${lang} ${root} ${scale}`).toEqual([]);
      const listed = await rows(page).evaluateAll((els) => els.map((el) => ({ word: el.querySelector('.guide-word').textContent, why: el.dataset.hintText, name: el.getAttribute('aria-label') })));
      expect(listed.length, `${root} ${scale}`).toBeGreaterThanOrEqual(9);
      for (const r of listed) {
        expect(r.word, r.name).not.toBe('');
        expect(r.why.split('\n\n').length, r.name).toBeGreaterThanOrEqual(3); // die Gruppe und mindestens zwei Absätze der Erklärung
      }
      await item(page, listed[0].name.split(',')[0]).locator('.guide-more').click(); // auch die Hinweise der Arten
      expect(await texts(page), `${lang} ${root} ${scale} mit Arten`).toEqual([]);
      if (scale === 'dorian' && lang === 'de') {
        // A-Dorisch: die Grundtöne der Tonart (wie sie das Fenster von früher bot), geordnet nach den Regeln
        const { chordOptions } = await fromSession(page, 'derived');
        const inKey = await rows(page).evaluateAll((els) => els.slice(0, 7).map((el) => el.dataset.root));
        expect([...inKey].sort()).toEqual(chordOptions.map((o) => o.root).sort());
      }
      await page.keyboard.press('Escape');
      await expect(pop(page)).toBeHidden();
    }
  }
});

test('360 px Breite, 560 px Höhe: nichts scrollt waagerecht, der Fuß mit „Übernehmen“ steht im Bild, jede Zeile und Taste ist mindestens 44 px hoch', async ({ page }) => {
  await page.setViewportSize({ width: 360, height: 560 });
  await openList(page);
  await row(page, 'E').click();
  await item(page, 'E').locator('.guide-more').click();
  const view = await page.evaluate(() => ({ doc: document.documentElement.scrollWidth <= document.documentElement.clientWidth, w: innerWidth, h: innerHeight }));
  expect(view.doc).toBe(true);
  expect(await pop(page).evaluate((el) => el.scrollWidth <= el.clientWidth)).toBe(true);
  const take = await page.locator('#guide-take').boundingBox();
  expect(take.y).toBeGreaterThanOrEqual(0);
  expect(take.y + take.height).toBeLessThanOrEqual(view.h);
  expect(take.x + take.width).toBeLessThanOrEqual(view.w);
  const list = await pop(page).boundingBox();
  expect(list.x).toBeGreaterThanOrEqual(0);
  expect(list.x + list.width).toBeLessThanOrEqual(view.w);
  expect(list.y).toBeGreaterThanOrEqual(0);
  expect(list.y + list.height).toBeLessThanOrEqual(view.h);
  const heights = await pop(page).locator('.guide-row, .guide-more, .guide-kind, .guide-btn, .tri-switch label').evaluateAll((els) => els.filter((el) => el.checkVisibility()).map((el) => [el.className, el.getBoundingClientRect().height]));
  expect(heights.length).toBeGreaterThan(30);
  for (const [name, h] of heights) expect(h, name).toBeGreaterThanOrEqual(43.5);
  // und ein Scrollen der Liste lässt den Fuß stehen
  await pop(page).evaluate((el) => { el.scrollTop = el.scrollHeight; });
  await pop(page).evaluate((el) => { el.scrollTop = 0; });
  const again = await page.locator('#guide-take').boundingBox();
  expect(again.y + again.height).toBeLessThanOrEqual(view.h);
  // die Liste scrollt senkrecht (die Zeilen sind höher als das Fenster)
  expect(await pop(page).evaluate((el) => el.scrollHeight > el.clientHeight)).toBe(true);
});

test('Zugänglichkeit: die Liste hat den Titel als Namen, jede Zeile einen Namen aus Akkord, Stufe und Wort und die Erklärung als Beschreibung, der Schalter ist eine radiogroup mit Namen', async ({ page }) => {
  await openList(page);
  await expect(pop(page)).toHaveAttribute('role', 'dialog');
  await expect(pop(page)).toHaveAccessibleName('Nächster Akkord nach F');
  const answer = await guide(page, { progression: 0, addHalf: false });
  const oracle = [...answer.inKey, ...answer.outside];
  const expected = Engine.candidates({ root: 'A', mode: 'minor' }, Engine.known({ root: 'A', mode: 'minor' }, { pc: 5, q: 'maj' }), Engine.known({ root: 'A', mode: 'minor' }, { pc: 9, q: 'min' }), true);
  const annex_ = [...expected.inKey, ...expected.outside];
  for (const [i, cand] of oracle.entries()) {
    const r = row(page, cand.name);
    await expect(r).toHaveAccessibleName(`${cand.name}, ${cand.degree}, ${annex_[i].word}`);
    // die Beschreibung nennt die Gruppe in Worten und dann die Erklärung (der Name berechnet Absätze als ein Leerzeichen)
    await expect(r).toHaveAccessibleDescription([groupLine(cand.group), ...annex_[i].text].join(' '));
  }
  await expect(page.getByRole('radiogroup', { name: 'Anhören der Folge' })).toBeVisible();
  await expect(page.getByRole('radiogroup', { name: 'Anhören der Folge' }).getByRole('radio')).toHaveCount(2);
  await expect(page.locator('#add-btn')).toHaveAttribute('aria-haspopup', 'dialog');
});

test('addChordByName fügt Akkorde über die Liste an (der Helfer der anderen Tests)', async ({ page }) => {
  await addChordByName(page, 'G', '#mod-progression');
  await addChordByName(page, 'Bdim');
  await answered(page);
  await expect(chips(page)).toHaveText(['Am', 'F', 'G', 'Bdim']);
  expect((await previews(page)).length, 'der Helfer spielt nichts an').toBe(0);
});
