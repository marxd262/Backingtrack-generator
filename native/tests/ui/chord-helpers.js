// Hilfsbaustein für die zweistufige Akkordauswahl der Spielseite: erst ein Grundton-Chip, dann ein Chip der Akkordart.
// Portiert aus tests/e2e/chord-helpers.js: Register und Namen aus der Sitzung (tables().CHORDS: die Gruppe je Art; derived().chordOptions: der
// Name jeder Art auf jedem Grundton der Tonart) statt aus src/core/chords.js.
import { readFileSync } from 'node:fs';
import { answered, fromSession } from './fixture.js';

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

/** Klickt die Folge im Modul Folge bis auf einen ganzen Takt herunter: ein geteilter Chip („Am G“) verliert beim Klick erst seinen zweiten Akkord.
 *  Vorher eine einzige Folge, damit der Song nur diese Takte hat. */
export async function toOneChord(page) {
  await oneProgression(page);
  const chips = page.locator('#progression button');
  for (;;) {
    await answered(page);
    const names = await chips.allTextContents();
    if (names.length <= 1 && !names[0]?.includes(' ')) return;
    await chips.first().click();
  }
}

/** Eine schlichte Folge: Reichtum 0 würfelt die Folge der Variante ohne Bausteine neu (ein Muster, vier Takte, im Blues zwölf; keine Akkorde
 *  außerhalb der Tonart). Wer vier Takte oder nur Akkorde der Tonart braucht, ruft es vor der ersten Wahl; der Reichtum bleibt für die späteren Varianten. */
export async function plainProgression(page) {
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'setRichness', value: 0 }));
  await answered(page);
}

/** Der Name eines Takts, wie die Folge ihn zeigt: ein geteilter Takt nennt beide Akkorde („Am G“). */
export const barName = (bar, name) => (bar.change ? `${name(bar.chord)} ${name(bar.change.chord)}` : name(bar.chord));

/** Öffnet das Popover der Akkordauswahl (+ im Modul Folge), falls zu. */
export async function openAddPop(page) {
  const pop = page.locator('#add-pop');
  if (!(await pop.evaluate((el) => el.matches(':popover-open')))) await page.locator('#add-btn').click();
}

/** Fügt den Akkord über die Auswahl an und schließt das Popover wieder (es läge sonst über Griffbrett und Display „Folge“). scope schränkt ein, z. B. '#mod-progression'. */
export async function addChordByName(page, name, scope = '') {
  const { root, quality } = await parseChord(page, name);
  await openAddPop(page);
  const area = page.locator(`${scope} #add-chords`.trim());
  await area.locator('#add-roots button', { hasText: new RegExp(`^${root}$`) }).click();
  await openQualityGroup(page, quality, scope);
  await area.locator('#add-qualities button', { hasText: new RegExp(`^${name}$`) }).click();
  await page.locator('#add-pop').evaluate((el) => el.hidePopover());
}

/** Klappt die einklappbare Gruppe (Dreiklänge, Septakkorde, Erweiterungen) auf, in der die Akkordart steht, falls sie zu ist. */
export async function openQualityGroup(page, quality, scope = '') {
  const { CHORDS } = await fromSession(page, 'tables');
  const group = page.locator(`${scope} #add-qualities details[data-group="${CHORDS[quality].group}"]`.trim());
  if (!(await group.evaluate((el) => el.open))) await group.locator('> summary').click();
}
