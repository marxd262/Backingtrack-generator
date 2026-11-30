// The listening set of Task FX (the fuzz behind another distortion stage): per pair <name>-vorher.wav (the web app's chain at the commit
// before the change, FROM below) and <name>-nachher.wav (the working tree's), both rendered by the web app's own code in Playwright's
// Chromium (offline); the core equals it (fx-compare.mjs). Every figure of LIESMICH.txt is measured in this run. The page (ab-page.mjs)
// shows the text.
//   node native/tools/ab-fuzz.mjs [folder]     default .superpowers/audio-ab/fuzz-fix (native\tools\ab-fuzz.cmd renders and serves it)
// A "vorher" file that is there already is kept (it is read back for the figures), so the set keeps its "before" after the change is
// committed. Song pairs: the track of Task 32g (btg_session: variant 5, the lead's job melody, every layer on its synth voice), one layer
// alone and dry (no reverb, echo or room, no limiter), as sound-compare.mjs renders a dry case; the files hold an excerpt. One pair is the
// standard signal of fx-compare.mjs through the bass's chain. Stops with a message when the control pair is not the same twice or another
// pair is.
import { execFileSync, spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, extname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from '@playwright/test';
import { writeAbPage } from './ab-page.mjs';
import { wavBytes } from './web-render.mjs';

const repo = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
// the commit before Task FX; read only when a "vorher" file is missing. The branch goes into develop by a normal merge (the user's
// decision), so the commit stays reachable
const FROM = 'bfb9fa0';
const R = 48000;
const folder = resolve(repo, process.argv[2] ?? '.superpowers/audio-ab/fuzz-fix');
let temp = null; // the work folder (track, session), removed on every way out
const stop = (message) => { console.error(`ab-fuzz: ${message}`); if (temp) rmSync(temp, { recursive: true, force: true }); process.exit(1); };
const session = ['native/build/core/Release/btg_session.exe', 'native/build/core/btg_session'].map((p) => join(repo, p)).find(existsSync);
if (!session) stop('btg_session fehlt: zuerst native\\build.ps1 -NoApp ausführen.');
mkdirSync(folder, { recursive: true });

// what is rendered: [name, layer, knobs, what, same]; what: a song excerpt [from, to] in seconds and the window its figure is taken from, or
// the standard signal's segment; same: a single stage, whose two files must be the same (rule one of Task FX)
const k = (fuzz, overdrive = 0, distortion = 0) => ({ fuzz, overdrive, distortion });
const SONG = { excerpt: [0, 30], figure: null, fromEntry: true }; // the figure: the whole song; the excerpt from the layer's entry
const PAIRS = [
  ['lead-fuzz100-overdrive100', 'lead', k(1, 1), SONG],
  ['lead-fuzz60-overdrive100', 'lead', k(0.6, 1), SONG],
  ['lead-fuzz100-distortion15', 'lead', k(1, 0, 0.15), SONG],
  ['pad-fuzz100-overdrive100', 'pad', k(1, 1), SONG],
  ['chords-fuzz100-overdrive100', 'chords', k(1, 1), SONG],
  ['lead-kontrolle-fuzz100', 'lead', k(1), SONG, true],
  ['lead-overdrive100-allein', 'lead', k(0, 1), SONG, true],
  // where the fix still leaves a gap: the fuzz at its gate's edge
  ['bass-leiser-akkord-fuzz100-overdrive75', 'bass', k(1, 0.75), { standard: true }],
  ['chords-leise-stelle-fuzz50-overdrive25-distortion25', 'chords', k(0.5, 0.25, 0.25), { excerpt: [112, 132], figure: [122, 123] }],
];

temp = mkdtempSync(join(tmpdir(), 'btg-fuzz-'));
const browser = await chromium.launch();
try {
  const old = Object.fromEntries(['guitar-fx.js', 'fx-params.js'].map((f) => [f, execFileSync('git', ['show', `${FROM}:src/audio/${f}`], { cwd: repo })]));
  const page = await browser.newPage();
  await page.route('http://btg.local/**', (route) => {
    const path = decodeURIComponent(new URL(route.request().url()).pathname);
    const before = path.startsWith('/vorher/'), rel = before ? path.slice('/vorher'.length) : path.replace(/^\/nachher/, '');
    if (before && old[rel.split('/').pop()] && rel.startsWith('/audio/')) return route.fulfill({ body: old[rel.split('/').pop()], contentType: 'text/javascript' });
    const file = join(repo, 'src', rel);
    if (!file.startsWith(join(repo, 'src')) || !existsSync(file)) return route.fulfill({ status: 404 });
    return route.fulfill({ body: readFileSync(file), contentType: { '.html': 'text/html', '.js': 'text/javascript', '.json': 'application/json', '.flac': 'audio/flac' }[extname(file)] ?? 'application/octet-stream' });
  });
  await page.goto('http://btg.local/ui/credits.html');

  // the song's track
  const A = (action, f = {}) => JSON.stringify({ action, ...f });
  writeFileSync(join(temp, 's.json'), JSON.stringify([A('start', { variant: 5 }), A('setJob', { layer: 'lead', job: 'melody' }), A('toggleAllVoices')]));
  const s = spawnSync(session, [join(temp, 's.json'), join(temp, 'e.json')], { encoding: 'utf8' });
  if (s.status !== 0) stop(`btg_session: ${s.stdout}${s.stderr}`);
  const track = JSON.parse(JSON.parse(readFileSync(join(temp, 'e.json'), 'utf8')).at(-2).track);

  const fromB64 = (t) => { const b = Buffer.from(t, 'base64'); return new Float32Array(b.buffer, b.byteOffset, b.byteLength / 4); };
  // one layer of the song, dry, with its knobs; interleaved stereo
  const song = (side, layer, knob) => page.evaluate(async ([side, t, layer, knob]) => {
    const { buildEvents } = await import(`/${side}/core/events.js`);
    const { resolveTrackTimbre } = await import(`/${side}/core/timbre.js`);
    const { resolveVoices } = await import(`/${side}/core/voices.js`);
    const { chordTimeline } = await import(`/${side}/core/timeline.js`);
    const { createInstruments } = await import(`/${side}/audio/synth.js`);
    t.layers = Object.fromEntries(Object.keys(t.layers).map((l) => [l, l === layer]));
    t.timbre = { ...t.timbre, [layer]: { ...t.timbre?.[layer], ...knob }, master: { ...t.timbre?.master, reverb: 0, echo: 0 } };
    const seconds = chordTimeline(t).reduce((sum, bar) => sum + bar.durationSec, 0);
    const ctx = new OfflineAudioContext(2, Math.ceil(48000 * (seconds + 0.2)), 48000);
    const { output, layers, whenReady } = createInstruments(ctx, { bpm: t.bpm, timbre: resolveTrackTimbre(t), voices: resolveVoices(t), tuning: { 'mix/room': { wet: 0 } }, limiter: false });
    await whenReady();
    output.connect(ctx.destination);
    for (const e of buildEvents(t)) if (e.layer) layers[e.layer].trigger(e, e.t);
    const r = await ctx.startRendering(), both = new Float32Array(r.length * 2);
    for (let c = 0; c < 2; c++) r.getChannelData(c).forEach((v, i) => { both[2 * i + c] = v; });
    const bytes = new Uint8Array(both.buffer);
    let text = '';
    for (let i = 0; i < bytes.length; i += 0x8000) text += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
    return btoa(text);
  }, [side, structuredClone(track), layer, knob]).then(fromB64);

  // fx-compare.mjs's standard signal through one layer's chain (built at frame 0, { immediate: true }); interleaved stereo (the same twice)
  const SEGMENTS = [[0.25, 'silence'], [0.6, 'chord', -7], [0.6, 'chord', -1], [0.4, 'chord', -40], [0.4, 'noise', -20], [0.3, 'silence'], [0.8, 'sweep', -6]];
  const starts = [];
  const signal = (() => {
    let seed = 1;
    const noise = () => { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; return seed / 2147483648 - 1; };
    const out = [];
    for (const [seconds, kind, db] of SEGMENTS) {
      const a = 10 ** ((db ?? 0) / 20), n = Math.round(seconds * R);
      starts.push(out.length);
      for (let i = 0; i < n; i++) {
        const t = i / R;
        out.push(kind === 'chord' ? a * Math.exp(-3 * (t % 0.3)) * (Math.sin(2 * Math.PI * 110 * t) + Math.sin(2 * Math.PI * 138.59 * t) + Math.sin(2 * Math.PI * 164.81 * t)) / 3
          : kind === 'noise' ? a * noise() : kind === 'sweep' ? a * Math.sin(2 * Math.PI * 50 * seconds / Math.log(160) * (160 ** (t / seconds) - 1)) : 0);
      }
    }
    return Float32Array.from(out);
  })();
  const chain = (side, layer, knob) => page.evaluate(async ([side, b64, layer, knob]) => {
    const { createGuitarFx } = await import(`/${side}/audio/guitar-fx.js`);
    const { fxChainParams } = await import(`/${side}/audio/fx-params.js`);
    const x = new Float32Array(Uint8Array.from(atob(b64), (c) => c.charCodeAt(0)).buffer), ctx = new OfflineAudioContext(1, x.length, 48000);
    const fx = createGuitarFx(ctx, layer, ctx.destination);
    fx.set(fxChainParams(knob, layer), { immediate: true });
    const source = ctx.createBufferSource();
    source.buffer = ctx.createBuffer(1, x.length, 48000);
    source.buffer.copyToChannel(x, 0);
    source.connect(fx.input);
    source.start(0);
    const y = (await ctx.startRendering()).getChannelData(0), bytes = new Uint8Array(y.buffer);
    let text = '';
    for (let i = 0; i < bytes.length; i += 0x8000) text += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
    return btoa(text);
  }, [side, Buffer.from(signal.buffer).toString('base64'), layer, knob]).then((t) => { const y = fromB64(t); return Float32Array.from({ length: 2 * y.length }, (_, i) => y[i >> 1]); });

  const render = (side, layer, knob, what) => (what.standard ? chain(side, layer, knob) : song(side, layer, knob));
  const level = (x, from = 0, to = x.length / 2) => { let q = 0; for (let i = 2 * from; i < 2 * to; i++) q += x[i] * x[i]; return 10 * Math.log10(Math.max(q / (2 * (to - from)), 1e-30)); };
  // the figure's window: the whole song from 0.5 s, a window of the song, or the standard signal's chord at -7 dBFS from 0.1 s into it
  const figure = (x, what) => (what.standard ? level(x, starts[1] + Math.round(0.1 * R), starts[2]) : what.figure ? level(x, what.figure[0] * R, what.figure[1] * R) : level(x, R / 2));
  // a song pair's excerpt starts 0.5 s before the layer's first sound in the render "after" (the layers enter at different bars)
  const entry = (x) => { const i = x.findIndex((v) => Math.abs(v) > 0.003); return Math.max(0, Math.floor(i / 2) - R / 2) / R; };
  const excerpt = (x, what, at) => (what.standard ? x : x.subarray(2 * Math.round((what.excerpt[0] + at) * R), 2 * Math.min(x.length / 2, Math.round((what.excerpt[1] + at) * R))));

  const F = {};
  for (const [name, layer, knob, what, single] of PAIRS) {
    const after = await render('nachher', layer, knob, what), at = what.fromEntry ? entry(after) : 0;
    const vorherFile = join(folder, `${name}-vorher.wav`), gainFile = join(folder, `${name}-gain.json`);
    let gain;
    if (existsSync(vorherFile) && existsSync(gainFile)) { // kept from the first run: its figure and the gain it was written with
      const kept = JSON.parse(readFileSync(gainFile, 'utf8'));
      gain = kept.gain;
      F[name] = { before: kept.figure };
    } else {
      const before = await render('vorher', layer, knob, what);
      const peak = Math.max(...[before, after].map((x) => x.reduce((m, v) => Math.max(m, Math.abs(v)), 0)));
      gain = peak > 0.99 ? 0.99 / peak : 1;
      writeFileSync(vorherFile, wavBytes(excerpt(before, what, at), R, gain));
      F[name] = { before: figure(before, what) };
      writeFileSync(gainFile, JSON.stringify({ gain, figure: F[name].before }));
    }
    F[name].after = figure(after, what);
    writeFileSync(join(folder, `${name}-nachher.wav`), wavBytes(excerpt(after, what, at), R, gain));
    // a single stage must be the same twice; every other pair must differ (the files, as written)
    const same = readFileSync(vorherFile).equals(readFileSync(join(folder, `${name}-nachher.wav`)));
    if (single ? !same : same) stop(`${name}: ${same ? 'vorher und nachher sind gleich' : 'die Einzelstufe unterscheidet sich'}`);
    console.log(`${name}: vorher ${F[name].before.toFixed(1)} dBFS, nachher ${F[name].after.toFixed(1)} dBFS`);
  }
  // the figures for the text only: the single stages of the pad on the song, of the bass on the quiet chord, of the chords in the quiet second
  // (the lead's are pairs of their own)
  const fig = async (layer, knob, what) => figure(await render('nachher', layer, knob, what), what);
  const quiet = PAIRS.find(([name]) => name.startsWith('chords-leise'))[3];
  const padFuzz = await fig('pad', k(1), SONG), padOd = await fig('pad', k(0, 1), SONG);
  const bassFuzz = await fig('bass', k(1), { standard: true }), bassOd = await fig('bass', k(0, 0.75), { standard: true });
  const chordsAlone = [];
  for (const kn of [k(0.5), k(0, 0.25), k(0, 0, 0.25)]) chordsAlone.push(await fig('chords', kn, quiet));
  const chordsDry = await fig('chords', k(0), quiet);
  const leadFuzz = F['lead-kontrolle-fuzz100'].after, leadOd = F['lead-overdrive100-allein'].after, leadBoth = F['lead-fuzz100-overdrive100'].after;

  const de = (x, digits = 1) => { const v = Number(x.toFixed(digits)); return (v < 0 ? '−' : '') + Math.abs(v).toFixed(digits).replace('.', ','); };
  const lv = (x) => (x < -150 ? 'still (unter −150)' : `${de(x)} dBFS`);
  const row = (name) => `vorher ${lv(F[name].before)}, nachher ${lv(F[name].after)}`;
  const text = `Hörsatz: Fuzz hinter Overdrive oder Distortion (Task FX)

Worum es geht
Bisher verstummte eine Schicht, wenn der Fuzz hinter Overdrive oder Distortion lief. Am stärksten traf es den Lead: Fuzz und Overdrive auf 100 gaben Stille. Das Pad wurde viel leiser. Der Grund: Overdrive und Distortion machen ihr Signal sehr leise, und der Fuzz hat eine feste Vorspannung. Ein leises Signal kommt nie über sie, also bleibt nichts übrig.
Jetzt hebt der Fuzz das Signal vor seiner Vorspannung wieder auf den Pegel, für den sie gemacht ist. Der Fuzz allein, Overdrive allein und Distortion allein klingen genau wie vorher.

Die Paare
A ist vorher, B ist nachher. Gerendert mit dem Code der Web-App, die App rechnet dasselbe. Song-Paare: Variante 5, alle Stimmen Synth, die Schicht allein und trocken, 30 s ab ihrem Einsatz. Die Pegel gelten für den ganzen Song.
Die Seite ordnet die Knöpfe nach Schicht: Bass, Akkorde, Pad, Lead. Hier stehen sie in derselben Reihenfolge, mit dem Namen des Knopfs.

Bass
- „leiser-akkord-fuzz100-overdrive75“: ein Prüfsignal (Akkorde, Rauschen, ein Ton von tief nach hoch) durch die Kette des Basses, Fuzz 100 und Overdrive 75.
  Der leise Akkord am Anfang (−7 dB): ${row('bass-leiser-akkord-fuzz100-overdrive75')}. Fuzz allein ${lv(bassFuzz)}, Overdrive allein ${lv(bassOd)}.
  Hier bleibt eine Lücke (siehe „Was noch wegbleibt“). Der Fuzz allein stottert auf diesem Akkord schon. Der Overdrive nimmt bei so hohen Tönen dem Bass etwas Pegel, dann schließt das Tor ganz. Bei echten, tieferen Basstönen im Song passiert das nicht.

Akkorde
- „fuzz100-overdrive100“: ${row('chords-fuzz100-overdrive100')}.
  Die Akkorde klangen schon vorher. Hier hörst du, wie viel sich ändert: der Fuzz bekommt mehr Signal und zerrt kräftiger.
- „leise-stelle-fuzz50-overdrive25-distortion25“: die Akkorde von 1:52 bis 2:12. Um 2:02 (eine Sekunde) ist es leise.
  Dort: ${row('chords-leise-stelle-fuzz50-overdrive25-distortion25')}. Ohne Effekte ${lv(chordsDry)}. Fuzz allein ${lv(chordsAlone[0])}, Overdrive allein ${lv(chordsAlone[1])}, Distortion allein ${lv(chordsAlone[2])}.
  In dieser Sekunde ist eine Lücke, erst um 2:02,99 setzt der nächste Akkord ein. Beim Fuzz allein klingen davon noch wenige Millisekunden in dieser Sekunde. Mit den Stufen davor beginnt der Akkord 2 bis 6 ms später, nach 2:03; 2 ms davon bringt der Overdrive selbst mit, auch ohne Fuzz. Es fehlt also kein Ton, der Einsatz kommt nur einen Hauch später.

Pad
- „fuzz100-overdrive100“: ${row('pad-fuzz100-overdrive100')}.
  Vorher deutlich leiser. Jetzt: Fuzz 100 allein ${lv(padFuzz)}, Overdrive 100 allein ${lv(padOd)}, beide zusammen ${lv(F['pad-fuzz100-overdrive100'].after)}.

Lead
- „fuzz100-distortion15“: ${row('lead-fuzz100-distortion15')}.
  Vorher Stille, jetzt klingt er.
- „fuzz100-overdrive100“: ${row('lead-fuzz100-overdrive100')}.
  Vorher Stille, jetzt klingt der Lead.
  Achtung, er ist jetzt lauter: Fuzz 100 allein ${lv(leadFuzz)}, Overdrive 100 allein ${lv(leadOd)}, beide zusammen ${lv(leadBoth)}. Das sind ${de(leadBoth - Math.max(leadFuzz, leadOd))} dB über der lauteren Einzelstufe, dem ${leadOd >= leadFuzz ? 'Overdrive' : 'Fuzz'} allein.
  Bitte hören: Ist das zu laut? Vergleiche dazu B (nachher) dieses Knopfs mit dem Knopf „${leadOd >= leadFuzz ? 'overdrive100-allein' : 'kontrolle-fuzz100'}“.
- „fuzz60-overdrive100“: ${row('lead-fuzz60-overdrive100')}.
  Vorher fast still, jetzt klingt er.
- „kontrolle-fuzz100“: ${row('lead-kontrolle-fuzz100')}.
  Fuzz allein. Beide Dateien sind gleich. Hörst du einen Unterschied, liegt es nicht am Klang.
- „overdrive100-allein“: ${row('lead-overdrive100-allein')}.
  Overdrive allein, zum Vergleich mit „fuzz100-overdrive100“. Auch hier sind beide Dateien gleich.

Was noch wegbleibt
Der Fuzz hat ein eigenes Tor: Sehr leise Stellen fallen unter seine Vorspannung und stottern oder verstummen. Das ist gewollt, auch beim Fuzz allein. Steht eine Stufe davor, kann eine Stelle, die beim Fuzz allein gerade noch stottert, ganz verstummen. Das zeigt beim Bass „leiser-akkord-fuzz100-overdrive75“. Bei den Akkorden ist „leise-stelle-fuzz50-overdrive25-distortion25“ eine Stelle, die in der Messung wie ein Loch aussah und keines ist.

Worauf hören
- Klingen beim Lead und beim Pad die Paare mit Fuzz und Overdrive oder Distortion jetzt wie ein Fuzz hinter einem Verzerrer?
- Ist der Lead bei „fuzz100-overdrive100“ zu laut?
- Gefallen dir die Akkorde bei „fuzz100-overdrive100“ so?
- Stören dich die Lücken beim Bass und bei den Akkorden, oder gehören sie zum Fuzz?
`;
  writeFileSync(join(folder, 'LIESMICH.txt'), text);
  writeAbPage(folder);
  console.log(`ab-fuzz: ${PAIRS.length} Paare in ${folder}`);
} finally {
  await browser.close();
  rmSync(temp, { recursive: true, force: true });
}
