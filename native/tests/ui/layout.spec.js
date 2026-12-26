// Seitengerüst der Spielseite: Kopfleiste, Visualisierung und Rack; Fokus ⇄ Einstellen, gemerkt; die Seite scrollt nie.
// Portiert aus tests/e2e/layout.spec.js: die App lädt ihre Seite; AudioContexts und Instrumentensätze zählt count-helpers.js an den Meldungen der
// Hülle; Fokus/Einstellen merkt der Speicher der WebView (backingtrack.layout), ein Neuladen bleibt ein Neuladen; die Sprache wählt die Leiste
// der App, die eigenen Sprachtasten der Seite stehen dort verborgen.
import { test, expect, answered, chooseLanguage } from './fixture.js';
import { countContexts, sets, contexts } from './count-helpers.js';

const BAR_TIMEOUT = 10_000;

test.use({ locale: 'de-DE', reducedMotion: 'reduce' });

test.beforeEach(async ({ page }) => {
  await page.setViewportSize({ width: 1600, height: 960 });
  await expect(page.locator('#go')).toHaveText(/\S/);
  await countContexts(page);
});

const rack = (page) => page.locator('#rack');
const modeSwitch = (page) => page.locator('#mode-switch');
const savedLayout = (page) => page.evaluate(() => JSON.parse(localStorage.getItem('backingtrack.layout')));
const pageScroll = (page) => page.evaluate(() => ({
  y: document.documentElement.scrollHeight - innerHeight,
  x: document.documentElement.scrollWidth - document.documentElement.clientWidth,
}));
const overlaps = (a, b) => a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
// Leinwand und Puffer passen zusammen (fitCanvas zeichnet in der neuen Größe)
const canvasSize = (page, id) => page.locator(id).evaluate((c) => ({
  height: c.clientHeight,
  fits: c.width === Math.round(c.clientWidth * devicePixelRatio) && c.height === Math.round(c.clientHeight * devicePixelRatio),
}));

test('1600 × 960 im Zustand Einstellen: Seite scrollt nicht, Visualisierung und Rack überlappen nicht, das Rack scrollt in sich', async ({ page }) => {
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  expect(await pageScroll(page)).toEqual({ y: 0, x: 0 });
  const [viz, box] = await Promise.all([page.locator('#viz').boundingBox(), rack(page).boundingBox()]);
  expect(overlaps(viz, box)).toBe(false);
  expect(box.y + box.height).toBeLessThanOrEqual(960);
  expect(await rack(page).evaluate((el) => getComputedStyle(el).overflow)).toBe('auto');
  // Module in Reihen (Lied, Instrumente, Mischung): das Rack scrollt nur senkrecht, kein Modul ragt über den Rand, die Instrumente sind gleich breit
  expect(await rack(page).evaluate((el) => el.scrollWidth - el.clientWidth)).toBe(0);
  const boxes = await page.locator('#rack .module').evaluateAll((els) => els.map((el) => { const r = el.getBoundingClientRect(); return { x: r.x, right: r.right, y: r.y, w: Math.round(r.width), inst: el.classList.contains('instrument') }; }));
  for (const b of boxes) expect(b.x >= box.x && b.right <= box.x + box.width + 0.5, JSON.stringify(b)).toBe(true);
  expect(new Set(boxes.filter((b) => b.inst).map((b) => b.w)).size).toBe(1);
  const ys = boxes.map((b) => b.y); // Reihen von oben nach unten in DOM-Reihenfolge
  expect(ys).toEqual([...ys].sort((a, b) => a - b));
  const ids = await page.locator('#rack > .rack-row > *').evaluateAll((els) => els.map((el) => el.id));
  expect(ids).toEqual(['mod-harmony', 'mod-progression', 'mod-rhythm', 'mod-character', 'rack-instruments', 'mod-mixer', 'mod-master']);
});

