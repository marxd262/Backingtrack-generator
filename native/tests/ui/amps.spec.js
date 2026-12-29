// Amp je Schicht (amp-panel.js; PROTOKOLL.md Abschnitte 3 und 4): oben links in den Modulen von Akkorden, Lead und Bass eine Anzeige, die ein
// Fenster mit Wähler und den Knöpfen Gain und Ton öffnet, beim Bass dazu Mix; die Module bleiben so hoch wie die anderen (layout.spec.js). Der Stil schlägt die Amps vor, die Wahl geht als Aktion an die Sitzung und als Feinwert amp/<Schicht> an den Player;
// bei einer Stimme ohne Amp (Orgel) ist alles gesperrt. Wie der Amp klingt, prüft btg_engine_tests (Abschnitt amp).
import { copyFileSync, existsSync, mkdirSync, readFileSync, renameSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { test, expect, answered, chooseLanguage, fromSession } from './fixture.js';
import { chooseStyle, openSetup } from './style-helpers.js';

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await openSetup(page);
});

const amps = async (page) => (await fromSession(page, 'state')).amps;
const choose = async (page, layer, value) => { await page.locator(`#voice-${layer}`).selectOption(value); await answered(page); };
// das Fenster des Amps einer Schicht öffnen (ein anderes schließt sich dabei)
const open = async (page, layer) => { await page.locator(`#amp-chip-${layer}`).click(); await expect(page.locator(`#amp-pop-${layer}`)).toBeVisible(); };

test('Akkorde, Lead und Bass haben eine Amp-Anzeige, die ihr Fenster öffnet; der Start (Funk) schlägt JC-120 und Clean vor, beim Bass keinen', async ({ page }) => {
  await expect(page.locator('#amp-chip-chords')).toHaveText('Amp Clean (JC-120)');
  // der Lead spielt am Start die Flöte: kein Amp; mit der Lead-Gitarre der vorgeschlagene
  await expect(page.locator('#amp-chip-lead')).toHaveText('Amp –');
  await expect(page.locator('#amp-chip-lead')).toBeDisabled();
  await choose(page, 'lead', 'sample/guitar');
  await expect(page.locator('#amp-chip-lead')).toHaveText('Amp Clean (Twin)');
  await expect(page.locator('#amp-chip-bass')).toHaveText('Amp Aus');
  for (const layer of ['drums', 'pad', 'percussion']) await expect(page.locator(`.instrument[data-layer="${layer}"] [id^="amp-chip-"]`)).toHaveCount(0);
  await open(page, 'chords');
  await expect(page.locator('label[for="amp-chords"]')).toHaveText('Amp');
  await expect(page.locator('#amp-chords option')).toHaveText(['Aus', 'Clean (Twin)', 'Clean (JC-120)', 'Warm', 'Chime', 'Crunch', 'Drive', 'High Gain', 'Metal', 'Fuzz']);
  await expect(page.locator('#amp-bass option')).toHaveText(['Aus', 'Warm', 'Growl', 'Drive']);
  await expect(page.locator('#amp-chords')).toHaveValue('cleanjc');
  await expect(page.locator('#amp-lead')).toHaveValue('clean');
  await expect(page.locator('#amp-bass')).toHaveValue('off');
  // Knöpfe: Gain und Ton, beim Bass auch Mix; ohne Amp gesperrt
  await expect(page.locator('#amp-chords-mix')).toHaveCount(0);
  await expect(page.locator('#amp-chords-gain')).toBeEnabled();
  await expect(page.locator('#amp-chords-gain')).toHaveValue('50');
  await open(page, 'bass');
  await expect(page.locator('#amp-bass-mix')).toBeDisabled();
});

