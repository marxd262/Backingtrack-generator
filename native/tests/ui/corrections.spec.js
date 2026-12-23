// The corrections of the own songs' page (Task TC-2): the core holds them and stores them in tracks.json of the app's storage folder
// (btg::Corrections, native/PROTOKOLL.md sections 4d, 5b and 7); the page sends its inputs and draws the core's view. A generator song rendered
// into the test's folder (render-song.mjs: btg_render) is loaded as the user's own song and analysed by the app (BTG_NO_CACHE, the fixture).
// The rules themselves are held by btg_logic_tests (lines `corrections`, `tracks`); here one case per rule shows that the page follows the core.
import { chmodSync, existsSync, mkdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { test, expect, chooseLanguage } from './fixture.js';
import { renderSong } from '../../tools/render-song.mjs';
import de from '../../app/ui/i18n/de.js';
import en from '../../app/ui/i18n/en.js';
import TEXT from '../../app/ui/track-text.js';

test.use({ locale: 'de-DE' });
test.describe.configure({ timeout: 120_000 }); // a song rendered and analysed, some after a restart of the app

// a song of `bars` bars (2.4 s each) in its own folder of the test's storage folder, named song.wav; with the length the app reads (frames over rate)
function song(app, folder, bars) {
  const dir = join(app.folder, folder);
  mkdirSync(dir, { recursive: true });
  const path = renderSong(dir, bars);
  const b = readFileSync(path);
  let rate = 0, block = 0;
  for (let at = 12; at + 8 <= b.length;) {
    const id = b.toString('ascii', at, at + 4), size = b.readUInt32LE(at + 4);
    if (id === 'fmt ') { rate = b.readUInt32LE(at + 12); block = b.readUInt16LE(at + 20); }
    if (id === 'data') return { path, key: `btg.track.song.wav.${Math.round(size / block / rate)}`, seconds: Math.round(size / block / rate) };
    at += 8 + size + (size & 1);
  }
  throw new Error(`no data in ${path}`);
}

// Before every load of a page: what the shell sends it (window.got), the numbers of the inputs it sends (window.fixes), and the shell's events of
// the kind window.hold names held back from the page (window.held)
function record() {
  if (window.got) return;
  const backend = window.__JUCE__.backend;
  window.got = { corrections: [], analysis: [], chordDisplays: [] };
  for (const name of Object.keys(window.got)) backend.addEventListener(name, (m) => window.got[name].push(m));
  window.fixes = [];
  const emit = backend.emitEvent.bind(backend);
  backend.emitEvent = (name, data) => { if (data?.type === 'fix') window.fixes.push(data.seq); return emit(name, data); };
  window.hold = null;
  window.held = [];
  const fromShell = backend.emitByBackend.bind(backend);
  backend.emitByBackend = (event, payload) => (event === window.hold ? window.held.push(event) : fromShell(event, payload));
}
// the own songs' page, built (the lists of its selects came with the answer to its sync)
async function trackPage(page) {
  await page.addInitScript(record);
  await page.goto(new URL('/app/track.html', page.url()).href);
  await page.waitForFunction(() => document.getElementById('scale').options.length > 0);
}
// the page has the answer to every input it sent
const answered = (page) => page.waitForFunction(() => window.fixes.every((n) => window.got.corrections.some((c) => c.seq === n)), null, { polling: 50 });
// the core's last view the page got (the one it draws)
const view = (page) => page.evaluate(() => { const c = window.got.corrections.findLast((m) => m.json); return c ? JSON.parse(c.json) : null; });
// the legend's keys as the page draws them, and as the view gives them
const parts = (page) => page.locator('#sections button').allTextContents();
const partsOf = (v) => v.view.legend.map((l) => `${l.name}:  ${l.pattern.join(' | ')}   (${l.count}×)`);
// a song loaded through the app, analysed, its view drawn
async function load(page, { path }) {
  const before = await page.evaluate(() => window.got.analysis.length);
  await page.evaluate((p) => window.__JUCE__.backend.emitEvent('btg', { type: 'loadFile', path: p }), path);
  await page.waitForFunction((n) => window.got.analysis.length > n, before, { polling: 100, timeout: 60_000 });
  const version = await page.evaluate(() => window.got.analysis.at(-1).version);
  await page.waitForFunction((v) => window.got.corrections.some((c) => c.json && c.version === v), version, { polling: 50 });
  await expect.poll(async () => JSON.stringify(await parts(page))).toBe(JSON.stringify(partsOf(await view(page))));
}
const seek = async (page, beats) => {
  await page.evaluate((b) => window.__JUCE__.backend.emitEvent('btg', { type: 'seek', beats: b }), beats);
  await expect.poll(() => page.evaluate(() => document.getElementById('time').textContent)).toMatch(new RegExp(`^0:${String(Math.floor(beats)).padStart(2, '0')} /`));
};
// "Korrekturen verwerfen" asks first
const discard = async (page) => { await page.locator('#reset').click(); await page.locator('#reset-yes').click(); await answered(page); };
const stored = (app) => JSON.parse(readFileSync(join(app.folder, 'tracks.json'), 'utf8'));
const pageKeys = (page) => page.evaluate(() => Object.keys(localStorage).filter((k) => k.startsWith('btg.')).sort());
const message = (page) => page.locator('#track-storage');
const EMPTY = '{"format":"backingtrack-tracks","version":1,"tracks":[]}';

test('Jede Eingabe ändert, was die Seite zeigt, wie bisher; die Korrekturen hält der Kern, nicht der Speicher der Seite', async ({ app, page }) => {
  const a = song(app, 'a', 16);
  await trackPage(page);
  await load(page, a);
  await seek(page, 6);
  const position = () => page.locator('#position').textContent();
  const before = { parts: await parts(page), position: await position(), tempo: parseFloat(await page.locator('#tempo').textContent()) };
  const step = async (locator) => { await locator.click(); await answered(page); return view(page); };

  // the "one" a beat later and back: bar and beat at the playhead and the parts move, then they are those of the analysis again
  let v = await step(page.locator('#one-on'));
  expect(v.fix).toEqual({ shift: 1, edits: {} });
  await expect.poll(() => parts(page)).toEqual(partsOf(v));
  await expect.poll(position).not.toBe(before.position);
  v = await step(page.locator('#one-back'));
  expect(v.fix).toEqual({ shift: 0, edits: {} });
  await expect.poll(() => parts(page)).toEqual(before.parts);
  await expect.poll(position).toBe(before.position);

  // counted at half and at double the tempo: the tempo at the playhead halves and doubles; reset brings the analysis back
  const tempo = async () => parseFloat(await page.locator('#tempo').textContent());
  v = await step(page.locator('#tempo-half'));
  expect(v.fix).toEqual({ shift: 0, tempo: 0.5, edits: {} });
  await expect.poll(tempo).toBeCloseTo(before.tempo / 2, -1);
  await step(page.locator('#tempo-double'));
  v = await step(page.locator('#tempo-double'));
  expect(v.fix).toEqual({ shift: 0, tempo: 2, edits: {} });
  await expect.poll(tempo).toBeCloseTo(before.tempo * 2, -1);
  await discard(page);
  expect((await view(page)).fix).toEqual({ shift: 0, edits: {} });
  await expect.poll(tempo).toBe(before.tempo);

  // a chord in the bar at the playhead: the page shows it there
  await page.locator('#edit').selectOption('F#m');
  await answered(page);
  await expect(page.locator('#chord')).toHaveText('F#m');
  expect(Object.values((await view(page)).fix.edits)).toEqual(['F#m']);

  // another scale: the fretboard shows it at once, without a change of chord (stopped), as the select does
  const scale = (await view(page)).scale === 'dorian' ? 'minorPentatonic' : 'dorian';
  const steps = { dorian: 7, minorPentatonic: 5 }[scale];
  await page.locator('#scale').selectOption(scale);
  await answered(page);
  expect((await view(page)).scale).toBe(scale);
  await expect(page.locator('#scale')).toHaveValue(scale);
  await expect.poll(() => page.evaluate(() => new Set([...document.querySelectorAll('#fretboard .fret-note[data-role~="scale"]:not([hidden]) text')].map((t) => t.textContent)).size)).toBe(steps);

  // nothing of it in the page's storage
  expect((await pageKeys(page)).filter((k) => k.startsWith('btg.track.'))).toEqual([]);
});

test('Die Korrekturen stehen in tracks.json und sind nach einem Neustart der App wieder da, zwei Tracks getrennt', async ({ app, page }) => {
  const a = song(app, 'a', 16), b = song(app, 'b', 12);
  expect(a.seconds).not.toBe(b.seconds);
  await trackPage(page);
  await load(page, a);
  await page.locator('#one-on').click();
  await answered(page);
  await load(page, b);
  await page.locator('#tempo-half').click();
  await answered(page);
  expect(stored(app)).toEqual({ format: 'backingtrack-tracks', version: 1, tracks: [
    { name: 'song.wav', seconds: a.seconds, fix: { shift: 1, edits: {} } }, { name: 'song.wav', seconds: b.seconds, fix: { shift: 0, tempo: 0.5, edits: {} } }] });
  expect((await pageKeys(page)).filter((k) => k.startsWith('btg.track.'))).toEqual([]);

  page = await app.restart();
  await trackPage(page);
  await load(page, a);
  expect((await view(page)).fix).toEqual({ shift: 1, edits: {} });
  await load(page, b);
  expect((await view(page)).fix).toEqual({ shift: 0, tempo: 0.5, edits: {} });
});

test('Die Übernahme aus dem Speicher der Seite: genommen, was neu ist, nichts über Gespeichertes; die Seite entfernt nur, was genommen oder schon gespeichert ist', async ({ app, page }) => {
  const a = song(app, 'a', 16), b = song(app, 'b', 12);
  const kept = `{"format":"backingtrack-tracks","version":1,"tracks":[{"name":"song.wav","seconds":${b.seconds},"fix":{"shift":2,"edits":{}}}]}`;
  page = await app.restart({ 'tracks.json': kept });
  const old = { [a.key]: '{"shift":1,"edits":{}}', [b.key]: '{"shift":3,"edits":{}}', 'btg.track.kaputt.wav.7': 'kein JSON', 'btg.track.ohne-Sekunden': '{"shift":1,"edits":{}}', 'btg.video': 'off' };
  await page.evaluate((o) => { for (const [k, v] of Object.entries(o)) localStorage.setItem(k, v); }, old);
  await trackPage(page);
  // taken and stored are removed; damaged (no correction), one not in the page's form and a key of another kind stay
  await expect.poll(() => pageKeys(page)).toEqual(['btg.track.kaputt.wav.7', 'btg.track.ohne-Sekunden', 'btg.video']);
  expect(stored(app).tracks).toEqual([{ name: 'song.wav', seconds: b.seconds, fix: { shift: 2, edits: {} } }, { name: 'song.wav', seconds: a.seconds, fix: { shift: 1, edits: {} } }]);
  await load(page, a);
  expect((await view(page)).fix).toEqual({ shift: 1, edits: {} });
  await load(page, b);
  expect((await view(page)).fix).toEqual({ shift: 2, edits: {} });

  // a second load of the page sends what is left and changes nothing
  const bytes = readFileSync(join(app.folder, 'tracks.json'), 'utf8');
  await trackPage(page);
  await answered(page);
  expect(await page.evaluate(() => window.fixes.length)).toBe(1);
  expect(await pageKeys(page)).toEqual(['btg.track.kaputt.wav.7', 'btg.track.ohne-Sekunden', 'btg.video']);
  expect(readFileSync(join(app.folder, 'tracks.json'), 'utf8')).toBe(bytes);
});

test('Ein Schreiben, das scheitert: die Seite sagt es, die Korrektur gilt, solange der Track geladen ist (auch nach einem Neuladen der Seite), die Übernahme behält ihren Eintrag', async ({ app, page }) => {
  const a = song(app, 'a', 16), b = song(app, 'b', 12);
  page = await app.restart({ 'tracks.json': EMPTY });
  const file = join(app.folder, 'tracks.json');
  chmodSync(file, 0o444); // the shell's write replaces the file in one step: a read-only file stays
  try {
    await page.evaluate((key) => localStorage.setItem(key, '{"shift":1,"edits":{}}'), a.key);
    await trackPage(page);
    await answered(page);
    expect((await view(page)).legacy).toEqual({ [a.key]: 'failed' });
    expect(await pageKeys(page)).toEqual([a.key]);
    await load(page, a);
    expect((await view(page)).fix).toEqual({ shift: 0, edits: {} });
    await expect(message(page)).toBeHidden();

    await page.locator('#one-on').click();
    await answered(page);
    let v = await view(page);
    expect(v.fix).toEqual({ shift: 1, edits: {} });
    expect(v.storage).toEqual({ tracks: null, version: null, notStored: true });
    await expect(message(page)).toHaveText(de['ui.storage.tracks.notStored']);
    await expect.poll(() => parts(page)).toEqual(partsOf(v));
    expect(readFileSync(file, 'utf8')).toBe(EMPTY);
    expect(await pageKeys(page)).toEqual([a.key]);

    // the page loaded again: the song with its corrections as they stand, not as stored (and the take-over still keeps its key)
    await trackPage(page);
    await page.waitForFunction(() => window.got.corrections.some((c) => c.json && JSON.parse(c.json).fix?.shift === 1), null, { polling: 50 });
    await answered(page);
    v = await view(page);
    expect(v.fix).toEqual({ shift: 1, edits: {} });
    await expect.poll(() => parts(page)).toEqual(partsOf(v));
    await expect(message(page)).toHaveText(de['ui.storage.tracks.notStored']);
    expect(await pageKeys(page)).toEqual([a.key]);

    // as the message says: another track loaded and this one again, the correction that was not saved is gone, the stored state shows
    await load(page, b);
    await load(page, a);
    v = await view(page);
    expect(v.fix).toEqual({ shift: 0, edits: {} });
    expect(v.storage.notStored).toBe(false);
    await expect.poll(() => parts(page)).toEqual(partsOf(v));
    await expect(message(page)).toBeHidden();
  } finally {
    chmodSync(file, 0o666);
  }
});

test('tracks.json einer neueren Version und ein beschädigtes: die Seite sagt es, und nach der nächsten Änderung liegt die Kopie daneben', async ({ app, page }) => {
  const a = song(app, 'a', 16);
  for (const [problem, text] of [['newer', '{"format":"backingtrack-tracks","version":99,"tracks":[]}'], ['damaged', '{"format":']]) {
    page = await app.restart({ 'tracks.json': text });
    await trackPage(page);
    await load(page, a);
    await expect(message(page)).toHaveText(de[`ui.storage.tracks.${problem}`].replace('{version}', '99'));
    await page.locator('#one-on').click();
    await answered(page);
    await expect(message(page)).toHaveText(de[`ui.storage.tracks.${problem}Kept`]);
    expect(readFileSync(join(app.folder, `tracks.${problem}.json`), 'utf8')).toBe(text);
    expect(stored(app)).toEqual({ format: 'backingtrack-tracks', version: 1, tracks: [{ name: 'song.wav', seconds: a.seconds, fix: { shift: 1, edits: {} } }] });
  }
});

test('Zwei schnelle Eingaben sind zwei: zweimal „Eins später“, zwei Leitern hintereinander, ein Akkord und die „Eins“ in beiden Reihenfolgen', async ({ app, page }) => {
  const a = song(app, 'a', 16);
  await trackPage(page);
  await load(page, a);
  await seek(page, 6);
  // both in one task of the page, before the shell answers the first
  await page.evaluate(() => { document.getElementById('one-on').click(); document.getElementById('one-on').click(); });
  await answered(page);
  expect((await view(page)).fix).toEqual({ shift: 2, edits: {} });

  // two scales in a row: the select shows the second from the first answer on, and ends on it
  const now = (await view(page)).scale;
  const [first, second] = (await page.evaluate(() => [...document.getElementById('scale').options].map((o) => o.value))).filter((s) => s !== now).slice(0, 2);
  const shown = await page.evaluate(([x, y]) => {
    const select = document.getElementById('scale'), seen = [];
    window.__JUCE__.backend.addEventListener('corrections', () => seen.push(select.value)); // after the page's own handler
    for (const value of [x, y]) { select.value = value; select.dispatchEvent(new Event('change')); }
    window.seen = seen;
    return select.value;
  }, [first, second]);
  await answered(page);
  expect(shown).toBe(second);
  expect(await page.evaluate(() => window.seen)).toEqual([second, second]);
  expect((await view(page)).scale).toBe(second);

  // a chord entered, then the "one" moved: the chord moves with its bar; the other way round it stays in the moved bars
  await discard(page);
  const both = (ids) => page.evaluate((list) => {
    const select = document.getElementById('edit');
    for (const id of list) {
      if (id !== 'edit') { document.getElementById(id).click(); continue; }
      select.value = 'F#m';
      select.dispatchEvent(new Event('change'));
    }
  }, ids);
  await both(['edit', 'one-on']);
  await answered(page);
  const moved = await view(page), [at] = Object.keys(moved.fix.earlier[0].edits);
  expect(moved.fix).toEqual({ shift: 1, edits: {}, earlier: [{ shift: 0, edits: { [at]: 'F#m' } }] });
  expect(moved.view.bars.filter((b) => b.label === 'F#m').map((b) => b.first)).toEqual([Number(at) + 1]);
  await both(['one-on', 'edit']);
  await answered(page);
  const v = await view(page);
  expect(v.fix.shift).toBe(2);
  expect(Object.values(v.fix.edits)).toEqual(['F#m']);
  await expect(page.locator('#chord')).toHaveText('F#m');
});

test('„Korrekturen verwerfen“ fragt erst: abgebrochen bleibt alles, ohne Korrektur fragt es nicht, ein Doppelklick verwirft nichts', async ({ app, page }) => {
  const a = song(app, 'a', 16), b = song(app, 'b', 12);
  await trackPage(page);
  await load(page, a);
  const reset = page.locator('#reset'), ask = page.locator('#reset-ask');
  await reset.click();
  await expect(ask).toBeHidden();
  for (const id of ['#tempo-half', '#tempo-double']) await page.locator(id).click(); // counted at half and back: nothing to discard either
  await answered(page);
  await reset.click();
  await expect(ask).toBeHidden();
  await page.locator('#edit').selectOption('F#m');
  await answered(page);
  const { fix } = await view(page);
  await reset.dblclick();
  await expect(ask).toBeVisible();
  await expect(ask).toContainText(TEXT.de['track.resetAsk']);
  await expect(reset).toBeHidden();
  await page.locator('#reset-no').click();
  // by keyboard: the focus lies on the harmless answer
  await reset.press('Enter');
  await expect(page.locator('#reset-no')).toBeFocused();
  await page.keyboard.press('Enter');
  await expect(ask).toBeHidden();
  await expect(reset).toBeFocused();
  await answered(page);
  expect((await view(page)).fix).toEqual(fix);
  // another track loaded ends the question
  await reset.click();
  await load(page, b);
  await expect(ask).toBeHidden();
  await load(page, a);
  expect((await view(page)).fix).toEqual(fix);
  await discard(page);
  await expect(reset).toBeFocused();
  expect((await view(page)).fix).toEqual({ shift: 0, edits: {} });
});

test('Die Tonart lässt sich richtigstellen: Leiter und Griffbrett folgen, die Akkorde bleiben, gespeichert je Track', async ({ app, page }) => {
  const a = song(app, 'a', 16);
  await trackPage(page);
  await load(page, a);
  const root = page.locator('#key-root'), mode = page.locator('#key-mode'), scale = page.locator('#scale');
  const { key: found, scale: foundScale } = await page.evaluate(() => JSON.parse(window.got.analysis.at(-1).json));
  await expect(root).toHaveValue(found.root === 'C#' ? 'Db' : found.root);
  await expect(mode).toHaveValue(found.mode);
  expect(await mode.locator('option').allTextContents()).toEqual(['Dur', 'Moll', 'Dorisch']);
  const labels = (v) => v.view.bars.map((b) => b.label), before = labels(await view(page));

  // both selects in one task of the page: one key
  await page.evaluate(() => { for (const [id, value] of [['key-root', 'E'], ['key-mode', 'major']]) { const s = document.getElementById(id); s.value = value; s.dispatchEvent(new Event('change')); } });
  await answered(page);
  const v = await view(page);
  expect(v.fix).toEqual({ shift: 0, edits: {}, key: { root: 'E', mode: 'major' } });
  expect(labels(v)).toEqual(before);
  await expect(scale).toHaveValue('majorPentatonic');
  const names = () => page.evaluate(() => [...new Set([...document.querySelectorAll('#fretboard .fret-note[data-role~="scale"]:not([hidden]) text')].map((t) => t.textContent))].sort());
  await expect.poll(names).toEqual(['B', 'C#', 'E', 'F#', 'G#']);
  expect(stored(app).tracks[0].fix.key).toEqual({ root: 'E', mode: 'major' });

  page = await app.restart();
  await trackPage(page);
  await load(page, a);
  await expect(page.locator('#key-root')).toHaveValue('E');
  await expect(page.locator('#key-mode')).toHaveValue('major');
  await discard(page);
  await expect(page.locator('#key-root')).toHaveValue(found.root === 'C#' ? 'Db' : found.root);
  await expect(page.locator('#key-mode')).toHaveValue(found.mode);
  await expect(page.locator('#scale')).toHaveValue(foundScale);
});

test('Eine Eingabe für den Track davor trifft den neuen nicht: die Hülle wendet sie nicht an, die Seite zeichnet keine Sicht eines anderen Tracks, eine wartende Auswahl zeigt wieder die Sicht der Seite', async ({ app, page }) => {
  const a = song(app, 'a', 16), b = song(app, 'b', 12);
  await trackPage(page);
  await load(page, a);
  const shown = await view(page), first = await page.evaluate(() => window.got.analysis.at(-1).version);
  const before = existsSync(join(app.folder, 'tracks.json'));
  // the next track given while its analysis has not reached the page (held back): the view the shell sends with it is another track's
  await page.evaluate(() => { window.hold = 'analysis'; });
  await page.evaluate((p) => window.__JUCE__.backend.emitEvent('btg', { type: 'loadFile', path: p }), b.path);
  await page.waitForFunction((v) => window.got.corrections.some((c) => c.json && c.version > v), first, { polling: 100, timeout: 60_000 });
  await page.waitForTimeout(300); // two frames of the page's drawing
  expect(await parts(page)).toEqual(partsOf(shown));
  // an input sent for the track before, as one that waited in the queue: answered with its number and nothing, nothing stored
  await page.evaluate((v) => window.__JUCE__.backend.emitEvent('btg', { type: 'fix', json: '{"action":"oneOn"}', seq: 1, version: v }), first);
  await answered(page);
  expect(await page.evaluate(() => window.got.corrections.find((c) => c.seq === 1))).toMatchObject({ seq: 1, json: '' });
  expect(existsSync(join(app.folder, 'tracks.json'))).toBe(before);
  expect(await parts(page)).toEqual(partsOf(shown));
  // the page's own: a scale chosen for the track it shows, refused; the select shows that track's scale again, not the hand's
  const other = (await page.evaluate(() => [...document.getElementById('scale').options].map((o) => o.value))).find((s) => s !== shown.scale);
  await page.locator('#scale').selectOption(other);
  await answered(page);
  expect(await page.evaluate(() => window.got.corrections.at(-1).json)).toBe('');
  await expect(page.locator('#scale')).toHaveValue(shown.scale);
  const keyMode = await page.locator('#key-mode').inputValue();
  await page.locator('#key-mode').selectOption(keyMode === 'major' ? 'minor' : 'major');
  await answered(page);
  await expect(page.locator('#key-mode')).toHaveValue(keyMode);
  expect(existsSync(join(app.folder, 'tracks.json'))).toBe(before);
  // the next track's analysis and view reach the page: it shows that track
  await page.evaluate(() => { window.hold = null; window.__JUCE__.backend.emitEvent('btg', { type: 'hello' }); });
  await page.waitForFunction((v) => window.got.analysis.some((m) => m.version > v), first, { polling: 100 });
  await expect.poll(async () => JSON.stringify(await parts(page))).toBe(JSON.stringify(partsOf(await view(page))));
  expect((await view(page)).fix).toEqual({ shift: 0, edits: {} });
});

test('Die Meldung zum Speicher der Korrekturen: in beiden Sprachen, als Status angesagt, die längste ohne waagerechtes Scrollen', async ({ app, page }) => {
  const a = song(app, 'a', 16);
  mkdirSync(join(app.folder, 'tracks.newer.json')); // a folder of the name: the newer text cannot be kept, so nothing is written (notStored)
  page = await app.restart({ 'tracks.json': '{"format":"backingtrack-tracks","version":99,"tracks":[]}' });
  await trackPage(page);
  await load(page, a);
  await page.locator('#one-on').click();
  await answered(page);
  expect((await view(page)).storage).toEqual({ tracks: 'newer', version: 99, notStored: true });
  await expect(message(page)).toHaveAttribute('role', 'status');
  for (const [lang, text] of [['en', en], ['de', de]]) {
    await chooseLanguage(page, lang);
    await expect(message(page)).toHaveText(`${text['ui.storage.tracks.newer'].replace('{version}', '99')} ${text['ui.storage.tracks.notStored']}`);
    for (const [width, height] of [[1600, 960], [1366, 768], [1280, 900], [1024, 768], [768, 900], [480, 900]]) {
      await page.setViewportSize({ width, height });
      expect(await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth), `${lang} ${width}x${height}: sideways scroll`).toBe(0);
    }
  }
  expect(existsSync(join(app.folder, 'tracks.json')), 'nothing written over the newer text').toBe(true);
});

// The shell answers every path under its root, one it cannot serve with nothing (Phase 8's fix wave): a video it cannot give (over 1 GB, gone,
// unreadable) is then an answer without a picture, not a failed request
test('Ein Video, das die Hülle nicht liefern kann, gibt kein Bild: kein Videofeld, kein Schalter', async ({ app, page }) => {
  const a = song(app, 'a', 16);
  await trackPage(page);
  await load(page, a);
  // the track's analysis again, saying it has a picture: the shell has none for a wav
  const answer = page.waitForResponse((r) => new URL(r.url()).pathname === '/media/video');
  await page.evaluate(() => window.__JUCE__.backend.emitByBackend('analysis', JSON.stringify({ ...window.got.analysis.at(-1), video: true })));
  expect((await answer).status()).toBe(200);
  await page.evaluate(() => new Promise((r) => setTimeout(r, 300))); // the page's own handling of the answer
  await expect(page.locator('#video-toggle')).toBeHidden();
  await expect(page.locator('#mod-video')).toBeHidden();
});
