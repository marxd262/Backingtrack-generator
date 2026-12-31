// Der Manager der NAM-Sammlung (Entwurf docs/superpowers/specs/2026-12-18-nam-manager-v2-design.md, Skizze .superpowers/nam-manager-skizze): ein Dialog
// über den Knopf „NAM-Profile“ der Kopfleiste und „Verwalten …“ im Amp-Fenster, mit drei Reitern.
// - Bibliothek: Filter je Gruppe mit Anzahl („Alle“, „+ Gruppe“), Suche (Name und Tags), die Probe; je Profil eine Karte: Bild von TONE3000 (sonst ein
//   Amp-Symbol), T3K-Zeichen, A2, Name, Ersteller und Lizenz oder „eigene Datei“, die Klang-Tags („+ Tag“), „▶ Anhören“ und ein „…“-Menü (Umbenennen,
//   In Gruppe verschieben, Auf TONE3000 ansehen, Löschen mit Rückfrage). Eine Karte auf einen Filter ziehen verschiebt sie in die Gruppe.
// - Hinzufügen: Ziel-Gruppe (auch neu), Bei TONE3000 suchen, Dateien (Ablage oder Auswahl), „Zuletzt hinzugefügt“ dieser Sitzung der App.
// - Einstellungen: Ordner (Ändern, Im Explorer öffnen), Qualität für A2 (Lite/Full), automatische Wahl mit einer Zeile, was jetzt spielt.
// Die Dateiarbeit macht die Hülle (nam-library.js); Einträge, Tags und Einstellungen kommen aus derived() (nam, namSettings).
import { t, getLanguage } from './i18n/index.js';
import { session, on, post, send } from './session.js';
import { setText } from './dom.js';
import { namAsk, namLibrary, onNamLibrary } from './nam-library.js';
import { findOnTone3000 } from './amp-panel.js';

const el = (tag, props = {}) => Object.assign(document.createElement(tag), props);
const T3K = 'assets/tone3000/t3k.svg';
const LICENSES = { t3k: 'T3K', 'cc-by': 'CC BY', 'cc-by-sa': 'CC BY-SA', 'cc-by-nc': 'CC BY-NC', 'cc-by-nc-sa': 'CC BY-NC-SA', 'cc-by-nd': 'CC BY-ND', 'cc-by-nc-nd': 'CC BY-NC-ND', cc0: 'CC0' };
// die Klang-Tags (wie sound.json amps.tags) und die Proben (amps.probes)
const GUITAR_TAGS = ['clean', 'warm', 'chime', 'crunch', 'drive', 'highgain', 'fuzz'], BASS_TAGS = ['basswarm', 'bassgrowl', 'bassdrive'];
const PROBES = ['mix', 'chords', 'riff', 'melody', 'finger', 'pick'];
const AMP_LAYERS = ['chords', 'lead', 'bass'];
// die Gruppe eines geholten empfohlenen Amps: der Name seines ersten Klangs, in beiden Sprachen gleich (der Ordner darf beim Sprachwechsel nicht wechseln)
const GROUP_OF = { clean: 'Clean', warm: 'Warm', chime: 'Chime', crunch: 'Crunch', drive: 'Drive', highgain: 'High Gain', fuzz: 'Fuzz', basswarm: 'Bass Warm', bassgrowl: 'Bass Growl', bassdrive: 'Bass Drive' };
// das Amp-Symbol einer Karte ohne Bild
const AMP_ICON = '<svg viewBox="0 0 64 64" fill="none" stroke="currentColor" stroke-width="3" aria-hidden="true"><rect x="6" y="14" width="52" height="40" rx="4"/><circle cx="20" cy="27" r="4"/><circle cx="32" cy="27" r="4"/><circle cx="44" cy="27" r="4"/><path d="M12 40h40M12 46h40"/></svg>';
// das Bild einer Karte; ohne Bild oder wenn es nicht lädt: das Amp-Zeichen
function picture(pic, url) {
  if (!url) { pic.insertAdjacentHTML('afterbegin', AMP_ICON); return; }
  pic.style.backgroundImage = `url("${url.replace(/"/g, '%22')}")`;
  const img = new Image();
  img.onerror = () => { pic.style.backgroundImage = ''; pic.insertAdjacentHTML('afterbegin', AMP_ICON); };
  img.src = url;
}
let openIt = () => {};

/** Den Manager öffnen (der Knopf der Kopfleiste, „Verwalten …“). */
export const openNamManager = () => openIt();

