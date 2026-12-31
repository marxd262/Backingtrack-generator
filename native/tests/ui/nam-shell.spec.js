// Die Hülle und die NAM-Sammlung jenseits des Managers (Entwurf docs/superpowers/specs/2026-12-18-nam-manager-v2-design.md): die Klangprobe eines Profils
// (Nachricht `probe`, wie die Vorschau der Akkordauswahl: sie hält einen Song an, `stop` beendet sie, danach spielt „Los“ den Song) und die Tags eines
// neuen Profils (von TONE3000 aus den Tags des Tones, sonst aus dem Namen).
import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { test, expect, answered, fromSession } from './fixture.js';
import { openSetup } from './style-helpers.js';

test.use({ locale: 'de-DE' });

const examples = join(import.meta.dirname, '../../build/_deps/nam-src/example_models');
const a2 = readFileSync(join(examples, 'A2.nam'), 'utf8');
const ask = (page, type, fields) => page.evaluate(([t, f]) => import('./nam-library.js').then((m) => m.namAsk(t, f)), [type, fields]);
const tagsOf = async (page, name) => (await fromSession(page, 'derived')).nam.find((e) => e.name === name)?.tags;

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
});

test('Ein neues Profil bekommt Tags aus seinem Namen', async ({ page }) => {
  await ask(page, 'namAdd', { text: a2, name: 'Mesa High Gain', group: '' });
  await expect.poll(() => tagsOf(page, 'Mesa High Gain')).toEqual(['highgain']);
});

test('TONE3000: das Profil bekommt die Tags des Tones', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock(a2);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await page.setViewportSize({ width: 1280, height: 900 });
    await openSetup(page);
    await page.locator('#amp-chip-chords').click();
    await page.locator('#amp-chords-t3k').click();
    await page.locator('#t3k-splash .t3k-go').click();
    await expect.poll(() => tagsOf(page, 'Testamp Crunch'), { timeout: 20_000 }).toEqual(['clean', 'crunch']);
  } finally {
    await mock.close();
  }
});

test('TONE3000: eine Adresse, die kein https ist, kommt nicht in die Seite (die Adresse von TONE3000 selbst statt dessen)', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock(a2, 'badUrl');
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await page.setViewportSize({ width: 1280, height: 900 });
    await openSetup(page);
    await page.locator('#amp-chip-chords').click();
    await page.locator('#amp-chords-t3k').click();
    await page.locator('#t3k-splash .t3k-go').click();
    await expect.poll(async () => (await fromSession(page, 'derived')).nam[0]?.origin?.url, { timeout: 20_000 }).toBe(`${mock.base}/tones/42`);
  } finally {
    await mock.close();
  }
});

// das Fenster von TONE3000 aus dem Manager bleibt offen (Entwurf 2026-12-19-nam-empfehlungen-design.md): nach einer Wahl zeigt es wieder die Auswahl;
// ein bestimmter Ton (die empfohlenen Amps) kommt über load_tone mit architecture=2; zwei kurz nacheinander kommen beide an; aus dem Amp-Fenster bleibt
// es bei einer Wahl
test('TONE3000 aus dem Manager bleibt offen; load_tone lädt bestimmte Töne, auch zwei kurz nacheinander; aus dem Amp-Fenster eine Wahl', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const ex = (n) => readFileSync(join(examples, n), 'utf8');
  const mock = await startMock(a2, 'ok', { 7: ex('wavenet.nam'), 8: ex('lstm.nam') }, 1);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await page.setViewportSize({ width: 1280, height: 900 });
    const t3k = (fields) => page.evaluate((f) => import('./session.js').then((m) => m.post('tone3000', f)), fields);
    const pickers = () => mock.log.filter((l) => l.startsWith('authorize select_tone')).length;
    // die längste Pause zwischen zwei Meldungen der Engine (30 je Sekunde): so lange stand das Fenster, während der große Amp (665 KB) zur Seite ging
    await page.evaluate(() => import('./session.js').then(({ on }) => {
      let last = performance.now();
      window.__still = 0;
      on('engine', () => { const now = performance.now(); window.__still = Math.max(window.__still, now - last); last = now; });
    }));
    await t3k({ group: 'Clean' });
    await expect.poll(() => existsSync(join(app.folder, 'nam', 'Clean', 'Testamp Crunch.nam')), { timeout: 20_000 }).toBe(true);
    await answered(page);
    expect(await page.evaluate(() => window.__still)).toBeLessThan(3000);
    await expect.poll(pickers).toBe(2); // die Auswahl kam ein zweites Mal: das Fenster ist offen
    await t3k({ toneId: '7', group: 'Drive' });
    await t3k({ toneId: '8', group: 'Drive' });
    await expect.poll(() => existsSync(join(app.folder, 'nam', 'Drive', 'Testamp 7.nam')) && existsSync(join(app.folder, 'nam', 'Drive', 'Testamp 8.nam')), { timeout: 20_000 }).toBe(true);
    expect(mock.log).toContain('authorize load_tone tone_id=7 architecture=2');
  } finally {
    await mock.close();
  }
  const once = await startMock(a2, 'ok', {}, 5);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: once.base });
    await page.setViewportSize({ width: 1280, height: 900 });
    await page.evaluate(() => import('./session.js').then((m) => m.post('tone3000', { layer: 'chords' })));
    // derselbe Amp liegt schon in Clean (gleicher Inhalt): gewählt wird er trotzdem
    await expect.poll(async () => (await fromSession(page, 'state')).amps.chords.nam, { timeout: 20_000 }).toMatch(/^\d+$/);
    await page.waitForTimeout(1000);
    expect(once.log.filter((l) => l.startsWith('authorize select_tone'))).toHaveLength(1); // aus dem Amp-Fenster: eine Wahl, dann zu
  } finally {
    await once.close();
  }
});

