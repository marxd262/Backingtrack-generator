// Aufgabe (Job) je Schicht: ein LCD-Select pro Schicht, die Aufgaben hat (tables().jobsFor), ohne Wissen über einzelne Schichten. Sie steht
// im Platz #job-slot-<Schicht>, wenn die Seite einen hat (die Griffe der Akkordspur: im Modul „Folge“ neben der Akkordfarbe; die Beschriftung
// in seine .lbl-row), sonst im Instrument-Modul (Rack; bei Bass und Pad klein unter den Knöpfen, app.css). Die Wahl ist die Aktion setJob; was die Auswahl zeigt, gibt derived().jobs, ob sie zu
// sehen ist derived().usesJob (die Griffe nur mit einer Gitarre). Gibt es den Text hint.job.<Schicht>, erklärt er die Auswahl beim Überfahren.
import { t } from './i18n/index.js';
import { session, send, holds } from './session.js';
import { setText } from './dom.js';
import { createLcdSelect } from './lcd-select.js';

const el = (tag, props = {}) => Object.assign(document.createElement(tag), props);

export function initJobs() {
  const rows = {};
  const { LAYER_IDS, jobsFor } = session.tables;
  for (const layer of LAYER_IDS.filter((id) => jobsFor[id].length)) {
    const label = el('label', { htmlFor: `job-${layer}`, className: 'lbl' });
    const select = el('select', { id: `job-${layer}` });
    const options = {};
    for (const job of jobsFor[layer]) select.append((options[job] = el('option', { value: job })));
    select.addEventListener('change', () => send({ action: 'setJob', layer, job: select.value }, select));
    if (t(`hint.job.${layer}`) !== `hint.job.${layer}`) label.dataset.i18nHint = `hint.job.${layer}`;
    const slot = document.getElementById(`job-slot-${layer}`) ?? document.querySelector(`.instrument[data-layer="${layer}"] .inst-job`);
    (slot.querySelector('.lbl-row') ?? slot).append(label);
    slot.append(select);
    createLcdSelect(select, { prevKey: 'ui.lcdPrev', nextKey: 'ui.lcdNext' });
    select.parentElement.classList.add('alt'); // zweite Anzeigefarbe: die Aufgabe ist nicht die Stimme
    rows[layer] = { slot, label, select, options };
  }

  return function renderJobs() {
    const jobs = session.derived.jobs;
    for (const [layer, r] of Object.entries(rows)) {
      const shown = session.derived.usesJob[layer];
      if (r.slot.hidden === shown) r.slot.hidden = !shown;
      setText(r.label, t(`ui.job.${layer}`));
      for (const [job, option] of Object.entries(r.options)) setText(option, t(`job.${layer}.${job}`));
      if (!holds(r.select) && r.select.value !== jobs[layer]) r.select.value = jobs[layer];
    }
  };
}
