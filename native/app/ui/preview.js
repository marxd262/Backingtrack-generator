// Die Vorschau der Seite (geführte Akkordauswahl, native/PROTOKOLL.md Abschnitt 7): `preview` schickt der Hülle die Frage nach einem Akkord allein oder einer Folge einmal
// durch, die Meldung `engine` nennt sie (Feld `preview`, ihre Nummer) und den Ort darin (`beats`), solange sie spielt. Jede neue Vorschau ersetzt die laufende (die
// Hülle tut es, die Seite zählt nur ihre Nummern). Hier steht auch, welche Vorschau die Seite zuletzt wollte, wer sie wollte und ob die Hülle sie gemeldet hat
// (`previewOf`): die Liste der Akkordauswahl und die Folge fragen danach, keiner führt darüber selbst Buch. Was beim Anhören einer Folge spielt (Band oder nur die Akkorde),
// merkt sich die Seite wie Fokus/Einstellen.
import { session, post, on } from './session.js';
import { loadLayout, saveLayout } from './layout-state.js';
import { layoutStorage } from './page-storage.js';

// Die Nummern beginnen bei der Zeit dieses Ladens (unter 2^31 für das int der Hülle): eine Meldung der Seite davor trägt keine von ihnen
let last = Date.now() % 1e9;
const WAIT_MS = 2000; // so lange gilt eine ungemeldete Vorschau als laufend (eine, die die Hülle nicht annahm, wird nie gemeldet)
// Die jüngste Vorschau, die die Seite wollte: { seq, owner, at, seen }. seen: die Hülle hat sie gemeldet. Sie endet mit der Meldung, dass keine spielt (oder eine andere), mit
// einer neuen Vorschau, mit stopPreview und, ungemeldet, nach WAIT_MS (bis eine Meldung sie doch nennt, `asked`).
let current = null;
// dieselbe, auch nachdem WAIT_MS sie aufgab: meldet die Hülle sie später doch (die Schlange stand hinter dem Laden einer Stimme), gilt sie wieder. Eine neue Vorschau und
// stopPreview geben sie für immer auf
let asked = null;
let beats = null; // der Ort in der Vorschau, solange eine spielt
let playing = false;
const hearers = new Set();
const tell = (info) => { for (const fn of hearers) fn(info); };

/** Schickt `preview` mit dieser Frage (Task 3: kind, progression, at, half, addHalf, chord, band) und gibt die Nummer zurück. `owner`: wer die Vorschau fragt (ein Name,
 *  mit dem er sie später in `previewOf` wiederfindet); wer keine Vorschau seiner Anzeige fragt, nennt keinen. */
export function preview(fields, owner = null) {
  const seq = ++last;
  const mine = (current = asked = { seq, owner, at: performance.now(), seen: false });
  post('preview', { json: JSON.stringify(fields), seq });
  setTimeout(() => { // die Hülle nahm die Frage nicht an: kein Zeichen mehr, dass sie läuft
    if (current !== mine || mine.seen) return;
    current = null;
    tell(null);
  }, WAIT_MS);
  return seq;
}

/** { seq, beats } der Vorschau, die `owner` zuletzt gefragt hat, solange sie läuft oder gleich läuft (`beats`: null, bis die Hülle sie meldet); sonst null. */
export const previewOf = (owner) => (current?.owner === owner ? { seq: current.seq, beats: current.seen ? beats : null } : null);

const running = () => session.engine.preview !== undefined || (current !== null && !current.seen && performance.now() - current.at < WAIT_MS);

/** Beendet die Vorschau, die die Seite zuletzt wollte, und schickt `stop`, wenn eine läuft (oder gleich beginnt); sonst schickt sie nichts: ein laufender Song bliebe nicht stehen. */
export function stopPreview() {
  const was = running();
  const dropped = current !== null;
  current = asked = null;
  if (was) post('stop');
  if (dropped) tell(null);
}

/** fn({ seq, beats }) mit jeder Meldung, solange eine Vorschau spielt, fn(null) einmal, wenn sie endet (und wenn die Seite sie beendet oder aufgibt). */
export const onPreview = (fn) => hearers.add(fn);
on('engine', (m) => { // session.js hat die Meldung schon gespeichert
  if (m.preview !== undefined) {
    if (asked?.seq === m.preview) (current = asked).seen = true; // auch eine, die die Frist schon aufgab
    else if (current?.seen) current = null; // eine andere Vorschau hat sie ersetzt
    beats = m.beats;
    playing = true;
    tell({ seq: m.preview, beats: m.beats });
  } else if (playing) {
    playing = false;
    if (current?.seen) current = null; // zu Ende (eine neue, noch ungemeldete bleibt)
    beats = null;
    tell(null);
  }
});

/** true: Band, false: nur die Akkorde. */
export const previewBand = () => loadLayout(layoutStorage).preview === 'band';
const bandHearers = new Set();
/** fn() nach jedem Wechsel des Schalters: die Schalter der Fußzeile und der Liste zeigen dieselbe Stellung. */
export const onPreviewBand = (fn) => bandHearers.add(fn);
export function setPreviewBand(band) {
  saveLayout(layoutStorage, { ...loadLayout(layoutStorage), preview: band ? 'band' : 'chords' });
  for (const fn of bandHearers) fn();
}
