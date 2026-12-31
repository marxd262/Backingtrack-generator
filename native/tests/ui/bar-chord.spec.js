// The window for a bar's chord on the own songs' page (bar-chord.js; design docs/superpowers/specs/2026-12-30-eigene-songs-design.md): the ways to open it, what
// it enters, by hand and by the keyboard, and the mark in the lane under what was entered. The rules of a correction are the core's (its tests: test_logic.cpp).
import { readFileSync } from 'node:fs';
import { test, expect, chooseLanguage } from './fixture.js';
import { song, trackPage, answered, view, marks, load, seek, pickChord, enterChord } from './track-helpers.js';
import { KINDS } from '../../app/ui/bar-chord.js';
import TEXT from '../../app/ui/track-text.js';

test.use({ locale: 'de-DE', viewport: { width: 1536, height: 800 } });
test.describe.configure({ timeout: 120_000 });

const de = TEXT.de, en = TEXT.en;
const key = (page) => page.locator('#bar-chord');
const pop = (page) => page.locator('#bar-pop');
const title = (page) => page.locator('#bar-title');
const take = (page) => page.locator('#bar-take');
const radio = (page, group, value) => page.locator(`#bar-form input[name="${group}"][value="${value}"]`);
const bars = async (page) => (await view(page)).view.bars;
const labels = async (page) => (await bars(page)).map((b) => b.label);
const sends = (page) => page.evaluate(() => window.fixes.length);
const playing = (page, is = true) => page.waitForFunction((on) => window.engine?.playing === on, is, { polling: 30, timeout: 20_000 });
// what the window shows as chosen: the part, and the chord as its two labels say it (kind '' is major)
const chosen = (page) => page.evaluate(() => {
  const at = (name) => document.querySelector(`#bar-form [name="${name}"]:checked`);
  return { part: at('part')?.value, name: at('kind') && (/^(N\.C\.|=)$/.test(at('kind').value) ? '' : at('root')?.parentElement.textContent.trim() ?? '?') + at('kind').value };
});
// a place in the lane: a time of the song, a height in it (the chord row's middle by default)
const CHORDS = 33, WAVE = 80;
const place = async (page, t, y = CHORDS) => page.evaluate(([at, down]) => {
  const canvas = document.getElementById('lane-canvas').getBoundingClientRect(), px = document.getElementById('lane-spacer').offsetWidth / window.got.analysis.at(-1).seconds;
  return { x: canvas.left + at * px - document.getElementById('lane').scrollLeft, y: canvas.top + down };
}, [t, y]);
const whole = (page) => page.locator('#zoom-all').click(); // the whole song in the lane: no place lies out of view
const middle = (bar, part = 0.5) => bar.start + (bar.end - bar.start) * part;

