// The window for a bar's chord on the own songs' page (track.js; design docs/superpowers/specs/2026-12-30-eigene-songs-design.md): which part of the bar, its root,
// its kind, no chord, or back to what the analysis reads. It holds no correction: open() gets what the core says of the bar (Corrections::chords, native/PROTOKOLL.md
// section 4d), and what is taken goes out as the core's action enterChord. Radio groups, so that arrows, space and Enter work by themselves.

// the kinds of a chord as they stand in its name (the symbols of the core's CHORDS; a test compares them), the five most used first
const COMMON = 5;
export const KINDS = ['', 'm', '7', 'm7', 'maj7', 'sus4', 'sus2', '5', '6', 'm6', 'add9', '9', 'm9', 'maj9', 'dim', 'dim7', 'm7b5', 'aug'];
const NONE = 'N.C.', READ = '='; // no chord; as detected

const chip = (group, value, text, key) => `<label class="chip"><input class="visually-hidden" type="radio" name="${group}" value="${value}"><span${key ? ` data-i18n="${key}"` : ''}>${text}</span></label>`;
const kinds = (list) => `<div class="bar-row">${list.map((kind) => chip('kind', kind, kind, kind ? '' : 'mode.major')).join('')}</div>`;
const WINDOW = `<form id="bar-form">
  <h3 class="guide-title" id="bar-title"></h3>
  <div class="bar-row" role="radiogroup" aria-labelledby="bar-title">${['barWhole', 'barFirst', 'barSecond'].map((key, part) => chip('part', part, '', `track.${key}`)).join('')}</div>
  <p class="bar-line" id="bar-why" data-i18n="track.barWhy"></p>
  <div class="bar-row" role="radiogroup" data-i18n-label="track.barRoot">${Array.from({ length: 12 }, (_, n) => chip('root', n, '')).join('')}</div>
  <div role="radiogroup" data-i18n-label="track.barKind">${kinds(KINDS.slice(0, COMMON))}${kinds(KINDS.slice(COMMON))}
    <div class="bar-row">${chip('kind', NONE, '', 'track.barNone')}${chip('kind', READ, '')}</div>
  </div>
  <label class="bar-line bar-check"><input type="checkbox" id="bar-others"> <span></span></label>
  <div class="guide-actions bar-actions"><button type="button" class="guide-btn" id="bar-cancel" data-i18n="ui.profileCancel"></button><button class="guide-btn guide-take" id="bar-take"></button></div>
</form>`;

/** `pop`: the popover it is built in; `tr(key, params)`: the page's texts (the fixed ones the page writes itself, data-i18n); `enter(action)`: takes the action. */
export function createBarChord(pop, { tr, enter }) {
  pop.innerHTML = WINDOW;
  const form = pop.querySelector('form'), get = (selector) => form.querySelector(selector);
  const radio = (name, value) => get(`[name="${name}"][value="${CSS.escape(value)}"]`), chosen = (name) => get(`[name="${name}"]:checked`)?.value;
  const text = (input, words) => { input.parentElement.querySelector('span').textContent = words; };
  const others = get('#bar-others'), take = get('#bar-take');
  let bar = null; // what open() got
  let touched = false; // a root or a kind was chosen by hand: the choice no longer follows the part

  // the chord that stands in the chosen part (of two the first); none is chosen where the name is no root and kind of the window's
  function follow() {
    const [, root, kind = NONE] = /^([A-G][#b]?)(\S*)/.exec(bar.entry.now[chosen('part')]) ?? [];
    for (const input of form.querySelectorAll('[name="root"], [name="kind"]')) input.checked = false;
    if (root) (radio('root', bar.roots.indexOf(root)) ?? {}).checked = true;
    (radio('kind', kind) ?? {}).checked = true;
  }
  // the chord's name as chosen; undefined while a root or a kind is missing
  function name() {
    const root = bar.roots[chosen('root')], kind = chosen('kind');
    if (kind === NONE || kind === READ) return kind;
    return root === undefined || kind === undefined ? undefined : root + kind;
  }
  function show() {
    const part = chosen('part'), { now, read, hand, others: rounds } = bar.entry;
    radio('kind', READ).disabled = !hand[part];
    if (radio('kind', READ).disabled && chosen('kind') === READ) follow();
    text(radio('kind', READ), tr('track.barRead', { chord: read[part] }));
    others.parentElement.hidden = !rounds[part];
    if (!rounds[part]) others.checked = false;
    text(others, tr(rounds[part] === 1 ? 'track.barOther' : 'track.barOthers', { n: rounds[part], chord: now[part] }));
    const chord = name();
    take.disabled = chord === undefined;
    take.textContent = chord === READ ? tr('track.barTakeRead') : tr('track.barTake', { chord: chord ?? '–' });
  }

  form.addEventListener('change', ({ target }) => {
    if (target.name === 'part' && !touched) follow();
    if (target.name === 'root' || target.name === 'kind') touched = true;
    if (target.name === 'root' && !KINDS.includes(chosen('kind'))) radio('kind', '').checked = true; // a root means a chord again
    show();
  });
  form.addEventListener('dblclick', (e) => { if (e.target.closest('label')?.querySelector('[name="kind"]:enabled') && !take.disabled) form.requestSubmit(take); });
  get('#bar-cancel').addEventListener('click', () => pop.hidePopover());
  form.addEventListener('submit', (e) => {
    e.preventDefault();
    const part = Number(chosen('part')), action = { action: 'enterChord', at: bar.at, chord: name() };
    if (part) action.half = part;
    if (others.checked) action.others = true;
    pop.hidePopover();
    enter(action);
  });

  return {
    /** For bar number `bar` that begins at `at` seconds: `entry` is what the core says of it, `roots` the twelve roots in the key's spelling, `part` the one chosen
     *  first (0 the whole bar, 1 and 2 its halves), `source` the element the window stands at. */
    open({ part = 0, source, ...given }) {
      bar = given;
      touched = false;
      const halves = bar.entry.now.length > 1;
      get('#bar-title').textContent = tr('track.editBar', { bar: bar.bar });
      for (const half of [1, 2]) radio('part', half).disabled = !halves;
      get('#bar-why').hidden = halves;
      get('[role="radiogroup"]').setAttribute('aria-describedby', halves ? '' : 'bar-why'); // hidden text would still be read out
      bar.roots.forEach((root, n) => text(radio('root', n), root));
      radio('part', part).checked = true;
      others.checked = false;
      follow();
      show();
      pop.showPopover({ source });
      (get('[name="root"]:checked') ?? get('[name="kind"]:checked') ?? radio('root', 0)).focus();
    },
    close: () => pop.hidePopover(),
  };
}
