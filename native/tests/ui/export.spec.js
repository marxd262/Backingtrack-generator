// Export als MP3 oder MP4 (export-dialog.js, Hülle exportAv): der Dialog neben Los, seine Einstellungen, der Fortschritt bis „Gespeichert“; die
// Datei schreibt die Hülle ohne Dialog in den Ordner des Tests (BTG_SAVE_DIR). Was in der Datei steht (Formate, Länge, Bilder), prüft
// btg_export_tests; hier der ganze Weg von der Seite bis zur Datei, mit einem kurzen Song (die kleinste Form bei 200 bpm, etwa eine Minute).
import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { test, expect, answered, fromSession, settled } from './fixture.js';

test.use({ locale: 'de-DE' });
test.setTimeout(180_000);

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.evaluate(async () => {
    const { send } = await import('./session.js');
    await send({ action: 'setFormTarget', bars: 24 }); // die kleinste Zielgröße
    await send({ action: 'setTempo', bpm: 200, from: 'play' });
  });
  await answered(page);
  await page.locator('#tune-btn').click();
});

const files = (app) => readdirSync(app.saved);

test('Export… öffnet den Dialog: MP4 mit Auflösung bis 4K, MP3 mit Qualität; die Infozeile nennt Länge und Größe', async ({ page }) => {
  await page.locator('#play-export').click();
  const dialog = page.locator('#export-dialog');
  await expect(dialog).toBeVisible();
  await expect(dialog.locator('#export-height option')).toHaveText(['720p (1280 × 720)', '1080p (1920 × 1080)', '1440p (2560 × 1440)', '4K (3840 × 2160)']);
  await expect(dialog.locator('#export-fps option')).toHaveText(['30 Bilder/s', '60 Bilder/s']);
  await expect(dialog.locator('#export-info')).toHaveText(/^Song \d+:\d\d · etwa \d+ MB$/);
  // Kompression: nach Qualität ist voreingestellt; die feste Datenrate gibt eine größere Datei
  await expect(dialog.locator('#export-compression option')).toHaveText(['Nach Qualität (klein)', 'Feste Datenrate (groß)']);
  await expect(dialog.locator('#export-compression')).toHaveValue('quality');
  const mb = async () => Number((await dialog.locator('#export-info').textContent()).match(/etwa (\d+) MB/)[1]);
  const small = await mb();
  await dialog.locator('#export-compression').selectOption('rate');
  expect(await mb()).toBeGreaterThan(small * 3);
  await dialog.locator('#export-compression').selectOption('quality');
  await dialog.locator('#export-height').selectOption('2160');
  await expect(dialog.locator('#export-info')).toContainText('4K braucht einige Minuten');
  await dialog.locator('[data-format="mp3"]').click();
  await expect(dialog.locator('#export-mp4')).toBeHidden();
  await expect(dialog.locator('#export-kbps')).toHaveValue('192');
  // der Ausklang gehört zur Länge: 2 s, bei der Ballade so lang wie ihr Hall
  const shown = async () => { const [, m, s] = (await dialog.locator('#export-info').textContent()).match(/^Song (\d+):(\d\d)/); return Number(m) * 60 + Number(s); };
  const length = async () => { const { beats, bpm } = await fromSession(page, 'lanes'); return (beats * 60) / bpm; };
  expect(await shown()).toBe(Math.floor(await length() + 2));
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'setStyle', style: 'ballad', from: 'start' }));
  await answered(page);
  await expect.poll(async () => await shown() - await length()).toBeGreaterThan(3);
  expect(await shown()).toBe(Math.floor(await length() + 4));
  await page.keyboard.press('Escape');
  await expect(dialog).toBeHidden();
});

// Spitzen je 20 ms der MP3, 30 ab 0,2 s vor dem Songende (2 s vor dem Ende der Datei)
const endPeaks = (page, bytes) => page.evaluate(async (text) => {
  const audio = await new OfflineAudioContext(2, 1, 48000).decodeAudioData(Uint8Array.from(atob(text), (c) => c.charCodeAt(0)).buffer);
  const x = audio.getChannelData(0), from = audio.length - 2.2 * 48000;
  return Array.from({ length: 30 }, (_, i) => x.subarray(from + i * 960, from + (i + 1) * 960).reduce((most, v) => Math.max(most, Math.abs(v)), 0));
}, bytes.toString('base64'));
const alone = async (page, wanted) => { // nur diese Schicht klingt
  await page.evaluate(async (only) => {
    const { send, session } = await import('./session.js');
    for (const [layer, on] of Object.entries(session.state.track.layers)) if (on !== (layer === only)) await send({ action: 'toggleMute', layer });
  }, wanted);
  await answered(page);
};

