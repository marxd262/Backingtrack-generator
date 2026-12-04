// The app's strip and its sound follow the page that shows, whichever way the browser got there (Task 34c, three pages since Task 35a-2): the page
// that loads says which it is (its sync, native/PROTOKOLL.md section 7: generator, track or audition); when it is another page than the one that
// showed, the shell's strip leads to the two pages that do not show and the sound of the page it left stops.
// The strip's two buttons are JUCE components, read and pressed through UI Automation (app.strip). Keys of the browser (Alt+ArrowLeft) cannot be sent
// to a WebView2 on a desktop of its own (over CDP they reach the page but not the browser's own handling, and posted window messages do nothing); the
// mouse's back and forward buttons, sent over CDP, take the browser's own way through its history.
import { test, expect, fromSession, settled } from './fixture.js';
import { renderSong } from '../../tools/render-song.mjs';

test.use({ locale: 'de-DE' });

const generator = async (page) => {
  await page.waitForURL(/\/app\/index\.html$/);
  await expect(page.locator('#go')).toHaveText(/\S/); // drawn from the answer to its sync
};
const track = async (page) => {
  await page.waitForURL(/\/app\/track\.html$/);
  await page.waitForFunction(() => document.getElementById('scale').options.length > 0); // built from the answer to its sync
};
const audition = async (page) => {
  await page.waitForURL(/\/app\/audition\.html$/);
  await page.waitForFunction(() => document.querySelector('#tunables .tune') !== null); // built from the answer to its sync
};
// the engine's report after the shell has done everything the page sent (the stop the shell queues before the sync's answer too)
const plays = async (page) => { await settled(page); return (await fromSession(page, 'engine')).playing; };
const los = async (page) => {
  await page.locator(await page.locator('#play').isHidden() ? '#go' : '#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  expect(await plays(page), 'the song plays').toBe(true);
};
const auditionLos = async (page) => {
  await page.locator('#go').click();
  await expect(page.locator('#go')).toHaveText('Stopp');
  expect(await plays(page), 'the audition\'s song plays').toBe(true);
};
// the strip's two buttons, as the page shows leads: the generator's, the track's, the audition's, without the page that shows
const ON_GENERATOR = ['Eigener Track', 'Hörprobe'], ON_TRACK = ['Generator', 'Hörprobe'], ON_AUDITION = ['Generator', 'Eigener Track'];
// the mouse's back (3) or forward (4) button over the page, as the browser takes it
const mouse = async (page, button) => {
  const cdp = await page.context().newCDPSession(page);
  for (const type of ['mousePressed', 'mouseReleased']) await cdp.send('Input.dispatchMouseEvent', { type, x: 300, y: 300, button, buttons: button === 'back' ? 8 : 16, clickCount: 1 });
  await cdp.detach().catch(() => {}); // the page it was for may be gone
};

test('Zurück und Vor im Verlauf: die Leiste folgt der Seite, der Song der verlassenen Seite hält an, Los spielt wieder', async ({ app, page }) => {
  await los(page);
  expect(app.strip()).toEqual(ON_GENERATOR);
  app.strip('Eigener Track'); // as the strip leads to the track page: it stops the song
  await track(page);
  expect(await plays(page), 'on the track page after the strip').toBe(false);
  expect(app.strip()).toEqual(ON_TRACK);

  await page.evaluate(() => history.back());
  await generator(page);
  expect(app.strip(), 'the strip after back to the generator').toEqual(ON_GENERATOR);
  await los(page);

  await page.evaluate(() => history.forward());
  await track(page);
  expect(await plays(page), 'the generator\'s song once the track page shows').toBe(false);
  expect(app.strip()).toEqual(ON_TRACK);

  await page.evaluate(() => history.back());
  await generator(page);
  await expect(page.locator('#go')).toHaveText('Los');
  expect(app.strip()).toEqual(ON_GENERATOR);
  await los(page);
});

test('Maustasten Zurück und Vor, Neuladen: die Leiste folgt, der Song hält an; ein Neuladen ändert nichts am Klang', async ({ app, page }) => {
  await los(page);
  await page.reload();
  await generator(page); // drawn from the answer to the reloaded page's sync
  expect(await plays(page), 'the song after a reload of its page').toBe(true);
  expect(app.strip()).toEqual(ON_GENERATOR);
  app.strip('Eigener Track');
  await track(page);

  await mouse(page, 'back');
  await generator(page);
  expect(app.strip(), 'the strip after the mouse\'s back button').toEqual(ON_GENERATOR);
  await los(page);

  await mouse(page, 'forward');
  await track(page);
  expect(await plays(page), 'the generator\'s song after the mouse\'s forward button').toBe(false);
  expect(app.strip()).toEqual(ON_TRACK);
});

test('Drei Seiten: von jeder zu jeder anderen über die Leiste, Zurück und Vor über alle drei; der Song hält an, wenn die Hörprobe verlassen wird und wenn sie von einer spielenden Seite aus erreicht wird', async ({ app, page }) => {
  test.setTimeout(60_000); // a dozen page changes; under the load of the whole suite it took 30.6 s of the default 30
  // generator (plays) -> audition: the generator's song stops on the audition's page
  await los(page);
  app.strip('Hörprobe');
  await audition(page);
  expect(await plays(page), 'on the audition page, reached from the page that played').toBe(false);
  expect(app.strip()).toEqual(ON_AUDITION);
  await expect(page.locator('#go')).toHaveText('Los');

  // audition (plays) -> track: the audition's song stops
  await auditionLos(page);
  app.strip('Eigener Track');
  await track(page);
  expect(await plays(page), 'on the track page, reached from the audition that played').toBe(false);
  expect(app.strip()).toEqual(ON_TRACK);

  // track -> audition -> generator over the strip, then back and forward over all three
  app.strip('Hörprobe');
  await audition(page);
  expect(app.strip()).toEqual(ON_AUDITION);
  app.strip('Generator');
  await generator(page);
  expect(app.strip()).toEqual(ON_GENERATOR);

  await page.evaluate(() => history.back()); // audition
  await audition(page);
  expect(app.strip(), 'back to the audition').toEqual(ON_AUDITION);
  await auditionLos(page);
  await page.evaluate(() => history.back()); // track
  await track(page);
  expect(await plays(page), 'back from the audition that played').toBe(false);
  expect(app.strip(), 'back to the track page').toEqual(ON_TRACK);
  await page.evaluate(() => history.back()); // audition (first visit)
  await audition(page);
  expect(app.strip()).toEqual(ON_AUDITION);
  await page.evaluate(() => history.back()); // generator (first visit)
  await generator(page);
  expect(app.strip(), 'back to the generator').toEqual(ON_GENERATOR);

  await page.evaluate(() => history.forward()); // audition
  await audition(page);
  await expect(page.locator('#go')).toHaveText('Los');
  await auditionLos(page);
  await page.evaluate(() => history.forward()); // track
  await track(page);
  expect(await plays(page), 'forward from the audition that played').toBe(false);
  expect(app.strip()).toEqual(ON_TRACK);
});

test('Ein Track der eigenen Seite gespielt, dann über die Leiste zur Hörprobe: „Ton anspielen“ klingt, und die Leiste zählt wieder Takte statt Sekunden', async ({ app, page }) => {
  test.setTimeout(90_000); // a song rendered and analysed (the fixture: BTG_NO_CACHE)
  const path = renderSong(app.folder, 4);
  app.strip('Eigener Track');
  await track(page);
  await page.evaluate((p) => window.__JUCE__.backend.emitEvent('btg', { type: 'loadFile', path: p }), path);
  await expect(page.locator('#play')).toBeEnabled({ timeout: 60_000 });
  await page.locator('#play').click();
  await expect.poll(() => plays(page), 'the file plays').toBe(true);
  await expect.poll(() => app.stripText(), 'the strip while the file plays').toMatch(/^Sekunde /);
  app.strip('Hörprobe');
  await audition(page);
  // the loudest report of each layer in the 2 s after the note, once the engine reports silence (as audition.spec.js hears a note)
  await settled(page);
  await expect.poll(async () => Math.max(...Object.values((await fromSession(page, 'engine')).peaks)), { timeout: 10_000 }).toBe(0);
  await page.evaluate(async () => {
    const { on } = await import('./session.js');
    window.__most = {};
    on('engine', (m) => { for (const [k, v] of Object.entries(m.peaks)) window.__most[k] = Math.max(window.__most[k] ?? 0, v); });
  });
  await page.locator('#note-bass').click();
  await page.waitForTimeout(2000);
  const peaks = await page.evaluate(() => window.__most);
  expect.soft(peaks.bass, 'the note of the bass after a played file').toBeGreaterThan(0.005);
  await expect.soft.poll(() => app.stripText(), 'the strip on the audition page').toMatch(/^Takt /);
});

test('Ein `sync` ohne oder mit unbekanntem Namen ist der des Generators: die Leiste führt dann zu den anderen beiden, der Song der Hörprobe hält an', async ({ app, page }) => {
  app.strip('Hörprobe');
  await audition(page);
  await auditionLos(page);
  // an unknown name
  await page.evaluate(async () => (await import('./session.js')).post('sync', { seq: 1, page: 'nonsense' }));
  await settled(page);
  expect(app.strip(), 'the strip after a sync of an unknown name').toEqual(ON_GENERATOR);
  expect(await plays(page), 'the audition\'s song after it').toBe(false);
  // none: the strip shows the audition again (the audition's own sync), then the sync without a name
  await page.reload();
  await audition(page);
  expect(app.strip()).toEqual(ON_AUDITION);
  await page.evaluate(async () => (await import('./session.js')).post('sync', { seq: 1 }));
  await settled(page);
  expect(app.strip(), 'the strip after a sync without a name').toEqual(ON_GENERATOR);
});

test('stripButton drückt nur auf einen Text: false, Zahlen und ein fremder Text werfen und lassen die Seite stehen', async ({ app, page }) => {
  for (const bad of [false, true, 0, 1, 2, {}]) expect(() => app.strip(bad), JSON.stringify(bad)).toThrow(/a button's text or null/);
  expect(() => app.strip('Kein Knopf')).toThrow(/no button/);
  expect(app.strip(), 'read without a press').toEqual(ON_GENERATOR);
  expect(page.url()).toMatch(/\/app\/index\.html$/);
  expect(await plays(page)).toBe(false);
});
