// Groove DNA: a loop is taken as what it is, and simple controls move away from it and back. Nothing is drawn by lot twice: the same setting always gives the same notes, so a knob turned back brings the loop back.
const DNA = [["density", "Density", `Fewer or more ${ONLY === "kick" ? "kicks" : "bass notes"}`, -1], ["energy", "Energy", "Softer, or harder with bursts at the ends of bars", -1], ["complexity", "Complexity", ONLY === "kick" ? "Plainer, or more cuts and shifted hits" : "Plainer, or more pitches and cuts", -1], ["vary", "Variation", "How far the later bars answer the first", 0], ["random", "Random", "How much may be missing or moved at each turn", 0]];
const dna = { base: null, out: null, seed: 1, set: { density: 0, energy: 0, complexity: 0, vary: 0, random: 0 } }; let dnaKnobs = [];
/** Pitches each style likes above its root. */
const SCALES = { "Progressive": [0, 3, 5, 7], "Twilight": [0, 1, 3, 6, 12], "Forest": [0, 3, 5, -2, 1], "Darkpsy": [0, 1, 6, -2, 1], "Hi-Tech": [0, 12, 12, 7, 3], "Psycore": [0, 1, 6, 12, 11], "Hypnotic": [0, 0, 3, -2, 5], "Classic": [0, 3, 5, 7, 10, 12], "Experimental": [0, 6, 8, 1, 11, -5] };
/** A number from 0 to 1 that belongs to a place of the loop: it never changes for the same seed. */
const chanceAt = (seed, at, what) => dice(seed * 7919 + at * 31 + what * 104729)();
/** The loop moved by the settings. The kicks on the beat, and the place the notes keep on the grid, are its identity: they stay. */
function evolve(p, s, seed, style = styleNow()) {
  if (ONLY === "kick") return evolveKick(p, s, seed);
  const scale = SCALES[style] || SCALES["Progressive"], end = p.bars * BAR, notes = [], own = p.notes.filter((n) => !n.f), basses = own.filter((n) => n.lane === BASS), step = basses.length ? Math.max(120, Math.min(...basses.map((n) => n.length), 480)) : 240, taken = new Set(own.map((n) => n.at));
  for (const n of own) {
    const bar = Math.floor(n.at / BAR), later = p.bars > 1 && bar % 2 === 1 || bar === p.bars - 1, late = n.at % BAR >= BAR * .7, r = (k) => chanceAt(seed, n.at, k); if (n.lane !== BASS) { const m = { ...n }; if (n.lane === KICK && s.energy < 0) m.velocity = Math.max(.6, n.velocity + .15 * s.energy * r(1)); if (n.lane === KICK && s.energy > .6 && late && later && n.at % BEAT === 0 && r(2) < s.energy - .4) m.repeat = Math.max(2, n.repeat); notes.push(m); continue; }
    const next = (n.at + n.length) % BEAT === 0; if (s.density < 0 && !next && r(3) < -s.density * .85) continue; const m = { ...n };
    m.velocity = Math.min(1, Math.max(.2, n.velocity * (1 + (s.energy > 0 ? .25 : .4) * s.energy * (s.energy > 0 ? 1 : r(4)))));
    if (s.energy > .25 && late && later && r(5) < s.energy * .8 && m.length >= 120) m.repeat = Math.max(n.repeat, s.energy > .75 && r(6) < .5 ? 3 : 2);
    if (s.complexity > 0) { if (r(7) < s.complexity * (late ? .55 : .28)) m.pitch = n.pitch + scale[Math.floor(r(8) * scale.length)]; if (r(9) < s.complexity * .2 && m.length >= 160) m.repeat = Math.max(m.repeat, 2); }
    else if (s.complexity < 0) { if (r(7) < -s.complexity) m.pitch = 0; if (r(9) < -s.complexity) m.repeat = 1; if (s.complexity < -.7) m.look = null; }
    if (s.vary > 0 && later) { const x = r(10); if (x < s.vary * .22 && !next) continue; if (x < s.vary * .5) m.pitch = n.pitch + scale[1 + Math.floor(r(11) * (scale.length - 1))]; else if (x < s.vary * .7 && late) m.repeat = Math.max(m.repeat, 2); else if (x > 1 - s.vary * .15) { const to = n.at + step; if (!taken.has(to) && to < end && to % BEAT) m.at = to; } }
    if (s.random > 0) { if (r(12) < s.random * .5 && !next) m.chance = Math.min(n.chance, 1 - .6 * s.random * r(13)); m.velocity = Math.max(.2, m.velocity * (1 - .35 * s.random * r(14))); }
    notes.push(m);
  }
  if (s.density > 0) { const cut = step > 240 ? 240 : step; for (let at = 0; at < end; at += cut) if (!taken.has(at) && at % BEAT && chanceAt(seed, at, 15) < s.density * .9) { const before = [...basses].reverse().find((n) => n.at < at) || basses[0]; if (own.some((n) => n.lane === BASS && n.at < at && n.at + n.length > at)) continue; notes.push(note(BASS, at, cut, .7 + .2 * chanceAt(seed, at, 16), before ? before.pitch : 0)); } }
  return notes.sort(inOrder);
}
/** The same for a kick alone: the beats stand, what is between them moves. */
function evolveKick(p, s, seed) {
  const end = p.bars * BAR, own = p.notes.filter((n) => !n.f), taken = new Set(own.filter((n) => n.lane === KICK).map((n) => n.at)), notes = [], grid = own.some((n) => n.at % 240 && n.at % 160 === 0) ? 320 : 240, lateIn = (at) => at % BAR >= BAR * .7, answers = (at) => { const bar = Math.floor(at / BAR); return p.bars === 1 || bar % 2 === 1 || bar === p.bars - 1; };
  for (const n of own) {
    if (n.lane !== KICK) { notes.push({ ...n }); continue; } const m = { ...n }, r = (k) => chanceAt(seed, n.at, k), beat = n.at % BEAT === 0, later = answers(n.at), late = lateIn(n.at);
    if (s.density < 0 && (!beat ? r(3) < -s.density * 1.3 : n.at % BAR && later && r(3) < (-s.density - .4) * .7)) continue;
    if (s.energy < 0) m.velocity = Math.max(.4, n.velocity + .35 * s.energy * (.5 + .5 * r(1))); else if (!beat) m.velocity = Math.min(1, n.velocity + .4 * s.energy); if (s.energy > .25 && late && later && r(2) < s.energy * .7) m.repeat = Math.max(2, n.repeat);
    if (s.complexity > 0) { if (!(beat && n.at % BAR === 0) && r(7) < s.complexity * (late ? .35 : .12)) m.repeat = Math.max(m.repeat, r(8) < .25 * s.complexity ? 3 : 2); } else if (s.complexity < 0) { if (r(9) < -s.complexity) m.repeat = 1; if (!beat && r(7) < -s.complexity) continue; }
    if (s.vary > 0 && later && n.at % BAR) { const x = r(10); if (x < s.vary * .16) continue; if (x > 1 - s.vary * .22 && late && n.at + grid < end && !taken.has(n.at + grid)) { m.at = n.at + grid; taken.add(m.at); } }
    if (s.random > 0) { if (!beat || r(12) < s.random * .25 && n.at % BAR) m.chance = Math.min(n.chance, 1 - .6 * s.random * r(13)); m.velocity = Math.max(.3, m.velocity * (1 - .3 * s.random * r(14))); } notes.push(m);
  }
  const more = Math.max(0, s.density) * .5, lively = Math.max(0, s.complexity) * .22 + s.vary * .2; if (more || lively) for (let at = grid; at < end; at += grid) { if (at % BEAT === 0 || taken.has(at)) continue; const want = (more + (answers(at) ? lively : 0)) * (lateIn(at) ? 1.5 : .45) * (at % 480 === 0 || grid === 320 ? 1.2 : .8); if (chanceAt(seed, at, 15) < want) notes.push(note(KICK, at, 240, Math.min(1, .6 + .2 * chanceAt(seed, at, 16) + .2 * Math.max(0, s.energy)))); }
  return notes.sort(inOrder);
}
/** Another loop, or a note changed by hand: that is the new identity, and the controls are back in the middle. */
function dnaFrom() { const p = current(); if (dna.out && loop === dna.out) return; dna.base = p; dna.out = null; dna.set = { density: 0, energy: 0, complexity: 0, vary: 0, random: 0 }; dna.seed = 1 + (dna.seed * 7 + 3) % 9973; }
function dnaTo(values) {
  dnaFrom(); Object.assign(dna.set, values); chosen.clear(); anchor = null; const bars = dna.set.vary > 0 ? Math.max(4, dna.base.bars) : dna.base.bars, from = bars === dna.base.bars ? dna.base : tiled(dna.base, bars); if (!get("g_groove")) return say("Choose a pattern first");
  setLoop({ ...from, notes: [...evolve(from, dna.set, dna.seed), ...from.notes.filter((n) => n.f)] }); dna.out = loop; dnaKnobs.forEach((k) => k.show());
}
class DnaKnob extends Knob { info() { return this.i; } read() { return dna.out && loop === dna.out ? dna.set[this.i.id] : 0; } write(v) { if (locked("groove")) { if (!this.told) { this.told = true; say("The groove is locked"); } return; } this.told = false; dnaTo({ [this.i.id]: v }); this.show(); } }
/** Three relatives of the loop in B, C and D: closer, further, and one that answers. */
function family() {
  if (!get("g_groove")) return say("Choose a pattern first"); if (get("g_slot") !== 0) return say("Go to loop A first: its relatives go into B, C and D"); const p = current(); remember("Groove DNA"); const seed = dna.seed++, sets = [{ density: 0, energy: .15, complexity: .3, vary: .35, random: 0 }, { density: .25, energy: .5, complexity: .45, vary: .6, random: 0 }, { density: -.45, energy: -.2, complexity: .35, vary: .7, random: 0 }];
  sets.forEach((s, k) => { const from = tiled(p, Math.max(4, p.bars)); loops[k + 1] = { ...from, notes: [...evolve(from, s, seed + k), ...from.notes.filter((n) => n.f)].sort(inOrder) }; }); tellLoops([1, 2, 3]); showPattern(); say("B stays close, C goes further, D leaves room. Loop A has not changed.");
}
/** Grooves for the generator: patterns of the style, or relatives of the loop, moved by the wishes. */
function newGrooves(style, seed, count) {
  const roll = dice(seed), out = [], wild = wish.what === "wild", list = PATTERNS.filter((s) => wild || s.style === style), used = new Set();
  for (let k = 0; k < count; k++) {
    let s; for (let t = 0; t < 12; t++) { s = list[Math.floor(roll() * list.length)]; if (!used.has(s.name)) break; } used.add(s.name); const w = writeStyle(s), a = tiled(w, Math.max(4, w.bars)), v = wish.variation, set = { density: wish.intensity * .6, energy: wish.intensity * .8 + .1, complexity: wish.complexity * .8 + (wild ? .3 : 0), vary: .25 + .6 * v, random: wish.organic > 0 ? wish.organic * .6 : 0 };
    out.push({ name: s.name, from: `${wild ? styleLabel(s.style) + ", " : ""}from ${s.name}, ${a.bars} bars`, loop: { ...a, notes: evolve(a, set, seed * 13 + k, s.style), curves: {}, fills: [] } });
  } return out;
}
/** Where a fill helps this loop, and which one: the end of a phrase that has none yet. */
function fillIdeas() {
  const p = ground(), bars = p.bars, own = FILL_IDEAS.map((s, k) => ({ ...s, k })).filter((s) => s.style === styleNow()), free = (at, l) => at >= 0 && !p.fills.some((f) => f.at < at + l && at < f.at + f.length), short = [...own].sort((a, b) => a.length - b.length), out = [], put = (s, end, why) => { const at = end * BAR - s.length; if (free(at, s.length) && !out.some((o) => o.k === s.k)) out.push({ ...s, at, why }); };
  if (own.length) { const last = short[short.length - 1].length <= BAR * bars / 2 ? short[short.length - 1] : short[0]; put(last, bars, `end of the ${bars} bars`); if (bars >= 8) put(short[0], bars / 2, `half way, bar ${bars / 2}`); else if (bars >= 4) put(short[0], bars / 2, `small one, bar ${bars / 2}`); put(short[1] || short[0], bars, `end of the ${bars} bars`); put(short[0], bars, `end of the ${bars} bars`); } return out.slice(0, 3);
}
function buildGroove() {
  for (const [id, name, about, min] of DNA) { const k = new DnaKnob({ id, name, unit: "%", min, max: 1, def: 0, curve: 0 }, true, name); k.e.title = about; dnaKnobs.push(k); $("#dna").append(k.e); } $("#another").onclick = () => { if (locked("groove")) return say("The groove is locked"); dnaFrom(); remember("Groove DNA"); dna.seed++; const s = dna.set; dnaTo(Object.values(s).some(Boolean) ? {} : { complexity: .3, vary: .4 }); }; $("#family").onclick = family;
}
function showGroove() {
  dnaKnobs.forEach((k) => k.show()); const list = get("g_groove") ? fillIdeas() : []; $("#fsuggest").replaceChildren(el("span", "hint", list.length ? `For ${styleLabel(styleNow())}` : "No free place at the end of a phrase"), ...list.map((s) => { const b = el("button", "", undefined, () => { stopTrial(); picked = 0; spot = s.at; const { style, name, why, k, at, ...values } = s; Object.assign(draft, values); startTrial(); showPattern(); }); b.append(el("b", "", s.name), el("small", "", s.why)); const f = theFill(); b.setAttribute("aria-pressed", !pickedFill() && ideaOf(f) === s.k && f.at === s.at); return b; }));
}
