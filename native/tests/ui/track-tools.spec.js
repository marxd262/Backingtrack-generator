// The head and the lane's tools of the own songs' page (design docs/superpowers/specs/2026-12-30-eigene-songs-design.md): the tuning, the song's own
// volume, a round or a part repeated, the lane that shows every jump, and that all of it finds its place.
import { test, expect, chooseLanguage } from './fixture.js';
import { song, trackPage, load, seek, view, answered, enterChord } from './track-helpers.js';
import TEXT from '../../app/ui/track-text.js';

test.use({ locale: 'de-DE', viewport: { width: 1536, height: 800 } });
test.describe.configure({ timeout: 120_000 });

const de = TEXT.de, en = TEXT.en;
const playing = (page, is = true) => page.waitForFunction((on) => window.engine?.playing === on, is, { polling: 30, timeout: 20_000 });
// the loaded song once more, with fields of its analysis changed, and its view
const again = (page, change) => page.evaluate((fields) => {
  const m = window.got.analysis.at(-1), c = window.got.corrections.findLast((x) => x.json);
  window.__JUCE__.backend.emitByBackend('analysis', JSON.stringify({ ...m, json: JSON.stringify({ ...JSON.parse(m.json), ...fields }) }));
  window.__JUCE__.backend.emitByBackend('corrections', JSON.stringify(c));
}, change);

test('Stimmung: der Wert für das Stimmgerät, gerundet, mit einem Hinweis; unter 10 Cent 440 Hz', async ({ app, page }) => {
  const tuning = page.locator('#tuning'), tip = page.locator('#hint-tip');
  await trackPage(page);
  await expect(tuning).toHaveText('–');
  await load(page, song(app, 'a', 8));
  for (const [cents, text] of [[0, '440 Hz'], [9, '440 Hz'], [-9, '440 Hz'], [-27, '433 Hz (−27 Cent)'], [10, '443 Hz (+10 Cent)'], [50, '453 Hz (+50 Cent)']]) {
    await again(page, { tuningCents: cents });
    await expect(tuning).toHaveText(text);
  }
  await tuning.hover();
  await expect(tip).toHaveText(de['track.tuningHint']);
  await page.mouse.move(700, 700);
  await expect(tip).toBeHidden();
  await page.locator('#play').focus();
  await page.keyboard.press('Tab');
  await expect(tuning).toBeFocused();
  await expect(tip).toHaveText(de['track.tuningHint']);
  await expect(tuning).toHaveAttribute('aria-description', de['track.tuningHint']);
  await chooseLanguage(page, 'en');
  await again(page, { tuningCents: -27 });
  await expect(tuning).toHaveText('433 Hz (−27 cents)');
  await expect(tuning).toHaveAttribute('data-hint-text', en['track.tuningHint']);
});

test('Zum Generator führt die Taste der Leiste, nicht die Seite, und der Song hält dort an', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 12));
  await expect(page.locator('#generator')).toHaveCount(0);
  await page.locator('#play').click();
  await playing(page);
  app.strip('Generator');
  await page.waitForURL(/\/app\/index\.html$/);
  await playing(page, false);
});

test('Lautstärke: der eigene Regler steht beim ersten Mal wie „Gesamt“, bleibt danach für sich, gilt für alle eigenen Songs und nach einem Neustart', async ({ app, page }) => {
  const a = song(app, 'a', 12), b = song(app, 'b', 8, 'other.wav');
  const master = (on, value) => on.evaluate((v) => window.__JUCE__.backend.emitEvent('btg', { type: 'action', json: JSON.stringify({ action: 'setLevel', channel: 'master', value: v }), seq: 5 }), value);
  const slider = (on) => on.locator('#volume');
  await master(page, 60);
  await trackPage(page);
  await expect(slider(page)).toHaveValue('60'); // also without a song
  await expect(page.locator('#volume-out')).toHaveText('60 %');
  await master(page, 100);
  await load(page, a);
  await expect(slider(page)).toHaveValue('60');

  // the loudest of the same two seconds, as the player gives them out
  const loudest = async (from = 4) => {
    await seek(page, from);
    await page.locator('#play').click();
    await playing(page);
    const most = await page.evaluate((start) => new Promise((done) => {
      let top = 0;
      window.__JUCE__.backend.addEventListener('engine', function heard(m) {
        if (m.beats > start + 0.2 && m.beats < start + 2.2) top = Math.max(top, m.peaks.file);
        if (m.beats >= start + 2.2) { done(top); top = NaN; }
      });
    }), from);
    await page.locator('#play').click();
    await playing(page, false);
    return most;
  };
  await slider(page).fill('100');
  const full = await loudest();
  expect(full).toBeGreaterThan(0.05);
  await master(page, 20); // the mixer is the generator's
  expect((await loudest()) / full).toBeCloseTo(1, 1);
  await slider(page).fill('50'); // the curve of "Gesamt": half the way is a quarter
  expect(Math.abs((await loudest()) / full - 0.25)).toBeLessThan(0.03);
  await slider(page).fill('0');
  expect(await loudest()).toBe(0); // and it played on: the time ran

  // what is no volume changes nothing, and nothing is louder than 100 %
  const sent = (volume) => page.evaluate((v) => window.__JUCE__.backend.emitEvent('btg', { type: 'fileVolume', volume: v }), volume);
  await slider(page).fill('50');
  await sent('laut');
  await sent(null);
  expect(Math.abs((await loudest()) / full - 0.25)).toBeLessThan(0.03);
  await sent(7);
  expect((await loudest()) / full).toBeCloseTo(1, 1);
  await sent(-1);
  expect(await loudest()).toBe(0);

  await slider(page).fill('35');
  await app.close(); // as the user does: the browser writes its storage
  const next = await app.restart();
  await trackPage(next);
  await load(next, b);
  await expect(slider(next)).toHaveValue('35');
  await expect(next.locator('#volume-out')).toHaveText('35 %');
});

