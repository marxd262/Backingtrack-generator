// Bedienelemente der Spielseite: Schlagworte und Tempo (Rack), Schichten mit Verlauf, Griffbrett, das Panel "Folge" mit dem Display (now-display.js) und das
// Tonart-Modul (Visualisierung), Akkordfolge und Akkordfarbe (Modul Folge). Alles kommt aus den Texten der Sitzung (state, derived, position)
// und dem Verlauf der Hülle; app.js ruft die zurückgegebene Funktion in jedem render() auf.
import { t } from './i18n/index.js';
import { session, send, holds, post, listen, beatsNow } from './session.js';
import { $, setText, setAttr } from './dom.js';
import { buildTags, renderTags } from './tags-ui.js';
import { initProgressionEditor } from './progression-editor.js';
import { initChordColor } from './chord-color.js';
import { initNowDisplay } from './now-display.js';
import { drawLanes, activeLayers, barStarts, setLanes } from './lanes.js';
import { drawWave, attachCursor } from './wave.js';
import { createFretboardModule } from './fretboard.js';

// layout(): Beschriftung und Bundabstand des Griffbretts; choose(attr, value): eine neue Wahl der Umschalter (app.js merkt sie)
export function initTuning({ page, current, layout, choose }) {
  const { LAYER_IDS, TAG_CATEGORIES, STANDARD_TUNING, FRETS } = session.tables;
  setLanes(LAYER_IDS);
  for (const name of LAYER_IDS) {
    // nur Anzeige (LED und Name); stumm schaltet allein das Mischpult
    const b = Object.assign(document.createElement('span'), { className: 'lane-label' });
    Object.assign(b.dataset, { layer: name, i18n: `layer.${name}` });
    $('lane-buttons').append(b);
  }
  $('lane-buttons').parentElement.style.setProperty('--lanes', LAYER_IDS.length); // Verlaufshöhe folgt der Schichtzahl

  buildTags($('tags'), (category, tag) => send({ action: 'toggleTag', category, tag }));
  $('tags').addEventListener('tagshown', () => renderTags($('tags'), session.state.track, $('tag-fx'))); // ein anderes Wort berührt: die Anzeige neu schreiben
  const renderProgression = initProgressionEditor({ current });
  const renderChordColor = initChordColor();
  const fretboard = createFretboardModule($('mod-fretboard'), { layout, choose, strings: STANDARD_TUNING, frets: FRETS });
  const display = initNowDisplay({ current });

  // Tonart-Modul (der Grundton allein, Skala, Stil), Griffbrett und Textfassung; im Stand der Akkord am Cursor (position() gibt dann die Stelle des Cursors).
  // Das Tempo schreibt renderTuning.
  function renderKey() {
    const { track, scale, style } = session.state;
    fretboard.update(session.position);
    setText($('play-key'), track.key.root);
    setText($('play-scale'), t(`scale.${scale}`));
    setText($('play-style'), t(`style.${style}`));
  }

  const noEvents = [];
  // LED an Instrument-Modul und Spur: an, solange die Wiedergabe läuft, die Schicht nicht stumm ist und sie in diesem Takt spielt
  function renderActivity(events) {
    const active = current() ? activeLayers(events, session.position.bar) : new Set();
    const on = (layer) => active.has(layer) && Boolean(session.state.track.layers[layer]);
    for (const led of document.querySelectorAll('.led[data-activity]')) led.classList.toggle('on', on(led.dataset.activity));
    for (const b of $('lane-buttons').children) b.classList.toggle('on', on(b.dataset.layer));
  }

  // Cursor (wave.js): was die Seite zuletzt gesetzt hat, bis die Meldung der Engine ihn zeigt (höchstens eine Sekunde), sonst der der Engine
  let wished = null; // { beats, at }
  let sentAt = 0;
  const total = () => session.lanes?.beats ?? 0; // Schläge des ganzen Songs
  const perBar = () => total() / Math.max(1, barStarts(session.lanes?.events ?? noEvents).length);
  const secondsOf = (beats) => (beats * 60) / (session.lanes?.bpm || session.state.track.bpm);
  const counting = () => session.engine.playing && session.engine.standing && !session.engine.preview; // „Weitermachen“ steht beim Zählen an seinem Takt, nicht am Cursor
  const cursor = () => (wished && performance.now() - wished.at < 1000 && session.engine.cursor !== wished.beats ? wished.beats : counting() ? session.engine.beats : session.engine.cursor ?? 0);
  function setCursor(beats, final) {
    wished = { beats, at: performance.now() };
    if (final || performance.now() - sentAt > 80) { // beim Ziehen höchstens zwölfmal in der Sekunde, das Loslassen immer
      sentAt = performance.now();
      post('cursor', { beats });
    }
    drawCanvases();
  }
  // die Abspielstelle in Sekunden (zwischen den Meldungen weitergerechnet), im Stand null; eine Vorschau (engine.preview) ist nicht der Song
  const playing = () => session.engine.playing && !session.engine.standing && !session.engine.preview;
  function playSeconds() {
    if (!playing() || !total()) return null;
    const e = session.engine;
    const beats = e.beats + ((performance.now() - e.at) / 1000) * (e.bpm / 60);
    return secondsOf(((beats % total()) + total()) % total());
  }
  for (const canvas of [$('wave'), $('lanes')]) attachCursor(canvas, total, setCursor);
  $('wave').addEventListener('keydown', (e) => { // Pfeile: ein Takt (beim Spielen ab dem laufenden), Bild: vier, Pos1/Ende: erster und letzter Takt
    const bar = perBar(), bars = Math.round(total() / bar);
    if (!bars) return;
    const from = Math.floor((playing() ? session.position.bar * bar : cursor()) / bar);
    const to = { ArrowLeft: from - 1, ArrowRight: from + 1, ArrowDown: from - 1, ArrowUp: from + 1, PageDown: from - 4, PageUp: from + 4, Home: 0, End: bars - 1 }[e.key];
    if (to === undefined) return;
    e.preventDefault();
    setCursor(Math.max(0, Math.min(bars - 1, to)) * bar, true);
  });
  function drawWaveNow() {
    if (page() !== 'play' || !session.state) return;
    drawWave($('wave'), session.wave, session.waveBefore, secondsOf(cursor()), playSeconds());
  }
  // beim Spielen läuft die Abspielstelle in der Wellenform und der Balken des Displays flüssig mit (nur sie werden je Bild gezeichnet)
  function follow() {
    if (!playing()) return;
    drawWaveNow();
    if (page() === 'play' && session.position) display.tick(beatsNow());
    requestAnimationFrame(follow);
  }
  listen((what) => {
    if (what === 'playing') requestAnimationFrame(follow);
    if (what === 'wave') drawWaveNow();
    if (what === 'lanes') drawCanvases();
  });

  function drawCanvases() {
    if (page() !== 'play' || !session.state) return;
    const events = session.lanes?.events ?? noEvents;
    renderActivity(events);
    const sec = current() ? barStarts(events)[session.position.bar] ?? 0 : secondsOf(cursor()); // im Stand: der Takt des Cursors
    drawLanes($('lanes'), events, sec, session.state.track.layers);
    drawWaveNow();
    const bar = perBar(), bars = Math.round(total() / bar) || 1, now = Math.floor(cursor() / bar) + 1;
    setAttr($('wave'), 'aria-valuemax', String(bars));
    setAttr($('wave'), 'aria-valuenow', String(now));
    setAttr($('wave'), 'aria-valuetext', t('ui.waveValue', { bar: now, bars }));
    fretboard.resize(); // neue Größe oder anderer Bundabstand: Brett neu aufbauen
  }
  // neue Größe (Fokus ⇄ Einstellen, Fenster): neu zeichnen
  const resized = new ResizeObserver(drawCanvases);
  for (const id of ['fretboard', 'lanes', 'wave']) resized.observe($(id));

  // gewählte Schlagworte als Schilder (nur Anzeige); nur bei Änderung neu bauen, render() läuft je Schlag
  let wordsKey = '';
  // Wörter, die im jetzigen Zustand nichts bewirken (z. B. Klangwörter bei einer Sample-Stimme), sind blass wie im Schlagwort-Fenster
  function renderWords(track) {
    const effect = session.derived.tagEffect;
    const words = TAG_CATEGORIES.flatMap((c) => (track.tags[c.id] ?? []).map((tag) => ({ text: t(`tag.${c.id}.${tag}`), inert: !effect[tag].effective })));
    const key = words.map((w) => `${w.text}${w.inert ? '~' : ''}`).join('|');
    if (key === wordsKey) return;
    wordsKey = key;
    $('char-words').replaceChildren(...words.map((w) => Object.assign(document.createElement('li'), { className: w.inert ? 'word-tag inert' : 'word-tag', textContent: w.text, title: w.inert ? t('tagfx.none') : '' })));
  }

  return function renderTuning() {
    if (page() !== 'play') return;
    const { track } = session.state;
    renderTags($('tags'), track, $('tag-fx'));
    renderWords(track);
    // das Tempo zeigt die Antwort der Sitzung, solange ein Drehen unbeantwortet ist, die Hand; nur bei Änderung: <output>.value ersetzt den Textknoten
    const bpm = holds($('tuning-tempo')) ? $('tuning-tempo').value : String(track.bpm);
    const shown = `${bpm} ${t('ui.bpm')}`;
    for (const [id, v] of [['tuning-tempo', bpm], ['tuning-tempo-out', shown]]) {
      if ($(id).value !== v) $(id).value = v;
    }
    setAttr($('tuning-tempo'), 'aria-valuetext', shown);
    setText($('play-tempo'), shown);
    for (const b of $('lane-buttons').children) setAttr(b, 'data-muted', String(!track.layers[b.dataset.layer]));
    renderProgression();
    renderChordColor();
    renderKey();
    display.render();
    drawCanvases();
  };
}
