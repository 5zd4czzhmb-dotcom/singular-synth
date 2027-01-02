// The Kick & Bass editor of the Main page. It shows and edits the loop the engine plays (pattern.js), and has no copy of its own.
/** The ways each mode can be written, one beat (or `span`) at a time. The first is the one the engine knows by itself, see TYPES. */
const WAYS = [null,
  { name: "Note", list: [["1/8", TYPES[1]], ["1/16", [[480, 240, 1]]]] },
  { name: "Density", list: [["3", TYPES[2]], ["4", [[0, 240, .8], ...TYPES[2]]], ["6", [240, 360, 480, 600, 720, 840].map((t) => [t, 120, t % 240 ? .75 : t === 720 ? 1 : .9])], ["7", [120, 240, 360, 480, 600, 720, 840].map((t) => [t, 120, t % 240 ? .75 : t === 720 ? 1 : .9])]] },
  { name: "Two per", list: [["1/4", TYPES[3]], ["1/8", [[240, 120, .85], [360, 120, .9], [720, 120, .9], [840, 120, 1]]], ["1/2", [[1440, 240, .9], [1680, 240, 1]], 2 * BEAT]] },
  { name: "Grid", list: [["1/8 T", TYPES[4]], ["1/16 T", [160, 320, 480, 640, 800].map((t) => [t, 160, t % 320 ? .75 : t === 640 ? 1 : .9])]] }];
function wayLoop(type, way, bars) { const [, basses, span = BEAT] = WAYS[type].list[way], notes = []; for (let q = 0; q < bars * 4; q++) notes.push(note(KICK, q * BEAT, 240)); for (let t = 0; t < bars * BAR; t += span) for (const [at, length, velocity] of basses) notes.push(note(BASS, t + at, length, velocity)); return { bars, notes: notes.filter((n) => ownLane(n.lane)).sort(inOrder), curves: {}, fills: [] }; }
const freeHand = [false, false, false, false];                     // Custom was asked for, though the notes are still those of a mode
let modeSeen = { loop: 0 };
/** [mode, way] of the loop: 0 off, 1 to 4 a mode nobody has edited, 5 the player's own. */
function modeOf() {
  if (!get("g_groove")) return [0, 0]; if (!loop) return [ONLY === "kick" ? 2 : get("g_groove"), 0]; if (freeHand[get("g_slot")]) return [5, 0]; if (modeSeen.loop === loop) return modeSeen.is;
  const key = (l) => JSON.stringify([...l].sort(inOrder)), mine = key(loop.notes.filter((n) => !n.f)); let is = [5, 0]; for (let t = 1; t < 5; t++) WAYS[t].list.forEach((_, w) => { if (is[0] === 5 && (ONLY !== "kick" || t === 2 && !w) && key(wayLoop(t, w, loop.bars).notes) === mine) is = [t, w]; }); modeSeen = { loop, is }; return is;
}
const HOWTO = ONLY === "kick" ? ["The loop is off: every key plays the kick, C5 at its own pitch.", "", "A kick on every beat.", "", "", "Your own pattern: every hit is free."] : [ONLY ? "The loop is off: every key plays the bass." : "The loop is off: C5 and up plays the kick, below plays the bass.", ONLY ? "One bass between two beats." : "One bass between two kicks.", ONLY ? "Basses rolling between the beats." : "Basses rolling after each kick.", "Two basses in each unit.", "Basses on true thirds.", "Your own pattern: every hit is free."];
/** Writes a mode in the loop. The length, the fills and the curves stay. */
function useMode(type, way = 0) {
  remember(); const slot = get("g_slot"); freeHand[slot] = false; region = null; picked = 0; if (type === 5) { own(); freeHand[slot] = true; tellLoops([slot]); showPattern(); return endEdit(); }
  applyType(type); if (type && way) { const p = own(); setLoop({ bars: p.bars, notes: [...wayLoop(type, way, p.bars).notes, ...p.notes.filter((n) => n.f)] }); } if (type) { const first = WAYS[type].list[way][1]; cut = type === 4 ? (way ? 160 : 320) : first.some(([at]) => at % 240) ? 120 : 240; } showPattern(); endEdit();
}

// ---------------------------------------------------------------- a stretch of the loop: chosen on the ruler, in whole beats
let region = null, circling = false, sqFrom = 0, sqZoom = 0, noteClip = null, sqHold = null, sqView = { from: 0, long: BAR, w: 1, h: 1 }, sqStale = true;
const inRegion = (n) => !!region && n.at >= region.from && n.at < region.to;
/** What is heard while a stretch goes round: the stretch alone, repeated until it fills whole bars. */
function regionLoop() {
  const p = current(), { from, to } = region, long = to - from; let bars = Math.ceil(long / BAR); while (bars * BAR % long) bars++; const notes = [], fills = [], curves = {}; let id = 0;
  for (let t = 0; t < bars * BAR; t += long) {
    const ids = new Map(); for (const f of p.fills) { const a = Math.max(f.at, from), b = Math.min(f.at + f.length, to); if (b > a) { ids.set(f.id, ++id); fills.push({ ...f, id, at: a - from + t, length: b - a }); } }
    for (const n of p.notes) if (inRegion(n) && (!n.f || ids.has(n.f))) notes.push({ ...n, at: n.at - from + t, length: Math.min(n.length, to - n.at), f: n.f && ids.get(n.f) });
    for (const [i, c] of Object.entries(p.curves)) for (const [k, v] of Object.entries(c)) if (k * CELL >= from && k * CELL < to) (curves[i] ||= {})[(k * CELL - from + t) / CELL] = v;
  } return { bars, notes, curves, fills };
}
/** Only a stretch that fits in 16 bars once repeated can go round: whole bars, or 1, 2, 3, 5, 6... beats. */
const canCircle = () => { if (!region) return false; const beats = (region.to - region.from) / BEAT; return beats % 4 === 0 || beats % 2 === 0 && beats <= 32 || beats <= 16; };
function circle(on) { if (on && !get("g_groove")) return say("Choose a mode first"); if (on && !canCircle()) return say("Choose whole bars to loop a stretch this long"); if (circling === on) return; circling = on; tellLoops([get("g_slot")]); showPattern(); }
function setRegion(r) { const end = current().bars * BAR; region = r && r.to > r.from ? { from: Math.max(0, r.from), to: Math.min(end, r.to) } : null; if (region) { chosen.clear(); anchor = null; picked = 0; } if (circling) { if (!canCircle()) circling = false; tellLoops([get("g_slot")]); } showPattern(); }
/** Where the playhead is in the loop, in ticks, or -1. */
function headAt() { if (meters[4] < 0) return -1; const long = circling && region ? region.to - region.from : current().bars * BAR; return (circling && region ? region.from : 0) + (meters[4] * BEAT % long + long) % long; }
const placeName = (t) => `${Math.floor(t / BAR) + 1}.${Math.floor(t % BAR / BEAT) + 1}`;