test('MP3: der Fortschritt läuft bis „Gespeichert.“, im Ordner liegt genau die MP3 mit dem Namen des Stils und der Tonart', async ({ page, app }) => {
  await alone(page, 'pad'); // ihr letzter Ton klingt nach dem letzten Takt aus
  await page.locator('#play-export').click();
  await page.locator('[data-format="mp3"]').click();
  await page.locator('#export-go').click();
  await expect(page.locator('#export-go')).toBeDisabled();
  await expect(page.locator('#export-phase')).toHaveText('Gespeichert.', { timeout: 120_000 });
  await expect(page.locator('#export-cancel')).toHaveText('Schließen');
  const names = files(app);
  expect(names).toHaveLength(1);
  expect(names[0]).toMatch(/^.+ [A-G][#b]?m?\.mp3$/);
  // eine Minute bei 192 kbit/s: etwa 1,4 MB; eine MP3 beginnt mit einem ID3-Kopf oder einem Rahmen (0xFFFx)
  const bytes = readFileSync(join(app.saved, names[0]));
  expect(bytes.length).toBeGreaterThan(500_000);
  expect(bytes.subarray(0, 3).toString() === 'ID3' || (bytes[0] === 0xff && (bytes[1] & 0xe0) === 0xe0)).toBe(true);
  // nach dem letzten Takt klingt der letzte Ton aus, statt abzubrechen
  const peaks = await endPeaks(page, bytes);
  const before = Math.max(...peaks.slice(0, 10)), after = Math.max(...peaks.slice(13, 16)); // 60 bis 120 ms danach (die MP3 kommt etwa 25 ms später)
  expect(after, `Spitzen je 20 ms um das Songende: ${peaks.map((p) => p.toFixed(2)).join(' ')}`).toBeGreaterThan(before * 0.45);
});

test('MP3: nach dem letzten Takt schlägt nichts mehr an, auch nicht die Eins des nächsten Durchlaufs', async ({ page, app }) => {
  await alone(page, 'drums');
  await page.locator('#play-export').click();
  await page.locator('[data-format="mp3"]').click();
  await page.locator('#export-go').click();
  await expect(page.locator('#export-phase')).toHaveText('Gespeichert.', { timeout: 120_000 });
  const peaks = await endPeaks(page, readFileSync(join(app.saved, files(app)[0])));
  const strikes = peaks.filter((p, i) => i > 10 && p > 1.5 * Math.max(...peaks.slice(i - 3, i)) + 0.05); // ein Anschlag: lauter als die 60 ms davor
  expect(strikes, `Spitzen je 20 ms um das Songende: ${peaks.map((p) => p.toFixed(2)).join(' ')}`).toEqual([]);
});

test('MP4 in 720p: gespeichert als MP4 (ftyp), mit Bild und Ton', async ({ page, app }) => {
  await page.locator('#play-export').click();
  await page.locator('#export-height').selectOption('720');
  await page.locator('#export-go').click();
  await expect(page.locator('#export-phase')).toHaveText(/^Video wird erstellt …/, { timeout: 60_000 });
  await expect(page.locator('#export-phase')).toHaveText('Gespeichert.', { timeout: 170_000 });
  const names = files(app);
  expect(names).toHaveLength(1);
  expect(names[0]).toMatch(/\.mp4$/);
  const bytes = readFileSync(join(app.saved, names[0]));
  expect(bytes.subarray(4, 8).toString()).toBe('ftyp');
  expect(statSync(join(app.saved, names[0])).size).toBeGreaterThan(200_000);
});

test('Abbrechen hält einen laufenden Export an: „Abgebrochen.“, keine Datei, auch keine halbe', async ({ page, app }) => {
  await page.locator('#play-export').click();
  await page.locator('#export-height').selectOption('2160');
  await page.locator('#export-go').click();
  await expect(page.locator('#export-phase')).toHaveText(/^Video wird erstellt …/, { timeout: 60_000 });
  await page.locator('#export-cancel').click();
  await expect(page.locator('#export-phase')).toHaveText('Abgebrochen.', { timeout: 30_000 });
  expect(files(app)).toEqual([]);
  // der Dialog geht danach zu, ein neuer Export beginnt wieder bei den Einstellungen
  await page.locator('#export-cancel').click();
  await expect(page.locator('#export-dialog')).toBeHidden();
  await page.locator('#play-export').click();
  await expect(page.locator('#export-progress')).toBeHidden();
  await expect(page.locator('#export-go')).toBeEnabled();
});

test('ein Export läuft neben der Arbeit her: Esc schließt nur den Dialog, die Taste zeigt den Stand, auch nach einem Seitenwechsel; am Ende steht das Ergebnis darin', async ({ page, app }) => {
  const button = page.locator('#play-export'), dialog = page.locator('#export-dialog');
  const head = async () => [(await page.locator('.play-head').boundingBox()).height, (await button.boundingBox()).width];
  const height = await head();
  await button.click();
  await page.locator('#export-height').selectOption('720');
  await page.locator('#export-go').click();
  await expect(page.locator('#export-phase')).toHaveText(/^Video wird erstellt …/, { timeout: 60_000 });
  await page.keyboard.press('Escape');
  await expect(dialog).toBeHidden();
  await expect(button).toHaveText(/^\d+ %$/);
  expect(await head(), 'die Kopfleiste bleibt, wie sie ist').toEqual(height);
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'setTempo', bpm: 90, from: 'play' })); // der Song des Exports ist eine Kopie
  await answered(page);
  await page.goto(new URL('/app/track.html', page.url()).href);
  await page.goto(new URL('/app/index.html', page.url()).href);
  await expect(page.locator('#go')).toHaveText(/\S/);
  await page.locator('#tune-btn').click();
  await expect(button).toHaveText(/^\d+ %$/);
  await button.click(); // zurück zum Stand
  await expect(page.locator('#export-phase')).toHaveText(/^Video wird erstellt …/);
  await expect(page.locator('#export-go')).toBeHidden();
  await page.locator('#export-hide').click();
  await expect(dialog).toBeHidden();
  await expect(button).toHaveText('Fertig', { timeout: 170_000 });
  await expect(button).toHaveAccessibleName('Export: Fertig');
  await expect(page.locator('#export-said')).toHaveText('Export: Fertig');
  expect(await head()).toEqual(height);
  expect(files(app).filter((f) => f.endsWith('.mp4'))).toHaveLength(1);
  await button.click();
  await expect(page.locator('#export-phase')).toHaveText('Gespeichert.');
  await page.keyboard.press('Escape');
  await expect(button).toHaveText('Export…');
  await button.click(); // und wieder die Einstellungen
  await expect(page.locator('#export-progress')).toBeHidden();
  await expect(page.locator('#export-go')).toBeEnabled();
});

