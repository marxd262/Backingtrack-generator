// Akkordfarbe der Spielseite (echte Seite der App): eine Einstellung, die die ganze Folge umfärbt und für neu erzeugte Folgen gilt; seit der Folge mit Schlössern eine
// Auswahl (#color-select) mit aufklappender Liste statt sechs Tasten (die Liste, das Schloss und das Halten prüft holds.spec.js).
// Portiert aus tests/e2e/chord-color.spec.js: die App lädt ihre Seite; was der Test aus src/core rechnete (die Folge des Seeds in einer Farbe),
// rechnet der Kern der App (core.js); gelesen wird, wenn die Seite die Antworten auf ihre Aktionen zeigt; AudioContexts zählt count-helpers.js;
// die Sprache wählt die Leiste der App.
import { test, expect, answered, chooseLanguage, fromSession, settled } from './fixture.js';
import { addChordByName, toOneChord, deleteChord, barName, barsOfA, plainProgression, oneProgression } from './chord-helpers.js';
import { contexts, countContexts } from './count-helpers.js';
import { core } from './core.js';

const RAW_KEY = /^(ui|tag|style|err|layer|scale|mode|category|view|group|timbre|chord|chordGroup|chordColor|groove|meter)\.[A-Za-z.]+$/;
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

const colorSelect = (page) => page.locator('#color-select');
const chooseColor = (page, id) => colorSelect(page).selectOption(id);
// dieselbe Farbe noch einmal: eine Auswahl meldet keine Wahl, die schon steht; die Aktion (was der Chip einst auslöste) schickt der Test selbst
const sendColor = (page, color) => page.evaluate(async (c) => (await import('./session.js')).send({ action: 'setChordColor', color: c }), color);
const progression = (page) => page.locator('#progression .chip');
// gelesen, wenn die Seite die Antworten auf ihre Aktionen zeigt (die Seite der Web-App zeichnet sofort)
const shown = async (page) => { await answered(page); return progression(page).allTextContents(); };
const count = async (page) => { await answered(page); return progression(page).count(); };
const seedOf = async (page) => { await answered(page); return Number(await page.locator('#variant').inputValue()); };
// die Farbe, die der Stil der Startseite (Funk) für den Seed bringt: seit die Stile färben, nicht mehr immer Dreiklänge
const startColor = (seed) => core([{ action: 'start', variant: seed }]).at(-1).chordColor;
// erwartete Folge: die vom Seed erzeugten Dreiklänge in der Farbe (eine frische Sitzung auf dem Seed in der Tonart; ihre Folge A, die eine der Seite; die Namen
// der Tonart aus derived())
const expected = async (page, key, seed, c) => {
  const steps = [{ action: 'start', variant: seed }, ...(key.root === 'A' ? [] : [{ action: 'setRoot', root: key.root, from: 'play' }]), { action: 'setChordColor', color: c }];
  const { chordOptions } = await fromSession(page, 'derived');
  return barsOfA(core(steps).at(-1).track).map((b) => barName(b, (chord) => chordOptions.find((o) => o.root === chord.root)?.names[chord.quality]));
};

test('sechs Farben in einer Auswahl, die Farbe des Stils steht am Anfang', async ({ page }) => {
  expect(await colorSelect(page).locator('option').allTextContents()).toEqual(['Dreiklänge', 'Septakkorde', 'Erweiterungen', 'Powerchords', 'Blues', 'Groove', 'Jazz 7', 'Jazz']);
  await answered(page);
  await expect(colorSelect(page)).toHaveValue(startColor(await seedOf(page)));
});

test('Septakkorde färben die Folge um, Dreiklänge stellen sie zurück', async ({ page }) => {
  const seed = await seedOf(page);
  expect(await shown(page)).toEqual(await expected(page, AM, seed, startColor(seed)));
  await chooseColor(page, 'sevenths');
  await answered(page);
  await expect(colorSelect(page)).toHaveValue('sevenths');
  expect(await shown(page)).toEqual(await expected(page, AM, seed, 'sevenths'));
  // sus2 ist erlaubt: die Würze „sus2 zu Hause“ setzt es auf den Grundakkord, und die Akkordfarbe ändert es nicht (music.json spices: susHome, kind quality)
  expect((await shown(page)).every((n) => /7|m7b5|sus2/.test(n))).toBe(true);
  await chooseColor(page, 'triads');
  expect(await shown(page)).toEqual(await expected(page, AM, seed, 'triads'));
  await chooseColor(page, 'extended');
  expect(await shown(page)).toEqual(await expected(page, AM, seed, 'extended'));
  await chooseColor(page, 'triads');
  expect(await shown(page)).toEqual(await expected(page, AM, seed, 'triads'));
  await chooseColor(page, 'power');
  expect(await shown(page)).toEqual(await expected(page, AM, seed, 'power'));
  // auch von Powerchords zurück ist die unveränderte Folge verlustfrei (sie wird neu abgeleitet, E5 würde sonst zu Em)
  await chooseColor(page, 'triads');
  expect(await shown(page)).toEqual(await expected(page, AM, seed, 'triads'));
});

