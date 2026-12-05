// Task 35a-1: what the audition page (Task 35a-2) sends, here without a page of its own through the generator page's door (session.js): the action
// setTunable, the message `note` and the message `exportTunables` (native/PROTOKOLL.md sections 3 and 7). The path from the action to the sound: a
// fine value of the bass voice changes the level the engine reports for the bass (`engine.peaks`, behind the fader, before the sum's limiter) on the
// audition's note, while the song stands; the note sounds on the bass only.
import { test, expect, fromSession, settled, answered, chooseLanguage } from './fixture.js';
import { readFileSync } from 'node:fs';
import de from '../../app/ui/i18n/de.js';
import en from '../../app/ui/i18n/en.js';
import { contexts, countContexts, sets } from './count-helpers.js';

const KEY = 'bass/sample/finger';

test.use({ locale: 'de-DE' });

test('Ein Feinwert der Bass-Stimme ändert den Pegel ihres Tons in der Engine; der Ton klingt nur am Bass', async ({ page }) => {
  const act = (action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
  // the loudest report per layer in the 2 s after the note (it is 1.2 s long; 30 reports a second), once the shell has done what came before
  const heard = async () => {
    await settled(page);
    await page.evaluate(async () => {
      const { on, post } = await import('./session.js');
      if (!window.__heard) {
        window.__heard = true;
        on('engine', (m) => { if (window.__most) for (const [k, v] of Object.entries(m.peaks)) window.__most[k] = Math.max(window.__most[k] ?? 0, v); });
      }
      window.__most = {};
      post('note', { layer: 'bass' });
    });
    await page.waitForTimeout(2000);
    return page.evaluate(() => { const m = window.__most; window.__most = null; return m; });
  };
  await act({ action: 'setVoice', layer: 'bass', id: 'sample', variant: 'finger' });
  // the voice's own randomness off (humanDb, humanCents: drawn per note), so that two notes differ by the level alone; the pack has one zone on the key
  await act({ action: 'setTunable', key: KEY, name: 'humanDb', value: 0 });
  await act({ action: 'setTunable', key: KEY, name: 'humanCents', value: 0 });
  await act({ action: 'setTunable', key: KEY, name: 'level', value: 4 }); // the table's value
  const full = await heard();
  await act({ action: 'setTunable', key: KEY, name: 'level', value: 2 });
  const half = await heard();
  console.log(`note of the bass: level 4 ${full.bass}, level 2 ${half.bass} (${half.bass / full.bass}); the other layers ${JSON.stringify(full)} ${JSON.stringify(half)}`);
  expect(full.bass, 'the note at level 4').toBeGreaterThan(0.01);
  for (const peaks of [full, half]) for (const layer of ['drums', 'chords', 'pad', 'lead', 'percussion']) expect(peaks[layer], `the note on ${layer}`).toBe(0);
  expect(half.bass / full.bass, 'level 2 against level 4').toBeCloseTo(0.5, 2);
  // what the page draws from and what it exports
  const level = (await fromSession(page, 'derived')).tunables.find((t) => t.key === KEY).values.find((v) => v.name === 'level');
  expect(level).toEqual({ name: 'level', min: 0.05, max: 8, step: 0.05, value: 6.2, now: 2, changed: true }); // the table's value: 6.2 since the Darkblack bass (3.2 before)
  const file = await page.evaluate(async () => {
    const { on, post } = await import('./session.js');
    const text = new Promise((resolve) => on('exportTunables', (m) => resolve(m.json)));
    post('exportTunables');
    return text;
  });
  expect(JSON.parse(file)).toEqual({ [KEY]: { level: { min: 0.05, max: 8, step: 0.05, value: 2 }, humanDb: { min: 0, max: 3, step: 0.1, value: 0 },
    humanCents: { min: 0, max: 10, step: 0.5, value: 0 } } });
});

// The fine values act on the session's song on every page and stand over the generator's organ knobs: its page says so in its message line (the
// start page's and the play page's) while one is changed, with their number, in both languages; all back, the line is gone
test('Die Seite des Generators sagt, solange Feinwerte der Hörprobe geändert sind, wie viele es sind; alle zurück, ist die Zeile weg', async ({ page }) => {
  const act = async (action) => { await page.evaluate(async (a) => (await import('./session.js')).send(a), action); await answered(page); };
  const lines = () => Promise.all(['#message', '#play-message'].map((id) => page.locator(id).textContent()));
  expect(await lines()).toEqual(['', '']);
  await act({ action: 'setTunable', key: 'mix/pan', name: 'drums', value: onStep('mix/pan', 'drums', 6) });
  await act({ action: 'setTunable', key: 'mix/bus', name: 'glueDb', value: onStep('mix/bus', 'glueDb', 3) });
  const two = de['ui.tunablesInForce'].replace('{n}', '2');
  expect(two).toBe('Feinwerte der Hörprobe gelten (2 geändert). Sie gehen den Reglern hier vor; auf der Seite „Hörprobe“ setzt du sie zurück.');
  expect(await lines()).toEqual([two, two]);
  await chooseLanguage(page, 'en');
  await expect(page.locator('#message')).toHaveText(en['ui.tunablesInForce'].replace('{n}', '2'));
  await act({ action: 'resetTunables' });
  expect(await lines()).toEqual(['', '']);
});

// ---------- Task 35a-2: the audition page (native/app/ui/audition.html) ----------
// Carried over from tests/e2e/audition.spec.js as far as it fits the app: the voice choice per instrument (the string voices offered), one slider per
// fine value of the chosen voices and the mix tables (with the table's min, max, step and value) that change with the voice, play and stop with voices
// and values changed while it plays, "Ton anspielen", the sample voices' load state. What replaces the others: the web page's export (every value of
// the chosen voices as bare numbers, copied to the clipboard) is the export of the changed values in the form of sound.json ("Export" below); the
// count of AudioContexts (the app has none) is the count of starts in count-helpers.js; and "Ton anspielen waits for the load" is the shell's queue
// (the note comes after the voice's job, which reads the pack), shown by the note after a voice chosen at once. The level a slider changes is
// measured in the engine's report (the web had no such test). The string voices (hidden in the generator's select, chosen here: setVoice takes them) are
// tested for the table they give, their note, and the time a slider's step takes on them while the song plays.

// the core's own tables of fine values (sound.json `tunables`), the form the export gives back
const REFERENCE = JSON.parse(readFileSync(new URL('../../core/data/sound.json', import.meta.url), 'utf8')).tunables;
const slider = (page, key, name) => page.locator(`#tune-${key.replaceAll('/', '-')}-${name}`);
const voice = (page, layer) => page.locator(`#voice-${layer}`);
const note = (page, layer) => page.locator(`#note-${layer}`);
const tunables = async (page) => (await fromSession(page, 'derived')).tunables;
// a value of the table that the slider can take: `k` steps above min
const onStep = (key, name, k = 2) => { const { min, max, step } = REFERENCE[key][name]; return Number(Math.min(max, min + k * step).toFixed(6)); };
// the fonts a changed language or size asks for are loaded before the test ends (a load that the end of the test aborts is a failed request)
const fontsLoaded = (page) => page.evaluate(() => new Promise((done) => requestAnimationFrame(() => document.fonts.ready.then(done))));
const visit = async (page) => {
  await page.goto(new URL('/app/audition.html', page.url()).href);
  await page.reload(); // the fixture's reload: drawn, and a key press reaches the page
  await expect(page.locator('#tunables .tune').first()).toBeVisible();
  await fontsLoaded(page); // the page draws its rows after the reload's own wait for the fonts: a font still loading when a short test ends is a failed request
};
// a voice chosen in the page's select, once the page shows the answer
const choose = async (page, layer, value) => { await voice(page, layer).selectOption(value); await answered(page); };
// a value put into a slider, once the page shows the answer
const fill = async (page, key, name, value) => { await slider(page, key, name).fill(String(value)); await answered(page); };
// the loudest report of each layer in the 2 s after `trigger` (a note is 1.2 s long; the engine reports 30 times a second), once the shell has done what came before
const heard = async (page, trigger) => {
  await settled(page);
  // the tail of an earlier note (a pad rings on after 1.2 s) is not this note's: wait until the engine reports silence
  await expect.poll(async () => Math.max(...Object.values((await fromSession(page, 'engine')).peaks)), { timeout: 10_000 }).toBe(0);
  await page.evaluate(async () => {
    const { on } = await import('./session.js');
    if (!window.__heard) {
      window.__heard = true;
      on('engine', (m) => { if (window.__most) for (const [k, v] of Object.entries(m.peaks)) window.__most[k] = Math.max(window.__most[k] ?? 0, v); });
    }
    window.__most = {};
  });
  await trigger();
  await page.waitForTimeout(2000);
  return page.evaluate(() => { const m = window.__most; window.__most = null; return m; });
};
test('Stimmenwahl: je Instrument ein Select mit allen Stimmen des Registers, auch den Saitenmodellen, nach Art gruppiert, mit Kennung und Namen', async ({ page }) => {
  await visit(page);
  const { VOICES, VOICE_LAYERS } = await fromSession(page, 'tables');
  const values = (layer) => voice(page, layer).locator('option').evaluateAll((els) => els.map((e) => e.value).sort());
  for (const layer of VOICE_LAYERS) {
    const all = Object.entries(VOICES[layer]).flatMap(([id, v]) => v.variants.map((variant) => `${id}/${variant}`)).sort();
    expect(await values(layer), layer).toEqual(all);
  }
  expect(await values('bass')).toContain('string/finger');
  expect(await values('chords')).toContain('string/electric');
  const groups = (layer) => voice(page, layer).locator('optgroup').evaluateAll((els) => els.map((e) => e.label));
  expect(await groups('bass')).toEqual(['Synthese', 'Saitenmodell', 'Samples']);
  expect(await groups('chords')).toEqual(['Synthese', 'Saitenmodell', 'Samples']);
  expect(await groups('pad')).toEqual(['Synthese', 'Samples']);
  await expect(voice(page, 'bass').locator('option[value="string/finger"]')).toHaveText('E-Bass (Finger)');
  await expect(voice(page, 'chords').locator('option[value="string/electric"]')).toHaveText('E-Gitarre clean');
  await expect(page.locator('label[for="voice-bass"]')).toHaveText('Stimme');
  await expect(page.locator('#voice-kind-bass')).toHaveText('SMP'); // the voice of the start is a sample voice
  await choose(page, 'bass', 'synth/classic');
  await expect(page.locator('#voice-kind-bass')).toHaveText('SYN');
  await expect(page.locator('#voice-hint-bass')).toBeHidden(); // no knobs here, so no hint about greyed ones
});

test('Feinwerte: eine Gruppe je Tabelle der gewählten Stimmen und der Mischung, ein Regler je Wert mit min, max, step und Wert; sie wechseln mit der Stimme', async ({ page }) => {
  await visit(page);
  const drawn = () => page.evaluate(() => [...document.querySelectorAll('#tunables > section')].map((g) => ({
    key: g.querySelector('.module-title').textContent,
    rows: [...g.querySelectorAll('.tune')].map((r) => {
      const i = r.querySelector('input');
      return { name: r.querySelector('label').textContent, type: i.type, min: Number(i.min), max: Number(i.max), step: Number(i.step), value: i.value, out: r.querySelector('output').textContent };
    }),
  })));
  const wanted = async () => (await tunables(page)).map((g) => ({ key: g.key, rows: g.values.map((v) => ({ name: v.name, type: 'range', min: v.min, max: v.max, step: v.step, value: String(v.now), out: String(v.now) })) }));
  const keys = async () => (await drawn()).map((g) => g.key);
  expect(await drawn()).toEqual(await wanted());
  // the web's tables: every value of each shown table, with min, max, step and the table's value (nothing is changed at the start)
  for (const g of await drawn()) {
    const table = REFERENCE[g.key];
    expect(g.rows.map((r) => r.name), g.key).toEqual(Object.keys(table));
    for (const r of g.rows) expect(r, `${g.key} ${r.name}`).toMatchObject({ min: table[r.name].min, max: table[r.name].max, step: table[r.name].step, value: String(table[r.name].value) });
  }
  // the chosen voices that have a table, then the three mix tables (mix/timing and mix/art are no fine values)
  const chosen = Object.entries((await fromSession(page, 'derived')).voices).map(([layer, v]) => `${layer}/${v.id}/${v.variant}`).filter((key) => REFERENCE[key]);
  expect(chosen.length).toBeGreaterThan(2);
  expect(await keys()).toEqual([...chosen, 'mix/bus', 'mix/pan', 'mix/room']);
  // they change with the voice
  await choose(page, 'bass', 'sample/pick');
  expect(await keys()).toContain('bass/sample/pick');
  expect(await keys()).not.toContain(KEY);
  expect(await drawn()).toEqual(await wanted());
  await choose(page, 'bass', 'synth/classic'); // a voice without a table
  expect((await keys()).filter((key) => key.startsWith('bass/'))).toEqual([]);
  await choose(page, 'chords', 'organ/rock');
  expect(await keys()).toContain('chords/organ/rock');
  expect(await drawn()).toEqual(await wanted());
});

test('Saitenstimmen: die Sitzung nimmt sie, ihre Gruppe von Feinwerten steht da, „Ton anspielen“ klingt auf ihrer Schicht, und ein Regler läuft beim Spielen; die Zeit eines Schritts wird gemessen', async ({ page }) => {
  await visit(page);
  // the names timed: the level (it may not need the voice's buffers again) and the decay (it shapes them)
  const CASES = [['bass', 'string/finger', 'bass/string/finger', ['level', 'decay']], ['chords', 'string/electric', 'chords/string/electric', ['level', 'decay']]];
  for (const [layer, value, key] of CASES) {
    await choose(page, layer, value);
    await expect(voice(page, layer), 'the select stays on the string voice').toHaveValue(value);
    const [id, variant] = value.split('/');
    expect((await fromSession(page, 'derived')).voices[layer]).toMatchObject({ id, variant });
    await expect(page.getByRole('group', { name: key, exact: true })).toHaveCount(1);
    expect(await page.locator(`#tunables input[id^="tune-${key.replaceAll('/', '-')}-"]`).count()).toBe(Object.keys(REFERENCE[key]).length);
    const peaks = await heard(page, () => note(page, layer).click());
    expect(peaks[layer], `the note of ${value}`).toBeGreaterThan(0.01);
    for (const other of ['drums', 'bass', 'chords', 'pad', 'lead', 'percussion'].filter((l) => l !== layer)) expect(peaks[other], `the note of ${value} on ${other}`).toBe(0);
    await expect(note(page, layer)).toBeEnabled();
  }
  // a slider moved on each string voice while the song plays: ten steps, each timed from the step to the session's answer, to the engine's next
  // report of the voices' state (the shell sends one after an engine call that sets voices or the track; none may come for a fine value) and to the
  // end of the shell's work on it (an export posted behind the step is answered after it: the voice's buffers are prepared again on the loader thread)
  await page.locator('#go').click();
  await expect(page.locator('#go')).toHaveText('Stopp');
  await settled(page);
  for (const [, , key, names] of CASES) for (const name of names) {
    const { min, step } = REFERENCE[key][name];
    const values = Array.from({ length: 10 }, (_, k) => Number((min + (k + 3) * step).toFixed(6)));
    const rows = await page.evaluate(async ({ id, values: list }) => {
      const { on, post } = await import('./session.js');
      const input = document.getElementById(id);
      if (!window.__marks) {
        const marks = (window.__marks = { state: null, voices: null, done: null });
        on('state', () => { marks.state ??= performance.now(); });
        on('voices', () => { marks.voices ??= performance.now(); });
        on('exportTunables', () => { marks.done ??= performance.now(); });
      }
      const marks = window.__marks;
      const out = [];
      for (const value of list) {
        Object.assign(marks, { state: null, voices: null, done: null });
        const t0 = performance.now();
        input.value = String(value);
        input.dispatchEvent(new Event('input', { bubbles: true }));
        post('exportTunables');
        while (marks.done === null && performance.now() - t0 < 10_000) await new Promise((r) => setTimeout(r, 2));
        await new Promise((r) => setTimeout(r, 150)); // a voices report after the end of the work would show here
        out.push({ answer: marks.state && +(marks.state - t0).toFixed(1), voices: marks.voices && +(marks.voices - t0).toFixed(1), done: marks.done && +(marks.done - t0).toFixed(1) });
      }
      return out;
    }, { id: `tune-${key.replaceAll('/', '-')}-${name}`, values });
    console.log(`string slider ${key} ${name}, ten steps while playing: step to answer ms ${JSON.stringify(rows.map((r) => r.answer))}; step to the end of the shell's work ms ${JSON.stringify(rows.map((r) => r.done))}; engine voices reports at ms ${JSON.stringify(rows.map((r) => r.voices))}`);
    for (const r of rows) expect(r.done, `${key}: the shell finished the step`).not.toBeNull();
    await expect(slider(page, key, name)).toHaveValue(String(values.at(-1)));
  }
  await settled(page);
  expect((await fromSession(page, 'engine')).playing, 'the song plays on').toBe(true);
  await page.locator('#go').click();
  await expect(page.locator('#go')).toHaveText('Los');
});

test('Wiedergabe: Los und Stopp; Stimme und Feinwert während des Spiels ändern, ohne Neustart', async ({ page }) => {
  await visit(page);
  await countContexts(page);
  await expect(page.locator('#go')).toHaveText('Los');
  await page.locator('#go').click();
  await expect(page.locator('#go')).toHaveText('Stopp');
  await settled(page);
  expect((await fromSession(page, 'engine')).playing).toBe(true);
  await choose(page, 'bass', 'sample/pick');
  await choose(page, 'chords', 'epiano/rhodes');
  await fill(page, 'chords/epiano/rhodes', 'index', onStep('chords/epiano/rhodes', 'index', 4));
  await choose(page, 'chords', 'organ/jazz');
  await fill(page, 'mix/pan', 'drums', onStep('mix/pan', 'drums', 6));
  await settled(page);
  expect((await fromSession(page, 'engine')).playing, 'still playing').toBe(true);
  expect(await sets(page), 'one start, no restart for a voice or a value').toBe(1);
  await page.locator('#go').click();
  await expect(page.locator('#go')).toHaveText('Los');
  await settled(page);
  expect((await fromSession(page, 'engine')).playing).toBe(false);
  await expect(page.locator('#play-message')).toHaveText('');
  expect(await contexts(page)).toBe(1);
});

test('Ton anspielen: ein Knopf je Schicht mit Ton, er klingt auf seiner Schicht und ist danach wieder bedienbar; Schlagzeug und Percussion haben keinen', async ({ page }) => {
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'toggleMute', layer: 'lead' })); // der Stil startet ohne Melodie; ihr Ton klingt nur, wenn die Schicht an ist
  await visit(page);
  await expect(page.locator('[id^="note-"]')).toHaveCount(4);
  for (const layer of ['drums', 'percussion']) await expect(note(page, layer)).toHaveCount(0);
  const layers = ['bass', 'chords', 'pad', 'lead'];
  for (const layer of layers) {
    await expect(note(page, layer)).toHaveText('Ton anspielen');
    const peaks = await heard(page, () => note(page, layer).click());
    expect(peaks[layer], `the note of the ${layer}`).toBeGreaterThan(0.005);
    for (const other of ['drums', 'bass', 'chords', 'pad', 'lead', 'percussion'].filter((l) => l !== layer)) expect(peaks[other], `the note of the ${layer} on ${other}`).toBe(0);
    await expect(note(page, layer)).toBeEnabled();
  }
});

