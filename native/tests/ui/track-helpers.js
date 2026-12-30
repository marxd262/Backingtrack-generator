// What the tests of the own songs' page share (corrections.spec.js, track-page.spec.js): a song to load, the page with what it sent and got, the view it draws.
import { mkdirSync, readFileSync, renameSync } from 'node:fs';
import { join } from 'node:path';
import { expect } from './fixture.js';
import { renderSong } from '../../tools/render-song.mjs';

// a song of `bars` bars (2.4 s each) in its own folder of the test's storage folder, named song.wav (or `name`); with the length the app reads (frames over rate)
export function song(app, folder, bars, name = 'song.wav') {
  const dir = join(app.folder, folder);
  mkdirSync(dir, { recursive: true });
  const path = join(dir, name);
  renameSync(renderSong(dir, bars), path);
  const b = readFileSync(path);
  let rate = 0, block = 0;
  for (let at = 12; at + 8 <= b.length;) {
    const id = b.toString('ascii', at, at + 4), size = b.readUInt32LE(at + 4);
    if (id === 'fmt ') { rate = b.readUInt32LE(at + 12); block = b.readUInt16LE(at + 20); }
    if (id === 'data') return { path, key: `btg.track.${name}.${Math.round(size / block / rate)}`, seconds: Math.round(size / block / rate) };
    at += 8 + size + (size & 1);
  }
  throw new Error(`no data in ${path}`);
}

// Before every load of a page: what the shell sends it (window.got), the numbers of the inputs it sends (window.fixes), and the shell's events of
// the kind window.hold names held back from the page (window.held)
export function record() {
  if (window.got) return;
  const backend = window.__JUCE__.backend;
  window.got = { corrections: [], analysis: [], chordDisplays: [] };
  for (const name of Object.keys(window.got)) backend.addEventListener(name, (m) => window.got[name].push(m));
  window.fixes = [];
  const emit = backend.emitEvent.bind(backend);
  window.sent = []; // every message the page sends
  backend.emitEvent = (name, data) => { window.sent.push(data); if (data?.type === 'fix') window.fixes.push(data.seq); return emit(name, data); };
  backend.addEventListener('engine', (m) => { window.engine = m; }); // the engine's last report
  window.hold = null;
  window.held = [];
  const fromShell = backend.emitByBackend.bind(backend);
  backend.emitByBackend = (event, payload) => (event === window.hold ? window.held.push(event) : fromShell(event, payload));
}
// the own songs' page, built (the lists of its selects came with the answer to its sync)
export async function trackPage(page) {
  await page.addInitScript(record);
  await page.goto(new URL('/app/track.html', page.url()).href);
  await page.waitForFunction(() => document.getElementById('scale').options.length > 0);
}
// the page has the answer to every input it sent
export const answered = (page) => page.waitForFunction(() => window.fixes.every((n) => window.got.corrections.some((c) => c.seq === n)), null, { polling: 50 });
// the core's last view the page got (the one it draws)
export const view = (page) => page.evaluate(() => { const c = window.got.corrections.findLast((m) => m.json); return c ? JSON.parse(c.json) : null; });
// the legend's keys as the page draws them, and as the view gives them
export const parts = (page) => page.locator('#sections button').allTextContents();
export const partsOf = (v) => v.view.legend.map((l) => `${l.name}:  ${l.pattern.join(' | ')}   (${l.count}×)`);
// a song loaded through the app, analysed, its view drawn
export async function load(page, { path }) {
  const before = await page.evaluate(() => window.got.analysis.length);
  await page.evaluate((p) => window.__JUCE__.backend.emitEvent('btg', { type: 'loadFile', path: p }), path);
  await page.waitForFunction((n) => window.got.analysis.length > n, before, { polling: 100, timeout: 60_000 });
  const version = await page.evaluate(() => window.got.analysis.at(-1).version);
  await page.waitForFunction((v) => window.got.corrections.some((c) => c.json && c.version === v), version, { polling: 50 });
  await expect.poll(async () => JSON.stringify(await parts(page))).toBe(JSON.stringify(partsOf(await view(page))));
}
export const seek = async (page, beats) => {
  await page.evaluate((b) => window.__JUCE__.backend.emitEvent('btg', { type: 'seek', beats: b }), beats);
  await expect.poll(() => page.evaluate(() => document.getElementById('time').textContent)).toMatch(new RegExp(`^0:${String(Math.floor(beats)).padStart(2, '0')} /`));
};
// what the chord window needs, per bar of the last view (Corrections::chords)
export const marks = (page) => page.evaluate(() => { const c = window.got.corrections.findLast((m) => m.json); return c ? JSON.parse(c.chords) : null; });
// In the open chord window: the part (0 the whole bar, 1, 2 its halves), then the chord's root and kind; `name` also 'N.C.' or '=' (as detected)
export async function pickChord(page, name, part = 0) {
  const pick = (group, value) => page.locator(`#bar-form label:has(input[name="${group}"][value="${value}"])`).click();
  if (part) await pick('part', part);
  const [, root, kind] = /^([A-G][#b]?)(.*)$/.exec(name) ?? [];
  if (!root) { await pick('kind', name); return; }
  await page.locator('#bar-form label:has(input[name="root"])').getByText(root, { exact: true }).click();
  await pick('kind', kind);
}
// a chord into the bar at the playhead, through the window; back once the core answered
export async function enterChord(page, name, { part = 0, others = false } = {}) {
  await page.locator('#bar-chord').click();
  await pickChord(page, name, part);
  if (others) await page.locator('#bar-others').check();
  await page.locator('#bar-take').click();
  await answered(page);
}
