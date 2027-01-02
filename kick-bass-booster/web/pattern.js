// The loop: what is drawn on Main, and edited on the Pattern page. Times in ticks, 960 to a beat. Notes never change in place: an edit makes new ones, so Undo only keeps the old list.
const BEAT = 960, BAR = 3840, KICK = 0, BASS = 1, GRIDS = [["1/8", 480], ["1/16", 240], ["1/32", 120], ["1/8 T", 320], ["1/16 T", 160]], BARS = [1, 2, 4, 8, 16];
/** What `g_groove` stands for, one beat: [start, length, velocity] of each bass. The same as Pattern::basic in the engine. */
const TYPES = [[], [[480, 480, 1]], [[240, 240, .9], [480, 240, .9], [720, 240, 1]], [[480, 240, .9], [720, 240, 1]], [[320, 320, .9], [640, 320, 1]]];
let loops = [null, null, null, null], chosen = new Set(), anchor = null, scope = "note", cut = 240, viewBar = 0, clipboard = null, hold = null, curve = -1, erasing = false, tab = "note", drumKind = 2;
Object.defineProperty(globalThis, "loop", { get: () => loops[get("g_slot")], set: (p) => { loops[get("g_slot")] = p; } });          // the one of the four loops that plays and is on screen; null: the basic one

/** `repeat`: equal hits the note is cut into. `look`: its own sound, { number of a parameter: value }, or null. `f`: the fill it belongs to, 0 for the loop itself. Lanes from 2 on are the drums. */
const note = (lane, at, length, velocity = 1, pitch = 0, chance = 1, repeat = 1, look = null, f = 0) => ({ lane, at, length, velocity, pitch, chance, repeat, look, f });
const rowOf = (n) => Math.min(2, n.lane);
/** Silent, because a fill plays in its place; or the note of a fill while Fill Amount is at 0. */
const covered = (n, p) => get("g_fill") > 0 ? !n.f && p.fills.some((f) => f.replace && n.at >= f.at && n.at < f.at + f.length) : !!n.f;
const inOrder = (a, b) => a.at - b.at || a.lane - b.lane, CELL = 120;
function basicLoop(type, bars) { const notes = []; for (let q = 0; type && q < bars * 4; q++) { notes.push(note(KICK, q * BEAT, 240)); for (const [at, length, velocity] of TYPES[type]) notes.push(note(BASS, q * BEAT + at, length, velocity)); } return { bars, notes: notes.filter((n) => ownLane(n.lane)), curves: {}, fills: [] }; }
const plain = [0, 1, 2, 3, 4].map((t) => basicLoop(t, 1));
const current = () => get("g_groove") === 0 ? plain[0] : loop || plain[get("g_groove")];
/** `curves`: { number of a parameter: { number of a 32nd: value from 0 to 1 } }. The list of numbers is described in Pattern.h. */
function flat(p) {
  if (!p) return []; const looks = new Map(), number = (l) => { if (!l || !Object.keys(l).length) return 0; const k = JSON.stringify(l); if (!looks.has(k)) looks.set(k, looks.size + 1); return looks.get(k); };
  const place = new Map(p.fills.map((f, k) => [f.id, k + 1])), d = [-3, p.bars, p.notes.length]; for (const n of p.notes) d.push(n.lane, n.at, n.length, n.velocity, n.pitch, n.chance, n.repeat, number(n.look), place.get(n.f) || 0);
  d.push(looks.size); for (const k of looks.keys()) { const e = Object.entries(JSON.parse(k)); d.push(e.length); for (const [i, v] of e) d.push(+i, v); }
  const c = Object.entries(p.curves).filter(([, v]) => Object.keys(v).length); d.push(c.length); for (const [i, v] of c) { const e = Object.entries(v); d.push(+i, e.length); for (const [at, x] of e) d.push(+at, x); }
  d.push(p.fills.length); for (const f of p.fills) d.push(f.at, f.length, +f.replace, f.type, f.intensity, f.density, f.seed, f.sound); return d;
}
function unflat(d) {
  if (!d || d.length < 1) return null; const p = { bars: d[0], notes: [], curves: {}, fills: [] }, each = d[0] === -3 ? 9 : 8; if (d[0] > 0) { for (let i = 1; i + 5 < d.length; i += 6) p.notes.push(note(...d.slice(i, i + 6))); return p; }
  let i = 1; p.bars = d[i++]; const pairs = () => { const o = {}; for (let n = d[i++]; n > 0; n--) { o[d[i]] = d[i + 1]; i += 2; } return o; }; for (let n = d[i++]; n > 0; n--) { p.notes.push(note(...d.slice(i, i + each))); i += each; }
  const looks = [null]; for (let n = d[i++]; n > 0; n--) looks.push(pairs()); for (const n of p.notes) n.look = looks[n.look] || null; for (let n = d[i++]; n > 0; n--) { const which = d[i++]; p.curves[which] = pairs(); }
  if (each === 9) for (let n = d[i++], id = 1; n > 0; n--, id++) { const [at, length, replace, type, intensity, density, seed, sound] = d.slice(i, i += 8); p.fills.push({ id, at, length, replace: !!replace, type: FILLS[type] ? type : 0, intensity, density, seed, sound }); } return p;
}
const waiting = new Set(); function tellLoops(slots) { for (const s of slots) { if (!waiting.size) setTimeout(sendLoops, 15); waiting.add(s); } }
function sendLoops() { for (const slot of waiting) { const here = slot === get("g_slot"), round = here && circling && region && !trial; if (!(trial && here)) post({ t: "pattern", slot, data: flat(loops[slot]), trial: false }); if (trial && here || round) post({ t: "pattern", slot, data: flat(round ? regionLoop() : trialLoop()), trial: true }); } waiting.clear(); }
/** Two notes of one lane cannot start together: the one that was just placed stays. */
function setLoop(p) {
  if (p) { const fills = p.fills || loop?.fills || [], ids = new Set([0, ...fills.map((f) => f.id)]), at = new Map(); for (const n of [...p.notes].sort((a, b) => chosen.has(a) - chosen.has(b))) if (ids.has(n.f) && ownLane(n.lane)) at.set(`${n.f} ${n.lane} ${n.at}`, n); p = { bars: p.bars, notes: [...at.values()].sort(inOrder).slice(0, 2048), curves: p.curves || loop?.curves || {}, fills }; }
  loop = p; tellLoops([get("g_slot")]); showPattern();
}
/** Nothing in the four loops that a player has made: a new pair may bring its own groove. */
const pristine = () => loops.every((l) => !l || !l.fills.length && !Object.keys(l.curves).length && [1, 2, 3, 4].some((t) => JSON.stringify(basicLoop(t, l.bars).notes) === JSON.stringify(l.notes)));
/** The basic pattern this loop is, or 0. */
const typeOf = (p) => !loop ? get("g_groove") : (ONLY === "kick" ? [2] : [1, 2, 3, 4]).find((t) => JSON.stringify(basicLoop(t, p.bars).notes) === JSON.stringify(p.notes.filter((n) => !n.f))) || 0;
function useSlot(k) { if (k === get("g_slot")) return; remember(); const p = own(); chosen.clear(); set(index.g_slot, k); if (!loop) { setLoop(p); say(`Loop ${"ABCD"[k]} starts as a copy. Change what you like.`); } endEdit(); showPattern(); }
function applyType(type) { const p = current(), simple = p.bars === 1 && !p.fills.length && !Object.keys(p.curves).length && loops.every((l, k) => !l || k === get("g_slot")); set(index.g_groove, type); if (!type) return showPattern(); chosen.clear(); setLoop(simple ? null : { bars: p.bars, notes: [...basicLoop(type, p.bars).notes, ...p.notes.filter((n) => n.f)], curves: p.curves, fills: p.fills }); cut = type === 4 ? 320 : 240; showPattern(); }
/** From here on the loop is the player's own: written out, note by note. */
function own() { if (!get("g_groove")) { set(index.g_groove, 2); loop ||= { bars: 1, notes: [], curves: {}, fills: [] }; } if (!loop) { const old = current(); loop = { ...old }; } return loop; }

