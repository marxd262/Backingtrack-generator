// Akkordfarbe der Stil-Vorlagen auf der Spielseite (echte Seite der App): der Stil bringt seine Farbe mit, variety wählt
// in etwa jeder vierten Variante die Ausweichfarbe, eine selbst gewählte Farbe bleibt.
// Portiert aus tests/e2e/style-color.spec.js: die App lädt ihre Seite; was der Test aus src/core rechnete (die Farbe des Stils, die Folge des
// Seeds in einer Farbe), rechnet der Kern der App (core.js); AudioContexts und Instrumentensätze zählt count-helpers.js.
import { test, expect, answered, fromSession } from './fixture.js';
import { addChordByName, barName, barsOfA, oneProgression } from './chord-helpers.js';
import { chooseStyle } from './style-helpers.js';
import { contexts, countContexts, sets } from './count-helpers.js';
import { core } from './core.js';

const AM = { root: 'A', mode: 'minor' };

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await countContexts(page);
  await page.locator('#tune-btn').click();
  await expect(page.locator('#play')).toBeVisible();
  await expect(page.locator('#rack')).toBeVisible(); // Feintuning öffnet den Zustand Einstellen
  await oneProgression(page); // das Modul zeigt die Takte des ganzen Songs
});

const chooseColor = (page, id) => page.locator('#color-select').selectOption(id); // die Farbe ist eine Auswahl (#color-select)
// gelesen, wenn die Seite die Antworten auf ihre Aktionen zeigt (die Seite der Web-App zeichnet sofort)
const shown = async (page) => { await answered(page); return page.locator('#progression button').allTextContents(); };
const seedOf = async (page) => { await answered(page); return Number(await page.locator('#variant').inputValue()); };
const pressedColor = async (page) => { await answered(page); return page.locator('#color-select').inputValue(); };
// die Farbe des Stils für den Seed (styleChordColor mit variety): der Stil in einer frischen Sitzung auf dem Seed, gewählt wie mit der Karte der
// Startseite (sie löst auch auf dem Stil, der schon gilt, aus: so kann core() eine Ablehnung erkennen)
const styleColor = (id, seed) => core([{ action: 'start', variant: seed }, { action: 'setStyle', style: id, from: 'start' }]).at(-1).chordColor;
// erwartete Folge: die vom Seed erzeugten Dreiklänge in der Farbe (eine frische Sitzung auf dem Seed in der Tonart; ihre Folge A, die eine der Seite; die Namen
// der Tonart aus derived()) (die Folge hängt am Stil: jeder Stil hat seine Vorlagen; ohne `style` der der Startseite, Funk)
const expected = async (page, key, seed, c, style) => {
  const steps = [{ action: 'start', variant: seed }, ...(style ? [{ action: 'setStyle', style, from: 'start' }] : []), ...(key.root === 'A' ? [] : [{ action: 'setRoot', root: key.root, from: 'play' }]),
    { action: 'setChordColor', color: c }];
  const { chordOptions } = await fromSession(page, 'derived');
  return barsOfA(core(steps).at(-1).track).map((b) => barName(b, (chord) => chordOptions.find((o) => o.root === chord.root)?.names[chord.quality]));
};

test('Stil Blues setzt seine Farbe und seine Folge, Funk bringt seine eigenen zurück', async ({ page }) => {
  await chooseStyle(page, 'blues');
  const seed = await seedOf(page);
  const c = styleColor('blues', seed);
  expect(await pressedColor(page)).toBe(c);
  expect(await shown(page)).toEqual(await expected(page, AM, seed, c, 'blues'));
  await chooseStyle(page, 'funk');
  const f = styleColor('funk', seed);
  expect(await pressedColor(page)).toBe(f);
  expect(await shown(page)).toEqual(await expected(page, AM, seed, f, 'funk'));
});

test('Hardrock färbt auf Powerchords (oder Ausweichfarbe), jeder andere Stil auf seine Farbe', async ({ page }) => {
  await chooseStyle(page, 'hardrock');
  const seed = await seedOf(page);
  expect(await pressedColor(page)).toBe(styleColor('hardrock', seed));
  for (const id of ['rock', 'country', 'reggae', 'psych', 'dreamy']) {
    await chooseStyle(page, id);
    expect(await pressedColor(page), id).toBe(styleColor(id, seed)); // Rock mit Powerchords als Ausweichfarbe, die übrigen Dreiklänge
  }
});

test('eine von Hand geänderte Folge wird beim Stilwechsel umgefärbt, nicht neu erzeugt', async ({ page }) => {
  await chooseStyle(page, 'funk'); // vier Akkorde (der Blues hat zwölf: die Folge wäre voll, nichts angefügt)
  await addChordByName(page, 'G');
  const before = await shown(page);
  await chooseStyle(page, 'hardrock');
  const after = await shown(page);
  expect(after).toHaveLength(before.length);
  expect(after.at(-1)).toMatch(/^G(5)?$/); // Powerchord G5 oder, bei der Ausweichfarbe, der Dreiklang G
});

test('Variantenwechsel: Funk zeigt beide Farben, Blues nie eine andere als seine', async ({ page }) => {
  await chooseStyle(page, 'funk');
  const seen = new Set();
  for (let i = 0; i < 60; i++) {
    seen.add(await pressedColor(page));
    await page.locator('#variant-next').click();
  }
  expect([...seen].sort()).toEqual(['extended', 'groove']);
  await chooseStyle(page, 'blues');
  for (let i = 0; i < 12; i++) {
    expect(await pressedColor(page)).toBe('blues');
    await page.locator('#variant-next').click();
  }
});

// seit dem Halten (Entwurf 2026-12-08-mehrere-folgen, Setzung 8) gibt ein Stilwechsel die gewählte Farbe nicht mehr frei; freigegeben bringt der Stil seine
test('eine selbst gewählte Farbe bleibt über Variantenwechsel und Stilwechsel; freigegeben bringt der nächste Stil seine', async ({ page }) => {
  await chooseStyle(page, 'blues');
  await chooseColor(page, 'triads');
  for (let i = 0; i < 12; i++) {
    await page.locator('#variant-next').click();
    expect(await pressedColor(page)).toBe('triads');
  }
  await chooseStyle(page, 'blues');
  expect(await pressedColor(page)).toBe('triads');
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'toggleHold', field: 'color' }));
  await chooseStyle(page, 'blues');
  expect(await pressedColor(page)).toBe('blues');
});

test('während der Wiedergabe: Stilwahl bringt die Farbe live, ohne neuen Instrumentensatz', async ({ page }) => {
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  await chooseStyle(page, 'hardrock');
  expect(['power', 'triads']).toContain(await pressedColor(page));
  expect(await sets(page)).toBe(1);
  expect(await contexts(page)).toBe(1);
  await page.locator('#play-go').click();
});

test('Stil von der Startseite aus: dieselbe Farbe wie beim Laden des Werksprofils', async ({ page }) => {
  await page.locator('#play-back').click();
  await page.locator('#style-btn').click();
  await page.locator('#style-cards [data-style="poppunk"]').click();
  await page.locator('#tune-btn').click();
  expect(await pressedColor(page)).toBe(styleColor('poppunk', await seedOf(page)));
});
