// The own songs' page beside the corrections (those: corrections.spec.js): the chord of a bar chosen while the song plays, where a song starts, stops
// and is found again, the space key, the loop, the wheel, and what the page says while a file loads and when that fails.
import { mkdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { test, expect } from './fixture.js';
import { song, trackPage, answered, view, load, seek, record } from './track-helpers.js';
import TEXT from '../../app/ui/track-text.js';

test.use({ locale: 'de-DE' });
test.describe.configure({ timeout: 120_000 });

const de = TEXT.de;
const loadFile = (page, path) => page.evaluate((p) => window.__JUCE__.backend.emitEvent('btg', { type: 'loadFile', path: p }), path);
const loaded = (page) => page.waitForFunction(() => window.engine && !window.engine.file.loading, null, { polling: 50, timeout: 60_000 });
const playing = (page, is = true) => page.waitForFunction((on) => window.engine?.playing === on, is, { polling: 30, timeout: 20_000 });
const options = (page) => page.locator('#edit option').evaluateAll((all) => all.map((o) => o.value));
const time = (page) => page.locator('#time').textContent();
// while the file loads, the page names it in the line with the progress and in the head
const namedWhileLoading = (page, name) => page.waitForFunction((n) => window.engine?.file.loading && document.getElementById('loading-text').textContent.startsWith(`${n}: `) && document.getElementById('title').textContent === n, name, { polling: 20, timeout: 20_000 });
const goTo = (page, file) => page.goto(new URL(`/app/${file}`, page.url()).href);

test('Der Akkord im Takt: die Namen folgen der Tonart, ein anderer Akkord des Takts steht als eigener Eintrag da, und der Takt bleibt der, bei dem man die Auswahl öffnet', async ({ app, page }) => {
  const a = song(app, 'a', 16);
  await trackPage(page);
  await load(page, a);
  const edit = page.locator('#edit'), label = page.locator('label[for="edit"]');

  // the 24 names in the key's spelling
  await page.locator('#key-root').selectOption('Eb');
  await answered(page);
  await page.locator('#key-mode').selectOption('major');
  await answered(page);
  await expect.poll(async () => (await options(page)).filter((name) => name.length === 2 && /[#b]$/.test(name)).sort()).toEqual(['Ab', 'Bb', 'Db', 'Eb', 'Gb']);
  await page.locator('#key-root').selectOption('E');
  await answered(page);
  await expect.poll(async () => (await options(page)).filter((name) => name.length === 2 && /[#b]$/.test(name)).sort()).toEqual(['A#', 'C#', 'D#', 'F#', 'G#']);

  // a bar whose chord is none of the list (a seventh, two chords): the select shows it, as its first entry, and every name of the list is a choice
  const third = (await view(page)).view.bars[2];
  await seek(page, third.start + 0.2);
  await page.evaluate(() => {
    const c = window.got.corrections.findLast((m) => m.json), seen = JSON.parse(c.json);
    seen.view.bars[2].label = 'Gm7 C';
    window.__JUCE__.backend.emitByBackend('corrections', JSON.stringify({ json: JSON.stringify(seen), version: c.version }));
  });
  await expect(edit).toHaveValue('Gm7 C');
  expect((await options(page))[0]).toBe('Gm7 C');
  expect(await options(page)).toHaveLength(25);
  await edit.selectOption('G');
  await answered(page);
  expect((await view(page)).view.bars[2].label).toBe('G');
  await expect(edit).toHaveValue('G');
  await expect.poll(() => options(page)).toHaveLength(24);

  // opened while the song plays: the bar of that moment is meant, named in the label, until the choice
  const bars = (await view(page)).view.bars;
  await expect(label).toHaveText(de['track.edit']);
  await seek(page, bars[4].start + 0.1);
  await page.locator('#play').click();
  await playing(page);
  await edit.dispatchEvent('pointerdown');
  await expect(label).toHaveText('Akkord in Takt 5');
  await expect(page.locator('#position')).toHaveText(/^Takt 6/, { timeout: 10_000 });
  await expect(edit).toHaveValue(bars[4].label);
  const other = bars[4].label === 'D#m' ? 'A#m' : 'D#m';
  await edit.selectOption(other);
  await answered(page);
  let now = (await view(page)).view.bars.map((b) => b.label);
  expect(now).toEqual(bars.map((b, i) => (i === 4 ? other : b.label)));
  await expect(label).toHaveText(de['track.edit']);
  await expect.poll(async () => (await edit.inputValue()) === now[Number((await page.locator('#position').textContent()).match(/\d+/)[0]) - 1]).toBe(true);

  // by the keyboard: two steps through the list are one bar's, until the select is left
  await seek(page, bars[8].start + 0.1);
  await playing(page);
  await edit.focus();
  await page.keyboard.press('ArrowDown');
  await expect(label).toHaveText('Akkord in Takt 9');
  await expect(page.locator('#position')).toHaveText(/^Takt 10/, { timeout: 10_000 });
  await page.keyboard.press('ArrowDown');
  await answered(page);
  const names = (await view(page)).barChords, after = (await view(page)).view.bars.map((b) => b.label);
  expect(names.includes(after[8])).toBe(true);
  expect(after[8]).not.toBe(now[8]);
  expect(after.filter((_, i) => i !== 8)).toEqual(now.filter((_, i) => i !== 8));
  await page.keyboard.press('Tab');
  await expect(label).toHaveText(de['track.edit']);
});

test('Wo ein Song beginnt und endet: am Ende stoppt er, ein neuer beginnt bei 0:00 und steht, und nach dem Generator ist die Stelle wieder da', async ({ app, page }) => {
  const a = song(app, 'a', 24), b = song(app, 'b', 12, 'other.wav');
  await trackPage(page);
  await load(page, a);
  const play = page.locator('#play');

  // the end: it stops by itself, and one press starts it again from the beginning
  await seek(page, a.seconds - 1.5);
  await play.click();
  await playing(page);
  await playing(page, false);
  await expect(play).toHaveText(de['track.start']);
  await play.click();
  await playing(page);
  await expect.poll(() => time(page), { intervals: [30] }).toMatch(/^0:0[01] /);

  // away to the generator and back: at the place where it was left, and the lane shows that place
  await seek(page, 50);
  await goTo(page, 'index.html');
  await page.waitForFunction(() => /\S/.test(document.getElementById('go')?.textContent ?? ''), null, { polling: 50 });
  await page.evaluate(() => window.__JUCE__.backend.emitEvent('btg', { type: 'playSession' }));
  await playing(page);
  await goTo(page, 'track.html');
  await expect.poll(() => time(page)).toMatch(/^0:5[0-2] /);
  await playing(page, false);
  const inView = () => page.evaluate(() => {
    const lane = document.getElementById('lane'), x = (window.engine.beats / window.got.analysis.at(-1).seconds) * document.getElementById('lane-spacer').offsetWidth - lane.scrollLeft;
    return x >= 0 && x <= lane.clientWidth;
  });
  await expect.poll(inView).toBe(true);

  // another song: the old one, started again while it loads, does not turn into it
  await loadFile(page, b.path);
  await page.waitForFunction(() => window.engine.file.loading, null, { polling: 20 });
  await play.click();
  await playing(page);
  await page.waitForFunction(() => window.got.analysis.at(-1)?.name === 'other.wav', null, { polling: 50, timeout: 60_000 });
  await playing(page, false);
  await expect.poll(() => time(page)).toMatch(/^0:00 \/ 0:2/);

  // loaded while the generator plays: its song plays on, and the new one waits at its beginning
  await seek(page, 10);
  await loadFile(page, a.path);
  await goTo(page, 'index.html');
  await page.waitForFunction(() => /\S/.test(document.getElementById('go')?.textContent ?? ''), null, { polling: 50 });
  await page.evaluate(() => window.__JUCE__.backend.emitEvent('btg', { type: 'playSession' }));
  await playing(page);
  await page.waitForFunction(() => window.engine.file.loading, null, { polling: 20 });
  await loaded(page);
  await page.waitForTimeout(300);
  expect(await page.evaluate(() => window.engine.playing)).toBe(true);
  await goTo(page, 'track.html');
  await expect.poll(() => time(page)).toMatch(/^0:00 \/ 0:5/);
});

test('Die Leertaste startet und stoppt auch nach einem Mausklick auf eine Taste oder den Regler; mit Tab gewählt löst sie die Taste aus', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 12));
  const width = () => page.evaluate(() => document.getElementById('lane-spacer').offsetWidth);
  await page.locator('#zoom-in').click();
  const zoomed = await width();
  await page.keyboard.press('Space');
  await playing(page);
  expect(await width()).toBe(zoomed);
  await page.locator('#rate').click();
  await page.keyboard.press('Space');
  await playing(page, false);
  await page.locator('#zoom-out').focus(); // from the keyboard: the last input was a key
  await page.keyboard.press('Tab');
  await expect(page.locator('#zoom-in')).toBeFocused();
  await page.keyboard.press('Space');
  await expect.poll(width).toBeGreaterThan(zoomed);
  expect(await page.evaluate(() => window.engine.playing)).toBe(false);
});

test('Nach einem Akkord mit der Maus startet die Leertaste, und die Auswahl geht wieder mit der Abspielstelle mit', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 12));
  const edit = page.locator('#edit');
  await edit.focus(); // it keeps the focus after a choice
  await edit.dispatchEvent('pointerdown');
  await edit.selectOption((await edit.inputValue()) === 'Dm' ? 'Em' : 'Dm');
  await answered(page);
  await page.keyboard.press('Space');
  await playing(page);
  await expect(page.locator('#edit-label')).toHaveText(de['track.edit']);
});

test('Die Schleife: ein verwackelter Klick springt und behält sie, ein Sprung hinter ihr Ende löst sie sichtbar', async ({ app, page }) => {
  const a = song(app, 'a', 16);
  await trackPage(page);
  await load(page, a);
  await page.locator('#zoom-all').click();
  await page.locator('#lane').scrollIntoViewIfNeeded();
  const box = await page.locator('#lane').boundingBox();
  const seconds = await page.evaluate(() => window.got.analysis.at(-1).seconds);
  const x = (t) => box.x + (t / seconds) * box.width, y = box.y + box.height / 2;
  const drag = async (from, to) => { await page.mouse.move(from, y); await page.mouse.down(); await page.mouse.move(to, y, { steps: 4 }); await page.mouse.up(); };
  const sent = (type) => page.evaluate((t) => window.sent.filter((m) => m.type === t), type);
  const off = page.locator('#loop-off');

  await drag(x(5), x(12));
  const loops = await sent('loop'), loop = loops.at(-1);
  expect(Math.abs(loop.start - 5)).toBeLessThan(0.7);
  expect(Math.abs(loop.end - 12)).toBeLessThan(0.7);
  await expect(off).toBeEnabled();

  // a click that shook: a jump, the loop stays
  await drag(x(8), x(8) + 7);
  await expect(off).toBeEnabled();
  expect(await sent('loop')).toEqual(loops);
  expect(Math.abs((await sent('seek')).at(-1).beats - 8)).toBeLessThan(0.5);

  // behind its end: the loop would pull the place back, so it goes, and the page shows it
  await page.mouse.click(x(20), y);
  await expect(off).toBeDisabled();
  expect((await sent('loop')).at(-1)).toMatchObject({ start: 0, end: 0 });
  await expect.poll(() => time(page)).toMatch(/^0:(19|20) /);
  await page.locator('#play').click();
  await playing(page);
  await expect.poll(() => time(page)).toMatch(/^0:2[12] /);
});

test('Das Akkordrad ist rund und bleibt es, wenn sich die Fenstergröße ändert', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 12));
  const shape = () => page.locator('#wheel').evaluate((c) => ({ round: Math.abs(c.clientWidth - c.clientHeight) <= 1, sharp: c.width === Math.round(c.clientWidth * devicePixelRatio) && c.height === Math.round(c.clientHeight * devicePixelRatio),
    centred: Math.abs((c.getBoundingClientRect().left + c.getBoundingClientRect().right) - (c.parentElement.getBoundingClientRect().left + c.parentElement.getBoundingClientRect().right)) <= 2, big: c.clientWidth > 180 }));
  for (const [width, height] of [[1440, 880], [1180, 800], [1000, 750], [760, 800]]) {
    await page.setViewportSize({ width, height });
    await expect.poll(shape, `${width} x ${height}`).toEqual({ round: true, sharp: true, centred: true, big: true });
  }
});

