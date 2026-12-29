// Amp je Schicht im Instrument-Modul (Akkorde, Lead, Bass; tables().AMPS): oben links im Modul eine kleine Anzeige („Amp Drive“), die ein
// Fenster öffnet (Popover, wie das der Profile): ein Wähler (Aus oder ein Preset der Art der Schicht) und kleine Knöpfe Gain (wie stark der Amp
// anzerrt; die Mitte ist der Startwert des Presets, die Lautstärke bleibt), Bass, Mitten und Höhen (der EQ hinter dem Amp, je ±12 dB; Höhen
// ist das Feld `tone` von früher), beim Bass dazu Mix (Anteil des Amps neben dem trockenen Bass). Mit einem NAM-Profil starten Gain und Höhen
// manchmal tiefer (`start` der Schicht), der Doppelklick führt dorthin zurück. So bleibt jedes Modul so hoch wie die
// anderen. Gesperrt, solange die Stimme keine ist, auf der ein Amp spielt (tables().AMP_VOICES: Orgel, Synths). Die Wahl ist die Aktion setAmp
// oder setAmpKnob; den Klang gibt die Hülle dem Player mit tuning() (amp/<Schicht>).
// Bei den Akkorden steht hier auch der Schalter „Rhythmusgitarre“ (setAmpDouble): einmal, oder zweimal, links und rechts.
// Dazu NAM-Profile (derived().nam): im Wähler unter den Presets, geladen mit „NAM-Datei laden …“, durch Ablegen einer .nam-Datei auf das Fenster
// oder mit „Bei TONE3000 suchen“ (die Hülle öffnet die Auswahl von TONE3000 und schickt das Modell als Ereignis tone3000; beim ersten Mal vorher
// die Partnerschaftsseite #t3k-splash), gewählt mit setAmpNam, entfernt mit removeNam. Ein A2-Modell spielt wahlweise in voller Größe
// (setAmpQuality). Ein Profil von TONE3000 zeigt Bild, Titel, Art, Ersteller und Lizenz und das T3K-Zeichen, auch an der Anzeige im Modul
// (Vorgaben von TONE3000, docs/superpowers/specs/2026-12-18-pegel-und-nam-design.md). Fehlt ein gewähltes (derived().ampMissing), sagt es das
// Fenster; dann spielt der Preset.
import { t, getLanguage } from './i18n/index.js';
import { session, send, holds, post, on } from './session.js';
import { namAsk } from './nam-library.js';
import { setAttr, setText } from './dom.js';
import { createKnob } from './knob.js';
import { createLcdSelect } from './lcd-select.js';

const el = (tag, props = {}) => Object.assign(document.createElement(tag), props);
const setFlag = (node, name, on) => { if (node[name] !== on) node[name] = on; }; // nur bei Änderung: jedes Setzen wäre eine Änderung im DOM
const T3K = 'assets/tone3000/t3k.svg', TONE3000 = 'assets/tone3000/tone3000.svg'; // die offiziellen Dateien von TONE3000, unverändert
const SPLASH_SEEN = 'btg.t3kSplashSeen'; // die Partnerschaftsseite kam schon einmal: erst danach steht das kurze T3K-Zeichen am Knopf
// der Merker im Speicher der Seite; wirft der Speicher (gesperrt), gilt die Seite als nicht gesehen und das Merken als nicht geschehen
const seenSplash = () => { try { return Boolean(localStorage.getItem(SPLASH_SEEN)); } catch { return false; } };
const markSplash = () => { try { localStorage.setItem(SPLASH_SEEN, '1'); } catch { /* ohne Speicher kommt sie beim nächsten Mal wieder */ } };
const LICENSES = { t3k: 'T3K', 'cc-by': 'CC BY', 'cc-by-sa': 'CC BY-SA', 'cc-by-nc': 'CC BY-NC', 'cc-by-nc-sa': 'CC BY-NC-SA', 'cc-by-nd': 'CC BY-ND', 'cc-by-nc-nd': 'CC BY-NC-ND', cco: 'CC0' };

/** Die Suche bei TONE3000 für eine Schicht ({ layer }) oder eine Gruppe der Sammlung ({ group }, der Manager); beim ersten Mal vorher die
 *  Partnerschaftsseite. initAmps setzt sie. */
export let findOnTone3000 = () => {};