test('Ton anspielen wartet auf die Stimme: ein Ton gleich nach der Wahl einer Sample-Stimme, deren Pack noch nicht geladen ist, klingt mit ihr und nicht mit der davor', async ({ page }) => {
  await visit(page);
  const act = (action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
  // the voice now (finger) and the one to come (upright, its pack not read in this app run) get fine values that tell them apart: the new voice's level
  // is 12 times the old one's, and the voices' own randomness is off
  for (const key of ['bass/sample/finger', 'bass/sample/upright']) for (const name of ['humanDb', 'humanCents']) await act({ action: 'setTunable', key, name, value: 0 });
  await act({ action: 'setTunable', key: 'bass/sample/finger', name: 'level', value: 0.5 });
  await act({ action: 'setTunable', key: 'bass/sample/upright', name: 'level', value: 6 });
  const before = await heard(page, () => note(page, 'bass').click());
  // select and note with nothing awaited between (heard settles before its trigger, not inside it): the note is queued behind the voice's job
  const after = await heard(page, async () => { await voice(page, 'bass').selectOption('sample/upright'); await note(page, 'bass').click(); });
  console.log(`note at once after the choice: old voice (level 0.5) ${before.bass}, new voice (level 6) ${after.bass} (${after.bass / before.bass})`);
  expect(before.bass, 'the note of the voice before').toBeGreaterThan(0.001);
  expect(after.bass, 'the note sounds with the new voice (a note of the old one would be as loud as before)').toBeGreaterThan(3 * before.bass);
  for (const other of ['drums', 'chords', 'pad', 'lead', 'percussion']) expect(after[other], `the note on ${other}`).toBe(0);
});

test('Sample-Stimmen: der Ladezustand wird bei jeder gewählten Variante bereit; eine Synth-Stimme hat keinen', async ({ page }) => {
  await visit(page);
  const status = page.locator('#voice-status-bass');
  await expect(status).toHaveAttribute('role', 'status'); // announced when it changes
  await choose(page, 'bass', 'sample/upright');
  await expect(status).toHaveText('bereit', { timeout: 20_000 });
  await choose(page, 'bass', 'sample/pick');
  await expect(status).toHaveText('bereit', { timeout: 20_000 });
  await choose(page, 'bass', 'synth/classic');
  await expect(status).toHaveText('');
  await expect(page.locator('#voice-kind-bass')).toHaveText('SYN');
});

test('Ein bewegter Regler ändert den Pegel der Schicht messbar: der Ton von Bass-Finger bei Pegel 2 ist halb so laut wie bei Pegel 4', async ({ page }) => {
  await visit(page);
  await choose(page, 'bass', 'sample/finger');
  // the voice's own randomness off (humanDb, humanCents: drawn per note), so that two notes differ by the level alone
  await fill(page, KEY, 'humanDb', 0);
  await fill(page, KEY, 'humanCents', 0);
  await fill(page, KEY, 'level', 4); // (the table's value is 6.2)
  const full = await heard(page, () => note(page, 'bass').click());
  await fill(page, KEY, 'level', 2);
  const half = await heard(page, () => note(page, 'bass').click());
  console.log(`through the slider: level 4 ${full.bass}, level 2 ${half.bass} (${half.bass / full.bass})`);
  expect(full.bass, 'the note at level 4').toBeGreaterThan(0.01);
  expect(half.bass / full.bass, 'level 2 against level 4').toBeCloseTo(0.5, 2);
  const level = (await tunables(page)).find((g) => g.key === KEY).values.find((v) => v.name === 'level');
  expect(level).toMatchObject({ value: 6.2, now: 2, changed: true });
  await expect(slider(page, KEY, 'level')).toHaveValue('2');
  await expect(page.locator('#tune-bass-sample-finger-level-note')).toHaveText('geändert, Tabelle 6.2');
});

test('Export: genau die geänderten Werte in der Form von sound.json: keiner, einer, mehrere, nach „Alle zurücksetzen“ keiner; die Zwischenablage gesperrt: der Text steht markiert im Feld', async ({ page }) => {
  await visit(page);
  const text = page.locator('#export-text');
  const exportNow = async () => {
    await page.locator('#export').click();
    await settled(page); // the export is answered in order with the actions before it
    return text.inputValue();
  };
  const form = (key, name, value) => // sound.json's form: min, max, step and the new value
    { const { min, max, step } = REFERENCE[key][name]; return { min, max, step, value }; };

  // none changed: the page says so, the field is empty
  expect(await exportNow()).toBe('');
  await expect(page.locator('#tools-message')).toHaveText(de['audition.nothing']);
  // a value set to the table's own value is held but not changed: still nothing
  await fill(page, KEY, 'level', REFERENCE[KEY].level.value);
  expect(await exportNow()).toBe('');
  await expect(page.locator('#tools-message')).toHaveText(de['audition.nothing']);

  // one
  await fill(page, KEY, 'level', 2);
  let shown = await exportNow();
  expect(JSON.parse(shown)).toEqual({ [KEY]: { level: form(KEY, 'level', 2) } });
  expect(shown, 'the form of JSON.stringify(…, null, 2)').toBe(JSON.stringify(JSON.parse(shown), null, 2));
  // the clipboard is denied in the tests: the text stays in the field, selected, and the page says so
  await expect(page.locator('#tools-message')).toHaveText(de['ui.profileCopyFailed']);
  expect(await text.evaluate((e) => [e.selectionStart, e.selectionEnd, e.value.length])).toEqual([0, shown.length, shown.length]);
  await expect(text).toHaveAttribute('readonly', '');

  // several, over two tables: the names in the table's order
  const humanDb = onStep(KEY, 'humanDb', 7), drums = onStep('mix/pan', 'drums', 27);
  await fill(page, KEY, 'humanDb', humanDb);
  await fill(page, 'mix/pan', 'drums', drums);
  shown = await exportNow();
  const exported = JSON.parse(shown);
  expect(exported).toEqual({ [KEY]: { level: form(KEY, 'level', 2), humanDb: form(KEY, 'humanDb', humanDb) }, 'mix/pan': { drums: form('mix/pan', 'drums', drums) } });
  expect(Object.keys(exported[KEY])).toEqual(Object.keys(REFERENCE[KEY]).filter((name) => name in exported[KEY]));
  expect(JSON.stringify(exported, null, 2)).toBe(shown);

  // all back: none (and the field holds none of the values before)
  await page.locator('#reset').click();
  await answered(page);
  await expect(page.locator('#tools-message')).toHaveText(de['audition.resetDone']);
  await expect(text).toHaveValue('');
  expect(await exportNow()).toBe('');
  await expect(page.locator('#tools-message')).toHaveText(de['audition.nothing']);
  for (const [key, name] of [[KEY, 'level'], [KEY, 'humanDb'], ['mix/pan', 'drums']]) await expect(slider(page, key, name)).toHaveValue(String(REFERENCE[key][name].value));
  expect((await tunables(page)).flatMap((g) => g.values).filter((v) => v.changed)).toEqual([]);
});

test('Der Text des Exports ist nie veraltet: ein Regler, eine Stimme und „Alle zurücksetzen“ leeren das Feld und die Zeile darunter', async ({ page }) => {
  await visit(page);
  const text = page.locator('#export-text');
  const exportNow = async () => { await page.locator('#export').click(); await settled(page); return text.inputValue(); };
  await fill(page, KEY, 'level', 2);
  expect(JSON.parse(await exportNow())[KEY].level.value).toBe(2);
  // a slider
  await fill(page, KEY, 'level', 3);
  await expect(text, 'after a slider').toHaveValue('');
  await expect(page.locator('#tools-message')).toHaveText('');
  expect(JSON.parse(await exportNow())[KEY].level.value).toBe(3);
  // a voice
  await choose(page, 'bass', 'sample/pick');
  await expect(text, 'after a voice').toHaveValue('');
  await expect(page.locator('#tools-message')).toHaveText('');
  expect(await exportNow()).toContain(KEY); // the value of the voice before still holds and is exported
  // all back
  await page.locator('#reset').click();
  await answered(page);
  await expect(text, 'after all back').toHaveValue('');
});

test('Zwei schnelle Schritte eines Reglers: er zeigt die Hand, bis die Antwort auf den letzten da ist, und endet beim zweiten Wert', async ({ page }) => {
  await visit(page);
  await choose(page, 'bass', 'sample/finger');
  const seen = await page.evaluate(async ({ id, one, two }) => {
    const { on, post } = await import('./session.js');
    const input = document.getElementById(id);
    const answers = []; // what the slider shows when an answer to a step has been drawn (this listener runs after the page's)
    on('state', () => answers.push(input.value));
    const step = (value) => { input.value = String(value); input.dispatchEvent(new Event('input', { bubbles: true })); };
    step(one);
    post('exportTunables'); // a message of the queue between the two steps: the first keeps its own answer (it is not replaced by the second)
    step(two);
    const shown = input.value; // at once: the hand's
    while (window.__btg.answered < window.__btg.sent) await new Promise((r) => setTimeout(r, 20));
    await new Promise((r) => setTimeout(r, 200));
    return { shown, answers, last: input.value };
  }, { id: 'tune-bass-sample-finger-level', one: 2, two: 3 });
  console.log(`two quick steps: ${JSON.stringify(seen)}`);
  expect(seen.shown, 'at once').toBe('3');
  expect(seen.answers.length, 'answers drawn').toBeGreaterThanOrEqual(2); // each step was answered: the first one too
  expect(seen.answers, 'the slider at each answer').toEqual(seen.answers.map(() => '3'));
  expect(seen.last).toBe('3');
  await answered(page);
  expect((await tunables(page)).find((g) => g.key === KEY).values.find((v) => v.name === 'level')).toMatchObject({ now: 3, changed: true });
  await expect(slider(page, KEY, 'level')).toHaveValue('3');
});

test('Nur mit der Tastatur: zu einem Regler gehen, mit der Pfeiltaste ändern, exportieren, zurücksetzen; jedes Bedienelement ist erreichbar', async ({ page }) => {
  await visit(page);
  const focused = () => page.evaluate(() => document.activeElement?.id ?? '');
  const tabTo = async (id, key = 'Tab') => {
    for (let i = 0; i < 150; i++) {
      if ((await focused()) === id) return;
      await page.keyboard.press(key);
    }
    throw new Error(`${id} was not reached with ${key}; the focus is on ${JSON.stringify(await focused())}`);
  };
  const name = Object.keys(REFERENCE[KEY])[0], { min, step, value } = REFERENCE[KEY][name];
  const id = `tune-bass-sample-finger-${name}`;
  // every control can be reached: Tab from the top finds each of them
  for (const control of ['go', ...['drums', 'bass', 'chords', 'pad', 'lead', 'percussion'].map((l) => `voice-${l}`), 'note-bass', 'note-chords', 'note-pad', 'note-lead', 'reset', 'export', 'export-text', id]) await tabTo(control);
  await expect(slider(page, KEY, name)).toBeFocused();
  await expect(slider(page, KEY, name)).toHaveCSS('outline-style', 'solid'); // the focus is visible
  await expect(slider(page, KEY, name)).toHaveCSS('outline-width', '3px');
  // a value changed with the arrow key
  await page.keyboard.press('ArrowRight');
  await answered(page);
  const after = Number((value + step).toFixed(6));
  await expect(slider(page, KEY, name)).toHaveValue(String(after));
  expect(await focused(), 'the focus stays on the slider through the answer').toBe(id);
  await expect(slider(page, KEY, name)).toHaveAccessibleDescription(`geändert, Tabelle ${value}`);
  // exported with Enter on the export button
  await tabTo('export', 'Shift+Tab');
  await page.keyboard.press('Enter');
  await settled(page);
  expect(JSON.parse(await page.locator('#export-text').inputValue())).toEqual({ [KEY]: { [name]: { min, max: REFERENCE[KEY][name].max, step, value: after } } });
  // all back with Space on the reset button
  await tabTo('reset', 'Shift+Tab');
  await page.keyboard.press('Space');
  await answered(page);
  await expect(page.locator('#tools-message')).toHaveText(de['audition.resetDone']);
  await expect(slider(page, KEY, name)).toHaveValue(String(value));
  await expect(page.locator('#export-text')).toHaveValue('');
});

test('Kein waagerechtes Scrollen bei den Fenstergrößen der Tests, in beiden Sprachen; senkrecht scrollt die Seite', async ({ page }) => {
  await visit(page);
  const measure = () => page.evaluate(() => {
    const out = [...document.querySelectorAll('main *')].filter((e) => { const r = e.getBoundingClientRect(); return r.width > 0 && (r.right > innerWidth + 0.5 || r.left < -0.5); }).map((e) => `${e.tagName}.${e.className}#${e.id}`);
    return { across: document.documentElement.scrollWidth - document.documentElement.clientWidth, out, down: document.documentElement.scrollHeight - innerHeight };
  });
  for (const lang of ['de', 'en']) {
    await chooseLanguage(page, lang);
    await expect(page.locator('html')).toHaveAttribute('lang', lang);
    for (const [width, height] of [[1600, 960], [1366, 768], [1280, 900], [1024, 768], [768, 900], [480, 900]]) {
      await page.setViewportSize({ width, height });
      const m = await measure();
      expect(m.across, `${lang} ${width}x${height}: sideways scroll`).toBe(0);
      expect(m.out, `${lang} ${width}x${height}: elements outside the window`).toEqual([]);
      expect(m.down, `${lang} ${width}x${height}: the page scrolls down`).toBeGreaterThan(0);
    }
  }
  await fontsLoaded(page);
});

test('Beide Sprachen und Zugänglichkeit: Namen, Gruppen, Werttexte, Meldungen als Status; die Texte der Seite sind übersetzt', async ({ page }) => {
  await visit(page);
  await expect(page.locator('html')).toHaveAttribute('lang', 'de');
  await expect(page).toHaveTitle('Hörprobe');
  await expect(page.getByRole('group', { name: 'Feinwerte' })).toBeVisible();
  await expect(page.getByRole('group', { name: 'Stimmen' })).toBeVisible();
  await expect(page.getByRole('group', { name: KEY, exact: true })).toBeVisible(); // a group with the table's name
  await expect(page.locator('#tunables').getByRole('region')).toHaveCount(0); // not a landmark for each table
  await expect(note(page, 'bass')).toHaveAccessibleName('Ton anspielen: Bass');
  for (const id of ['play-message', 'tools-message']) await expect(page.locator(`#${id}`)).toHaveAttribute('role', 'status');
  // every slider has its value's name and its value as text
  const bad = await page.locator('#tunables input').evaluateAll((els) => els.filter((i) => i.labels.length !== 1 || i.labels[0].textContent === ''
    || i.getAttribute('aria-label') !== `${i.closest('section').querySelector('.module-title').textContent} ${i.labels[0].textContent}` || i.getAttribute('aria-valuetext') !== i.value).map((i) => i.id));
  expect(bad).toEqual([]);
  // the name says which table the value belongs to ("level" is in about 15 tables)
  await expect(slider(page, KEY, 'level')).toHaveAccessibleName(`${KEY} level`);
  await fill(page, KEY, 'level', 2);
  await expect(slider(page, KEY, 'level')).toHaveAttribute('aria-valuetext', '2 (geändert, Tabelle 6.2)');
  await expect(slider(page, KEY, 'level')).toHaveAccessibleDescription('geändert, Tabelle 6.2');
  await expect(page.locator('#tunables .tune[data-changed="true"]')).toHaveCount(1);
  await expect(page.locator('[id="tune-bass-sample-finger-level"]').locator('xpath=ancestor::div[contains(@class,"tune")]').locator('output')).toHaveAttribute('aria-live', 'off');
  // the plain words, in English
  await chooseLanguage(page, 'en');
  await expect(page.locator('html')).toHaveAttribute('lang', 'en');
  await expect(page).toHaveTitle('Audition');
  await expect(page.locator('#go')).toHaveText('Go');
  await expect(page.locator('#reset')).toHaveText(en['audition.reset']);
  await expect(page.locator('#export')).toHaveText('Export values');
  await expect(note(page, 'bass')).toHaveAccessibleName('Play a note: Bass');
  await expect(page.locator('label[for="voice-bass"]')).toHaveText('Voice');
  await expect(page.getByRole('group', { name: 'Fine values' })).toBeVisible();
  await expect(page.locator('#tune-bass-sample-finger-level-note')).toHaveText('changed, table 6.2');
  await page.locator('#export').click();
  await settled(page);
  await expect(page.locator('#tools-message')).toHaveText(en['ui.profileCopyFailed']);
  // no raw key on the page
  const raw = await page.locator('main').evaluate((m) => m.innerText.match(/\b(audition|ui|layer|voice|variant|scale|style)\.[A-Za-z.]+/g) ?? []);
  expect(raw).toEqual([]);
  await fontsLoaded(page);
});

test('Eine Schrift, deren Laden nie endet, hält die Seite nicht leer: nach wenigen Sekunden zeichnet sie trotzdem', async ({ page }) => {
  await page.addInitScript(() => { document.fonts.load = () => new Promise(() => {}); }); // every font the page waits for is held back for ever
  await page.goto(new URL('/app/audition.html', page.url()).href);
  await expect(page.locator('#go')).toHaveText('Los', { timeout: 10_000 });
  await expect(page.locator('#tunables .tune').first()).toBeVisible();
  await fontsLoaded(page); // the faces the drawn text asks for are loaded before the test ends
});

test('Die Seite hat jede Schrift, die sie braucht, geladen, wenn sie ihren ersten Text zeichnet', async ({ page }) => {
  // the moment "Los" first stands in #go (the page draws from the answer to its sync): the faces of app.css, as the page's own fonts, are loaded then,
  // not asked for by the text that has just appeared (a request still under way when a test or the app ends is a failed request)
  await page.addInitScript(() => {
    addEventListener('DOMContentLoaded', () => {
      const go = document.getElementById('go');
      new MutationObserver(() => {
        if (go.textContent && !window.__facesAtFirstText) window.__facesAtFirstText = [...document.fonts].map((f) => `${f.family} ${f.weight} ${f.status}`);
      }).observe(go, { childList: true, characterData: true, subtree: true });
    });
  });
  await visit(page);
  const faces = await page.evaluate(() => window.__facesAtFirstText);
  for (const face of ['Barlow 400', 'Barlow 500', 'Barlow 600', '"Share Tech Mono" 400', 'Share Tech Mono 400']) {
    if (face.startsWith('"')) continue; // the family's spelling as FontFace gives it is the unquoted one
    expect(faces.filter((f) => f.startsWith(`${face} `)), face).toEqual([`${face} loaded`]);
  }
});