test('Platz: der Kopf bleibt in einer Zeile bei 1920 und 1536, in zwei darunter, auch mit langem Namen, und nichts scrollt waagerecht', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 8, 'Eine Band mit langem Namen - Ein Song mit langem Titel (Live).wav'));
  await again(page, { tuningCents: -27, meter: '12/8' }); // the longest texts of both displays
  await expect(page.locator('#title')).toHaveAttribute('data-hint-text', /^Eine Band .*\(Live\)\.wav$/); // cut after two lines, whole in the hint
  for (const lang of ['de', 'en']) {
    await chooseLanguage(page, lang);
    for (const [width, most] of [[1920, 90], [1536, 90], [1280, 160], [1100, 160]]) {
      await page.setViewportSize({ width, height: 800 });
      const { head, across } = await page.evaluate(() => ({ head: document.querySelector('.track-head').offsetHeight, across: document.documentElement.scrollWidth - document.documentElement.clientWidth }));
      expect(head, `${lang} ${width}: the head's height`).toBeLessThanOrEqual(most);
      expect(across, `${lang} ${width}: sideways`).toBe(0);
    }
  }
});

const round = (page) => page.locator('#loop-round'), part = (page) => page.locator('#loop-part'), off = (page) => page.locator('#loop-off');
const sent = (page, type) => page.evaluate((t) => window.sent.filter((m) => m.type === t), type);
const lit = (page) => page.evaluate(() => ['loop-round', 'loop-part'].filter((id) => document.getElementById(id).getAttribute('aria-pressed') === 'true'));
const beats = (page) => page.evaluate(() => window.engine.beats);
// the view the page has, changed by `change(view)` (runs here), sent to it once more
async function seen(page, change) {
  const all = await view(page), seconds = await page.evaluate(() => window.got.analysis.at(-1).seconds);
  await page.evaluate((json) => {
    const c = window.got.corrections.findLast((m) => m.json);
    window.__JUCE__.backend.emitByBackend('corrections', JSON.stringify({ ...c, json, chords: JSON.parse(json).view ? c.chords : '[]' }));
  }, JSON.stringify({ ...all, view: change(structuredClone(all.view), seconds) }));
}
// the first `n` bars as a part of their own without a pattern (`free` 0) or the ones from the n-th on (`free` 1), up to the song's end
const split = (n, free) => (v, seconds) => {
  const at = v.bars[n].start, [a] = v.sections;
  v.sections = [{ ...a, end: at }, { ...a, start: at, end: seconds }];
  Object.assign(v.sections[free], { name: '–', pattern: null, repeats: 1, used: [] });
  v.bars.forEach((b, i) => { b.part = i < n ? 0 : 1; if (b.part === free) Object.assign(b, { turn: 1, place: 0 }); });
  return v;
};