test('Wechsel über Powerchords zu Septakkorden ergibt dieselbe Folge wie direkt (die Dominante geht nicht verloren)', async ({ page }) => {
  const seed = await seedOf(page);
  await chooseColor(page, 'power');
  await chooseColor(page, 'sevenths');
  expect(await shown(page)).toEqual(await expected(page, AM, seed, 'sevenths'));
  await chooseColor(page, 'power');
  await chooseColor(page, 'extended');
  expect(await shown(page)).toEqual(await expected(page, AM, seed, 'extended'));
  // derselbe Seed, dieselbe Farbe: nach Variantenwechsel hin und zurück bleibt die Folge gleich
  await page.locator('#variant-next').click();
  await page.locator('#variant-prev').click();
  expect(await shown(page)).toEqual(await expected(page, AM, seed, 'extended'));
});

test('eine von Hand geänderte Folge wird beim Farbwechsel umgefärbt, nicht neu erzeugt', async ({ page }) => {
  await chooseColor(page, 'sevenths');
  const before = await shown(page);
  await addChordByName(page, 'G');
  await chooseColor(page, 'extended');
  const after = await shown(page);
  expect(after).toHaveLength(before.length + 1);
  expect(after.at(-1)).toBe('Gadd9');
});

test('Variantenwechsel und Tonartwechsel behalten die Farbe', async ({ page }) => {
  await chooseColor(page, 'sevenths');
  await page.locator('#variant-next').click();
  expect(await shown(page)).toEqual(await expected(page, AM, await seedOf(page), 'sevenths'));
  await page.locator('#key-select').selectOption('D');
  expect(await shown(page)).toEqual(await expected(page, { root: 'D', mode: 'minor' }, await seedOf(page), 'sevenths'));
  await expect(colorSelect(page)).toHaveValue('sevenths');
});

test('von Hand Angefügtes bleibt über die Variante; dieselbe Farbe noch einmal gesendet färbt es', async ({ page }) => {
  // schlicht: die Farbe färbt in einer bearbeiteten Folge jeden Akkord der Tonart, auch den einer Würze (Asus2 würde Am7), und `before` gälte nicht mehr
  await plainProgression(page);
  await chooseColor(page, 'sevenths');
  const before = await shown(page);
  await addChordByName(page, 'G');
  expect(await shown(page)).toEqual([...before, 'G']);
  await sendColor(page, 'sevenths');
  expect(await shown(page)).toEqual([...before, 'Gmaj7']);
  // eine bearbeitete Folge übersteht die andere Variante (die Variante würfelt nur eine unberührte Folge neu)
  const seed = await seedOf(page);
  await page.locator('#variant-next').click();
  expect(await seedOf(page)).not.toBe(seed);
  expect(await shown(page)).toEqual([...before, 'Gmaj7']);
});

test('während der Wiedergabe: Farbwahl startet neu im selben AudioContext', async ({ page }) => {
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  expect(await contexts(page)).toBe(1);
  await chooseColor(page, 'extended');
  await settled(page);
  await expect(colorSelect(page)).toHaveValue('extended');
  expect(await contexts(page)).toBe(1);
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  await page.locator('#play-go').click();
});

test('Griffbrett nennt gefärbte Akkorde mit ihren Tönen', async ({ page }) => {
  await toOneChord(page);
  await addChordByName(page, 'Am');
  await addChordByName(page, 'E');
  await deleteChord(page, progression(page).first());
  await chooseColor(page, 'sevenths');
  expect(await shown(page)).toEqual(['Am7', 'E7']);
  await expect(page.locator('#fretboard-text')).toContainText('Am7');
  await expect(page.locator('#fretboard-text')).toContainText('A, C, E, G');
  await expect(page.locator('#fretboard-text')).toContainText('E, G#, B, D');
});

test('Tastatur und beide Sprachen ohne rohe Schlüssel', async ({ page }) => {
  // Enter öffnet die Liste, Pos1 und dreimal Pfeil nach unten stehen auf „Powerchords“, Enter wählt
  await colorSelect(page).focus();
  await page.keyboard.press('Enter');
  await page.keyboard.press('Home');
  for (let i = 0; i < 3; i++) await page.keyboard.press('ArrowDown');
  await page.keyboard.press('Enter');
  await answered(page);
  await expect(colorSelect(page)).toHaveValue('power');
  await chooseLanguage(page, 'en');
  expect(await colorSelect(page).locator('option').allTextContents()).toEqual(['Triads', 'Sevenths', 'Extended', 'Power chords', 'Blues', 'Groove', 'Jazz 7', 'Jazz']);
  await expect(page.locator('label[for="color-select"]')).toHaveText('Chord colour');
  for (const text of await page.locator('#chord-color option, #chord-color label').allTextContents()) {
    expect(RAW_KEY.test(text.trim()), text).toBe(false);
  }
});
