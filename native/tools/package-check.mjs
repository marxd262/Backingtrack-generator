// Checks that the program's folder runs on its own, without the repository (Task 34), in one step (after native/build.ps1 with the app):
//   node native/tools/package-check.mjs
// It copies the folder of the built program (native/build/app/BackingtrackApp_artefacts/Release/Standalone, with the ui/, samples/ and models/ the
// build put beside it) to a folder of its own in the temp directory and marks the copy: its generator page gets a meta tag, a licence text of its
// packs a line, and one of the software of others in its pages' folder (ui/licenses, Task 35b) too. Then page-check.mjs runs against the copy (0 problems). Then it removes a pack of the start choice from the copy (bass-finger, which
// stays in the repository) and starts the copy once more, unseen and muted, on a storage folder of its own, with neither BTG_UI_DIR nor BTG_PACKS_DIR
// (startApp would otherwise give it the repository's pages): the page that runs carries the mark, the shell reports the removed pack as not loading
// and the drums' pack as ready, and the two licence texts it serves carry the mark. The beat model beside the program is the repository's, byte for
// byte; the copy's app analyses a rendered song with it, then, the model removed from the copy, without it: a second kept analysis under the key of
// an analysis without the model shows that it read neither the copy's model (gone) nor the repository's. The repository is not renamed or moved (the
// user's editor and his worktrees hang on it): the marks show from where the copy reads. The copy's folder has characters outside ASCII and
// Windows-1252 in its name.
// The copy's imports are read as well (imports-check.mjs): nothing of a compiler's runtime may come from the machine.
// The page check has PAGE_CHECK_S; the folder is removed at the end, also after a failure; the exit code is 1 when a claim fails.
import { spawnSync } from 'node:child_process';
import { appendFileSync, cpSync, existsSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { chromium } from '@playwright/test';
import { startApp } from './app-window.mjs';
import { checkImports } from './imports-check.mjs';
import { renderSong } from './render-song.mjs';

const repo = join(import.meta.dirname, '../..');
const program = join(repo, 'native/build/app/BackingtrackApp_artefacts/Release/Standalone');
const PORT = 9335;
const PAGE_CHECK_S = 600;
const PACK = 'bass-finger', LICENCE = 'LICENSE-drums-naked.md', SOFTWARE_LICENCE = 'licenses/JUCE.txt';
const mark = `package-check ${process.pid} ${Date.now()}`;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const portOpen = () => fetch(`http://127.0.0.1:${PORT}/json/version`).then(() => true, () => false);
// the environment of the copy's apps: no folder named for its pages or packs (BTG_UI_DIR empty: startApp then gives it none); its analyses kept
const env = { ...process.env, BTG_UI_DIR: '' };
delete env.BTG_PACKS_DIR;
delete env.BTG_NO_CACHE;

let failed = 0;
const claim = (name, ok, detail) => {
  if (!ok) failed++;
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : `: ${detail}`}`);
};

if (!existsSync(join(program, 'ui')) || !existsSync(join(program, 'samples'))) throw new Error(`no ui/ and samples/ beside the program in ${program}: build it first (native/build.ps1)`);
// characters outside ASCII and outside Windows-1252 in the folder's name: the app at a path as a user's folder may have it
const work = mkdtempSync(join(tmpdir(), 'btg-package-check-ö-ž-日-'));
console.log(`the copy's folder: ${work}`);
const copy = join(work, 'Standalone'), exe = join(copy, 'Backingtrack Generator.exe');
const songs = mkdtempSync(join(tmpdir(), 'btg-package-check-song-'));
let app = null, browser = null;
try {
  cpSync(program, copy, { recursive: true });
  const index = join(copy, 'ui/index.html');
  writeFileSync(index, readFileSync(index, 'utf8').replace('<head>', `<head><meta name="btg-mark" content="${mark}">`));
  appendFileSync(join(copy, 'samples', LICENCE), `\n${mark}\n`);
  appendFileSync(join(copy, 'ui', SOFTWARE_LICENCE), `\n${mark}\n`);
  const model = join(copy, 'models/beat_this.onnx'), repositoryModel = join(repo, 'native/models/beat_this.onnx');
  claim('the copy holds the beat model (models/beat_this.onnx), byte for byte the repository\'s', existsSync(model) && existsSync(repositoryModel) && readFileSync(model).equals(readFileSync(repositoryModel)),
    !existsSync(repositoryModel) ? 'the repository has none (node native/tools/get-models.mjs)' : existsSync(model) ? 'it differs' : 'it is missing');

  // Task 34d: what the copy imports is in the copy or in Windows itself (the copy is what is judged)
  const { problems: needs } = checkImports(copy);
  claim('the copy needs no compiler runtime from the machine (imports-check.mjs)', needs.length === 0, needs.map((p) => `${p.import} (${p.file})`).join(', '));

  // page-check.mjs prints its result (JSON) and nothing else
  console.log('page-check.mjs against the copy ...');
  // it took 131 s; ended by the limit, its app ends with it (the runner's job, app-window.mjs). shortcut: a page check ended so leaves its own
  // storage folder (btg-page-check-*) in the temp directory, upgrade: when the limit is seen to hit
  const checked = spawnSync(process.execPath, [join(import.meta.dirname, 'page-check.mjs'), '5', exe], { env, encoding: 'utf8', maxBuffer: 1 << 30, timeout: PAGE_CHECK_S * 1000 });
  let problems;
  try { problems = JSON.parse(checked.stdout).problems; } catch { problems = null; }
  claim('page-check.mjs runs against the copy with 0 problems', checked.status === 0 && problems?.length === 0,
    checked.error?.code === 'ETIMEDOUT' ? `it did not end within ${PAGE_CHECK_S} s and was ended`
      : `exit code ${checked.status}, problems ${JSON.stringify(problems)} ${checked.stderr ?? ''}`.trim());

  for (const file of [`${PACK}.json`, `${PACK}.pcm`]) rmSync(join(copy, 'samples', file));
  const storage = join(work, 'storage');
  mkdirSync(storage);
  app = await startApp(exe, `btg-tools-${PORT}`, { env: { ...env, BTG_MUTE: '1', BTG_STORAGE_DIR: storage, WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS: `--remote-debugging-port=${PORT}` }, stdio: 'ignore' });
  for (let i = 0; !browser && i < 40; i++) {
    await sleep(500);
    browser = await chromium.connectOverCDP(`http://127.0.0.1:${PORT}`, { timeout: 3000 }).catch(() => null); // every wait of this part is bounded
  }
  if (!browser) throw new Error('the WebView2 debug port did not open');
  let page;
  for (let i = 0; !page && i < 40; i++) {
    page = browser.contexts().flatMap((c) => c.pages()).find((p) => p.url().includes('juce.backend'));
    if (!page) await sleep(250);
  }
  if (!page) throw new Error('no page from the resource provider');
  await page.waitForLoadState('load');
  const shown = await page.evaluate(async ([licence, software]) => {
    const { session } = await import('./session.js');
    const told = () => session.voices && ['bass', 'drums'].every((l) => session.voices[l] && session.voices[l] !== 'silent');
    for (let i = 0; i < 300 && !told(); i++) await new Promise((r) => setTimeout(r, 50));
    const text = (url) => fetch(url).then((r) => r.text(), (e) => `not served: ${e.message}`);
    return { url: location.href, mark: document.querySelector('meta[name="btg-mark"]')?.content ?? null, voices: session.voices,
      licence: await text(`/samples/${licence}`), software: await text(software) };
  }, [LICENCE, SOFTWARE_LICENCE]);
  claim('the page that runs is the copy\'s (it carries the mark)', shown.url.includes('/app/index.html') && shown.mark === mark, `${shown.url}, mark ${JSON.stringify(shown.mark)}`);
  claim(`the removed pack ${PACK} is reported as not loading, while it lies in the repository`,
    shown.voices?.bass?.startsWith('error') && shown.voices.bass.includes(PACK) && existsSync(join(repo, 'native/assets/samples', `${PACK}.json`)), `bass: ${JSON.stringify(shown.voices?.bass)}`);
  claim('another pack (the drums\') loads', shown.voices?.drums === 'ready', `drums: ${JSON.stringify(shown.voices?.drums)}`);
  claim(`the licence text ${LICENCE} is served from the copy (it carries the mark)`, shown.licence.includes(mark), shown.licence.slice(-120));
  claim(`the licence text ${SOFTWARE_LICENCE} of the software of others is served from the copy's pages (it carries the mark)`, shown.software.includes(mark), shown.software.slice(-120));

  const song = renderSong(songs, 4); // not in the copy's folder: btg_render takes its file arguments in the system's code page, which has no 日
  const analysed = () => page.evaluate((path) => new Promise((resolve, reject) => {
    window.__JUCE__.backend.addEventListener('analysis', () => resolve());
    window.__JUCE__.backend.emitEvent('btg', { type: 'loadFile', path });
    setTimeout(() => reject(new Error('no analysis within 60 s')), 60_000);
  }), song);
  const kept = () => (existsSync(join(storage, 'analysis')) ? readdirSync(join(storage, 'analysis')) : []);
  await analysed();
  const withModel = kept();
  rmSync(model);
  await analysed();
  claim('with the model removed from the copy, the copy\'s analysis is made without it (kept under a key of its own), the repository\'s not read',
    withModel.length === 1 && kept().length === 2, `kept with the model ${JSON.stringify(withModel)}, after its removal ${JSON.stringify(kept())}`);
} catch (error) {
  claim('the check ran to its end', false, error.message.split('\n')[0]);
} finally {
  await browser?.close().catch(() => {});
  if (app && app.exitCode === null) {
    const gone = new Promise((r) => { app.once('exit', r); setTimeout(r, 5000); });
    app.kill();
    await gone;
  }
  for (let i = 0; i < 40 && (await portOpen()); i++) await sleep(250);
  // the storage holds the app's WebView2 profile, which its browser may hold a moment after the app ended
  for (const folder of [work, songs]) {
    try { rmSync(folder, { recursive: true, force: true, maxRetries: 20, retryDelay: 250 }); } catch (error) { console.error(`package-check: could not remove ${folder}: ${error.message}`); failed++; }
  }
}
console.log(failed ? `package-check: ${failed} failed` : 'package-check: every claim holds');
process.exitCode = failed ? 1 : 0;
