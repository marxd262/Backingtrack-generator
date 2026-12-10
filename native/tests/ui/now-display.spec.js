// Das Panel „Folge“ oben rechts mit dem Display (klingender Akkord groß auf der Drittellinie, nächster klein auf der Zweidrittellinie, darunter ein
// Balken, der bis zum Wechsel voll läuft), die Takte darunter, das Panel „Tonart“ links (Grundton allein, Skala, Tempo, Stil) und die Zahl der
// Folge in der Kopfleiste. Die Regeln stehen im Kern (position().span, native/PROTOKOLL.md Abschnitt 4); gelesen wird in einem Zug: das Display und
// das, was die Sitzung zuletzt sagte, gehören zum selben render(). Jeder Test stellt zuerst eine bekannte Folge her: Zahl 1 in a-Moll mit
// Dreiklängen, Am Am Dm E, ohne Liedform (24 Takte), schnell (200 bpm: ein Takt 1,2 s).
import { test, expect, answered, chooseLanguage, fromSession } from './fixture.js';
import { addChordByName, toOneChord, deleteChord, oneProgression } from './chord-helpers.js';
import { verseChorus } from './progression-helpers.js';
import de from '../../app/ui/i18n/de.js';
import en from '../../app/ui/i18n/en.js';

const BAR_TIMEOUT = 10_000;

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
// ein Takt hat vier Schläge; der Cursor steht im Stand an dem Takt, den die Seite zeigt
const moveCursor = (page, bar) => page.evaluate((beats) => window.__JUCE__.backend.emitEvent('btg', { type: 'cursor', beats }), bar * 4);
const playGo = (page) => page.locator('#play-go');

async function known(page, code = '1') {
  await page.locator('#tune-btn').click();
  await expect(page.locator('#rack')).toBeVisible();
  await sendAll(page, [
    { action: 'setRoot', root: 'A', from: 'play' }, { action: 'setScale', scale: 'minorPentatonic', from: 'play' }, { action: 'setChordColor', color: 'triads' },
    { action: 'enterProgressionCode', text: code }, { action: 'setFormTemplate', template: 'off' }, { action: 'setFormTarget', bars: 24 }, { action: 'setTempo', bpm: 200, from: 'play' },
  ]);
}

// was das Display zeigt und was die Sitzung zuletzt sagte, in einem Zug gelesen; der Balken in Schlägen seiner Spanne (k) und als Breite
const look = (page) => page.evaluate(async () => {
  const { session } = await import('./session.js');
  const p = session.position;
  const text = (id) => document.getElementById(id).textContent;
  const bar = document.getElementById('now-bar').getBoundingClientRect().width;
  const full = document.getElementById('now-bar').parentElement.getBoundingClientRect().width;
  const steps = p.span ? p.span.to - p.span.from : 0;
  return { idle: document.getElementById('now-lcd').hasAttribute('data-idle'), now: text('play-now'), next: text('play-next'), bar, full, k: (bar / full) * steps,
    position: { name: p.name, nextName: p.nextName, index: p.index, beat: p.beat, span: p.span } };
});

// alle 12 ms ein Blick, ms lang (nur Zeiten, in denen das Display spielt), in der Seite: was das Display zeigt und was die Sitzung dazu sagte
const watch = (page, ms) => page.evaluate(async (limit) => {
  const { session } = await import('./session.js');
  const out = [];
  const end = performance.now() + limit;
  while (performance.now() < end) {
    const p = session.position;
    const bar = document.getElementById('now-bar').getBoundingClientRect().width;
    const full = document.getElementById('now-bar').parentElement.getBoundingClientRect().width;
    const text = (id) => document.getElementById(id).textContent;
    if (!document.getElementById('now-lcd').hasAttribute('data-idle') && p.span) {
      out.push({ f: bar / full, k: (bar / full) * (p.span.to - p.span.from), from: p.span.from, bar, full, now: text('play-now'), next: text('play-next'), index: p.index, name: p.name, nextName: p.nextName });
    }
    await new Promise((r) => setTimeout(r, 12));
  }
  return out;
}, ms);

test('Stand: gedämpft der Akkord am Cursor und der nächste, der Balken leer; ein Klick in den Verlauf auf Takt 3 zeigt Dm und E', async ({ page }) => {
  await known(page);
  await expect(page.locator('#play-now')).toHaveText('Am');
  await expect(page.locator('#play-next')).toHaveText('Dm');
  const s = await look(page);
  expect(s.idle).toBe(true);
  expect(s.bar).toBe(0);
  for (const id of ['#play-now', '#play-next']) expect(Number(await page.locator(id).evaluate((el) => getComputedStyle(el).opacity)), id).toBeLessThan(1);
  expect(await page.locator('#play-now').evaluate((el) => getComputedStyle(el).color)).toBe('rgb(185, 242, 107)'); // --lcd-ink
  expect(await page.locator('#play-next').evaluate((el) => getComputedStyle(el).color)).toBe('rgb(111, 227, 230)'); // --lcd-ink-2
  expect(await page.locator('#now-lcd').evaluate((el) => getComputedStyle(el).backgroundColor)).toBe('rgb(22, 26, 20)'); // --lcd

  await moveCursor(page, 2);
  await expect(page.locator('#play-now')).toHaveText('Dm');
  await expect(page.locator('#play-next')).toHaveText('E');
  expect((await look(page)).bar).toBe(0);
});