test('Durchgang und Teil: ein Klick wiederholt sie ab der laufenden Stelle, ohne Sprung; „Aus“, Ziehen und ein Sprung dahinter lösen es', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  await page.locator('#zoom-all').click();
  const { bars, sections } = (await view(page)).view, turn = bars.filter((b) => b.part === 0 && b.turn === 2);
  const second = { start: turn[0].start, end: turn.at(-1).end };
  expect(await lit(page)).toEqual([]);
  await expect(off(page)).toBeDisabled();

  // in the second round, while it plays, 1.5 s before its end
  await seek(page, second.end - 1.5);
  await page.locator('#play').click();
  await playing(page);
  const seeks = (await sent(page, 'seek')).length;
  await page.evaluate(() => { window.ran = []; window.__JUCE__.backend.addEventListener('engine', (m) => window.ran.push(m.beats)); });
  await round(page).click();
  expect((await sent(page, 'loop')).at(-1)).toMatchObject(second);
  expect(await lit(page)).toEqual(['loop-round']);
  await expect(off(page)).toBeEnabled();
  await page.waitForFunction((start) => window.ran.at(-1) < start + 1, second.start, { polling: 30, timeout: 10_000 });
  const ran = await page.evaluate(() => window.ran), jumps = ran.flatMap((b, i) => (i && Math.abs(b - ran[i - 1]) > 0.3 ? [[ran[i - 1], b]] : []));
  expect(jumps).toHaveLength(1); // the wrap alone
  expect(second.end - jumps[0][0]).toBeLessThan(0.3);
  expect(jumps[0][1] - second.start).toBeLessThan(0.3);
  expect((await sent(page, 'seek')).length).toBe(seeks);

  // the part in its place, then none
  await part(page).click();
  expect((await sent(page, 'loop')).at(-1)).toMatchObject({ start: sections[0].start, end: sections[0].end });
  expect(await lit(page)).toEqual(['loop-part']);
  await off(page).click();
  expect((await sent(page, 'loop')).at(-1)).toMatchObject({ start: 0, end: 0 });
  expect(await lit(page)).toEqual([]);
  await expect(off(page)).toBeDisabled();
  await page.locator('#play').click();
  await playing(page, false);

  // a loop drawn by hand is none of the two; a click behind the end lets go
  const box = await page.locator('#lane').boundingBox(), x = (t) => box.x + (t / sections.at(-1).end) * box.width, y = box.y + 90;
  await page.mouse.click(x(5), y);
  await round(page).click();
  expect(await lit(page)).toEqual(['loop-round']);
  await page.mouse.move(x(4), y);
  await page.mouse.down();
  await page.mouse.move(x(9), y, { steps: 4 });
  await page.mouse.up();
  expect(await lit(page)).toEqual([]);
  expect((await sent(page, 'loop')).at(-1).end).toBeLessThan(10);
  await page.mouse.click(x(5), y);
  await round(page).click();
  await page.mouse.click(x(30), y);
  expect(await lit(page)).toEqual([]);
  await expect(off(page)).toBeDisabled();
});

test('Verschieben sich die Takte, wiederholt die leuchtende Taste, was dort jetzt steht; ohne Muster bleibt die Schleife, wie sie ist, und die Taste geht aus', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  const turn = async (n) => { const list = (await view(page)).view.bars.filter((b) => b.part === 0 && b.turn === n); return { start: list[0].start, end: list.at(-1).end }; };
  const first = await turn(1), loops = async () => (await sent(page, 'loop')).length;
  await seek(page, 5);
  await round(page).click();
  expect((await sent(page, 'loop')).at(-1)).toMatchObject(first);

  // a chord that moves no bar sends nothing: the loop is the same
  const before = await loops();
  await enterChord(page, 'E7', { others: false });
  expect(await turn(1)).toEqual(first);
  expect(await loops()).toBe(before);

  await page.locator('#one-on').click();
  await answered(page);
  const now = await turn(1);
  expect(now).not.toEqual(first);
  expect((await sent(page, 'loop')).at(-1)).toMatchObject(now);
  expect(await lit(page)).toEqual(['loop-round']);

  // the pattern is gone: the same stretch goes on, as if drawn by hand
  await seen(page, (v) => { for (const s of v.sections) Object.assign(s, { pattern: null }); return v; });
  expect((await sent(page, 'loop')).at(-1)).toMatchObject(now);
  expect(await lit(page)).toEqual([]);
  await expect(off(page)).toBeEnabled();
});