// ---------------------------------------------------------------- choosing notes, and changing the chosen ones
function choose(n, how = scope) {
  anchor = n; chosen.clear(); if (n) for (const o of current().notes) if (o === n || o.f === n.f && o.lane === n.lane && (how === "beat" && o.at % BEAT === n.at % BEAT || how === "bar" && Math.floor(o.at / BAR) === Math.floor(n.at / BAR) || how === "loop")) chosen.add(o);
  showPattern();
}
function change(make, from = own().notes, which = chosen, first = anchor) {
  const next = new Set(), end = own().bars * BAR; let lead = null;
  const notes = from.map((n) => { if (!which.has(n)) return n; const m = make({ ...n }); m.at = ((Math.round(m.at) % end) + end) % end; m.length = Math.min(end, Math.max(20, Math.round(m.length))); next.add(m); if (n === first) lead = m; return m; });
  chosen = next; anchor = lead || [...next][0] || null; setLoop({ bars: loop.bars, notes });
}
function removeChosen() { if (!chosen.size) return; remember(); const gone = chosen; own(); chosen = new Set(); setLoop({ bars: loop.bars, notes: loop.notes.filter((n) => !gone.has(n)) }); }
function setBars(bars) {
  remember(); chosen.clear(); setLoop(tiled(own(), bars));
}
const inBar = (n) => Math.floor(n.at / BAR) === viewBar;
/** The curves with those of the bar in view replaced by `other` (whose cells count from the start of a bar), or taken away. */
function barCurves(p, other = {}) { const from = viewBar * 32, curves = {}; for (const i of new Set([...Object.keys(p.curves), ...Object.keys(other)])) { const c = curves[i] = {}; for (const [at, v] of Object.entries(p.curves[i] || {})) if (+at < from || +at >= from + 32) c[at] = v; for (const [at, v] of Object.entries(other[i] || {})) c[+at + from] = v; } return curves; }
const tools = {
  copy() { const p = current(), curves = {}; for (const [i, c] of Object.entries(p.curves)) { curves[i] = {}; for (const [at, v] of Object.entries(c)) if (Math.floor(at / 32) === viewBar) curves[i][at % 32] = v; } clipboard = { notes: p.notes.filter((n) => inBar(n) && !n.f).map((n) => ({ ...n, at: n.at % BAR })), curves }; say(`Bar ${viewBar + 1} copied`); },
  paste() { if (!clipboard) return say("Copy a bar first"); remember(); const p = own(); chosen.clear(); setLoop({ bars: p.bars, notes: [...p.notes.filter((n) => n.f || !inBar(n)), ...clipboard.notes.map((n) => ({ ...n, at: n.at + viewBar * BAR }))], curves: barCurves(p, clipboard.curves) }); },
  clear() { remember(); const p = own(); chosen.clear(); const fills = p.fills.filter((f) => Math.floor(f.at / BAR) !== viewBar), kept = new Set(fills.map((f) => f.id)); setLoop({ bars: p.bars, notes: p.notes.filter((n) => n.f ? kept.has(n.f) : !inBar(n)), curves: barCurves(p), fills }); },
  double() { const b = current().bars; if (b === 16) return say("16 bars is the longest loop"); setBars(b * 2); },
  /** Varies the basses of this bar a little: strength, a missing note, a short repeat, an octave. The kicks and the note on the last step stay. */
  vary() { remember(); varyNotes(inBar); },
  remove: removeChosen
};
function varyNotes(inside) {
    const p = own(), notes = []; chosen.clear(); if (ONLY === "kick") {         // the beats stay, soft hits come and go between them
      const taken = new Set(p.notes.map((n) => n.at)), three = steps(p) === 3, grid = three ? 320 : 240; for (const n of p.notes) { if (!inside(n) || n.lane !== KICK || n.f) { notes.push(n); continue; } const beat = n.at % BEAT === 0, r = Math.random(); if (!beat && r < .35) continue; notes.push({ ...n, velocity: beat ? n.velocity : Math.min(1, Math.max(.5, n.velocity + (r - .5) * .3)), repeat: n.at % BAR >= 2 * BEAT && r > .88 ? 2 : n.at % BAR && r > .8 ? 1 : n.repeat }); }
      for (let at = grid; at < p.bars * BAR; at += grid) if (at % BEAT && !taken.has(at) && inside({ at }) && Math.random() < (at % BAR >= 2 * BEAT ? .22 : .08)) notes.push(note(KICK, at, 240, .6 + .25 * Math.random())); return setLoop({ bars: p.bars, notes });
    }
    for (const n of p.notes) {
      if (!inside(n) || n.lane !== BASS || n.f) { notes.push(n); continue; } const r = Math.random(), last = n.at % BAR >= BAR - 320;
      if (r < .1 && !last) continue; const m = { ...n, velocity: Math.min(1, Math.max(.55, n.velocity + (Math.random() - .5) * .3)) };
      if (r > .9) m.pitch = n.pitch + 12; else if (r > .82 && n.length >= 160) m.repeat = 2; notes.push(m);
    } setLoop({ bars: p.bars, notes });
}