// eine Spur ist so hoch, dass man sieht, wie voll sie spielt (26 px, darin die Balken); unter ihr endet das Modul
const laneRoom = (page) => page.evaluate(() => {
  const lanes = document.getElementById('lanes').getBoundingClientRect(), module = document.getElementById('mod-song').getBoundingClientRect();
  return { lane: lanes.height / document.querySelectorAll('.lane-buttons > *').length, inside: lanes.bottom <= module.bottom };
});

test('1366 × 768: Griffbrett, Display und Spuren ganz sichtbar, keine Spur gestaucht; die Seite scrollt nur senkrecht, das Rack auch', async ({ page }) => {
  await page.setViewportSize({ width: 1366, height: 768 });
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  for (const id of ['.play-head', '#fretboard', '#now-lcd', '#lanes']) await expect(page.locator(id), id).toBeInViewport({ ratio: 1 });
  const room = await laneRoom(page);
  expect(room.lane).toBeGreaterThanOrEqual(26);
  expect(room.inside).toBe(true);
  const scroll = await pageScroll(page);
  expect(scroll.x).toBe(0);
  expect(scroll.y).toBeLessThan(80);
  expect(await rack(page).evaluate((el) => ({ down: el.scrollHeight > el.clientHeight, across: el.scrollWidth > el.clientWidth }))).toEqual({ down: true, across: false });
  const boxes = await Promise.all(['.play-head', '#mod-fretboard', '#mod-now', '#mod-song'].map((s) => page.locator(s).boundingBox()));
  for (let i = 0; i < boxes.length; i++) for (let j = i + 1; j < boxes.length; j++) expect(overlaps(boxes[i], boxes[j]), `${i} ${j}`).toBe(false);
});

test('Schalter Fokus/Einstellen: Rack und Formfelder nur im Zustand Einstellen, gemerkt über Neuladen', async ({ page }) => {
  await page.locator('#tune-btn').click();
  const sw = modeSwitch(page);
  await expect(sw).toHaveAttribute('role', 'switch');
  await expect(sw).toHaveAccessibleName('Einstellen');
  await expect(sw).toHaveAttribute('aria-checked', 'true');
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'setup');
  for (const id of ['#rack', '#form-song', '#form-insp']) await expect(page.locator(id), id).toBeVisible();

  await sw.click();
  await expect(sw).toHaveAttribute('aria-checked', 'false');
  await expect(sw).toBeFocused();
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'focus');
  for (const id of ['#rack', '#form-song', '#form-insp']) await expect(page.locator(id), id).toBeHidden();
  for (const id of ['#fretboard', '#now-lcd', '#lanes', '#form-strip']) await expect(page.locator(id), id).toBeVisible();
  expect(await pageScroll(page)).toEqual({ y: 0, x: 0 });
  expect((await savedLayout(page)).mode).toBe('focus');

  // nach dem Neuladen steht der Zustand wieder da (das Layout merkt der Speicher der WebView: ein Neuladen, kein Neustart)
  await page.reload();
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'focus');
  await expect(sw).toHaveAttribute('aria-checked', 'false');
  await page.evaluate(() => localStorage.setItem('backingtrack.layout', JSON.stringify({ mode: 'setup' })));
  await page.reload();
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'setup');

  // Tastatur: Leertaste schaltet, wenn man mit Tab dort ist (nach einem Mausklick startet sie den Song, space-key.spec.js)
  await page.locator('#tune-btn').click();
  await sw.focus();
  await page.keyboard.press('Shift+Tab');
  await page.keyboard.press('Tab');
  await expect(sw).toBeFocused();
  await page.keyboard.press(' ');
  await expect(sw).toHaveAttribute('aria-checked', 'false');
  await expect(rack(page)).toBeHidden();
});

test('Los öffnet die Spielseite im Fokus, Feintuning im Zustand Einstellen', async ({ page }) => {
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  await page.locator('#play-back').click();
  await page.locator('#go').click();
  await expect(page.locator('#play')).toBeVisible();
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'focus');
  await expect(rack(page)).toBeHidden();
  await expect(modeSwitch(page)).toHaveAttribute('aria-checked', 'false');
  await page.locator('#play-go').click();
  await page.locator('#play-back').click();
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  expect((await savedLayout(page)).mode).toBe('setup');
});