test('Drei Wege öffnen es: die Taste, ein Doppelklick auf einen Akkord, F2 in der Spur; gewählt ist, was dort steht, und ohne „setzen“ ändert sich nichts', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  await whole(page);
  let all = await bars(page);

  // the key names the bar at the playhead
  await seek(page, middle(all[3]));
  await expect(key(page)).toHaveText(`Takt 4: ${all[3].label}`);
  let before = await sends(page);
  await key(page).click();
  await expect(title(page)).toHaveText('Akkord in Takt 4');
  expect(await chosen(page)).toEqual({ part: '0', name: all[3].label });
  await expect(take(page)).toHaveText(`${all[3].label} setzen`);
  await page.keyboard.press('Escape');
  await expect(pop(page)).toBeHidden();
  await expect(key(page)).toBeFocused();
  await key(page).click();
  await pickChord(page, 'F#m'); // chosen, not taken
  await page.locator('#bar-cancel').click();
  await expect(pop(page)).toBeHidden();
  await expect(key(page)).toBeFocused();
  expect(await sends(page)).toBe(before);

  // F2 in the lane: the bar at the playhead
  await page.locator('#lane').focus();
  await page.keyboard.press('F2');
  await expect(title(page)).toHaveText('Akkord in Takt 4');
  expect(await chosen(page)).toEqual({ part: '0', name: all[3].label });
  await page.keyboard.press('Escape');
  await expect(pop(page)).toBeHidden();
  await expect(page.locator('#lane')).toBeFocused();
  expect(await sends(page)).toBe(before);

  // a double click on a chord: its bar, and the half that was hit where the halves differ
  await enterChord(page, 'E', { part: 2 });
  all = await bars(page);
  expect(all[3].label).toMatch(/ E$/);
  before = await sends(page);
  for (const [n, part, wanted] of [[5, 0.75, { part: '0', name: all[5].label }], [3, 0.25, { part: '1', name: all[3].label.split(' ')[0] }], [3, 0.75, { part: '2', name: 'E' }]]) {
    const at = await place(page, middle(all[n], part));
    await page.mouse.dblclick(at.x, at.y);
    await expect(title(page)).toHaveText(`Akkord in Takt ${n + 1}`);
    expect(await chosen(page)).toEqual(wanted);
    await page.keyboard.press('Escape');
    await expect(pop(page)).toBeHidden();
  }

  // a single click only jumps, and so does a double click on the waveform
  const one = await place(page, middle(all[6])), wave = await place(page, middle(all[8]), WAVE);
  await page.mouse.click(one.x, one.y);
  await expect(page.locator('#position')).toHaveText(/^Takt 7,/);
  await page.mouse.dblclick(wave.x, wave.y);
  await expect(page.locator('#position')).toHaveText(/^Takt 9,/);
  await expect(pop(page)).toBeHidden();
  expect(await sends(page)).toBe(before);
});

