// Synth nach Model-D-Art auf Bass, Akkorden, Pad und Lead (docs/superpowers/plans/2026-12-20-synth-model-d.md, Aufgabe 9; Skizze .superpowers/synth-skizze/b2.html):
// spielt eine Schicht die Stimme „Synth (Model D)“, steht oben links im Modul die Anzeige mit dem Preset (an der Stelle der Amp-Anzeige, die dann
// fehlt) und im Knopfraster drei Schnellregler (Cutoff, Emphasis und je Schicht ein dritter: QUICK; statt der Klangknöpfe der Schicht).
// Die Anzeige öffnet das Fenster mit der ganzen Front in der Reihenfolge des Geräts (Steuerung, Oszillatoren, Mischer, Filter und Hüllkurven,
// Ausgang), Presets (Werk und eigene, mit Reitern), „geändert“ und „(gelöscht)“, Zurücksetzen, Speichern unter einem Namen, Umbenennen,
// Überschreiben, Löschen, „▶ Anhören“. Werte: tables().SYNTH (Gesetz, Spanne, Wahl, Schalter je Schlüssel), state.synths, derived().synthUser und
// synthState; die Aktionen setSynthPreset, setSynthValue, resetSynth, saveSynthPreset, renameSynthPreset, deleteSynthPreset. Läuft nichts, spielt
// ein Dreh die Vorhör-Note der Schicht (höchstens alle 0,3 s).
import { t, getLanguage } from './i18n/index.js';
import { session, send, holds, post, on } from './session.js';
import { setAttr, setText } from './dom.js';
import { createKnob, syncKnobs } from './knob.js';
import { KNOB_SLOTS } from './knob-slots.js';

const QUICK = { bass: ['cutoff', 'emphasis', 'contour'], chords: ['cutoff', 'emphasis', 'contour'], pad: ['cutoff', 'emphasis', 'chorus'], lead: ['cutoff', 'emphasis', 'glide'] };
const LAYERS = Object.keys(QUICK);
const NOTE_EVERY_MS = 300;
const el = (tag, props = {}) => Object.assign(document.createElement(tag), props);
const setFlag = (node, name, on) => { if (node[name] !== on) node[name] = on; };
const NS = 'http://www.w3.org/2000/svg';
const WAVES = { tri: 'M1 11 L5 2 L10 11 L15 2 L19 11', trisaw: 'M1 11 L6 2 L8 11 L13 2 L15 11', revsaw: 'M1 2 L1 11 L10 2 L10 11 L19 2',
  saw: 'M1 11 L10 2 L10 11 L19 2 L19 11', square: 'M1 11 L1 2 L10 2 L10 11 L19 11 L19 2', wide: 'M1 11 L1 2 L6 2 L6 11 L19 11 L19 2',
  narrow: 'M1 11 L1 2 L3 2 L3 11 L19 11 L19 2' };
const ICONS = { pitch: 'M3 11V3l8 2v8', glide: 'M1 11h3l6-8h3', mod: 'M1 7c2-5 4-5 6 0s4 5 6 0', lfo: 'M1 9l3-5 3 5 3-5 3 5', wheel: 'M4 1h6v12H4z M5 5h4M5 7h4M5 9h4',
  filter: 'M1 5h6c2 0 3 1 4 3l2 4', env: 'M1 12l3-9 3 5h4l2 4', out: 'M2 5h3l4-3v10l-4-3H2z', drive: 'M1 12c4 0 4-10 12-10', noise: 'M1 7l1-3 1 6 1-5 1 4 1-6 1 7 1-4 1 3 1-5 1 6' };
const icon = (name) => { const s = document.createElementNS(NS, 'svg'); s.setAttribute('viewBox', '0 0 14 14'); s.setAttribute('aria-hidden', 'true'); s.innerHTML = `<path d="${ICONS[name]}"/>`; return s; };
const waveIcon = (w) => { const s = document.createElementNS(NS, 'svg'); s.setAttribute('viewBox', '0 0 20 13'); s.setAttribute('aria-hidden', 'true'); s.innerHTML = `<path d="${WAVES[w]}"/>`; return s; };