test('Umschalten während der Wiedergabe: kein Neustart, die Spuren zeichnen in der neuen Größe', async ({ page }) => {
  await page.locator('#go').click();
  await expect(page.locator('#play-position')).toHaveText(/^Takt \d+ von \d+$/, { timeout: BAR_TIMEOUT });
  const before = { contexts: await contexts(page), sets: await sets(page) };
  expect(before.contexts).toBe(1);
  const focus = await canvasSize(page, '#lanes');
  await modeSwitch(page).click();
  await expect(rack(page)).toBeVisible();
  await expect.poll(async () => (await canvasSize(page, '#lanes')).fits).toBe(true);
  expect((await canvasSize(page, '#lanes')).height).not.toBe(focus.height);
  await modeSwitch(page).click();
  await expect(rack(page)).toBeHidden();
  await expect.poll(async () => (await canvasSize(page, '#lanes')).fits).toBe(true);
  expect((await canvasSize(page, '#lanes')).height).toBe(focus.height);
  expect({ contexts: await contexts(page), sets: await sets(page) }).toEqual(before);
  await expect(page.locator('#play-go')).toHaveText('Stopp');
});

test('Name der App in der Kopfleiste führt zur Startseite, die Wiedergabe läuft weiter', async ({ page }) => {
  await page.locator('#go').click();
  await expect(page.locator('#play-position')).toHaveText(/^Takt \d+ von \d+$/, { timeout: BAR_TIMEOUT });
  const back = page.locator('.play-head #play-back');
  await expect(back).toHaveText('Backingtrack-Generator');
  await expect(back).toHaveAttribute('aria-description', 'Zur Startseite');
  const sets0 = await sets(page);
  await back.click();
  await expect(page.locator('#start')).toBeVisible();
  await expect(page.locator('#play')).toBeHidden();
  await expect(page.locator('#go')).toHaveText('Stopp');
  await expect(page.locator('#go')).toBeFocused();
  await expect(page.locator('#position')).toHaveText(/^Takt \d+ von \d+$/);
  expect(await sets(page)).toBe(sets0);
  await page.locator('#go').click();
});

test('Kopfleiste: genau eine h2 auf der Spielseite, Module mit Titeln, Sprachtasten in der Kopfleiste', async ({ page }) => {
  await page.locator('#tune-btn').click();
  await expect(page.locator('#play h2:not(#profiles-pop h2)')).toHaveCount(1); // das Profil-Fenster ist ein eigener Dialog
  for (const id of ['mod-key', 'mod-fretboard', 'mod-now', 'mod-song', 'mod-harmony', 'mod-rhythm', 'mod-character', 'mod-mixer']) {
    const mod = page.locator(`#${id}`);
    await expect(mod, id).toHaveJSProperty('tagName', 'SECTION');
    const title = await mod.getAttribute('aria-labelledby');
    await expect(page.locator(`#${title}`), id).toHaveText(/\S/);
  }
  // die Sprachtasten der Seite stehen in der App verborgen (die Leiste der App wählt die Sprache): die Seite hängt sie wie die Web-App in die Kopfleiste
  await expect(page.locator('.play-head [data-lang="en"]')).toBeAttached();
  await expect(page.locator('.play-head [data-lang="en"]')).toBeHidden();
  await chooseLanguage(page, 'en');
  await expect(modeSwitch(page)).toHaveAccessibleName('Setup');
  await expect(page.locator('#mod-harmony-title')).toHaveText('Key');
  await page.locator('#play-back').click();
  await expect(page.locator('.top [data-lang="en"]')).toBeAttached();
  await expect(page.locator('.top [data-lang="en"]')).toBeHidden();
  await expect(page.locator('[data-lang="en"]')).toHaveCount(1);
});

