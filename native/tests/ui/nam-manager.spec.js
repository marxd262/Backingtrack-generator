// Der Manager der NAM-Sammlung, neu (nam-manager.js; Entwurf docs/superpowers/specs/2026-12-18-nam-manager-v2-design.md, Skizze
// .superpowers/nam-manager-skizze/index.html): drei Reiter. Bibliothek: Filter je Gruppe mit Anzahl, Suche, Probe; Karten mit Bild (sonst Symbol), T3K,
// A2, Name, Ersteller und Lizenz, Tags („+ Tag“), „…“-Menü (Umbenennen, Verschieben, Auf TONE3000 ansehen, Löschen mit Rückfrage), „▶ Anhören“, Ziehen
// auf einen Filter. Hinzufügen: Ziel-Gruppe (auch neu), TONE3000, Dateien, „Zuletzt hinzugefügt“. Einstellungen: Ordner, Qualität, automatische Wahl.
// Der Ordner ist BTG_NAM_DIR der Tests, gelöscht wird ohne Papierkorb (BTG_NO_TRASH), Links gehen nicht in den Browser (BTG_NO_BROWSER).
import { spawn } from 'node:child_process';
import { copyFileSync, existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { test, expect, answered, chooseLanguage, fromSession } from './fixture.js';
import { chooseStyle, openSetup } from './style-helpers.js';

test.use({ locale: 'de-DE' });

const examples = join(import.meta.dirname, '../../build/_deps/nam-src/example_models');
const dir = (app) => join(app.folder, 'nam');
// die Sammlung der Tests: A2 oben, Wavenet in Bass, LSTM in Bass / Fender, eine leere Gruppe Clean, eine kaputte Datei
function prepare(app) {
  const put = (name, from) => { mkdirSync(join(dir(app), name, '..'), { recursive: true }); copyFileSync(join(examples, from), join(dir(app), name)); };
  put('A2.nam', 'A2.nam');
  put('Bass/Wavenet.nam', 'wavenet.nam');
  put('Bass/Fender/LSTM.nam', 'lstm.nam');
  mkdirSync(join(dir(app), 'Clean'), { recursive: true });
  writeFileSync(join(dir(app), 'kaputt.nam'), '{');
}
const manager = (page) => page.locator('#nam-manager');
const card = (page, name) => manager(page).locator('.nam-card', { has: page.locator('.nam-name', { hasText: new RegExp(`^${name}$`) }) });
const names = (page) => manager(page).locator('.nam-card:visible .nam-name').allTextContents();
const idOf = async (page, name) => (await fromSession(page, 'derived')).nam.find((e) => e.name === name).id;
const ask = (page, type, fields) => page.evaluate(([t, f]) => import('./nam-library.js').then((m) => m.namAsk(t, f)), [type, fields]);
const act = (page, action) => page.evaluate((a) => import('./session.js').then((m) => m.send(a)), action);
async function openManager(page, waitFor = null) {
  await page.locator('#nam-manager-btn').click();
  await expect(manager(page)).toBeVisible();
  if (waitFor) await expect(card(page, waitFor)).toBeVisible(); // der Ordner ist gelesen
}

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
});

test('Reiter: Bibliothek zuerst, per Klick und Pfeiltasten wechseln; Escape schließt, der Fokus geht zurück', async ({ page, app }) => {
  prepare(app);
  await expect(page.locator('#nam-manager-btn')).toHaveText('NAM-Profile');
  await openManager(page);
  await expect(manager(page).locator('[role=tab]')).toHaveText(['Bibliothek', 'Empfohlen', 'Hinzufügen', 'Einstellungen']);
  await expect(page.locator('#nam-tab-lib')).toHaveAttribute('aria-selected', 'true');
  await expect(page.locator('#nam-panel-lib')).toBeVisible();
  await page.locator('#nam-tab-set').click();
  await expect(page.locator('#nam-panel-set')).toBeVisible();
  await expect(page.locator('#nam-panel-lib')).toBeHidden();
  await page.keyboard.press('ArrowLeft');
  await expect(page.locator('#nam-tab-add')).toHaveAttribute('aria-selected', 'true');
  await expect(page.locator('#nam-tab-add')).toBeFocused();
  await page.keyboard.press('Escape');
  await expect(manager(page)).toBeHidden();
  await expect(page.locator('#nam-manager-btn')).toBeFocused();
});