test('Spielen: klingender und nächster Akkord gleichen position() an jedem Takt, der Balken wächst im selben Akkord und beginnt beim Wechsel neu', async ({ page }) => {
  test.setTimeout(90_000);
  await known(page);
  await playGo(page).click();
  const wrong = [];
  const seen = new Map(); // Eintrag der Folge -> was das Display zeigte
  let previous = null;
  let grew = 0, restarted = 0, smooth = 0;
  await expect.poll(async () => {
    const s = await look(page);
    if (s.idle || !s.position.span) return false;
    if (s.now !== s.position.name || s.next !== s.position.nextName) wrong.push(JSON.stringify(s));
    seen.set(s.position.index, s.now);
    if (s.bar > s.full + 0.5) wrong.push(`der Balken läuft über: ${JSON.stringify(s)}`);
    if (s.k % 1 > 0.2 && s.k % 1 < 0.8) smooth++;
    if (previous) {
      if (previous.position.span.from === s.position.span.from) {
        if (s.bar < previous.bar - 0.5) wrong.push(`der Balken schrumpft im selben Akkord: ${previous.bar} -> ${s.bar}`);
        if (s.bar > previous.bar + 1) grew++;
      } else if (s.bar < previous.bar - 1) restarted++;
    }
    previous = s;
    return seen.size === 4 && grew >= 3 && restarted >= 2;
  }, { timeout: 4 * BAR_TIMEOUT, intervals: [40] }).toBe(true);
  expect(wrong).toEqual([]);
  expect([...seen.entries()].sort()).toEqual([[0, 'Am'], [1, 'Am'], [2, 'Dm'], [3, 'E']]);
  expect(smooth, 'läuft gleichmäßig, nicht nur von Schlag zu Schlag').toBeGreaterThan(5);
  await playGo(page).click();
  await expect.poll(async () => (await look(page)).idle).toBe(true); // nach dem Stopp: wieder gedämpft, der Balken leer
  expect((await look(page)).bar).toBe(0);
});

test.describe('weniger Bewegung', () => {
  test.use({ reducedMotion: 'reduce' });

  test('der Balken ändert sich nur von Schlag zu Schlag', async ({ page }) => {
    await known(page);
    await playGo(page).click();
    await expect.poll(async () => (await look(page)).idle, { timeout: BAR_TIMEOUT }).toBe(false);
    const samples = await watch(page, 3000); // mehr als zwei Takte
    expect(samples.length).toBeGreaterThan(50);
    const off = samples.filter(({ k }) => Math.abs(k - Math.round(k)) > 0.02);
    expect(off, 'Werte zwischen zwei Schlägen').toEqual([]);
    expect(new Set(samples.map(({ k, from }) => `${from}:${Math.round(k)}`)).size, 'es springt weiter').toBeGreaterThanOrEqual(3);
    await playGo(page).click();
  });
});

test('Zahl 16 (geteilte Takte): im zweiten Takt wechselt der klingende Akkord in der Taktmitte von Dm auf G, und der Balken beginnt neu', async ({ page }) => {
  test.setTimeout(90_000);
  await known(page, '16');
  await expect(page.locator('#progression .chip')).toHaveText(['Am', 'Dm G', 'Am', 'Dm G']);
  await playGo(page).click();
  await expect.poll(async () => (await look(page)).idle, { timeout: BAR_TIMEOUT }).toBe(false);
  // in der Seite beobachtet (alle 12 ms): der Wechsel in der Taktmitte liegt zwischen zwei Blicken, die der Testprozess nicht sicher so dicht setzt.
  // Vier Takte dauern 4,8 s: in 6 s kommt der zweite Takt ganz vor
  const samples = await watch(page, 6000);
  const wrong = samples.filter((s) => s.now !== s.name || s.next !== s.nextName).map((s) => JSON.stringify(s));
  expect(wrong).toEqual([]);
  const second = samples.filter((s) => s.index === 1);
  const g = second.findIndex((s, i) => s.now === 'G' && second[i - 1]?.now === 'Dm');
  expect(g, 'im zweiten Takt folgt G auf Dm').toBeGreaterThan(0);
  const [lastDm, firstG] = [second[g - 1], second[g]];
  expect(second.filter((s) => s.now === 'Dm').every((s) => s.next === 'G')).toBe(true);
  expect(second.filter((s) => s.now === 'G').every((s) => s.next === 'Am')).toBe(true);
  expect(firstG.from - lastDm.from, 'die Taktmitte: zwei Schläge später').toBe(2);
  expect(lastDm.bar, 'Dm lief fast voll').toBeGreaterThan(lastDm.full * 0.5);
  expect(firstG.bar, 'G beginnt neu').toBeLessThan(lastDm.bar / 2);
  await playGo(page).click();
});