test('1280 × 720 im Zustand Einstellen: die Seite scrollt nur senkrecht, das Rack hat mindestens 150 px, das Griffbrett behält seine 240 px, die Spuren ihre 26', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 720 });
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  const scroll = await pageScroll(page), room = await laneRoom(page);
  expect(scroll.x).toBe(0);
  expect(scroll.y).toBeLessThan(130);
  expect(room.lane).toBeGreaterThanOrEqual(26);
  expect(room.inside).toBe(true);
  expect((await rack(page).boundingBox()).height).toBeGreaterThanOrEqual(150);
  expect((await page.locator('#fretboard').boundingBox()).height).toBeGreaterThanOrEqual(240);
  // die Kopfleiste bleibt eine Zeile (sonst fehlt dem Rack die Höhe)
  expect((await page.locator('.play-head').boundingBox()).height).toBeLessThan(60);
  // alles bleibt im Fenster und nichts überlappt: Griffbrett ganz, Spuren ganz
  for (const id of ['#fretboard', '#now-lcd', '#lanes', '#form-strip']) await expect(page.locator(id), id).toBeInViewport({ ratio: 1 });
  const boxes = await Promise.all(['.play-head', '#mod-fretboard', '#mod-now', '#mod-song', '#rack'].map((s) => page.locator(s).boundingBox()));
  for (let i = 0; i < boxes.length; i++) for (let j = i + 1; j < boxes.length; j++) expect(overlaps(boxes[i], boxes[j]), `${i} ${j}`).toBe(false);
});

test('1600 × 960 im Zustand Einstellen: das Rack hat mindestens 200 px, das Feld "Ganzes Lied" scrollt nicht in sich', async ({ page }) => {
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  // beide Reihen der Visualisierung sind eine volle Rack-Reihe hoch (336 px): dem Rack bleiben 960 - 52 - 2 * 336 - Fugen
  expect((await rack(page).boundingBox()).height).toBeGreaterThanOrEqual(200);
  const song = await page.locator('#form-song').evaluate((el) => ({ scroll: el.scrollHeight, client: el.clientHeight }));
  expect(song.scroll).toBeLessThanOrEqual(song.client + 1);
});

test('großer Monitor (2560 × 1440) im Fokus: beide Reihen gleich hoch, höchstens 480 px und senkrecht mittig, ringsum leerer Rackplatz', async ({ page }) => {
  await page.setViewportSize({ width: 2560, height: 1440 });
  await page.locator('#tune-btn').click();
  await modeSwitch(page).click();
  await expect(page.locator('#play')).toHaveAttribute('data-mode', 'focus');
  const [head, viz, top, bottom] = await Promise.all(['.play-head', '#viz', '.viz-top', '.viz-bottom'].map((s) => page.locator(s).boundingBox()));
  expect(top.height).toBeLessThanOrEqual(480.5);
  expect(Math.abs(top.height - bottom.height)).toBeLessThanOrEqual(0.5);
  for (const row of [head, top, bottom]) expect(row.width).toBeGreaterThanOrEqual(2550); // keine schwarzen Ränder links und rechts
  // Griffbrett höchstens 1440 px, mittig zwischen Tonart (ganz links) und Akkorden (ganz rechts), dazwischen gleich viel leerer Rackplatz
  const [key, fret, now] = await Promise.all(['#mod-key', '#mod-fretboard', '#mod-now'].map((s) => page.locator(s).boundingBox()));
  expect(fret.width).toBeLessThanOrEqual(1440.5);
  expect(key.x).toBeLessThanOrEqual(top.x + 0.5);
  expect(now.x + now.width).toBeGreaterThanOrEqual(top.x + top.width - 0.5);
  const [left, right] = [fret.x - (key.x + key.width), now.x - (fret.x + fret.width)];
  expect(left).toBeGreaterThan(100);
  expect(Math.abs(left - right)).toBeLessThanOrEqual(1);
  // senkrecht mittig: gleich viel leerer Rackplatz über und unter den beiden Reihen
  const above = top.y - viz.y;
  const below = viz.y + viz.height - (bottom.y + bottom.height);
  expect(above).toBeGreaterThan(100);
  expect(Math.abs(above - below)).toBeLessThanOrEqual(1);
  expect(await pageScroll(page)).toEqual({ y: 0, x: 0 });
});

