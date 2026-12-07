// Liste mit Erklärung für eine LCD-Auswahl (createLcdSelect mit describe): ein Klick auf das Display, Enter, Leertaste, F4 oder Alt+Pfeil klappt sie auf,
// je Eintrag stehen Name, Erklärung und Zusatzzeile (oder, wo er nicht passt, der Grund). Das Select des Systems bleibt die Quelle: eine Wahl setzt
// seinen Wert und meldet `change` wie eine von Hand. Die Liste weiß nichts von dem, was sie zeigt: describe(option) gibt { text, extra, why } zurück.
// Der Fokus liegt in der offenen Liste (aria-activedescendant); sie ist ein popover, an der Hülle der Auswahl verankert (CSS: .lcd-list).
import { t } from './i18n/index.js';

let count = 0;

const div = (className, text) => Object.assign(document.createElement('div'), { className, textContent: text ?? '' });

export function attachLcdList(select, wrap, describe) {
  const id = `lcd-list-${++count}`;
  const list = div('lcd-list');
  Object.assign(list, { id, tabIndex: -1 });
  list.setAttribute('popover', 'auto'); // Esc und Klick daneben schließen; Wahl und Tab schließen wir selbst
  list.setAttribute('role', 'listbox');
  wrap.style.setProperty('anchor-name', `--${id}`);
  list.style.setProperty('position-anchor', `--${id}`);
  wrap.append(list);
  select.setAttribute('aria-haspopup', 'listbox');
  select.setAttribute('aria-controls', id);
  select.setAttribute('aria-expanded', 'false'); // hints.js zeigt an einem aufgeklappten Element keinen Hinweis

  let items = [];
  let active = 0;
  const isOpen = () => list.matches(':popover-open');

  // der Eintrag ganz im Bild (nur die Liste scrollt, nicht die Seite dahinter)
  const keep = (item) => {
    const a = item.getBoundingClientRect();
    const b = list.getBoundingClientRect();
    if (a.top < b.top) list.scrollTop += a.top - b.top;
    else if (a.bottom > b.bottom) list.scrollTop += a.bottom - b.bottom;
  };
  const setActive = (i) => {
    active = Math.max(0, Math.min(items.length - 1, i));
    items.forEach((item, k) => item.classList.toggle('active', k === active));
    list.setAttribute('aria-activedescendant', items[active].id);
    keep(items[active]);
  };

  function build() {
    const label = select.labels[0];
    if (label) { label.id ||= `${id}-label`; list.setAttribute('aria-labelledby', label.id); } // benannt wie die Auswahl, auch nach einem Sprachwechsel
    items = [...select.options].map((option, i) => {
      const { text, extra, why } = describe(option) ?? {};
      const item = div('lcd-list-option');
      item.id = `${id}-${i}`;
      item.setAttribute('role', 'option');
      item.setAttribute('aria-selected', String(i === select.selectedIndex));
      if (option.disabled) item.setAttribute('aria-disabled', 'true');
      // der Grund steht statt der Zusatzzeile
      const lines = [['name', option.textContent], ['text', text], why ? ['why', `${t('ui.whyPrefix')} ${why}`] : ['extra', extra]].filter(([, s]) => s);
      item.append(...lines.map(([kind, s]) => Object.assign(div(`lcd-list-${kind}`, s), { id: `${item.id}-${kind}` })));
      item.setAttribute('aria-labelledby', `${item.id}-name`);
      if (lines.length > 1) item.setAttribute('aria-describedby', lines.slice(1).map(([kind]) => `${item.id}-${kind}`).join(' '));
      return item;
    });
    list.replaceChildren(...items);
  }

  // ändern sich die Einträge oder ihre Sperren, während die Liste offen ist (Taktart, Akkordfarbe), zeigt sie den neuen Stand
  const observer = new MutationObserver(() => {
    if (select.disabled) { list.hidePopover(); return; }
    build();
    setActive(active);
  });

  function open() {
    if (select.disabled || !select.options.length || isOpen()) return;
    build();
    list.showPopover();
    observer.observe(select, { childList: true, subtree: true, attributes: true, attributeFilter: ['disabled'] });
    setActive(Math.max(0, select.selectedIndex));
    list.focus({ preventScroll: true });
  }
  const close = () => { if (isOpen()) list.hidePopover(); select.focus(); };
  function choose(i) {
    if (items[i].getAttribute('aria-disabled') === 'true') return; // erreichbar, um den Grund zu lesen, aber nicht wählbar
    close();
    if (select.selectedIndex === i) return;
    select.selectedIndex = i;
    select.dispatchEvent(new Event('change', { bubbles: true }));
  }

  // beforetoggle kommt gleichzeitig mit dem Öffnen und Schließen (auch bei Esc und Klick daneben), toggle erst später: hints.js liest aria-expanded gleich danach
  list.addEventListener('beforetoggle', (e) => select.setAttribute('aria-expanded', String(e.newState === 'open')));
  list.addEventListener('toggle', (e) => {
    if (e.newState === 'open') return;
    observer.disconnect();
    if (list.contains(document.activeElement) || document.activeElement === document.body) select.focus(); // ein Klick auf etwas anderes behält seinen Fokus
  });

  // Maus: das Select öffnet nicht sein eigenes Fenster, sondern diese Liste; war sie beim Druck offen, schließt der Klick auf das Display sie nur (das Schließen kam
  // vor dem Klick). Ein Klick ohne Maus (Vorleser, Skript) öffnet immer; ein Mausklick auf das Select hat immer seinen Druck dort, wasOpen ist also nie von früher.
  // Der Klick auf den Namen (label for) gibt nur den Fokus: ohne seine Standardaktion erreicht er das Select nicht
  let wasOpen = false;
  select.addEventListener('mousedown', (e) => {
    if (e.button !== 0) return;
    e.preventDefault();
    select.focus();
    wasOpen = isOpen();
  });
  select.addEventListener('click', (e) => { if (e.pointerType !== 'mouse' || !wasOpen) open(); });
  for (const label of select.labels) label.addEventListener('click', (e) => { e.preventDefault(); select.focus(); });
  // F4 und Alt+Pfeil öffnen unter Windows das Fenster des Systems: hier dieselbe Liste wie Enter
  select.addEventListener('keydown', (e) => {
    if (e.key === 'Enter' || e.key === ' ' || e.key === 'F4' || ((e.key === 'ArrowDown' || e.key === 'ArrowUp') && e.altKey)) { e.preventDefault(); open(); }
  });
  select.addEventListener('keyup', (e) => { if (e.key === ' ') e.preventDefault(); }); // sonst öffnet das Loslassen der Leertaste das Fenster des Systems

  list.addEventListener('keydown', (e) => {
    if (e.key === 'ArrowDown') setActive(active + 1);
    else if (e.key === 'ArrowUp') setActive(active - 1);
    else if (e.key === 'Home') setActive(0);
    else if (e.key === 'End') setActive(items.length - 1);
    else if ((e.key === 'Enter' || e.key === ' ') && !e.repeat) choose(active);
    else if (e.key === 'Escape' || e.key === 'Tab') { e.stopPropagation(); close(); } // Tab: der Fokus kehrt zur Auswahl zurück, die Liste schließt
    else return;
    e.preventDefault();
  });
  list.addEventListener('pointermove', (e) => {
    const i = items.indexOf(e.target.closest('.lcd-list-option'));
    if (i >= 0 && i !== active) setActive(i);
  });
  list.addEventListener('click', (e) => {
    const i = items.indexOf(e.target.closest('.lcd-list-option'));
    if (i >= 0) choose(i);
  });
}