test('Bibliothek: Filter mit Anzahl, Karten nach Gruppen, ein kaputtes ohne Anhören und Tags; Suche nach Name und Tag', async ({ page, app }) => {
  prepare(app);
  await openManager(page);
  await expect.poll(() => names(page)).toEqual(['A2', 'kaputt', 'Wavenet', 'LSTM']);
  await expect(manager(page).locator('.nam-filter')).toHaveText(['Alle 4', 'Ohne Gruppe 2', 'Bass 1', 'Bass / Fender 1', 'Clean 0', '+ Gruppe']);
  await expect(card(page, 'A2').locator('.nam-a2')).toBeVisible();
  await expect(card(page, 'A2')).toContainText('eigene Datei');
  await expect(card(page, 'kaputt')).toContainText('Kein spielbares Profil');
  await expect(card(page, 'kaputt').locator('.nam-play')).toHaveCount(0);
  await expect(card(page, 'kaputt').locator('.nam-tag-add')).toHaveCount(0);
  await manager(page).locator('.nam-filter[data-group="Bass"]').click();
  await expect.poll(() => names(page)).toEqual(['Wavenet']);
  await manager(page).locator('.nam-filter[data-group="*"]').click();
  await act(page, { action: 'setNamTags', id: await idOf(page, 'LSTM'), tags: ['highgain'] });
  await manager(page).locator('.nam-search').fill('high gain');
  await expect.poll(() => names(page)).toEqual(['LSTM']);
  await manager(page).locator('.nam-search').fill('wave');
  await expect.poll(() => names(page)).toEqual(['Wavenet']);
});

test('Karte: Bild und Angaben von TONE3000, „…“: Umbenennen, Verschieben, Auf TONE3000 ansehen, Löschen mit Rückfrage; Ziehen auf einen Filter', async ({ page, app }) => {
  prepare(app);
  await openManager(page, 'A2');
  const a2 = await idOf(page, 'A2');
  await act(page, { action: 'addNam', id: a2, origin: { source: 'tone3000', toneId: '42', creator: 'testperson', license: 'cc-by', image: 'assets/tone3000/t3k.svg', url: 'https://www.tone3000.com/tones/x-42' } });
  await answered(page);
  await expect(card(page, 'A2').locator('.amp-t3k-mark')).toBeVisible();
  await expect(card(page, 'A2')).toContainText('von testperson · Lizenz: CC BY');
  expect(await card(page, 'A2').locator('.nam-pic').evaluate((e) => getComputedStyle(e).backgroundImage)).toContain('t3k.svg');
  await expect(card(page, 'Wavenet').locator('.nam-pic svg')).toBeVisible();
  // Auf TONE3000 ansehen (in Tests als Ereignis statt im Browser)
  await page.evaluate(() => { window.__external = []; window.__JUCE__.backend.addEventListener('external', (u) => window.__external.push(u)); });
  await card(page, 'A2').locator('.nam-more').click();
  await expect(card(page, 'A2').locator('.nam-card-menu')).toBeVisible();
  await card(page, 'A2').locator('.nam-t3k-link').click();
  await expect.poll(() => page.evaluate(() => window.__external)).toEqual(['https://www.tone3000.com/tones/x-42']);
  await expect(card(page, 'Wavenet').locator('.nam-more')).toBeVisible();
  await card(page, 'Wavenet').locator('.nam-more').click();
  await expect(card(page, 'Wavenet').locator('.nam-t3k-link')).toHaveCount(0);
  // Umbenennen
  await card(page, 'Wavenet').locator('.nam-rename').click();
  await manager(page).locator('.nam-rename-input').fill('Ampeg SVT');
  await page.keyboard.press('Enter');
  await expect.poll(() => names(page)).toContain('Ampeg SVT');
  expect(existsSync(join(dir(app), 'Bass', 'Ampeg SVT.nam'))).toBe(true);
  // Verschieben über das Menü
  await card(page, 'Ampeg SVT').locator('.nam-more').click();
  await card(page, 'Ampeg SVT').locator('.nam-move-to[data-group="Clean"]').click();
  await expect.poll(() => existsSync(join(dir(app), 'Clean', 'Ampeg SVT.nam'))).toBe(true);
  // Ziehen auf den Filter „Bass“
  await card(page, 'A2').dragTo(manager(page).locator('.nam-filter[data-group="Bass"]'));
  await expect.poll(() => existsSync(join(dir(app), 'Bass', 'A2.nam'))).toBe(true);
  await expect(card(page, 'A2').locator('.amp-t3k-mark')).toBeVisible(); // die Herkunft bleibt
  // Löschen: erst nach der Rückfrage
  await card(page, 'LSTM').locator('.nam-more').click();
  await card(page, 'LSTM').locator('.nam-delete').click();
  await expect(card(page, 'LSTM')).toContainText('Wirklich löschen?');
  await card(page, 'LSTM').locator('.nam-delete-no').click();
  expect(existsSync(join(dir(app), 'Bass', 'Fender', 'LSTM.nam'))).toBe(true);
  await card(page, 'LSTM').locator('.nam-more').click();
  await card(page, 'LSTM').locator('.nam-delete').click();
  await card(page, 'LSTM').locator('.nam-delete-yes').click();
  await expect.poll(() => existsSync(join(dir(app), 'Bass', 'Fender', 'LSTM.nam'))).toBe(false);
  await expect.poll(() => names(page)).not.toContain('LSTM');
});