// Stellung des Range-Inputs <-> Wert, je Gesetz (sound.json synth.values): Zeiten logarithmisch, die Verstimmung fein um 0
const POS = 1000;
function law(spec) {
  if (spec.law === 'time') return { min: 0, max: POS, step: 1, to: (v) => Math.round((Math.log(v) / Math.log(spec.max)) * POS), from: (p) => Math.max(spec.min, Math.round(Math.exp((p / POS) * Math.log(spec.max)))) };
  if (spec.law === 'fine') return { min: -POS, max: POS, step: 1,
    to: (v) => Math.round(Math.abs(v) <= 1 ? v * POS / 2 : Math.sign(v) * (POS / 2 + ((Math.abs(v) - 1) / (spec.max - 1)) * POS / 2)),
    from: (p) => { const a = Math.abs(p); const v = a <= POS / 2 ? (a / (POS / 2)) : 1 + ((a - POS / 2) / (POS / 2)) * (spec.max - 1); return Math.sign(p) * (a <= POS / 2 ? Math.round(v * 100) / 100 : Math.round(v * 10) / 10); } };
  const step = spec.law === 'int' || spec.law === 'percent' ? 1 : spec.step ?? 0.1;
  return { min: spec.min, max: spec.max, step, to: (v) => v, from: (p) => Math.round(p / step) * step };
}
const comma = (x, digits) => x.toFixed(digits).replace('.', getLanguage() === 'en' ? '.' : ',');
function valueText(spec, v) {
  if (spec.law === 'time') return v >= 1000 ? `${comma(v / 1000, v >= 10000 ? 0 : 1)} s` : `${v} ms`;
  if (spec.law === 'percent') return t('ui.percent', { n: v });
  if (spec.law === 'fine') return `${v > 0 ? '+' : ''}${comma(v, Math.abs(v) < 1 ? 2 : 1)}`;
  if (spec.law === 'int') return `${v > 0 ? '+' : ''}${v}`;
  return `${spec.min < 0 && v > 0 ? '+' : ''}${comma(v, spec.step < 0.1 ? 2 : Number.isInteger(v) ? 0 : 1)}`;
}
// die Hüllkurve als Pfad: Angriff, Abfall (logarithmische Zeit wie die Knöpfe), Halten
function envPath(a, d, s) {
  const x = (ms) => 46 * Math.log10(1 + ms / 10) / Math.log10(1001);
  const xa = 2 + x(a), xd = xa + x(d) * 1.15, top = 5, bot = 42, sy = bot - (bot - top) * s / 10;
  return `M2 ${bot} L${xa} ${top} Q ${xa + (xd - xa) * 0.25} ${sy + (top - sy) * 0.15} ${xd} ${sy} L ${Math.max(xd + 12, 150)} ${sy} Q 172 ${sy} 196 ${bot}`;
}