test('Der Takt bleibt der, für den es aufging, auch wenn der Song weiterläuft', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  const before = await bars(page);
  await seek(page, before[4].start + 0.1);
  await page.locator('#play').click();
  await playing(page);
  await key(page).click();
  await expect(title(page)).toHaveText('Akkord in Takt 5');
  await expect(page.locator('#position')).toHaveText(/^Takt 6/, { timeout: 10_000 });
  await expect(title(page)).toHaveText('Akkord in Takt 5');
  const other = before[4].label === 'D#m' ? 'A#m' : 'D#m';
  await pickChord(page, (await view(page)).barChords.includes(other) ? other : 'Ebm');
  await take(page).click();
  await answered(page);
  const now = await labels(page);
  expect(now[4]).toMatch(/^(D#|Eb|A#|Bb)m$/);
  expect(now.filter((_, i) => i !== 4)).toEqual(before.map((b) => b.label).filter((_, i) => i !== 4));
  // the key goes on with the playhead, and the space key stops the song after a choice by mouse
  await expect.poll(async () => { const [, n] = /^Takt (\d+): /.exec(await key(page).textContent()); return (await page.locator('#position').textContent()).startsWith(`Takt ${n},`); }).toBe(true);
  await page.keyboard.press('Space');
  await playing(page, false);
});

test('Jede Art, Hälften, „kein Akkord“ und „wie erkannt“: die Namen folgen der Tonart, die andere Hälfte bleibt, und eine Korrektur lässt sich einzeln zurücknehmen', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  const read = await labels(page), all = await bars(page);
  const setKey = async (root, mode) => { for (const [id, value] of [['key-root', root], ['key-mode', mode]]) { await page.locator(`#${id}`).selectOption(value); await answered(page); } };

  // a double click on a kind takes it; the names follow the key
  await setKey('Eb', 'major');
  await seek(page, middle(all[2]));
  await key(page).click();
  await page.locator('#bar-form label').getByText('Db', { exact: true }).click();
  await expect(take(page)).toHaveText(/^Db/);
  await page.locator('#bar-form label:has(input[value="maj7"])').dblclick();
  await expect(pop(page)).toBeHidden();
  await answered(page);
  expect((await labels(page))[2]).toBe('Dbmaj7');
  await setKey('E', 'major');
  expect((await labels(page))[2]).toBe('C#maj7');
  await key(page).click();
  expect(await chosen(page)).toEqual({ part: '0', name: 'C#maj7' });

  // the choice follows the part until a root or a kind is touched
  await page.keyboard.press('Escape');
  await enterChord(page, 'E', { part: 2 });
  expect((await labels(page))[2]).toBe('C#maj7 E');
  await key(page).click();
  expect(await chosen(page)).toEqual({ part: '0', name: 'C#maj7' });
  await page.locator('#bar-form label:has(input[name="part"][value="2"])').click();
  expect(await chosen(page)).toEqual({ part: '2', name: 'E' });
  await page.locator('#bar-form label').getByText('A', { exact: true }).click();
  await page.locator('#bar-form label:has(input[name="part"][value="1"])').click();
  expect(await chosen(page)).toEqual({ part: '1', name: 'A' });
  await page.keyboard.press('Escape');

  // no chord: the lane and the display say so, the fretboard shows the scale (and faintly the next chord, as always), the wheel marks nothing
  await enterChord(page, 'N.C.');
  expect((await labels(page))[2]).toBe('N.C.');
  await expect(page.locator('#chord')).toHaveText('N.C.');
  const roles = () => page.evaluate(() => [...new Set([...document.querySelectorAll('#fretboard .fret-note:not([hidden])')].flatMap((n) => n.dataset.role.split(' ')))].sort());
  await expect.poll(roles).toEqual(['next', 'outside', 'scale']);
  expect(await page.evaluate(() => JSON.parse(window.got.chordDisplays.at(-1).json).at.current)).toBeNull();
  await key(page).click();
  expect(await chosen(page)).toEqual({ part: '0', name: 'N.C.' });
  // a double click on a kind while no root is chosen: nothing to take yet, so the window stays for the root
  const inputs = await page.evaluate(() => window.fixes.length);
  await page.locator('#bar-form label:has(input[value="m7"])').dblclick();
  await expect(take(page)).toBeDisabled();
  await expect(pop(page)).toBeVisible();
  expect(await page.evaluate(() => window.fixes.length)).toBe(inputs);
  await page.keyboard.press('Escape');
  await key(page).click();
  // a root chosen now means a chord again
  await page.locator('#bar-form label').getByText('A', { exact: true }).click();
  expect(await chosen(page)).toEqual({ part: '0', name: 'A' });
  await page.keyboard.press('Escape');

  // as detected: names what the analysis reads, takes this one correction back, and is barred where nothing is set by hand
  await key(page).click();
  const asRead = page.locator('#bar-form label:has(input[value="="])');
  await expect(asRead).toHaveText(de['track.barRead'].replace('{chord}', (await marks(page))[2].read[0]));
  await asRead.click();
  await expect(take(page)).toHaveText(de['track.barTakeRead']);
  await take(page).click();
  await answered(page);
  expect((await view(page)).fix.edits).toEqual({});
  await setKey('A', 'minor');
  expect(await labels(page)).toEqual(read);
  await key(page).click();
  await expect(radio(page, 'kind', '=')).toBeDisabled();
});

test('Auch in den anderen Durchgängen: das Häkchen nennt die Zahl des Kerns, ist nie vorgewählt und fehlt, wo es nichts zu ändern gibt', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  const all = await bars(page), counts = (await marks(page)).map((m) => m.others[0]);
  const n = counts.findIndex((c) => c > 0), same = all.flatMap((b, i) => (b.part === all[n].part && b.place === all[n].place && b.label === all[n].label ? [i] : []));
  expect(counts[n]).toBe(same.length - 1);
  await seek(page, middle(all[n]));
  await key(page).click();
  const others = page.locator('#bar-others'), line = page.locator('label:has(#bar-others)');
  await expect(others).not.toBeChecked();
  await expect(line).toHaveText((counts[n] === 1 ? de['track.barOther'] : de['track.barOthers'].replace('{n}', counts[n])).replace('{chord}', all[n].label));
  await page.keyboard.press('Escape');
  await enterChord(page, 'F#', { others: true });
  expect((await labels(page)).flatMap((l, i) => (l === (l.startsWith('G') ? 'Gb' : 'F#') ? [i] : []))).toEqual(same);

  // one of them alone, then nothing is left that stands the same
  await enterChord(page, 'B7');
  await key(page).click();
  await expect(others).not.toBeChecked();
  await expect(line).toBeHidden();
});

