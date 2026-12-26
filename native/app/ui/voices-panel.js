// Stimmenwahl in den Instrument-Modulen (Rack): ein LCD-Select für Stimme und Variante zusammen (nach Art gruppiert, ein Eintrag je
// Variante), Art-Kennung SMP/SYN, Ladezustand der Sample-Stimmen im Display und ein Hinweis auf ausgegraute Knöpfe. Die Wahl ist die Aktion
// setVoice, was die Auswahl zeigt, gibt derived().voices; welche Regler eine Stimme benutzt, derived().usesTimbreField. Die Packs lädt die Engine
// der App; ihren Zustand meldet die Hülle (Ereignis `voices`, nach jedem Aufruf der Engine, der Stimmen oder Track setzt).
import { t } from './i18n/index.js';
import { session, send, holds } from './session.js';
import { setText, setAttr } from './dom.js';
import { createLcdSelect } from './lcd-select.js';

const KINDS = ['synth', 'model', 'sample'];
const el = (tag, props = {}) => Object.assign(document.createElement(tag), props);
const same = (a, b) => a?.id === b?.id && a?.variant === b?.variant;

/** Ladezustand der Sample-Stimme einer Schicht ('' für eine andere): lädt, solange eine Antwort sie gewählt hat und die Engine noch nicht gemeldet
 *  hat (bereit, wenn die Engine sie seit dem Laden der Seite schon einmal bereit meldete); sonst bereit oder nicht verfügbar nach der Meldung. */
export function voiceLoad(layer) {
  const voice = session.derived.voices[layer];
  if (session.tables.VOICES[layer][voice.id].kind !== 'sample') return '';
  if (session.voicesDue && !same(voice, session.reported?.[layer])) return session.loaded.has(`${layer} ${voice.id}/${voice.variant}`) ? 'ready' : 'loading';
  const status = session.voices?.[layer] ?? '';
  return status === 'ready' ? 'ready' : status.startsWith('error') ? 'error' : '';
}

// Die Hörprobe-Seite hat keine Klangknöpfe (`timbreHint: false`) und bietet auch die Stimmen an, die der Generator verbirgt (`hidden: true`).
export function initVoices({ hidden = false, timbreHint = true } = {}) {
  const rows = {};
  const { VOICES, VOICE_LAYERS, DEFAULT_TIMBRE } = session.tables;
  const offered = (v) => hidden || !v.hidden;
  // nur Instrumente mit echter Wahl (mehr als eine angebotene Stimme)
  const choosable = VOICE_LAYERS.filter((layer) => Object.values(VOICES[layer]).filter(offered).length > 1);

  for (const layer of choosable) {
    const slot = document.querySelector(`.instrument[data-layer="${layer}"] .inst-voice`);
    const caption = el('div', { className: 'inst-caption' });
    const label = el('label', { htmlFor: `voice-${layer}`, className: 'lbl' });
    label.dataset.i18nHint = 'hint.voice';
    // Anzeige: Art-Kennung (SMP/SYN) und Ladezustand der Sample-Stimme
    const display = el('span', { className: 'lcd alt' });
    const kind = el('span', { id: `voice-kind-${layer}` });
    const status = el('span', { id: `voice-status-${layer}`, className: 'voice-status' });
    status.setAttribute('role', 'status'); // wird beim Laden und Bereitwerden angesagt
    display.append(kind, status);
    caption.append(label, display);
    const select = el('select', { id: `voice-${layer}` });
    // nur für Vorleser: sichtbar steht "ohne Wirkung" über jedem ausgegrauten Knopf, sobald man ihn überfährt (timbre-panel.js); das Modul bleibt eine Reihe hoch
    const hint = el('p', { id: `voice-hint-${layer}`, className: 'hint visually-hidden', hidden: true });
    slot.append(caption, select, hint);
    createLcdSelect(select, { prevKey: 'ui.lcdPrev', nextKey: 'ui.lcdNext' });

    // Gruppen nach Art; eine Zeile je Stimme und Variante (Wert "id/variante"), Text = Variantenname
    const groups = {}, options = {};
    for (const k of KINDS) {
      const ids = Object.keys(VOICES[layer]).filter((id) => VOICES[layer][id].kind === k && offered(VOICES[layer][id])); // hidden: nicht in der Auswahl des Generators
      if (!ids.length) continue;
      groups[k] = el('optgroup');
      for (const id of ids) for (const variant of VOICES[layer][id].variants) groups[k].append((options[`${id}/${variant}`] = el('option', { value: `${id}/${variant}` })));
      select.append(groups[k]);
    }
    select.addEventListener('change', () => {
      const [id, variant] = select.value.split('/');
      send({ action: 'setVoice', layer, id, variant }, select);
    });
    rows[layer] = { label, kind, status, select, hint, groups, options, extra: new Set() };
  }

  // eine Zeile für eine Stimme, die die Auswahl nicht anbietet, in ihrer Gruppe (die Gruppe in der Folge der Arten, wenn sie fehlt)
  function addRow(r, layer, id, variant) {
    const kind = VOICES[layer][id].kind;
    if (!r.groups[kind]) {
      r.groups[kind] = el('optgroup');
      const later = KINDS.slice(KINDS.indexOf(kind) + 1).map((k) => r.groups[k]).find(Boolean);
      r.select.insertBefore(r.groups[kind], later ?? null);
    }
    const key = `${id}/${variant}`;
    r.groups[kind].append((r.options[key] = el('option', { value: key })));
    r.extra.add(key);
  }
  function removeRow(r, key) {
    const option = r.options[key], group = option.parentElement;
    option.remove();
    delete r.options[key];
    r.extra.delete(key);
    if (!group.children.length) {
      group.remove();
      for (const [kind, g] of Object.entries(r.groups)) if (g === group) delete r.groups[kind];
    }
  }

  return function renderVoices() {
    const voices = session.derived.voices;
    for (const layer of choosable) {
      const r = rows[layer], { id, variant } = voices[layer];
      // Die Stimme, die gilt, steht immer in der Auswahl: eine verborgene (Saitenmodell; auf der Hörprobe gewählt oder von einem Profil getragen) hat eine
      // Zeile, solange sie gilt, damit das Display sie zeigt und man eine andere wählen kann
      const key = `${id}/${variant}`;
      if (!r.options[key]) addRow(r, layer, id, variant);
      for (const other of r.extra) if (other !== key) removeRow(r, other);
      setText(r.label, t('ui.voice'));
      for (const [kind, group] of Object.entries(r.groups)) if (group.label !== t(`voice.kind.${kind}`)) group.label = t(`voice.kind.${kind}`);
      for (const [row, option] of Object.entries(r.options)) setText(option, t(`variant.${layer}.${row.replace('/', '.')}`));
      if (!holds(r.select) && r.select.value !== key) r.select.value = key;
      setAttr(r.select, 'title', r.options[r.select.value]?.textContent ?? ''); // lange Namen werden im Display gekürzt
      setText(r.kind, t(`voice.kindShort.${VOICES[layer][id].kind === 'sample' ? 'sample' : 'synth'}`));
      const load = voiceLoad(layer);
      setText(r.status, load ? t(`voice.status.${load}`) : '');
      // Hinweis, solange die Stimme Regler ihres Instruments nicht benutzt (sie sind im Modul ausgegraut)
      const unused = timbreHint && Object.keys(DEFAULT_TIMBRE[layer] ?? {}).some((field) => !session.derived.usesTimbreField[`${layer}.${field}`]);
      if (r.hint.hidden === unused) r.hint.hidden = !unused;
      setText(r.hint, unused ? t('ui.voiceHint') : '');
    }
  };
}