test('ein Akkord allein: der nächste bleibt leer, der Balken auch, im Stand und beim Spielen', async ({ page }) => {
  await known(page);
  await page.locator('#mod-progression').scrollIntoViewIfNeeded();
  await toOneChord(page);
  await answered(page);
  await expect(page.locator('#play-next')).toHaveText('');
  expect((await look(page)).bar).toBe(0);
  await expect(page.locator('#now-lcd')).toHaveAccessibleName(/^jetzt \S+$/); // ui.nowOnly
  await playGo(page).click();
  await expect(page.locator('#play-position')).toHaveText(/^Takt [2-9] von/, { timeout: BAR_TIMEOUT });
  const s = await look(page);
  expect(s.idle).toBe(false);
  expect(s.next).toBe('');
  expect(s.bar).toBe(0);
  await playGo(page).click();
});

test('lauter gleiche Akkorde (Am Am Am): kein nächster, der Balken leer, im Stand und beim Spielen über einen Taktwechsel', async ({ page }) => {
  await known(page);
  await page.locator('#mod-progression').scrollIntoViewIfNeeded();
  await toOneChord(page);
  for (let i = 0; i < 3; i++) await addChordByName(page, 'Am');
  await deleteChord(page, page.locator('#progression .chip').first()); // der Akkord, der übrig blieb
  await answered(page);
  await expect(page.locator('#progression .chip')).toHaveText(['Am', 'Am', 'Am']);
  await expect(page.locator('#play-now')).toHaveText('Am');
  await expect(page.locator('#play-next')).toHaveText('');
  expect((await look(page)).bar).toBe(0);
  await playGo(page).click();
  await expect.poll(async () => (await look(page)).idle, { timeout: BAR_TIMEOUT }).toBe(false);
  const seen = [];
  await expect.poll(async () => {
    const s = await look(page);
    seen.push(s);
    return new Set(seen.filter((x) => !x.idle).map((x) => x.position.index)).size;
  }, { timeout: 2 * BAR_TIMEOUT, intervals: [40] }).toBeGreaterThanOrEqual(2);
  for (const s of seen.filter((x) => !x.idle)) {
    expect(s.now, JSON.stringify(s)).toBe('Am');
    expect(s.next, JSON.stringify(s)).toBe('');
    expect(s.bar, JSON.stringify(s)).toBe(0);
    expect(s.position.span, JSON.stringify(s)).toBeNull();
  }
  await playGo(page).click();
});

test('lange Namen: klingender und nächster berühren sich nicht und liegen im Display, im Einstellen und im Fokus; der klingende ist höher', async ({ page }) => {
  await known(page);
  await sendAll(page, [{ action: 'setRoot', root: 'F#', from: 'play' }, { action: 'setScale', scale: 'minor', from: 'play' }]);
  // die zwei längsten Namen auf verschiedenen Grundtönen, die diese Tonart zulässt (Namen wie F#m7b5 und C#dim7), von Hand über „+“ angefügt
  const { chordOptions } = await fromSession(page, 'derived');
  const names = chordOptions.flatMap((o) => o.qualities.map((q) => ({ root: o.root, name: o.names[q] }))).sort((a, b) => b.name.length - a.name.length);
  const first = names[0];
  const second = names.find((n) => n.root !== first.root);
  expect(first.name.length, `der längste Name: ${first.name}`).toBeGreaterThanOrEqual(6);
  await toOneChord(page);
  await addChordByName(page, first.name);
  await addChordByName(page, second.name);
  await deleteChord(page, page.locator('#progression .chip').first());
  await expect(page.locator('#progression .chip')).toHaveText([first.name, second.name]);
  await answered(page);
  await expect(page.locator('#play-now')).toHaveText(first.name);
  await expect(page.locator('#play-next')).toHaveText(second.name);
  for (const mode of ['setup', 'focus']) {
    await expect(page.locator('#play')).toHaveAttribute('data-mode', mode);
    const r = await page.evaluate(() => {
      const box = (id) => document.getElementById(id).getBoundingClientRect().toJSON();
      return { lcd: box('now-lcd'), now: box('play-now'), next: box('play-next') };
    });
    expect(r.now.right, `${mode}: berühren sich nicht`).toBeLessThan(r.next.left);
    for (const part of [r.now, r.next]) {
      expect(part.left, mode).toBeGreaterThanOrEqual(r.lcd.left);
      expect(part.right, mode).toBeLessThanOrEqual(r.lcd.right);
      expect(part.top, mode).toBeGreaterThanOrEqual(r.lcd.top);
      expect(part.bottom, mode).toBeLessThanOrEqual(r.lcd.bottom);
    }
    expect(r.now.height, `${mode}: der klingende ist höher`).toBeGreaterThan(r.next.height);
    await page.locator('#mode-switch').click();
  }
});

