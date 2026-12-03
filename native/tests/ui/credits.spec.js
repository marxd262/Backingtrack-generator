// Only the app's own pages show in its window (Task 35b): a page of another origin loaded at the top would have the bridge to the shell
// (native/PROTOKOLL.md section 7), so the shell lets no navigation leave the resource provider's root. An http(s) address goes to the system's
// browser instead; under the tests (BTG_NO_BROWSER, set by startApp) the shell tells the page the address with the event `external` instead.
// The foreign pages here are the test's own, served on 127.0.0.1; none of the tests depends on one loading. A refused navigation's request still
// arrives at its host (measured: the foreign page of 127.0.0.1 was asked although the shell refused the navigation); as in every test (startApp)
// no host name resolves but 127.0.0.1, so a click on a link of the credits reaches no host (its navigation fails at once, refused all the same).
import { createServer } from 'node:http';
import { test, expect } from './fixture.js';

test.use({ locale: 'de-DE', refusedNavigations: true });

// a page of another origin on 127.0.0.1; `asked` lists what was asked of it
const serve = async () => {
  const asked = [];
  const server = createServer((request, response) => {
    asked.push(request.url);
    response.writeHead(200, { 'content-type': 'text/html' });
    response.end('<!doctype html><title>foreign</title>');
  });
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  return { url: `http://127.0.0.1:${server.address().port}/foreign.html`, asked, close: () => new Promise((resolve) => server.close(resolve)) };
};
// the addresses the shell told the page that shows (null: another document shows, the app's page was left)
const listen = (page) => page.evaluate(() => {
  window.__external = [];
  window.__JUCE__.backend.addEventListener('external', (url) => window.__external.push(url));
});
const told = (page) => page.evaluate(() => window.__external ?? null);
// the bridge answers: a ping comes back as pong
const pong = (page) => page.evaluate(() => new Promise((resolve, reject) => {
  const backend = window.__JUCE__.backend;
  backend.addEventListener('pong', (m) => { if (m.id === 'credits') resolve(m.id); });
  backend.emitEvent('btg', { type: 'ping', id: 'credits' });
  setTimeout(() => reject(new Error('no pong within 5 s')), 5000);
}));
const credits = async (page) => Promise.all([page.waitForURL(/\/app\/credits\.html$/), page.locator('a.credits').click()]);

// What of others ships in the program's folder (the inventory of Task 35b, in its report): each has its entry on the credits page
const INVENTORY = [
  'JUCE 9.0.5', 'zlib 1.3.2', 'HarfBuzz 15.0.0', 'SheenBidi 2.9.0', 'LunaSVG 3.5.0', 'PlutoVG 1.3.2', 'FreeType', 'stb_image, stb_image_write, stb_truetype',
  'libpng 1.6.58', 'IJG JPEG library', 'libwebp 1.6.0', 'FLAC 1.5.0', 'libogg 1.3.6', 'libvorbis 1.3.7', 'Opus 1.6.1', 'opusfile 0.12', 'libopusenc 0.3',
  'WebView2 SDK 1.0.3485.44', 'nlohmann/json 3.12.0', 'signalsmith-stretch', 'signalsmith-linear 0.6.6', 'dr_flac 0.13.5', 'dr_mp3 0.7.5', 'dr_wav 0.14.7',
  'ONNX Runtime 1.32.0', 'Microsoft Visual C++ Runtime 14.52.37029', 'Beat This!', 'Barlow', 'Share Tech Mono', 'Chromium Web Audio',
];

test('Die Credits nennen jedes Programmteil anderer, das mitkommt', async ({ page }) => {
  await credits(page);
  expect(await page.locator('#software h3').allTextContents()).toEqual(INVENTORY);
});

test('Die Links der Credits nach außen: die Credits bleiben, die Hülle nennt jede Adresse, die Brücke geht weiter', async ({ page }) => {
  await credits(page);
  await listen(page);
  const links = page.locator('a[href^="http:"], a[href^="https:"]');
  const addresses = await links.evaluateAll((as) => as.map((a) => a.href));
  expect(addresses.length, 'the external links of the credits').toBeGreaterThan(5);
  for (let i = 0; i < addresses.length; i++) {
    await links.nth(i).click();
    await expect.poll(() => told(page), `told after the click on ${addresses[i]}`).toEqual(addresses.slice(0, i + 1));
  }
  expect(page.url()).toMatch(/\/app\/credits\.html$/);
  expect(await pong(page)).toBe('credits');
});

// The app answers every path under its root itself: one it does not serve comes back empty, so that WebView2 never looks for juce.backend on the
// network (a failed request, here the resolver's refusal, would be one of the fixture's problems and fail the test)
test('Ein Pfad, den die App nicht hat, kommt leer von der App, nicht aus dem Netz', async ({ page }) => {
  const answers = await page.evaluate(() => Promise.all(['/app/missing.js', '/app/assets/fonts/missing.woff2', '/samples/LICENSE-missing.md', '/missing'].map((path) =>
    fetch(path).then(async (r) => `${path}: ${r.status}, ${(await r.arrayBuffer()).byteLength} bytes`, (e) => `${path}: ${e.message}`))));
  expect(answers).toEqual(['/app/missing.js: 200, 0 bytes', '/app/assets/fonts/missing.woff2: 200, 0 bytes', '/samples/LICENSE-missing.md: 200, 0 bytes', '/missing: 200, 0 bytes']);
});

test('Eine Navigation per Skript zu einer fremden Seite lädt nicht im Fenster', async ({ page }) => {
  const foreign = await serve();
  try {
    await listen(page);
    await page.evaluate((url) => { location.href = url; }, foreign.url);
    // told by the same document: the app's page stayed (the foreign page's answer to WebView2's request is dropped)
    await expect.poll(() => told(page), 'the address told').toEqual([foreign.url]);
    expect(page.url()).toMatch(/\/app\/index\.html$/);
  } finally {
    await foreign.close();
  }
});

test('window.open einer fremden Adresse öffnet nichts in der App', async ({ page }) => {
  const foreign = await serve();
  try {
    await listen(page);
    expect(await page.evaluate((url) => window.open(url) === null, foreign.url), 'window.open gives no window').toBe(true);
    await expect.poll(() => told(page), 'the address told').toEqual([foreign.url]);
    expect(page.context().pages().map((p) => p.url()), 'the browser\'s pages').toEqual([page.url()]);
    expect(foreign.asked, 'what the foreign page was asked for').toEqual([]);
  } finally {
    await foreign.close();
  }
});