test('eine Reihenhöhe wie im Eurorack: Startseite, Visualisierung und alle Rack-Module sind gleich hoch (336 px), im Fokus beide Reihen gleich', async ({ page }) => {
  const heights = (selector) => page.locator(selector).evaluateAll((els) => els.filter((el) => el.checkVisibility()).map((el) => Math.round(el.getBoundingClientRect().height)));
  // Startseite: beide Module eine Reihe hoch
  expect(await heights('#start .module')).toEqual([336, 336]);
  // die Reihe steht senkrecht mittig im Bereich unter der Kopfzeile
  const mid = await page.evaluate(() => {
    const row = document.querySelector('.start-row').getBoundingClientRect();
    const area = document.querySelector('#start').getBoundingClientRect();
    return { above: row.top - area.top, below: area.bottom - row.bottom };
  });
  expect(Math.abs(mid.above - mid.below)).toBeLessThanOrEqual(1);
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  // Einstellen (1600 × 960): 4 Module der Visualisierung, 4 + 6 + 2 im Rack
  const setup = await heights('#play .module');
  expect(setup).toHaveLength(16);
  expect(new Set(setup)).toEqual(new Set([336]));
  // kein Rack-Modul muss in sich scrollen, auch die Folge nicht mit acht Takten (zwei Reihen Chips), wie der Würfel sie oft bringt
  await page.evaluate(async () => (await import('./session.js')).send({ action: 'enterProgressionCode', text: '1.1' }));
  await answered(page);
  await expect(page.locator('#progression .chip')).toHaveCount(8);
  const inner = await page.locator('#rack .module').evaluateAll((els) => els.map((el) => el.scrollHeight - el.clientHeight));
  expect(Math.max(...inner)).toBeLessThanOrEqual(0);
  // die Reihen liegen im Raster von Reihenhöhe plus 3 px Fuge
  const tops = [...new Set(await page.locator('#rack .module').evaluateAll((els) => els.map((el) => Math.round(el.getBoundingClientRect().top - document.querySelector('#rack').getBoundingClientRect().top + document.querySelector('#rack').scrollTop))))];
  expect(tops).toEqual([0, 339, 678]);
  // Fokus: beide Reihen gleich hoch und größer als im Einstellen-Zustand
  await modeSwitch(page).click();
  const focus = await heights('#play .module');
  expect(focus).toHaveLength(4);
  expect(new Set(focus).size).toBe(1);
  expect(focus[0]).toBeGreaterThan(336);
});

// Reihe „Lied“: „Tonart“ schmal (nur Tonart und Skala), „Folge“ breit mit zwei Spalten (links was klingt, rechts woraus es gebaut ist)
const sendAction = (page, action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);
const chipRows = (page) => page.locator('#progression .chip').evaluateAll((els) => new Set(els.map((el) => Math.round(el.getBoundingClientRect().top))).size);
const insideRack = (page) => page.locator('#rack .module').evaluateAll((els) => els.map((el) => ({ id: el.id, y: el.scrollHeight - el.clientHeight, x: el.scrollWidth - el.clientWidth })).filter((m) => m.y > 0 || m.x > 0));

