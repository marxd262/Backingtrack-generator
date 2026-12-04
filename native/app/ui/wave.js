// Wellenform des Songs der Sitzung und der Cursor. Die Hülle rendert den Song im Hintergrund ab dem Cursor (Nachricht `wave`, je 10 ms der lauteste
// Wert, 255 = noch nicht gerendert) und schickt den Stand mehrmals in der Sekunde; was noch fehlt, zeigt blass die Wellenform davor. Klick oder
// Ziehen in Wellenform oder Verlauf setzt den Cursor (Nachricht `cursor`, auf ganze Schläge): im Stand startet die Wiedergabe dort, beim Spielen
// springt sie hin. Die x-Achse ist der ganze Song, wie im Verlauf.
import { fitCanvas, cssColors } from './canvas.js';

const NONE = 255;
const loudest = (peaks) => { let m = 0; for (const p of peaks) if (p !== NONE && p > m) m = p; return m; };

/** Zeichnet die Wellenform (wave, old: { seconds, peaks }) mit Cursor (Sekunden) und, beim Spielen, der Abspielstelle (Sekunden oder null). */
export function drawWave(canvas, wave, old, cursorSec, playSec) {
  const fit = fitCanvas(canvas);
  if (!fit) return;
  const { ctx, width, height } = fit;
  const c = cssColors(canvas);
  ctx.fillStyle = c.staff;
  ctx.fillRect(0, 0, width, height);
  const seconds = wave?.seconds ?? 0;
  if (seconds > 0) {
    const n = wave.peaks.length, mid = height / 2, ghost = old?.peaks.length === n ? old.peaks : null;
    const top = Math.max(loudest(wave.peaks), ghost ? loudest(ghost) : 0, 1); // auf den lautesten Wert skaliert: ein leiser Mix füllt die Höhe ebenso
    for (let x = 0; x < width; x++) {
      const from = Math.floor((x / width) * n), to = Math.max(from + 1, Math.floor(((x + 1) / width) * n));
      let now = -1, before = -1;
      for (let i = from; i < to && i < n; i++) {
        if (wave.peaks[i] !== NONE) now = Math.max(now, wave.peaks[i]);
        else if (ghost && ghost[i] !== NONE) before = Math.max(before, ghost[i]);
      }
      const v = now >= 0 ? now : before;
      if (v < 0) continue;
      const h = Math.max(1, (v / top) * (height - 4));
      ctx.globalAlpha = now >= 0 ? 0.9 : 0.25;
      ctx.fillStyle = now >= 0 ? c.accent2 : c.inkSoft;
      ctx.fillRect(x, mid - h / 2, 1, h);
    }
  }
  ctx.globalAlpha = 1;
  const x = (sec) => Math.round(seconds > 0 ? (Math.min(sec, seconds) / seconds) * width : 0);
  ctx.fillStyle = c.ink;
  ctx.fillRect(x(cursorSec) - 1, 0, 2, height);
  if (playSec != null) {
    ctx.fillStyle = c.accent;
    ctx.fillRect(x(playSec) - 1, 0, 3, height);
  }
}

/** Der Schlag (ganz, ab 0) unter dem Zeiger: x über die Breite ist der ganze Song mit `total` Schlägen. */
export const beatAt = (fraction, total) => Math.max(0, Math.min(total - 1, Math.floor(Math.max(0, Math.min(1, fraction)) * total)));

/** Klick und Ziehen auf `canvas` setzen den Cursor: set(beats, final) — final beim Loslassen (dann schickt der Aufrufer sofort). */
export function attachCursor(canvas, total, set) {
  let dragging = false;
  const beats = (e) => {
    const r = canvas.getBoundingClientRect();
    return beatAt((e.clientX - r.left) / r.width, total());
  };
  canvas.addEventListener('pointerdown', (e) => {
    if (!total()) return;
    dragging = true;
    canvas.setPointerCapture(e.pointerId);
    set(beats(e), false);
  });
  canvas.addEventListener('pointermove', (e) => { if (dragging) set(beats(e), false); });
  const end = (e) => {
    if (!dragging) return;
    dragging = false;
    set(beats(e), true);
  };
  canvas.addEventListener('pointerup', end);
  canvas.addEventListener('pointercancel', end);
}