test('Wähler und Knöpfe gehen an die Sitzung und als Feinwert an den Player; ein Stilwechsel setzt die Amps des Stils', async ({ page }) => {
  await open(page, 'chords');
  await page.locator('#amp-chords').selectOption('crunch');
  await answered(page);
  expect((await amps(page)).chords.preset).toBe('crunch');
  await page.locator('#amp-chords-gain').fill('75');
  await answered(page);
  await page.locator('#amp-chords-tone').fill('25');
  await answered(page);
  expect((await amps(page)).chords).toEqual({ preset: 'crunch', gain: 0.75, tone: 0.25, auto: false }); // von Hand gewählt
  await expect(page.locator('#amp-chords-gain')).toHaveAttribute('aria-valuetext', '12 dB');
  await expect(page.locator('#amp-chip-chords')).toHaveText('Amp Crunch');
  await open(page, 'bass');
  await page.locator('#amp-bass').selectOption('bassgrowl');
  await answered(page);
  await expect(page.locator('#amp-bass-mix')).toBeEnabled();
  await page.locator('#amp-bass-mix').fill('80');
  await answered(page);
  expect((await amps(page)).bass).toEqual({ preset: 'bassgrowl', gain: 0.5, tone: 0.5, mix: 0.8, auto: false });
  // ein anderer Stil schlägt seine Amps vor
  await page.keyboard.press('Escape');
  await chooseStyle(page, 'hardrock');
  await expect(page.locator('#amp-chip-chords')).toHaveText('Amp High Gain');
  await expect(page.locator('#amp-chip-bass')).toHaveText('Amp Drive');
  expect((await amps(page)).chords).toEqual({ preset: 'highgain', gain: 0.5, tone: 0.5 });
});

test('Eine Stimme ohne Amp (Orgel) sperrt die Anzeige; zurück auf der Gitarre gilt die Wahl wieder', async ({ page }) => {
  await choose(page, 'chords', 'organ/jazz');
  await expect(page.locator('#amp-chip-chords')).toBeDisabled();
  await expect(page.locator('#amp-chip-chords')).toHaveText('Amp –');
  await expect(page.locator('#amp-chip-chords')).toHaveAttribute('title', 'Für diese Stimme gibt es keinen Amp.');
  await choose(page, 'chords', 'sample/guitar');
  await expect(page.locator('#amp-chip-chords')).toBeEnabled();
  await expect(page.locator('#amp-chip-chords')).toHaveText('Amp Clean (JC-120)');
});

// NAM-Profile (amp-panel.js; PROTOKOLL.md addNam, setAmpNam, removeNam): eine .nam-Datei aus dem Quellbaum des NAM-Kerns (MIT, nur für Tests), geladen
// über „NAM-Datei laden …“; der Wähler zeigt sie unter den Presets, ein Preset nimmt sie ab, Entfernen nimmt sie aus der Liste. Wie sie klingt: btg_engine_tests.
const exampleNam = join(import.meta.dirname, '../../build/_deps/nam-src/example_models/A2.nam');

test('NAM: eine Datei laden legt sie in die Sammlung und wählt sie; ein Preset nimmt sie ab, der Wähler wieder auf; von außen gelöscht fehlt sie, die Wahl bleibt', async ({ page, app }) => {
  await open(page, 'chords');
  await expect(page.locator('label[for="amp-chords-file"]')).toHaveText('NAM-Datei laden …');
  await page.locator('#amp-chords-file').setInputFiles(exampleNam);
  // die Seite liest die Datei erst, dann sendet sie: warten, bis die Sitzung sie hat
  await expect.poll(async () => (await amps(page)).chords.nam, { timeout: 10_000 }).toMatch(/^\d+$/);
  await answered(page);
  const id = (await amps(page)).chords.nam;
  expect(id).toMatch(/^\d+$/);
  expect((await amps(page)).chords.namName).toBe('A2');
  await expect(page.locator('#amp-chords')).toHaveValue(`nam:${id}`);
  await expect(page.locator('#amp-chip-chords')).toHaveText('Amp A2');
  await expect(page.locator('#amp-pop-chords .amp-nam-about')).toHaveText('NAM-Profil (SlimmableContainer) aus einer Datei');
  await expect(page.locator('#amp-chords-gain')).toBeEnabled();
  // jedes Profil für jede Schicht: auch der Bass und der Lead haben es zur Wahl
  await expect(page.locator(`#amp-bass option[value="nam:${id}"]`)).toHaveCount(1);
  await expect(page.locator(`#amp-lead option[value="nam:${id}"]`)).toHaveCount(1);
  await page.locator('#amp-chords').selectOption('crunch');
  await answered(page);
  expect((await amps(page)).chords.nam).toBeUndefined();
  await page.locator('#amp-chords').selectOption(`nam:${id}`);
  await answered(page);
  expect((await amps(page)).chords.nam).toBe(id);
  // die Datei liegt in der Sammlung (BTG_NAM_DIR der Tests), oben ohne Gruppe
  expect(existsSync(join(app.folder, 'nam', 'A2.nam'))).toBe(true);
  expect((await fromSession(page, 'derived')).nam.map((e) => [e.path, e.group, e.playable])).toEqual([['A2.nam', '', true]]);
  // what the shell measured of it is with it: where its knobs start (Engine::namSound)
  expect((await fromSession(page, 'derived')).nam[0].sound).toEqual([expect.any(Number), expect.any(Number), expect.any(Number)]);
  // im Explorer gelöscht: beim nächsten Öffnen fehlt sie, die Wahl bleibt, es spielt das Preset
  rmSync(join(app.folder, 'nam', 'A2.nam'));
  await page.keyboard.press('Escape');
  await open(page, 'chords');
  await expect.poll(async () => (await fromSession(page, 'derived')).ampMissing.chords?.id, { timeout: 10_000 }).toBe(id);
  expect((await amps(page)).chords.nam).toBe(id);
  await expect(page.locator('#amp-chords option[value^="nam:"]')).toHaveCount(0);
});

