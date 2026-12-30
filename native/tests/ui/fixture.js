// The app under test (Task 33): one app per test, on a storage folder of its own that is new and empty (the web tests' new browser context),
// started as the checks in native/tools start it: muted (BTG_MUTE), on that folder (BTG_STORAGE_DIR; the WebView2 profile with the pages'
// localStorage lies in it too), with the WebView2 debug port (9440 + the worker's index, see debugPort), attached with Playwright over CDP; ended with kill()
// after the browser is closed, the folder removed. Tests import test and expect from here; `page` is the app's generator page, ready.
import { existsSync, mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:net';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test as base, expect, chromium } from '@playwright/test';
import { answerBox, closeWindow, hasKeyboard, shown, startApp, stripButton, stripText, windowArea } from '../../tools/app-window.mjs';

const exe = join(import.meta.dirname, '../../build/app/BackingtrackApp_artefacts/Release/Standalone/Backingtrack Generator.exe');
// The app runs on a Windows desktop of its own (startApp; BTG_SHOW=1 starts the app itself, to watch a test).
// A start takes 1.3 to 2.6 s (160 starts measured: no step over 2 s), and startApp may hold its spawn back behind the other workers' spawns
// (START_GAP_MS apart, app-window.mjs; in a run 158 of 377 starts waited, at most 1.7 s). After this deadline the start fails, naming its step;
// ending the app (at most 10 s) and removing the folder (at most 5 s) still fit in the fixture's 30 s, so the deadline cannot grow. It holds for
// both tries of a start together (below). The second try has room since NO_PAGE_MS is 2 s: with every first try treated as one without a page
// (40 starts, four workers, a quiet machine, 2026-12-09) the first try stood 3.7 to 5.8 s and the second was done 6.1 to 9.0 s after the launch
// began. With the 5 s that stood here before, it was done after 9.0 to 12.4 s: 2.6 s to spare when nothing else ran, and two starts of whole
// runs failed at this deadline with `the browser's pages: []` while other work ran on the machine (whether those were second tries their logs
// no longer say; the deadline's error names a second try from now on). If the 15 s are over when the first try's app is ended, no second try
// is made.
const START_S = 15;
// shortcut: of two apps spawned within about 100 ms of each other on desktops of their own, one now and then stands with its WebView2 running and
// no page at all (`the browser's pages: []`; Task 33g's probe, at START_GAP_MS in app-window.mjs: spawned at once in 20 and 23 of 100 starts,
// 100 ms apart in 2 of 100, 300 ms apart in 0 of 100; never in about 3000 starts on the user's desktop, coincident ones too). startApp keeps
// every two spawns START_GAP_MS apart (the probe then: 1 of 300); not known is why such WebView2 block each other, and whether a WebView2 of
// another program that starts at the same instant does the same. So a first try that has no page NO_PAGE_MS after the attach is still ended
// and the app started once more on the same folder and port, with a line in the log ("the app's start was tried again: …") to count it by; every
// other way a start stands, and every start with BTG_SHOW=1, fails at the deadline as before, upgrade: when it is known what blocks a WebView2
// that starts beside another. A normal start has a page 6 ms after the attach (mean of 88; at most 562 ms) and the app's own page after 161 ms
// (at most 1112 ms); measured again on 120 starts (2026-12-09): a page at most 1 ms after the attach, the app's own at most 218 ms. So 2 s
// without any page is no slow start, and waiting longer only takes the time the second try needs (above).
const NO_PAGE_MS = 2000;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const portOpen = (port) => fetch(`http://127.0.0.1:${port}/json/version`).then(() => true, () => false);
// A test's debug port: 9440 + the worker's index, or the same in a later hundred while another program holds it. Until 2026-12-02 it was a fixed
// 9340 + index: a browser of another project of the user answered on 9341 then, that worker's tests failed at "port … is taken" and two attached to
// that browser before they failed. Asked for each test, so a port taken in the middle of a run costs no test.
const bindable = (port) => new Promise((resolve) => {
  const s = createServer().once('error', () => resolve(false)).listen({ port, host: '127.0.0.1', exclusive: true }, () => s.close(() => resolve(true)));
});
export async function debugPort(index) {
  for (let port = 9440 + index; port < 10040; port += 100) if ((await bindable(port)) && !(await portOpen(port))) return port;
  throw new Error(`no free debug port for worker ${index}: 94${40 + index} to 99${40 + index} in steps of 100 are all taken`);
}
// polled by time, not by frame: a page whose window is hidden draws no frames
const drawn = (page) => page.waitForFunction(() => /\S/.test(document.getElementById('go')?.textContent ?? ''), null, { polling: 50 });

// The app on `folder`, its page attached and ready, within START_S: drawn from the session's answer to its sync, in the language of `locale`
// (WebView2's --lang sets navigator.language, which a page without a stored language takes), at `viewport`, with `reducedMotion`. Once it stands,
// the page is loaded again with every problem recorded from the start of its document (the app loaded it before anything could attach). A start
// that does not finish is not tried again (a hanging start of the app is to be known): the app is ended and the error names the step. The one
// exception: a first try on a desktop of its own whose WebView2 has had no page at all since the attach (NO_PAGE_MS above) is tried once more,
// and says so.
async function launch(options) {
  const fresh = () => ({ app: null, browser: null, page: null, closing: false, step: 'check the app and its port', since: Date.now() });
  let run = fresh();
  let again = ''; // said by the deadline's error: a start that fails in its second try is the retry out of time, not a hanging app
  let timer;
  const deadline = new Promise((_, reject) => {
    timer = setTimeout(() => reject(new Error(`the app's start did not finish within ${START_S} s, at the step: ${run.step}${again}`)), START_S * 1000);
  });
  deadline.catch(() => {}); // it may come while the first try's app is being ended, before the second try races it
  try {
    try {
      await Promise.race([start(run, options, !shown), deadline]);
    } catch (e) {
      if (!e.noPage) throw e;
      const stood = Date.now() - run.since;
      run.step = `end the first try's app, its WebView2 without any page for ${e.noPage} ms after the attach`;
      await quit(run, options.port);
      run = fresh(); // already here: the outer catch would end the first try once more, 5 s for an exit that has come (kill() leaves exitCode null)
      await Promise.race([deadline, null]); // the deadline came while that app was being ended: the start fails with it, no second try
      console.log(`the app's start was tried again: port ${options.port}, the first try stood ${stood} ms, its WebView2 without any page for ${e.noPage} ms after the attach`);
      again = ` (the second try; the first stood ${stood} ms without any page)`;
      await Promise.race([start(run, options, false), deadline]);
    }
    return run;
  } catch (e) {
    // what the browser shows instead, for a start that stood before the app's page was there
    const pages = run.browser?.contexts().flatMap((c) => c.pages()).map((p) => p.url()) ?? null;
    if (pages && !run.page) e.message += `; the browser's pages: ${JSON.stringify(pages)}`;
    await quit(run, options.port);
    throw e;
  } finally {
    clearTimeout(timer);
  }
}

async function start(run, { folder, port, locale, viewport, reducedMotion, refusedNavigations, problems, env = {} }, retry) {
  if (await portOpen(port)) throw new Error(`port ${port} is taken: does an app of an earlier run still run?`);
  if (run.closing) return; // the deadline came meanwhile and quit() found no app to end: none is started after it
  // The app's settings file (the audio device's setup) lies in the test's folder too (settings.spec.js): on the new folder there is none, and the
  // app opens the system's default device.
  // startApp adds what keeps the WebView2 off the network (no host but 127.0.0.1, no proxy, no SmartScreen: on a new profile WebView2 holds its port
  // and folder until about 6.5 s after its start, also after the app was ended).
  // A 2D canvas drawn in software: an accelerated one goes over to software after the test's first reads (toDataURL), and the same drawing
  // then has other pixels; a test that compares pictures of a canvas would compare the two ways of drawing it.
  // One desktop per worker (btg-tests-<port>): with the apps of all workers on one desktop a start without a page came more often (6 in about
  // 1900 starts, against 1 in about 2150 with a desktop each). Such starts come from spawns that coincide (NO_PAGE_MS above), which startApp now
  // keeps apart; whether one desktop for all would do as well with that is not measured.
  const downloads = join(folder, 'downloads');
  mkdirSync(downloads, { recursive: true });
  // "Als Datei" and "Alles sichern": the shell writes the file into this folder of the test, never through its save dialog (BTG_SAVE_DIR)
  mkdirSync(join(folder, 'saved'), { recursive: true });
  run.step = 'wait at the gate of startApp (no two spawns within START_GAP_MS)';
  // BTG_NO_CACHE: a track the app loads is analysed anew, as in a new browser context; without it the analysis would be kept in the test's
  // folder (PluginProcessor.cpp run()) and go with it. corrections.spec.js loads tracks and has each analysed anew
  // a test's env first: it cannot move the fixture's own (the storage onto the user's folder, the sound on); the NAM collection's folder (in the test's
  // folder, never the user's documents) and deleting without the trash are defaults a test may change
  const app = (run.app = await startApp(exe, `btg-tests-${port}`, { stdio: 'ignore', env: { ...process.env, BTG_NAM_DIR: join(folder, 'nam'), BTG_NO_TRASH: '1', ...env, BTG_MUTE: '1', BTG_NO_CACHE: '1', BTG_STORAGE_DIR: folder, BTG_SAVE_DIR: join(folder, 'saved'),
    WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS: `--remote-debugging-port=${port} --lang=${locale} --disable-accelerated-2d-canvas` } }));
  if (run.closing) { app.kill(); return; } // the deadline came during the wait, and quit() found no app to end
  run.step = `attach to the app's WebView2 on port ${port}`;
  while (!run.browser) {
    if (run.closing) return; // the deadline came and quit() ended the app
    if (app.exitCode !== null) throw new Error(`the app ended at its start (exit code ${app.exitCode})`);
    await sleep(100);
    // an attempt that stands (its default waits 30 s) is made again. No page downloads (a file leaves through the shell, Task 35); should one,
    // the file goes into the test's folder, never to the user's Downloads (at every attach Playwright sends Browser.setDownloadBehavior,
    // allowAndName, with artifactsDir as the place), and the test fails (below)
    run.browser = await chromium.connectOverCDP(`http://127.0.0.1:${port}`, { timeout: 3000, artifactsDir: downloads }).catch(() => null);
  }
  run.step = 'find the page of its own (juce.backend)';
  const attached = Date.now();
  while (!run.page) {
    if (run.closing) return;
    const pages = run.browser.contexts().flatMap((c) => c.pages());
    run.page = pages.find((p) => p.url().includes('juce.backend')) ?? null;
    if (run.page) break;
    // No second try once a page was seen: one that came and went is another failure. shortcut: a page is seen at a look only (every 100 ms), one
    // that came and went between two looks is not, upgrade: the context's 'page' event, when a start shows that.
    retry &&= !pages.length;
    if (retry && Date.now() - attached > NO_PAGE_MS) throw Object.assign(new Error('no page'), { noPage: Date.now() - attached });
    await sleep(100);
  }
  const page = run.page;
  // Over a session of the browser, which stays open with it; only once the page is there: a WebView2 without any page has no browser context yet
  // ("Browser context management is not supported", seen once), and that start is to get its second try above.
  // The download place once more, set by the fixture itself (the same as Playwright's at the attach): a Playwright that changed its default would
  // otherwise first show as a file in the user's Downloads.
  // The clipboard is the user's (the tests' desktops share it): the browser refuses the page's writes ("Kopieren"; the page then marks the text in
  // its field). shortcut: the page's branch of a copy that succeeds (ui.profileCopied) never runs in the tests, upgrade: when the tests get a
  // clipboard of their own (a window station of their own, or a stand-in for navigator.clipboard)
  run.step = 'set the download place, deny writes to the clipboard';
  const cdp = await run.browser.newBrowserCDPSession();
  await cdp.send('Browser.setDownloadBehavior', { behavior: 'allowAndName', downloadPath: downloads });
  await cdp.send('Browser.setPermission', { permission: { name: 'clipboard-write' }, setting: 'denied' });
  run.step = 'the first drawing of the page';
  await drawn(page);
  run.step = 'the fonts of the first load';
  await page.evaluate(() => document.fonts.ready); // nothing of the first load is under way when it loads again
  page.on('console', (m) => { if (!run.closing && m.type() === 'error') problems.push(`console: ${m.text()}`); });
  page.on('pageerror', (e) => { if (!run.closing) problems.push(`pageerror: ${e.message}`); });
  page.on('download', (d) => problems.push(`a download: ${d.suggestedFilename()}`));
  // shortcut: the fixture's own reload is aborted now and then (about 1 start in 500, 6 ms after it was asked for; apart from a test's own reload,
  // which page.reload below treats alike, it is the only navigation asked for, and a whole new document with the init script loads all the same);
  // who aborts it is not known: an aborted navigation belongs to no
  // document, so a navigation that fails while the reload stands is not counted, every problem of the document that then loads is, upgrade: when
  // the cause is found. Any other failed navigation names the step and the time.
  const reloading = () => run.step === 'load the page again' || run.step === 'the drawing after the new load';
  page.on('requestfailed', (r) => {
    if (run.closing || (r.isNavigationRequest() && reloading())) return;
    // refusedNavigations (credits.spec.js only): a navigation away from the app's pages fails by design there, the shell refuses it
    // (PluginEditor.cpp Browser) and the spec asserts it; in every other spec such a failure is a problem
    if (refusedNavigations && r.isNavigationRequest() && !r.url().startsWith('https://juce.backend/')) return;
    const where = r.isNavigationRequest() ? ` [a navigation, ${Date.now() - run.since} ms after the app's start, at the step: ${run.step}]` : ` [step: ${run.step}]`;
    problems.push(`request failed: ${r.url()} ${r.failure()?.errorText ?? ''}${where}`);
  });
  // the pictures of TONE3000 (the recommended amps' cards): a blank one, so that a test stays off the network (no host but 127.0.0.1 resolves)
  await page.route('https://assets.tone3000.com/**', (r) => r.fulfill({ status: 200, contentType: 'image/svg+xml', body: '<svg xmlns="http://www.w3.org/2000/svg" width="1" height="1"/>' }));
  run.step = 'reduced motion, the viewport, the init script';
  if (reducedMotion) await page.emulateMedia({ reducedMotion });
  if (viewport) await page.setViewportSize(viewport);
  // for answered() and settled(): the number of the page's last action, of the last answer, whether its profiles are due, the display's ticks
  // since the last answer, the engine's reports in all; for the reload below: whether a key press has reached the document
  await page.addInitScript(() => {
    const backend = window.__JUCE__.backend;
    const btg = (window.__btg = { sent: 0, answered: 0, profilesDue: false, ticks: 0, reports: 0, keyed: false });
    addEventListener('keydown', () => { btg.keyed = true; }, { capture: true, once: true });
    const emit = backend.emitEvent.bind(backend);
    backend.emitEvent = (name, data) => { if (data?.type === 'action') btg.sent = data.seq; return emit(name, data); };
    backend.addEventListener('state', (m) => {
      if (typeof m.seq === 'number' && m.seq > btg.answered) btg.answered = m.seq;
      if (m.change?.profiles) btg.profilesDue = true;
      btg.ticks = 0;
    });
    backend.addEventListener('profiles', () => { btg.profilesDue = false; });
    backend.addEventListener('engine', () => { btg.ticks++; btg.reports++; });
  });
  // every reload of the page, this one and a test's own, within the tolerance above for the aborted reload, then the drawing and the fonts (the
  // layout may still move until they are there)
  const reload = page.reload.bind(page);
  page.reload = async (...args) => {
    run.step = 'load the page again';
    const response = await reload(...args);
    run.step = 'the drawing after the new load';
    await drawn(page);
    run.step = 'the fonts after the new load';
    await page.evaluate(() => document.fonts.ready);
    // Input sent over the debug port before the new document has drawn a frame is dropped, key presses and raw mouse clicks alike (Task 33h:
    // after the fixture's reload in about 1 start in 4, for at most 48 ms in 400 starts; a press is then acked without reaching the page,
    // the text of a fill does arrive; never after a later reload; a locator's click waits for frames first and never met it). So the page is
    // handed over once a Shift, pressed as the tests press keys (one every 2 to 3 ms), has reached it: 12 ms more per start on average.
    // Shift types nothing, starts no default action, no handler of the pages takes it, and the user activation it might give the page has
    // already (Playwright evaluates with a user gesture); for :focus-visible it counts as a key press, which a page nobody touched shows
    // alike (a focus by script gets the ring), and a click on a control resets it. shortcut: why WebView2 drops the input is not known (it fits
    // Chromium's paint holding, which keeps the old picture until the reloaded document paints), upgrade: when it is, wait for that instead.
    run.step = 'a key press reaches the page';
    do await page.keyboard.press('Shift'); while (!(await page.evaluate(() => window.__btg.keyed)));
    run.step = 'the test';
    return response;
  };
  await page.reload();
  if (viewport) expect(await page.evaluate(() => [innerWidth, innerHeight]), 'the viewport in the WebView').toEqual([viewport.width, viewport.height]);
}

async function quit(run, port) {
  run.closing = true;
  await run.browser?.close().catch(() => {});
  if (run.app && run.app.exitCode === null) {
    const gone = new Promise((r) => { run.app.once('exit', r); setTimeout(r, 5000); });
    run.app.kill();
    await gone;
  }
  // the app's WebView2 may hold the debug port a moment longer: the next app could not open it
  for (let i = 0; i < 50 && (await portOpen(port)); i++) await sleep(100);
}

// WebView2 still tidies its profile a moment after its port is free; rmSync then can end without an error and remove nothing: again until gone
async function remove(folder) {
  for (let i = 0; ; i++) {
    try { rmSync(folder, { recursive: true, force: true }); } catch { /* an entry is still held: once more */ }
    if (!existsSync(folder)) return;
    if (i === 50) throw new Error(`the test's storage folder ${folder} could not be removed within 5 s`);
    await sleep(100);
  }
}

export const test = base.extend({
  // { page, folder, saved, restart(files, env), strip(press), stripText() }: saved is the folder the shell saves files into (BTG_SAVE_DIR); restart ends the
  // app, writes `files` ({ name: text }) into its storage folder and starts it again on the folder, with `env` added to its environment (BTG_PACKS_DIR: a packs folder of the test's); it gives the new page. strip gives the
  // texts of the two buttons in the app's strip (JUCE components, not the page's; each leads to a page that does not show) and with `press` (the text of
  // one) presses it (stripButton in app-window.mjs); stripText gives the strip's text after the language box (stripText there). Console
  // errors, page errors and failed requests of every page fail the test.
  // refusedNavigations: a failed navigation outside the app's pages is not a problem (credits.spec.js: the shell's refusals it tests)
  refusedNavigations: [false, { option: true }],
  app: [async ({ locale, viewport, reducedMotion, refusedNavigations }, use, testInfo) => {
    const folder = mkdtempSync(join(tmpdir(), 'btg-ui-test-'));
    // the style's automatic choice off (amps and synth: nam.json settings.auto): about every third start would roll a synth bass (Funk) and change the
    // bass module under the tests; a test that wants it switches it on
    writeFileSync(join(folder, 'nam.json'), JSON.stringify({ profiles: [], settings: { auto: false } }));
    const port = await debugPort(testInfo.parallelIndex);
    const problems = [];
    const options = { folder, port, locale: locale ?? 'de-DE', viewport, reducedMotion, refusedNavigations, problems };
    let run = null;
    let seed = null; // the start variant the shell rolled (state.track.seed): a failed test names it, so that it can be reproduced
    const seedOf = (page) => page.evaluate(async () => (await import('./session.js')).session.state?.track.seed ?? null).catch(() => null);
    try {
      run = await launch(options);
      seed = await seedOf(run.page);
      await use({
        page: run.page,
        folder,
        port,
        saved: join(folder, 'saved'),
        async restart(files = {}, env = {}) {
          await quit(run, port);
          run = null;
          for (const [name, text] of Object.entries(files)) writeFileSync(join(folder, name), text);
          run = await launch({ ...options, env });
          seed = await seedOf(run.page);
          return run.page;
        },
        async close(answer = null) { // as the user closes it, with its settings written; restart starts it again; answer: the button of the box that asks back
          run.closing = true;
          const gone = new Promise((r) => { run.app.once('exit', r); });
          closeWindow(run.app);
          if (answer !== null) answerBox(run.app, answer);
          await gone;
        },
        askToClose(answer) { // the app asks back, and lives on
          closeWindow(run.app);
          answerBox(run.app, answer);
        },
        hasKeyboard: () => hasKeyboard(run.app),
        windowArea: () => windowArea(run.app),
        strip: (press = null) => stripButton(run.app, press),
        stripText: () => stripText(run.app),
      });
    } finally {
      if (testInfo.status !== testInfo.expectedStatus) {
        testInfo.annotations.push({ type: 'start variant', description: String(seed) });
        console.log(`${testInfo.title}: the start variant was ${seed}`);
      }
      if (run) await quit(run, port);
      await remove(folder);
    }
    expect(problems).toEqual([]);
  }, { timeout: 30_000 }], // the app's start and end, apart from the test's own time
  page: async ({ app }, use) => use(app.page),
});

export { expect };

/** What the page draws from: `tables`, `state`, `derived` or `position` of the session, as the page last got it (native/app/ui/session.js). */
export const fromSession = (page, name) => page.evaluate(async (n) => (await import('./session.js')).session[n], name);

/** The page shows the answers to every action it sent, as the web's page does at once: each is answered (the state names the action), the
 *  profiles of an answer that changed them came, and the display ticked twice since (the shell's engine report, 30 times a second; the position
 *  the session gives after the answer, from which the page draws the progression, the bar and the fretboard, comes at its first free tick).
 *  shortcut: two ticks hold only if at most one tick finds the session's lock taken (by a job of the shell itself, rememberSession at a restart
 *  while playing), upgrade: when a test reads the position right after such a restart, wait for the position that belongs to the answer. */
export const answered = (page) => page.waitForFunction(() => { const b = window.__btg; return b.answered >= b.sent && !b.profilesDue && b.ticks >= 2; },
  null, { polling: 50 });

/** The shell has done everything the page sent before, and the engine has reported twice since: an export goes into the shell's one queue behind
 *  the page's actions, stops and starts and is answered after them, after their engine calls and restarts too (native/PROTOKOLL.md section 7);
 *  a stop or a start they caused is in the reports after it. The export of key '' is empty and nobody on the page waits for it. */
export const settled = (page) => page.evaluate(async () => {
  const backend = window.__JUCE__.backend;
  const name = `settled ${performance.now()}`;
  const done = new Promise((resolve) => backend.addEventListener('export', (m) => { if (m.name === name) resolve(); }));
  backend.emitEvent('btg', { type: 'export', key: '', name });
  await Promise.race([done, new Promise((_, reject) => setTimeout(() => reject(new Error('settled: the shell did not answer within 10 s')), 10_000))]);
  const from = window.__btg.reports;
  while (window.__btg.reports < from + 2) await new Promise((r) => setTimeout(r, 20));
});

/** The language chosen as the app's strip chooses it (the page's own keys are hidden in the app): the shell's event `language`. */
export const chooseLanguage = (page, lang) => page.evaluate((l) => window.__JUCE__.backend.emitByBackend('language', JSON.stringify(l)), lang);
