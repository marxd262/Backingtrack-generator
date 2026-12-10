// Die geführte Akkordauswahl, Task 4: die Hülle fragt die Sitzung (`chordGuide`) und spielt vor (`preview`), native/PROTOKOLL.md Abschnitt 7 und der
// Entwurf docs/superpowers/specs/2026-12-09-akkordauswahl-design.md, Abschnitt 4. Die Nachrichten gehen direkt über die Tür der Seite (`post` aus
// session.js); mitgeschrieben wird, was die Hülle schickt: jede Meldung `engine` (ihr Feld `preview`, `playing`, `beats`, die Pegel je Schicht),
// `voices`, `state` und `position`, in der Reihenfolge ihres Eintreffens. Die App ist stumm (BTG_MUTE): gemessen wird trotzdem alles.
import { readdirSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { test, expect, answered, fromSession, settled } from './fixture.js';
import { barsOfA } from './chord-helpers.js';

const TIMEOUT = 10_000;
const LAYERS = ['drums', 'bass', 'chords', 'pad', 'lead', 'percussion'];
// die Schläge der Folge A, so lang wie ihre Vorschau (die Zahl der Takte würfelt der Start, die Schläge je Takt die Taktart)
const beatsOfA = (track) => barsOfA(track).reduce((sum, bar) => sum + bar.beats, 0);

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await expect(page.locator('#go')).toHaveText(/\S/);
  // ein fester Song, nichts von dem, was der Start würfelte: Variante 5 (a-Moll, 4/4, ihr Stil und ihre Form), eine Folge Am F C G (als Aktionen gesetzt), schnell: ein
  // Schlag dauert 0,3 s (ein Takt 1,2 s)
  for (const a of [{ action: 'start', variant: 5 }, { action: 'setProgressionCount', count: 1 }, { action: 'setTempo', bpm: 200, from: 'start' }]) await send(page, a);
  await answered(page);
  for (;;) {
    const bars = barsOfA((await fromSession(page, 'state')).track);
    if (bars.length === 1 && !bars[0].change) break;
    await send(page, { action: 'removeChord', progression: 0, index: 0 });
    await answered(page);
  }
  await send(page, { action: 'replaceChord', progression: 0, index: 0, root: 'A', quality: 'min' });
  for (const [root, quality] of [['F', 'maj'], ['C', 'maj'], ['G', 'maj']]) await send(page, { action: 'addChord', progression: 0, root, quality });
  await settled(page); // auch die Stimmen der Variante sind geladen
  const { track } = await fromSession(page, 'state');
  expect([track.key, track.bpm, barsOfA(track).map((b) => [b.chord.root + b.chord.quality, b.beats])])
    .toEqual([{ root: 'A', mode: 'minor' }, 200, [['Amin', 4], ['Fmaj', 4], ['Cmaj', 4], ['Gmaj', 4]]]);
  await record(page);
});

