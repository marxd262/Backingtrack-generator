// "Weiterwürfeln" (native/PROTOKOLL.md Abschnitt 7) im Modul „Tonart“: die Taste mit ihrem Fenster (an oder aus, was neu wird, welche Stile vorkommen), der Weg zurück
// zum vorigen Song und die Zeile, die in den letzten Takten sagt, was kommt. Was gewürfelt wird, gehört der Sitzung, wann, der Hülle.
import { t } from './i18n/index.js';
import { session, send, on } from './session.js';
import { $, setText, setAttr, pressed } from './dom.js';
import { step } from './undo.js';

const PARTS = ['style', 'progression', 'key', 'tempo', 'instruments'];
const UNSET = { on: false, keep: [], without: [] }; // state().rollOn fehlt, bis jemand etwas einstellt; die Listen nennen, was draußen bleibt

export function initRollOn() {
  const settings = () => session.state.rollOn ?? UNSET;
  const chips = (group, ids, field) => ids.map((id) => {
    const button = Object.assign(document.createElement('button'), { type: 'button', className: 'chip' });
    button.addEventListener('click', () => send({ action: 'toggleRollOn', [field]: id }));
    group.append(button);
    return { id, button };
  });
  const styles = session.tables.STYLE_PRESETS.map((p) => p.id);
  const parts = chips($('roll-parts'), PARTS, 'part'), pot = chips($('roll-styles'), styles, 'style');
  $('roll-switch').addEventListener('click', () => send({ action: 'setRollOn', on: !settings().on }));
  $('roll-all').addEventListener('click', () => send({ action: 'setRollOn', without: [] }));
  $('roll-none').addEventListener('click', () => send({ action: 'setRollOn', without: styles }));
  $('roll-back').addEventListener('click', () => step('rollBack'));

  let next = null; // was die Hülle für den nächsten Song ansagt: { style, root, scale, bpm }, sonst null
  const renderNext = () => setText($('roll-next'), next ? t('ui.rollNext', { style: t(`style.${next.style}`), key: t('ui.keyScale', { root: next.root, scale: t(`scale.${next.scale}`) }), bpm: next.bpm }) : '');
  on('next', (m) => { next = JSON.parse(m.json); renderNext(); });

  return function renderRollOn() {
    const { on: active, keep, without } = settings();
    $('roll-led').classList.toggle('sound', active);
    setAttr($('roll-btn'), 'aria-label', `${t('ui.rollOn')}: ${t(active ? 'ui.on' : 'ui.off')}`);
    pressed($('roll-switch'), active);
    for (const { id, button } of parts) { setText(button, t(`rollOn.${id}`)); pressed(button, !keep.includes(id)); }
    for (const { id, button } of pot) {
      setText(button, t(`style.${id}`));
      pressed(button, !without.includes(id));
      button.classList.toggle('inert', keep.includes('style')); // der Stil bleibt: der Topf wirkt nicht
    }
    const back = Boolean(session.state.canRollBack);
    if ($('roll-back').disabled === back) $('roll-back').disabled = !back;
    renderNext();
  };
}
