// Der Synth nach Model-D-Art auf Bass, Akkorden, Pad und Lead (synth-panel.js; docs/superpowers/plans/2026-12-20-synth-model-d.md, Aufgabe 9): mit der Stimme
// „Synth (Model D)“ erscheinen im Modul die Anzeige (statt der Amp-Anzeige) und die Schnellregler (statt der Klangknöpfe der Schicht); die Anzeige
// öffnet das Fenster mit der ganzen Front. Presets wählen, Werte drehen („geändert“, die Hüllkurven-Zeichnung läuft mit), zurücksetzen, eigene
// Presets speichern, umbenennen, löschen („(gelöscht)“), anhören, ein Dreh ohne Wiedergabe spielt die Vorhör-Note; Tastatur, Breite, Englisch.
import { test, expect, answered, chooseLanguage, fromSession } from './fixture.js';
import { openSetup } from './style-helpers.js';

test.use({ locale: 'de-DE' });

const act = (page, action) => page.evaluate((a) => import('./session.js').then((m) => m.send(a)), action);
const panel = (page) => page.locator('#synth-panel');
async function synthBass(page) {
  await page.setViewportSize({ width: 1280, height: 720 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await openSetup(page); // die Einstellen-Seite mit den Modulen
  await act(page, { action: 'setVoice', layer: 'bass', id: 'modeld', variant: 'mono' });
  await answered(page);
}

test('Modul: Anzeige und Schnellregler statt Amp-Anzeige und Klangknöpfen; die Anzeige öffnet das Fenster', async ({ page }) => {
  await synthBass(page);
  await expect(page.locator('#synth-chip-bass')).toBeVisible();
  await expect(page.locator('#synth-chip-bass')).toContainText('Synth Funk-Bass');
  await expect(page.locator('#amp-chip-bass')).toBeHidden();
  for (const key of ['cutoff', 'emphasis', 'contour']) await expect(page.locator(`#synth-quick-bass-${key}`)).toBeAttached();
  await expect(page.locator('.knob-cell:has(#synth-quick-bass-cutoff)')).toBeVisible();
  await expect(page.locator('.knob-cell:has(#timbre-bass-sub)')).toBeHidden();
  await expect(page.locator('.knob-cell:has(#timbre-bass-fuzz)')).toBeVisible(); // die Effekte bleiben
  await page.locator('#synth-chip-bass').click();
  await expect(panel(page)).toBeVisible();
  await expect(panel(page).locator('h2')).toHaveText('Bass · Synth');
  // zurück auf Samples: alles wie vorher
  await page.keyboard.press('Escape');
  await act(page, { action: 'setVoice', layer: 'bass', id: 'sample', variant: 'finger' });
  await answered(page);
  await expect(page.locator('#synth-chip-bass')).toBeHidden();
  await expect(page.locator('#amp-chip-bass')).toBeVisible();
  await expect(page.locator('.knob-cell:has(#timbre-bass-sub)')).toBeVisible();
});

test('Akkorde und Pad: Anzeige, eigene Schnellregler, eigene Reiter und der Chorus, den Bass und Lead nicht haben', async ({ page }) => {
  await synthBass(page);
  for (const [layer, quick, own, name, count] of [['chords', ['cutoff', 'emphasis', 'contour'], 'brightness', 'Akkorde', 5], ['pad', ['cutoff', 'emphasis', 'chorus'], 'attack', 'Pad', 5]]) {
    await act(page, { action: 'setVoice', layer, id: 'modeld', variant: 'poly' });
    await answered(page);
    await expect(page.locator(`#voice-${layer} option:checked`)).toHaveText(/Model D/);
    const chip = page.locator(`#synth-chip-${layer}`);
    await expect(chip).toBeVisible();
    await expect(page.locator(`#amp-chip-${layer}`)).toBeHidden();
    await expect(page.locator(`.knob-cell:has(#timbre-${layer}-${own})`)).toBeHidden();
    const at = [];
    for (const key of quick) {
      const cell = page.locator(`.knob-cell:has(#synth-quick-${layer}-${key})`);
      await expect(cell).toBeVisible();
      at.push(await cell.boundingBox());
    }
    expect(at[0].x).toBeLessThan(at[1].x);
    expect(at[1].x).toBeLessThan(at[2].x);
    expect(Math.abs(at[0].y - at[2].y)).toBeLessThan(2);
    await chip.click();
    await expect(panel(page).locator('h2')).toHaveText(`${name} · Synth`);
    await expect(panel(page).locator('.synth-tab.on')).toHaveText(`${name} · ${count}`);
    await expect(panel(page).locator('#synth-preset option')).toHaveCount(count);
    await expect(panel(page).locator('#synth-chorus')).toBeVisible();
    await panel(page).locator('#synth-chorus').focus();
    const was = (await fromSession(page, 'state')).synths[layer].values.chorus;
    await page.keyboard.press(was < 10 ? 'ArrowUp' : 'ArrowDown');
    await expect.poll(async () => (await fromSession(page, 'state')).synths[layer].values.chorus).not.toBe(was);
    await page.keyboard.press('Escape');
    await expect(chip).toBeFocused();
  }
  await page.locator('#synth-chip-bass').click();
  await expect(panel(page).locator('.synth-tab')).toHaveText([/^Bass · /, 'Akkorde · 5', 'Pad · 5', /^Lead · /, /^Eigene · /]);
  await expect(panel(page).locator('#synth-chorus')).toBeHidden();
});

test('Presets, drehen, geändert, Hüllkurven-Zeichnung, zurücksetzen', async ({ page }) => {
  await synthBass(page);
  await page.locator('#synth-chip-bass').click();
  await panel(page).locator('#synth-preset').selectOption('factory:sub-bass');
  await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.preset.id).toBe('sub-bass');
  await expect(panel(page).locator('.synth-changed')).toHaveText('');
  // ein Schnellregler im Modul: derselbe Wert im Fenster, „geändert“
  await page.keyboard.press('Escape');
  await expect(panel(page)).toBeHidden(); // das Schließen gibt den Fokus an die Anzeige zurück: erst danach den Regler nehmen
  await expect(page.locator('#synth-chip-bass')).toBeFocused();
  await expect(async () => { // unter Last kommt das „close“ des Fensters erst jetzt und holt den Fokus noch einmal an die Anzeige
    await page.locator('#synth-quick-bass-cutoff').focus();
    await page.keyboard.press('ArrowDown'); // der Sub-Bass steht ganz offen (+5)
    await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.values.cutoff, { timeout: 1000 }).toBeLessThan(5);
  }).toPass();
  await page.locator('#synth-chip-bass').click();
  await expect(panel(page).locator('.synth-changed')).toHaveText('geändert');
  await expect(panel(page).locator('output[for="synth-cutoff"]')).toHaveText(/^[+-]?\d/);
  // die Hüllkurven-Zeichnung läuft mit
  const shape = panel(page).locator('.synth-env-shape path').first();
  const before = await shape.getAttribute('d');
  await panel(page).locator('#synth-fDecay').focus();
  for (let i = 0; i < 40; i++) await page.keyboard.press('ArrowUp');
  await answered(page);
  expect(await shape.getAttribute('d')).not.toBe(before);
  // eine Wahl und ein Schalter
  await panel(page).locator('#synth-osc1Wave [data-value="narrow"]').click();
  await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.values.osc1Wave).toBe('narrow');
  await panel(page).locator('#synth-noiseOn').click();
  await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.values.noiseOn).toBe(true);
  await panel(page).locator('#synth-reset').click();
  await expect(panel(page).locator('.synth-changed')).toHaveText('');
  expect((await fromSession(page, 'state')).synths.bass.values.osc1Wave).toBe((await fromSession(page, 'tables')).SYNTH.presets.find((p) => p.id === 'sub-bass').values.osc1Wave);
});