const send = (page, action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
const post = (page, type, fields = {}) => page.evaluate(async ([t, f]) => (await import('./session.js')).post(t, f), [type, fields]);
const preview = (page, request, seq) => post(page, 'preview', { json: JSON.stringify(request), seq });

// ab jetzt alles mit, was die Hülle schickt; mark() ist die Stelle, ab der ein Test liest
const record = (page) => page.evaluate(async () => {
  const { on } = await import('./session.js');
  window.__got = [];
  // zu jeder Meldung, was die Seite danach zeigt (session.js hört zuerst und zeichnet die Seite sofort): die Spieltaste und die Taktzeile
  const shown = () => ({ go: document.getElementById('play-go').textContent, bar: document.getElementById('play-position').textContent });
  for (const name of ['engine', 'voices', 'state', 'position']) on(name, (m) => window.__got.push({ name, m: { ...m, ...(name === 'engine' ? { shown: shown() } : {}) }, at: performance.now() }));
});
const mark = (page) => page.evaluate(() => window.__got.length);
const got = (page, name, from = 0) => page.evaluate(([n, f]) => window.__got.slice(f).filter((e) => e.name === n).map((e) => ({ ...e.m, at: e.at })), [name, from]);

// wartet, bis eine Meldung `engine` ab `from` die Vorschau `seq` trug und eine spätere keine mehr; gibt die Meldungen ab `from`
async function over(page, seq, from = 0, timeout = TIMEOUT) {
  await expect.poll(async () => {
    const reports = await got(page, 'engine', from);
    const i = reports.findIndex((m) => m.preview === seq);
    return i >= 0 && reports.slice(i + 1).some((m) => m.preview === undefined);
  }, { message: `die Vorschau ${seq} spielt und endet`, timeout }).toBe(true);
  return got(page, 'engine', from);
}
// der höchste Pegel je Schicht in den Meldungen, die die Vorschau `seq` tragen
const loudest = (reports, seq) => Object.fromEntries(LAYERS.map((l) => [l, Math.max(0, ...reports.filter((m) => m.preview === seq).map((m) => m.peaks[l]))]));

// die Antwort auf `chordGuide` mit dieser Nummer
const guide = (page, json, seq) => page.evaluate(([j, s]) => new Promise((resolve) => {
  window.__JUCE__.backend.addEventListener('chordGuide', (m) => { if (m.seq === s) resolve(m); });
  window.__JUCE__.backend.emitEvent('btg', { type: 'chordGuide', json: j, seq: s });
}), [json, seq]);
// die Vorschau eines Akkords allein: der erste Kandidat der Tonart (nicht über die Stelle: ein geteilter erster Takt bräuchte `half`)
const oneChord = async (page) => {
  const [first] = JSON.parse((await guide(page, JSON.stringify({ progression: 0 }), 4)).json).inKey;
  return { kind: 'chord', progression: 0, chord: { root: first.root, quality: first.base } };
};
// der Zustand, wie die Hülle ihn jetzt hat: die Antwort auf `sync` (dieselbe Seite: nichts am Klang ändert sich)
const stateNow = (page) => page.evaluate(() => new Promise((resolve) => {
  const seq = Date.now() % 1e9 + 1;
  window.__JUCE__.backend.addEventListener('state', (m) => { if (m.seq === seq) resolve(JSON.parse(m.json)); });
  window.__JUCE__.backend.emitEvent('btg', { type: 'sync', seq, page: 'generator' });
}));
// die Dateien direkt im Ordner des Tests (der Speicher der Sitzung), mit Größe und Zeit
const files = (folder) => readdirSync(folder, { withFileTypes: true }).filter((e) => e.isFile())
  .map((e) => { const s = statSync(join(folder, e.name)); return `${e.name} ${s.size} ${s.mtimeMs}`; }).sort();

test('chordGuide: die Antwort kommt mit derselben Nummer, die Liste für „anfügen“ hat inKey, outside, before, after; eine ungültige Frage gibt ein leeres json', async ({ page }) => {
  const answer = await guide(page, JSON.stringify({ progression: 0 }), 7);
  expect(answer.seq).toBe(7);
  const list = JSON.parse(answer.json);
  expect(list).toEqual(expect.objectContaining({ progression: 0, at: null, half: null }));
  for (const name of ['inKey', 'outside', 'before', 'after']) expect(list, name).toHaveProperty(name);
  expect(list.inKey.length).toBeGreaterThan(0);
  expect(await guide(page, JSON.stringify({ progression: 9 }), 8)).toEqual({ seq: 8, json: '' });
  expect(await guide(page, 'kein JSON', 9)).toEqual({ seq: 9, json: '' });
});

test('preview eines Akkords im Stand: engine.preview trägt die Nummer, nach einem Takt steht die Uhr; nur das Akkordinstrument klingt', async ({ page }) => {
  const { track } = await fromSession(page, 'state');
  const before = (await fromSession(page, 'engine')).cursor;
  await preview(page, await oneChord(page), 1);
  const reports = await over(page, 1);
  const during = reports.filter((m) => m.preview === 1);
  expect(during.every((m) => m.playing)).toBe(true);
  const first = during[0], after = reports.find((m, i) => i > reports.indexOf(first) && m.preview === undefined);
  expect(after.playing).toBe(false);
  // die Uhr steht am Ende des einen Takts; gemessen an der Uhr der Engine, nicht an der Zeit der Meldungen (die kommen unter Last verspätet)
  expect(after.beats).toBeCloseTo(track.bars[0].beats, 6);
  const peaks = loudest(reports, 1);
  expect(peaks.chords, JSON.stringify(peaks)).toBeGreaterThan(0);
  for (const layer of LAYERS.filter((l) => l !== 'chords')) expect(peaks[layer], `${layer}: ${JSON.stringify(peaks)}`).toBe(0);
  expect(after.cursor).toBe(before);
  // danach trägt keine Meldung die Vorschau mehr
  const later = await mark(page);
  await page.waitForTimeout(500);
  expect((await got(page, 'engine', later)).every((m) => m.preview === undefined && !m.playing)).toBe(true);
});

test('Das Akkordinstrument ist im Song aus: die Vorschau klingt trotzdem; danach ist die Schicht im Zustand aus und die Engine schaltet sie wieder stumm', async ({ page }) => {
  if ((await fromSession(page, 'state')).track.layers.chords) await send(page, { action: 'toggleMute', layer: 'chords' });
  await answered(page);
  const from = await mark(page);
  await preview(page, await oneChord(page), 1);
  const peaks = loudest(await over(page, 1, from), 1);
  expect(peaks.chords, JSON.stringify(peaks)).toBeGreaterThan(0);
  expect((await stateNow(page)).track.layers.chords).toBe(false);
  // was danach klingt, klingt mit den Stummschaltungen des Zustands: der Ton der Hörprobe am Akkordinstrument bleibt still
  await settled(page);
  const note = await mark(page);
  await post(page, 'note', { layer: 'chords' });
  await page.waitForTimeout(1500);
  expect(Math.max(...(await got(page, 'engine', note)).map((m) => m.peaks.chords))).toBe(0);
});

// band: true und band: false nacheinander, auf der Folge A, wie sie steht
async function bandAndChords(page) {
  const heard = async (band, seq) => {
    // erst Stille: der Nachhall der Vorschau davor fiele sonst in die erste Meldung der neuen (die Pegel zählen seit der Meldung davor)
    await expect.poll(async () => Math.max(...Object.values((await fromSession(page, 'engine')).peaks)), { timeout: TIMEOUT }).toBe(0);
    const from = await mark(page);
    await preview(page, { kind: 'progression', progression: 0, band }, seq);
    return loudest(await over(page, seq, from), seq); // die ganze Folge bis an ihr Ende (vier Takte, 4,8 s), nicht nur ein Stück davon
  };
  const band = await heard(true, 1);
  expect(LAYERS.filter((l) => band[l] > 0).length, JSON.stringify(band)).toBeGreaterThan(1);
  expect(band.chords).toBeGreaterThan(0);
  const chords = await heard(false, 2);
  expect(chords.chords, JSON.stringify(chords)).toBeGreaterThan(0);
  for (const layer of LAYERS.filter((l) => l !== 'chords')) expect(chords[layer], `${layer}: ${JSON.stringify(chords)}`).toBe(0);
}

test('preview einer Folge: mit band: true haben mehrere Schichten Pegel, mit band: false nur das Akkordinstrument', async ({ page }) => {
  test.setTimeout(60_000);
  await bandAndChords(page);
});

// der kurze Fall, den der Würfel selten gibt (die Anlage „fast“ legt vier Schritte in zwei geteilte Takte): eine Folge A von zwei Takten
test('preview einer Folge von zwei Takten: mit band: true haben mehrere Schichten Pegel, mit band: false nur das Akkordinstrument', async ({ page }) => {
  test.setTimeout(60_000);
  for (let step = 0; step < 40; step++) {
    const bars = barsOfA((await fromSession(page, 'state')).track);
    if (bars.length === 2) break;
    if (bars.length > 2) await send(page, { action: 'removeChord', progression: 0, index: bars.length - 1 });
    else {
      const [first] = JSON.parse((await guide(page, JSON.stringify({ progression: 0 }), 3)).json).inKey;
      await send(page, { action: 'addChord', progression: 0, root: first.root, quality: first.base });
    }
    await answered(page);
  }
  expect(barsOfA((await fromSession(page, 'state')).track).length).toBe(2);
  await bandAndChords(page);
});

test('Der Song läuft: preview hält ihn an wie „Stopp“, die Vorschau spielt, danach läuft nichts; „Los“ spielt den Song ab seiner Marke', async ({ page }) => {
  test.setTimeout(60_000);
  const { track } = await fromSession(page, 'state');
  const cursor = track.bars[0].beats; // die Marke am zweiten Takt
  await post(page, 'cursor', { beats: cursor });
  await settled(page); // der Cursor ist gesetzt, und die Anzeigen zeigen seinen Takt
  expect((await fromSession(page, 'engine')).cursor).toBe(cursor);
  const markBar = (await fromSession(page, 'position')).bar;
  const chord = await oneChord(page);
  await page.locator('#go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp', { timeout: TIMEOUT });
  await expect(page.locator('#play-position')).toHaveText(/^Takt \d+ von \d+$/, { timeout: TIMEOUT }); // ein Takt ist erreicht: „Stopp“ merkt sich die Sitzung
  const from = await mark(page);
  await preview(page, chord, 1);
  const reports = await over(page, 1, from);
  // die Antwort des Stopps: ein state ohne change, mit der gemerkten Sitzung
  const answers = (await got(page, 'state', from)).filter((m) => !m.change);
  expect(answers.length).toBe(1);
  expect(JSON.parse(answers[0].json).last).not.toBeNull();
  // solange die Vorschau spielt, zeigt die Seite „Los“ und eine leere Taktzeile
  const during = reports.filter((m) => m.preview === 1);
  expect(during.map((m) => m.shown)).toEqual(during.map(() => ({ go: 'Los', bar: '' })));
  // die Anzeige des Takts stand: jede Meldung position, die kam, während die Vorschau spielte, nennt den Takt der Marke
  const all = await page.evaluate((f) => window.__got.slice(f), from);
  let playingPreview = false;
  const shown = [];
  for (const e of all) {
    if (e.name === 'engine') playingPreview = e.m.preview === 1;
    else if (e.name === 'position' && playingPreview) shown.push(JSON.parse(e.m.json).bar);
  }
  for (const bar of shown) expect(bar, `die Takte während der Vorschau: ${shown}`).toBe(markBar);
  expect(reports.at(-1).cursor).toBe(cursor);
  // danach läuft nichts
  const quiet = await mark(page);
  await page.waitForTimeout(1000);
  expect((await got(page, 'engine', quiet)).some((m) => m.playing)).toBe(false);
  await expect(page.locator('#play-go')).toHaveText('Los');
  // „Los“: der Song ab seiner Marke
  const start = await mark(page);
  await page.locator('#play-go').click();
  await expect.poll(async () => (await got(page, 'engine', start)).some((m) => m.playing), { timeout: TIMEOUT }).toBe(true);
  const first = (await got(page, 'engine', start)).find((m) => m.playing);
  expect(first.preview).toBeUndefined();
  expect(first.beats).toBeGreaterThanOrEqual(cursor);
  expect(first.beats).toBeLessThan(cursor + track.bars[0].beats); // im ersten Takt ab der Marke (die erste Meldung kann den Vorlauf verpassen); jeder Takt hat die Schläge der Taktart
  await expect(page.locator('#play-go')).toHaveText('Stopp');
});

test('Eine Vorschau im Stand ändert den Zustand nicht und speichert nichts', async ({ app, page }) => {
  await settled(page);
  const state = await stateNow(page);
  const stored = files(app.folder);
  await preview(page, await oneChord(page), 1);
  await over(page, 1);
  await settled(page);
  expect(await stateNow(page)).toEqual(state);
  expect(files(app.folder)).toEqual(stored);
});

test('Drei preview schnell nacheinander: am Ende spielt die dritte, dann nichts; keine Meldung trägt zwei', async ({ page }) => {
  const { inKey } = JSON.parse((await guide(page, JSON.stringify({ progression: 0 }), 5)).json);
  const three = inKey.slice(0, 3).map((c) => ({ root: c.root, quality: c.base }));
  expect(three.length).toBe(3);
  await page.evaluate(async (chords) => {
    const { post } = await import('./session.js');
    chords.forEach((chord, i) => post('preview', { json: JSON.stringify({ kind: 'chord', progression: 0, chord }), seq: i + 1 }));
  }, three);
  const reports = await over(page, 3);
  const seen = reports.map((m) => m.preview).filter((s) => s !== undefined);
  for (const s of seen) expect(Number.isInteger(s), `${s}`).toBe(true);
  expect(seen.at(-1)).toBe(3);
  expect([...seen].sort((a, b) => a - b), 'keine ältere nach einer neueren').toEqual(seen);
  expect(reports.at(-1).preview).toBeUndefined();
  expect(reports.at(-1).playing).toBe(false);
});

// langsam (ein Schlag 1 s, also mindestens ein Takt der Folge mehrere Sekunden): die Vorschau der Folge spielt noch, wenn die nächste Nachricht kommt; wartet, bis eine Meldung sie trägt
async function playingPreview(page) {
  await send(page, { action: 'setTempo', bpm: 60, from: 'start' });
  await answered(page);
  const from = await mark(page);
  await preview(page, { kind: 'progression', progression: 0 }, 1);
  await expect.poll(async () => (await got(page, 'engine', from)).some((m) => m.preview === 1 && !m.standing), { timeout: TIMEOUT }).toBe(true);
}

test('stop während einer Vorschau: playing falsch, preview weg', async ({ page }) => {
  await playingPreview(page);
  const from = await mark(page);
  await post(page, 'stop');
  await expect.poll(async () => (await got(page, 'engine', from)).at(-1) ?? {}, { timeout: TIMEOUT }).toEqual(expect.objectContaining({ playing: false }));
  await page.waitForTimeout(300);
  const reports = await got(page, 'engine', from);
  const i = reports.findIndex((m) => !m.playing);
  expect(reports.slice(i).every((m) => !m.playing && m.preview === undefined)).toBe(true);
  // sie endete mit dem Stopp, nicht an ihrem Ende
  expect(reports[i].beats).toBeLessThan(beatsOfA((await fromSession(page, 'state')).track));
});

test('Eine Aktion, die die Folge ändert, beendet die Vorschau; „Los“ spielt danach die geänderte Folge', async ({ page }) => {
  test.setTimeout(60_000);
  const { inKey } = JSON.parse((await guide(page, JSON.stringify({ progression: 0 }), 5)).json);
  const bars = (await fromSession(page, 'position')).progressions[0].length;
  const length = beatsOfA((await fromSession(page, 'state')).track); // die Schläge der Vorschau: die Folge vor der Aktion
  await playingPreview(page);
  const from = await mark(page);
  await send(page, { action: 'addChord', root: inKey[0].root, quality: inKey[0].base });
  await answered(page);
  await expect.poll(async () => (await got(page, 'engine', from)).at(-1) ?? {}, { timeout: TIMEOUT }).toEqual(expect.objectContaining({ playing: false }));
  // die Vorschau endete mit der Aktion, nicht an ihrem Ende (die Uhr stünde dann am Ende der Folge)
  expect((await got(page, 'engine', from)).find((m) => !m.playing).beats).toBeLessThan(length);
  expect((await got(page, 'engine', from)).at(-1).preview).toBeUndefined();
  expect((await fromSession(page, 'position')).progressions[0].length).toBe(bars + 1);
  // „Los“: der Song der Sitzung mit der geänderten Folge, mit der Band (nicht der Vorschau, in der nur das Akkordinstrument spielte); gewartet wird, bis eine andere Schicht
  // als die Akkorde klingt, nicht eine feste Zeit
  const start = await mark(page);
  const report = await page.evaluate(async () => (await import('./session.js')).start());
  expect(report.playing).toBe(true);
  const others = async () => {
    const reports = await got(page, 'engine', start);
    return LAYERS.filter((l) => l !== 'chords' && Math.max(...reports.map((m) => m.peaks[l])) > 0);
  };
  await expect.poll(others, { timeout: 30_000 }).not.toEqual([]);
  expect((await got(page, 'engine', start)).every((m) => m.preview === undefined)).toBe(true);
  await post(page, 'stop');
});

test('Eine eben gewählte andere Stimme des Akkordinstruments: die Vorschau wartet in der Schlange und klingt mit ihr', async ({ page }) => {
  const now = (await fromSession(page, 'derived')).voices.chords;
  const other = now.id === 'sample' && now.variant === 'nylon' ? { id: 'sample', variant: 'steel' } : { id: 'sample', variant: 'nylon' };
  const chord = await oneChord(page);
  const from = await mark(page);
  await page.evaluate(async ([voice, request]) => {
    const { send, post } = await import('./session.js');
    send({ action: 'setVoice', layer: 'chords', ...voice });
    post('preview', { json: JSON.stringify(request), seq: 1 });
  }, [other, chord]);
  const reports = await over(page, 1, from, 30_000); // das Pack der Stimme lädt erst (unter der Last aller Tests länger)
  const all = await page.evaluate((f) => window.__got.slice(f), from);
  const ready = all.findIndex((e) => e.name === 'voices' && e.m.chords === 'ready');
  const playing = all.findIndex((e) => e.name === 'engine' && e.m.preview === 1);
  expect(ready, 'die Meldung voices nennt die Stimme bereit').toBeGreaterThanOrEqual(0);
  expect(ready, 'vor der ersten Meldung der Vorschau').toBeLessThan(playing);
  expect((await fromSession(page, 'derived')).voices.chords).toMatchObject(other);
  expect(loudest(reports, 1).chords).toBeGreaterThan(0);
});