test('Tags: „+ Tag“ setzt und nimmt sie; die Probe ist wählbar und bleibt; „▶ Anhören“ spielt, Schließen beendet', async ({ page, app }) => {
  prepare(app);
  await openManager(page);
  await card(page, 'Wavenet').locator('.nam-tag-add').click();
  await card(page, 'Wavenet').locator('.nam-tag-option[data-tag="clean"]').click();
  await card(page, 'Wavenet').locator('.nam-tag-option[data-tag="crunch"]').click();
  await card(page, 'Wavenet').locator('.nam-tag-done').click();
  await expect(card(page, 'Wavenet').locator('.nam-tag')).toHaveText(['Clean', 'Crunch']);
  expect((await fromSession(page, 'derived')).nam.find((e) => e.name === 'Wavenet').tags).toEqual(['clean', 'crunch']);
  await card(page, 'Wavenet').locator('.nam-tag-add').click();
  await card(page, 'Wavenet').locator('.nam-tag-option[data-tag="clean"]').click();
  await card(page, 'Wavenet').locator('.nam-tag-done').click();
  await expect(card(page, 'Wavenet').locator('.nam-tag')).toHaveText(['Crunch']);
  // die Probe
  await manager(page).locator('#nam-probe').selectOption('riff');
  await expect.poll(async () => (await fromSession(page, 'derived')).namSettings.probe).toBe('riff');
  await card(page, 'Wavenet').locator('.nam-play').click();
  await expect.poll(async () => (await fromSession(page, 'engine')).playing).toBe(true);
  await expect(card(page, 'Wavenet').locator('.nam-play')).toHaveAttribute('aria-pressed', 'true');
  await page.keyboard.press('Escape');
  await expect.poll(async () => (await fromSession(page, 'engine')).playing).toBe(false);
  const again = await app.restart({}, {});
  await again.setViewportSize({ width: 1280, height: 900 });
  await openManager(again);
  await expect(manager(again).locator('#nam-probe')).toHaveValue('riff');
});