test('im Fokus ist die Schrift des klingenden Akkords größer als im Einstellen', async ({ page }) => {
  await known(page);
  const size = () => page.locator('#play-now').evaluate((el) => parseFloat(getComputedStyle(el).fontSize));
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'setup');
  const setup = await size();
  await page.locator('#mode-switch').click();
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'focus');
  expect(await size()).toBeGreaterThan(setup);
});

test('das Display hat den Namen aus beiden Akkorden und seinen Hinweis, es ist keine Live-Region; der Balken ist nur Bild', async ({ page }) => {
  await known(page);
  const lcd = page.locator('#now-lcd');
  await expect(lcd).toHaveAccessibleName('jetzt Am, als nächstes Dm');
  await expect(lcd).toHaveAttribute('aria-description', 'Groß der Akkord, der gerade klingt, klein der nächste. Der Balken läuft voll, bis der Wechsel kommt.');
  await expect(lcd).toHaveAttribute('data-i18n-hint', 'hint.now');
  expect(await lcd.evaluate((el) => !el.closest('[aria-live], [role="status"], [role="alert"], [role="log"]'))).toBe(true);
  await expect(page.locator('#now-bar').locator('xpath=..')).toHaveAttribute('aria-hidden', 'true');
  await chooseLanguage(page, 'en');
  await expect(lcd).toHaveAccessibleName('now Am, next Dm');
  await expect(lcd).toHaveAttribute('aria-description', en['hint.now']);
  expect(en['hint.now']).not.toBe(de['hint.now']);
  await expect(page.locator('#mod-now-title')).toHaveText(en['mod.progression']);
});

test('die Takte: ein Feld je Takt mit den Rollen von position().progressions (die klingende Folge), nur Anzeige', async ({ page }) => {
  await known(page);
  await expect(page.locator('#mod-now-title')).toHaveText('Folge');
  const cells = page.locator('#now-bars > *');
  await expect(cells).toHaveCount(4);
  await expect(cells).toHaveText(['Am', 'Am', 'Dm', 'E']);
  await expect(page.locator('#now-bars button')).toHaveCount(0);
  const { progressions, playing } = await fromSession(page, 'position');
  const progression = progressions[playing];
  expect(await cells.evaluateAll((els) => els.map((el) => [...el.classList].find((c) => c.startsWith('role-'))))).toEqual(progression.map((p) => `role-${p.role}`));
  expect(await cells.evaluateAll((els) => els.map((el) => el.dataset.degree))).toEqual(progression.map((p) => p.degree));
  // vier je Reihe: bei vier Takten eine Reihe
  expect(new Set(await cells.evaluateAll((els) => els.map((el) => Math.round(el.getBoundingClientRect().top)))).size).toBe(1);
  await playGo(page).click();
  await expect.poll(() => cells.evaluateAll((els) => els.filter((el) => el.classList.contains('role-now')).length), { timeout: BAR_TIMEOUT }).toBe(1);
  await playGo(page).click();
});

// Zwei Folgen: Zahl 1-6 (A Am Am Dm E, B Am Dm E Am), eine Strophe auf A und ein Refrain auf B zu je acht Takten; im Stand zeigt der Cursor jeden Takt
async function twoProgressions(page) {
  await known(page, '1-6');
  await verseChorus(page);
}
const letterBox = (page) => page.evaluate(() => {
  const box = (id) => document.getElementById(id).getBoundingClientRect();
  const lcd = box('now-lcd');
  const text = (id) => document.getElementById(id).textContent;
  const color = (id) => getComputedStyle(document.getElementById(id)).color;
  return { now: text('now-letter'), next: text('next-letter'), nowColor: color('now-letter'), nextColor: color('next-letter'),
    nowBox: box('now-letter').toJSON(), nextBox: box('next-letter').toJSON(), lcd: lcd.toJSON(), playNow: box('play-now').toJSON(), playNext: box('play-next').toJSON() };
});
const overlap = (a, b) => a.width > 0 && b.width > 0 && a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom;