export function initSynths() {
  const { SYNTH } = session.tables;
  const spec = Object.fromEntries(SYNTH.values.map((s) => [s.key, s]));
  let layer = 'bass', tab = 'bass', playing = false, lastNote = 0, probing = false, heard = false, probeSeq = 7000, editing = null, editOf = '', menu = false;
  on('engine', (m) => {
    playing = !!m.playing;
    if (!probing) return;
    if (m.playing && m.preview === probeSeq) heard = true; // vorher kann noch der Song davor spielen
    else if (heard) { probing = false; render(); }
  });
  on('probe', (m) => { if (probing && m.seq === probeSeq && !m.started) { probing = false; render(); } });
  const values = (l = layer) => session.state.synths?.[l]?.values ?? {};
  const playsSynth = (l) => session.derived.voices?.[l]?.id === 'modeld';
  // ein Dreh: der Wert in die Sitzung; läuft nichts, die Vorhör-Note der Schicht (höchstens alle 0,3 s)
  const setValue = (l, key, value, control) => {
    send({ action: 'setSynthValue', layer: l, key, value }, control);
    const now = performance.now();
    if (!playing && now - lastNote >= NOTE_EVERY_MS) { lastNote = now; post('note', { layer: l }); }
  };

  // ---------- Bedienelemente der Front (je Schlüssel eines; die Schnellregler im Modul sind eigene Knöpfe) ----------
  const controls = {}; // key -> { render(value) }
  function knob(key, { size = 's', label = true } = {}) {
    const s = spec[key], l = law(s);
    const cell = el('div', { className: 'knob-cell synth-knob' });
    const input = el('input', { type: 'range', id: `synth-${key}`, min: String(l.min), max: String(l.max), step: String(l.step) });
    const name = el('label', { htmlFor: input.id, className: 'lbl' });
    name.dataset.i18n = `synth.k.${key}`;
    const out = el('output', { className: 'synth-value' });
    out.htmlFor = input.id;
    cell.append(input);
    if (label) cell.append(name);
    cell.append(out);
    // Doppelklick: zurück auf den Wert des Presets (ohne Preset: nichts)
    createKnob(input, { origin: s.min < 0 ? 'center' : 'start', size, resetValue: () => { const p = presetValues(); return p && key in p ? l.to(p[key]) : null; } });
    const show = (v) => { setText(out, valueText(s, v)); setAttr(input, 'aria-valuetext', valueText(s, v)); };
    input.addEventListener('input', () => { const v = l.from(Number(input.value)); show(v); drawEnvelopes(key, v); setValue(layer, key, v, input); });
    controls[key] = { render: (v) => { if (!holds(input)) { const pos = String(l.to(v)); if (input.value !== pos) input.value = pos; } show(holds(input) ? l.from(Number(input.value)) : v); } };
    if (!label) input.dataset.i18nAria = name.dataset.i18n;
    return cell;
  }
  // Pfeiltasten wie in einer Radiogruppe: der nächste Knopf ist gewählt und hat den Fokus
  const arrows = (box, buttons) => box.addEventListener('keydown', (e) => {
    const dir = e.key === 'ArrowRight' || e.key === 'ArrowDown' ? 1 : e.key === 'ArrowLeft' || e.key === 'ArrowUp' ? -1 : 0;
    if (!dir) return;
    e.preventDefault();
    const next = buttons[(buttons.indexOf(e.target) + dir + buttons.length) % buttons.length];
    next.click();
    next.focus();
  });
  function segment(key, labels) {
    const s = spec[key];
    const group = el('div', { className: 'synth-seg', role: 'radiogroup', id: `synth-${key}` });
    group.dataset.i18nAria = `synth.k.${key}`;
    const buttons = s.choices.map((c) => {
      const b = el('button', { type: 'button', className: 'synth-seg-btn', role: 'radio' });
      b.dataset.value = c;
      if (labels === 'wave') b.append(waveIcon(c)); else b.dataset.i18n = `${labels}.${c}`;
      if (labels === 'wave') b.dataset.i18nTitle = `synth.wave.${c}`;
      b.addEventListener('click', () => setValue(layer, key, c, group));
      return b;
    });
    group.append(...buttons);
    arrows(group, buttons);
    controls[key] = { render: (v) => buttons.forEach((b) => { const on = b.dataset.value === v; setAttr(b, 'aria-checked', String(on)); b.tabIndex = on ? 0 : -1; b.classList.toggle('on', on); }) };
    return group;
  }
  function led(key, textKey = `synth.k.${key}`) {
    const b = el('button', { type: 'button', className: 'synth-led', id: `synth-${key}` });
    b.append(el('i'), el('span'));
    b.lastChild.dataset.i18n = textKey;
    b.addEventListener('click', () => setValue(layer, key, b.getAttribute('aria-pressed') !== 'true', b));
    controls[key] = { render: (v) => { setAttr(b, 'aria-pressed', String(!!v)); b.classList.toggle('on', !!v); } };
    return b;
  }
  // die Tastaturverfolgung als eine Wahl aus zwei Schaltern (am Gerät ⅓ und ⅔, zusammen voll)
  function keyboard() {
    const group = el('div', { className: 'synth-seg', role: 'radiogroup', id: 'synth-kbd' });
    group.dataset.i18nAria = 'synth.k.kbd';
    const states = [['off', false, false], ['third', true, false], ['twothirds', false, true], ['full', true, true]];
    const buttons = states.map(([name, a, b]) => {
      const btn = el('button', { type: 'button', className: 'synth-seg-btn', role: 'radio' });
      btn.dataset.i18n = `synth.kbd.${name}`;
      btn.addEventListener('click', () => { setValue(layer, 'kbd1', a, group); send({ action: 'setSynthValue', layer, key: 'kbd2', value: b }, group); });
      return btn;
    });
    group.append(...buttons);
    arrows(group, buttons);
    controls.kbd = { render: () => { const v = values(); const at = (v.kbd1 ? 1 : 0) + (v.kbd2 ? 2 : 0); buttons.forEach((b, i) => { setAttr(b, 'aria-checked', String(i === at)); b.classList.toggle('on', i === at); b.tabIndex = i === at ? 0 : -1; }); } };
    return group;
  }
  const group = (iconName, labelKey, ...children) => {
    const g = el('div', { className: 'synth-group' });
    const head = el('div', { className: 'synth-glabel' });
    head.append(icon(iconName), el('span'));
    head.lastChild.dataset.i18n = labelKey;
    g.append(head, ...children);
    return g;
  };
  const row = (...children) => { const r = el('div', { className: 'synth-row' }); r.append(...children); return r; };
  const pair = (left, ...right) => { const p = el('div', { className: 'synth-pair' }); const stack = el('div', { className: 'synth-stack' }); stack.append(...right); p.append(left, stack); return p; };
  const text = (key) => { const s = el('span', { className: 'synth-note' }); s.dataset.i18n = key; return s; };
  const envelopes = {};
  function envelope(prefix, titleKey, extra) {
    const box = el('div', { className: 'synth-env' });
    const head = el('div', { className: 'synth-row synth-spread' });
    const title = el('div', { className: 'synth-glabel' });
    title.append(icon('env'), el('span'));
    title.lastChild.dataset.i18n = titleKey;
    head.append(title);
    if (extra) head.append(extra);
    const svg = document.createElementNS(NS, 'svg');
    svg.setAttribute('viewBox', '0 0 200 46');
    svg.setAttribute('preserveAspectRatio', 'none');
    svg.setAttribute('class', 'synth-env-shape');
    svg.setAttribute('aria-hidden', 'true');
    const path = document.createElementNS(NS, 'path');
    svg.append(path);
    envelopes[prefix] = { path, keys: [`${prefix}Attack`, `${prefix}Decay`, `${prefix}Sustain`] };
    box.append(head, svg, row(knob(`${prefix}Attack`), knob(`${prefix}Decay`), knob(`${prefix}Sustain`)));
    return box;
  }
  // die Zeichnung läuft beim Drehen mit: mit dem gezogenen Wert, bevor die Sitzung antwortet
  function drawEnvelopes(changedKey, changedValue) {
    for (const { path, keys } of Object.values(envelopes)) {
      const [a, d, s] = keys.map((k) => (k === changedKey ? changedValue : values()[k] ?? spec[k].default));
      path.setAttribute('d', envPath(a, d, s));
    }
  }
  const oscCard = (n) => {
    const card = el('div', { className: 'synth-osc' });
    const badge = el('span', { className: 'synth-badge', textContent: String(n) });
    const rangeHead = el('span', { className: 'synth-sub' }), waveHead = el('span', { className: 'synth-sub' });
    rangeHead.append(el('span'));
    rangeHead.firstChild.dataset.i18n = 'synth.k.range';
    if (n === 3) rangeHead.append(led('osc3Kbd'));
    waveHead.dataset.i18n = 'synth.k.wave';
    const ranges = el('div'), waves = el('div');
    ranges.append(rangeHead, segment(`osc${n}Range`, 'synth.range'));
    waves.append(waveHead, segment(`osc${n}Wave`, 'wave'));
    const side = el('div', { className: 'synth-side' });
    if (n === 1) { const ref = el('div', { className: 'synth-ref' }); ref.append(el('i', { textContent: '0' }), text('synth.ref')); side.append(ref); }
    else side.append(knob(`osc${n}Freq`));
    card.append(badge, ranges, side, waves);
    return card;
  };

  // ---------- das Fenster ----------
  const dialog = el('dialog', { id: 'synth-panel', className: 'synth-panel' });
  const title = el('h2', { id: 'synth-panel-title' });
  dialog.setAttribute('aria-labelledby', title.id);
  const presetSelect = el('select', { id: 'synth-preset' });
  const presetLabel = el('label', { htmlFor: presetSelect.id, className: 'visually-hidden' });
  const presetBox = el('div', { className: 'synth-preset' });
  const prev = el('button', { type: 'button', className: 'synth-arrow', textContent: '‹' }), next = el('button', { type: 'button', className: 'synth-arrow', textContent: '›' });
  presetBox.append(presetLabel, prev, presetSelect, next);
  const changed = el('span', { className: 'synth-changed' }), autoMark = el('span', { className: 'synth-auto' });
  const reset = el('button', { type: 'button', className: 'chip', id: 'synth-reset' });
  const saveAs = el('button', { type: 'button', className: 'chip', id: 'synth-save' });
  const more = el('button', { type: 'button', className: 'chip synth-more', id: 'synth-more', textContent: '…' });
  more.setAttribute('aria-haspopup', 'menu');
  const menuBox = el('div', { className: 'synth-menu', role: 'menu', hidden: true });
  const menuItem = (key, act) => { const b = el('button', { type: 'button', role: 'menuitem' }); b.dataset.i18n = key; b.addEventListener('click', act); menuBox.append(b); return b; };
  const probe = el('button', { type: 'button', className: 'synth-probe', id: 'synth-probe' });
  const close = el('button', { type: 'button', className: 'chip synth-close', id: 'synth-close', textContent: '×' });
  const storage = el('p', { className: 'synth-storage', role: 'status' });
  const editBox = el('div', { className: 'synth-edit', hidden: true });
  const editInput = el('input', { type: 'text', id: 'synth-name', maxLength: 40 });
  const editLabel = el('label', { htmlFor: editInput.id, className: 'lbl' });
  const editOk = el('button', { type: 'button', className: 'chip' }), editNo = el('button', { type: 'button', className: 'chip' });
  editBox.append(editLabel, editInput, editOk, editNo);
  const head = el('div', { className: 'synth-head' });
  const moreWrap = el('span', { className: 'synth-more-wrap' });
  moreWrap.append(more, menuBox);
  head.append(title, presetBox, changed, autoMark, reset, saveAs, moreWrap, el('span', { className: 'synth-spacer' }), probe, close);
  const tabs = el('div', { className: 'synth-tabs', role: 'tablist' });
  const tabButtons = [...LAYERS, 'user'].map((k) => { const b = el('button', { type: 'button', role: 'tab', className: 'synth-tab' }); b.dataset.tab = k; b.addEventListener('click', () => { tab = k; render(); }); tabs.append(b); return b; });
  const flow = el('div', { className: 'synth-flow' });
  for (let i = 1; i <= 5; i++) { const f = el('div'); f.append(el('span', { className: 'synth-num', textContent: String(i) }), el('span')); f.lastChild.dataset.i18n = `synth.flow.${i}`; flow.append(f); }
  const column = (...children) => { const c = el('div', { className: 'synth-col' }); c.append(...children); return c; };
  const front = el('div', { className: 'synth-front' });
  const chorus = knob('chorus', { size: 'm' }); // nur wo der Synth mehrstimmig spielt
  front.append(
    column(group('pitch', 'synth.g.pitch', row(knob('tune'), knob('octave'))),
      group('glide', 'synth.g.glide', pair(knob('glide'), led('glideOn', 'synth.on'), text('synth.glideHint'))),
      group('mod', 'synth.g.mod', pair(knob('modMix'), text('synth.modTo'), led('oscMod', 'synth.toPitch'), led('filterMod', 'synth.toFilter')),
        row(text('synth.left'), segment('modLeft', 'synth.modLeft')), row(text('synth.right'), segment('modRight', 'synth.modRight'))),
      group('lfo', 'synth.g.lfo', pair(knob('lfoRate'), text('synth.k.lfoShape'), segment('lfoShape', 'synth.lfoShape'))),
      group('wheel', 'synth.g.wheel', pair(knob('modAmount'), text('synth.wheelHint')))),
    column(oscCard(1), oscCard(2), oscCard(3), text('synth.rangeHint')),
    column(group('mod', 'synth.g.sources', row(led('mix1On', 'synth.osc1'), knob('mix1', { label: false })), row(led('mix2On', 'synth.osc2'), knob('mix2', { label: false })),
        row(led('mix3On', 'synth.osc3'), knob('mix3', { label: false })), row(led('noiseOn', 'synth.k.noise'), knob('noise', { label: false }))),
      group('drive', 'synth.g.drive', row(led('driveOn', 'synth.k.drive'), knob('drive', { label: false })))),
    column(group('filter', 'synth.g.filter', row(knob('cutoff', { size: 'm' }), knob('emphasis', { size: 'm' }), knob('contour', { size: 'm' })), row(text('synth.k.kbd'), keyboard())),
      envelope('f', 'synth.g.fenv'), envelope('a', 'synth.g.aenv', led('decayOn'))),
    column(group('out', 'synth.g.out', knob('volume', { size: 'm' }), chorus)),
  );
  dialog.append(head, storage, editBox, tabs, flow, front);
  document.body.append(dialog);
  // noisePink ist ein Schalter; als Wahl „weiß · rosa“ gezeigt
  {
    const g = dialog.querySelector('#synth-noisePink');
    if (!g) {
      const seg = el('div', { className: 'synth-seg', role: 'radiogroup', id: 'synth-noisePink' });
      seg.dataset.i18nAria = 'synth.k.noisePink';
      const opts = [false, true].map((pink) => { const b = el('button', { type: 'button', className: 'synth-seg-btn', role: 'radio' }); b.dataset.i18n = pink ? 'synth.noise.pink' : 'synth.noise.white'; b.addEventListener('click', () => setValue(layer, 'noisePink', pink, seg)); return b; });
      seg.append(...opts);
      arrows(seg, opts);
      dialog.querySelector('.synth-col:nth-child(3) .synth-group').append(seg);
      controls.noisePink = { render: (v) => opts.forEach((b, i) => { const on = !!v === (i === 1); setAttr(b, 'aria-checked', String(on)); b.classList.toggle('on', on); b.tabIndex = on ? 0 : -1; }) };
    }
  }

  // ---------- Presets ----------
  const userPresets = () => session.derived.synthUser ?? [];
  const presetOf = (source, id) => (source === 'user' ? userPresets().find((p) => p.id === id) : SYNTH.presets.find((p) => p.id === id));
  // die Werte des Presets einer Schicht, wie es jetzt ist (ein gelöschtes: keine)
  const presetValues = (l = layer) => { const p = session.state.synths?.[l]?.preset; return p ? presetOf(p.source, p.id)?.values ?? null : null; };
  const nameOf = (p) => (typeof p?.name === 'string' ? p.name : p?.name?.[getLanguage() === 'en' ? 'en' : 'de'] ?? p?.name?.de ?? '');
  presetSelect.addEventListener('change', () => { const [source, id] = presetSelect.value.split(':'); send({ action: 'setSynthPreset', layer, id, source }, presetSelect); });
  for (const [b, dir] of [[prev, -1], [next, 1]]) b.addEventListener('click', () => {
    const i = presetSelect.selectedIndex + dir;
    if (i < 0 || i >= presetSelect.options.length) return;
    presetSelect.selectedIndex = i;
    presetSelect.dispatchEvent(new Event('change'));
  });
  reset.addEventListener('click', () => send({ action: 'resetSynth', layer }, reset));
  const presetKey = () => { const p = session.state.synths?.[layer]?.preset; return p ? `${p.source}:${p.id}` : ''; };
  const startEdit = (kind) => { editing = kind; editOf = presetKey(); menu = false; editInput.value = kind === 'rename' ? nameOf(session.state.synths?.[layer]?.preset) : ''; render(); editInput.focus(); };
  saveAs.addEventListener('click', () => startEdit('save'));
  const endEdit = () => { editing = null; render(); saveAs.focus(); };
  const commitEdit = () => {
    const name = editInput.value.trim();
    if (!name) return;
    const p = session.state.synths?.[layer]?.preset;
    if (editing === 'save') send({ action: 'saveSynthPreset', layer, name }, saveAs);
    else if (editing === 'rename' && p?.source === 'user') send({ action: 'renameSynthPreset', id: p.id, name }, saveAs);
    else if (editing === 'delete' && p?.source === 'user') send({ action: 'deleteSynthPreset', id: p.id }, saveAs);
    if (editing !== 'delete') tab = 'user';
    editing = null;
    render();
    saveAs.focus();
  };
  editInput.addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); commitEdit(); } if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); endEdit(); } });
  editOk.addEventListener('click', commitEdit);
  editNo.addEventListener('click', endEdit);
  more.addEventListener('click', () => { menu = !menu; render(); if (menu) menuBox.querySelector('button')?.focus(); });
  menuItem('synth.rename', () => startEdit('rename'));
  menuItem('synth.overwrite', () => { const p = session.state.synths?.[layer]?.preset; menu = false; if (p?.source === 'user') send({ action: 'saveSynthPreset', layer, name: nameOf(p), id: p.id }, more); render(); more.focus(); });
  menuItem('synth.delete', () => { menu = false; editing = 'delete'; editOf = presetKey(); render(); editOk.focus(); });
  menuBox.addEventListener('keydown', (e) => { if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); menu = false; render(); more.focus(); } });
  probe.addEventListener('click', () => {
    if (probing) { probing = false; post('stop', {}); render(); return; }
    probing = true;
    heard = false;
    post('probe', { json: JSON.stringify({ synth: layer }), seq: ++probeSeq });
    render();
  });
  close.addEventListener('click', () => dialog.close());
  let opener = null;
  // der Fokus zurück an die Anzeige; spielt die Schicht keinen Synth mehr (die Anzeige ist weg), an ihre Stimmenwahl
  dialog.addEventListener('close', () => { if (probing) { probing = false; post('stop', {}); } editing = null; menu = false; (opener && !opener.hidden ? opener : document.getElementById(`voice-${layer}`))?.focus(); });

  // ---------- im Modul: Anzeige und Schnellregler ----------
  const modules = {};
  for (const l of LAYERS) {
    const module = document.querySelector(`.instrument[data-layer="${l}"]`);
    const chip = el('button', { type: 'button', className: 'lcd alt amp-chip synth-chip', id: `synth-chip-${l}`, hidden: true });
    chip.dataset.i18nHint = 'hint.synth';
    chip.setAttribute('aria-haspopup', 'dialog');
    chip.addEventListener('click', () => { layer = l; tab = session.state.synths?.[l]?.preset?.source === 'user' ? 'user' : l; opener = chip; editing = null; menu = false; dialog.showModal(); render(); syncKnobs(); });
    module.append(chip);
    const grid = module.querySelector('.inst-knobs');
    const before = grid.querySelector('.inst-divider');
    const quick = QUICK[l].map((key, i) => {
      const s = spec[key], lw = law(s);
      const box = el('div', { className: 'knob-cell synth-quick', hidden: true });
      box.style.gridArea = `${l === 'lead' ? 2 : 1} / ${i + 1}`;
      const input = el('input', { type: 'range', id: `synth-quick-${l}-${key}`, min: String(lw.min), max: String(lw.max), step: String(lw.step) });
      const label = el('label', { htmlFor: input.id, className: 'lbl' });
      label.dataset.i18n = `synth.k.${key}`;
      label.dataset.i18nHint = `hint.synth.${key}`;
      box.append(input, label);
      grid.insertBefore(box, before);
      createKnob(input, { origin: s.min < 0 ? 'center' : 'start', size: 's', resetValue: () => { const p = presetValues(l); return p && key in p ? lw.to(p[key]) : null; } });
      input.addEventListener('input', () => setValue(l, key, lw.from(Number(input.value)), input));
      return { key, box, input, lw, s };
    });
    // die Klangknöpfe der Schicht in den Zeilen 1 und 2 (knob-slots.js): beim Synth an ihrer Stelle die Schnellregler
    const own = Object.entries(KNOB_SLOTS[l]).filter(([, [r]]) => r <= 2).map(([field]) => module.querySelector(`#timbre-${l}-${field}`)?.closest('.knob-cell')).filter(Boolean);
    modules[l] = { module, chip, quick, own };
  }

  function render() {
    for (const l of LAYERS) {
      const m = modules[l], on = playsSynth(l), st = session.state.synths?.[l];
      m.module.classList.toggle('plays-synth', on);
      setFlag(m.chip, 'hidden', !on);
      for (const c of m.own) setFlag(c, 'hidden', on);
      for (const q of m.quick) {
        setFlag(q.box, 'hidden', !on);
        const v = st?.values?.[q.key] ?? q.s.default;
        if (!holds(q.input)) { const pos = String(q.lw.to(v)); if (q.input.value !== pos) q.input.value = pos; }
        const shown = holds(q.input) ? q.lw.from(Number(q.input.value)) : v;
        setAttr(q.input, 'aria-valuetext', valueText(q.s, shown));
        setAttr(q.box, 'data-hint', valueText(q.s, shown));
      }
      if (on) {
        const missing = session.derived.synthState?.[l]?.missing;
        setText(m.chip, t('synth.chip', { name: nameOf(st?.preset) + (missing ? ` ${t('synth.deleted')}` : '') }));
      }
    }
    if (!dialog.open) return;
    if (!playsSynth(layer)) { dialog.close(); return; } // eine andere Stimme (von Hand, ein Wurf der neuen Variante): das Fenster hat nichts mehr zu zeigen
    // das Fenster
    const st = session.state.synths?.[layer], state = session.derived.synthState?.[layer] ?? {};
    const unread = session.state.storage?.synth;
    setText(storage, unread ? t(`ui.storage.synth.${unread}`) : '');
    setText(title, t('synth.title', { layer: t(`layer.${layer}`) }));
    setText(presetLabel, t('synth.preset'));
    for (const b of tabButtons) {
      const k = b.dataset.tab, count = k === 'user' ? userPresets().length : SYNTH.presets.filter((p) => p.kind === k).length;
      setText(b, `${t(`synth.tab.${k}`)} · ${count}`);
      setAttr(b, 'aria-selected', String(k === tab));
      b.classList.toggle('on', k === tab);
    }
    const list = tab === 'user' ? userPresets().map((p) => ['user', p]) : SYNTH.presets.filter((p) => p.kind === tab).map((p) => ['factory', p]);
    const current = presetKey();
    if (editing && editing !== 'save' && editOf !== current) editing = null; // Umbenennen und Löschen meinen das Preset, bei dem sie geöffnet wurden
    const options = list.map(([source, p]) => ({ value: `${source}:${p.id}`, text: nameOf(p) }));
    if (current && !options.some((o) => o.value === current)) options.unshift({ value: current, text: nameOf(st.preset) + (state.missing ? ` ${t('synth.deleted')}` : '') });
    const key = JSON.stringify(options);
    if (presetSelect.dataset.key !== key) {
      presetSelect.replaceChildren(...options.map((o) => el('option', { value: o.value, textContent: o.text })));
      presetSelect.dataset.key = key;
    }
    if (!holds(presetSelect) && presetSelect.value !== current) presetSelect.value = current;
    setFlag(prev, 'disabled', presetSelect.selectedIndex <= 0);
    setFlag(next, 'disabled', presetSelect.selectedIndex < 0 || presetSelect.selectedIndex >= presetSelect.options.length - 1);
    setAttr(prev, 'aria-label', t('synth.prev'));
    setAttr(next, 'aria-label', t('synth.next'));
    setText(changed, state.changed ? t('synth.changed') : state.missing ? t('synth.deleted') : '');
    setText(autoMark, st?.auto ? t('synth.auto') : '');
    setText(reset, t('synth.reset'));
    setFlag(reset, 'disabled', !!state.missing || !state.changed);
    setText(saveAs, t('synth.saveAs'));
    const own = st?.preset?.source === 'user' && !state.missing;
    setFlag(more, 'hidden', !own);
    setAttr(more, 'aria-label', t('synth.more'));
    setAttr(more, 'aria-expanded', String(menu && own));
    setFlag(menuBox, 'hidden', !(menu && own));
    for (const b of menuBox.querySelectorAll('[data-i18n]')) setText(b, t(b.dataset.i18n));
    setFlag(editBox, 'hidden', !editing);
    if (editing) {
      setText(editLabel, editing === 'delete' ? t('synth.deleteAsk', { name: nameOf(st?.preset) }) : t('synth.name'));
      setFlag(editInput, 'hidden', editing === 'delete');
      setText(editOk, editing === 'delete' ? t('synth.yes') : t('synth.ok'));
      setText(editNo, editing === 'delete' ? t('synth.no') : t('synth.cancel'));
    }
    setText(probe, probing ? t('synth.stop') : t('synth.play'));
    setAttr(probe, 'aria-pressed', String(probing));
    setAttr(close, 'aria-label', t('synth.close'));
    for (const n of dialog.querySelectorAll('[data-i18n]')) if (!n.closest('.synth-menu')) setText(n, t(n.dataset.i18n));
    for (const n of dialog.querySelectorAll('[data-i18n-title]')) setAttr(n, 'title', t(n.dataset.i18nTitle));
    for (const n of dialog.querySelectorAll('[data-i18n-aria]')) setAttr(n, 'aria-label', t(n.dataset.i18nAria));
    setFlag(chorus, 'hidden', layer !== 'chords' && layer !== 'pad');
    const v = st?.values ?? {};
    for (const [k, c] of Object.entries(controls)) c.render(k === 'kbd' ? null : v[k] ?? spec[k]?.default);
    drawEnvelopes(null, null);
  }
  return render;
}