// die Sammlung im Wähler: je Gruppe ein Abschnitt, „Ohne Gruppe“ zuerst; was nicht spielt, und leere Gruppen fehlen; gleicher Inhalt einmal; der Name
// ist der aus dem Ordner (auch nach Umbenennen im Explorer); dieselbe Datei noch einmal geladen wird nur gewählt
test('NAM: der Wähler zeigt die Sammlung nach Gruppen, mit den Namen aus dem Ordner; Verwalten …', async ({ page, app }) => {
  const dir = join(app.folder, 'nam'), examples = join(exampleNam, '..');
  const put = (name, from) => { mkdirSync(join(dir, name, '..'), { recursive: true }); copyFileSync(join(examples, from), join(dir, name)); };
  put('A2.nam', 'A2.nam');
  put('Bass/A2 Kopie.nam', 'A2.nam');
  put('Bass/Wavenet.nam', 'wavenet.nam');
  put('Bass/Fender/LSTM.nam', 'lstm.nam');
  mkdirSync(join(dir, 'Clean'), { recursive: true });
  writeFileSync(join(dir, 'kaputt.nam'), '{');
  await open(page, 'chords');
  await expect.poll(async () => (await fromSession(page, 'derived')).nam.length, { timeout: 10_000 }).toBe(5);
  const groups = () => page.locator('#amp-chords optgroup').evaluateAll((all) => all.filter((g) => !g.hidden).map((g) => [g.label, ...[...g.children].map((o) => o.textContent)]));
  await expect.poll(groups).toEqual([['Ohne Gruppe', 'A2'], ['Bass', 'Wavenet'], ['Bass / Fender', 'LSTM']]);
  // im Explorer umbenannt: beim nächsten Öffnen der neue Name
  renameSync(join(dir, 'A2.nam'), join(dir, 'Neu.nam'));
  await page.keyboard.press('Escape');
  await open(page, 'chords');
  await expect.poll(groups).toEqual([['Ohne Gruppe', 'Neu'], ['Bass', 'Wavenet'], ['Bass / Fender', 'LSTM']]);
  // dieselbe Datei noch einmal: nichts Neues im Ordner, gewählt, mit Hinweis
  await page.locator('#amp-chords-file').setInputFiles(exampleNam);
  await expect(page.locator('#amp-pop-chords .amp-nam-note')).toHaveText('Schon in der Sammlung als „Neu“.', { timeout: 10_000 });
  expect((await amps(page)).chords.namName).toBe('Neu');
  expect(existsSync(join(dir, 'A2.nam'))).toBe(false);
  await expect(page.locator('#amp-chip-chords')).toHaveText('Amp Neu');
  await expect(page.locator('#amp-chords-manage')).toHaveText('Verwalten …');
  await page.keyboard.press('Escape');
  await chooseLanguage(page, 'en');
  await open(page, 'chords');
  await expect(page.locator('#amp-chords-manage')).toHaveText('Manage …');
  await expect.poll(groups).toEqual([['No group', 'Neu'], ['Bass', 'Wavenet'], ['Bass / Fender', 'LSTM']]);
});