test('Reihe „Lied“: Tonart, Folge, Rhythmus, Charakter in dieser Reihenfolge; „Tonart“ hält nur Tonart und Skala, „Folge“ zwei Spalten', async ({ page }) => {
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  const row = () => page.locator('#rack .rack-row > .module').evaluateAll((els) => els.slice(0, 4).map((el) => ({ id: el.id, title: el.querySelector('.module-title').textContent, top: Math.round(el.getBoundingClientRect().top) })));
  const lied = await row();
  expect(lied.map((m) => m.title)).toEqual(['Tonart', 'Folge', 'Rhythmus', 'Charakter']);
  expect(new Set(lied.map((m) => m.top)).size, 'bei 1600 px eine Reihe').toBe(1);
  // „Tonart“: die zwei Auswahlen und nichts von der Folge
  expect(await page.locator('#mod-harmony select').evaluateAll((els) => els.map((el) => el.id))).toEqual(['key-select', 'scale-select']);
  expect(await page.locator('#mod-harmony .chips, #mod-harmony .chip:not(.lcd-btn)').count()).toBe(0);
  // „Folge“: links Akkorde und Akkordfarbe, rechts Muster bis Zahl
  const inside = (column, ids) => Promise.all(ids.map((id) => page.locator(`#mod-progression ${column} #${id}`).count()));
  expect(await inside('.prog-chords', ['progression-list', 'progression', 'add-btn', 'tuning-message', 'add-pop', 'chord-color', 'count'])).toEqual([1, 1, 1, 1, 1, 1, 1]);
  expect(await inside('.prog-build', ['pattern-select', 'roll-progression', 'roll-letter', 'layout-select', 'ending-select', 'spice-select', 'richness', 'progression-code'])).toEqual([1, 1, 1, 1, 1, 1, 1, 1]);
  await expect(page.locator('#progression-code-hint')).toHaveCount(0);
  const [chords, build] = await Promise.all(['.prog-chords', '.prog-build'].map((s) => page.locator(`#mod-progression ${s}`).boundingBox()));
  expect(chords.x + chords.width).toBeLessThanOrEqual(build.x + 0.5);
  expect(Math.abs(chords.y - build.y)).toBeLessThanOrEqual(1);
  // die Namen der Regler im Rhythmus brechen auch in dieser Reihe nicht um (die vier Bausteine teilen sich die Breite)
  const lines = await page.locator('#mod-rhythm .knob-cell > .lbl').evaluateAll((els) => els.map((el) => Math.round(el.getBoundingClientRect().height / parseFloat(getComputedStyle(el).lineHeight))));
  expect(lines).toEqual([1, 1, 1, 1]);
  // bei 1280 px brechen die vier Bausteine in zwei Reihen um: Tonart und Folge stehen oben
  await page.setViewportSize({ width: 1280, height: 960 });
  const wrapped = await row();
  expect(wrapped[0].top).toBe(wrapped[1].top);
  expect(new Set(wrapped.map((m) => m.top)).size).toBe(2);
});

// der Text eines Selects läuft nicht in scrollWidth ein: gemessen wird der gewählte Name in der Schrift des Selects gegen dessen Inhaltsbreite
const selectFits = (page, id) => page.locator(id).evaluate((select) => {
  const s = getComputedStyle(select);
  const probe = Object.assign(document.createElement('span'), { textContent: select.selectedOptions[0].textContent });
  Object.assign(probe.style, { position: 'absolute', visibility: 'hidden', whiteSpace: 'pre', font: s.font, letterSpacing: s.letterSpacing });
  document.body.append(probe);
  const need = probe.getBoundingClientRect().width;
  probe.remove();
  return { text: probe.textContent, need: Math.ceil(need), room: Math.floor(select.clientWidth - parseFloat(s.paddingLeft) - parseFloat(s.paddingRight)) };
});

test('„Tonart“ wächst, wo die Reihe Platz hat: bei 1280 und 1920 px steht „Moll-Pentatonik“ ganz im Display', async ({ page }) => {
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  await sendAction(page, { action: 'setScale', scale: 'minorPentatonic', from: 'play' });
  await answered(page);
  for (const width of [1280, 1920]) {
    await page.setViewportSize({ width, height: 960 });
    const { text, need, room } = await selectFits(page, '#scale-select');
    expect(text).toBe('Moll-Pentatonik');
    expect(need, `${width} px: ${need} px Text in ${room} px`).toBeLessThanOrEqual(room);
  }
});