test('eine Probe, die nicht startet, gibt die Karte wieder frei', async ({ page, app }) => {
  prepare(app);
  await openManager(page, 'Wavenet');
  // die Hülle bekommt eine Probe für ein Profil, das sie nicht kennt: so, als ließe sie sich nicht starten
  await page.evaluate(() => {
    const backend = window.__JUCE__.backend, emit = backend.emitEvent.bind(backend);
    backend.emitEvent = (name, m) => emit(name, m?.type === 'probe' ? { ...m, json: JSON.stringify({ id: 'unbekannt', probe: 'mix' }) } : m);
  });
  await card(page, 'Wavenet').locator('.nam-play').click();
  await expect(card(page, 'Wavenet').locator('.nam-play')).toHaveAttribute('aria-pressed', 'false');
  await expect(card(page, 'Wavenet').locator('.nam-play')).toHaveText('▶ Anhören');
  expect((await fromSession(page, 'engine')).playing).toBe(false);
});

test('Tastatur: im Tag-Auswahl und am „…“ bleibt der Fokus beim Bedienelement', async ({ page, app }) => {
  prepare(app);
  await openManager(page, 'Wavenet');
  await card(page, 'Wavenet').locator('.nam-tag-add').focus();
  await page.keyboard.press('Enter');
  await card(page, 'Wavenet').locator('.nam-tag-option[data-tag="clean"]').focus();
  await page.keyboard.press('Enter');
  await expect(card(page, 'Wavenet').locator('.nam-tag-option[data-tag="clean"]')).toHaveAttribute('aria-pressed', 'true');
  await expect(card(page, 'Wavenet').locator('.nam-tag-option[data-tag="clean"]')).toBeFocused();
  await page.keyboard.press('Tab');
  await expect(card(page, 'Wavenet').locator('.nam-tag-option[data-tag="warm"]')).toBeFocused();
  await card(page, 'Wavenet').locator('.nam-tag-done').focus();
  await page.keyboard.press('Enter');
  await card(page, 'Wavenet').locator('.nam-more').focus();
  await page.keyboard.press('Enter');
  await expect(card(page, 'Wavenet').locator('.nam-card-menu')).toBeVisible();
  await expect(card(page, 'Wavenet').locator('.nam-more')).toBeFocused();
  await manager(page).locator('.nam-filter[data-group="Bass"]').focus();
  await page.keyboard.press('Enter');
  await expect(manager(page).locator('.nam-filter[data-group="Bass"]')).toBeFocused();
});

test('Hinzufügen: Ziel-Gruppe, neue Gruppe, zwei Dateien, Zuletzt hinzugefügt; TONE3000 in die Ziel-Gruppe', async ({ app }) => {
  const { startMock } = await import('../../tools/t3k-mock.mjs');
  const mock = await startMock(readFileSync(join(examples, 'slimmable_container.nam'), 'utf8'), 'ok', {}, 1); // ein Inhalt, den die Sammlung noch nicht hat
  try {
    const page = await app.restart({}, { BTG_T3K_BASE: mock.base });
    await page.setViewportSize({ width: 1280, height: 900 });
    prepare(app);
    await openManager(page);
    await page.locator('#nam-tab-add').click();
    await page.locator('#nam-target').selectOption('__new');
    await manager(page).locator('.nam-group-input').fill('Leads');
    await page.keyboard.press('Enter');
    await expect(page.locator('#nam-target')).toHaveValue('Leads');
    expect(existsSync(join(dir(app), 'Leads'))).toBe(true);
    await manager(page).locator('.nam-add-file').setInputFiles([join(examples, 'slimmable_wavenet.nam'), join(examples, 'my_model.nam')]);
    await expect.poll(() => existsSync(join(dir(app), 'Leads', 'slimmable_wavenet.nam')) && existsSync(join(dir(app), 'Leads', 'my_model.nam'))).toBe(true);
    await expect(manager(page).locator('.nam-recent li')).toHaveCount(2);
    await page.locator('#nam-target').selectOption('Bass');
    await manager(page).locator('.nam-t3k').click();
    await page.locator('#t3k-splash .t3k-go').click();
    await expect.poll(() => existsSync(join(dir(app), 'Bass', 'Testamp Crunch.nam')), { timeout: 20_000 }).toBe(true);
    await expect(manager(page).locator('.nam-recent li')).toHaveCount(3);
    await expect(manager(page).locator('.nam-recent li').first()).toContainText('Testamp Crunch');
  } finally {
    await mock.close();
  }
});