test('NAM: eine kaputte Datei, während schon ein Profil spielt, wird gemeldet; die Meldung geht mit der nächsten Wahl', async ({ page }) => {
  await open(page, 'chords');
  await page.locator('#amp-chords-file').setInputFiles(exampleNam);
  await expect.poll(async () => (await amps(page)).chords.nam, { timeout: 10_000 }).toMatch(/^\d+$/);
  await answered(page);
  await page.locator('#amp-chords-file').setInputFiles({ name: 'kaputt.nam', mimeType: 'application/json', buffer: Buffer.from('{') });
  await expect(page.locator('#amp-pop-chords .amp-nam-note')).toHaveText('Diese Datei ist kein NAM-Profil, das die App spielen kann.');
  expect((await amps(page)).chords.namName).toBe('A2');
  await page.locator('#amp-chords').selectOption('crunch');
  await answered(page);
  await expect(page.locator('#amp-pop-chords .amp-nam-note')).toHaveText('');
});

test('NAM: eine Datei, die kein Profil ist, wird abgelehnt und gemeldet; nichts ändert sich; englisch ohne rohe Schlüssel', async ({ page }) => {
  await open(page, 'chords');
  await page.locator('#amp-chords-file').setInputFiles({ name: 'kaputt.nam', mimeType: 'application/json', buffer: Buffer.from('{"architecture":"Nonsense"}') });
  await expect(page.locator('#amp-pop-chords .amp-nam-note')).toHaveText('Diese Datei ist kein NAM-Profil, das die App spielen kann.');
  expect((await amps(page)).chords.nam).toBeUndefined();
  expect((await fromSession(page, 'derived')).nam).toEqual([]);
  await page.keyboard.press('Escape');
  await chooseLanguage(page, 'en');
  await open(page, 'chords');
  await expect(page.locator('label[for="amp-chords-file"]')).toHaveText('Load NAM file …');
  await expect(page.locator('#amp-pop-chords .amp-nam-note')).toHaveText('This file is not a NAM profile the app can play.');
});

// ein Clean-Profil, das in der Mitte verzerrt, startet mit weniger Gain; der Doppelklick auf den Knopf führt dorthin zurück, nicht in die Mitte
test('NAM: Gain startet beim Clean-Profil tiefer, der Doppelklick stellt ihn dorthin zurück', async ({ page }) => {
  await open(page, 'chords');
  await page.locator('#amp-chords-file').setInputFiles(join(exampleNam, '../wavenet_a1_standard.nam'));
  await expect.poll(async () => (await amps(page)).chords.nam, { timeout: 10_000 }).toMatch(/^\d+$/);
  const id = (await amps(page)).chords.nam, gain = page.locator('#amp-chords-gain');
  await page.evaluate(async (a) => (await import('./session.js')).send(a), { action: 'setNamTags', id, tags: ['clean'] });
  await page.locator('#amp-chords').selectOption('crunch');
  await answered(page);
  await expect(gain).toHaveValue('50');
  await page.locator('#amp-chords').selectOption(`nam:${id}`);
  await answered(page);
  const start = Math.round((await amps(page)).chords.gain * 100);
  expect(start).toBeLessThan(40);
  await expect(gain).toHaveValue(String(start));
  await gain.fill('70');
  await answered(page);
  await expect(gain).toHaveValue('70');
  await page.locator('.knob-cell', { has: gain }).locator('.knob').dblclick();
  await answered(page);
  await expect(gain).toHaveValue(String(start));
});

