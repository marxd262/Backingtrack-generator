// Anhang zum Entwurf 2026-12-09-akkordauswahl-design.md: die Regeln der geführten Akkordauswahl als laufender Code, so wie die Skizze zum Anklicken
// sie hatte (dort `engine.js`). Vorlage für die Tabellen des Kerns und für die deutschen Wortlaute, und die Quelle der eingefrorenen Erwartungen
// (Abschnitt „Prüfung“). Kein Teil der App. Ein Browser-Skript: es legt `Engine` an `self` ab (das Repository ist "type": "module", `require` geht
// also nicht; in Node: `new Function('self', text)(g)` und dann `g.Engine`).
// Was hier steht, sind Setzungen zum Korrigieren: Gruppen je Stufe, geliehene Akkorde je Skalenart, Punkte der Reihenfolge, Wortlaute.
// Nicht maßgeblich: die Schreibweise von Tönen und die Stufen (beides schreibt der Kern) und Nachbarn, die die Tonart nicht kennt (`known` gibt hier null).
(function (root) {
  const ROOTS = ['C', 'Db', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B'];
  const LETTERS = 'CDEFGAB';
  const LETTER_PC = [0, 2, 4, 5, 7, 9, 11];
  const NUM = ['I', 'II', 'III', 'IV', 'V', 'VI', 'VII'];
  const SYMBOL = { maj: '', min: 'm', dim: 'dim' };
  // Akkordarten wie in native/core/data/music.json (chords): Symbol, auf welchem Grundakkord sie stehen dürfen, Töne (Halbtöne über dem Grundton und der
  // Buchstabe, auf dem jeder geschrieben wird). Name und Klang jeder Art stehen bei den Texten (`chord.<Art>`, `sound.<Art>`).
  const TYPES = [
    ['maj', '', ['maj'], [0, 4, 7], [0, 2, 4]],
    ['min', 'm', ['min'], [0, 3, 7], [0, 2, 4]],
    ['dim', 'dim', ['dim'], [0, 3, 6], [0, 2, 4]],
    ['aug', 'aug', ['maj'], [0, 4, 8], [0, 2, 4]],
    ['sus2', 'sus2', ['maj', 'min'], [0, 2, 7], [0, 1, 4]],
    ['sus4', 'sus4', ['maj', 'min'], [0, 5, 7], [0, 3, 4]],
    ['power', '5', ['maj', 'min', 'dim'], [0, 7], [0, 4]],
    ['dom7', '7', ['maj'], [0, 4, 7, 10], [0, 2, 4, 6]],
    ['maj7', 'maj7', ['maj'], [0, 4, 7, 11], [0, 2, 4, 6]],
    ['min7', 'm7', ['min'], [0, 3, 7, 10], [0, 2, 4, 6]],
    ['m7b5', 'm7b5', ['dim'], [0, 3, 6, 10], [0, 2, 4, 6]],
    ['dim7', 'dim7', ['dim'], [0, 3, 6, 9], [0, 2, 4, 6]],
    ['maj6', '6', ['maj'], [0, 4, 7, 9], [0, 2, 4, 5]],
    ['min6', 'm6', ['min'], [0, 3, 7, 9], [0, 2, 4, 5]],
    ['add9', 'add9', ['maj'], [0, 4, 7, 14], [0, 2, 4, 1]],
    ['dom9', '9', ['maj'], [0, 4, 7, 10, 14], [0, 2, 4, 6, 1]],
    ['min9', 'm9', ['min'], [0, 3, 7, 10, 14], [0, 2, 4, 6, 1]],
    ['maj9', 'maj9', ['maj'], [0, 4, 7, 11, 14], [0, 2, 4, 6, 1]],
  ].map(([id, symbol, on, semis, letters]) => ({ id, symbol, on, semis, letters }));

  // fn je Stufe: home = kommt an, move = führt weiter, tension = Spannung. mark: die Stufe, die der Skalenart ihre Farbe gibt (-1: keine).
  // type: zählt die Skalenart für die Zusätze „heller“ und „dunkler“ als Moll oder als Dur.
  // extra: geliehen, aber zur Tonart gezählt (wie heute die Dur-Dominante in Moll). outside: die Gruppe „von außerhalb“; `why` nennt den Satz
  // (`borrowed.<why>`) und das kurze Wort (`word.borrowed.<why>`).
  const MODES = {
    minor: { type: 'minor', steps: [0, 2, 3, 5, 7, 8, 10], q: ['min', 'dim', 'maj', 'min', 'min', 'maj', 'maj'], fn: ['home', 'tension', 'home', 'move', 'tension', 'move', 'move'], mark: -1,
      extra: [{ deg: 4, semis: 7, q: 'maj', fn: 'tension', why: 'lead' }],
      outside: [{ deg: 3, semis: 5, q: 'maj', fn: 'move', why: 'dorianSixth' }, { deg: 1, semis: 1, q: 'maj', fn: 'tension', why: 'flatTwo' }] },
    major: { type: 'major', steps: [0, 2, 4, 5, 7, 9, 11], q: ['maj', 'min', 'min', 'maj', 'maj', 'min', 'dim'], fn: ['home', 'move', 'home', 'move', 'tension', 'home', 'tension'], mark: -1,
      extra: [],
      outside: [{ deg: 6, semis: 10, q: 'maj', fn: 'move', why: 'flatSeven' }, { deg: 3, semis: 5, q: 'min', fn: 'move', why: 'minorFour' },
        { deg: 5, semis: 8, q: 'maj', fn: 'move', why: 'flatSix' }, { deg: 1, semis: 2, q: 'maj', fn: 'tension', why: 'secondary' }] },
    dorian: { type: 'minor', steps: [0, 2, 3, 5, 7, 9, 10], q: ['min', 'min', 'maj', 'maj', 'min', 'dim', 'maj'], fn: ['home', 'move', 'home', 'move', 'tension', 'tension', 'move'], mark: 3,
      extra: [],
      outside: [{ deg: 4, semis: 7, q: 'maj', fn: 'tension', why: 'lead' }, { deg: 5, semis: 8, q: 'maj', fn: 'move', why: 'flatSixMinor' }] },
    phrygian: { type: 'minor', steps: [0, 1, 3, 5, 7, 8, 10], q: ['min', 'maj', 'maj', 'min', 'dim', 'maj', 'min'], fn: ['home', 'tension', 'home', 'move', 'tension', 'move', 'move'], mark: 1,
      extra: [],
      outside: [{ deg: 0, semis: 0, q: 'maj', fn: 'home', why: 'majorTonic' }, { deg: 4, semis: 7, q: 'min', fn: 'tension', why: 'minorFive' }] },
    lydian: { type: 'major', steps: [0, 2, 4, 6, 7, 9, 11], q: ['maj', 'maj', 'min', 'dim', 'maj', 'min', 'min'], fn: ['home', 'move', 'home', 'tension', 'tension', 'home', 'move'], mark: 1,
      extra: [],
      outside: [{ deg: 3, semis: 5, q: 'maj', fn: 'move', why: 'plainFour' }, { deg: 1, semis: 2, q: 'min', fn: 'move', why: 'plainTwo' }] },
    mixolydian: { type: 'major', steps: [0, 2, 4, 5, 7, 9, 10], q: ['maj', 'min', 'dim', 'maj', 'min', 'min', 'maj'], fn: ['home', 'move', 'tension', 'move', 'tension', 'home', 'move'], mark: 6,
      extra: [],
      outside: [{ deg: 4, semis: 7, q: 'maj', fn: 'tension', why: 'lead' }, { deg: 2, semis: 3, q: 'maj', fn: 'move', why: 'flatThree' }] },
  };
  // der Ton, der die Skalenart von Moll oder Dur unterscheidet: seine Stufe in der Tonleiter (ab 0)
  const MARK_STEP = { dorian: 5, phrygian: 1, lydian: 3, mixolydian: 6 };

  const pcOf = (n) => (LETTER_PC[LETTERS.indexOf(n[0])] + (n.slice(1).match(/#/g) || []).length - (n.slice(1).match(/b/g) || []).length + 12) % 12;
  // der Ton pc, geschrieben auf dem Buchstaben letter (0 = C): F# oder Gb entscheidet der Buchstabe
  const spell = (letter, pc) => {
    const i = ((letter % 7) + 7) % 7;
    const d = ((((pc - LETTER_PC[i]) % 12) + 18) % 12) - 6;
    return LETTERS[i] + (d > 0 ? '#'.repeat(d) : 'b'.repeat(-d));
  };
  // einfache Namen statt doppelter Vorzeichen (Bbb -> A); die App schreibt ihre Töne selbst
  const simple = (n, pc) => (/##|bb|^Cb|^Fb|^E#|^B#/.test(n) ? ROOTS[((pc % 12) + 12) % 12] : n);
  const roman = (deg, semis, q) => {
    const d = semis - MODES.major.steps[deg];
    return (d < 0 ? 'b' : d > 0 ? '#' : '') + (q === 'maj' ? NUM[deg] : NUM[deg].toLowerCase()) + (q === 'dim' ? '°' : '');
  };

  // alle Kandidaten einer Tonart: { inKey, outside }, jeder mit Name, Stufe, Tönen, Gruppe
  function chordsOf(key) {
    const m = MODES[key.mode];
    const rootPc = pcOf(key.root);
    const L = LETTERS.indexOf(key.root[0]);
    const make = (deg, semis, q, fn, more) => {
      const pc = (rootPc + semis) % 12;
      const name = simple(spell(L + deg, pc), pc);
      const Lr = LETTERS.indexOf(name[0]);
      const [third, fifth] = [pc + (q === 'maj' ? 4 : 3), pc + (q === 'dim' ? 6 : 7)];
      const tones = [name, simple(spell(Lr + 2, third), third), simple(spell(Lr + 4, fifth), fifth)];
      return { deg, semis, q, fn: q === 'dim' ? 'tension' : fn, pc, root: name, tones, name: name + SYMBOL[q], roman: roman(deg, semis, q), ...more };
    };
    const inKey = m.steps.map((s, d) => make(d, s, m.q[d], m.fn[d], { mark: m.mark === d }));
    for (const e of m.extra) inKey.push(make(e.deg, e.semis, e.q, e.fn, { why: e.why, borrowed: true }));
    const outside = m.outside.map((e) => make(e.deg, e.semis, e.q, e.fn, { why: e.why, outside: true }));
    return { inKey, outside };
  }

  function motion(a, b) {
    const d = (b.pc - a.pc + 12) % 12;
    if (d === 0) return a.q === b.q ? 'same' : 'sameRoot';
    return d === 5 ? 'fifthDown' : d === 7 ? 'fifthUp' : d <= 2 ? 'stepUp' : d >= 10 ? 'stepDown' : d === 6 ? 'tritone' : d <= 4 ? 'thirdUp' : 'thirdDown';
  }
  const common = (a, b) => a.tones.filter((t) => b.tones.some((u) => pcOf(u) === pcOf(t)));

  // Reihenfolge: oben steht, was nach dem Akkord davor am nächsten liegt
  const MOTION_SCORE = { fifthDown: 5, stepUp: 4, stepDown: 4, fifthUp: 3, thirdUp: 3, thirdDown: 3, sameRoot: 1, same: 0, tritone: 0 };
  const FLOW = { 'tension>home': 3, 'move>tension': 1, 'home>move': 1, 'move>home': 1, 'tension>tension': -1 };
  function score(x, prev, next) {
    let s = 0;
    if (prev) s += MOTION_SCORE[motion(prev, x)] + (FLOW[`${prev.fn}>${x.fn}`] || 0);
    if (x.q === 'dim') s -= 3;
    if (x.fn === 'tension' && x.q === 'min') s -= 0.5; // die weiche Spannung steht hinter der mit Leitton
    if (next) s += x.fn === 'tension' && next.fn === 'home' ? 1 : motion(x, next) === 'fifthDown' ? 1 : 0;
    return s;
  }

  // ---------- Texte: jeder Satz hat einen Schlüssel, seine Werte stehen in { } ----------
  // Die Regeln unten geben Gründe als { key, params } zurück; ein Wert darf selbst ein Grund sein (er wird eingesetzt) oder eine Liste
  // (mit ", " verbunden). So soll es der Kern der Seite sagen, und diese Tabelle ist die Vorlage der deutschen Texte der App (dort mit dem
  // Vorsatz `guide.`). `chord.<Art>` und die Namen der Skalenarten gibt es in der App schon unter eigenen Schlüsseln.
  const TEXTS = {
    'group.home': 'kommt an', 'group.move': 'führt weiter', 'group.tension': 'Spannung', 'group.outside': 'von außerhalb',
    'group.home.hint': 'Akkorde, bei denen die Folge zur Ruhe kommt.',
    'group.move.hint': 'Akkorde, die von der Ruhe wegführen, ohne zu drängen.',
    'group.tension.hint': 'Akkorde, die zurück zum Grundakkord drängen.',
    'group.outside.hint': 'Akkorde mit einem Ton, der nicht zur Tonleiter gehört. Sie bringen eine eigene Farbe.',
    'mode.minor': 'Moll', 'mode.major': 'Dur', 'mode.dorian': 'Dorisch', 'mode.phrygian': 'Phrygisch', 'mode.lydian': 'Lydisch', 'mode.mixolydian': 'Mixolydisch',
    'adj.dorian': 'dorisch', 'adj.phrygian': 'phrygisch', 'adj.lydian': 'lydisch', 'adj.mixolydian': 'mixolydisch',
    'keyName': '{root}-{mode}',
    // das kurze Wort der Zeile und sein Zusatz
    'word.stays': 'bleibt', 'word.awkward': 'sperrig', 'word.home': 'kommt an', 'word.resolves': 'löst auf', 'word.move': 'führt weiter', 'word.tension': 'Spannung',
    'word.typical': 'typisch {adj}', 'word.brighter': 'heller', 'word.darker': 'dunkler', 'word.softer': 'weicher', 'word.soft': 'weich',
    'word.unknown': 'von einem Baustein',
    'word.borrowed.lead': 'Spannung', 'word.borrowed.dorianSixth': 'heller', 'word.borrowed.flatTwo': 'düster', 'word.borrowed.flatSeven': 'rockig',
    'word.borrowed.minorFour': 'wehmütig', 'word.borrowed.flatSix': 'dunkel, weit', 'word.borrowed.secondary': 'zieht zur V', 'word.borrowed.flatSixMinor': 'dunkler',
    'word.borrowed.majorTonic': 'spanisch', 'word.borrowed.minorFive': 'weicher', 'word.borrowed.plainFour': 'vertraut', 'word.borrowed.plainTwo': 'weicher',
    'word.borrowed.flatThree': 'bluesig',
    // Teil 1: der Schritt vom Akkord davor
    'stay.none': 'Kein Ton bleibt liegen', 'stay.one': 'Ein Ton bleibt liegen ({tones})', 'stay.two': 'Zwei Töne bleiben liegen ({tones})',
    'step.same': '{to} noch einmal: Der Akkord bleibt einfach länger stehen.',
    'step.sameRoot': '{from} → {to}: Derselbe Grundton, aber ein anderer Akkord darauf. Die Farbe kippt, der Ort bleibt.',
    'step.fifthDown': '{from} → {to}: Der Grundton fällt eine Quinte ({fromRoot} → {toRoot}). Das ist der stärkste Zug zwischen zwei Akkorden.',
    'step.fifthUp': '{from} → {to}: Der Grundton steigt eine Quinte ({fromRoot} → {toRoot}). Das öffnet die Folge, wie eine Frage.',
    'step.stepUp': '{from} → {to}: Die Grundtöne sind Nachbarn, es geht einen Schritt hinauf. {stay}, das schiebt an.',
    'step.stepDown': '{from} → {to}: Die Grundtöne sind Nachbarn, es geht einen Schritt hinab. {stay}, das klingt nach Nachgeben.',
    'step.tritone': '{from} → {to}: Die Grundtöne liegen so weit auseinander, wie es geht. Das klingt kantig und fremd.',
    'step.third': '{from} → {to}: {stay}. Der Wechsel ist weich, eher eine neue Farbe als ein neuer Ort.',
    'step.thirdFar': '{from} → {to}: Der Grundton springt eine Terz. {stay}: ein deutlicher Farbwechsel.',
    // Teil 2: die Rolle in der Tonart
    'role.tonic': '{name} ist der Grundakkord von {key}: Hier ist die Folge zu Hause.',
    'role.resolved': 'Die Spannung von {from} löst sich auf.',
    'role.relatedBrighter': '{name} ist mit dem Grundakkord {tonic} eng verwandt (gemeinsame Töne: {tones}). Er klingt nach Ankommen, nur heller.',
    'role.relatedDarker': '{name} ist mit dem Grundakkord {tonic} eng verwandt (gemeinsame Töne: {tones}). Er klingt nach Ankommen, nur dunkler.',
    'role.move': '{name} führt vom Grundakkord {tonic} weg, ohne zu drängen: Danach kann es in jede Richtung weitergehen.',
    'role.tension': '{name} drängt zurück zum Grundakkord {tonic}.',
    'role.pullLead': 'Sein {tone} liegt einen Halbton unter dem {tonicNote} und zieht dorthin.',
    'role.pullRoot': 'Sein Grundton liegt einen Halbton über dem {tonicNote} und fällt dorthin.',
    'role.pullNone': 'Aber sanft: Ihm fehlt ein Ton, der einen Halbton neben dem {tonicNote} liegt.',
    'role.mark': 'Er enthält das {tone}, den Ton, der {mode} seine eigene Farbe gibt.',
    'role.markThis': 'Dieser Ton gibt {mode} seine eigene Farbe.',
    'role.dim': '{name} ist ein verminderter Akkord: Er klingt instabil und will sofort weiter. Sparsam einsetzen.',
    'role.unknown': '{name} hat ein Baustein gesetzt; die Liste bietet diesen Akkord sonst nicht an.',
    'borrowed.lead': '{name} gehört nicht ganz zur Tonleiter: Sein {third} ist geliehen. Es liegt einen Halbton unter dem {tonicNote} und zieht stark dorthin. Stärker drängt kein Akkord zum {tonic} zurück.',
    'borrowed.dorianSixth': '{name} gehört nicht zur Tonleiter: Sein {third} liegt einen Halbton höher als in {key} üblich. Das hellt Moll auf (die dorische Farbe).',
    'borrowed.flatTwo': '{name} gehört nicht zur Tonleiter: Sein Grundton liegt nur einen Halbton über dem {tonicNote} und fällt dorthin zurück. Klingt düster (die phrygische Farbe).',
    'borrowed.flatSeven': '{name} gehört nicht zur Tonleiter: Er ist aus dem gleichnamigen Moll geliehen. Klingt rockig und offen.',
    'borrowed.minorFour': '{name} ist die IV in Moll statt Dur: Sein {third} sinkt einen Halbton zum {fifth} des Grundakkords. Klingt wehmütig.',
    'borrowed.flatSix': '{name} gehört nicht zur Tonleiter: Er ist aus dem gleichnamigen Moll geliehen. Klingt dunkel und weit, wie ein Szenenwechsel.',
    'borrowed.secondary': '{name} gehört nicht zur Tonleiter: Sein {third} zieht einen Halbton hinauf zum Grundton von {target}. Er will also dorthin weiter.',
    'borrowed.flatSixMinor': '{name} gehört nicht zur Tonleiter: Er ist aus dem natürlichen Moll geliehen und nimmt Dorisch seinen hellen Ton. Klingt dunkler.',
    'borrowed.majorTonic': '{name} ist der Grundakkord in Dur statt Moll. Mit der phrygischen Tonleiter darüber klingt das spanisch.',
    'borrowed.minorFive': '{name} ersetzt den verminderten Akkord auf der fünften Stufe: aus dem natürlichen Moll geliehen, weicher und weniger kantig.',
    'borrowed.plainFour': '{name} ist die gewohnte IV aus Dur. Sie nimmt Lydisch seinen schwebenden Ton und klingt vertraut.',
    'borrowed.plainTwo': '{name} ist die ii aus Dur (Moll statt Dur): weicher, die lydische Schwebe tritt zurück.',
    'borrowed.flatThree': '{name} gehört nicht zur Tonleiter: Er ist aus dem gleichnamigen Moll geliehen. Klingt bluesig und rau.',
    // Teil 3: was danach kommt
    'next.loop': 'Die Folge läuft im Kreis, danach kommt wieder {to}: {tail}', 'next.then': 'Danach kommt {to}: {tail}',
    'tail.same': 'derselbe Akkord, er steht dann doppelt so lang.', 'tail.resolves': 'Dort löst sich die Spannung auf, ein runder Schluss.',
    'tail.sameRoot': 'derselbe Grundton in anderer Farbe.', 'tail.fifthDown': 'ein Quintfall, ein starker Übergang.', 'tail.fifthUp': 'es öffnet sich noch einmal.',
    'tail.stepUp': 'ein Schritt hinauf, das fließt.', 'tail.stepDown': 'ein Schritt hinab, das fließt.', 'tail.third': 'ein weicher Wechsel.', 'tail.tritone': 'ein harter Sprung.',
    // die Akkordarten: Kopf, Klang (ein Satz je Art), und was ihre Töne in der Tonart tun
    'kind.head': '{name} · {kind} ({tones}):',
    'sound.maj': 'Der Grundakkord: drei Töne, nichts dazu.', 'sound.min': 'Der Grundakkord: drei Töne, nichts dazu.',
    'sound.dim': 'Der Grundakkord dieser Stufe: instabil, will sofort weiter.',
    'sound.aug': 'Dur mit erhöhter Quinte: schwebt unruhig und will weiter.',
    'sound.sus2': 'Die Terz fehlt, dafür steht die Sekunde: offen und schwebend, weder Dur noch Moll.',
    'sound.sus4': 'Die Terz fehlt, dafür steht die Quarte: Sie reibt und will zurück zur Terz. Schön, wenn danach der Grundakkord kommt.',
    'sound.power': 'Nur Grundton und Quinte: weder Dur noch Moll, druckvoll, verträgt Verzerrung.',
    'sound.dom7': 'Dur mit kleiner Septime: Sie reibt sich mit der Terz. Das klingt bluesig und drängt weiter.',
    'sound.maj7': 'Dur mit großer Septime: weich und verträumt, etwas jazzig.',
    'sound.min7': 'Moll mit kleiner Septime: weicher und wärmer als der reine Mollakkord.',
    'sound.m7b5': 'Vermindert mit kleiner Septime: weniger kantig als der verminderte Dreiklang.',
    'sound.dim7': 'Vier Töne im gleichen Abstand: so unruhig, wie es geht. Will sofort weiter.',
    'sound.maj6': 'Freundlich und rund, etwas altmodisch (Country, Swing).',
    'sound.min6': 'Bittersüß, etwas geheimnisvoll.',
    'sound.add9': 'Ein Ton mehr obendrauf: glitzert, ohne die Richtung zu ändern.',
    'sound.dom9': 'Septakkord mit None: satt und funkig.',
    'sound.min9': 'Moll mit Septime und None: sehr weich, schwebend.',
    'sound.maj9': 'Dur mit großer Septime und None: weich und offen, der Klang von Jazz und LoFi.',
    'fits.all': 'Alle Töne gehören zur Tonleiter: fügt sich ein.',
    'fits.outsideOne': 'Sein {tone} gehört nicht zur Tonleiter von {key}. Das fällt auf: bewusst einsetzen.',
    'fits.outsideMany': '{tones} gehören nicht zur Tonleiter von {key}. Das fällt auf: bewusst einsetzen.',
    'fits.same': 'Bringt keinen weiteren fremden Ton mit: so nah an der Tonart wie {chord} selbst.',
    'fits.dominant': 'Auf diesem Akkord verstärkt die Septime den Zug zurück zum {tonic}.',
    // nur für die Skizze: die Namen der Akkordarten (die App hat ihre eigenen unter `chord.<Art>`)
    'chord.maj': 'Dur-Dreiklang', 'chord.min': 'Moll-Dreiklang', 'chord.dim': 'Verminderter Dreiklang', 'chord.aug': 'Übermäßiger Dreiklang', 'chord.sus2': 'Sus2',
    'chord.sus4': 'Sus4', 'chord.power': 'Powerchord', 'chord.dom7': 'Septakkord', 'chord.maj7': 'Major-7', 'chord.min7': 'Mollseptakkord', 'chord.m7b5': 'Halbvermindert',
    'chord.dim7': 'Verminderter Septakkord', 'chord.maj6': 'Dur mit Sexte', 'chord.min6': 'Moll mit Sexte', 'chord.add9': 'Dur mit None', 'chord.dom9': 'Nonenakkord',
    'chord.min9': 'Moll-Nonenakkord',
    'chord.maj9': 'Dur mit großer Septime und None',
  };
  const R = (key, params) => (params ? { key, params } : { key });
  // ein Grund als Text: die Werte eingesetzt, ein Grund als Wert zuerst selbst zu Text gemacht, eine Liste mit ", " verbunden
  const render = (r) => TEXTS[r.key].replace(/\{(\w+)\}/g, (_, name) => {
    const v = r.params[name];
    return Array.isArray(v) ? v.join(', ') : v && typeof v === 'object' ? render(v) : v;
  });
  // ein Absatz: seine Gründe als Sätze hintereinander
  const paragraph = (reasons) => reasons.map(render).join(' ');

  // das kurze Wort der Zeile: ein Schlüssel, dazu höchstens ein Zusatz
  function words(x, prev, key) {
    const m = MODES[key.mode];
    if (prev && motion(prev, x) === 'same') return [R('word.stays')];
    if (x.q === 'dim') return [R('word.awkward')];
    if (x.outside) return [R(`word.borrowed.${x.why}`)];
    const base = R(x.fn === 'home' ? (prev && prev.fn === 'tension' ? 'word.resolves' : 'word.home') : x.fn === 'move' ? 'word.move' : 'word.tension');
    let mod = null;
    if (x.mark) mod = R('word.typical', { adj: R(`adj.${key.mode}`) });
    else if (x.fn === 'home' && x.deg !== 0) mod = x.q === 'maj' ? (m.type === 'minor' ? R('word.brighter') : null) : (m.type === 'major' ? R('word.darker') : null);
    else if (x.fn === 'move' && x.q === 'min') mod = R(m.type === 'minor' ? 'word.darker' : 'word.softer');
    else if (x.fn === 'tension' && x.q === 'min') mod = R('word.soft');
    return mod ? [base, mod] : [base];
  }

  const stay = (a, b) => {
    const k = common(a, b);
    return k.length === 0 ? R('stay.none') : R(k.length === 1 ? 'stay.one' : 'stay.two', { tones: k }); // drei gemeinsame Töne hieße: derselbe Akkord (step.same)
  };
  // Teil 1: der Schritt vom Akkord davor
  function stepReasons(p, x) {
    const names = { from: p.name, to: x.name };
    const roots = { ...names, fromRoot: p.root, toRoot: x.root };
    switch (motion(p, x)) {
      case 'same': return [R('step.same', { to: x.name })];
      case 'sameRoot': return [R('step.sameRoot', names)];
      case 'fifthDown': return [R('step.fifthDown', roots)];
      case 'fifthUp': return [R('step.fifthUp', roots)];
      case 'stepUp': return [R('step.stepUp', { ...names, stay: stay(p, x) })];
      case 'stepDown': return [R('step.stepDown', { ...names, stay: stay(p, x) })];
      case 'tritone': return [R('step.tritone', names)];
      default: return [R(common(p, x).length === 2 ? 'step.third' : 'step.thirdFar', { ...names, stay: stay(p, x) })];
    }
  }
  // Teil 2 für geliehene Akkorde: die Werte ihres Satzes (woher der fremde Ton kommt und was er tut)
  const BORROWED = {
    lead: (x, c) => ({ name: x.name, third: x.tones[1], tonicNote: c.key.root, tonic: c.tonic.name }),
    dorianSixth: (x, c) => ({ name: x.name, third: x.tones[1], key: c.keyName }),
    flatTwo: (x, c) => ({ name: x.name, tonicNote: c.key.root }),
    flatSeven: (x) => ({ name: x.name }),
    minorFour: (x, c) => ({ name: x.name, third: x.tones[1], fifth: c.tonic.tones[2] }),
    flatSix: (x) => ({ name: x.name }),
    secondary: (x, c) => ({ name: x.name, third: x.tones[1], target: c.inKey[4].name }),
    flatSixMinor: (x) => ({ name: x.name }),
    majorTonic: (x) => ({ name: x.name }),
    minorFive: (x) => ({ name: x.name }),
    plainFour: (x) => ({ name: x.name }),
    plainTwo: (x) => ({ name: x.name }),
    flatThree: (x) => ({ name: x.name }),
  };
  // Teil 2: die Rolle in der Tonart
  function roleReasons(x, prev, c) {
    if (x.why) return [R(`borrowed.${x.why}`, BORROWED[x.why](x, c))];
    if (x.q === 'dim') return [R('role.dim', { name: x.name })];
    const T = c.tonic;
    const mode = R(`mode.${c.key.mode}`);
    const mark = x.mark ? [R('role.mark', { tone: c.markNote, mode })] : [];
    if (x.deg === 0) return [R('role.tonic', { name: x.name, key: c.keyName }), ...(prev && prev.fn === 'tension' && motion(prev, x) !== 'same' ? [R('role.resolved', { from: prev.name })] : [])];
    if (x.fn === 'home') return [R(x.q === 'maj' ? 'role.relatedBrighter' : 'role.relatedDarker', { name: x.name, tonic: T.name, tones: common(x, T) })];
    if (x.fn === 'move') return [R('role.move', { name: x.name, tonic: T.name }), ...mark];
    const lead = x.tones.find((t) => pcOf(t) === (c.tonicPc + 11) % 12);
    const upper = x.tones.find((t) => pcOf(t) === (c.tonicPc + 1) % 12);
    const tonicNote = c.key.root;
    // ein Ton einen Halbton über dem Grundton der Tonart ist bei den Kandidaten immer der Grundton des Akkords (bII in Phrygisch)
    const pull = lead ? R('role.pullLead', { tone: lead, tonicNote }) : upper ? R('role.pullRoot', { tonicNote }) : R('role.pullNone', { tonicNote });
    return [R('role.tension', { name: x.name, tonic: T.name }), pull, ...(x.mark && upper === c.markNote ? [R('role.markThis', { mode })] : mark)];
  }
  // Teil 3: was danach kommt (beim Anfügen der erste Akkord, weil die Folge im Kreis läuft)
  function nextReasons(x, next, loop) {
    const mo = motion(x, next);
    const tail = mo === 'same' ? 'same' : x.fn === 'tension' && next.fn === 'home' ? 'resolves' : mo === 'thirdUp' || mo === 'thirdDown' ? 'third' : mo;
    return [R(loop ? 'next.loop' : 'next.then', { to: next.name, tail: R(`tail.${tail}`) })];
  }

  // Die Liste für eine Stelle: prev und next sind Akkorde der Folge (oder null), loop: next ist der Anfang der Folge.
  // Je Zeile: group, words (das kurze Wort als Schlüssel), explain (bis zu drei Absätze, jeder eine Liste von Gründen), types (die Akkordarten, je mit
  // tones, out und explain); dazu für die Skizze dasselbe als fertiger Text (word, text).
  function candidates(key, prev, next, loop) {
    const m = MODES[key.mode];
    const { inKey, outside } = chordsOf(key);
    const tonicPc = pcOf(key.root);
    const keyName = R('keyName', { root: key.root, mode: R(`mode.${key.mode}`) });
    const c = { key, m, inKey, tonic: inKey[0], tonicPc, keyName, markNote: '' };
    const markStep = MARK_STEP[key.mode];
    if (markStep !== undefined) c.markNote = simple(spell(LETTERS.indexOf(key.root[0]) + markStep, tonicPc + m.steps[markStep]), tonicPc + m.steps[markStep]);
    // Eine Akkordart auf dem Akkord x: Kopf und Klang, und was ihre Töne in dieser Tonart tun. out: Töne, die sie dem Grundakkord hinzufügt
    // und die nicht zur Tonleiter gehören (die Taste wird dann wie „von außerhalb“ gezeichnet)
    const scale = m.steps.map((s) => (tonicPc + s) % 12);
    const typeOf = (x, t) => {
      const Lr = LETTERS.indexOf(x.root[0]);
      const tones = t.semis.map((s, i) => simple(spell(Lr + t.letters[i], x.pc + s), x.pc + s));
      const out = tones.filter((n) => !scale.includes(pcOf(n)) && !x.tones.some((u) => pcOf(u) === pcOf(n)));
      const plain = t.semis.length === 3 && t.id === x.q;
      const explain = [[R('kind.head', { name: x.root + t.symbol, kind: R(`chord.${t.id}`), tones }), R(`sound.${t.id}`)]];
      if (out.length) explain.push([out.length === 1 ? R('fits.outsideOne', { tone: out[0], key: keyName }) : R('fits.outsideMany', { tones: out, key: keyName })]);
      else if (!plain && t.id !== 'power') explain.push([tones.every((n) => scale.includes(pcOf(n))) ? R('fits.all') : R('fits.same', { chord: x.name })]);
      if ((t.id === 'dom7' || t.id === 'dom9') && x.semis === 7) explain.push([R('fits.dominant', { tonic: c.tonic.name })]);
      return { ...t, name: x.root + t.symbol, tones, out, explain, text: explain.map(paragraph) };
    };
    const row = (x) => {
      const explain = [prev ? stepReasons(prev, x) : null, roleReasons(x, prev, c), next ? nextReasons(x, next, loop) : null].filter(Boolean);
      const w = words(x, prev, key);
      return {
        ...x,
        group: x.outside ? 'outside' : x.fn,
        words: w,
        word: w.map(render).join(', '),
        score: score(x, prev, next),
        explain,
        text: explain.map(paragraph),
        types: TYPES.filter((t) => t.on.includes(x.q)).map((t) => typeOf(x, t)),
      };
    };
    const sorted = (list) => list.map(row).sort((a, b) => b.score - a.score || a.deg - b.deg);
    return { inKey: sorted(inKey), outside: sorted(outside), keyName: render(keyName) };
  }
  // ein Akkord der Folge { pc, q } mit dem, was die Regeln von ihm wissen müssen (Gruppe, Töne); einer, den die Tonart nicht kennt: null
  function known(key, chord) {
    const { inKey, outside } = chordsOf(key);
    return [...inKey, ...outside].find((x) => x.pc === chord.pc && x.q === chord.q) || null;
  }

  const api = { ROOTS, MODES, TYPES, TEXTS, render, chordsOf, candidates, known, motion, pcOf };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.Engine = api;
})(typeof self !== 'undefined' ? self : this);