// der Zeiger eines Knopfs steht, wo der Wert ihn hinstellt (-135° bis 135°)
const turned = (page, id) => page.locator(`.knob:has(#${id})`).evaluate((k) => {
  const i = k.querySelector('input'), at = Number(/rotate\(([-\d.]+)/.exec(k.querySelector('g').getAttribute('transform'))[1]);
  return Math.abs(at - (-135 + 270 * (Number(i.value) - Number(i.min)) / (Number(i.max) - Number(i.min))));
});
test('das Fenster öffnet mit den Knöpfen auf ihren Werten, auch ohne Wiedergabe und nach einer anderen Schicht', async ({ page }) => {
  await synthBass(page);
  await act(page, { action: 'setVoice', layer: 'pad', id: 'modeld', variant: 'poly' });
  await answered(page);
  for (const layer of ['bass', 'pad']) {
    await page.locator(`#synth-chip-${layer}`).click();
    for (const key of ['volume', 'cutoff', 'mix1', 'fDecay']) expect(await turned(page, `synth-${key}`)).toBeLessThan(0.5);
    await page.keyboard.press('Escape');
  }
});

test('eigene Presets: speichern, umbenennen, löschen; danach „(gelöscht)“', async ({ page }) => {
  await synthBass(page);
  await page.locator('#synth-chip-bass').click();
  await panel(page).locator('#synth-save').click();
  await panel(page).locator('#synth-name').fill('Mein Bass');
  await page.keyboard.press('Enter');
  await expect.poll(async () => (await fromSession(page, 'derived')).synthUser.map((p) => p.name)).toEqual(['Mein Bass']);
  await expect(panel(page).locator('.synth-tab.on')).toHaveText('Eigene · 1');
  await expect(panel(page).locator('#synth-preset option:checked')).toHaveText('Mein Bass');
  await panel(page).locator('#synth-more').click();
  await panel(page).locator('.synth-menu button', { hasText: 'Umbenennen' }).click();
  await panel(page).locator('#synth-name').fill('Neu');
  await page.keyboard.press('Enter');
  await expect.poll(async () => (await fromSession(page, 'derived')).synthUser.map((p) => p.name)).toEqual(['Neu']);
  await panel(page).locator('#synth-more').click();
  await panel(page).locator('.synth-menu button', { hasText: 'Löschen' }).click();
  await expect(panel(page).locator('.synth-edit')).toContainText('„Neu“ löschen?');
  await panel(page).locator('.synth-edit button', { hasText: 'Löschen' }).click();
  await expect.poll(async () => (await fromSession(page, 'derived')).synthUser).toEqual([]);
  await expect(panel(page).locator('.synth-changed')).toHaveText('(gelöscht)');
  await expect(panel(page).locator('#synth-reset')).toBeDisabled();
  await page.keyboard.press('Escape');
  await expect(page.locator('#synth-chip-bass')).toContainText('(gelöscht)');
});

test('Doppelklick setzt einen Regler auf den Wert des Presets zurück, auch eines eigenen, und ein Schnellregler ebenso', async ({ page }) => {
  await synthBass(page);
  await page.locator('#synth-chip-bass').click();
  await panel(page).locator('#synth-save').click();
  await panel(page).locator('#synth-name').fill('Mein Bass');
  await page.keyboard.press('Enter');
  await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.preset.source).toBe('user');
  const saved = (await fromSession(page, 'state')).synths.bass.values;
  await panel(page).locator('#synth-volume').focus();
  for (let i = 0; i < 5; i++) await page.keyboard.press('ArrowDown');
  await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.values.volume).not.toBe(saved.volume);
  await panel(page).locator('.knob:has(#synth-volume)').dblclick();
  await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.values.volume).toBe(saved.volume);
  await page.keyboard.press('Escape');
  await expect(panel(page)).toBeHidden();
  await page.locator('#synth-quick-bass-emphasis').focus();
  for (let i = 0; i < 5; i++) await page.keyboard.press('ArrowUp');
  await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.values.emphasis).not.toBe(saved.emphasis);
  await page.locator('.knob:has(#synth-quick-bass-emphasis)').dblclick();
  await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.values.emphasis).toBe(saved.emphasis);
});