// ---------------------------------------------------------------- copy, paste, duplicate
function takeNotes() {
  const p = current(); if (region && !chosen.size) return { notes: p.notes.filter((n) => inRegion(n) && !n.f).map((n) => ({ ...n, at: n.at - region.from })), long: region.to - region.from, whole: true, next: region.to };
  const list = [...chosen].sort(inOrder); if (!list.length) return null; const from = Math.floor(list[0].at / cut) * cut, end = Math.max(...list.map((n) => n.at + (n.lane === BASS ? n.length : cut))), long = Math.max(cut, Math.ceil((end - from) / cut) * cut);
  return { notes: list.map((n) => ({ ...n, at: n.at - from, f: 0 })), long, whole: false, next: from + long };
}
/** Puts copied notes at a place. A copied stretch takes the place of what is there, and makes the loop longer when it goes past its end. */
function putNotes(clip, at) {
  let p = own(); const end = p.bars * BAR; if (clip.whole && at + clip.long > end) { const bars = BARS.find((b) => b * BAR >= at + clip.long); if (!bars) return say("16 bars is the longest loop"); p = tiled(p, bars); } const total = p.bars * BAR, fresh = clip.notes.map((n) => ({ ...n, at: (n.at + at) % total }));
  const kept = clip.whole ? p.notes.filter((n) => n.f || n.at < at || n.at >= at + clip.long) : p.notes; chosen = new Set(clip.whole ? [] : fresh); anchor = clip.whole ? null : fresh[0]; loop = { ...p }; if (clip.whole) region = { from: at, to: at + clip.long }; setLoop({ ...p, notes: [...kept, ...fresh] });
}
const sqDo = {
  copy() { const c = takeNotes(); if (!c) return; noteClip = c; say(c.whole ? `${placeName(region.from)} to ${placeName(region.to - 1)} copied` : `${c.notes.length > 1 ? `${c.notes.length} hits` : "1 hit"} copied`); showPattern(); },
  paste() { if (!noteClip) return say("Copy something first"); const at = region ? region.from : chosen.size ? takeNotes().next : Math.max(0, Math.floor(sqFrom / BAR) * BAR); remember(); if (!noteClip.whole && region) { putNotes(noteClip, at); region = null; showPattern(); } else putNotes(noteClip, at % (current().bars * BAR)); },
  twice() { const c = takeNotes(); if (!c) return; remember(); putNotes(c, c.whole ? c.next : c.next % (current().bars * BAR)); },
  remove() { if (chosen.size) return removeChosen(); if (!region) return; remember(); const p = own(); setLoop({ bars: p.bars, notes: p.notes.filter((n) => n.f || !inRegion(n)) }); },
  vary() { remember(); varyNotes(inRegion); },
  circle() { circle(!circling); },
  reverse() { const i = index[anchor?.lane ? "b_reverse" : "k_reverse"]; remember(); wear({ [i]: (anchor.look?.[i] ?? state[i]) ? 0 : 1 }); },
  more() { viewBar = Math.floor((anchor?.at ?? region?.from ?? 0) / BAR); curve = -1; tab = "sound"; go("pattern"); showPattern(); },
  close() { chosen.clear(); anchor = null; picked = 0; if (circling) circle(false); region = null; showPattern(); },
  fill() { const r = region; region = null; spot = r.from; draft.length = [...LENGTHS].reverse().map(([, l]) => l).find((l) => l <= r.to - r.from) || BEAT; draft.type = +$("#sqfill").value; const one = current().bars === 1; insertFill(); if (one) sqFrom = 0; },
  again() { if (!pickedFill()) return; remember(); shape({ seed: theFill().seed + 1 }); },
  nofill() { removeFill(); picked = 0; spot = -1; showPattern(); }
};
/** Takes the hits of one lane of the stretch in hand. */
function takeLane(lane) { const p = current(), list = p.notes.filter((n) => (region ? inRegion(n) : chosen.has(n)) && rowOf(n) === lane && !covered(n, p)); if (!list.length) return; if (region) { chosen = new Set(list); } anchor = list[0]; showPattern(); }