// ---------------------------------------------------------------- knobs of the chosen notes
const FIELDS_OF_NOTE = [
  { id: "at", name: "Place", unit: "sixteenth", min: 0, max: BEAT - 20, def: 0, curve: 0, step: 20 }, { id: "length", name: "Length", unit: "sixteenth", min: 40, max: 3840, def: 240, curve: 1, step: 20 },
  { id: "velocity", name: "Velocity", unit: "%", min: .05, max: 1, def: 1, curve: 0 }, { id: "pitch", name: "Pitch", unit: "semitones", min: -24, max: 24, def: 0, curve: 2 }, { id: "chance", name: "Chance", unit: "%", min: 0, max: 1, def: 1, curve: 0 }, { id: "repeat", name: "Repeat", unit: "times", min: 1, max: 8, def: 1, curve: 2 }];
/** The sound controls offered for single notes, by lane. */
const SOUND = [["k_end:Pitch", "k_tail:Length", "k_lowpass:Filter", "k_drive:Distortion", "k_harm:Harmonics", "k_click:Click", "k_level:Volume"], ["b_cutoff:Filter", "b_res:Resonance", "b_fenv:Envelope", "b_drive:Distortion", "b_fold:Folding", "b_bright:Brightness", "b_level:Volume"]];
class NoteKnob extends Knob {
  info() { return this.i; }
  read() { const p = this.i, v = anchor ? anchor[p.id] : p.def; return p.id === "at" ? v % BEAT : v; }
  /** All the chosen notes move by as much as the first one, so that their differences stay. */
  write(v) {
    const p = this.i; if (!anchor) return; if (p.step) v = Math.round(v / p.step) * p.step; const by = v - this.read(), times = v / Math.max(1e-6, this.read()); if (!by) return;
    change((n) => { if (p.id === "at") n.at += by; else if (p.id === "length") n.length *= times; else n[p.id] = Math.min(p.max, Math.max(p.min, n[p.id] + by)); return n; }); this.show();
  }
}
/** A control of the sound, for the chosen notes only. Double click: back to the sound of the loop. */
class LookKnob extends Knob {
  read() { return anchor?.look?.[this.i] ?? state[this.i]; }
  write(v) { wear({ [this.i]: v }); }
  reset() { wear({ [this.i]: null }); }
}
/** Gives the chosen notes these values, next to those they have; null takes one away. `fresh`: instead of those they have. */
function wear(values, fresh) { if (anchor) change((n) => { if (n.lane !== anchor.lane) return n; const look = { ...(fresh ? null : n.look), ...values }; for (const k of Object.keys(look)) if (look[k] === null) delete look[k]; n.look = Object.keys(look).length ? look : null; return n; }); }
/** The kicks or basses a note can wear: those of the bank and the player's own, by their id. Those that need a sample of their own cannot sound next to another one. */
const wearable = (lane) => bank(lane ? "bass" : "kick").filter((p) => !usesSample(p).some(Boolean)).map((p) => [p.id, p.name, (i) => p.values[P[i].id], p.mine ? "Yours" : p.style]);
function fillSoundChoices() { for (const lane of [0, 1]) { for (const e of [$(`#ppreset${lane}`), $(`#sqsound${lane}`)]) { const had = e.value; e.querySelectorAll("optgroup").forEach((g) => g.remove()); const groups = new Map(); for (const [id, text, , of] of wearable(lane)) { if (!groups.has(of)) { const g = document.createElement("optgroup"); g.label = of; groups.set(of, g); e.append(g); } option(groups.get(of), id, text); } e.value = had; } } }
/** What such a sound gives to a note. The tuning stays the one of the loop. */
const presetLook = (lane, id) => { const of = wearable(lane).find(([k]) => k === id)[2]; return Object.fromEntries(P.flatMap((p, i) => p.id[0] === "kb"[lane] && !["k_end", "b_root", "b_pitch"].includes(p.id) ? [[i, of(i)]] : [])); };
/** The sound a note wears, "" for none, "own" for a few values of its own. */
function presetOf(n) { const l = n?.look; if (!l) return ""; if (Object.keys(l).length < 20) return "own"; let best = "own", most = -1; for (const [id, , of] of wearable(n.lane)) { const s = Object.entries(l).filter(([i, v]) => Math.abs(of(+i) - v) < 1e-3 * (1 + Math.abs(v))).length; if (s > most) { most = s; best = id; } } return best; }
const seg = (where, list, use) => list.forEach(([name, v]) => { const b = document.createElement("button"); b.type = "button"; b.textContent = name; b.dataset.v = v; b.onclick = () => use(v); $(where).append(b); });
const option = (to, value, text) => { const o = document.createElement("option"); o.value = value; o.textContent = text; to.append(o); return o; };
let noteKnobs = [], lookKnobs = [[], []];
function buildPattern() {
  seg("#ptype", ONLY === "kick" ? [["Off", 0], ["4 to the floor", 2]] : [["Offbeat", 1], ["Rolling", 2], ["Double", 3], ["Triplet", 4]], (v) => { remember(); applyType(v); endEdit(); }); seg("#pbars", BARS.map((b) => [b, b]), setBars); seg("#pgrid", GRIDS, (v) => { cut = v; showPattern(); }); seg("#pslot", ["A", "B", "C", "D"].map((n, k) => [n, k]), useSlot); seg("#ptab", [["Note", "note"], ["Sound", "sound"], ["Groove", "groove"]], (v) => { tab = v; showPattern(); }); seg("#perase", [["Draw", 0], ["Erase", 1]], (v) => { erasing = !!v; showPattern(); });
  seg("#pscope", [["This note", "note"], ["Every beat", "beat"], ["Bar", "bar"], ["Loop", "loop"]], (v) => { scope = v; if (anchor) choose(anchor); showPattern(); });
  for (const f of FIELDS_OF_NOTE) { const k = new NoteKnob(f, true, f.name); noteKnobs.push(k); $("#pnote").append(k.e); }
  SOUND.forEach((list, lane) => { for (const x of list) { const [id, name] = x.split(":"), k = new LookKnob(index[id], lane, name); lookKnobs[lane].push(k); $(`#plook${lane}`).append(k.e); } });
  const what = $("#pcurve"); option(what, -1, "Edit the notes"); for (const [g, name] of [["k", "KICK"], ["b", "BASS"], ["d", "DRUMS"], ["x", ONLY ? "LOW END" : "BLEND"], ["m", "MASTER"]]) { const group = document.createElement("optgroup"); group.label = `Curve: ${name}`; P.forEach((p, i) => { if (p.id[0] === g && p.curve !== 2 && ownParam(p.id)) option(group, i, p.name).dataset.i = i; }); if (group.children.length) what.append(group); }
  what.onchange = () => { curve = +what.value; erasing = false; if (curve >= 0) { chosen.clear(); anchor = null; } showPattern(); };
  for (const lane of [0, 1]) { const e = $(`#ppreset${lane}`); option(e, "", "Sound of the loop"); option(e, "own", "Own settings").hidden = true; e.onchange = () => { remember(); wear(e.value === "" ? {} : presetLook(lane, e.value), true); }; } fillSoundChoices();
  DRUMS.forEach((name, k) => option($("#pdrum"), k + 2, name)); $("#pdrum").onchange = (e) => { drumKind = +e.target.value; if (anchor?.lane > BASS) { remember(); change((n) => { n.lane = drumKind; return n; }); } }; buildFills(seg, option); buildStyles();
  const type = $("#ptypeOf"); P[index.b_type].choices.forEach((name, v) => option(type, v, name)); type.onchange = () => { remember(); wear({ [index.b_type]: +type.value }); };
  $("#preverse").onclick = () => { const i = index[anchor?.lane ? "b_reverse" : "k_reverse"]; remember(); wear({ [i]: (anchor.look?.[i] ?? state[i]) ? 0 : 1 }); }; $("#preset").onclick = () => { remember(); wear({}, true); };
  for (const b of $$("[data-tool]")) b.onclick = tools[b.dataset.tool]; for (const b of $$("[data-export]")) b.onclick = () => exportLoop(b.dataset.export);
  const strip = $('[data-draw="strip"]'); strip.addEventListener("pointerdown", (e) => { const r = strip.getBoundingClientRect(); viewBar = Math.min(current().bars - 1, Math.max(0, Math.floor((e.clientX - r.left) / r.width * current().bars))); drawn = ""; showPattern(); });
  const c = $('[data-draw="editor"]'); c.addEventListener("pointerdown", grab); c.addEventListener("pointermove", drag); c.addEventListener("pointerup", release); c.addEventListener("pointercancel", () => { hold = null; drawn = ""; });
  c.addEventListener("dblclick", (e) => { if (curve >= 0) return; const h = under(e); if (h.note) { choose(h.note, "note"); removeChosen(); } }); c.addEventListener("keydown", (e) => {
    if (e.key === "Delete" || e.key === "Backspace") { e.preventDefault(); removeChosen(); } else if (/^Arrow/.test(e.key) && anchor) { e.preventDefault(); remember(); const by = { ArrowLeft: -cut, ArrowRight: cut }[e.key]; change((n) => { if (by) n.at += by; else if (n.lane !== KICK) n.pitch = Math.min(24, Math.max(-24, n.pitch + (e.key === "ArrowUp" ? 1 : -1))); return n; }); } });
}
function showPattern() {
  drawn = ""; sqStale = true; if (!noteKnobs.length) return; const p = current(), type = get("g_groove") && typeOf(p), all = new Set(p.notes); chosen = new Set([...chosen].filter((n) => all.has(n))); if (!all.has(anchor)) anchor = [...chosen][0] || null; viewBar = Math.min(viewBar, p.bars - 1);
  const lane = anchor?.lane ?? (ONLY === "kick" ? 0 : 1), drawing = curve >= 0, i = index[lane ? "b_reverse" : "k_reverse"]; for (const e of $$("[data-tab]")) e.hidden = e.dataset.tab !== tab; $("#pdrum").hidden = lane < 2; if (lane > 1) $("#pdrum").value = lane; $("#plooks").hidden = lane > 1; showFills(); showStyles(); showGroove();
  for (const l of [0, 1]) { $(`#plook${l}`).hidden = l !== lane; $(`#ppreset${l}`).hidden = l !== lane; lookKnobs[l].forEach((k) => { k.show(); k.e.classList.toggle("off", !anchor); k.e.classList.toggle("own", anchor?.look?.[k.i] !== undefined); }); }
  if (lane < 2) $(`#ppreset${lane}`).value = presetOf(anchor); $("#ptypeOf").hidden = lane !== BASS; $("#ptypeOf").value = anchor?.look?.[index.b_type] ?? get("b_type"); for (const e of [$("#ppreset0"), $("#ppreset1"), $("#ptypeOf"), $("#preverse"), $("#preset")]) e.disabled = !anchor; $("#preverse").setAttribute("aria-pressed", (anchor?.look?.[i] ?? state[i]) === 1); $("#preset").disabled = !anchor?.look;
  for (const o of $$("#pcurve option[data-i]")) { const text = P[o.dataset.i].name + (Object.keys(p.curves[o.dataset.i] || {}).length ? " \u25cf" : ""); if (o.textContent !== text) o.textContent = text; } $("#pcurve").value = curve; $("#perase").hidden = !drawing;
  for (const b of $$("#pslot button")) b.classList.toggle("has", !!loops[b.dataset.v]); for (const [where, v] of [["#ptype", type], ["#pbars", p.bars], ["#pgrid", cut], ["#pscope", scope], ["#pslot", get("g_slot")], ["#ptab", tab], ["#perase", +erasing]]) for (const b of $$(`${where} button`)) b.setAttribute("aria-pressed", b.dataset.v === String(v));
  for (const k of noteKnobs) { k.show(); k.e.classList.toggle("off", !anchor || anchor.lane === KICK && (k.i.id === "pitch" || k.i.id === "length" && anchor.repeat < 2)); } const n = chosen.size;
  $("#pinfo").textContent = drawing ? (erasing ? "Slide over the curve: the knob decides there again." : `Draw how ${P[curve].name} moves. Elsewhere, the knob decides.`) : !n ? "Tap an empty step to add a note, or a note to change it." : `${n > 1 ? `${n} notes` : "1 note"} chosen: ${anchor.lane > 1 ? DRUMS[anchor.lane - 2] : anchor.lane ? "Bass" : "Kick"}${anchor.f ? `, of the fill ${FILLS[p.fills.find((f) => f.id === anchor.f).type][0]}` : ""}. Drag to move, pull the right end to stretch.`; $("[data-tool=remove]").disabled = !n;
  showSequencer(); $("#pbar").textContent = `BAR ${viewBar + 1} OF ${p.bars}`;
}

