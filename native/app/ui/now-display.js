// Das Panel „Folge“ oben rechts (Spielseite, auch im Fokus): das Display mit dem klingenden und dem nächsten Akkord und dem Balken bis zum Wechsel, darunter
// die ganze Folge als Takte; bei mehr als einer Folge oben im Display der Buchstabe der klingenden und, kurz vor einem Wechsel, der der kommenden („▸ B“).
// Alles kommt aus session.position: Namen und Rollen aus name, nextName und progressions[playing] (die klingende Folge), upcoming, der Balken aus span (von welchem bis
// zu welchem Schlag der klingende Akkord liegt, im Maß von position().beat, das mit den Schlägen der Engine über die Durchläufe weiterzählt) und der
// Abspielstelle. Im Stand steht gedämpft der Akkord am Cursor da (die Shell gibt dann position(cursor)), der Balken ist leer.
import { t } from './i18n/index.js';
import { session, beatsNow } from './session.js';
import { $, setText, setAttr, setChord } from './dom.js';
import { letterOf } from './progression-code.js';

const calm = matchMedia('(prefers-reduced-motion: reduce)'); // bei jedem Bild gelesen: eine geänderte Einstellung gilt sofort

// current(): spielt die Wiedergabe im ersten Takt (nicht im Vorlauf)
export function initNowDisplay({ current }) {
  const lcd = $('now-lcd'), bar = $('now-bar'), row = $('now-bars');
  let fill = ''; // der Balken, wie er zuletzt geschrieben wurde: gleiche Werte rühren das DOM nicht an
  let followed = -1; // der Takt, zu dem die Takte zuletzt gescrollt haben

  // Der Balken: wie weit der klingende Akkord seiner Spanne ist, von 0 (er beginnt) bis 1 (der nächste setzt ein). Zwischen zwei Meldungen läuft er
  // mit beats weiter (tuning.js ruft es je Bild); mit weniger Bewegung nur je Schlag. Kurz vor dem Wechsel kann beats schon die Grenze erreicht haben,
  // ehe die neue Spanne da ist: dann bleibt er voll.
  function tick(beats) {
    const { span, beat } = session.position;
    let f = 0;
    if (current() && span) f = Math.min(1, Math.max(0, ((calm.matches ? beat : beats) - span.from) / (span.to - span.from)));
    const text = `scaleX(${f.toFixed(4)})`;
    if (text === fill) return;
    fill = text;
    bar.style.transform = text;
  }

  function render() {
    const { name, nextName, progressions, playing, upcoming, index } = session.position;
    const progression = progressions[playing]; // die Takte der klingenden Folge
    const live = current();
    if (lcd.hasAttribute('data-idle') === live) lcd.toggleAttribute('data-idle', !live); // gedämpft im Stand
    setText($('play-now'), name);
    setText($('play-next'), nextName ?? '');
    // die Buchstaben nur bei mehr als einer Folge; „▸ B“ ist der Text, die Farbe allein sagte es nicht (der Name des Displays für Vorleser bleibt ui.nowNext)
    const many = progressions.length > 1;
    setText($('now-letter'), many ? letterOf(playing) : '');
    setText($('next-letter'), many && Number.isInteger(upcoming) ? `▸ ${letterOf(upcoming)}` : '');
    setAttr(lcd, 'aria-label', nextName ? t('ui.nowNext', { now: name, next: nextName }) : t('ui.nowOnly', { now: name }));
    // Stufe der Schrift nach dem längeren Namen (app.css: die Breite beider Namen bleibt unter einem Drittel des Displays)
    const chars = String(Math.min(7, Math.max(3, name.length, (nextName ?? '').length)));
    if (lcd.style.getPropertyValue('--chars') !== chars) lcd.style.setProperty('--chars', chars);

    // die Folge als Takte, nur Anzeige: Rollen-Klassen wie im Modul Folge; wechselt der spielende Takt, kommt sein Feld in den Blick der Takte
    // (nicht der Seite: scrollIntoView ließe auch sie wandern)
    while (row.children.length < progression.length) row.append(Object.assign(document.createElement('span'), { className: 'chip' }));
    while (row.children.length > progression.length) row.lastChild.remove();
    progression.forEach((entry, i) => {
      setChord(row.children[i], entry.name);
      setAttr(row.children[i], 'class', `chip role-${entry.role}`);
      setAttr(row.children[i], 'data-degree', entry.degree ?? '');
    });
    tick(beatsNow());
    const now = live ? index : -1;
    if (now === followed) return;
    followed = now;
    const chip = row.children[now];
    if (!chip) return;
    const [c, box] = [chip.getBoundingClientRect(), row.getBoundingClientRect()];
    if (c.top < box.top) row.scrollTop -= box.top - c.top;
    else if (c.bottom > box.bottom) row.scrollTop += c.bottom - box.bottom;
  }

  return { render, tick };
}