test('zwei Folgen: in der Strophe steht „A“, im letzten Takt davor „▸ B“ mit dem ersten Akkord von B als nächstem, im Refrain „B“; die Takte sind die der klingenden Folge', async ({ page }) => {
  await twoProgressions(page);
  const cells = page.locator('#now-bars > *');
  const nowAt = () => cells.evaluateAll((els) => els.findIndex((el) => el.classList.contains('role-now')));
  const expectNowAt = (i) => expect.poll(nowAt).toBe(i);
  await moveCursor(page, 0);
  await expect(page.locator('#now-letter')).toHaveText('A');
  await expect(page.locator('#next-letter')).toHaveText('');
  await expect(cells).toHaveText(['Am', 'Am', 'Dm', 'E']);
  await expectNowAt(0);
  // der letzte Takt der Strophe (Takt 8): E klingt, der nächste Akkord ist der erste von B
  await moveCursor(page, 7);
  await expect(page.locator('#next-letter')).toHaveText('▸ B');
  await expect(page.locator('#now-letter')).toHaveText('A');
  await expect(cells).toHaveText(['Am', 'Am', 'Dm', 'E']);
  await expectNowAt(3);
  const { progressions } = await fromSession(page, 'position');
  await expect(page.locator('#play-now')).toHaveText('E');
  await expect(page.locator('#play-next')).toHaveText(progressions[1][0].name);
  await expect(page.locator('#now-lcd')).toHaveAccessibleName(de['ui.nowNext'].replace('{now}', 'E').replace('{next}', progressions[1][0].name)); // der Name bleibt: keine Buchstaben darin
  // der Refrain: B, kein Buchstabe rechts, die Takte von B mit dem klingenden im Bild
  await moveCursor(page, 8);
  await expect(page.locator('#now-letter')).toHaveText('B');
  await expect(page.locator('#next-letter')).toHaveText('');
  await expect(cells).toHaveText(['Am', 'Dm', 'E', 'Am']);
  await expectNowAt(0);
  await moveCursor(page, 10);
  await expectNowAt(2);
  await expect(page.locator('#now-letter')).toHaveText('B');
});

test('zwei Folgen: die Buchstaben tragen die Farben des Displays, bleiben im Display und decken die Akkorde nicht, im Einstellen und im Fokus', async ({ page }) => {
  await twoProgressions(page);
  await moveCursor(page, 7);
  await expect(page.locator('#next-letter')).toHaveText('▸ B');
  for (const mode of ['setup', 'focus']) {
    if (mode === 'focus') await page.locator('#mode-switch').click();
    const s = await letterBox(page);
    expect(s.nowColor).toBe('rgb(185, 242, 107)'); // --lcd-ink
    expect(s.nextColor).toBe('rgb(111, 227, 230)'); // --lcd-ink-2
    for (const key of ['nowBox', 'nextBox']) {
      const b = s[key];
      expect(b.left, `${mode} ${key}`).toBeGreaterThanOrEqual(s.lcd.left);
      expect(b.right, `${mode} ${key}`).toBeLessThanOrEqual(s.lcd.right);
      expect(b.top, `${mode} ${key}`).toBeGreaterThanOrEqual(s.lcd.top);
      for (const chord of ['playNow', 'playNext']) expect(overlap(b, s[chord]), `${mode} ${key} und ${chord}`).toBe(false);
    }
    expect(overlap(s.nowBox, s.nextBox), mode).toBe(false);
    expect(s.nowBox.left, mode).toBeLessThan(s.lcd.left + s.lcd.width / 2); // „A“ oben links, „▸ B“ oben rechts
    expect(s.nextBox.left, mode).toBeGreaterThan(s.lcd.left + s.lcd.width / 2);
  }
});

test('eine Folge: beide Buchstaben sind leer, in jedem Takt der Form, und die Takte sind die der einen Folge', async ({ page }) => {
  await twoProgressions(page);
  await oneProgression(page);
  const cells = page.locator('#now-bars > *');
  for (const bar of [0, 7, 8]) {
    await moveCursor(page, bar);
    await expect(page.locator('#play-now')).toHaveText(['Am', 'E', 'Am'][[0, 7, 8].indexOf(bar)]);
    await expect(page.locator('#now-letter')).toHaveText('');
    await expect(page.locator('#next-letter')).toHaveText('');
    await expect(cells).toHaveCount(4);
  }
  const s = await letterBox(page);
  expect(s.nowBox.width + s.nextBox.width, 'leere Buchstaben nehmen keinen Platz').toBe(0);
});