// ---------------------------------------------------------------- fingers and mouse on the editor
const SIDE = 58; let view = { from: 0, long: BAR, w: 1, h: 1, rows: [] };
function under(e) {
  const c = e.currentTarget, r = c.getBoundingClientRect(), k = r.width / c.clientWidth || 1, x = (e.clientX - r.left) / k, y = (e.clientY - r.top) / k, per = view.long / (view.w - SIDE), found = view.rows.findIndex((r) => r && y >= r[0] - 4 && y < r[1] + 4), lane = found < 0 ? (ONLY === "kick" ? KICK : !ONLY && y < 20 ? 2 : BASS) : found, p = current(), tick = view.from + (x - SIDE) * per;
  let hit = null, end = false; for (const n of p.notes) { if (rowOf(n) !== lane || covered(n, p)) continue; const long = Math.max(n.lane !== BASS ? 200 : n.length, 14 * per); if (tick >= n.at && tick < n.at + long) { hit = n; end = n.lane === BASS && tick > n.at + long - Math.min(long * .3, 12 * per); } } return { x, y, tick, lane, note: hit, end };
}
/** Draws the curve between two points of the editor: heights from 0 to 1, by cells of a 32nd, or takes it away. */
function stroke(a, b) {
  const p = own(), c = { ...p.curves[curve] }, last = p.bars * 32 - 1, cell = (t) => Math.min(last, Math.max(0, Math.floor(t / CELL))), height = (y) => Math.min(1, Math.max(0, 1 - (y - 4) / (view.h - 8))), from = cell(a.tick), to = cell(b.tick);
  for (let k = Math.min(from, to); k <= Math.max(from, to); k++) if (erasing) delete c[k]; else c[k] = to === from ? height(b.y) : height(a.y) + (height(b.y) - height(a.y)) * (k - from) / (to - from);
  const curves = { ...p.curves, [curve]: c }; if (!Object.keys(c).length) delete curves[curve]; setLoop({ bars: p.bars, notes: p.notes, curves }); if (!erasing) $("#pinfo").textContent = `${P[curve].name}: ${format(curve, real(curve, height(b.y)))}`;
}
function grab(e) {
  if (e.button) return; const h = under(e); if (h.x < SIDE) return; e.currentTarget.setPointerCapture(e.pointerId); e.currentTarget.focus({ preventScroll: true });
  if (curve >= 0) { remember(); hold = { pen: h }; return stroke(h, h); }
  if (h.note && !chosen.has(h.note)) choose(h.note); else if (h.note && anchor !== h.note) { anchor = h.note; showPattern(); } hold = { ...h, start: h.tick, x0: h.x, moved: false, notes: null, box: null };
}
function drag(e) {
  if (!hold) return; const h = under(e); if (hold.pen) { stroke(hold.pen, h); hold.pen = h; return; } if (!hold.moved && Math.abs(h.x - hold.x0) < 6) return;
  if (!hold.moved) { hold.moved = true; if (hold.note) { remember(); own(); hold.notes = loop.notes; hold.chosen = new Set(chosen); hold.first = anchor; } }
  if (!hold.note) { hold.box = [Math.min(hold.start, h.tick), Math.max(hold.start, h.tick)]; anchor = null; chosen.clear(); for (const n of current().notes) if (rowOf(n) === hold.lane && !covered(n, current()) && n.at + 60 >= hold.box[0] && n.at < hold.box[1]) chosen.add(n); anchor = [...chosen][0] || null; return showPattern(); }
  const snap = Math.min(cut, 240), by = hold.end ? h.tick - hold.start : Math.round((hold.first.at + h.tick - hold.start) / cut) * cut - hold.first.at; if (by === hold.by) return; hold.by = by;
  change((n) => { if (hold.end) n.length = Math.max(snap / 2, Math.round((n.length + by) / (snap / 2)) * (snap / 2)); else n.at += by; return n; }, hold.notes, hold.chosen, hold.first);
}
function release() {
  if (!hold) return; const h = hold; hold = null; drawn = ""; if (h.pen || h.moved || h.note) return;
  if (chosen.size && h.lane !== undefined && !h.note && document.body.classList.contains("phone") && chosen.size > 1) return choose(null);                       // on a phone, a tap beside a group lets it go
  remember(); const p = own(), at = Math.max(0, Math.floor(h.tick / cut) * cut); if (at >= p.bars * BAR) return; const inside = p.fills.find((f) => f.replace && at >= f.at && at < f.at + f.length && get("g_fill") > 0), n = note(h.lane === 2 ? drumKind : h.lane, at, h.lane === BASS ? cut : 240, 1, 0, 1, 1, null, inside ? inside.id : 0); anchor = n; chosen = new Set([n]); setLoop({ bars: p.bars, notes: [...p.notes, n] });
}