test('Zahl 1: Aufteilung, Schluss und Würze zeigen ihren Eintrag („schlicht“, „plain“) ganz im Display, bei 1280 und 1600 px', async ({ page }) => {
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  await sendAction(page, { action: 'enterProgressionCode', text: '1' });
  await answered(page);
  const wrong = [];
  for (const lang of ['de', 'en']) {
    if (lang === 'en') { await chooseLanguage(page, 'en'); await answered(page); }
    for (const width of [1280, 1600]) {
      await page.setViewportSize({ width, height: 960 });
      for (const id of ['#layout-select', '#ending-select', '#spice-select']) {
        const { text, need, room } = await selectFits(page, id);
        expect(text, `${lang} ${id}`).toBe(lang === 'de' ? 'schlicht' : 'plain');
        if (need > room) wrong.push(`${lang} ${width} px ${id}: ${need} px Text in ${room} px`);
      }
    }
  }
  expect(wrong).toEqual([]);
});

for (const width of [1600, 1280]) {
  test(`${width} px: kein Rack-Baustein scrollt in sich, mit acht Takten (1.1) und mit zwölf (ein Blues, von Hand ergänzt: die Zahlen geben keine zwölf Takte)`, async ({ page }) => {
    await page.setViewportSize({ width, height: 960 });
    await page.locator('#tune-btn').click();
    await expect(rack(page)).toBeVisible();
    await sendAction(page, { action: 'enterProgressionCode', text: '1.1' });
    await answered(page);
    await expect(page.locator('#progression .chip')).toHaveCount(8);
    expect(await insideRack(page), 'acht Takte').toEqual([]);
    await sendAction(page, { action: 'setStyle', style: 'blues', from: 'play' });
    await answered(page);
    for (let i = (await page.locator('#progression .chip').count()); i < 12; i++) await sendAction(page, { action: 'addChord', root: 'A', quality: 'min' });
    await answered(page);
    await expect(page.locator('#progression .chip')).toHaveCount(12);
    expect(await insideRack(page), 'zwölf Takte (Blues)').toEqual([]);
  });
}

test('1600 px: drei Reihen Chips haben Platz, ohne dass der Baustein „Folge“ in sich scrollt', async ({ page }) => {
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  await sendAction(page, { action: 'enterProgressionCode', text: '1' });
  await answered(page);
  for (let i = 0; i < 32 && (await chipRows(page)) < 3; i++) {
    await sendAction(page, { action: 'addChord', root: 'A', quality: 'min' });
    await answered(page); // sonst liest chipRows vor dem Zeichnen und das Anfügen schießt über die Reihen hinaus
  }
  await answered(page);
  expect(await chipRows(page)).toBe(3);
  expect(await insideRack(page)).toEqual([]);
  // die Akkordfarbe unter den Chips steht ganz im Baustein
  const [box, colors] = await Promise.all(['#mod-progression', '#chord-color'].map((s) => page.locator(s).boundingBox()));
  expect(colors.y + colors.height).toBeLessThanOrEqual(box.y + box.height);
});

test('1280 px: zwei Reihen Chips haben Platz, ohne dass der Baustein „Folge“ in sich scrollt', async ({ page }) => {
  await page.setViewportSize({ width: 1280, height: 960 });
  await page.locator('#tune-btn').click();
  await expect(rack(page)).toBeVisible();
  await sendAction(page, { action: 'enterProgressionCode', text: '1' });
  await answered(page);
  for (let i = 0; i < 32 && (await chipRows(page)) < 2; i++) {
    await sendAction(page, { action: 'addChord', root: 'A', quality: 'min' });
    await answered(page); // sonst liest chipRows vor dem Zeichnen und das Anfügen schießt über die Reihen hinaus
  }
  await answered(page);
  expect(await chipRows(page)).toBe(2);
  expect(await insideRack(page)).toEqual([]);
});