test('Hinzufügen: ein getippter Gruppenname gilt auch ohne Enter; was nicht ging, steht mit Namen da', async ({ page, app }) => {
  prepare(app);
  await openManager(page, 'Wavenet');
  await page.locator('#nam-tab-add').click();
  const add = (...files) => manager(page).locator('.nam-add-file').setInputFiles(files);
  const note = manager(page).locator('.nam-note');
  const type = async (name) => {
    await page.locator('#nam-target').selectOption('__new');
    await manager(page).locator('.nam-group-input').fill(name);
  };
  await type('Leads');
  await add(join(dir(app), 'kaputt.nam'), join(examples, 'slimmable_wavenet.nam'), join(examples, 'my_model.nam'));
  await expect(manager(page).locator('.nam-recent li')).toHaveCount(2);
  expect(existsSync(join(dir(app), 'Leads', 'slimmable_wavenet.nam')) && existsSync(join(dir(app), 'Leads', 'my_model.nam'))).toBe(true);
  await expect(page.locator('#nam-target')).toHaveValue('Leads');
  await expect(note).toHaveText('Nicht hinzugefügt: kaputt.nam. Kein NAM-Profil, das die App spielen kann.');
  // eine Gruppe, die es schon gibt, ist gemeint; fallen gelassene Dateien, die keine Profile sind, werden genannt
  await type('clean');
  await manager(page).locator('.nam-drop').evaluate((box, text) => {
    const dropped = new DataTransfer();
    dropped.items.add(new File([text], 'Slim.nam'));
    dropped.items.add(new File(['x'], 'liste.txt'));
    box.dispatchEvent(new DragEvent('drop', { dataTransfer: dropped, bubbles: true, cancelable: true }));
  }, readFileSync(join(examples, 'slimmable_container.nam'), 'utf8'));
  await expect(manager(page).locator('.nam-recent li')).toHaveCount(3);
  expect(existsSync(join(dir(app), 'Clean', 'Slim.nam'))).toBe(true);
  await expect(note).toHaveText('Nicht hinzugefügt: liste.txt. Kein NAM-Profil, das die App spielen kann.');
  // auch TONE3000 bekommt die getippte Gruppe; eine, die nicht geht, sagt es, und nichts wird geholt
  await type('Fuzz');
  await manager(page).locator('.nam-t3k').click();
  await expect(page.locator('#t3k-splash')).toBeVisible();
  expect(existsSync(join(dir(app), 'Fuzz'))).toBe(true);
});

test('Einstellungen: Ordner, Qualität, automatische Wahl mit Beispiel; im Amp-Fenster die Marke „automatisch“', async ({ page, app }) => {
  prepare(app);
  await openManager(page, 'A2');
  await act(page, { action: 'setNamTags', id: await idOf(page, 'A2'), tags: ['clean'] });
  await page.locator('#nam-tab-set').click();
  await expect(manager(page).locator('.nam-folder-path')).toHaveText(dir(app));
  await page.locator('#nam-quality input[value="full"]').check();
  await expect.poll(async () => (await fromSession(page, 'derived')).namSettings.quality).toBe('full');
  await expect(page.locator('#nam-auto')).not.toBeChecked(); // die Vorrichtung schaltet sie aus (fixture.js); ab Werk ist sie an (test_logic.cpp)
  await page.locator('#nam-auto').check();
  await expect.poll(async () => (await fromSession(page, 'derived')).namSettings.auto).toBe(true);
  await page.locator('#nam-auto').uncheck();
  await expect.poll(async () => (await fromSession(page, 'derived')).namSettings.auto).toBe(false);
  await page.locator('#nam-auto').check();
  await page.keyboard.press('Escape');
  await openSetup(page);
  await chooseStyle(page, 'reggae');
  await expect.poll(async () => (await fromSession(page, 'state')).amps.chords.nam).toBe(await idOf(page, 'A2'));
  await page.locator('#amp-chip-chords').click();
  await expect(page.locator('#amp-pop-chords .amp-auto')).toHaveText('Vom Stil gewählt');
  await page.keyboard.press('Escape');
  await page.locator('#play-back').click(); // zurück zur Startseite mit der Kopfleiste
  await openManager(page);
  await page.locator('#nam-tab-set').click();
  await expect(manager(page).locator('.nam-auto-example')).toContainText('A2');
});