test('spielt die Schicht keinen Synth mehr, schließt das Fenster und der Fokus geht an die Stimmenwahl', async ({ page }) => {
  await synthBass(page);
  await page.locator('#synth-chip-bass').click();
  await expect(panel(page)).toBeVisible();
  await act(page, { action: 'setVoice', layer: 'bass', id: 'sample', variant: 'finger' });
  await expect(panel(page)).toBeHidden();
  await expect(page.locator('#voice-bass')).toBeFocused();
});

test('anhören und stoppen; ein Dreh ohne Wiedergabe spielt die Vorhör-Note, höchstens alle 0,3 s', async ({ page }) => {
  await synthBass(page);
  await page.locator('#synth-chip-bass').click();
  await panel(page).locator('#synth-probe').click();
  await expect.poll(async () => (await fromSession(page, 'engine')).playing).toBe(true);
  await expect(panel(page).locator('#synth-probe')).toHaveText('■ Stopp');
  await panel(page).locator('#synth-probe').click();
  await expect.poll(async () => (await fromSession(page, 'engine')).playing).toBe(false);
  await expect(panel(page).locator('#synth-probe')).toHaveText('▶ Anhören');
  // die Noten zählen, die die Seite schickt: fünf schnelle Drehs, höchstens zwei Noten
  await page.evaluate(() => {
    const backend = window.__JUCE__.backend, emit = backend.emitEvent.bind(backend);
    window.notes = 0;
    backend.emitEvent = (name, m) => { if (m?.type === 'note') window.notes++; return emit(name, m); };
  });
  await panel(page).locator('#synth-cutoff').focus();
  for (let i = 0; i < 5; i++) await page.keyboard.press('ArrowUp');
  const notes = await page.evaluate(() => window.notes);
  expect(notes).toBeGreaterThanOrEqual(1);
  expect(notes).toBeLessThanOrEqual(2);
});

