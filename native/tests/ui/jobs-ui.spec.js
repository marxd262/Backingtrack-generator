// Aufgaben (Jobs) in der Hauptoberfläche: je Schicht mit Aufgaben ein LCD-Select in ihrem Instrument-Modul (Lead: Job, Percussion: Part);
// die Griffe der Akkordspur stehen im Modul „Folge“ neben der Akkordfarbe, nur mit einer Gitarre. Wechsel live ohne Neustart, Percussion
// startet aus, beide Sprachen ohne rohe Schlüssel.
// Portiert aus tests/e2e/jobs-ui.spec.js: die App lädt ihre Seite; die AudioContexts zählt count-helpers.js an den Meldungen der Hülle; die
// Sprache wählt die Leiste der App.
import { test, expect, answered, chooseLanguage, fromSession, settled } from './fixture.js';
import { chooseStyle, openSetup } from './style-helpers.js';
import { contexts, countContexts } from './count-helpers.js';

const RAW_KEY = /^(ui|tag|style|err|layer|scale|mode|category|view|group|timbre|voice|variant|chord|groove|meter|job|hint)\.[A-Za-z.]+$/;

test.use({ locale: 'de-DE' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 900 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await countContexts(page);
  await openSetup(page);
});

const module = (page, id) => page.locator(`.instrument[data-layer="${id}"]`);
const job = (page, layer) => page.locator(`#job-${layer}`);
const values = (page, layer) => job(page, layer).locator('option').evaluateAll((els) => els.map((e) => e.value));
// eine Stimme der Akkordspur wählen und die Antwort abwarten
const chordVoice = async (page, value) => { await page.locator('#voice-chords').selectOption(value); await answered(page); };
const chordsJob = async (page) => { await answered(page); return (await fromSession(page, 'state')).track.jobs.chords; };

test('Lead-Modul: Auswahl Job mit Standard "off", alle acht Aufgaben; Percussion-Modul: Part mit Standard "mixed", alle sieben', async ({ page }) => {
  await expect(job(page, 'lead')).toHaveValue('off');
  await expect(page.locator('label[for="job-lead"]')).toHaveText('Lead-Aufgabe');
  expect(await values(page, 'lead')).toEqual(['off', 'fills', 'arpeggio', 'melody', 'callResponse', 'riff', 'seq8', 'seq16']);
  await expect(job(page, 'percussion')).toHaveValue('mixed');
  await expect(page.locator('label[for="job-percussion"]')).toHaveText('Percussion-Part');
  expect(await values(page, 'percussion')).toEqual(['mixed', 'shaker', 'tambourine', 'congas', 'bongos', 'claves', 'cowbell']);
  // Schichten ohne Aufgaben bekommen keine Auswahl; Lead hat die Verzerrer, Percussion keine Knöpfe, aber den Hinweis
  await expect(page.locator('select[id^="job-"]')).toHaveCount(5); // dazu der Bass, die Griffe der Akkorde und das Pad
  await expect(module(page, 'lead').locator('.knob-cell:not(.synth-quick) input[type="range"]')).toHaveCount(5); // ohne die Schnellregler des Synths (nur mit ihm sichtbar)
  await expect(module(page, 'percussion').locator('input[type="range"]')).toHaveCount(0);
  await expect(module(page, 'percussion')).toContainText('Raum des Schlagzeugs');
});

test('Folge: Griffe nur mit Gitarre; die Wahl bleibt im Song, auch wenn die Auswahl mit Tasten verschwindet', async ({ page }) => {
  await chordVoice(page, 'sample/guitar');
  await expect(page.locator('#mod-progression #job-chords')).toBeVisible();
  await expect(job(page, 'chords')).toHaveValue('barre');
  expect(await values(page, 'chords')).toEqual(['barre', 'led']);
  await expect(page.locator('label[for="job-chords"]')).toHaveText('Griffe');
  await expect(page.locator('label[for="job-chords"]')).toHaveAttribute('data-i18n-hint', 'hint.job.chords');
  await job(page, 'chords').selectOption('led');
  expect(await chordsJob(page)).toBe('led');
  await chordVoice(page, 'sample/epiano');
  await expect(job(page, 'chords')).toBeHidden();
  expect(await chordsJob(page)).toBe('led');
  await chordVoice(page, 'sample/guitar');
  await expect(job(page, 'chords')).toBeVisible();
  await expect(job(page, 'chords')).toHaveValue('led');
});

test('die Griffe stehen in der Fußzeile der Folge direkt nach der Akkordfarbe, nicht im Akkordmodul; ihr Display so hoch wie das der Akkordfarbe', async ({ page }) => {
  await chordVoice(page, 'sample/guitar');
  await expect(page.locator('#mod-progression .prog-foot > #chord-color + #job-slot-chords #job-chords')).toBeVisible();
  await expect(module(page, 'chords').locator('#job-chords')).toHaveCount(0);
  await expect(module(page, 'chords').locator('.inst-job')).toBeHidden();
  const color = await page.locator('#chord-color .lcd-select').boundingBox();
  const shapes = await page.locator('#job-slot-chords .lcd-select').boundingBox();
  expect(shapes.height).toBe(color.height);
});