test('Beim Laden steht der Name der neuen Datei da; ein Laden, das scheitert, lässt den Song davor stehen, auch nach einem Seitenwechsel, und die Meldung lässt sich schließen', async ({ app, page }) => {
  const a = song(app, 'a', 12), b = song(app, 'b', 12, 'other.wav');
  const title = page.locator('#title'), box = page.locator('#loading'), said = page.locator('#loading-text');
  await trackPage(page);
  await loadFile(page, a.path);
  await namedWhileLoading(page, 'song.wav');
  await loaded(page);
  await expect(box).toBeHidden();
  await loadFile(page, b.path);
  await namedWhileLoading(page, 'other.wav');
  await loaded(page);
  await expect(page.locator('#play')).toBeEnabled();

  mkdirSync(join(app.folder, 'c'));
  const broken = join(app.folder, 'c', 'broken.wav');
  writeFileSync(broken, 'no sound');
  await loadFile(page, broken);
  await expect(said).toHaveText(/kann nicht gelesen werden/);
  await expect(title).toHaveText('other.wav'); // the song that still plays
  await goTo(page, 'index.html');
  await goTo(page, 'track.html');
  await expect(title).toHaveText('other.wav');
  await expect(page.locator('#play')).toBeEnabled();
  await expect(page.locator('#position')).toHaveText(/^Takt 1/);
  await page.locator('#loading-close').click();
  await expect(box).toBeHidden();
  await goTo(page, 'index.html');
  await goTo(page, 'track.html');
  await expect(title).toHaveText('other.wav');
  await expect(box).toBeHidden();
});