test('Mit der Tastatur: F2, Tab, Pfeile und Enter setzen einen Akkord; die Leertaste wählt im Fenster und startet den Song nicht', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  const all = await bars(page);
  await seek(page, middle(all[1]));
  await page.locator('#lane').focus();
  await page.keyboard.press('F2');
  await expect(radio(page, 'root', (await page.evaluate(() => document.querySelector('#bar-form [name="root"]:checked').value)))).toBeFocused();
  await page.keyboard.press('ArrowRight');
  const root = await page.evaluate(() => document.querySelector('#bar-form [name="root"]:checked').parentElement.textContent.trim());
  expect(all[1].label.startsWith(root)).toBe(false);
  await page.keyboard.press('Tab');
  await page.keyboard.press('ArrowRight');
  const wanted = (await chosen(page)).name;
  expect(wanted.startsWith(root)).toBe(true);
  await page.keyboard.press('Space'); // on a chosen kind: nothing to choose, and nothing starts
  await page.keyboard.press('Shift+Tab');
  await page.keyboard.press('Shift+Tab');
  await page.keyboard.press('ArrowRight');
  await expect(radio(page, 'part', '1')).toBeChecked();
  await page.keyboard.press('ArrowLeft');
  await page.keyboard.press('Enter');
  await expect(pop(page)).toBeHidden();
  await answered(page);
  expect((await labels(page))[1]).toBe(wanted);
  await expect(page.locator('#lane')).toBeFocused();
  await page.waitForTimeout(200);
  expect(await page.evaluate(() => window.sent.some((m) => m.type === 'playFile'))).toBe(false);
});