// Bass (Basslinie oder Sequenz) und Pad (Fläche oder Drohne): klein unter den Knöpfen (die Zeilen 1 und 2, wo Lead und Percussion ihre Aufgabe haben, sind hier voll)
for (const { layer, jobs, voices } of [{ layer: 'bass', jobs: ['line', 'seq8', 'seq16'], voices: ['sample/finger', 'modeld/mono'] }, { layer: 'pad', jobs: ['pad', 'follow', 'stay'], voices: ['sample/strings', 'modeld/poly'] }]) {
  test(`${layer}: Spielweise mit dem Standard zuerst; ohne Scrollen ganz zu sehen und unter den Knöpfen, mit Sample und mit Synth, deutsch und englisch`, async ({ page }) => {
    await expect(job(page, layer)).toHaveValue(jobs[0]);
    expect(await values(page, layer)).toEqual(jobs);
    await expect(page.locator(`label[for="job-${layer}"]`)).toHaveText('Spielweise');
    await expect(page.locator(`label[for="job-${layer}"]`)).toHaveAttribute('data-i18n-hint', `hint.job.${layer}`);
    for (const language of ['de', 'en']) {
      await chooseLanguage(page, language);
      for (const voice of voices) {
        await page.locator(`#voice-${layer}`).selectOption(voice);
        await answered(page);
        for (const width of [1280, 1360, 1440, 1920]) {
          await page.setViewportSize({ width, height: 900 });
          const at = await module(page, layer).evaluate((m, id) => {
            const box = (el) => el.getBoundingClientRect(), el = m.querySelector(`#job-${id}`), select = box(el), knobs = [...m.querySelectorAll('.knob-cell')].filter((c) => !c.hidden).map(box);
            const style = getComputedStyle(el), pen = document.createElement('canvas').getContext('2d');
            pen.font = `${style.fontWeight} ${style.fontSize} ${style.fontFamily}`;
            const text = Math.max(...[...el.options].map((o) => pen.measureText(o.text).width)), room = el.clientWidth - parseFloat(style.paddingLeft) - parseFloat(style.paddingRight);
            return { scrolls: m.scrollHeight > m.clientHeight, below: Math.min(...knobs.map((k) => select.top - k.bottom)), inside: box(m).bottom - select.bottom, height: select.height, spare: room - text,
              afterKnobs: [...m.querySelectorAll('.knob-cell input')].every((k) => k.compareDocumentPosition(el) & Node.DOCUMENT_POSITION_FOLLOWING) };
          }, layer);
          expect(at, `${voice} bei ${width}, ${language}`).toMatchObject({ scrolls: false, afterKnobs: true });
          expect(at.below).toBeGreaterThanOrEqual(0);
          expect(at.inside).toBeGreaterThanOrEqual(3);
          expect(at.height).toBeGreaterThanOrEqual(22);
          expect(at.spare, `Platz für den Text, ${voice} bei ${width}, ${language}`).toBeGreaterThanOrEqual(0);
        }
      }
    }
    await page.setViewportSize({ width: 700, height: 900 });
    expect(await job(page, layer).evaluate((el) => el.getBoundingClientRect().height)).toBeGreaterThanOrEqual(44);
    await job(page, layer).selectOption(jobs[1]);
    await answered(page);
    expect((await fromSession(page, 'state')).track.jobs[layer]).toBe(jobs[1]);
  });
}