test('32 Takte: nur die Takte scrollen senkrecht, der spielende Takt ist im Bild, das Panel und die Seite scrollen nicht', async ({ page }) => {
  test.setTimeout(120_000);
  await known(page);
  await sendAll(page, [{ action: 'setFormTarget', bars: 48 }]);
  const { MAX_CHORDS } = await fromSession(page, 'tables');
  for (let i = (await fromSession(page, 'state')).track.bars.length; i < MAX_CHORDS; i++) await send(page, { action: 'addChord', root: 'A', quality: 'min' });
  await answered(page);
  const cells = page.locator('#now-bars > *');
  await expect(cells).toHaveCount(MAX_CHORDS);
  const scrolls = () => page.evaluate(() => {
    const over = (el) => ({ y: el.scrollHeight - el.clientHeight, x: el.scrollWidth - el.clientWidth });
    return { bars: over(document.getElementById('now-bars')), barsOverflow: getComputedStyle(document.getElementById('now-bars')).overflowY, panel: over(document.getElementById('mod-now')),
      page: over(document.documentElement) };
  });
  const before = await scrolls();
  expect(before.bars.y).toBeGreaterThan(0);
  expect(before.barsOverflow).toBe('auto');
  expect(before.bars.x).toBeLessThanOrEqual(0);
  expect(before.panel.y).toBeLessThanOrEqual(0);
  expect(before.page).toEqual({ y: 0, x: 0 });
  await playGo(page).click();
  await expect(page.locator('#now-bars .role-now')).toHaveCount(1, { timeout: BAR_TIMEOUT });
  await moveCursor(page, 20);
  const inView = () => page.locator('#now-bars').evaluate((box) => {
    const now = box.querySelector('.role-now');
    if (!now) return false;
    const [a, b] = [now.getBoundingClientRect(), box.getBoundingClientRect()];
    return a.top >= b.top - 1 && a.bottom <= b.bottom + 1;
  });
  await expect.poll(async () => (await fromSession(page, 'position')).index, { timeout: BAR_TIMEOUT }).toBeGreaterThanOrEqual(16);
  await expect.poll(inView, { timeout: BAR_TIMEOUT }).toBe(true);
  const after = await scrolls();
  expect(after.panel.y).toBeLessThanOrEqual(0);
  expect(after.page).toEqual({ y: 0, x: 0 });
  // im Fokus ebenso: das Panel gibt dem Display, was es braucht, und die Takte scrollen in sich
  await page.locator('#mode-switch').click();
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'focus');
  const focus = await scrolls();
  expect(focus.bars.y).toBeGreaterThan(0);
  expect(focus.panel.y).toBeLessThanOrEqual(0);
  expect(focus.page).toEqual({ y: 0, x: 0 });
  await expect.poll(inView, { timeout: BAR_TIMEOUT }).toBe(true);
  await playGo(page).click();
});

test('links: der Grundton allein, die Skala, Tempo und Stil folgen ihren Wechseln; Zähler und „nächster“ gibt es hier nicht mehr', async ({ page }) => {
  await known(page);
  await expect(page.locator('#play-key')).toHaveText('A');
  await expect(page.locator('#play-scale')).toHaveText('Moll-Pentatonik');
  await expect(page.locator('#play-tempo')).toHaveText('200 bpm');
  await expect(page.locator('#play-style')).toHaveText(de[`style.${(await fromSession(page, 'state')).style}`]);
  for (const id of ['key-next', 'play-countdown', 'wheel', 'wheel-prog', 'mod-wheel']) await expect(page.locator(`#${id}`), id).toHaveCount(0);
  await sendAll(page, [{ action: 'setStyle', style: 'blues', from: 'play' }, { action: 'setRoot', root: 'D', from: 'play' }, { action: 'setScale', scale: 'dorian', from: 'play' }]);
  await page.locator('#tuning-tempo').fill('150'); // ein Stil bringt sein Tempo mit: erst der Stil, dann die Hand
  await answered(page);
  await expect(page.locator('#play-tempo')).toHaveText('150 bpm');
  await expect(page.locator('#play-style')).toHaveText(de['style.blues']);
  await expect(page.locator('#play-key')).toHaveText('D');
  await expect(page.locator('#play-scale')).toHaveText('Dorisch');
  // auch der längste Stilname bleibt im Panel
  await sendAll(page, [{ action: 'setStyle', style: 'psych', from: 'play' }]);
  await expect(page.locator('#play-style')).toHaveText(de['style.psych']);
  const [mod, style] = await Promise.all(['#mod-key', '#play-style'].map((s) => page.locator(s).boundingBox()));
  expect(style.x + style.width).toBeLessThanOrEqual(mod.x + mod.width);
  expect(await page.locator('#mod-key').evaluate((el) => el.scrollWidth - el.clientWidth)).toBeLessThanOrEqual(0);
  await chooseLanguage(page, 'en');
  await expect(page.locator('#mod-key-title')).toHaveText('Key');
  await expect(page.locator('#play-scale')).toHaveText(en['scale.dorian']);
});

