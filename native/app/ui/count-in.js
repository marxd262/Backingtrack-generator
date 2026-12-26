// Der Einzähler: ein Schalter, der für jede Seite gilt und im Speicher der WebView bleibt. Gezählt wird in der Hülle (native/PROTOKOLL.md Abschnitt 7,
// `countIn` in playSession und playFile); die Seite sagt nur beim Start, ob.
const KEY = 'btg.countIn';
const read = () => { try { return localStorage.getItem(KEY) === 'on'; } catch { return false; } }; // Speicher gesperrt: aus
let on = read();

export const countIn = () => on;

export function initCountIn(...buttons) {
  const show = () => { for (const b of buttons) b.setAttribute('aria-pressed', String(on)); };
  for (const b of buttons) {
    b.addEventListener('click', () => {
      on = !on;
      try { localStorage.setItem(KEY, on ? 'on' : 'off'); } catch { /* ohne Speicher gilt die Wahl nur bis zum Neuladen */ }
      show();
    });
  }
  show();
  addEventListener('pageshow', (e) => { if (e.persisted) { on = read(); show(); } }); // über „Zurück“ wiedergeholt: auf einer anderen Seite kann er umgestellt sein
}
