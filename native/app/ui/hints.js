// Hinweise der Seite: jedes Element mit data-i18n-hint (oder data-hint-text, der Text selbst) zeigt seinen Text in einem eigenen Kasten (#hint-tip), nach einer halben Sekunde
// beim Überfahren, sofort mit dem Tastaturfokus. Die Ereignisse hängen am Dokument, damit auch später entstandene Elemente einen Hinweis
// haben; render() rührt den Kasten nicht an, ein sichtbarer Hinweis bleibt also bei jedem Neuzeichnen stehen (solange das Element dasselbe bleibt).
// Ein Element, das aufgeklappt ist (aria-expanded), ein aufgeklapptes enthält oder dessen Name es ist (label), zeigt keinen.
// Ein Bedienelement ohne eigenen Hinweis zeigt mit dem Tastaturfokus den seines Namens, am Namen (ein label oder h4 bekommt nie den Fokus).
// Der Kasten steht über dem Element, mit data-hint-below darunter (über dem Einzähler sitzt „Los“); wo dort kein Platz ist, auf der anderen Seite.
// Ein Text mit Leerzeilen steht in Absätzen; ein Element in einem Behälter mit data-hint-beside zeigt ihn neben dem Behälter (rechts, sonst links), bis 21 rem breit.
import { t } from './i18n/index.js';

export const HINT_DELAY_MS = 500;

// Der Name mit Hinweis, der ein Bedienelement benennt: ein label mit Hinweis unter seinen labels, sonst der Name (aria-labelledby) der nächsten Gruppe, wenn er
// einen hat (die Chips der Folge). render() schreibt dem Benannten denselben Text als Beschreibung (app.js)
function hintedName(node) {
  const label = [...(node.labels ?? [])].find((l) => l.matches('[data-i18n-hint]'));
  if (label) return label;
  const id = node.closest?.('[role="group"][aria-labelledby], [role="radiogroup"][aria-labelledby]')?.getAttribute('aria-labelledby');
  const name = id && document.getElementById(id);
  return name?.matches('[data-i18n-hint]') ? name : null;
}
const GAP = 6; // Abstand zum Element und zum Fensterrand in px; der Rand des Kastens (CSS) überbrückt ihn, damit der Zeiger hinüberfahren kann
const MARGIN = 8;