test('die Beispielzeile nennt nur Schichten, die durch einen Amp spielen', async ({ page }) => {
  await act(page, { action: 'setVoice', layer: 'chords', id: 'organ', variant: 'jazz' });
  await act(page, { action: 'setVoice', layer: 'bass', id: 'sample', variant: 'finger' });
  await act(page, { action: 'setAmp', layer: 'bass', preset: 'off' });
  await act(page, { action: 'setVoice', layer: 'lead', id: 'sample', variant: 'guitar' });
  await act(page, { action: 'setAmp', layer: 'lead', preset: 'crunch' });
  await openManager(page);
  await page.locator('#nam-tab-set').click();
  await expect(manager(page).locator('.nam-auto-example')).toContainText('Lead: Crunch');
  await expect(manager(page).locator('.nam-auto-example')).not.toContainText('Akkorde');
  await expect(manager(page).locator('.nam-auto-example')).not.toContainText('Bass');
});

test('Meldungen: fehlender Ordner, gesperrte Datei; englisch ohne rohe Schlüssel', async ({ app }) => {
  const page = await app.restart({}, { BTG_NAM_DIR: join(app.folder, 'gibt-es-nicht') });
  await page.setViewportSize({ width: 1280, height: 900 });
  await openManager(page);
  await expect(manager(page).locator('.nam-missing')).toHaveText('Ordner nicht gefunden. Wähle einen anderen oder lege ihn an.');
  await page.keyboard.press('Escape');
  const held = await app.restart({}, {});
  await held.setViewportSize({ width: 1280, height: 900 });
  prepare(app);
  await openManager(held);
  const path = join(dir(app), 'Bass', 'Wavenet.nam');
  const holder = spawn('pwsh', ['-NoProfile', '-Command', `$f=[IO.File]::Open('${path}','Open','Read','None'); 'held'; Start-Sleep 60`], { stdio: ['ignore', 'pipe', 'ignore'] });
  try {
    await new Promise((resolve) => holder.stdout.once('data', resolve));
    await card(held, 'Wavenet').locator('.nam-more').click();
    await card(held, 'Wavenet').locator('.nam-delete').click();
    await card(held, 'Wavenet').locator('.nam-delete-yes').click();
    await expect(manager(held).locator('.nam-note')).toHaveText('Die Datei ist gerade in Benutzung. Schließe das Programm, das sie offen hat, und versuche es noch einmal.');
    expect(existsSync(path)).toBe(true);
  } finally {
    holder.kill();
  }
  await held.keyboard.press('Escape');
  await chooseLanguage(held, 'en');
  await openManager(held);
  await expect(manager(held).locator('[role=tab]')).toHaveText(['Library', 'Recommended', 'Add', 'Settings']);
  for (const tab of ['#nam-tab-lib', '#nam-tab-rec', '#nam-tab-add', '#nam-tab-set']) {
    await held.locator(tab).click();
    expect(await manager(held).innerText()).not.toMatch(/\bnam\.[a-z]/);
  }
});