test('Kopfleiste: die Zahl der Folge mit dem Wort davor und eigenem Würfel; der klingende Akkord steht dort nicht mehr', async ({ page }) => {
  await known(page, '16');
  const code = (await fromSession(page, 'derived')).code.text;
  await expect(page.locator('#play-code')).toHaveText(code);
  await expect(page.locator('.play-head #play-now')).toHaveCount(0);
  await expect(page.locator('#play-code-label')).toHaveText('Folge');
  await expect(page.locator('#play-code-label')).toHaveAttribute('aria-description', de['hint.codeHead']);
  await expect(page.locator('#play-code')).toHaveAttribute('data-i18n-hint', 'hint.codeHead'); // weicht das Wort, sitzt der Hinweis am Display
  const roll = page.locator('#play-code-roll');
  await expect(roll).toHaveAccessibleName(de['ui.rollAll']); // der Würfel der Kopfleiste würfelt alle Folgen, nicht nur eine
  await expect(roll).toHaveAttribute('aria-description', de['hint.roll']);
  // Reihenfolge: Variante, dann die Folge; bei 1280 px weicht das Wort, bei 1600 steht es vor der Zahl
  const order = (ids) => page.evaluate((list) => list.map((id) => document.getElementById(id).getBoundingClientRect().left), ids);
  const ordered = (xs) => expect(xs).toEqual([...xs].sort((a, b) => a - b));
  ordered(await order(['variant-next', 'play-code', 'play-code-roll']));
  await expect(page.locator('#play-code-label')).toBeHidden();
  await page.setViewportSize({ width: 1600, height: 900 });
  await expect(page.locator('#play-code-label')).toBeVisible();
  ordered(await order(['variant-next', 'play-code-label', 'play-code', 'play-code-roll']));
  await page.setViewportSize({ width: 1280, height: 900 });
  // der Würfel würfelt nur die Folge: Variante und Form bleiben (die eingegebene Zahl hält alle vier Stellen: erst freigeben)
  await sendAll(page, [{ action: 'releaseHolds' }]);
  const variant = await page.locator('#play-variant').textContent();
  const form = (await fromSession(page, 'state')).track.form;
  await roll.click();
  await answered(page);
  const rolled = (await fromSession(page, 'state')).progressions[0];
  expect(rolled.held).toEqual({ pattern: false, layout: false, ending: false, spice: false, chords: false });
  expect(Number.isInteger(rolled.roll) && rolled.roll >= 1 && rolled.roll <= 9999).toBe(true);
  await expect(page.locator('#play-variant')).toHaveText(variant);
  expect((await fromSession(page, 'state')).track.form).toEqual(form);
  await expect(page.locator('#play-code')).toHaveText((await fromSession(page, 'derived')).code.text);
  // ein Akkord von Hand: „bearbeitet“
  await addChordByName(page, 'Am');
  await answered(page);
  await expect(page.locator('#play-code')).toHaveText('bearbeitet');
  // bei 1280 px bleibt die Kopfleiste eine Zeile, auch mit dem längsten Text
  expect((await page.locator('.play-head').boundingBox()).height).toBeLessThan(60);
  await chooseLanguage(page, 'en');
  await expect(page.locator('#play-code')).toHaveText('edited');
  await expect(page.locator('#play-code-label')).toHaveText('Progression');
});

// Beim Start werden „Los“ zu „Stopp“ und die Taktzeile breiter: passt die Leiste nur im Stand in eine Zeile, wächst sie beim Start, die Seite bekommt
// eine Leiste, und das Griffbrett wird neu gebaut (fretboard.spec.js sähe es an den Schreibvorgängen)
for (const lang of ['de', 'en']) {
  test(`Kopfleiste bei 1280 × 720 (${lang}): eine Zeile im Stand und beim Spielen, die Seite wächst nicht`, async ({ page }) => {
    await known(page, '16');
    if (lang === 'en') await chooseLanguage(page, 'en');
    const head = () => page.evaluate(() => ({ height: document.querySelector('.play-head').getBoundingClientRect().height, scroll: document.documentElement.scrollHeight - innerHeight }));
    await page.setViewportSize({ width: 1280, height: 720 });
    const still = await head();
    expect(still.height).toBeLessThan(60);
    await playGo(page).click();
    await expect(page.locator('#play-position')).toHaveText(/\d+ \S+ \d+$/, { timeout: BAR_TIMEOUT });
    expect(await head()).toEqual(still);
    expect(await page.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth)).toBe(true);
    await playGo(page).click();
  });
}

