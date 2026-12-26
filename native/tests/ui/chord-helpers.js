// Hilfsbausteine für die Folge der Spielseite und die Liste zum Anfügen eines Akkords (chord-guide.js): eine Zeile je Grundton, darin die Chips der Akkordart.
// Portiert aus tests/e2e/chord-helpers.js: die Namen aus der Sitzung (derived().chordOptions: der Name jeder Art auf jedem Grundton der Tonart) statt aus src/core/chords.js.
import { readFileSync } from 'node:fs';
import { expect, answered, fromSession } from './fixture.js';

// die Namen aller Akkordarten (music.json chords[id].symbol): seit die Stile färben, zeigt die Folge auch m7, 7, 9, 5 ...
const MUSIC = JSON.parse(readFileSync(new URL('../../core/data/music.json', import.meta.url), 'utf8'));
export const SYMBOLS = Object.fromEntries(Object.entries(MUSIC.chords).map(([id, c]) => [id, c.symbol]));
// der Dreiklang eines gefärbten Akkordnamens ('Am7' -> 'Am', 'E9' -> 'E', 'Bm7b5' -> 'Bdim'; ein Powerchord als Dur), für die Frage
// „passt der Akkord zur Tonart“ (allowedChords nennt Dreiklänge)
const BASE = Object.fromEntries(Object.entries(MUSIC.chords).map(([, c]) => [c.symbol, c.on.includes('min') && !c.on.includes('maj') ? 'm' : c.on[0] === 'dim' ? 'dim' : '']));
export const triadOf = (name) => { const m = /^([A-G][#b]?)(.*)$/.exec(name ?? ''); return m ? m[1] + (BASE[m[2]] ?? '') : name; };

/** Zerlegt einen Akkordnamen wie 'Gm7' oder 'Edim' über die Namen der Tonart in Grundton und Art-ID. */
async function parseChord(page, name) {
  const m = /^([A-G][#b]?)(.*)$/.exec(name);
  await answered(page); // die Namen der Tonart, wie sie nach den Aktionen davor steht
  const { chordOptions } = await fromSession(page, 'derived');
  const quality = m ? Object.entries(chordOptions.find((o) => o.root === m[1])?.names ?? {}).find(([, n]) => n === name)?.[0] : undefined;
  if (!quality) throw new Error(`Unknown chord name: ${name}`);
  return { root: m[1], quality };
}

/** Eine einzige Folge (A, wie sie ist): seit der Würfel einem Song mit Refrain oft zwei gibt, zeigen Modul und Startzeile sonst nicht dieselben Takte.
 *  Die Anzahl ist danach gehalten; eine neue Variante oder ein Stil lässt es bei einer. */
export async function oneProgression(page) {
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'setProgressionCount', count: 1 }));
  await answered(page);
}

/** Die Takte der Folge A eines Tracks (bei mehreren Folgen ihr Abschnitt, track.progressions[0]). */
export const barsOfA = (track) => (track.progressions ? track.bars.slice(track.progressions[0].start, track.progressions[0].start + track.progressions[0].length) : track.bars);

/** Nimmt aus der Folge im Modul Folge den ersten Akkord weg (die Aktion `removeChord`, was die Taste Entf am Akkord schickt) bis auf einen ganzen Takt: ein geteilter
 *  Takt („Am G“) verliert erst seinen zweiten Akkord. Vorher eine einzige Folge, damit der Song nur diese Takte hat. */
export async function toOneChord(page) {
  await oneProgression(page);
  const chips = page.locator('#progression .chip');
  for (;;) {
    await answered(page);
    const names = await chips.allTextContents();
    if (names.length <= 1 && !names[0]?.includes(' ')) return;
    await send(page, { action: 'removeChord', progression: 0, index: 0 });
  }
}

/** Nimmt den Akkord weg, wie die Hand es tut: das Feld des Takts (bei einem geteilten Takt dessen erste Hälfte) fokussieren und die Taste Entf drücken. Ein Klick spielt den
 *  Akkord nur an. `field`: das Feld in `#progression .chip` (oder die Hälfte `.chip-half`). */
export async function deleteChord(page, field) {
  await field.evaluate((el) => (el.querySelector('button') ?? el).focus());
  await page.keyboard.press('Delete');
}

/** Eine Aktion an die Sitzung, wie die Seite sie schickt. */
export const send = (page, action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
export const state = (page) => fromSession(page, 'state');

/** Ab jetzt wird alles mitgeschrieben, was die Seite der Hülle schickt (`window.__rec.posts`); `hold`: Fragen `chordGuide` bleiben liegen, bis `release()` sie schickt. */
export const record = (page) => page.evaluate(() => {
  const backend = window.__JUCE__.backend;
  const rec = (window.__rec = { posts: [], hold: false, held: [] });
  const emit = backend.emitEvent.bind(backend);
  rec.release = () => { rec.hold = false; for (const [name, data] of rec.held.splice(0)) emit(name, data); };
  backend.emitEvent = (name, data) => {
    if (data?.type === 'chordGuide' && rec.hold) { rec.held.push([name, data]); return undefined; }
    rec.posts.push({ ...data, ...(data?.json ? { json: JSON.parse(data.json) } : {}) });
    return emit(name, data);
  };
});
export const posts = (page, type) => page.evaluate((t) => window.__rec.posts.filter((p) => p.type === t), type);
export const previews = async (page) => (await posts(page, 'preview')).map((p) => p.json);
export const actions = async (page, name) => (await posts(page, 'action')).map((p) => p.json).filter((a) => a.action === name);

/** Eine schlichte Folge: Reichtum 0 würfelt die Folge der Variante ohne Bausteine neu (ein Muster, vier Takte, im Blues zwölf; keine Akkorde
 *  außerhalb der Tonart). Wer vier Takte oder nur Akkorde der Tonart braucht, ruft es vor der ersten Wahl; der Reichtum bleibt für die späteren Varianten. */
export async function plainProgression(page) {
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'setRichness', value: 0 }));
  await answered(page);
}

