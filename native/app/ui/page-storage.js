// Was die Seiten der App im Speicher der WebView halten, für beide Seiten an einer Stelle: die Sprache (backingtrack.lang, die Wahl gilt für
// jede Seite), die Stellung des Schalters "Würfel" (einfach, mittel, reich: backingtrack.richness) und den Speicher, in dem layout-state.js das Layout merkt.
import { detectLanguage } from './i18n/index.js';

const LANG_KEY = 'backingtrack.lang';
const RICHNESS_KEY = 'backingtrack.richness';

// Schon der Zugriff auf localStorage kann werfen (gesperrter Speicher); null speichert nichts
export const layoutStorage = (() => { try { return localStorage; } catch { return null; } })();

// die gemerkte Sprache, sonst die des Browsers
export function readLang() {
  try {
    const saved = localStorage.getItem(LANG_KEY);
    if (saved === 'de' || saved === 'en') return saved;
  } catch { /* Speicher gesperrt: Browsersprache */ }
  return detectLanguage(navigator.language);
}

export function saveLang(lang) {
  try { localStorage.setItem(LANG_KEY, lang); } catch { /* ohne Speicher gilt die Wahl nur bis zum Neuladen */ }
}

// die gemerkte Stellung des Schalters "Würfel" als Wert von 0 bis 100 (einfach 0, mittel 50, reich 100; die Sitzung kennt ihn nur bis zum Neustart), sonst null
export function readRichness() {
  try {
    const saved = localStorage.getItem(RICHNESS_KEY);
    const n = Number(saved);
    if (saved !== null && Number.isInteger(n) && n >= 0 && n <= 100) return n;
  } catch { /* Speicher gesperrt: nichts gemerkt */ }
  return null;
}

export function saveRichness(value) {
  try { localStorage.setItem(RICHNESS_KEY, String(value)); } catch { /* ohne Speicher gilt die Wahl nur bis zum Neuladen */ }
}
