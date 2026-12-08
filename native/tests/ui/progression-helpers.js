// Hilfen für Tests, die zwei Folgen und eine Form aus Strophe und Refrain brauchen (progression-list, now-display, form-strip, play-page).
import { answered, fromSession } from './fixture.js';

const send = (page, action) => page.evaluate(async (a) => (await import('./session.js')).send(a), action);

/** Eine Form mit einer Strophe (A) und einem Refrain (B), je acht Takte, bei 200 bpm (ein Takt 1,2 s); braucht mindestens zwei Folgen. */
export async function verseChorus(page) {
  await send(page, { action: 'setFormTemplate', template: 'jam' });
  while ((await fromSession(page, 'state')).track.form.sections.length > 1) await send(page, { action: 'deletePart' });
  for (const action of [{ action: 'selectPart', index: 0 }, { action: 'editPart', field: 'type', value: 'verse' }, { action: 'editPart', field: 'bars', value: 8 }, { action: 'editPart', field: 'progression', value: 0 },
    { action: 'addPart' }, { action: 'editPart', field: 'type', value: 'chorus' }, { action: 'editPart', field: 'bars', value: 8 }, { action: 'editPart', field: 'progression', value: 1 }, { action: 'setTempo', bpm: 200, from: 'play' }]) await send(page, action);
  await answered(page);
}