// ---------------------------------------------------------------- pictures
const steps = (p) => p.notes.some((n) => n.at % 240 && n.at % 160 === 0) || !p.notes.length && cut % 240 && cut !== 120 ? 3 : 4;
/** `lit`: the fill that stands out. */
function drawLanes(c, p, from, long, big, lit = 0) {
  const s = surface(c); if (!s) return; const [g, w, h] = s, three = big || lit !== 0 || p.notes.some((n) => n.lane > 1), left = big || lit !== 0 ? SIDE : 58, W = w - left, per = big ? BEAT / cut : steps(p), x = (t) => left + W * (t - from) / long, total = p.bars * BAR, wide = W * BEAT / per / long - (long > 4 * BAR ? 2 : big ? 4 : 5), tiny = wide < 9;
  const inner = h - (three ? 14 : 7), cuts = three ? [.27, .24] : [.38, 0], kickTop = three ? cuts[1] * inner + 9 : 2, kickEnd = kickTop + cuts[0] * inner, rows = ONLY === "kick" ? [[three ? kickTop : 2, h - 2], null, three ? [2, cuts[1] * inner + 2] : null] : ONLY ? [null, [2, h - 2], null] : [[kickTop, kickEnd], [kickEnd + 7, h - 2], [2, cuts[1] * inner + 2]]; if (big) view = { from, long, w, h, rows };
  g.font = `600 ${three ? 13 : 15}px Saira`; g.textBaseline = "middle"; const names3 = [["KICK", BONE], ["BASS", HOT], ["DRUMS", "#b9b2ae"]], shown3 = (three ? [0, 1, 2] : [0, 1]).filter((k) => rows[k]); for (const k of shown3) { g.fillStyle = names3[k][1]; g.fillText(names3[k][0], 0, (rows[k][0] + rows[k][1]) / 2); }
  for (let q = 0; q < long / BEAT; q++) {
    g.strokeStyle = (from / BEAT + q) % 4 ? "#3d3435" : "#8a6f6c"; g.lineWidth = 1; g.beginPath(); g.moveTo(x(from + q * BEAT), 0); g.lineTo(x(from + q * BEAT), h); g.stroke();
    for (let k = 0; k < per; k++) for (const o of shown3) cell(g, x(from + (q + k / per) * BEAT) + (tiny ? 1 : 3), rows[o][0], wide, rows[o][1] - rows[o][0], o === 2 ? "#191213" : "#1d0d10");
  }
  g.save(); g.beginPath(); g.rect(left, 0, W, h); g.clip(); const gap = tiny ? 1 : 3, dim = big && curve >= 0 ? .3 : 1;
  for (let turn = Math.floor(from / total) * total; turn < from + long; turn += total) {
    for (const f of p.fills) { const a = x(turn + f.at), b = x(turn + f.at + f.length); if (b <= left || a >= w) continue; g.globalAlpha = get("g_fill") > 0 ? 1 : .4; g.fillStyle = f.id === lit ? "#ff3a4430" : "#ff3a4418"; g.fillRect(a, 0, b - a, h); g.strokeStyle = f.id === lit ? "#ff6a66" : "#a5303a"; g.lineWidth = f.id === lit ? 2 : 1; g.strokeRect(a + 1, 1, b - a - 2, h - 2); g.globalAlpha = 1; }
    for (const n of p.notes) {
      const at = turn + n.at; if (at + n.length <= from || at >= from + long) continue; const off = covered(n, p); if (off && !big) continue; const on = big && chosen.has(n), o = rowOf(n); if (!rows[o]) continue; const [y0, y1] = rows[o], deep = y1 - y0, r = n.repeat, step = n.length / r, X = x(at) + gap, alpha = off ? .13 : (.35 + .65 * n.chance) * dim; g.globalAlpha = alpha;
      const tall = deep * (.32 + .68 * n.velocity), y = y1 - tall, short = W * (n.lane === BASS ? step * get("g_gate") : Math.min(240, r > 1 || n.length < 240 ? step : 240)) / long - gap - (r > 1 ? 0 : 1), size = Math.max(r > 1 || tiny ? 1.5 : big ? 5 : 4, n.lane === BASS || r > 1 ? short : Math.min(Math.max(wide, 4), short)); if (n.lane === RISER) { const end = x(at + n.length) - 2; g.fillStyle = on ? "#fff" : "#a9a19d"; g.beginPath(); g.moveTo(X, y1); g.lineTo(end, y); g.lineTo(end, y1); g.fill(); } else if (n.lane === BASS) bassBlock(g, X, y0, r > 1 ? Math.max(3, W * n.length / long - gap) : size, deep, n.velocity, on, r, 0); else for (let k = 0; k < r; k++) { if (n.lane === KICK) kickBlock(g, x(at + k * step) + gap, y0, size, deep, n.velocity, on); else drumBlock(g, x(at + k * step) + gap, y, size, tall, n.velocity, on, big ? DRUMS[n.lane - 2][0] : ""); }
      if (big && !off) {
        g.globalAlpha = dim; if (n.look) rune(g, X + Math.min(9, size / 2), y0 + 10, on);
        if (n.lane === BASS && n.pitch) { g.fillStyle = "#fff"; g.font = "600 13px Saira"; g.fillText((n.pitch > 0 ? "+" : "") + n.pitch, X + 4, y1 - 13); }
      }
    }
  }
  g.globalAlpha = 1; if (big && curve >= 0) {
    const c = p.curves[curve] || {}, y = (v) => 4 + (1 - v) * (h - 8), knob = y(norm(curve, state[curve])); g.strokeStyle = "#fff6"; g.lineWidth = 1; g.setLineDash([5, 5]); g.beginPath(); g.moveTo(left, knob); g.lineTo(w, knob); g.stroke(); g.setLineDash([]); g.strokeStyle = "#ffc9a8"; g.lineWidth = 3; g.lineJoin = "round"; g.beginPath(); let on = false; const cells = p.bars * 32;
    for (let k = Math.floor(from / CELL); k <= (from + long) / CELL; k++) { const v = c[k % cells], X = x(k * CELL); if (v === undefined) { if (on) g.lineTo(X, y(c[(k - 1) % cells])); on = false; } else if (on) g.lineTo(X, y(v)); else { g.moveTo(X, y(v)); on = true; } } g.stroke();
  }
  if (big && hold?.box) { g.fillStyle = "#ffffff22"; const [a, b] = hold.box; const [y0, y1] = rows[hold.lane] || [0, 0]; g.fillRect(x(a), y0, x(b) - x(a), y1 - y0); }
  if (meters[4] >= 0) { const len = big ? total : Math.max(total, long), t = ((meters[4] * BEAT) % len + len) % len; if (t >= from && t < from + long) { g.fillStyle = "#fff"; g.shadowColor = "#fff"; g.shadowBlur = 6; g.fillRect(x(t) - 1, 0, 2, h); g.shadowBlur = 0; } } g.restore();
}
const seen = () => document.body.classList.contains("phone") ? 1 : Math.min(2, current().bars);
function drawStrip(c) {
  const s = surface(c); if (!s) return; const [g, w, h] = s, p = current(), each = w / p.bars, x = (t) => t / BAR * each, first = Math.min(viewBar, p.bars - seen());
  for (let b = 0; b < p.bars; b++) cell(g, b * each + 1, 1, each - 2, h - 2, b >= first && b < first + seen() ? "#5a1b20" : "#221416");
  for (const f of p.fills) { g.fillStyle = "#ff3a4433"; g.fillRect(x(f.at), 0, x(f.length), h); }
  for (const n of p.notes) { if (covered(n, p)) continue; const o = rowOf(n); g.fillStyle = [BONE, RED, "#a9a19d"][o]; g.fillRect(x(n.at) + 2, [h * (ONLY ? .4 : .27), h * (ONLY ? .25 : .58), 2][o], Math.max(1.5, x(Math.min(n.length, 240)) * .7), [h * (ONLY ? .45 : .25), h * (ONLY ? .6 : .34) * n.velocity, h * .18][o]); }
  g.strokeStyle = "#ffc9a8"; g.lineWidth = 1.5; for (const c of Object.values(p.curves)) { g.beginPath(); for (const k of Object.keys(c)) { const X = +k * CELL / BAR * each; g.moveTo(X, h - 2); g.lineTo(X + each / 32, h - 2); } g.stroke(); }      // where something is automated
  if (meters[4] >= 0) { g.fillStyle = "#fff"; g.fillRect(x((meters[4] * BEAT) % (p.bars * BAR)) - 1, 0, 2, h); }
}
function drawEditor() { drawStrip($('[data-draw="strip"]')); const n = seen(); drawLanes($('[data-draw="editor"]'), current(), Math.min(viewBar, current().bars - n) * BAR, n * BAR, true); }