// Von 1280 bis 1600 px bleibt die Kopfleiste eine Zeile, im Stand und beim Spielen, im Einstellen und im Fokus: mit Zahl 16, dem längsten Teil, den die Form
// geben kann (eine Strophe mit zweistelliger Nummer, „Strophe“ ist das längste Wort der Teile), und dreistelligen Takten. Sonst wächst sie beim Start, und das
// Griffbrett wird kleiner (im Fokus rechnet die Reihenhöhe mit einer Zeile)
const HEAD_WIDTHS = [...Array.from({ length: 17 }, (_, i) => 1280 + 20 * i), 1401];
for (const lang of ['de', 'en']) {
  test(`Kopfleiste von 1280 bis 1600 px (${lang}): eine Zeile im Stand und beim Spielen, im Einstellen und im Fokus, mit dem längsten Teil; das Griffbrett bleibt beim Start, wie es ist`, async ({ page }) => {
    test.setTimeout(120_000);
    await page.locator('#tune-btn').click();
    await expect(page.locator('#rack')).toBeVisible();
    // die Zahl mit drei Gruppen: wo die Kopfleiste sie nicht ganz zeigen kann, steht sie mit „…“ gekürzt (progression-list.spec.js prüft den Hinweis mit der ganzen Zahl)
    await sendAll(page, [{ action: 'enterProgressionCode', text: '16-4.0.2.0-5.1.0.0' }, { action: 'setTempo', bpm: 60, from: 'play' }]);
    for (let i = 0; i < 12; i++) await send(page, { action: 'addPart' }); // je eine gesperrte Strophe von acht Takten am Ende
    await answered(page);
    if (lang === 'en') await chooseLanguage(page, 'en');
    await moveCursor(page, (await fromSession(page, 'state')).loopBars - 6); // in der letzten Strophe; bei 60 bpm spielt sie 24 s
    await expect(page.locator('#play-part')).toHaveText(/^\p{L}+ \d\d$/u);
    await expect(page.locator('#play-code')).toHaveText(/^16(\.\d+)*(-[\d.]*)*…?$/);
    const measure = async () => {
      const out = {};
      for (const mode of ['setup', 'focus']) {
        if ((await page.locator('#play').getAttribute('data-mode')) !== mode) await page.locator('#mode-switch').click();
        await expect(page.locator('#play')).toHaveAttribute('data-mode', mode);
        for (const width of HEAD_WIDTHS) {
          await page.setViewportSize({ width, height: 900 });
          // erst nach dem nächsten Bild messen: die Seite kürzt die Zahl in einem ResizeObserver (progression-code.js), also einen Schritt nach der Größenänderung.
          // Gemessen 2026-12-10: gleich nach setViewportSize stand die Kopfleiste in 3 von 14 Größen noch zweizeilig (102 px), 30 ms später in keiner
          await page.evaluate(() => new Promise((done) => requestAnimationFrame(() => requestAnimationFrame(done))));
          out[`${mode} ${width}`] = await page.evaluate(() => ({
            head: document.querySelector('.play-head').getBoundingClientRect().height,
            scroll: [document.documentElement.scrollWidth - document.documentElement.clientWidth, document.documentElement.scrollHeight - innerHeight],
            fretboard: document.getElementById('fretboard').getBoundingClientRect().toJSON(),
          }));
        }
      }
      return out;
    };
    const still = await measure();
    await playGo(page).click();
    await expect(page.locator('#play-position')).toHaveText(/ \d{3} \S+ \d{3}$/, { timeout: BAR_TIMEOUT });
    const playing = await measure();
    await expect(page.locator('#play-part')).toHaveText(/^\p{L}+ \d\d$/u); // noch in der letzten Strophe
    await playGo(page).click();
    const wrong = [];
    for (const [where, s] of Object.entries(still)) {
      const p = playing[where];
      if (s.head >= 60) wrong.push(`${where} im Stand: Kopfleiste ${s.head} px`);
      if (p.head >= 60) wrong.push(`${where} beim Spielen: Kopfleiste ${p.head} px`);
      for (const [state, x] of [['im Stand', s], ['beim Spielen', p]]) if (x.scroll.some((n) => n > 0)) wrong.push(`${where} ${state}: die Seite scrollt ${x.scroll}`);
      if (JSON.stringify(p.fretboard) !== JSON.stringify(s.fretboard)) wrong.push(`${where}: das Griffbrett ${JSON.stringify(s.fretboard)} -> ${JSON.stringify(p.fretboard)}`);
    }
    expect(wrong).toEqual([]);
  });
}

test('das Rad gibt es auf der Spielseite nicht mehr; das Panel hat eigene Kennungen', async ({ page }) => {
  await known(page);
  await expect(page.locator('#play #wheel, #play .wheel, #mod-wheel')).toHaveCount(0);
  expect(await page.locator('#viz .module').evaluateAll((els) => els.map((el) => el.id))).toEqual(['mod-key', 'mod-fretboard', 'mod-now', 'mod-song']);
  await expect(page.locator('#mod-now')).toHaveJSProperty('tagName', 'SECTION');
  await expect(page.locator('#mod-now #now-lcd #play-now')).toHaveCount(1);
  await expect(page.locator('#mod-now #now-lcd #play-next')).toHaveCount(1);
  await expect(page.locator('#mod-now #now-bars')).toHaveCount(1);
});