test('TONE3000: ein Amp kommt an, auch wenn die Auswahl im Fenster noch lädt (die Fehlerseite von JUCE bräche seine Anfrage ab)', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock(a2, 'slowPicker', { 7: readFileSync(join(examples, 'lstm.nam'), 'utf8') }, 0);
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    const t3k = (fields) => page.evaluate((f) => import('./session.js').then((m) => m.post('tone3000', f)), fields);
    await t3k({ group: 'Clean' });
    await expect.poll(() => mock.log.includes('authorize select_tone'), { timeout: 20_000 }).toBe(true);
    await t3k({ toneId: '7', group: 'Drive' });
    await expect.poll(() => existsSync(join(app.folder, 'nam', 'Drive', 'Testamp 7.nam')), { timeout: 10_000 }).toBe(true);
  } finally {
    await mock.close();
  }
});

test('Die Klangprobe spielt das Profil auf den Akkorden, hält einen Song an; stop beendet sie, danach spielt Los den Song', async ({ page }) => {
  await ask(page, 'namAdd', { text: a2, name: 'A2', group: '' });
  await expect.poll(async () => (await fromSession(page, 'derived')).nam.length).toBe(1);
  const id = (await fromSession(page, 'derived')).nam[0].id;
  const engine = () => fromSession(page, 'engine');
  // die lautesten Meldungen je Schicht, solange gemessen wird
  await page.evaluate(async () => {
    const { on } = await import('./session.js');
    window.__most = {};
    on('engine', (m) => { if (window.__most) for (const [k, v] of Object.entries(m.peaks)) window.__most[k] = Math.max(window.__most[k] ?? 0, v); });
  });
  await openSetup(page);
  await page.locator('#play-go').click();
  await expect.poll(async () => (await engine()).playing).toBe(true);
  await answered(page);
  await page.evaluate(async (i) => (await import('./session.js')).post('probe', { json: JSON.stringify({ id: i }), seq: 9001 }), id);
  await page.waitForTimeout(2500);
  const most = await page.evaluate(() => window.__most);
  expect(most.chords).toBeGreaterThan(0.01);
  expect((await engine()).playing).toBe(true);
  // nur die Probe klingt: der Song hält an (seine Trommeln schweigen in der Probe)
  await page.evaluate(() => { window.__most = {}; });
  await page.waitForTimeout(700);
  expect((await page.evaluate(() => window.__most)).drums ?? 0).toBe(0);
  await page.evaluate(async () => (await import('./session.js')).post('stop', {}));
  await expect.poll(async () => (await engine()).playing).toBe(false);
  await page.locator('#play-go').click();
  await expect.poll(async () => (await engine()).playing).toBe(true);
  await page.evaluate(() => { window.__most = {}; });
  // der Song klingt wieder (welche Schicht, hängt vom gewürfelten Song ab: nicht jeder beginnt mit Trommeln)
  await expect.poll(async () => Math.max(0, ...Object.values(await page.evaluate(() => window.__most))), { timeout: 5_000 }).toBeGreaterThan(0.01);
});