test('Der letzte Teil des Songs beginnt am Ende neu, statt anzuhalten; am Ende gestartet beginnt er vorn, und der abgeschnittene letzte Takt ist kein eigener Teil', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  const { bars, sections } = (await view(page)).view, seconds = await page.evaluate(() => window.got.analysis.at(-1).seconds);
  // the song's last beat stands in a part of its own; from there the part before is meant
  expect(sections.at(-1).end - sections.at(-1).start).toBeLessThan(1);
  await seek(page, seconds);
  await expect(round(page)).toBeEnabled();
  await part(page).click();
  expect((await sent(page, 'loop')).at(-1)).toMatchObject({ start: sections[0].start, end: sections[0].end });
  await off(page).click();

  await seen(page, split(12, 1));
  await seek(page, seconds - 3);
  await page.locator('#play').click();
  await playing(page);
  await part(page).click();
  expect((await sent(page, 'loop')).at(-1)).toMatchObject({ start: bars[12].start, end: seconds });
  await expect.poll(() => beats(page), { timeout: 10_000, intervals: [50] }).toBeLessThan(bars[12].start + 1);
  expect(await page.evaluate(() => window.engine.playing)).toBe(true);
  await page.locator('#play').click();
  await playing(page, false);
  await seek(page, seconds - 0.2);
  await page.locator('#play').click();
  await playing(page);
  expect((await sent(page, 'playFile')).at(-1).from).toBe(bars[12].start);
});

test('Ohne Muster gibt es keinen Durchgang, ohne Lied und ohne Takte keines von beiden; vor dem ersten Schlag gilt der erste', async ({ app, page }) => {
  await trackPage(page);
  for (const key of [round(page), part(page), off(page)]) await expect(key).toBeDisabled();
  await load(page, song(app, 'a', 16));
  const { bars } = (await view(page)).view;
  await seek(page, 0);
  await round(page).click();
  expect((await sent(page, 'loop')).at(-1)).toMatchObject({ start: bars[0].start, end: bars[7].end });
  await off(page).click();
  await seen(page, split(4, 0));
  await expect(round(page)).toBeDisabled();
  await part(page).click();
  expect((await sent(page, 'loop')).at(-1)).toMatchObject({ start: bars[0].start, end: bars[4].start });
  await seek(page, bars[5].start + 0.2);
  await expect(round(page)).toBeEnabled();
  await seen(page, () => null);
  await expect(round(page)).toBeDisabled();
  await expect(part(page)).toBeDisabled();
});

test('Der Sprung im Stand: die Spur zeigt die neue Stelle, wenn sie außerhalb lag, auch gleich nach dem Mausrad; sonst rührt sie sich nicht', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  for (let i = 0; i < 6; i++) await page.locator('#zoom-in').click();
  await page.locator('#lane').press('Home');
  const lane = () => page.evaluate(() => { const el = document.getElementById('lane'); return { left: el.scrollLeft, width: el.clientWidth, at: window.engine.beats * (document.getElementById('lane-spacer').offsetWidth / window.got.analysis.at(-1).seconds) - el.scrollLeft }; });
  await expect.poll(async () => (await lane()).left).toBeLessThan(5);
  const { start } = (await view(page)).view.bars[12];
  await seen(page, (v) => { v.legend[0].places.push(start); return v; });
  await page.locator('#sections button').first().click(); // its next place lies far behind
  await expect.poll(() => beats(page)).toBeCloseTo(start, 1);
  let now = await lane();
  expect(now.at / now.width).toBeCloseTo(0.15, 1);

  // the wheel moved the view away: the next jump brings it back at once
  const box = await page.locator('#lane').boundingBox();
  await page.mouse.move(box.x + 300, box.y + 90);
  await page.mouse.wheel(0, 3000);
  await expect.poll(async () => (await lane()).at).toBeLessThan(0);
  await page.locator('#lane').press('ArrowRight');
  await expect.poll(async () => { now = await lane(); return now.at >= 0 && now.at <= now.width; }).toBe(true);

  // a click into the lane as it shows: nothing moves
  const { left } = await lane();
  await page.mouse.click(box.x + box.width * 0.9, box.y + 90);
  await expect.poll(async () => { now = await lane(); return now.at / now.width; }).toBeCloseTo(0.9, 1);
  expect(now.left).toBe(left);
});

test('Platz: die Werkzeuge der Spur stehen bei 1920, 1536 und 1280 in einer Zeile, auch mit einem langen Akkord auf der Taste', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 8));
  await seen(page, (v) => { for (const b of v.bars) b.label = 'Bbmaj7 Ebm7b5'; return v; });
  for (const lang of ['de', 'en']) {
    await chooseLanguage(page, lang);
    await expect(page.locator('#bar-chord')).toHaveText(/Bbmaj7 Ebm7b5$/);
    for (const [width, most] of [[1920, 64], [1536, 64], [1280, 64], [1100, 130]]) {
      await page.setViewportSize({ width, height: 800 });
      const { tools, across } = await page.evaluate(() => ({ tools: document.querySelector('.lane-tools').offsetHeight, across: document.documentElement.scrollWidth - document.documentElement.clientWidth }));
      expect(tools, `${lang} ${width}: the tools' height`).toBeLessThanOrEqual(most);
      expect(across, `${lang} ${width}: sideways`).toBe(0);
    }
  }
});
