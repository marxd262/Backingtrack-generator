// Die NAM-Sammlung (ein Ordner, Unterordner sind Gruppen; docs/superpowers/specs/2026-12-18-nam-sammlung-design.md): die Hülle besitzt den Ordner.
// Jede Nachricht an sie (namList, namAdd, namRename, namMove, namDelete, namGroupAdd, namFolderSet, über die Ordnerwahl auch namFolderChoose) bekommt
// genau ein Ereignis namLibrary, in der Folge der Nachrichten: { folder, groups, missing, error?, added? }. Die Einträge selbst stehen in derived().nam.
// Geteilt vom Amp-Fenster und vom Manager.
import { post, on } from './session.js';

/** Der letzte Stand der Sammlung, wie die Hülle ihn schickte: Ordner, Gruppen (auch leere), ob der Ordner fehlt. */
export const namLibrary = { folder: '', groups: [], missing: false };
const waiting = [];
const listeners = [];

on('namLibrary', (m) => {
  const answer = JSON.parse(m.json);
  if (typeof answer.folder === 'string') Object.assign(namLibrary, { folder: answer.folder, groups: answer.groups ?? [], missing: Boolean(answer.missing) });
  waiting.shift()?.(answer);
  for (const fn of listeners) fn(answer);
});

/** Eine Nachricht an die Sammlung; das Versprechen erfüllt sich mit ihrer Antwort (namLibrary). Nur für die Nachrichten, die genau eine Antwort
 *  bekommen (oben); namFolderReveal bekommt keine und geht mit post. */
export function namAsk(type, fields = {}) {
  return new Promise((resolve) => {
    waiting.push(resolve);
    post(type, fields);
  });
}

/** fn(antwort) bei jedem namLibrary, auch dem anderer. */
export const onNamLibrary = (fn) => listeners.push(fn);