test('EQ: Gain, Bass, Mitten und Höhen; Bass und Mitten gehen an die Sitzung, je ±12 dB', async ({ page }) => {
  await open(page, 'chords');
  await expect(page.locator('#amp-pop-chords .amp-knobs .lbl')).toHaveText(['Gain', 'Bass', 'Mitten', 'Höhen']);
  await page.locator('#amp-chords-bass').fill('75');
  await answered(page);
  await page.locator('#amp-chords-mid').fill('25');
  await answered(page);
  expect((await amps(page)).chords).toMatchObject({ bass: 0.75, mid: 0.25 });
  await expect(page.locator('#amp-chords-bass')).toHaveAttribute('aria-valuetext', '6 dB');
  await expect(page.locator('#amp-chords-mid')).toHaveAttribute('aria-valuetext', '-6 dB');
  await expect(page.locator('#amp-pop-bass .amp-knobs .lbl')).toHaveText(['Gain', 'Bass', 'Mitten', 'Höhen', 'Mix']);
});

test('NAM: ein A2-Modell zeigt den Schalter Qualität (Lite oder Full); Full geht an die Sitzung, ein Preset blendet ihn aus', async ({ page }) => {
  await open(page, 'chords');
  await expect(page.locator('#amp-pop-chords .amp-quality')).toBeHidden();
  await page.locator('#amp-chords-file').setInputFiles(exampleNam);
  await expect.poll(async () => (await amps(page)).chords.nam, { timeout: 10_000 }).toMatch(/^\d+$/);
  await answered(page);
  await expect(page.locator('#amp-pop-chords .amp-quality')).toBeVisible();
  await expect(page.locator('input[name="amp-chords-quality"][value="lite"]')).toBeChecked();
  await page.locator('#amp-pop-chords .amp-quality label').filter({ hasText: 'Full' }).click();
  await answered(page);
  expect((await amps(page)).chords.full).toBe(true);
  await page.locator('#amp-chords').selectOption('crunch');
  await answered(page);
  await expect(page.locator('#amp-pop-chords .amp-quality')).toBeHidden();
});

test('Rhythmusgitarre: Einzeln oder Gedoppelt, nur bei einer Gitarre der Akkordspur; Pan stellt sich in die Mitte, Rückgängig nimmt es zurück', async ({ page }) => {
  const row = page.locator('#amp-pop-chords .amp-double'), two = page.locator('input[name="amp-chords-double"][value="two"]'), one = page.locator('input[name="amp-chords-double"][value="one"]');
  await expect(page.locator('#amp-pop-bass .amp-double, #amp-pop-lead .amp-double')).toHaveCount(0);
  await open(page, 'chords');
  await expect(row).toBeVisible();
  await expect(row).toContainText('Rhythmusgitarre');
  await expect(one).toBeChecked();
  await row.locator('label').filter({ hasText: 'Gedoppelt' }).click();
  await answered(page);
  expect((await amps(page)).chords.double).toBe(true);
  await expect(two).toBeChecked();
  await expect(page.locator('#pan-chords')).toHaveValue('0');
  expect(await page.locator('#amp-pop-chords').evaluate((e) => e.scrollWidth <= e.clientWidth)).toBe(true);
  // mit der Tastatur zurück
  await two.focus();
  await page.keyboard.press('ArrowLeft');
  await answered(page);
  expect((await amps(page)).chords.double).toBeUndefined();
  await expect(one).toBeChecked();
  await expect(page.locator('#pan-chords')).toHaveValue('30');
  await page.keyboard.press('Escape');
  await page.locator('#undo').click();
  await answered(page);
  await expect(two).toBeChecked();
  await expect(page.locator('#pan-chords')).toHaveValue('0');
  // der Doppelklick auf Pan stellt die Mitte wieder her, nicht den Platz einer einzelnen Gitarre
  await page.locator('#pan-chords').fill('50');
  await answered(page);
  await page.locator('.knob-cell', { has: page.locator('#pan-chords') }).locator('.knob').dblclick();
  await answered(page);
  await expect(page.locator('#pan-chords')).toHaveValue('0');
  await choose(page, 'chords', 'sample/epiano');
  await open(page, 'chords');
  await expect(row).toBeHidden();
});