// ---------------------------------------------------------------- export of the browser version: WAV files in one zip. The plugin asks where to save instead.
let exportLoop = () => {};
function wav(L, R, rate) {
  const n = L.length, b = new DataView(new ArrayBuffer(44 + n * 6)), text = (at, s) => [...s].forEach((c, i) => b.setUint8(at + i, c.charCodeAt(0))); text(0, "RIFF"); b.setUint32(4, 36 + n * 6, true); text(8, "WAVEfmt "); b.setUint32(16, 16, true); b.setUint16(20, 1, true); b.setUint16(22, 2, true); b.setUint32(24, rate, true); b.setUint32(28, rate * 6, true); b.setUint16(32, 6, true); b.setUint16(34, 24, true); text(36, "data"); b.setUint32(40, n * 6, true);
  for (let i = 0, at = 44; i < n; i++) for (const c of [L, R]) { const v = Math.round(Math.max(-1, Math.min(1, c[i])) * 8388607); b.setUint8(at++, v & 255); b.setUint8(at++, v >> 8 & 255); b.setUint8(at++, v >> 16 & 255); } return new Uint8Array(b.buffer);
}
const CRC = Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1; return n >>> 0; });
function zip(files) {
  const parts = [], list = []; let at = 0; const head = (sign, size, name, data, crc, more) => { const b = new DataView(new ArrayBuffer(size)); b.setUint32(0, sign, true); let o = 4; if (more !== undefined) { b.setUint16(o, 20, true); o += 2; } b.setUint16(o, 20, true); b.setUint16(o + 2, 0x800, true); b.setUint16(o + 8, 0x21, true); b.setUint32(o + 10, crc, true); b.setUint32(o + 14, data.length, true); b.setUint32(o + 18, data.length, true); b.setUint16(o + 22, name.length, true); if (more !== undefined) b.setUint32(42, more, true); return new Uint8Array(b.buffer); };
  for (const [title, data] of files) { const name = new TextEncoder().encode(title); let crc = ~0; for (const v of data) crc = CRC[(crc ^ v) & 255] ^ (crc >>> 8); crc = ~crc >>> 0; const h = head(0x04034b50, 30, name, data, crc); parts.push(h, name, data); list.push(head(0x02014b50, 46, name, data, crc, at), name); at += h.length + name.length + data.length; }
  const size = list.reduce((n, p) => n + p.length, 0), end = new DataView(new ArrayBuffer(22)); end.setUint32(0, 0x06054b50, true); end.setUint16(8, files.length, true); end.setUint16(10, files.length, true); end.setUint32(12, size, true); end.setUint32(16, at, true); return new Blob([...parts, ...list, new Uint8Array(end.buffer)], { type: "application/zip" });
}