// ---------------------------------------------------------------- the parts around the timeline
let sqKnobs = [[], []]; document.fonts?.load("600 13px Saira").then(() => { sqStale = true; drawn = ""; });
function buildSequencer() {
  ["Off", "Offbeat", ONLY === "kick" ? "4 to the floor" : "Rolling", "Double", "Triplet", "Custom"].forEach((name, v) => { if (ONLY === "kick" && [1, 3, 4].includes(v)) return; const b = el("button", "", name, () => useMode(v)); b.dataset.v = v; $("#groove").append(b); const e = b.cloneNode(true); e.onclick = b.onclick; $("#egroove").append(e); });
  const pick = (box, list, use) => { for (const [text, v] of list) option($(box), v, text); $(box).onchange = (e) => use(+e.target.value); };
  pick("#sqbars", BARS.map((b) => [b > 1 ? `${b} bars` : "1 bar", b]), (v) => { setRegion(null); setBars(v); }); pick("#sqgrid", [...GRIDS, ["Free", 20]], (v) => { cut = v; showPattern(); }); pick("#sqzoom", [["All", 0], ["1/2 bar", .5], ["1 bar", 1], ["2 bars", 2], ["4 bars", 4], ["8 bars", 8]], (v) => zoomTo(v)); pick("#sqscope", [["This hit", 0], ["Every beat", 1], ["Its bar", 2], ["Whole loop", 3]], (v) => { scope = ["note", "beat", "bar", "loop"][v]; if (anchor) choose(anchor); });
  byStyle($("#sqidea"), "Choose", PATTERNS); $("#sqidea").onchange = (e) => { if (+e.target.value < 0) return showPattern(); setRegion(null); freeHand[get("g_slot")] = false; applyStyle(+e.target.value); }; for (const k of FILL_KINDS) { const f = FILLS[k]; option($("#sqfill"), k, f[0]); option($("#sqkind"), k, f[0]); } $("#sqfill").value = draft.type; $("#sqkind").onchange = (e) => { remember(); shape({ type: +e.target.value }); };
  ["A", "B", "C", "D"].forEach((n, k) => { const b = el("button", "", n, () => { if (circling) circle(false); region = null; useSlot(k); }); b.dataset.v = k; b.setAttribute("aria-label", `Loop ${n}`); $("#sqslot").append(b); });
  const F = (id) => FIELDS_OF_NOTE.find((f) => f.id === id), put = (lane, k) => { sqKnobs[lane].push(k); $(`#sqknobs${lane}`).append(k.e); };
  put(0, new NoteKnob(F("velocity"), false, "Velocity")); for (const [id, name] of [["k_level", "Volume"], ["k_end", "Pitch"], ["k_tail", "Length"], ["k_drive", "Drive"]]) put(0, new LookKnob(index[id], false, name));
  for (const [id, name] of [["length", "Length"], ["pitch", "Pitch"], ["velocity", "Velocity"]]) put(1, new NoteKnob(F(id), true, name)); for (const [id, name] of [["b_level", "Volume"], ["b_cutoff", "Filter"], ["b_drive", "Drive"]]) put(1, new LookKnob(index[id], true, name));
  for (const lane of [0, 1]) { const e = $(`#sqsound${lane}`); option(e, "", "Loop sound"); option(e, "own", "Own settings").hidden = true; e.onchange = () => { remember(); wear(e.value === "" ? {} : presetLook(lane, e.value), true); }; } fillSoundChoices();
  for (const [id, name] of [["intensity", "Intensity"], ["density", "Density"]]) { const k = new ShapeKnob({ id, name, unit: "%", min: 0, max: 1, def: .5, curve: 0 }, true, name); fillKnobs.push(k); $("#sqshape").append(k.e); }
  for (const b of $$("[data-sq]")) b.onclick = () => sqDo[b.dataset.sq](); for (const b of $$("[data-lane]")) b.onclick = () => takeLane(+b.dataset.lane);
  const c = $('[data-draw="sequencer"]'); c.addEventListener("pointerdown", sqGrab); c.addEventListener("pointermove", sqDrag); c.addEventListener("pointerup", sqRelease); c.addEventListener("pointercancel", () => { sqHold = null; showPattern(); });
  c.addEventListener("dblclick", (e) => { const h = sqUnder(e); if (h.note) { choose(h.note, "note"); removeChosen(); } }); c.addEventListener("wheel", sqWheel, { passive: false });
  c.addEventListener("keydown", (e) => {
    const letter = (e.ctrlKey || e.metaKey) && { c: "copy", v: "paste", d: "twice" }[e.key.toLowerCase()];
    if (letter) { e.preventDefault(); sqDo[letter](); } else if (e.key === "Delete" || e.key === "Backspace") { e.preventDefault(); sqDo.remove(); } else if (e.key === "Escape") { e.preventDefault(); sqDo.close(); }
    else if (/^Arrow/.test(e.key) && anchor) { e.preventDefault(); if (!e.repeat) remember(); const by = { ArrowLeft: -cut, ArrowRight: cut }[e.key], up = e.key === "ArrowUp" ? 1 : -1; change((n) => { if (by) n.at += by; else if (n.lane !== KICK) n.pitch = Math.min(24, Math.max(-24, n.pitch + up)); else n.velocity = Math.min(1, Math.max(.05, n.velocity + up * .05)); return n; }); }
  });
}
function showSequencer() {
  sqStale = true; if (!sqKnobs[0].length) return; const p = current(), [mode, way] = modeOf(), end = p.bars * BAR; if (region && region.to > end) { region = null; if (circling) { circling = false; tellLoops([get("g_slot")]); } } sqFrom = Math.min(sqFrom, end - sqLong());
  for (const b of $$("#groove button, #egroove button")) b.setAttribute("aria-pressed", +b.dataset.v === mode); const w = ONLY === "kick" ? null : WAYS[mode]; $("#sqway").hidden = !w; if (w) { $("#sqwayname").textContent = w.name; const box = $("#sqways"), key = `${mode}`; if (box.dataset.of !== key) { box.dataset.of = key; box.replaceChildren(...w.list.map(([name], k) => { const b = el("button", "", name, () => useMode(mode, k)); b.dataset.v = k; return b; })); } for (const b of box.children) b.setAttribute("aria-pressed", +b.dataset.v === way); }
  if (![...$("#sqbars").options].some((o) => +o.value === p.bars)) option($("#sqbars"), p.bars, `${p.bars} bars`); $("#sqbars").value = p.bars; $("#sqgrid").value = cut; $("#sqzoom").value = sqZoom; $("#sqidea").value = get("g_groove") ? styleOf(p) : -1; for (const b of $$("#sqslot button")) { b.setAttribute("aria-pressed", +b.dataset.v === get("g_slot")); b.classList.toggle("has", !!loops[b.dataset.v]); }
  const f = pickedFill(), see = f ? "fill" : chosen.size && anchor ? "notes" : region ? "region" : "none"; for (const e of $$("[data-see]")) e.hidden = e.dataset.see !== see; $('[data-draw="sequencer"]').title = `${HOWTO[mode]} Tap the timeline to add a hit, a bar number to work on that bar.`;
  if (see === "notes") {
    const lane = Math.min(1, anchor.lane), drum = anchor.lane > 1, count = (k) => [...chosen].filter((n) => rowOf(n) === k).length; $("#sqwho").textContent = drum ? DRUMS[anchor.lane - 2] : lane ? `${noteName(Math.max(0, get("b_root") + anchor.pitch))} bass` : "Kick"; $("#sqwhere").textContent = chosen.size > 1 ? `${chosen.size} hits` : `at ${placeName(anchor.at)}.${Math.floor(anchor.at % BEAT / 240) + 1}`; $("#sqscope").value = ["note", "beat", "bar", "loop"].indexOf(scope);
    $("#sqboth").parentNode.classList.toggle("both", !!count(0) && !!count(1)); for (const k of [0, 1]) { const n = count(k), b = $(`#sqboth [data-lane="${k}"]`); b.hidden = !count(0) || !count(1); b.textContent = `${k ? "Bass" : "Kick"} ${n}`; b.setAttribute("aria-pressed", lane === k); $(`#sqknobs${k}`).hidden = drum || k !== lane; $(`#sqsound${k}`).hidden = drum || k !== lane; sqKnobs[k].forEach((x) => { x.show(); x.e.classList.toggle("own", anchor.look?.[x.i] !== undefined); }); }
    if (!drum) $(`#sqsound${lane}`).value = presetOf(anchor); const i = index[lane ? "b_reverse" : "k_reverse"]; $("[data-sq=reverse]").disabled = drum; $("[data-sq=reverse]").setAttribute("aria-pressed", (anchor.look?.[i] ?? state[i]) === 1);
  }
  if (see === "region") { const beats = (region.to - region.from) / BEAT, one = region.from % BAR === 0 && beats % 4 === 0; $("#sqspan").textContent = one ? beats === 4 ? `Bar ${region.from / BAR + 1}` : `Bars ${region.from / BAR + 1} to ${region.to / BAR}` : `${placeName(region.from)} to ${placeName(region.to - 1)}`; $("#sqspanlong").textContent = one ? `${beats} beats` : `${beats} beat${beats > 1 ? "s" : ""}`; for (const k of [0, 1]) { const n = p.notes.filter((o) => inRegion(o) && o.lane === k && !covered(o, p)).length, b = $(`#sqlanes [data-lane="${k}"]`); b.textContent = `${k ? "Bass" : "Kick"} ${n}`; b.disabled = !n; b.hidden = !ownLane(k); } $("[data-sq=circle]").setAttribute("aria-pressed", circling); }
  if (f) { $("#sqfillname").textContent = FILLS[f.type][0]; $("#sqfillat").textContent = `at ${placeName(f.at)}, ${LENGTHS.find(([, l]) => l === f.length)?.[0] || (f.length / BAR).toFixed(2)} bar`; $("#sqkind").value = f.type; }
}