/** Der Name eines Takts, wie die Folge ihn zeigt: ein geteilter Takt nennt beide Akkorde („Am G“). */
export const barName = (bar, name) => (bar.change ? `${name(bar.chord)} ${name(bar.change.chord)}` : name(bar.chord));

/** Öffnet die Liste zum Anfügen (+ im Modul Folge), falls zu, und wartet, bis die Sitzung geantwortet hat und ihre Zeilen da sind. */
export async function openAddPop(page) {
  const pop = page.locator('#add-pop');
  if (!(await pop.evaluate((el) => el.matches(':popover-open')))) await page.locator('#add-btn').click();
  await expect(pop.locator('.guide-row').first()).toBeVisible();
}

/** Die Grundtöne der Tonart in der Liste zum Anfügen (die Zeilen außerhalb der Tonart zählen nicht), einmal je Grundton und nach dem Alphabet geordnet: die Liste ordnet nach
 *  den Regeln, nicht nach der Tonleiter. Öffnet die Liste und schließt sie wieder. */
export async function listRoots(page) {
  await openAddPop(page);
  const roots = await page.locator('#add-pop .guide-row:not([data-group="outside"])').evaluateAll((els) => [...new Set(els.map((el) => el.dataset.root))].sort());
  await page.keyboard.press('Escape');
  await expect(page.locator('#add-pop')).toBeHidden();
  return roots;
}

/** Fügt den Akkord über die Liste an: die Zeile des Grundtons, darin die Art, übernommen durch einen Doppelklick auf die Art (die Liste schließt). Der dblclick ist einer,
 *  den der Test selbst schickt: ein Mausklick spielte den Akkord erst an (preview.js), und das hielte einen laufenden Song an, den Tests mit diesem Helfer weiterlaufen
 *  lassen. Dass ein Klick anspielt und ein Doppelklick übernimmt, prüft chord-guide.spec.js mit der Maus. `scope` ist der Parameter von früher (die Liste steht jetzt immer
 *  an derselben Stelle der Seite) und gilt nicht mehr. */
export async function addChordByName(page, name, scope = '') {
  const { root, quality } = await parseChord(page, name);
  await openAddPop(page);
  await page.locator(`#add-pop .guide-item:has(.guide-row[data-root="${root}"]) .guide-kind[data-quality="${quality}"]`).first().dispatchEvent('dblclick');
  await expect(page.locator('#add-pop')).toBeHidden();
}