// TONE3000 (Tone3000.h): ein nachgebauter Server auf 127.0.0.1 (native/tools/t3k-mock.mjs) beantwortet die Auswahl sofort mit Tone 42
test('TONE3000: beim ersten Mal die Partnerschaftsseite mit dem Logo, dann die Auswahl; das Modell kommt mit Titel, Art, Ersteller, Lizenz und T3K-Zeichen', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock(readFileSync(exampleNam, 'utf8'));
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await page.setViewportSize({ width: 1280, height: 900 });
    await openSetup(page);
    await open(page, 'chords');
    await expect(page.locator('#amp-chords-t3k')).toHaveText('Bei TONE3000 suchen');
    await expect(page.locator('#amp-chords-t3k .amp-t3k-mark')).toBeHidden(); // das kurze Zeichen erst nach dem vollen Logo
    await page.locator('#amp-chords-t3k').click();
    await expect(page.locator('#t3k-splash')).toBeVisible();
    await expect(page.locator('#t3k-splash .t3k-splash-logo')).toHaveAttribute('alt', 'TONE3000');
    expect(await page.locator('#t3k-splash .t3k-splash-logo').evaluate((img) => img.naturalWidth)).toBeGreaterThan(0); // geladen, nicht nur gesetzt
    await expect(page.locator('#t3k-splash h2')).toHaveText('Amp-Profile von TONE3000');
    await page.locator('#t3k-splash .t3k-go').click();
    await expect.poll(async () => (await amps(page)).chords.nam, { timeout: 20_000 }).toMatch(/^\d+$/);
    await answered(page);
    expect((await amps(page)).chords.namName).toBe('Testamp Crunch');
    const entry = (await fromSession(page, 'derived')).nam[0];
    expect(entry.origin).toMatchObject({ source: 'tone3000', toneId: '42', title: 'Testamp Crunch', gear: 'amp-cab', creator: 'testperson', license: 'cc-by' });
    await open(page, 'chords');
    const card = page.locator('#amp-pop-chords .amp-t3k-card');
    await expect(card).toBeVisible();
    await expect(card.locator('.amp-t3k-title')).toHaveText('Testamp Crunch');
    await expect(card).toContainText('Amp + Cab · NAM');
    await expect(card).toContainText('von testperson');
    await expect(card).toContainText('Lizenz: CC BY');
    await expect(card.locator('a')).toHaveAttribute('href', 'https://www.tone3000.com/tones/testamp-42');
    await expect(page.locator('#amp-chip-chords .amp-t3k-mark')).toBeVisible();
    await expect(page.locator('#amp-chords-t3k .amp-t3k-mark')).toBeVisible();
    expect(mock.log).toContain('token authorization_code code-1 verifier 64');
    expect(mock.log.filter((l) => l.startsWith('GET /files/'))).toHaveLength(1);
    expect(existsSync(join(app.folder, 'nam', 'Testamp Crunch.nam'))).toBe(true);
    // derselbe Ton noch einmal, diesmal für den Bass: nichts wird heruntergeladen, das vorhandene Profil gewählt
    await page.keyboard.press('Escape');
    await open(page, 'bass');
    await page.locator('#amp-bass-t3k').click();
    await expect.poll(async () => (await amps(page)).bass.nam, { timeout: 20_000 }).toBe((await amps(page)).chords.nam);
    expect(mock.log.filter((l) => l.startsWith('GET /files/'))).toHaveLength(1);
    expect((await fromSession(page, 'derived')).nam).toHaveLength(1);
  } finally {
    await mock.close();
  }
});

test('TONE3000: eine abgebrochene Auswahl ändert nichts; die Partnerschaftsseite kommt nur einmal', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock('', 'cancel');
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await page.setViewportSize({ width: 1280, height: 900 });
    await openSetup(page);
    await open(page, 'chords');
    await page.locator('#amp-chords-t3k').click();
    await page.locator('#t3k-splash .t3k-go').click();
    await expect(page.locator('#amp-pop-chords .amp-nam-note')).toHaveText('');
    await expect.poll(() => mock.log.some((l) => l.startsWith('GET /api/v1/oauth/authorize')), { timeout: 20_000 }).toBe(true);
    await expect(page.locator('#amp-pop-chords .amp-nam-note')).toHaveText('', { timeout: 10_000 });
    expect((await amps(page)).chords.nam).toBeUndefined();
    await open(page, 'chords');
    await page.locator('#amp-chords-t3k').click();
    await expect(page.locator('#t3k-splash')).toBeHidden();
  } finally {
    await mock.close();
  }
});
