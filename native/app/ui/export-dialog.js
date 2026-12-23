// Der Export des Songs als MP3 oder MP4 (Hülle: exportAv, native/PROTOKOLL.md Abschnitt 7): ein kleiner Dialog mit den Einstellungen, dann der
// Fortschritt mit Abbrechen. Die Hülle rendert den Song einmal mit dem Mix, wie er gerade klingt, fragt nach dem Speicherort und zeichnet die
// Bilder des Videos selbst; die Seite gibt ihr die Texte dazu in ihrer Sprache (Titel, Tonleiter, Teile, „Takt“).
import { t } from './i18n/index.js';
import { session, exportAv, post } from './session.js';
import { $, setText, pressed } from './dom.js';

// die Bitrate des Videos je Auflösung in Mbit/s, anderthalbfach bei 60 Bildern; der Ton als AAC 192 kbit/s. Feste Datenrate: wie AvExport.cpp sie
// setzt; nach Qualität: was der Encoder bei den Bildern des Exports im Mittel braucht (gemessen am Standardsong, 3:52)
const VIDEO_MBIT = { rate: { 720: 3, 1080: 6, 1440: 10, 2160: 20 }, quality: { 720: 0.7, 1080: 1.2, 1440: 1.7, 2160: 2.6 } };
const TAIL_S = 2; // der Ausklang nach dem letzten Takt (AvExport.h)
const OVER = ['saved', 'cancelled', 'failed'];

const clock = (s) => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')}`;

/** Baut den Dialog; gibt render() zurück, das app.js bei jedem Zeichnen ruft (Sprache, Größe, Zustand des Exports). */
export function initExportDialog() {
  const dialog = $('export-dialog');
  let format = 'mp4';
  let report = null; // { phase, progress, error } des laufenden oder letzten Exports dieses Öffnens; null: noch keiner

  const seconds = () => {
    const lanes = session.lanes;
    return lanes && lanes.bpm > 0 ? (lanes.beats * 60) / lanes.bpm + TAIL_S : 0;
  };
  const running = () => report !== null && !OVER.includes(report.phase);

  // die Texte, die die Bilder des Videos zeigen, und der Name der Datei: aus dem Zustand, wie die Kopfleiste und der Streifen sie nennen
  function texts() {
    const { state, derived } = session;
    const { track, scale, style } = state;
    const key = `${track.key.root}${track.key.mode === 'minor' ? 'm' : ''}`;
    const count = {};
    const parts = (derived.form?.blocks ?? []).map((b) => {
      count[b.type] = (count[b.type] ?? 0) + 1;
      return { from: b.from, to: b.to, label: `${t(`form.part.${b.type}`)} ${count[b.type]}` };
    });
    return {
      file: `${t(`style.${style}`)} ${key}`,
      title: `${t(`style.${style}`)} · ${key} · ${track.bpm} ${t('ui.bpm')}`,
      scale: `${t('export.scale')}: ${t('ui.keyScale', { root: track.key.root, scale: t(`scale.${scale}`) })}`,
      bar: t('export.bar'),
      in: t('export.in'),
      parts,
    };
  }

  function render() {
    for (const b of dialog.querySelectorAll('[data-format]')) {
      pressed(b, b.dataset.format === format);
      b.disabled = running();
    }
    $('export-mp3').hidden = format !== 'mp3';
    $('export-mp4').hidden = format !== 'mp4';
    for (const o of $('export-fps').options) setText(o, t('export.fpsValue', { n: o.value }));
    for (const o of $('export-frets').options) setText(o, t('export.fretsUpTo', { n: o.value }));
    for (const s of dialog.querySelectorAll('select')) s.disabled = running();
    const s = seconds();
    const kbit = format === 'mp3' ? Number($('export-kbps').value)
      : VIDEO_MBIT[$('export-compression').value][$('export-height').value] * ($('export-fps').value === '60' ? 1.5 : 1) * 1000 + 192;
    const slow = format === 'mp4' && $('export-height').value === '2160';
    setText($('export-info'), `${t('export.info', { time: clock(s), mb: Math.max(1, Math.round((s * kbit) / 8 / 1000)) })}${slow ? ` · ${t('export.slow')}` : ''}`);
    $('export-progress').hidden = report === null;
    if (report) {
      setText($('export-phase'), t(`export.phase.${report.phase}`, { error: report.error === 'busy' ? t('export.busy') : report.error ?? '' })
        + (running() && report.phase !== 'place' ? ` ${Math.round(report.progress * 100)} %` : ''));
      $('export-bar').value = report.phase === 'saved' ? 1 : report.progress;
    }
    $('export-go').disabled = running();
    setText($('export-cancel'), t(report && !running() ? 'export.close' : 'export.cancel'));
  }

  $('play-export').addEventListener('click', () => {
    report = null;
    render();
    dialog.showModal();
  });
  for (const b of dialog.querySelectorAll('[data-format]')) {
    b.addEventListener('click', () => {
      format = b.dataset.format;
      render();
    });
  }
  for (const s of dialog.querySelectorAll('select')) s.addEventListener('change', render);
  $('export-go').addEventListener('click', () => {
    const { file, ...words } = texts();
    report = { phase: 'place', progress: 0 }; // bis die Hülle antwortet: ihr Dialog fragt nach der Datei
    render();
    exportAv({
      format, file: `${file}.${format}`, ...words,
      kbps: Number($('export-kbps').value), height: Number($('export-height').value), fps: Number($('export-fps').value),
      compression: $('export-compression').value, labels: $('export-labels').value, frets: Number($('export-frets').value),
    }, (m) => {
      report = m;
      render();
    });
  });
  // Abbrechen: ein laufender Export hört auf (der Dialog bleibt offen, bis die Hülle es bestätigt); sonst geht der Dialog zu, auch mit Esc
  const cancel = () => {
    if (running()) post('exportAvCancel');
    else dialog.close();
  };
  $('export-cancel').addEventListener('click', cancel);
  dialog.addEventListener('cancel', (e) => {
    e.preventDefault();
    cancel();
  });
  return render;
}
