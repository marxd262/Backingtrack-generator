// Amp je Schicht im Instrument-Modul (Akkorde, Lead, Bass; tables().AMPS): oben links im Modul eine kleine Anzeige („Amp Drive“), die ein
// Fenster öffnet (Popover, wie das der Profile): ein Wähler (Aus oder ein Preset der Art der Schicht) und kleine Knöpfe Gain (wie stark der Amp
// anzerrt; die Mitte ist der Startwert des Presets, die Lautstärke bleibt) und Ton (heller, dunkler), beim Bass dazu Mix (Anteil des Amps neben
// dem trockenen Bass). So bleibt jedes Modul so hoch wie die anderen. Gesperrt, solange die Stimme keine ist, auf der ein Amp spielt
// (tables().AMP_VOICES: Orgel, Synths). Die Wahl ist die Aktion setAmp oder setAmpKnob; den Klang gibt die Hülle dem Player mit tuning()
// (amp/<Schicht>).
import { t } from './i18n/index.js';
import { session, send, holds } from './session.js';
import { setAttr, setText } from './dom.js';
import { createKnob } from './knob.js';
import { createLcdSelect } from './lcd-select.js';

const el = (tag, props = {}) => Object.assign(document.createElement(tag), props);
const setFlag = (node, name, on) => { if (node[name] !== on) node[name] = on; }; // nur bei Änderung: jedes Setzen wäre eine Änderung im DOM

export function initAmps() {
  const { AMPS, AMP_VOICES } = session.tables;
  const rows = {};
  for (const [layer, presets] of Object.entries(AMPS)) {
    const module = document.querySelector(`.instrument[data-layer="${layer}"]`);
    const chip = el('button', { type: 'button', className: 'lcd alt amp-chip', id: `amp-chip-${layer}` });
    chip.dataset.i18nHint = 'hint.amp';
    const pop = el('div', { className: 'pop amp-pop', id: `amp-pop-${layer}`, popover: 'auto' });
    pop.setAttribute('role', 'dialog');
    pop.setAttribute('aria-labelledby', chip.id);
    chip.setAttribute('popovertarget', pop.id);
    chip.setAttribute('aria-haspopup', 'dialog');
    module.append(chip);
    document.body.append(pop); // ins Top-Layer; im Modul würde es dessen Raster und Höhe berühren
    const title = el('h3', { className: 'module-title-inline' });
    const label = el('label', { htmlFor: `amp-${layer}`, className: 'lbl' });
    const select = el('select', { id: `amp-${layer}` });
    const options = {};
    for (const id of presets) select.append((options[id] = el('option', { value: id })));
    select.addEventListener('change', () => send({ action: 'setAmp', layer, preset: select.value }, select));
    const knobs = el('div', { className: 'amp-knobs' });
    pop.append(title, label, select, knobs);
    createLcdSelect(select, { prevKey: 'ui.lcdPrev', nextKey: 'ui.lcdNext' });
    select.parentElement.classList.add('alt'); // zweite Anzeigefarbe wie die Aufgabe: der Amp ist nicht die Stimme
    const cells = {};
    for (const knob of layer === 'bass' ? ['gain', 'tone', 'mix'] : ['gain', 'tone']) {
      const cell = el('div', { className: 'knob-cell' });
      const input = el('input', { type: 'range', id: `amp-${layer}-${knob}`, min: '0', max: '100', step: '1' });
      const name = el('label', { htmlFor: input.id, className: 'lbl' });
      name.dataset.i18n = `amp.knob.${knob}`;
      cell.append(input, name);
      knobs.append(cell);
      createKnob(input, { origin: knob === 'mix' ? 'start' : 'center', size: 's', resetValue: 50 });
      input.addEventListener('input', () => {
        send({ action: 'setAmpKnob', layer, knob, value: Number(input.value) }, input);
        show(layer);
      });
      cells[knob] = { cell, input };
    }
    rows[layer] = { chip, title, label, select, options, cells };
  }

  // ein Knopf zeigt den Wert der Sitzung (0..1 als Prozent); solange eine Bewegung unbeantwortet ist, die Hand
  function show(layer) {
    const r = rows[layer], amp = session.state.amps?.[layer] ?? {};
    for (const [knob, { cell, input }] of Object.entries(r.cells)) {
      const percent = holds(input) ? input.value : String(Math.round((amp[knob] ?? 0.5) * 100));
      if (input.value !== percent) input.value = percent;
      const text = knob === 'mix' ? t('ui.percent', { n: percent }) : t('amp.knobValue', { n: Math.round((Number(percent) - 50) * (knob === 'gain' ? 0.48 : 0.24)) });
      setAttr(input, 'aria-valuetext', text);
      setAttr(cell, 'data-hint', text);
    }
  }

  return function renderAmps() {
    const voices = session.derived.voices;
    for (const [layer, r] of Object.entries(rows)) {
      setText(r.label, t('amp.label'));
      setText(r.title, `${t(`layer.${layer}`)} · ${t('amp.label')}`);
      for (const [id, option] of Object.entries(r.options)) setText(option, t(`amp.preset.${id}`));
      const v = voices[layer], plays = AMP_VOICES[layer].includes(`${layer}/${v.id}/${v.variant}`);
      const amp = session.state.amps?.[layer];
      if (!holds(r.select) && amp && r.select.value !== amp.preset) r.select.value = amp.preset;
      setFlag(r.select, 'disabled', !plays);
      setFlag(r.chip, 'disabled', !plays);
      const off = !plays || r.select.value === 'off';
      for (const { input } of Object.values(r.cells)) setFlag(input, 'disabled', off);
      setText(r.chip, plays ? t('amp.chip', { name: t(`amp.preset.${r.select.value}`) }) : t('amp.chipNone'));
      setAttr(r.chip, 'title', plays ? t('amp.chipHint') : t('amp.notForVoice'));
      show(layer);
    }
  };
}