// die Probe geht nicht zur Hülle, und was die Engine meldet, sagt der Test (engineSays): `probe` heißt, sie spielt die Probe, die die Seite zuletzt wollte
const holdProbe = (page) => page.evaluate(() => {
  const backend = window.__JUCE__.backend, emit = backend.emitEvent.bind(backend), told = backend.emitByBackend.bind(backend);
  let seq = 0;
  backend.emitEvent = (name, m) => { if (m?.type !== 'probe') return emit(name, m); seq = m.seq; return undefined; };
  backend.emitByBackend = (name, m) => { if (name !== 'engine') told(name, m); };
  window.engineSays = (m) => told('engine', JSON.stringify(m === 'probe' ? { playing: true, preview: seq } : m));
});
const engineSays = (page, m) => page.evaluate((x) => window.engineSays(x), m);

test('ein getippter Name bleibt stehen, wenn sich daneben etwas ändert: das Ende einer Probe, ein Amp von TONE3000', async ({ page, app }) => {
  prepare(app);
  await openManager(page, 'Wavenet');
  await holdProbe(page);
  await card(page, 'LSTM').locator('.nam-play').click();
  await card(page, 'Wavenet').locator('.nam-more').click();
  await card(page, 'Wavenet').locator('.nam-rename').click();
  const field = manager(page).locator('.nam-rename-input');
  await field.fill('Warmer Bass');
  await field.evaluate((f) => f.setSelectionRange(3, 3));
  await engineSays(page, 'probe');
  await engineSays(page, { playing: false });
  await expect(card(page, 'LSTM').locator('.nam-play')).toHaveText('▶ Anhören');
  await expect(field).toHaveValue('Warmer Bass');
  await expect(field).toBeFocused();
  expect(await field.evaluate((f) => f.selectionStart)).toBe(3);
  // ein geholter Amp kommt an
  await page.evaluate((text) => window.__JUCE__.backend.emitByBackend('tone3000', JSON.stringify({ ok: true, toneId: '1', name: 'Geholt', text, group: '' })), readFileSync(join(examples, 'wavenet_a1_standard.nam'), 'utf8'));
  await expect(card(page, 'Geholt')).toBeVisible();
  await expect(field).toHaveValue('Warmer Bass');
  await manager(page).locator('.nam-input-ok').click(); // auch ohne Enter
  await expect(card(page, 'Warmer Bass')).toBeVisible();
  await manager(page).locator('.nam-filter-new').click();
  await manager(page).locator('.nam-group-input').fill('Le');
  await act(page, { action: 'setNamSettings', probe: 'riff' });
  await expect(manager(page).locator('#nam-probe')).toHaveValue('riff');
  await expect(manager(page).locator('.nam-group-input')).toHaveValue('Le');
});

test('Anhören, während ein Song läuft: der Knopf bleibt „Stopp“, bis die Probe selbst zu Ende ist', async ({ page, app }) => {
  prepare(app);
  await openManager(page, 'Wavenet');
  await holdProbe(page);
  const play = card(page, 'Wavenet').locator('.nam-play');
  await play.click();
  await engineSays(page, { playing: true, beats: 12 }); // eine späte Meldung des Songs, den die Hülle gerade anhält
  await engineSays(page, { playing: false });
  await expect(play).toHaveAttribute('aria-pressed', 'true');
  await engineSays(page, 'probe');
  await expect(play).toHaveAttribute('aria-pressed', 'true');
  await engineSays(page, { playing: false });
  await expect(play).toHaveAttribute('aria-pressed', 'false');
});

test('eine Gruppe mit Zeichen, die ein Ordner nicht haben kann: gewählt ist die angelegte', async ({ page, app }) => {
  prepare(app);
  await openManager(page, 'Wavenet');
  await manager(page).locator('.nam-filter-new').click();
  await manager(page).locator('.nam-group-input').fill('AC/DC');
  await page.keyboard.press('Enter');
  await expect(manager(page).locator('.nam-filter.on')).toHaveAttribute('data-group', 'AC_DC');
  await page.locator('#nam-tab-add').click();
  await page.locator('#nam-target').selectOption('__new');
  await manager(page).locator('.nam-group-input').fill('Blues: warm');
  await page.keyboard.press('Enter');
  await expect(page.locator('#nam-target')).toHaveValue('Blues_ warm');
});