export function initHints() {
  // popover="manual": liegt in der obersten Ebene, nach einem offenen Fenster der App gezeigt also über ihm, und schließt es nicht
  const tip = Object.assign(document.createElement('div'), { id: 'hint-tip' });
  tip.setAttribute('popover', 'manual');
  tip.setAttribute('role', 'tooltip');
  document.body.append(tip);

  let timer = 0;
  let target = null; // das Element, dessen Hinweis steht oder gleich kommt
  let byMouse = false; // die letzte Eingabe war die Maus: ein Fokus davon öffnet keinen Hinweis sofort
  // ändert oder verliert das Element seinen Hinweis (die Folge wird von Hand geändert oder bekommt wieder eine Zahl), während der Kasten steht oder
  // gleich kommt, gilt der Text nicht mehr: weg damit, bis der Zeiger neu darüber fährt
  const changed = new MutationObserver(() => hide());
  // wird das Element verborgen, während der Kasten steht (es hat dann keine Größe mehr), geht er mit; sonst stünde er an der Stelle eines Elements, das es nicht gibt
  const gone = new ResizeObserver(() => { if (target && !target.getClientRects().length) hide(); });

  const hide = () => {
    clearTimeout(timer);
    changed.disconnect();
    gone.disconnect();
    target = null;
    if (tip.matches(':popover-open')) tip.hidePopover();
  };
  // eine Auswahl mit offener Liste erklärt sich selbst: der Hinweis an ihr, an ihrem Feld und an ihrem Namen (label.control) bleibt weg
  const expanded = (el) => el.matches('[aria-expanded="true"]') || el.querySelector('[aria-expanded="true"]') || el.control?.matches('[aria-expanded="true"]');
  const show = (el) => {
    hide();
    const key = el.dataset.i18nHint;
    // data-hint-text: ein Text statt eines Schlüssels (die ganze Zahl an #play-code, wenn die Kopfleiste sie kürzt)
    const text = el.dataset.hintText ?? (key && el.isConnected && t(key));
    if (!text || text === key) return; // ohne Text liefert t() den Schlüssel: dann kein Hinweis
    if (expanded(el) || !el.getClientRects().length) return; // verborgen, während der Hinweis wartete: kein Kasten in der Ecke des Fensters
    target = el;
    changed.observe(el, { attributes: true, attributeFilter: ['data-i18n-hint', 'data-hint-text'] });
    gone.observe(el);
    // eine Leerzeile im Text trennt Absätze; ein Element in einem Behälter mit data-hint-beside (die Liste der Akkordauswahl) lässt seine Zeilen frei: der Kasten steht neben
    // dem Behälter, rechts, sonst links, und ist dort breiter
    const box = el.closest('[data-hint-beside]');
    tip.replaceChildren(...(text.includes('\n\n') ? text.split('\n\n').map((p) => Object.assign(document.createElement('p'), { textContent: p })) : [text]));
    tip.classList.toggle('beside', Boolean(box));
    tip.style.left = tip.style.top = '0'; // der Umbruch hängt von der Breite bis zum rechten Rand ab, nicht vom Platz des letzten Hinweises
    tip.showPopover();
    const r = el.getBoundingClientRect();
    const w = tip.offsetWidth;
    const h = tip.offsetHeight;
    const b = box?.getBoundingClientRect();
    const above = r.top - h - GAP, below = r.bottom + GAP;
    const down = el.hasAttribute('data-hint-below') ? below + h <= innerHeight - MARGIN : above < MARGIN;
    const side = !b ? null : b.right + GAP + w <= innerWidth - MARGIN ? b.right + GAP : b.left - GAP - w >= MARGIN ? b.left - GAP - w : null;
    tip.style.left = `${side ?? Math.max(MARGIN, Math.min(innerWidth - w - MARGIN, r.left))}px`;
    tip.style.top = `${side !== null ? Math.max(MARGIN, Math.min(innerHeight - h - MARGIN, r.top)) : down ? below : above}px`;
  };
  const hinted = (node) => node.closest?.('[data-i18n-hint], [data-hint-text]'); // das nächste Element mit einem der Attribute entscheidet

  document.addEventListener('pointerover', (e) => {
    if (tip.contains(e.target)) return; // auf dem Hinweis selbst: bleibt
    const el = hinted(e.target);
    if (el === target) return;
    hide();
    if (el) { target = el; timer = setTimeout(show, HINT_DELAY_MS, el); }
  });
  document.documentElement.addEventListener('pointerleave', hide);
  document.addEventListener('pointerdown', () => { byMouse = true; hide(); }, true);
  document.addEventListener('keydown', () => { byMouse = false; hide(); }, true); // jeder Druck nimmt ihn weg (auch Enter, das eine Liste öffnet); Tab zeigt dann den nächsten
  // der Hinweis folgt dem Element nicht: scrollt das Element mit (oder die Seite), geht er weg; ein Bereich daneben ändert nichts
  document.addEventListener('scroll', (e) => { if (tip.matches(':popover-open') && (e.target === document || e.target.contains(target))) hide(); }, true);
  document.addEventListener('focusin', (e) => {
    const el = hinted(e.target) ?? hintedName(e.target); // ohne eigenen Hinweis der seines Namens, gezeigt am Namen
    if (!el || byMouse || !e.target.matches(':focus-visible')) return;
    // im nächsten Bild: der Fokus scrollt das Element erst danach ins Bild, der Kasten stünde sonst am alten Platz und das Scrollen schlösse ihn
    hide();
    target = el;
    requestAnimationFrame(() => target === el && show(el));
  });
  document.addEventListener('focusout', hide);
}