// Fülle (wie viele Töne ein Anschlag der Akkorde hat): ein Drehknopf direkt hinter den Griffen, mit jeder Stimme
test('Folge: die Fülle steht direkt hinter den Griffen, ohne Gitarre hinter der Akkordfarbe; bei 360, 1280 und 1600 px ganz zu sehen und nicht höher als die Griffe', async ({ page }) => {
  const cell = page.locator('#mod-progression .prog-foot > #job-slot-chords + #fullness-cell');
  for (const voice of ['sample/epiano', 'organ/jazz', 'synth/classic']) {
    await chordVoice(page, voice);
    await expect(page.locator('#job-slot-chords')).toBeHidden();
    await expect(cell).toBeVisible();
    await expect(page.locator('#fullness')).toBeEnabled();
  }
  await chordVoice(page, 'sample/guitar');
  await expect(cell).toBeVisible();
  await expect(page.getByRole('slider', { name: 'Fülle' })).toHaveCount(1);
  // Akkordfarbe und Griffe behalten die Breite, die sie ohne die Fülle hätten (sonst sind ihre Namen abgeschnitten); englisch ist der Name des Knopfs breiter
  const widths = async () => Promise.all(['#chord-color', '#job-slot-chords'].map(async (s) => (await page.locator(s).boundingBox()).width));
  for (const lang of ['en', 'de']) {
    await page.setViewportSize({ width: 1280, height: 900 });
    await chooseLanguage(page, lang);
    for (const width of [1280, 1440, 1600, 1620, 1680, 1707, 1920, 2560]) {
      await page.setViewportSize({ width, height: 900 });
      const withKnob = await widths();
      await page.locator('#fullness-cell').evaluate((el) => { el.style.display = 'none'; });
      const without = await widths();
      await page.locator('#fullness-cell').evaluate((el) => { el.style.display = ''; });
      expect.soft(withKnob, `${lang}, ${width} px`).toEqual(without);
    }
  }
  for (const width of [360, 1280, 1600]) {
    await page.setViewportSize({ width, height: 900 });
    const box = await cell.boundingBox(), foot = await page.locator('#mod-progression .prog-foot').boundingBox();
    expect(box.x, `${width} px`).toBeGreaterThanOrEqual(foot.x);
    expect(box.x + box.width, `${width} px`).toBeLessThanOrEqual(foot.x + foot.width + 0.5);
    expect(box.height, `${width} px`).toBeLessThanOrEqual((await page.locator('#job-slot-chords').boundingBox()).height + 0.5);
    expect(await page.locator('label[for="fullness"]').evaluate((el) => el.scrollWidth <= el.clientWidth + 1), `${width} px: Name abgeschnitten`).toBe(true);
  }
});

test('Percussion und Lead starten aus (ein Backingtrack trägt keine Melodie: die Besetzung des Stils); sechs Spurnamen', async ({ page }) => {
  await expect(page.locator('#lane-buttons [data-layer]')).toHaveCount(6);
  await expect(page.locator('#lane-buttons [data-layer="percussion"]')).toHaveAttribute('data-muted', 'true');
  await expect(page.locator('#lane-buttons [data-layer="lead"]')).toHaveAttribute('data-muted', 'true');
});

test('Aufgabe während der Wiedergabe wechseln: die Wiedergabe läuft weiter, kein neuer AudioContext', async ({ page }) => {
  await page.locator('#play-go').click();
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  await job(page, 'lead').selectOption('melody');
  await job(page, 'percussion').selectOption('congas');
  await page.waitForTimeout(500);
  await settled(page); // die Antworten und was die Engine mit ihnen tut (die Auswahl zeigt bis zur Antwort die Hand)
  await expect(job(page, 'lead')).toHaveValue('melody');
  await expect(job(page, 'percussion')).toHaveValue('congas');
  await expect(page.locator('#play-go')).toHaveText('Stopp');
  expect(await contexts(page)).toBe(1);
  await page.locator('#play-go').click();
});

test('ein Stilwechsel lässt die gewählten Aufgaben stehen', async ({ page }) => {
  await job(page, 'lead').selectOption('arpeggio');
  await chordVoice(page, 'sample/guitar');
  await job(page, 'chords').selectOption('led');
  await answered(page);
  await chooseStyle(page, 'blues');
  await expect(job(page, 'lead')).toHaveValue('arpeggio');
  expect(await chordsJob(page)).toBe('led');
});

test('Sprachwechsel: Aufgabennamen in Englisch ohne rohe Schlüssel, danach wieder Deutsch', async ({ page }) => {
  await chordVoice(page, 'sample/guitar');
  await chooseLanguage(page, 'en');
  await expect(page.locator('label[for="job-lead"]')).toHaveText('Lead job');
  await expect(page.locator('label[for="job-chords"]')).toHaveText('Shapes');
  await expect(job(page, 'chords').locator('option[value="led"]')).toHaveText('led');
  await expect(job(page, 'percussion').locator('option[value="tambourine"]')).toHaveText('Tambourine');
  const texts = await page.locator('#rack-instruments').evaluate((el) => [...el.querySelectorAll('h3, label, option, p')].map((n) => n.textContent.trim()).filter(Boolean));
  for (const text of texts) expect(RAW_KEY.test(text), text).toBe(false);
  await chooseLanguage(page, 'de');
  await expect(job(page, 'percussion').locator('option[value="tambourine"]')).toHaveText('Tamburin');
});

test('die Tasten ‹ › am Display schalten die Aufgabe weiter, am Ende ist die Taste aus', async ({ page }) => {
  const [prev, next] = await module(page, 'lead').locator('.inst-job .lcd-btn').all();
  await expect(prev).toBeDisabled();
  await next.click();
  await answered(page); // die Auswahl zeigt die Hand bis zur Antwort
  await expect(job(page, 'lead')).toHaveValue('fills');
  await expect(prev).toBeEnabled();
  await job(page, 'lead').selectOption('seq16'); // die letzte Aufgabe
  await answered(page);
  await expect(next).toBeDisabled();
});
