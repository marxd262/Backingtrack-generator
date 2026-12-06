// Amp je Schicht (amp-panel.js; PROTOKOLL.md Abschnitte 3 und 4): oben links in den Modulen von Akkorden, Lead und Bass eine Anzeige, die ein
// Fenster mit Wähler und den Knöpfen Gain und Ton öffnet, beim Bass dazu Mix; die Module bleiben so hoch wie die anderen (layout.spec.js). Der Stil schlägt die Amps vor, die Wahl geht als Aktion an die Sitzung und als Feinwert amp/<Schicht> an den Player;
// bei einer Stimme ohne Amp (Orgel) ist alles gesperrt. Wie der Amp klingt, prüft btg_engine_tests (Abschnitt amp).
import { test, expect, answered, fromSession } from './fixture.js';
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
  for (const layer of ['drums', 'pad', 'percussion']) await expect(page.locator(`.instrument[data-layer="${layer}"] .amp-chip`)).toHaveCount(0);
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
  expect((await amps(page)).chords).toEqual({ preset: 'crunch', gain: 0.75, tone: 0.25 });
  await expect(page.locator('#amp-chords-gain')).toHaveAttribute('aria-valuetext', '12 dB');
  await expect(page.locator('#amp-chip-chords')).toHaveText('Amp Crunch');
  await open(page, 'bass');
  await page.locator('#amp-bass').selectOption('bassgrowl');
  await answered(page);
  await expect(page.locator('#amp-bass-mix')).toBeEnabled();
  await page.locator('#amp-bass-mix').fill('80');
  await answered(page);
  expect((await amps(page)).bass).toEqual({ preset: 'bassgrowl', gain: 0.5, tone: 0.5, mix: 0.8 });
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