test('Zweimal schnell: zwei Takte in einem Zug gesetzt, ohne auf die Antwort zu warten, gelten beide', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  const all = await bars(page);
  await seek(page, middle(all[2]));
  await page.evaluate(() => {
    const el = (s) => document.querySelector(s), enter = (kind) => {
      el('#bar-chord').click();
      el('#bar-form [name="root"][value="6"]').click();
      el(`#bar-form [name="kind"][value="${kind}"]`).click();
      el('#bar-take').click();
    };
    enter('m');
    el('#lane').dispatchEvent(new KeyboardEvent('keydown', { key: 'ArrowRight', bubbles: true }));
    enter('7');
  });
  await answered(page);
  const now = await labels(page);
  expect(now.slice(2, 4)).toEqual([expect.stringMatching(/^(F#|Gb)m$/), expect.stringMatching(/^(F#|Gb)7$/)]);
  expect(now.filter((_, i) => i !== 2 && i !== 3)).toEqual(all.map((b) => b.label).filter((_, i) => i !== 2 && i !== 3));
});

test('Ein anderer Song oder eine andere Sprache schließt es, und nichts kommt in den falschen Song', async ({ app, page }) => {
  const a = song(app, 'a', 16), b = song(app, 'b', 12, 'other.wav');
  await trackPage(page);
  await load(page, a);
  await key(page).click();
  await pickChord(page, 'F#m');
  await load(page, b);
  await expect(pop(page)).toBeHidden();
  expect((await view(page)).fix).toEqual({ shift: 0, edits: {} });

  await key(page).click();
  await expect(pop(page)).toBeVisible();
  await chooseLanguage(page, 'en');
  await expect(pop(page)).toBeHidden();
  await enterChord(page, 'F#m', { part: 1 });
  await key(page).click();
  const label = (await labels(page))[0], read = (await marks(page))[0].read;
  await expect(key(page)).toHaveText(`Bar 1: ${label}`);
  await expect(title(page)).toHaveText('Chord in bar 1');
  await expect(page.locator('#bar-form label:has(input[name="part"])')).toHaveText([en['track.barWhole'], en['track.barFirst'], en['track.barSecond']]);
  await expect(page.locator('#bar-form label:has(input[name="kind"][value=""])')).toHaveText('major');
  await expect(page.locator('#bar-form label:has(input[value="N.C."])')).toHaveText(en['track.barNone']);
  await expect(page.locator('#bar-form label:has(input[value="="])')).toHaveText(`as detected: ${read[0]}`);
  await expect(take(page)).toHaveText(`Set ${label.split(' ')[0]}`);
  await expect(page.locator('#bar-cancel')).toHaveText('Cancel');
  await expect(page.locator('#bar-form [role="radiogroup"]').nth(1)).toHaveAttribute('aria-label', 'Root');
});

test('Nichts zu ändern: ohne Lied und ohne Takte ist die Taste gesperrt und F2 tut nichts; vor dem ersten Schlag gilt Takt 1, am Ende der letzte', async ({ app, page }) => {
  await trackPage(page);
  await expect(key(page)).toBeDisabled();
  await page.locator('#lane').focus();
  await page.keyboard.press('F2');
  await expect(pop(page)).toBeHidden();

  await load(page, song(app, 'a', 16));
  const all = await bars(page), seconds = await page.evaluate(() => window.got.analysis.at(-1).seconds);
  await seek(page, 0);
  await expect(key(page)).toHaveText(`Takt 1: ${all[0].label}`);
  await seek(page, seconds);
  await expect(key(page)).toHaveText(`Takt ${all.length}: ${all.at(-1).label}`);
  await page.locator('#lane').focus();
  await page.keyboard.press('F2');
  await expect(title(page)).toHaveText(`Akkord in Takt ${all.length}`);
  await page.keyboard.press('Escape');
  await page.keyboard.press('ArrowLeft'); // from there one bar back, not to the song's beginning
  await expect(page.locator('#position')).toHaveText(new RegExp(`^Takt ${all.length - 1},`));

  // a song without beats: the view is null
  await page.evaluate(() => {
    const c = window.got.corrections.findLast((m) => m.json);
    window.__JUCE__.backend.emitByBackend('corrections', JSON.stringify({ json: JSON.stringify({ ...JSON.parse(c.json), view: null }), chords: '[]', version: c.version }));
  });
  await expect(key(page)).toBeDisabled();
  await page.keyboard.press('F2');
  await expect(pop(page)).toBeHidden();
});

test('Ein Name, den das Fenster nicht kennt, auch mit Anführungszeichen (eine beschädigte tracks.json): es geht auf, und ein richtiger Akkord lässt sich setzen', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  await seek(page, middle((await bars(page))[2]));
  const { fix } = await view(page), first = (await bars(page))[2].first;
  await page.evaluate(([edits, version]) => {
    const c = window.got.corrections.findLast((m) => m.json), chords = JSON.parse(c.chords);
    chords[2].now[0] = edits;
    window.__JUCE__.backend.emitByBackend('corrections', JSON.stringify({ ...c, chords: JSON.stringify(chords), version }));
  }, ['C"]<img src=x>', await page.evaluate(() => window.got.analysis.at(-1).version)]);
  expect(fix.edits).toEqual({});
  await key(page).click();
  await expect(pop(page)).toBeVisible();
  expect(await chosen(page)).toEqual({ part: '0', name: null });
  await expect(take(page)).toBeDisabled();
  await pickChord(page, 'Cm');
  await take(page).click();
  await answered(page);
  expect((await view(page)).fix.edits).toEqual({ [first]: 'Cm' });
});

test('F2 steht auf der Seite: im Hinweis neben der Spur und in ihrem Namen für Vorleseprogramme', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  for (const lang of ['de', 'en']) {
    await chooseLanguage(page, lang);
    await expect(page.locator('.lane-tools')).toContainText('F2');
    await expect(page.locator('#lane')).toHaveAccessibleName(/F2/);
  }
});

test('Ein Takt mit ungerader Schlagzahl hat keine Hälften, und das Fenster sagt, warum; ein ganzer Akkord geht', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  await page.locator('#one-on').click(); // the first bar is a pickup of one beat now
  await answered(page);
  const odd = (await marks(page)).findIndex((m) => m.now.length === 1), all = await bars(page);
  expect(odd).toBeGreaterThanOrEqual(0);
  await seek(page, all[odd].start);
  await key(page).click();
  for (const part of ['1', '2']) await expect(radio(page, 'part', part)).toBeDisabled();
  await expect(page.locator('#bar-why')).toHaveText(de['track.barWhy']);
  const group = page.getByRole('radiogroup').first();
  await expect(group).toHaveAccessibleDescription(de['track.barWhy']);
  await page.keyboard.press('Escape');
  await enterChord(page, 'F#m');
  expect((await labels(page))[odd]).toMatch(/^(F#|Gb)m$/);
  await seek(page, middle(all[odd + 3]));
  await key(page).click();
  await expect(page.locator('#bar-why')).toBeHidden();
  await expect(group).toHaveAccessibleDescription(''); // a screen reader reads a hidden description too
});

test('Die Arten sind genau die, die der Kern kennt', () => {
  const { chords } = JSON.parse(readFileSync(new URL('../../core/data/music.json', import.meta.url), 'utf8'));
  expect([...KINDS].sort()).toEqual(Object.values(chords).map((c) => c.symbol).sort());
});

test('Der Strich: unter dem, was von Hand gesetzt ist, und nirgends sonst', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  await whole(page);
  const all = await bars(page);
  // the colours at the lower edge of the chord row, in the middle of both halves of every bar
  const marked = () => page.evaluate((places) => {
    const canvas = document.getElementById('lane-canvas'), ratio = canvas.height / canvas.clientHeight, px = document.getElementById('lane-spacer').offsetWidth / window.got.analysis.at(-1).seconds;
    return places.map((t) => [...canvas.getContext('2d').getImageData(Math.round(t * px * ratio), Math.round(44 * ratio), 1, 1).data].slice(0, 3).join() === '17,17,17');
  }, all.flatMap((b) => [middle(b, 0.25), middle(b, 0.75)]));
  const only = (...places) => all.flatMap((_, i) => [places.includes(i), places.includes(i + 0.5)]);
  expect(await marked()).toEqual(only());
  await seek(page, middle(all[2]));
  await enterChord(page, 'F#m');
  await seek(page, middle(all[5]));
  await enterChord(page, 'E7', { part: 2 });
  await expect.poll(marked).toEqual(only(2, 2.5, 5.5));
  await enterChord(page, '=');
  await seek(page, middle(all[2]));
  await enterChord(page, '=');
  await expect.poll(marked).toEqual(only());
});

test('Platz: das Fenster ist ganz im Bild und scrollt nicht waagerecht, an der Taste und in der Spur, in beiden Sprachen', async ({ app, page }) => {
  await trackPage(page);
  await load(page, song(app, 'a', 16));
  await whole(page);
  const all = await bars(page);
  await seek(page, middle(all.at(-1)));
  await enterChord(page, 'Bbmaj9'.replace('Bb', (await view(page)).barChords[10])); // every line of the window has its text: something to take back
  const inside = () => pop(page).evaluate((el) => {
    const r = el.getBoundingClientRect(), doc = document.documentElement;
    return { left: r.left >= 0, top: r.top >= 0, right: r.right <= innerWidth, bottom: r.bottom <= innerHeight, across: el.scrollWidth <= el.clientWidth && doc.scrollWidth <= doc.clientWidth, down: el.scrollHeight <= el.clientHeight };
  });
  const fits = { left: true, top: true, right: true, bottom: true, across: true, down: true };
  for (const lang of ['de', 'en']) for (const [width, height] of [[1536, 800], [1100, 800]]) {
    await chooseLanguage(page, lang);
    await page.setViewportSize({ width, height });
    await whole(page);
    await key(page).click();
    expect(await inside(), `the key, ${lang} ${width}`).toEqual(fits);
    await page.keyboard.press('Escape');
    for (const bar of [all[0], all.at(-1)]) { // the lane's two ends
      await page.locator('#lane').scrollIntoViewIfNeeded();
      const at = await place(page, middle(bar));
      await page.mouse.dblclick(at.x, at.y);
      await expect(pop(page)).toBeVisible();
      expect(await inside(), `the lane, ${lang} ${width}, bar ${bar.first}`).toEqual(fits);
      await page.keyboard.press('Escape');
    }
  }
});