test('Zuletzt geöffnet: der neueste Song oben, auch nach einem Neustart, ein Klick lädt; fehlende und gescheiterte Dateien stehen nicht darin', async ({ app, page }) => {
  await trackPage(page);
  await expect(page.locator('#recent-btn')).toBeHidden();
  const first = song(app, 'Übung #1 50%', 4, 'Mein Söng.wav'), second = song(app, 'b', 5), gone = song(app, 'c', 4, 'weg.wav');
  for (const s of [first, gone, second, first, second]) await load(page, s);
  const broken = join(app.folder, 'kaputt.wav');
  writeFileSync(broken, 'kein Ton');
  await loadFile(page, broken);
  await expect(page.locator('#loading-text')).toContainText('kann nicht gelesen werden');
  rmSync(gone.path);
  page = await app.restart();
  await trackPage(page);
  await page.locator('#recent-btn').click();
  const rows = page.locator('#recent-pop button');
  await expect(rows).toHaveCount(2);
  await expect(rows.nth(0)).toContainText('song.wav');
  await expect(rows.nth(1)).toContainText('Mein Söng.wav');
  await expect(rows.nth(1)).toContainText('Übung #1 50%');
  await expect(rows.nth(0)).toBeFocused();
  await rows.nth(1).click();
  await expect(page.locator('#recent-pop')).toBeHidden();
  await page.waitForFunction(() => window.got.analysis.at(-1)?.name === 'Mein Söng.wav', null, { polling: 100, timeout: 60_000 });
  await page.locator('#recent-btn').click();
  await expect(rows.nth(0)).toContainText('Mein Söng.wav');
  page = await app.restart({ 'recent.json': '{kaputt' });
  await trackPage(page);
  await expect(page.locator('#recent-btn')).toBeHidden();
});