// ---------------------------------------------------------------- fingers and mouse
const RULER = 24, GUTTER = 66;
const sqLong = () => { const all = current().bars * BAR; return sqZoom ? Math.min(all, sqZoom * BAR) : all; };
function zoomTo(v, around = sqFrom) { sqZoom = v; const long = sqLong(); sqFrom = Math.max(0, Math.min(current().bars * BAR - long, Math.floor(around / long) * long)); showPattern(); }
function sqWheel(e) {
  const all = current().bars * BAR; if (e.ctrlKey || e.metaKey) { e.preventDefault(); const list = [0, 8, 4, 2, 1, .5].filter((v) => !v || v * BAR < all), k = list.indexOf(sqZoom); zoomTo(list[Math.min(list.length - 1, Math.max(0, k - Math.sign(e.deltaY)))], sqUnder(e).tick); }
  else if (sqLong() < all) { e.preventDefault(); sqFrom = Math.max(0, Math.min(all - sqLong(), sqFrom + (e.deltaY + e.deltaX) / 400 * sqLong())); sqStale = true; drawn = ""; }
}
/** The rows of the timeline: [top, bottom] of the kick, the bass and, when a fill or a hand uses them, the drums. */
function sqRows(p, h) { const drums = p.notes.some((n) => n.lane > 1), top = RULER + 5, bottom = h - (sqLong() < p.bars * BAR ? 12 : 3), room = bottom - top - (drums ? 12 : 6), d = drums ? Math.min(34, room * .2) : 0, k = (room - d) * (h < 170 ? .46 : .4); if (ONLY === "kick") return [[top + (drums ? d + 6 : 0), bottom], null, drums ? [top, top + d] : null]; if (ONLY) return [null, [top, bottom], null]; return [[top + (drums ? d + 6 : 0), top + (drums ? d + 6 : 0) + k], [bottom - (room - d - k), bottom], drums ? [top, top + d] : null]; }
/** Height and place of a bass, by its pitch, among those of the loop. */
function sqPitch(p, row) { const [y0, y1] = row || [0, 60]; let low = 0, high = 0; for (const n of p.notes) if (n.lane === BASS) { low = Math.min(low, n.pitch); high = Math.max(high, n.pitch); } if (sqHold?.low !== undefined) { low = Math.min(low, sqHold.low); high = Math.max(high, sqHold.high); } const span = high - low, tall = Math.max(24, (y1 - y0 - 4) * (span ? Math.max(.34, .78 - span * .03) : .86)), room = y1 - y0 - 4 - tall; return { tall, low, high, top: (pitch) => y0 + 2 + (span ? (high - pitch) / span * room : room / 2) }; }
function sqUnder(e) {
  const c = $('[data-draw="sequencer"]'), r = c.getBoundingClientRect(), k = r.width / c.clientWidth || 1, x = (e.clientX - r.left) / k, y = (e.clientY - r.top) / k, p = current(), per = sqView.long / (sqView.w - GUTTER), tick = sqView.from + (x - GUTTER) * per, rows = sqRows(p, sqView.h); let hit = null, end = false;
  const lane = rows.findIndex((row) => row && y >= row[0] - 3 && y <= row[1] + 3), fill = y < RULER + 3 ? null : undefined; if (lane >= 0) for (const n of p.notes) { if (rowOf(n) !== lane || covered(n, p)) continue; const long = Math.max(n.lane === BASS ? n.length : Math.min(n.length, 240), 15 * per); if (tick >= n.at && tick < n.at + long && !(hit && tick < hit.at + hit.length && tick >= n.at + n.length)) { hit = n; end = n.lane === BASS && tick > n.at + long - Math.min(long * .3, 13 * per); } }
  return { x, y, per: k, tick, lane, note: hit, end, ruler: fill === null, scroll: y > sqView.h - 11 && sqView.long < p.bars * BAR };
}
function sqGrab(e) {
  if (e.button) return; const h = sqUnder(e), c = e.currentTarget, p = current(); if (h.x < GUTTER) return; c.setPointerCapture(e.pointerId); c.focus({ preventScroll: true }); const total = p.bars * BAR;
  if (h.scroll) { sqHold = { scroll: true }; return sqDrag(e); }
  if (h.ruler) { const f = p.fills.find((o) => h.tick >= o.at && h.tick < o.at + o.length && h.y > RULER - 13); if (f) { chosen.clear(); anchor = null; region = null; if (circling) circle(false); picked = f.id; sqHold = null; return showPattern(); } sqHold = { ruler: true, start: Math.min(total - 1, h.tick), x0: h.x, moved: false }; return; }
  picked = 0; if (h.note) { if (!chosen.has(h.note)) choose(h.note); else if (anchor !== h.note) { anchor = h.note; showPattern(); } } sqHold = { ...h, start: h.tick, x0: h.x, y0: h.y, page: e.clientY, per: h.per, moved: false, copy: e.altKey };
}
function sqDrag(e) {
  const c = e.currentTarget, h = sqUnder(e); if (!sqHold) { c.style.cursor = h.scroll ? "grab" : h.ruler ? "pointer" : h.end ? "ew-resize" : h.note ? "grab" : "cell"; return; } const o = sqHold, total = current().bars * BAR;
  if (o.scroll) { sqFrom = Math.max(0, Math.min(total - sqLong(), (h.x - GUTTER) / (sqView.w - GUTTER) * total - sqLong() / 2)); sqStale = true; drawn = ""; return; } const rise = o.page === undefined ? 0 : (o.page - e.clientY) / o.per; if (!o.moved && Math.hypot(h.x - o.x0, rise) < 6) return;      // the page may move under the finger when the inspector opens
  if (o.ruler) { o.moved = true; const a = Math.min(o.start, h.tick), b = Math.max(o.start, h.tick), r = { from: Math.max(0, Math.floor(a / BEAT) * BEAT), to: Math.min(total, Math.ceil(b / BEAT) * BEAT) }; if (!region || r.from !== region.from || r.to !== region.to) setRegion(r); return; }
  if (!o.note) { o.moved = true; o.box = [Math.min(o.start, h.tick), Math.max(o.start, h.tick), Math.min(o.y0, h.y), Math.max(o.y0, h.y)]; const p = current(), rows = sqRows(p, sqView.h); region = null; if (circling) circle(false); chosen.clear(); for (const n of p.notes) { const row = rows[rowOf(n)]; if (row && !covered(n, p) && row[1] >= o.box[2] && row[0] <= o.box[3] && n.at + 60 >= o.box[0] && n.at < o.box[1]) chosen.add(n); } anchor = [...chosen][0] || null; return showPattern(); }
  if (!o.moved) {
    o.moved = true; remember(); own(); o.way = o.end ? "long" : Math.abs(h.x - o.x0) >= Math.abs(rise) ? "time" : "tone"; o.first = anchor; if (o.copy && o.way !== "long") { const twins = [...chosen].map((n) => ({ ...n, f: 0 })); o.first = twins[[...chosen].indexOf(anchor)]; o.notes = [...loop.notes, ...twins]; o.chosen = new Set(twins); } else { o.notes = loop.notes; o.chosen = new Set(chosen); }
    if (o.way === "tone") { const t = sqPitch(current(), sqRows(current(), sqView.h)[1]); o.low = Math.max(-24, t.low - 5); o.high = Math.min(24, t.high + 7); }
  }
  const snap = Math.min(cut, 240), by = o.way === "time" ? Math.round((o.first.at + h.tick - o.start) / cut) * cut - o.first.at : o.way === "long" ? h.tick - o.start : o.first.lane === KICK ? rise / 90 : Math.round(rise / 7); if (by === o.by) return; o.by = by;
  change((n) => { if (o.way === "time") n.at += by; else if (o.way === "long") { if (n.lane === BASS) n.length = Math.max(snap / 2, Math.round((n.length + by) / (snap / 2)) * (snap / 2)); } else if (n.lane === KICK) n.velocity = Math.min(1, Math.max(.05, n.velocity + (o.first.lane === KICK ? by : 0))); else if (o.first.lane !== KICK) n.pitch = Math.min(24, Math.max(-24, n.pitch + by)); return n; }, o.notes, o.chosen, o.first);
}
function sqRelease() {
  const h = sqHold; sqHold = null; if (!h) return; sqStale = true; drawn = ""; if (h.scroll) return;
  if (h.ruler) { if (h.moved) return; const from = Math.floor(h.start / BAR) * BAR, same = region && region.from === from && region.to === from + BAR; if (same) { if (circling) circle(false); setRegion(null); } else setRegion({ from, to: from + BAR }); return; }
  if (h.moved || h.note || h.lane < 0) return showPattern(); if (chosen.size > 1) return choose(null);                                       // a tap beside a group lets it go
  remember(); if (circling) circle(false); region = null; const p = own(), at = Math.max(0, Math.floor(h.tick / cut + 1e-6) * cut); if (at >= p.bars * BAR) return; const inside = p.fills.find((f) => f.replace && at >= f.at && at < f.at + f.length && get("g_fill") > 0), n = note(h.lane === 2 ? drumKind : h.lane, at, h.lane === BASS ? Math.max(cut, 60) : 240, 1, 0, 1, 1, null, inside ? inside.id : 0); anchor = n; chosen = new Set([n]); setLoop({ bars: p.bars, notes: [...p.notes, n] });
}