test('endet der Export auf einer anderen Seite, steht das Ergebnis nach der Rückkehr da, bis man es angesehen hat', async ({ page, app }) => {
  const button = page.locator('#play-export');
  const away = async () => {
    await page.goto(new URL('/app/track.html', page.url()).href);
    if (!files(app).some((f) => f.endsWith('.mp3'))) await expect.poll(() => files(app).filter((f) => f.endsWith('.mp3')).length, { timeout: 120_000 }).toBe(1);
    await page.waitForTimeout(500);
    await page.goto(new URL('/app/index.html', page.url()).href);
    await expect(page.locator('#go')).toHaveText(/\S/);
    await page.locator('#tune-btn').click();
  };
  await button.click();
  await page.locator('[data-format="mp3"]').click();
  await page.locator('#export-go').click();
  await expect(page.locator('#export-hide')).toBeFocused();
  await expect(page.locator('#export-phase')).not.toHaveText('Speicherort wählen …');
  await away();
  await expect(button).toHaveText('Fertig');
  await away(); // noch nicht angesehen
  await expect(button).toHaveText('Fertig');
  await button.click();
  await expect(page.locator('#export-phase')).toHaveText('Gespeichert.');
  await page.locator('#export-cancel').click();
  await expect(button).toHaveText('Export…'); // das Schließen kommt erst nach dem Klick an
  await settled(page); // was die Seite im Augenblick des Wechsels schickt, kann verloren gehen; so schnell wechselt niemand
  await away();
  await expect(button).toHaveText('Export…');
});

test('Schließen der App fragt, solange ein Export läuft: weiter exportieren lässt ihn laufen, beenden bricht ihn ab', async ({ page, app }) => {
  const dialog = page.locator('#export-dialog'), phase = page.locator('#export-phase');
  await page.locator('#play-export').click();
  await page.locator('#export-height').selectOption('2160');
  await page.locator('#export-go').click();
  await expect(phase).toHaveText(/^Video wird erstellt …/, { timeout: 60_000 });
  app.askToClose(1); // Weiter exportieren
  await expect(phase).toHaveText(/^Video wird erstellt …/);
  await page.locator('#export-cancel').click();
  await expect(phase).toHaveText('Abgebrochen.', { timeout: 30_000 });
  await expect(page.locator('#export-cancel')).toBeFocused();
  await page.locator('#export-cancel').click();
  await expect(dialog).toBeHidden();
  await page.locator('#play-export').click();
  await page.locator('#export-go').click();
  await expect(phase).toHaveText(/^Video wird erstellt …/, { timeout: 60_000 });
  await app.close(0); // Beenden
  expect(files(app)).toEqual([]);
});

test('Abbrechen, bevor der Export läuft, gilt auch: kein Export, keine Datei; bis der Speicherort feststeht, sagt der Dialog das', async ({ page, app }) => {
  await page.locator('#play-export').click();
  const said = await page.evaluate(() => { // beides, bevor die Hülle antwortet
    document.getElementById('export-go').click();
    const phase = document.getElementById('export-phase').textContent;
    document.getElementById('export-cancel').click();
    return phase;
  });
  expect(said).toBe('Speicherort wählen …');
  await expect(page.locator('#export-phase')).toHaveText('Abgebrochen.', { timeout: 10_000 });
  await expect(page.locator('#export-go')).toBeEnabled();
  expect(files(app)).toEqual([]);
});