test('Eine Datei ins Fenster gezogen lädt als eigener Track, auch von der Seite des Generators aus; eine andere Datei ändert nichts', async ({ app, page }) => {
  const dropped = song(app, 'Übung #1 50%', 4, 'Mein Söng.wav'), note = join(app.folder, 'notiz.txt');
  writeFileSync(note, 'nichts zu hören');
  const drop = async (path) => {
    const cdp = await page.context().newCDPSession(page);
    for (const type of ['dragEnter', 'dragOver', 'drop']) await cdp.send('Input.dispatchDragEvent', { type, x: 400, y: 300, data: { items: [], files: [path], dragOperationsMask: 1 } });
    await cdp.detach().catch(() => {});
  };
  await page.addInitScript(record);
  await expect(page.locator('#go')).toHaveText(/\S/);
  await drop(note);
  await page.waitForTimeout(500);
  expect(new URL(page.url()).pathname).toMatch(/index\.html$/);
  await drop(dropped.path);
  await page.waitForURL(/track\.html$/);
  await expect(page.locator('#title')).toHaveText('Mein Söng.wav');
  await expect(page.locator('#play')).toBeEnabled({ timeout: 60_000 });
  const other = song(app, 'b', 5);
  await drop(other.path); // und auf der eigenen Seite
  await page.waitForFunction(() => window.got.analysis.at(-1)?.name === 'song.wav', null, { polling: 100, timeout: 60_000 });
  expect(app.strip()).toEqual(['Generator', 'Hörprobe']);
});