// ---------------------------------------------------------------- the picture
const sqPaint = { base: document.createElement("canvas"), metal: null };
/** Brushed, stained metal, made once. */
function metalOf(g) {
  if (sqPaint.metal) return sqPaint.metal; const c = document.createElement("canvas"); c.width = 256; c.height = 128; const m = c.getContext("2d"), r = dice(7); m.fillStyle = "#808080"; m.fillRect(0, 0, 256, 128);
  for (let i = 0; i < 900; i++) { const v = r(); m.fillStyle = v < .5 ? `rgba(0,0,0,${.05 + .12 * r()})` : `rgba(255,240,225,${.03 + .08 * r()})`; m.fillRect(r() * 256 - 20, r() * 128, 10 + r() * 70, 1); } for (let i = 0; i < 60; i++) { const x = r() * 256, y = r() * 128, s = 3 + r() * 14, d = m.createRadialGradient(x, y, 0, x, y, s); d.addColorStop(0, `rgba(0,0,0,${.1 + .2 * r()})`); d.addColorStop(1, "transparent"); m.fillStyle = d; m.fillRect(x - s, y - s, 2 * s, 2 * s); }
  return sqPaint.metal = g.createPattern(c, "repeat");
}
const shade = (g, y0, y1, ...colors) => { const s = g.createLinearGradient(0, y0, 0, y1); colors.forEach((c, i) => s.addColorStop(i / (colors.length - 1), c)); return s; };
function worn(g, alpha) { g.save(); g.globalCompositeOperation = "overlay"; g.globalAlpha *= alpha; g.fillStyle = metalOf(g); g.fill(); g.restore(); }
/** A kick: a dark plate with cut corners, and the tooth set in it. The tooth is as tall as the hit is strong. */
function plate(g, x, y, w, h, c) { g.beginPath(); g.moveTo(x + c, y); g.lineTo(x + w - c, y); g.lineTo(x + w, y + c); g.lineTo(x + w, y + h - c); g.lineTo(x + w - c, y + h); g.lineTo(x + c, y + h); g.lineTo(x, y + h - c); g.lineTo(x, y + c); g.closePath(); }
function kickBlock(g, x, y, w, h, v, on) {
  const c = Math.min(7, w / 3); plate(g, x, y, w, h, c); g.fillStyle = on ? shade(g, y, y + h, "#6d2a2c", "#3a1316", "#210a0c") : shade(g, y, y + h, "#4b4443", "#2a2526", "#171314"); if (on) { g.shadowColor = "#ff4148"; g.shadowBlur = 14; } else { g.shadowColor = "#000"; g.shadowBlur = 5; g.shadowOffsetY = 2; } g.fill(); g.shadowBlur = g.shadowOffsetY = 0; worn(g, .55);
  g.lineWidth = 1; g.strokeStyle = on ? "#ffb4a6" : shade(g, y, y + h, "#b3a59b", "#5d5250", "#3a3131"); g.stroke(); if (w > 13) { plate(g, x + 3, y + 3, w - 6, h - 6, Math.max(1, c - 2)); g.strokeStyle = "#0009"; g.stroke(); }
  const base = y + h - 5, tall = (h - 13) * (.18 + .82 * v), wide = Math.max(3, Math.min(w - 8, 34, (h - 13) * .85)), mid = x + w / 2, top = base - tall; if (w < 7) { g.fillStyle = on ? "#ffd9cc" : "#e8444b"; g.fillRect(x + 1, top, w - 2, tall); return; }
  g.save(); g.beginPath(); g.moveTo(mid - wide / 2, base); g.bezierCurveTo(mid - wide * .5, base - tall * .45, mid - wide * .2, top + tall * .16, mid + wide * .1, top); g.bezierCurveTo(mid + wide * .3, top + tall * .3, mid + wide * .5, base - tall * .4, mid + wide / 2, base); g.closePath(); g.shadowColor = on ? "#ff6a5f" : "#e0353f"; g.shadowBlur = 4 + 8 * v; g.fillStyle = on ? shade(g, top, base, "#fff6ea", "#ffc0ae", "#ff5a5f") : shade(g, top, base, "#f1e6d2", "#c9a48e", "#a02a32", "#5f1219"); g.fill(); g.shadowBlur = 0; g.clip(); g.strokeStyle = "#0004"; g.beginPath(); g.moveTo(mid + wide * .1, top); g.quadraticCurveTo(mid + wide * .06, base - tall * .4, mid + wide * .2, base); g.stroke(); g.restore();
}
/** A bass: a blade as long as its note. It is lit from below as high as the note is strong; the thin end is the silence that Length leaves. */
function blade(g, x, y, w, h) { const t = Math.min(h * .42, w * .4, 15); g.beginPath(); g.moveTo(x, y + 3); g.lineTo(x + 3, y); g.lineTo(x + w - t, y); g.quadraticCurveTo(x + w - t * .25, y + h * .22, x + w, y + h); g.lineTo(x + 3, y + h); g.lineTo(x, y + h - 3); g.closePath(); }
function bassBlock(g, x, y, w, h, v, on, cuts, rest) {
  if (rest > w + 3) { g.fillStyle = on ? "#ff6a5f55" : "#a5303a44"; g.fillRect(x + w - 1, y + h - 3, rest - w, 2); }
  blade(g, x, y, w, h); g.shadowColor = on ? "#ff4148" : "#000"; g.shadowBlur = on ? 15 : 5; g.shadowOffsetY = on ? 0 : 2; g.fillStyle = shade(g, y, y + h, on ? "#7a1d24" : "#401116", on ? "#5a1219" : "#260a0d"); g.fill(); g.shadowBlur = g.shadowOffsetY = 0;
  g.save(); blade(g, x, y, w, h); g.clip(); const top = y + h - h * (.16 + .84 * v); g.fillStyle = on ? shade(g, top, y + h, "#ff8a7c", "#ee3f48", "#a51c27") : shade(g, top, y + h, "#e0404a", "#a8232d", "#6c1119"); g.fillRect(x, top, w, y + h - top); g.fillStyle = on ? "#fff1e8" : "#ff8d86"; g.fillRect(x, top, w, 1.5); for (let k = 1; k < cuts; k++) { g.fillStyle = "#120607"; g.fillRect(x + w * k / cuts - 1, y, 2.5, h); } g.restore(); blade(g, x, y, w, h); worn(g, .5);
  g.lineWidth = 1; g.strokeStyle = on ? "#ffd0c4" : shade(g, y, y + h, "#d9666a", "#6d1c24"); g.stroke();
}
function drumBlock(g, x, y, w, h, v, on, letter) { plate(g, x, y, w, h, Math.min(4, w / 3)); g.fillStyle = on ? "#8d2a30" : shade(g, y, y + h, `rgba(${150 + 60 * v},${140 + 55 * v},${132 + 50 * v},1)`, "#4c4443"); g.fill(); worn(g, .6); g.strokeStyle = on ? "#ffb4a6" : "#1a1415"; g.lineWidth = 1; g.stroke(); if (w > 11) { g.fillStyle = on ? "#fff" : "#140e0f"; g.font = "700 12px Saira"; g.textAlign = "center"; g.fillText(letter, x + w / 2, y + h / 2 + 1); g.textAlign = "left"; } }
/** The mark of a hit that has its own sound: a small carved lozenge. */
function rune(g, x, y, on) { g.save(); g.translate(x, y); g.beginPath(); g.moveTo(0, -6); g.lineTo(5, 0); g.lineTo(0, 6); g.lineTo(-5, 0); g.closePath(); g.fillStyle = "#120a0b"; g.fill(); g.strokeStyle = on ? "#fff" : BONE; g.lineWidth = 1.4; g.stroke(); g.fillStyle = on ? "#fff" : BONE; g.fillRect(-1, -2, 2, 4); g.restore(); }
function teeth(g, x0, x1, y, tall, step) { g.beginPath(); g.moveTo(x0, y); for (let x = x0; x < x1; x += step) { g.lineTo(Math.min(x1, x + step / 2), y + tall); g.lineTo(Math.min(x1, x + step), y); } g.closePath(); }
/** How long each bass is really held: its own length, or until the next one, which takes its place. */
function heldOf(p) { const held = new Map(), list = p.notes.filter((n) => n.lane === BASS && !covered(n, p)); list.forEach((n, k) => { const next = list[k + 1]; held.set(n, Math.min(n.length * (n.repeat > 1 ? 1 : get("g_gate")), next && next.at > n.at ? next.at - n.at : n.length)); }); return held; }
function paintSequencer(g, w, h) {
  const p = current(), held = sqPaint.held = heldOf(p), long = sqLong(), total = p.bars * BAR, from = sqFrom = Math.max(0, Math.min(sqFrom, total - long)), W = w - GUTTER, X = (t) => GUTTER + W * (t - from) / long, rows = sqRows(p, h), end = from + long, tight = W / (long / BAR); sqView = { from, long, w, h }; g.textBaseline = "middle"; g.lineJoin = "round";
  // the bed of each track, cut into the metal
  rows.forEach((row, k) => { if (!row) return; const [a, b] = row; g.beginPath(); g.roundRect(GUTTER, a, W, b - a, 3); g.fillStyle = shade(g, a, b, "#090607", k === 1 ? "#1c0b0e" : "#161112"); g.fill(); worn(g, .35); g.strokeStyle = "#000"; g.lineWidth = 2; g.stroke(); g.fillStyle = "#6a58543a"; g.fillRect(GUTTER, b, W, 1); });
  g.save(); g.beginPath(); g.rect(GUTTER, 0, W, h); g.clip(); const bottom = (rows[1] || rows[0])[1];
  for (let q = Math.floor(from / BEAT); q < end / BEAT; q += 2) for (const row of rows) if (row) { g.fillStyle = "#ffffff08"; g.fillRect(X(q * BEAT), row[0], W * BEAT / long, row[1] - row[0]); }
  const sub = cut >= 60 && W * cut / long >= 7 ? cut : W * 240 / long >= 7 ? 240 : 0; if (sub) for (let t = Math.floor(from / sub) * sub; t < end; t += sub) if (t % BEAT) { g.fillStyle = t % 480 ? "#7a5f5c55" : "#86686680"; for (const row of rows) if (row) g.fillRect(X(t) - .5, row[0] + 1, 1, row[1] - row[0] - 2); }
  for (let t = Math.floor(from / BEAT) * BEAT; t <= end; t += BEAT) if (t % BAR && tight > 60) { g.fillStyle = "#b08f8499"; for (const row of rows) if (row) g.fillRect(X(t) - .5, row[0], 1, row[1] - row[0]); }
  // the ruler
  g.fillStyle = shade(g, 0, RULER, "#393132", "#1a1516"); g.beginPath(); g.rect(GUTTER, 0, W, RULER - 2); g.fill(); worn(g, .7); g.fillStyle = "#000"; g.fillRect(GUTTER, RULER - 2, W, 2); g.fillStyle = "#8a76706b"; g.fillRect(GUTTER, 0, W, 1);
  if (region) { const a = X(region.from), b = X(region.to); g.fillStyle = shade(g, 0, RULER, "#a3262f", "#4d1017"); g.fillRect(a, 1, b - a, RULER - 3); worn(g, .4); g.fillStyle = circling ? "#ff3a441f" : "#ff3a4412"; g.fillRect(a, RULER, b - a, bottom - RULER); g.fillStyle = "#ff6a66"; for (const [x, d] of [[a, 1], [b, -1]]) { g.fillRect(x - (d < 0 ? 1.5 : 0), 0, 1.5, bottom); g.beginPath(); g.moveTo(x, 0); g.lineTo(x + 9 * d, 0); g.lineTo(x, 13); g.fill(); } }
  for (let t = Math.floor(from / 240) * 240; t < end; t += 240) { const beat = t % BEAT === 0; if (beat ? tight > 60 : W * 240 / long > 14) { g.fillStyle = beat ? "#b9a294" : "#6d5b57"; g.fillRect(X(t), beat ? RULER - 9 : RULER - 6, 1, beat ? 7 : 4); } if (beat && t % BAR && tight > 240 && !p.fills.some((f) => t >= f.at && X(t) < X(f.at) + 130 && t < f.at + f.length)) { g.fillStyle = "#a8958a"; g.font = "500 12px Saira"; g.fillText(placeName(t), X(t) + 5, 11); } }
  // fills: a darker stretch, edged with teeth
  for (const f of p.fills) { const a = X(f.at), b = X(f.at + f.length), mine = f.id === picked; if (b < GUTTER || a > w) continue; g.globalAlpha = get("g_fill") > 0 ? 1 : .45; g.fillStyle = "#050203b8"; g.fillRect(a, RULER, b - a, bottom - RULER); g.save(); g.beginPath(); g.rect(a, RULER, b - a, bottom - RULER); g.clip(); g.strokeStyle = mine ? "#e0353f44" : "#a5262f2e"; g.lineWidth = 5; for (let x = a - (bottom - RULER); x < b; x += 18) { g.beginPath(); g.moveTo(x, bottom); g.lineTo(x + bottom - RULER, RULER); g.stroke(); } g.restore();
    teeth(g, a, b, RULER, 5, 9); g.fillStyle = mine ? "#ff5a5f" : "#9c242d"; g.fill(); g.fillStyle = mine ? "#ff5a5f" : "#9c242d"; g.fillRect(a, RULER, 1.5, bottom - RULER); g.fillRect(b - 1.5, RULER, 1.5, bottom - RULER);
    g.font = "600 12px Saira"; const text = FILLS[f.type][0].toUpperCase(), room = b - a - 4, wide = Math.min(room, g.measureText(text).width + 18); plate(g, a + 2, RULER - 15, wide, 15, 4); g.fillStyle = mine ? shade(g, RULER - 15, RULER, "#e0404a", "#8a1a23") : shade(g, RULER - 15, RULER, "#5c161c", "#30090d"); g.fill(); g.strokeStyle = mine ? "#ffc2b4" : "#b5434a"; g.lineWidth = 1; g.stroke(); g.save(); g.clip(); g.fillStyle = "#ffe9dc"; g.fillText(text, a + 11, RULER - 7); g.restore(); g.globalAlpha = 1; }
  // bars: thin metal posts with a rivet, and their number on a plate
  for (let t = Math.floor(from / BAR) * BAR; t <= end; t += BAR) { const x = X(t); g.fillStyle = "#000"; g.fillRect(x - 2, 0, 4, bottom); const m = g.createLinearGradient(x - 1.5, 0, x + 1.5, 0); m.addColorStop(0, "#d2bfae"); m.addColorStop(.5, "#7d6c66"); m.addColorStop(1, "#2e2526"); g.fillStyle = m; g.fillRect(x - 1, 0, 2, bottom); if (t < end && !p.fills.some((f) => t >= f.at && t < f.at + 480)) { const on = region && t >= region.from && t < region.to; g.fillStyle = on ? "#fff" : BONE; g.font = "600 14px Saira"; if (tight > 26 || t / BAR % 4 === 0) g.fillText(t / BAR + 1, x + 6, 11); } }
  // the hits
  const tone = sqPitch(p, rows[1]), root = get("b_root"); if (tone.high > tone.low) for (let n = tone.low; n <= tone.high; n++) if (n % 12 === 0) { const y = tone.top(n) + tone.tall; g.strokeStyle = "#b9756a33"; g.setLineDash([2, 5]); g.beginPath(); g.moveTo(GUTTER, y); g.lineTo(w, y); g.stroke(); g.setLineDash([]); }
  for (const n of p.notes) {
    const x = X(n.at) + 2; if (n.at >= end || n.at + n.length <= from) continue; const off = covered(n, p), on = chosen.has(n), o = rowOf(n), row = rows[o]; if (!row) continue; const deep = row[1] - row[0]; g.globalAlpha = off ? .16 : .35 + .65 * n.chance;
    if (o === 0) { const ww = Math.max(4, W * Math.min(240, n.length) / long - 4); kickBlock(g, x, row[0] + 3, ww, deep - 6, n.velocity, on); if (n.repeat > 1) for (let k = 1; k < n.repeat; k++) { g.fillStyle = "#0a0607"; g.fillRect(x + ww * k / n.repeat - 1, row[0] + 3, 2, deep - 6); } }
    else if (o === 1) { const rest = W * n.length / long - 4, ww = Math.max(4, W * (held.get(n) ?? n.length * get("g_gate")) / long - 4), y = tone.top(n.pitch); bassBlock(g, x, y, ww, tone.tall, n.velocity, on, n.repeat, rest); if (ww > 34 && !off) { g.font = "600 13px Saira"; g.fillStyle = "#1207089e"; const text = noteName(Math.max(0, root + n.pitch)); g.fillText(text, x + 6, y + tone.tall - 9); g.fillStyle = "#fff0e6"; g.fillText(text, x + 5, y + tone.tall - 10); } else if (n.pitch && ww > 13 && !off) { g.font = "600 12px Saira"; g.fillStyle = "#fff0e6"; g.fillText(`${n.pitch > 0 ? "+" : ""}${n.pitch}`, x + 2, y + tone.tall - 9); } }
    else { const ww = Math.max(4, W * (n.lane === RISER ? n.length : Math.min(240, n.length)) / long - 3); drumBlock(g, x, row[0] + 2, ww, deep - 4, n.velocity, on, DRUMS[n.lane - 2][0]); }
    if (n.look && !off) rune(g, x + (o ? 8 : Math.max(6, W * Math.min(240, n.length) / long - 10)), (o ? tone.top(n.pitch) : row[0] + 3) + 9, on); g.globalAlpha = 1;
  }
  if (sqHold?.box) { const [a, b, c, d] = sqHold.box; g.fillStyle = "#ff5a5f1c"; g.strokeStyle = "#ff8a80"; g.lineWidth = 1; g.fillRect(X(a), c, X(b) - X(a), d - c); g.strokeRect(X(a), c, X(b) - X(a), d - c); }
  if (long < total) { const y = h - 7; g.fillStyle = "#0a0707"; g.fillRect(GUTTER, y, W, 6); for (const n of p.notes) { g.fillStyle = n.lane ? "#8f2831" : "#b5a596"; g.fillRect(GUTTER + W * n.at / total, y + (n.lane === 1 ? 3 : 0), Math.max(1, W * 100 / total), 3); } g.fillStyle = "#ff5a5f3d"; g.strokeStyle = "#ff7a74"; g.lineWidth = 1; g.fillRect(GUTTER + W * from / total, y - 1, W * long / total, 8); g.strokeRect(GUTTER + W * from / total + .5, y - .5, W * long / total - 1, 7); }
  g.restore();
  // the name of each track on its plate
  rows.forEach((row, k) => { if (!row) return; const [a, b] = row; plate(g, 1, a, GUTTER - 9, b - a, Math.min(6, (b - a) / 4)); g.fillStyle = shade(g, a, b, "#3b3334", "#1b1617"); g.fill(); worn(g, .7); g.lineWidth = 1; g.strokeStyle = shade(g, a, b, "#8d7d76", "#3a3131"); g.stroke(); g.fillStyle = [BONE, HOT, "#b9b2ae"][k]; g.font = `600 ${k === 2 ? 12 : 15}px Saira`; g.textAlign = "center"; g.fillText(["KICK", "BASS", "DRUMS"][k], (GUTTER - 7) / 2, (a + b) / 2 + 1); g.textAlign = "left"; if (k < 2 && b - a > 46) { g.save(); g.strokeStyle = k ? "#a5303a" : "#9b8a7c"; g.lineWidth = 1.5; for (const s of [1, -1]) { const y = s > 0 ? b - 10 : a + 10; g.beginPath(); g.moveTo(12, y); g.lineTo(19, y - 5 * s); g.lineTo(26, y); g.lineTo(29.5, y - 4 * s); g.lineTo(33, y); g.lineTo(40, y - 5 * s); g.lineTo(47, y); g.stroke(); } g.restore(); } });
}
/** The hits are painted once and kept; only the playhead, and the light it brings to what it crosses, is drawn at every frame. */
function drawSequencer(c) {
  const s = surface(c); if (!s) return; const [g, w, h] = s, b = sqPaint.base, now = headAt(); if (playing && now >= 0 && !sqHold && sqLong() < current().bars * BAR && (now < sqFrom || now >= sqFrom + sqLong())) { sqFrom = Math.floor(now / sqLong()) * sqLong(); sqStale = true; }
  if (sqStale || b.width !== c.width || b.height !== c.height) { b.width = c.width; b.height = c.height; const q = b.getContext("2d"), k = c.width / w; q.setTransform(k, 0, 0, k, 0, 0); sqPaint.metal = null; paintSequencer(q, w, h); sqStale = false; } g.drawImage(b, 0, 0, w, h);
  if (now < 0) return; const { from, long } = sqView, p = current(), W = w - GUTTER, X = (t) => GUTTER + W * (t - from) / long, rows = sqRows(p, h), total = p.bars * BAR; g.save(); g.beginPath(); g.rect(GUTTER, 0, W, h); g.clip();
  const tone = sqPitch(p, rows[1]); for (const n of p.notes) { const d = now - n.at, lasts = n.lane === BASS ? Math.max(200, n.length) : 300; if (d < 0 || d > lasts || covered(n, p) || !rows[rowOf(n)]) continue; const a = (1 - d / lasts) ** 1.5 * .75, o = rowOf(n), [y0, y1] = rows[o], wide = Math.max(4, W * (o === 1 ? sqPaint.held?.get(n) ?? n.length : Math.min(240, n.length)) / long - 4), x = X(n.at) + 2; g.globalCompositeOperation = "lighter"; g.globalAlpha = a; if (o === 1) blade(g, x, tone.top(n.pitch), wide, tone.tall); else plate(g, x, y0 + 3, wide, y1 - y0 - 6, Math.min(7, wide / 3)); g.fillStyle = o === 0 ? "#8a4a38" : "#a5303a"; g.fill(); }
  g.globalCompositeOperation = "source-over"; g.globalAlpha = 1; const x = X(now), bottom = (rows[1] || rows[0])[1]; const trail = g.createLinearGradient(x - 26, 0, x, 0); trail.addColorStop(0, "#ff3a4400"); trail.addColorStop(1, "#ff3a4430"); g.fillStyle = trail; g.fillRect(x - 26, RULER, 26, bottom - RULER); g.shadowColor = "#ff2a35"; g.shadowBlur = 8; g.fillStyle = "#ff6b67"; g.fillRect(x - .75, 4, 1.5, bottom - 4); g.beginPath(); g.moveTo(x - 6, 0); g.lineTo(x + 6, 0); g.lineTo(x, 13); g.fill(); g.restore();
}