export function initNamManager() {
  const button = document.getElementById('nam-manager-btn');
  const dialog = el('dialog', { id: 'nam-manager', className: 'nam-manager' });
  const title = el('h2', { id: 'nam-manager-title' });
  dialog.setAttribute('aria-labelledby', title.id);
  const close = el('button', { type: 'button', className: 'nam-close' });
  const tabs = el('div', { className: 'nam-tabs', role: 'tablist' });
  const panels = {}, tabButtons = {};
  for (const id of ['lib', 'rec', 'add', 'set']) {
    const tab = el('button', { type: 'button', id: `nam-tab-${id}`, className: 'nam-tab', role: 'tab' });
    const panel = el('section', { id: `nam-panel-${id}`, className: 'nam-panel', role: 'tabpanel' });
    tab.setAttribute('aria-controls', panel.id);
    panel.setAttribute('aria-labelledby', tab.id);
    tab.addEventListener('click', () => show(id));
    tabs.append(tab);
    tabButtons[id] = tab;
    panels[id] = panel;
  }
  // Pfeiltasten zwischen den Reitern
  tabs.addEventListener('keydown', (e) => {
    if (e.key !== 'ArrowLeft' && e.key !== 'ArrowRight') return;
    const ids = Object.keys(tabButtons), i = ids.indexOf(current);
    show(ids[(i + (e.key === 'ArrowRight' ? 1 : ids.length - 1)) % ids.length]);
    tabButtons[current].focus();
    e.preventDefault();
  });
  const head = el('header', { className: 'nam-head' });
  head.append(title, tabs, close);
  const note = el('p', { className: 'nam-note', role: 'status' });
  const missing = el('p', { className: 'nam-missing', hidden: true }); // der gewählte Ordner fehlt: in jedem Reiter
  dialog.append(head, missing, note, panels.lib, panels.rec, panels.add, panels.set);
  document.body.append(dialog);

  // ---------- Bibliothek ----------
  const filters = el('div', { className: 'nam-filters' });
  const search = el('input', { type: 'search', className: 'nam-search' });
  const probeLabel = el('label', { htmlFor: 'nam-probe', className: 'lbl' }), probe = el('select', { id: 'nam-probe' });
  for (const id of PROBES) probe.append(el('option', { value: id }));
  probe.addEventListener('change', () => send({ action: 'setNamSettings', probe: probe.value }, probe));
  const bar = el('div', { className: 'nam-bar' });
  bar.append(filters, search, probeLabel, probe);
  const cards = el('div', { className: 'nam-cards' });
  panels.lib.append(bar, cards);
  search.addEventListener('input', () => render());

  // ---------- Empfohlen: die Liste der App (tables().NAM_RECOMMENDED), Filter nach Klang, „Holen“ über load_tone ----------
  const recFilters = el('div', { className: 'nam-filters' });
  const recSearch = el('input', { type: 'search', className: 'nam-rec-search' });
  const recBar = el('div', { className: 'nam-bar' });
  recBar.append(recFilters, recSearch);
  const recCards = el('div', { className: 'nam-grid nam-rec-grid' });
  panels.rec.append(recBar, recCards);
  recSearch.addEventListener('input', () => render());

  // ---------- Hinzufügen ----------
  const targetLabel = el('label', { htmlFor: 'nam-target', className: 'lbl' }), target = el('select', { id: 'nam-target' });
  const targetRow = el('div', { className: 'nam-target-row' });
  targetRow.append(targetLabel, target);
  const t3kBox = el('div', { className: 'nam-box' }), t3kTitle = el('h3'), t3kText = el('p');
  const t3k = el('button', { type: 'button', className: 'nam-t3k' });
  t3k.append(el('img', { src: T3K, alt: '', className: 'amp-t3k-mark' }), el('span'));
  t3kBox.append(t3kTitle, t3kText, t3k);
  const fileBox = el('div', { className: 'nam-box' }), fileTitle = el('h3'), fileText = el('p');
  const file = el('input', { type: 'file', accept: '.nam', multiple: true, className: 'nam-add-file', id: 'nam-add-file' });
  const drop = el('div', { className: 'nam-drop' }), dropText = el('span'), pick = el('label', { htmlFor: file.id, className: 'nam-pick' });
  drop.append(dropText, pick, file);
  fileBox.append(fileTitle, fileText, drop);
  const boxes = el('div', { className: 'nam-boxes' });
  boxes.append(t3kBox, fileBox);
  const recentTitle = el('h3'), recent = el('ul', { className: 'nam-recent' });
  panels.add.append(targetRow, boxes, recentTitle, recent);

  // ---------- Einstellungen ----------
  const folderLabel = el('span', { className: 'nam-set-label' }), folderPath = el('div', { className: 'nam-folder-path' });
  const change = el('button', { type: 'button', className: 'nam-folder-change' }), reveal = el('button', { type: 'button', className: 'nam-folder-reveal' });
  const folderHint = el('p', { className: 'nam-hint' });
  const folderButtons = el('div', { className: 'nam-row-buttons' });
  folderButtons.append(change, reveal);
  const folderCell = el('div');
  folderCell.append(folderPath, folderButtons, folderHint);
  const qualityLabel = el('span', { className: 'nam-set-label', id: 'nam-quality-label' }), quality = el('div', { id: 'nam-quality', className: 'tri-switch tri-two', role: 'radiogroup' });
  quality.setAttribute('aria-labelledby', qualityLabel.id);
  const qualityInputs = {};
  for (const size of ['lite', 'full']) {
    const radio = el('input', { type: 'radio', name: 'nam-quality', value: size }), text = el('span'), wrap = el('label');
    wrap.append(radio, text);
    quality.append(wrap);
    radio.addEventListener('change', () => send({ action: 'setNamSettings', quality: size }, radio));
    qualityInputs[size] = { radio, text };
  }
  const qualityHint = el('p', { className: 'nam-hint' }), qualityCell = el('div');
  qualityCell.append(quality, qualityHint);
  const autoLabel = el('span', { className: 'nam-set-label' }), auto = el('input', { type: 'checkbox', id: 'nam-auto' }), autoText = el('label', { htmlFor: 'nam-auto' });
  auto.addEventListener('change', () => send({ action: 'setNamSettings', auto: auto.checked }, auto));
  const autoSwitch = el('div', { className: 'nam-switch' }), autoHint = el('p', { className: 'nam-hint' }), example = el('p', { className: 'nam-auto-example' }), autoCell = el('div');
  autoSwitch.append(auto, autoText);
  autoCell.append(autoSwitch, autoHint, example);
  const settings = el('div', { className: 'nam-settings' });
  settings.append(folderLabel, folderCell, qualityLabel, qualityCell, autoLabel, autoCell);
  panels.set.append(settings);

  // ---------- Zustand ----------
  let recTag = '*';
  const getting = new Set(); // Tone-IDs, die gerade geholt werden
  let current = 'lib', group = '*', menuFor = null, editing = null, error = null, playing = null, heard = false, key = '', probeSeq = 9000;
  const added = []; // „Zuletzt hinzugefügt“: { name, group, id, existed }
  const entries = () => session.derived?.nam ?? [];
  const groups = () => ['', ...namLibrary.groups];
  const say = (answer) => { error = answer?.error && answer.error !== 'missing' ? answer.error : null; render(); };
  const ask = async (type, fields) => { editing = null; menuFor = null; const a = await namAsk(type, fields); say(a); return a; };
  const add = async (fields) => { const a = await namAsk('namAdd', fields); say(a); return a; }; // kommt nebenher an: ein offenes Feld bleibt offen
  const stopProbe = () => { if (playing) { post('stop', {}); playing = null; } };
  function show(id) {
    current = id;
    render();
  }

  openIt = () => {
    if (!dialog.open) dialog.showModal();
    namAsk('namList').then(say);
  };
  button.addEventListener('click', openIt);
  document.addEventListener('nam-manage', openIt);
  dialog.addEventListener('close', () => { stopProbe(); editing = null; menuFor = null; error = null; button.focus(); });
  close.addEventListener('click', () => dialog.close());
  // ein Klick neben ein offenes Menü schließt es
  dialog.addEventListener('click', (e) => { if (menuFor && !e.target.closest('.nam-card-menu, .nam-more')) { menuFor = null; render(); } });
  // die Probe ist zu Ende, wenn die Engine sie spielte und nun nicht mehr (die Meldungen vor ihrem Start sagen noch „steht“ oder nennen den Song davor)
  // eine Probe, die nicht startet (die Hülle sagt es gleich): die Karte wird wieder frei
  on('probe', (m) => { if (playing && m.seq === probeSeq && !m.started) { playing = null; render(); } });
  on('engine', (m) => {
    if (!playing) return;
    if (m.playing && m.preview === probeSeq) heard = true;
    else if (heard) { playing = null; render(); }
  });

  change.addEventListener('click', () => namAsk('namFolderChoose').then(say));
  reveal.addEventListener('click', () => post('namFolderReveal')); // keine Antwort namLibrary: nicht über namAsk
  // Ziel-Gruppe: „+ Neue Gruppe …“ fragt den Namen auf der Seite
  target.addEventListener('change', () => { if (target.value === '__new') { editing = { kind: 'group', from: 'add' }; render(); } });
  // ein Name, der noch im Feld steht, gilt auch ohne Enter: die Gruppe, die es schon gibt, oder eine neue. null: sie ließ sich nicht anlegen (`error`)
  const targetGroup = async () => {
    const name = target.value === '__new' ? editing?.text?.trim() : null;
    if (!name) return target.value === '__new' ? '' : target.value;
    const there = namLibrary.groups.find((g) => g.toLowerCase() === name.toLowerCase());
    if (!there) return (await newGroup(name, 'add')) ?? null;
    editing = null;
    wantTarget = there;
    render();
    return there;
  };
  t3k.addEventListener('click', async () => {
    const into = await targetGroup();
    if (into !== null) findOnTone3000({ group: into });
  });
  const addFiles = async (list) => {
    if (!list.length) return;
    const into = await targetGroup();
    if (into === null) return;
    const names = [], why = new Set(); // was nicht ging
    for (const f of list) {
      const answer = /\.nam$/i.test(f.name)
        ? await add({ text: await f.text().catch(() => ''), name: f.name.replace(/\.nam$/i, '').slice(0, 200) || 'NAM', group: into })
        : { error: 'notModel' };
      if (answer.added) added.unshift({ name: answer.added.name, group: into, id: answer.added.id, existed: answer.added.existed });
      else { names.push(f.name); why.add(answer.error ?? 'failed'); }
    }
    if (names.length) error = { names: names.join(', '), why: [...why] };
    render();
  };
  file.addEventListener('change', () => { const list = [...file.files]; file.value = ''; addFiles(list); });
  drop.addEventListener('dragover', (e) => { e.preventDefault(); drop.classList.add('over'); });
  drop.addEventListener('dragleave', () => drop.classList.remove('over'));
  drop.addEventListener('drop', (e) => { e.preventDefault(); drop.classList.remove('over'); addFiles([...e.dataTransfer.files]); });
  // das Ergebnis einer Suche aus dem Manager (ohne Schicht): in die Ziel-Gruppe, mit Herkunft und den Tags des Tones
  const recommended = () => session.tables?.NAM_RECOMMENDED ?? [];
  on('tone3000', async (r) => {
    if (r?.layer) return;
    const listed = recommended().find((x) => x.toneId === String(r.toneId ?? ''));
    getting.delete(String(r.toneId ?? ''));
    if (!r.ok && !r.toneId) getting.clear(); // das Fenster geschlossen: was noch wartete, wird nicht mehr geholt
    if (r.ok && r.text) {
      // ein empfohlener Amp bekommt die Tags der Liste, jeder andere die aus den Tags des Tones und seinem Namen
      const answer = await add({ text: r.text, name: r.name, group: r.group ?? '', origin: r.origin, tagNames: r.tags ?? [], ...(listed ? { tags: listed.tags } : {}) });
      if (answer.added) added.unshift({ name: answer.added.name, group: r.group ?? '', id: answer.added.id, existed: answer.added.existed });
      render();
    } else if (r.ok && r.existing) { if (!listed) error = 'existedTone'; render(); }
    else if (!r.ok && r.reason !== 'canceled' && r.reason !== 'busy') { error = r.reason === 'noModel' ? 'noModel' : 'network'; render(); }
    else render();
  });
  onNamLibrary(() => render());

  // eine Eingabe und ihr Knopf: Enter und der Knopf nehmen, Escape bricht ab (ohne den Dialog zu schließen); das Getippte übersteht einen Neubau
  const input = (className, value, done) => {
    const box = el('input', { type: 'text', className, value: editing.text ?? value, maxLength: 120 });
    const ok = el('button', { type: 'button', className: 'nam-input-ok', textContent: t('nam.done') });
    const take = () => { if (box.value.trim()) done(box.value.trim()); };
    box.addEventListener('input', () => { editing.text = box.value; });
    box.addEventListener('keydown', (e) => {
      if (e.key === 'Enter') { e.preventDefault(); take(); }
      if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); editing = null; render(); }
    });
    ok.addEventListener('click', take);
    return [box, ok];
  };
  let wantTarget = null; // eine eben angelegte Gruppe wird das Ziel
  const newGroup = async (name, from) => {
    const before = new Set(namLibrary.groups);
    const answer = await ask('namGroupAdd', { name });
    let made;
    if (!answer.error) {
      // die Hülle ersetzt Zeichen, die ein Ordner nicht haben kann; neu sind auch die Gruppen einer Sammlung, die gerade erst gelesen ist
      made = namLibrary.groups.includes(name) ? name : namLibrary.groups.find((g) => !before.has(g)) ?? name;
      if (from === 'add') wantTarget = made;
      else group = made;
    }
    render();
    return made;
  };

  const tagLabel = (tag) => t(`nam.tag.${tag}`);
  const matches = (e, words) => {
    if (!words) return true;
    const hay = `${e.name} ${(e.tags ?? []).map(tagLabel).join(' ')} ${e.group}`.toLowerCase();
    return words.split(/\s+/).every((w) => hay.includes(w));
  };

  function cardOf(e) {
    const art = el('article', { className: 'nam-card', draggable: true });
    art.dataset.path = e.path;
    art.addEventListener('dragstart', (ev) => { ev.dataTransfer.setData('text/nam-path', e.path); ev.dataTransfer.effectAllowed = 'move'; });
    const pic = el('div', { className: 'nam-pic' });
    const fromT3k = e.origin?.source === 'tone3000';
    picture(pic, e.origin?.image);
    if (fromT3k) pic.append(el('img', { src: T3K, alt: 'TONE3000', className: 'amp-t3k-mark' }));
    if (e.arch === 'SlimmableContainer') pic.append(el('span', { className: 'nam-a2', textContent: 'A2' }));
    const more = el('button', { type: 'button', className: 'nam-more', textContent: '…' });
    more.setAttribute('aria-label', t('nam.more'));
    more.setAttribute('aria-haspopup', 'menu');
    more.setAttribute('aria-expanded', String(menuFor === e.path));
    more.addEventListener('click', () => { menuFor = menuFor === e.path ? null : e.path; render(); });
    pic.append(more);
    art.append(pic);
    if (menuFor === e.path) {
      const menu = el('div', { className: 'nam-card-menu', role: 'menu' });
      const item = (className, text, fn) => { const b = el('button', { type: 'button', className, textContent: text, role: 'menuitem' }); b.addEventListener('click', fn); menu.append(b); };
      item('nam-rename', t('nam.rename'), () => { editing = { kind: 'rename', path: e.path }; menuFor = null; render(); dialog.querySelector('.nam-rename-input')?.select(); });
      menu.append(el('p', { className: 'nam-menu-head', textContent: t('nam.moveTo') }));
      for (const g of groups()) {
        if (g === e.group) continue;
        const b = el('button', { type: 'button', className: 'nam-move-to', textContent: g || t('amp.nam.ungrouped'), role: 'menuitem' });
        b.dataset.group = g;
        b.addEventListener('click', () => ask('namMove', { path: e.path, group: g }));
        menu.append(b);
      }
      if (fromT3k && e.origin.url) menu.append(el('a', { className: 'nam-t3k-link', href: e.origin.url, target: '_blank', rel: 'noopener', textContent: t('nam.onT3k'), role: 'menuitem' }));
      menu.append(el('hr'));
      item('nam-delete', t('nam.deleteMenu'), () => { editing = { kind: 'delete', path: e.path }; menuFor = null; render(); });
      art.append(menu);
    }
    const body = el('div', { className: 'nam-body' });
    if (editing?.kind === 'rename' && editing.path === e.path) body.append(...input('nam-rename-input', e.name, (v) => ask('namRename', { path: e.path, name: v })));
    else body.append(el('div', { className: 'nam-name', textContent: e.name }));
    const meta = el('div', { className: 'nam-meta' });
    meta.textContent = fromT3k
      ? [e.origin.creator ? t('amp.t3k.by', { name: e.origin.creator }) : '', e.origin.license ? t('amp.t3k.license', { license: LICENSES[e.origin.license] ?? e.origin.license }) : ''].filter(Boolean).join(' · ')
      : t('nam.ownFile');
    body.append(meta);
    if (!e.playable) body.append(el('div', { className: 'nam-bad', textContent: t('nam.notPlayableCard') }));
    else {
      const tags = el('div', { className: 'nam-tags' });
      for (const tag of e.tags ?? []) tags.append(el('span', { className: `nam-tag${BASS_TAGS.includes(tag) ? ' bass' : ''}`, textContent: tagLabel(tag) }));
      const addTag = el('button', { type: 'button', className: 'nam-tag-add', textContent: t('nam.tagAdd') });
      addTag.addEventListener('click', () => { editing = { kind: 'tags', path: e.path, tags: [...(e.tags ?? [])] }; render(); });
      tags.append(addTag);
      body.append(tags);
      if (editing?.kind === 'tags' && editing.path === e.path) {
        const pickBox = el('div', { className: 'nam-tagpick' });
        pickBox.append(el('p', { textContent: t('nam.tagPickHint') }));
        for (const row of [GUITAR_TAGS, BASS_TAGS]) {
          const line = el('div', { className: 'nam-tagpick-row' });
          for (const tag of row) {
            const opt = el('button', { type: 'button', className: `nam-tag-option${BASS_TAGS.includes(tag) ? ' bass' : ''}`, textContent: tagLabel(tag) });
            opt.dataset.tag = tag;
            opt.setAttribute('aria-pressed', String(editing.tags.includes(tag)));
            opt.addEventListener('click', () => {
              editing.tags = editing.tags.includes(tag) ? editing.tags.filter((x) => x !== tag) : [...editing.tags, tag];
              render();
            });
            line.append(opt);
          }
          pickBox.append(line);
        }
        const done = el('button', { type: 'button', className: 'nam-tag-done', textContent: t('nam.done') });
        done.addEventListener('click', () => { const chosen = editing.tags; editing = null; send({ action: 'setNamTags', id: e.id, tags: chosen }); render(); });
        pickBox.append(done);
        body.append(pickBox);
      }
      const play = el('button', { type: 'button', className: 'nam-play', textContent: playing === e.path ? t('nam.stop') : t('nam.play') });
      play.setAttribute('aria-pressed', String(playing === e.path));
      play.addEventListener('click', () => {
        if (playing === e.path) { stopProbe(); render(); return; }
        playing = e.path;
        heard = false;
        post('probe', { json: JSON.stringify({ id: e.id, probe: probe.value }), seq: ++probeSeq });
        render();
      });
      body.append(play);
    }
    if (editing?.kind === 'delete' && editing.path === e.path) {
      const question = el('div', { className: 'nam-ask' });
      const yes = el('button', { type: 'button', className: 'nam-delete-yes', textContent: t('nam.delete') });
      const no = el('button', { type: 'button', className: 'nam-delete-no', textContent: t('nam.cancel') });
      yes.addEventListener('click', () => ask('namDelete', { path: e.path }));
      no.addEventListener('click', () => { editing = null; render(); });
      question.append(el('span', { textContent: t('nam.deleteAsk') }), yes, no);
      body.append(question);
    }
    art.append(body);
    return art;
  }

  function renderLibrary() {
    const all = entries(), words = search.value.trim().toLowerCase();
    const count = (g) => all.filter((e) => g === '*' || e.group === g).length;
    const filter = (g, text) => {
      const b = el('button', { type: 'button', className: `nam-filter${group === g ? ' on' : ''}` });
      b.dataset.group = g;
      b.setAttribute('aria-pressed', String(group === g));
      b.append(document.createTextNode(`${text} `), el('span', { className: 'n', textContent: String(count(g)) }));
      b.addEventListener('click', () => { group = g; render(); });
      // eine Karte hierher gezogen: in diese Gruppe
      if (g !== '*') {
        b.addEventListener('dragover', (ev) => { if (ev.dataTransfer.types.includes('text/nam-path')) { ev.preventDefault(); b.classList.add('over'); } });
        b.addEventListener('dragleave', () => b.classList.remove('over'));
        b.addEventListener('drop', (ev) => { ev.preventDefault(); b.classList.remove('over'); const path = ev.dataTransfer.getData('text/nam-path'); if (path) ask('namMove', { path, group: g }); });
      }
      return b;
    };
    const list = [filter('*', t('nam.all')), ...groups().map((g) => filter(g, g || t('amp.nam.ungrouped')))];
    if (editing?.kind === 'group' && editing.from === 'lib') list.push(...input('nam-group-input', '', (v) => newGroup(v, 'lib')));
    else {
      const plus = el('button', { type: 'button', className: 'nam-filter nam-filter-new', textContent: t('nam.groupPlus') });
      plus.addEventListener('click', () => { editing = { kind: 'group', from: 'lib' }; render(); });
      list.push(plus);
    }
    filters.replaceChildren(...list);
    if (editing?.kind === 'group' && editing.from === 'lib') filters.querySelector('.nam-group-input')?.focus();
    // die Karten, nach Gruppen, mit Filter und Suche
    const sections = [];
    for (const g of groups()) {
      if (group !== '*' && group !== g) continue;
      const shown = all.filter((e) => e.group === g && matches(e, words));
      if (!shown.length) continue;
      const section = el('section', { className: 'nam-section' });
      section.dataset.group = g;
      const grid = el('div', { className: 'nam-grid' });
      grid.append(...shown.map(cardOf));
      section.append(el('h3', { className: 'nam-section-head', textContent: g || t('amp.nam.ungrouped') }), grid);
      sections.push(section);
    }
    if (!sections.length) sections.push(el('p', { className: 'nam-empty', textContent: all.length ? t('nam.noMatch') : t('nam.empty') }));
    cards.replaceChildren(...sections);
  }

  // ein Profil dieses Tones ist in der Sammlung (seine Herkunft nennt ihn)
  const have = (toneId) => entries().some((e) => e.origin?.source === 'tone3000' && String(e.origin.toneId) === toneId);
  function recCard(r) {
    const art = el('article', { className: 'nam-card nam-rec-card' });
    art.dataset.tone = r.toneId;
    const pic = el('div', { className: 'nam-pic' });
    picture(pic, r.image);
    pic.append(el('img', { src: T3K, alt: 'TONE3000', className: 'amp-t3k-mark' }));
    art.append(pic);
    const body = el('div', { className: 'nam-body' });
    body.append(el('div', { className: 'nam-name', textContent: r.title }));
    body.append(el('div', { className: 'nam-meta', textContent: [t('amp.t3k.by', { name: r.creator }), t('amp.t3k.license', { license: LICENSES[r.license?.toLowerCase()] ?? r.license })].join(' · ') }));
    if (r.pedal) body.append(el('div', { className: 'nam-rec-pedal', textContent: t('nam.rec.pedal', { pedal: r.pedal }) }));
    const tags = el('div', { className: 'nam-tags' });
    for (const tag of r.tags) tags.append(el('span', { className: `nam-tag${BASS_TAGS.includes(tag) ? ' bass' : ''}`, textContent: tagLabel(tag) }));
    body.append(tags);
    const row = el('div', { className: 'nam-rec-row' });
    if (have(r.toneId)) row.append(el('span', { className: 'nam-rec-have', textContent: t('nam.rec.have') }));
    else {
      const get = el('button', { type: 'button', className: 'nam-rec-get', textContent: getting.has(r.toneId) ? t('nam.rec.getting') : t('nam.rec.get'), disabled: getting.has(r.toneId) });
      get.addEventListener('click', () => {
        getting.add(r.toneId);
        error = null;
        findOnTone3000({ toneId: r.toneId, group: GROUP_OF[r.tags[0]] ?? '', model: r.model ?? '' }, () => { getting.delete(r.toneId); render(); });
        render();
      });
      row.append(get);
    }
    row.append(el('a', { className: 'nam-rec-listen', href: r.url, target: '_blank', rel: 'noopener', textContent: t('nam.rec.listen') }));
    body.append(row);
    art.append(body);
    return art;
  }
  function renderRecommended() {
    const list = recommended(), words = recSearch.value.trim().toLowerCase();
    const tagsUsed = [...GUITAR_TAGS, ...BASS_TAGS].filter((tag) => list.some((r) => r.tags.includes(tag)));
    const filter = (tag, text) => {
      const b = el('button', { type: 'button', className: `nam-filter nam-rec-filter${recTag === tag ? ' on' : ''}` });
      b.dataset.tag = tag;
      b.setAttribute('aria-pressed', String(recTag === tag));
      b.append(document.createTextNode(`${text} `), el('span', { className: 'n', textContent: String(list.filter((r) => tag === '*' || r.tags.includes(tag)).length) }));
      b.addEventListener('click', () => { recTag = tag; render(); });
      return b;
    };
    recFilters.replaceChildren(filter('*', t('nam.all')), ...tagsUsed.map((tag) => filter(tag, tagLabel(tag))));
    recSearch.placeholder = t('nam.search');
    recSearch.setAttribute('aria-label', t('nam.search'));
    const hay = (r) => `${r.title} ${r.creator} ${r.pedal ?? ''} ${r.tags.map(tagLabel).join(' ')}`.toLowerCase();
    const shown = list.filter((r) => (recTag === '*' || r.tags.includes(recTag)) && (!words || words.split(/\s+/).every((w) => hay(r).includes(w))));
    recCards.replaceChildren(...(shown.length ? shown.map(recCard) : [el('p', { className: 'nam-empty', textContent: t('nam.noMatch') })]));
  }

  function renderAdd() {
    const want = wantTarget ?? (target.value === '__new' ? '' : target.value);
    wantTarget = null;
    const options = groups().map((g) => el('option', { value: g, textContent: g || t('amp.nam.ungrouped') }));
    options.push(el('option', { value: '__new', textContent: t('nam.groupNewOption') }));
    target.replaceChildren(...options);
    target.value = editing?.kind === 'group' && editing.from === 'add' ? '__new' : groups().includes(want) ? want : '';
    for (const old of targetRow.querySelectorAll('.nam-group-input, .nam-input-ok')) old.remove();
    if (editing?.kind === 'group' && editing.from === 'add') {
      const parts = input('nam-group-input', '', (v) => newGroup(v, 'add'));
      targetRow.append(...parts);
      parts[0].focus();
    }
    recent.replaceChildren(...added.map((a) => {
      const e = entries().find((x) => x.id === a.id);
      const tags = (e?.tags ?? []).map(tagLabel).join(', ');
      return el('li', { textContent: [a.name, a.group || t('amp.nam.ungrouped'), tags, a.existed ? t('nam.existedShort') : ''].filter(Boolean).join(' · ') });
    }));
    recentTitle.hidden = !added.length;
  }

  function renderSettings() {
    const s = session.derived?.namSettings ?? { quality: 'lite', auto: true, probe: 'mix' };
    setText(folderPath, namLibrary.folder);
    for (const [size, { radio }] of Object.entries(qualityInputs)) radio.checked = s.quality === size;
    auto.checked = s.auto !== false;
    // was jetzt spielt: je Schicht, deren Stimme durch einen Amp spielt und deren Amp nicht aus ist, das gewählte Profil oder Preset
    const amps = session.state?.amps ?? {}, voices = session.derived?.voices ?? {}, through = session.tables?.AMP_VOICES ?? {};
    const plays = (l) => amps[l] && (amps[l].nam || amps[l].preset !== 'off') && voices[l] && through[l]?.includes(`${l}/${voices[l].id}/${voices[l].variant}`);
    const parts = AMP_LAYERS.filter(plays).map((l) => {
      const a = amps[l], name = a.nam ? (entries().find((e) => e.id === a.nam)?.name ?? a.namName) : t(`amp.preset.${a.preset}`);
      return `${t(`layer.${l}`)}: ${name}${a.auto && a.nam ? ` (${t('nam.autoShort')})` : ''}`;
    });
    setText(example, t('nam.autoExample', { style: t(`style.${session.state?.style}`), list: parts.join(' · ') }));
  }

  // die Bedienelemente werden neu gebaut: das, das den Fokus hatte, bekommt ihn danach wieder (Karte, Art, Tag oder Gruppe), ein Feld mit seiner Schreibmarke
  const focusKey = () => {
    const a = document.activeElement;
    if (!a || !dialog.contains(a) || a === dialog) return null;
    const cls = [...a.classList].find((c) => c.startsWith('nam-'));
    return cls ? { path: a.closest('.nam-card')?.dataset.path ?? null, cls, tag: a.dataset.tag ?? null, group: a.dataset.group ?? null, marks: a.type === 'text' ? [a.selectionStart, a.selectionEnd] : null } : null;
  };
  const refocus = (k) => {
    if (!k) return;
    const now = document.activeElement, elsewhere = dialog.contains(now) && now !== dialog;
    for (const c of dialog.querySelectorAll(`.${k.cls}`)) {
      if ((c.closest('.nam-card')?.dataset.path ?? null) !== k.path || (c.dataset.tag ?? null) !== k.tag || (c.dataset.group ?? null) !== k.group) continue;
      if (elsewhere && now !== c) return;
      c.focus();
      if (k.marks) c.setSelectionRange(...k.marks);
      return;
    }
  };

  function render() {
    const kept = focusKey();
    draw();
    refocus(kept);
  }

  function draw() {
    const s = session.derived?.namSettings ?? {};
    const unread = session.state?.storage?.nam;
    const now = JSON.stringify([getLanguage(), unread, entries(), namLibrary, s, session.state?.amps, session.state?.style, current, group, search.value, menuFor, editing, error, playing, added, wantTarget, recTag, recSearch.value, [...getting]]);
    if (now === key) return;
    key = now;
    setText(button, t('nam.title'));
    setText(title, t('nam.title'));
    close.setAttribute('aria-label', t('nam.close'));
    setText(close, '✕');
    for (const [id, tab] of Object.entries(tabButtons)) {
      setText(tab, t(`nam.tab.${id}`));
      tab.setAttribute('aria-selected', String(id === current));
      tab.tabIndex = id === current ? 0 : -1;
      panels[id].hidden = id !== current;
    }
    search.placeholder = t('nam.search');
    search.setAttribute('aria-label', t('nam.search'));
    setText(probeLabel, t('nam.probe'));
    for (const o of probe.options) setText(o, t(`nam.probe.${o.value}`));
    if (document.activeElement !== probe) probe.value = s.probe ?? 'mix';
    setText(targetLabel, t('nam.target'));
    setText(t3kTitle, t('amp.t3k.find'));
    setText(t3kText, t('nam.t3kText'));
    setText(t3k.querySelector('span'), t('nam.t3kGo'));
    setText(fileTitle, t('nam.addFile'));
    setText(fileText, t('nam.fileText'));
    setText(dropText, t('nam.drop'));
    setText(pick, t('nam.pick'));
    setText(recentTitle, t('nam.recent'));
    setText(folderLabel, t('nam.folder'));
    setText(change, t('nam.folderChange'));
    setText(reveal, t('nam.folderReveal'));
    setText(missing, t('nam.folderMissing'));
    missing.hidden = !namLibrary.missing;
    setText(folderHint, t('nam.folderHint'));
    setText(qualityLabel, t('nam.quality'));
    for (const [size, { text }] of Object.entries(qualityInputs)) setText(text, t(`amp.quality.${size}`));
    setText(qualityHint, t('nam.qualityHint'));
    setText(autoLabel, t('nam.autoLabel'));
    setText(autoText, t('nam.auto'));
    setText(autoHint, t('nam.autoHint'));
    const said = (e) => (e === 'noModel' || e === 'network' ? t(`amp.t3k.${e}`) : t(`nam.error.${e}`));
    setText(note, !error ? (unread ? t(`ui.storage.nam.${unread}`) : '') : error.names ? [t('nam.notAdded', { names: error.names }), ...error.why.map(said)].join(' ') : said(error));
    if (current === 'lib') renderLibrary();
    if (current === 'rec') renderRecommended();
    if (current === 'add') renderAdd();
    if (current === 'set') renderSettings();
  }
  return render;
}