test('Ein zweiter Song, während der erste noch lädt: es kommt nur der zweite, und die Anzeige läuft dabei weiter', async ({ app, page }) => {
  await trackPage(page);
  const first = song(app, 'a', 80, 'erster.wav'), second = song(app, 'b', 4, 'zweiter.wav');
  await page.evaluate(() => {
    window.gap = 0;
    let last = performance.now();
    window.__JUCE__.backend.addEventListener('engine', () => { const now = performance.now(); window.gap = Math.max(window.gap, now - last); last = now; });
  });
  for (let i = 0; i < 3; i++) { await loadFile(page, first.path); await page.waitForTimeout(150); }
  await loadFile(page, second.path);
  await expect(page.locator('#title')).toHaveText('zweiter.wav');
  await page.waitForFunction(() => window.got.analysis.length > 0, null, { polling: 50, timeout: 60_000 });
  await loaded(page);
  expect(await page.evaluate(() => window.got.analysis.map((a) => a.name))).toEqual(['zweiter.wav']);
  expect(await page.evaluate(() => window.gap)).toBeLessThan(1000);
  await page.locator('#recent-btn').click();
  await expect(page.locator('#recent-pop button')).toHaveCount(1);
  // eine offene Liste bleibt, wie sie ist; der neue Song steht nach dem Schließen darin
  await loadFile(page, first.path);
  await page.waitForFunction(() => window.got.analysis.at(-1)?.name === 'erster.wav', null, { polling: 100, timeout: 60_000 });
  await loaded(page);
  await page.waitForTimeout(500);
  await expect(page.locator('#recent-pop button')).toHaveCount(1);
  await page.keyboard.press('Escape');
  await expect(page.locator('#recent-pop button')).toHaveCount(2);
  // eine Datei, die inzwischen fehlt, ist beim nächsten Öffnen weg
  rmSync(second.path);
  await page.locator('#play').hover();
  await page.locator('#recent-btn').hover();
  await expect(page.locator('#recent-pop button')).toHaveCount(1);
});