test('Tastatur, Breite und Englisch: Escape schließt und gibt den Fokus zurück, kein waagerechtes Scrollen, keine rohen Schlüssel', async ({ page }) => {
  await synthBass(page);
  await page.locator('#synth-chip-bass').focus();
  await page.keyboard.press('Enter');
  await expect(panel(page)).toBeVisible();
  const widths = await panel(page).evaluate((d) => [d.scrollWidth, d.clientWidth, document.documentElement.scrollWidth, document.documentElement.clientWidth]);
  expect(widths[0]).toBeLessThanOrEqual(widths[1]);
  expect(widths[2]).toBeLessThanOrEqual(widths[3]);
  // eine Wahl mit den Pfeiltasten
  await panel(page).locator('#synth-osc2Range .synth-seg-btn[aria-checked="true"]').focus();
  const was = (await fromSession(page, 'state')).synths.bass.values.osc2Range;
  await page.keyboard.press('ArrowRight');
  await expect.poll(async () => (await fromSession(page, 'state')).synths.bass.values.osc2Range).not.toBe(was);
  await page.keyboard.press('Escape');
  await expect(panel(page)).toBeHidden();
  await expect(page.locator('#synth-chip-bass')).toBeFocused();
  await chooseLanguage(page, 'en');
  await page.locator('#synth-chip-bass').click();
  const text = await panel(page).innerText();
  expect(text).not.toMatch(/synth\.|hint\./);
  expect(text).toMatch(/oscillators/i); // die Leiste setzt Großbuchstaben (CSS)
  await chooseLanguage(page, 'de');
});

test('die automatische Wahl: ein vom Stil gewürfelter Synth-Bass zeigt „vom Stil gewählt“', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 720 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await act(page, { action: 'setNamSettings', auto: true });
  await act(page, { action: 'start', variant: 1 }); // Funk würfelt auf Variante 1 einen Synth-Bass (test_logic.cpp)
  await answered(page);
  await openSetup(page);
  await expect(page.locator('#synth-chip-bass')).toBeVisible();
  await page.locator('#synth-chip-bass').click();
  await expect(panel(page).locator('.synth-auto')).toHaveText('vom Stil gewählt');
});

