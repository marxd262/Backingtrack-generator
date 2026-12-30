// The settings file of the app's window (the audio device's setup, the processor's state) lies in the app's storage folder (StandaloneApp.cpp,
// FileStorage::settingsFile), not in %APPDATA%\Backingtrack Generator, which a test's app never reads: on the test's empty folder the app opens
// the system's default device (Windows Audio, shared); a settings file laid into the folder that names DirectSound gives DirectSound.
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { test, expect, debugPort } from './fixture.js';

// the audio device of the engine's next report (PluginEditor.cpp, timerCallback)
const device = (page) => page.evaluate(() => new Promise((resolve) => {
  window.__JUCE__.backend.addEventListener('engine', (m) => { if (m.deviceType) resolve({ type: m.deviceType, name: m.device }); });
}));
const attribute = (text) => text.replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/</g, '&lt;').replace(/>/g, '&gt;');

test('Einstellungen: die App liest die Audio-Einstellungen aus ihrem eigenen Ordner, ohne Datei das Standardgerät', async ({ app }) => {
  const fresh = await device(app.page);
  expect(fresh.type, 'the device type on an empty folder').toBe('Windows Audio');
  // the same output under DirectSound, where it has that name; else DirectSound's default output (JUCE falls back to it)
  const settings = `<?xml version="1.0" encoding="UTF-8"?>\n<PROPERTIES>\n  <VALUE name="audioSetup">\n    <DEVICESETUP deviceType="DirectSound" audioOutputDeviceName="${attribute(fresh.name)}" audioInputDeviceName=""/>\n  </VALUE>\n</PROPERTIES>\n`;
  const page = await app.restart({ 'Backingtrack Generator.settings': settings });
  expect((await device(page)).type, 'the device type of the settings file in the folder').toBe('DirectSound');
});

// the fixture's own: a debug port that a program holds is not given to a test (this test's app holds its own)
test('Ein belegter Debug-Port wird übersprungen: ein Test daneben bekäme denselben in einem anderen Hundert', async ({ app }, testInfo) => {
  const next = await debugPort(testInfo.parallelIndex);
  expect(next, 'not the port this test\'s app answers on').not.toBe(app.port);
  expect(next % 100, 'the worker\'s own place in its hundred').toBe(app.port % 100);
});

test.describe('Das Fenster', () => {
  test.use({ viewport: null }); // sonst gibt Playwright der Seite eine eigene Größe
  const FILE = 'Backingtrack Generator.settings';
  const size = (page) => page.evaluate(() => [innerWidth, innerHeight]);
  const near = ([w, h], [ww, wh]) => w <= ww && w > ww - 40 && h < wh && h > wh - 120; // Rahmen, Titel und Leiste der App gehen ab
  const settings = (state) => `<?xml version="1.0" encoding="UTF-8"?>\n<PROPERTIES>\n  <VALUE name="windowState" val="${state}"/>\n</PROPERTIES>\n`;

  test('kommt in der Größe wieder, in der es zuging, auch maximiert', async ({ app }) => {
    let page = await app.restart({ [FILE]: settings('60 40 1130 720') });
    expect(near(await size(page), [1130, 720]), `${await size(page)}`).toBe(true);
    await app.close();
    expect(readFileSync(join(app.folder, FILE), 'utf8')).toContain('name="windowState" val="60 40 1130 720"');
    page = await app.restart();
    expect(near(await size(page), [1130, 720]), `${await size(page)}`).toBe(true);
    page = await app.restart({ [FILE]: settings('fs 60 40 1130 720') });
    expect((await size(page))[0], 'maximiert').toBeGreaterThan(1130);
    await app.close();
    expect(readFileSync(join(app.folder, FILE), 'utf8')).toContain('name="windowState" val="fs 60 40 1130 720"');
  });

  // shortcut: shows the fault (the content under a bar at the top of the screen) only on a computer that has such a bar, upgrade: when a test may move the screen's bars
  test('liegt maximiert genau auf der Fläche, die der Bildschirm neben seinen Leisten frei lässt', async ({ app }) => {
    await app.restart({ [FILE]: settings('fs 60 40 1130 720') });
    const { content, free } = app.windowArea();
    expect(content).toEqual(free);
  });

  test('passt auf den Bildschirm, beim ersten Start und wenn es von einem größeren kommt', async ({ page, app }) => {
    const fits = async (p) => {
      const [w, h] = await size(p), screen = await p.evaluate(() => [window.screen.availWidth, window.screen.availHeight]);
      expect(w).toBeLessThanOrEqual(screen[0]);
      expect(h).toBeLessThanOrEqual(screen[1]);
    };
    await fits(page);
    await fits(await app.restart({ [FILE]: settings('10 10 9000 6000') }));
  });

  test('gibt der Seite die Tastatur, ohne dass man erst hineinklickt', async ({ app }) => {
    await expect.poll(() => app.hasKeyboard(), { timeout: 15_000 }).toBe(true);
  });
});