export function initAmps() {
  const { AMPS, AMP_VOICES } = session.tables;
  const rows = {};
  // die Partnerschaftsseite: einmal, vor der ersten Suche (Vorgabe von TONE3000: erst das volle Logo, dann das kurze Zeichen)
  const splash = el('dialog', { id: 't3k-splash', className: 't3k-splash' });
  const splashLogo = el('img', { src: TONE3000, alt: 'TONE3000', className: 't3k-splash-logo' });
  const splashTitle = el('h2', { id: 't3k-splash-title' }), splashText = el('p'), splashGo = el('button', { type: 'button', className: 't3k-go' });
  const splashWhat = el('a', { href: 'https://www.tone3000.com', target: '_blank', rel: 'noopener' }), splashClose = el('button', { type: 'button', className: 'chip t3k-close' });
  splash.setAttribute('aria-labelledby', splashTitle.id);
  splash.append(splashLogo, splashTitle, splashText, splashGo, splashWhat, splashClose);
  document.body.append(splash);
  let splashFor = null; // { layer } oder { group }
  const find = (target) => {
    if (target.layer) {
      rows[target.layer].error = null;
      rows[target.layer].waiting = true;
      renderNote(target.layer);
    }
    post('tone3000', target);
  };
  // onCancel: wer fragte, hört es, wenn die Partnerschaftsseite ohne „weiter“ zugeht (Schließen, Escape): eine Karte wartet dann nicht mehr
  let splashCancel = null;
  findOnTone3000 = (target, onCancel = null) => {
    if (seenSplash()) return find(target);
    splashFor = target;
    splashCancel = onCancel;
    splash.showModal();
  };
  splashGo.addEventListener('click', () => { markSplash(); splashCancel = null; splash.close(); if (splashFor) find(splashFor); });
  splashClose.addEventListener('click', () => splash.close());
  splash.addEventListener('close', () => { const cancel = splashCancel; splashCancel = null; cancel?.(); });
  // das Ergebnis der Suche: das Modell in die Sammlung (die Hülle legt es ab und wählt es für die Schicht), mit seiner Herkunft; ein Ton, den die
  // Sammlung schon hat, kommt ohne Text und wird nur gewählt. Ohne Schicht (aus dem Manager) kümmert sich der Manager.
  on('tone3000', async (r) => {
    const row = rows[r?.layer];
    if (!row) return;
    row.waiting = false;
    if (r.ok && r.existing) {
      row.error = null;
      send({ action: 'setAmpNam', layer: r.layer, id: r.existing }, row.select);
    } else if (r.ok) {
      const answer = await namAsk('namAdd', { text: r.text, name: r.name, group: r.group ?? '', layer: r.layer, origin: r.origin, tagNames: r.tags ?? [] });
      row.error = answer.error ? 'amp.nam.bad' : null;
    } else row.error = r.reason === 'canceled' || r.reason === 'busy' ? null : r.reason === 'noModel' ? 'amp.t3k.noModel' : 'amp.t3k.network'; // busy: das offene Fenster des Managers kommt nach vorn
    renderNote(r.layer);
  });

  for (const [layer, presets] of Object.entries(AMPS)) {
    const module = document.querySelector(`.instrument[data-layer="${layer}"]`);
    const chip = el('button', { type: 'button', className: 'lcd alt amp-chip', id: `amp-chip-${layer}` });
    const chipMark = el('img', { src: T3K, alt: 'TONE3000', className: 'amp-t3k-mark', hidden: true });
    const chipName = el('span', { className: 'amp-chip-name' });
    chip.append(chipMark, chipName);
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
    const namGroups = []; // je Gruppe der Sammlung ein Abschnitt unter den Presets (renderAmps baut sie)
    select.addEventListener('change', () => send(select.value.startsWith('nam:')
      ? { action: 'setAmpNam', layer, id: select.value.slice(4) }
      : { action: 'setAmp', layer, preset: select.value }, select));
    // ein Profil von TONE3000: Bild, Titel, Art und Format, Ersteller, Lizenz, Link, T3K-Zeichen
    const card = el('div', { className: 'amp-t3k-card', hidden: true });
    const cardImage = el('img', { className: 'amp-t3k-image', alt: '' }), cardText = el('div', { className: 'amp-t3k-text' });
    const cardTitle = el('p', { className: 'amp-t3k-title' }), cardGear = el('p'), cardBy = el('p'), cardLicense = el('p');
    const cardLink = el('a', { target: '_blank', rel: 'noopener' });
    cardText.append(cardTitle, cardGear, cardBy, cardLicense, cardLink);
    card.append(cardImage, cardText, el('img', { src: T3K, alt: 'TONE3000', className: 'amp-t3k-mark' }));
    const knobs = el('div', { className: 'amp-knobs' });
    // die Größe eines A2-Modells: Lite (Standard) oder Full
    const quality = el('div', { className: 'amp-quality', hidden: true });
    const qualityTitle = el('span', { className: 'lbl', id: `amp-${layer}-quality-title` });
    const qualitySwitch = el('div', { className: 'tri-switch tri-two', role: 'radiogroup' });
    qualitySwitch.setAttribute('aria-labelledby', qualityTitle.id);
    qualitySwitch.dataset.i18nHint = 'hint.ampQuality';
    const qualityInputs = {};
    for (const size of ['lite', 'full']) {
      const input = el('input', { type: 'radio', name: `amp-${layer}-quality`, value: size });
      const text = el('span');
      text.dataset.i18n = `amp.quality.${size}`;
      const wrap = el('label');
      wrap.append(input, text);
      qualitySwitch.append(wrap);
      input.addEventListener('change', () => send({ action: 'setAmpQuality', layer, full: size === 'full' }, input));
      qualityInputs[size] = input;
    }
    quality.append(qualityTitle, qualitySwitch);
    // die Rhythmusgitarre einmal oder zweimal, links und rechts: nur bei den Akkorden, sichtbar bei einer Gitarre (derived().usesJob.chords)
    const double = layer === 'chords' ? el('div', { className: 'amp-double', hidden: true }) : null;
    const doubleInputs = {};
    if (double) {
      const doubleTitle = el('span', { className: 'lbl', id: 'amp-chords-double-title' });
      doubleTitle.dataset.i18n = 'amp.double';
      const doubleSwitch = el('div', { className: 'tri-switch tri-two', role: 'radiogroup' });
      doubleSwitch.setAttribute('aria-labelledby', doubleTitle.id);
      doubleSwitch.dataset.i18nHint = 'hint.ampDouble';
      for (const count of ['one', 'two']) {
        const input = el('input', { type: 'radio', name: 'amp-chords-double', value: count });
        const text = el('span');
        text.dataset.i18n = `amp.double.${count}`;
        const wrap = el('label');
        wrap.append(input, text);
        doubleSwitch.append(wrap);
        input.addEventListener('change', () => send({ action: 'setAmpDouble', layer, double: count === 'two' }, input));
        doubleInputs[count] = input;
      }
      double.append(doubleTitle, doubleSwitch);
    }
    // NAM: Herkunft des gewählten Profils, Suchen bei TONE3000, Laden aus einer Datei, der Manager, Meldungen
    const nam = el('div', { className: 'amp-nam' });
    const about = el('p', { className: 'amp-nam-about' });
    const autoMark = el('p', { className: 'amp-auto', hidden: true }); // vom Stil gewählt (die automatische Wahl)
    const findButton = el('button', { type: 'button', className: 'chip amp-t3k-find', id: `amp-${layer}-t3k` });
    const findMark = el('img', { src: T3K, alt: '', className: 'amp-t3k-mark', hidden: true });
    const findText = el('span');
    findButton.append(findMark, findText);
    const file = el('input', { type: 'file', accept: '.nam', className: 'amp-nam-file', id: `amp-${layer}-file` });
    const load = el('label', { htmlFor: file.id, className: 'chip amp-nam-load' });
    const manage = el('button', { type: 'button', className: 'chip amp-nam-manage', id: `amp-${layer}-manage` });
    manage.addEventListener('click', () => { pop.hidePopover(); document.dispatchEvent(new CustomEvent('nam-manage')); }); // der Manager (nam-manager.js)
    const note = el('p', { className: 'amp-nam-note', role: 'status' });
    nam.append(about, autoMark, findButton, load, file, manage, note);
    pop.append(title, label, select, card, knobs, quality, ...(double ? [double] : []), nam);
    // eine Datei in die Sammlung, oben ohne Gruppe; die Hülle wählt sie für die Schicht (eine mit gleichem Inhalt, die schon da ist, wird nur gewählt)
    const take = async (f) => {
      if (!f) return;
      const text = await f.text();
      const answer = await namAsk('namAdd', { text, name: f.name.replace(/\.nam$/i, '').slice(0, 200) || 'NAM', group: '', layer });
      rows[layer].error = answer.error ? 'amp.nam.bad' : answer.added?.existed ? ['amp.nam.existed', { name: answer.added.name }] : null;
      renderNote(layer);
    };
    const forget = () => { rows[layer].error = null; };
    select.addEventListener('change', forget);
    file.addEventListener('change', () => { take(file.files[0]); file.value = ''; });
    pop.addEventListener('toggle', (e) => { if (e.newState === 'open') namAsk('namList'); }); // was im Explorer geschah, zeigt das Fenster beim Öffnen
    pop.addEventListener('dragover', (e) => { if (!select.disabled) e.preventDefault(); });
    pop.addEventListener('drop', (e) => { e.preventDefault(); if (!select.disabled) take(e.dataTransfer.files[0]); });
    findButton.addEventListener('click', () => findOnTone3000({ layer }));
    createLcdSelect(select, { prevKey: 'ui.lcdPrev', nextKey: 'ui.lcdNext' });
    select.parentElement.classList.add('alt'); // zweite Anzeigefarbe wie die Aufgabe: der Amp ist nicht die Stimme
    const cells = {};
    for (const knob of layer === 'bass' ? ['gain', 'bass', 'mid', 'tone', 'mix'] : ['gain', 'bass', 'mid', 'tone']) {
      const cell = el('div', { className: 'knob-cell' });
      const input = el('input', { type: 'range', id: `amp-${layer}-${knob}`, min: '0', max: '100', step: '1' });
      const name = el('label', { htmlFor: input.id, className: 'lbl' });
      name.dataset.i18n = `amp.knob.${knob}`;
      cell.append(input, name);
      knobs.append(cell);
      createKnob(input, { origin: knob === 'mix' ? 'start' : 'center', size: 's', resetValue: () => Math.round((session.state.amps?.[layer]?.start?.[knob] ?? 0.5) * 100) });
      input.addEventListener('input', () => {
        send({ action: 'setAmpKnob', layer, knob, value: Number(input.value) }, input);
        show(layer);
      });
      cells[knob] = { cell, input };
    }
    rows[layer] = { chip, chipMark, chipName, title, label, select, options, cells, namGroups, manage, about, autoMark, findButton, findMark, findText, load, note, error: null, waiting: false, namKey: '',
      card, cardImage, cardTitle, cardGear, cardBy, cardLicense, cardLink, quality, qualityTitle, qualityInputs, double, doubleInputs };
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

  // die Meldung unter dem Laden: eine offene Suche, ein abgelehntes Laden, sonst ein fehlendes Profil
  function renderNote(layer) {
    const r = rows[layer], missing = session.derived.ampMissing?.[layer];
    const id = session.state.amps?.[layer]?.preset ?? 'off', name = missing?.name ?? missing?.id;
    setText(r.note, r.waiting ? t('amp.t3k.open') : r.error ? t(...[r.error].flat()) : !missing ? '' : id === 'off' ? t('amp.nam.missingOff', { name }) : t('amp.nam.missing', { name, preset: t(`amp.preset.${id}`) }));
  }

  return function renderAmps() {
    const voices = session.derived.voices;
    const seen = seenSplash();
    setText(splashTitle, t('t3k.splash.title'));
    setText(splashText, t('t3k.splash.text'));
    setText(splashGo, t('t3k.splash.go'));
    setText(splashWhat, t('t3k.splash.what'));
    setText(splashClose, t('t3k.splash.close'));
    for (const [layer, r] of Object.entries(rows)) {
      setText(r.label, t('amp.label'));
      setText(r.title, `${t(`layer.${layer}`)} · ${t('amp.label')}`);
      for (const [id, option] of Object.entries(r.options)) setText(option, t(`amp.preset.${id}`));
      // die spielbaren NAM-Profile der Sammlung, für jede Schicht, je Gruppe ein Abschnitt in der Folge der Hülle („Ohne Gruppe“ zuerst); gleicher
      // Inhalt (eine id) nur einmal, der erste; neu gebaut, wenn sich die Liste oder die Sprache ändert
      const entries = [];
      for (const e of session.derived.nam ?? []) if (e.playable && !entries.some((x) => x.id === e.id)) entries.push(e);
      const key = JSON.stringify([getLanguage(), entries.map((e) => [e.id, e.name, e.group])]);
      if (r.namKey !== key) {
        r.namKey = key;
        const keep = r.select.value;
        for (const g of r.namGroups) g.remove();
        r.namGroups.length = 0;
        for (const e of entries) {
          let g = r.namGroups.find((x) => x.dataset.group === e.group);
          if (!g) {
            g = el('optgroup', { label: e.group || t('amp.nam.ungrouped') });
            g.dataset.group = e.group;
            r.namGroups.push(g);
            r.select.append(g);
          }
          g.append(el('option', { value: `nam:${e.id}`, textContent: e.name }));
        }
        if ([...r.select.options].some((o) => o.value === keep)) r.select.value = keep;
      }
      setText(r.manage, t('amp.nam.manage'));
      const v = voices[layer], plays = AMP_VOICES[layer].includes(`${layer}/${v.id}/${v.variant}`);
      const amp = session.state.amps?.[layer];
      const chosen = amp?.nam && entries.find((e) => e.id === amp.nam);
      const value = chosen ? `nam:${amp.nam}` : amp?.preset;
      if (!holds(r.select) && amp && r.select.value !== value) r.select.value = value;
      setFlag(r.select, 'disabled', !plays);
      setFlag(r.chip, 'disabled', !plays);
      setFlag(r.chip, 'hidden', v.id === 'modeld'); // der Synth nach Model D hat an dieser Stelle seine eigene Anzeige (synth-panel.js)
      const off = !plays || r.select.value === 'off';
      for (const { input } of Object.values(r.cells)) setFlag(input, 'disabled', off);
      // die Anzeige im Modul: der Name, bei einem Profil von TONE3000 mit dem T3K-Zeichen
      const fromT3k = chosen?.origin?.source === 'tone3000';
      setText(r.chipName, plays ? t('amp.chip', { name: chosen ? chosen.name : t(`amp.preset.${r.select.value}`) }) : t('amp.chipNone'));
      setFlag(r.chipMark, 'hidden', !(plays && fromT3k));
      // der Kasten eines Profils von TONE3000
      setFlag(r.card, 'hidden', !fromT3k);
      if (fromT3k) {
        const o = chosen.origin;
        if (o.image && r.cardImage.getAttribute('src') !== o.image) r.cardImage.src = o.image;
        setFlag(r.cardImage, 'hidden', !o.image);
        setText(r.cardTitle, o.title || chosen.name);
        setText(r.cardGear, `${t(`amp.t3k.gear.${o.gear}`) === `amp.t3k.gear.${o.gear}` ? (o.gear ?? '') : t(`amp.t3k.gear.${o.gear}`)} · NAM`);
        setText(r.cardBy, o.creator ? t('amp.t3k.by', { name: o.creator }) : '');
        setText(r.cardLicense, o.license ? t('amp.t3k.license', { license: LICENSES[o.license] ?? o.license }) : '');
        setText(r.cardLink, t('amp.t3k.link'));
        if (o.url && r.cardLink.getAttribute('href') !== o.url) r.cardLink.href = o.url;
      }
      // die Größe: nur bei einem A2-Modell (eines, das zwei Größen enthält)
      const slim = chosen?.arch === 'SlimmableContainer';
      setFlag(r.quality, 'hidden', !slim);
      setText(r.qualityTitle, t('amp.quality'));
      for (const [size, input] of Object.entries(r.qualityInputs)) {
        // die wirksame Größe: die eigene der Schicht, sonst der Standard der Einstellungen (Manager)
        const full = typeof amp?.full === 'boolean' ? amp.full : session.derived.namSettings?.quality === 'full';
        if (!holds(input)) setFlag(input, 'checked', (size === 'full') === full);
        setFlag(input, 'disabled', !plays);
      }
      if (r.double) {
        setFlag(r.double, 'hidden', !session.derived.usesJob.chords);
        for (const [count, input] of Object.entries(r.doubleInputs)) if (!holds(input)) setFlag(input, 'checked', (count === 'two') === (amp?.double === true));
      }
      setText(r.about, chosen ? (fromT3k ? t('amp.t3k.about') : t('amp.nam.about', { arch: chosen.arch || 'NAM' })) : '');
      r.about.hidden = !chosen;
      setText(r.autoMark, t('amp.auto'));
      setFlag(r.autoMark, 'hidden', !(chosen && amp?.auto));
      setText(r.findText, t('amp.t3k.find'));
      setFlag(r.findMark, 'hidden', !seen);
      setFlag(r.findButton, 'disabled', !plays);
      setText(r.load, t('amp.nam.load'));
      r.load.toggleAttribute('aria-disabled', !plays);
      renderNote(layer);
      setAttr(r.chip, 'title', plays ? t('amp.chipHint') : t('amp.notForVoice'));
      show(layer);
    }
  };
}