test('jede Wahl mit den Pfeiltasten, jeder Regler mit einem Namen', async ({ page }) => {
  await synthBass(page);
  await page.locator('#synth-chip-bass').click();
  const values = async () => (await fromSession(page, 'state')).synths.bass.values;
  for (const [group, read] of [['#synth-kbd', (v) => `${v.kbd1} ${v.kbd2}`], ['#synth-noisePink', (v) => String(v.noisePink)]]) {
    const was = read(await values());
    await panel(page).locator(`${group} [aria-checked="true"]`).focus();
    await page.keyboard.press('ArrowRight');
    await expect.poll(async () => read(await values())).not.toBe(was);
    await expect(panel(page).locator(`${group} [aria-checked="true"]`)).toBeFocused();
    await page.keyboard.press('ArrowLeft');
    await expect.poll(async () => read(await values())).toBe(was);
  }
  const nameless = await panel(page).locator('input[type=range]').evaluateAll((all) => all.filter((i) => !(i.getAttribute('aria-label') || i.labels[0]?.textContent)).map((i) => i.id));
  expect(nameless).toEqual([]);
  await expect(panel(page).locator('#synth-mix1')).toHaveAttribute('aria-label', 'Pegel Oszillator 1');
});

test('ein offenes „Umbenennen“ schließt, wenn ein anderes Preset gewählt wird; ein Name zum Speichern bleibt', async ({ page }) => {
  await synthBass(page);
  await page.locator('#synth-chip-bass').click();
  for (const name of ['A', 'B']) {
    await panel(page).locator('#synth-save').click();
    await panel(page).locator('#synth-name').fill(name);
    await page.keyboard.press('Enter');
    await expect(panel(page).locator('#synth-preset option:checked')).toHaveText(name);
  }
  await panel(page).locator('#synth-more').click();
  await panel(page).locator('.synth-menu button', { hasText: 'Umbenennen' }).click();
  await expect(panel(page).locator('#synth-name')).toHaveValue('B');
  await panel(page).locator('#synth-preset').selectOption({ label: 'A' });
  await expect(panel(page).locator('.synth-edit')).toBeHidden();
  await panel(page).locator('#synth-save').click();
  await panel(page).locator('#synth-name').fill('C');
  await panel(page).locator('#synth-preset').selectOption({ label: 'B' });
  await answered(page);
  await expect(panel(page).locator('#synth-name')).toHaveValue('C');
  expect((await fromSession(page, 'derived')).synthUser.map((p) => p.name)).toEqual(['A', 'B']);
});

test('Anhören, während ein Song läuft: der Knopf bleibt „Stopp“, bis die Probe selbst zu Ende ist', async ({ page }) => {
  await synthBass(page);
  await page.locator('#synth-chip-bass').click();
  await page.evaluate(() => { // die Probe geht nicht zur Hülle, und was die Engine meldet, sagt der Test
    const backend = window.__JUCE__.backend, emit = backend.emitEvent.bind(backend), told = backend.emitByBackend.bind(backend);
    backend.emitEvent = (name, m) => { if (m?.type !== 'probe') return emit(name, m); window.probeSeq = m.seq; return undefined; };
    backend.emitByBackend = (name, m) => { if (name !== 'engine') told(name, m); };
    window.says = (m) => told('engine', JSON.stringify(m));
  });
  const probe = panel(page).locator('#synth-probe');
  await probe.click();
  await page.evaluate(() => { window.says({ playing: true, beats: 12 }); window.says({ playing: false }); });
  await expect(probe).toHaveAttribute('aria-pressed', 'true');
  await page.evaluate(() => window.says({ playing: true, preview: window.probeSeq }));
  await expect(probe).toHaveAttribute('aria-pressed', 'true');
  await page.evaluate(() => window.says({ playing: false }));
  await expect(probe).toHaveAttribute('aria-pressed', 'false');
});

test('gesperrte Dateien: das Fenster sagt, dass die eigenen Presets nicht gelesen sind, die NAM-Verwaltung ihre Tags und Einstellungen', async ({ app }) => {
  const { mkdirSync, rmSync } = await import('node:fs');
  const { join } = await import('node:path');
  for (const name of ['synth.json', 'nam.json']) { // ein Ordner dieses Namens: nicht lesbar
    rmSync(join(app.folder, name), { force: true });
    mkdirSync(join(app.folder, name));
  }
  const page = await app.restart();
  await page.locator('#nam-manager-btn').click();
  await expect(page.locator('#nam-manager .nam-note')).toContainText('ließen sich nicht lesen');
  await page.keyboard.press('Escape');
  await synthBass(page);
  await page.locator('#synth-chip-bass').click();
  await expect(panel(page).locator('.synth-storage')).toContainText('Synth-Presets ließen sich nicht lesen');
});
