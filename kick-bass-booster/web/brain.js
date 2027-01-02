// What thinks: the style in use, locks, macros and morphs, A and B, the history, the generator and Smart Mix. The measuring and the making are done by the engine (Smart.cpp, Make.cpp), here they are asked for, shown and applied.
let brain = () => {}, serials = 0; const asking = {};             // each host answers in its own way
/** Asks the engine something that takes a while. Only the newest question of its kind gets an answer. */
function ask(t, more, done) { const kind = t === "hear" || t === "smart" ? "ear" : t; asking[kind] = { t, serial: ++serials, done }; brain({ t, serial: serials, style: styleNow(), ...more }); }
function answered(t, serial, data) { const kind = t === "hear" || t === "smart" ? "ear" : t, a = asking[kind]; if (!a || a.serial !== serial) return; asking[kind] = null; a.done(typeof data === "string" ? JSON.parse(data) : data); drawn = ""; }

// ---------------------------------------------------------------- style, locks, easy and pro
const styleInfo = (id) => sounds.styles?.find((s) => s.id === id), styleLabel = (id) => styleInfo(id)?.label || id || "Your own";
/** The style everything listens to: the ranking of the presets, the generator, the grooves and fills on offer, what Smart Mix aims at. */
const styleNow = () => styleInfo(names.style) ? names.style : styles()[0];
/** Styles whose sounds usually go along, nearest first. The tempo decides the rest. */
const NEAR = { "Progressive": ["Hypnotic", "Classic"], "Twilight": ["Classic", "Darkpsy", "Forest"], "Forest": ["Darkpsy", "Twilight", "Hypnotic"], "Darkpsy": ["Forest", "Twilight", "Hi-Tech"], "Hi-Tech": ["Psycore", "Darkpsy"], "Psycore": ["Hi-Tech", "Experimental"], "Hypnotic": ["Progressive", "Forest"], "Classic": ["Progressive", "Twilight"], "Experimental": ["Forest", "Psycore", "Hypnotic"] };
const locked = (what) => (names.locks || "").split(" ").includes(what);
function lock(what) { const l = new Set((names.locks || "").split(" ").filter(Boolean)); l.has(what) ? l.delete(what) : l.add(what); names.locks = [...l].join(" "); label(); showBrain(); say(l.has(what) ? ONLY ? `The ${what} is locked: the generator leaves it alone.` : `The ${what} is locked: styles, pairs, the generator and Smart Mix leave it alone.` : `The ${what} is free again.`); }
/** Single controls the player has pinned (Alt and click): nothing but a hand moves them. */
const pinned = (i) => (names.pins || "").split(" ").includes(P[i]?.id);
function pin(i) { const l = new Set((names.pins || "").split(" ").filter(Boolean)), id = P[i].id; l.has(id) ? l.delete(id) : l.add(id); names.pins = [...l].join(" "); label(); for (const k of knobs) k.show(); say(l.has(id) ? `${P[i].name} is pinned: only your hand moves it.` : `${P[i].name} is free again.`); }
const frozen = (i) => pinned(i) || locked("kick") && P[i].id[0] === "k" || locked("bass") && P[i].id[0] === "b" || locked("groove") && P[i].id[0] === "g";
const EASY_PAGES = ["main", "presets"];
/** Kick and bass move together, so what was in tune stays in tune. */
function moveKey(by) { if (ONLY === "kick") { const ids = ["k_start", "k_end"].map((id) => index[id]), way = 2 ** (by / 12), end = state[ids[1]] * way, k = P[ids[1]]; if (end < k.min || end > k.max) return; if (pinned(ids[1])) return say("The pitch is pinned."); remember("Key"); for (const i of ids) if (!pinned(i)) set(i, Math.min(P[i].max, Math.max(P[i].min, state[i] * way))); endEdit(); return refresh(); }
  const to = get("b_root") + by, p = P[index.b_root]; if (to < p.min || to > p.max) return; if (locked("bass") || pinned(index.b_root)) return say("The bass is locked."); remember("Key"); set(index.b_root, to); if (!ONLY && !locked("kick")) for (const id of ["k_start", "k_end"]) { const i = index[id]; if (!pinned(i)) set(i, Math.min(P[i].max, Math.max(P[i].min, state[i] * 2 ** (by / 12)))); } endEdit(); refresh(); }
function freshStyle() { made.style = ""; best.key = ""; }
function setEasy(easy) { if (easy && !EASY_PAGES.includes(page)) go("main"); names.view = easy ? "easy" : "pro"; label(); showBrain(); drawn = ""; sqStale = true; showKeyboard(); showPattern(); }

// ---------------------------------------------------------------- macros and morphs: the same sums as Scene.cpp, which is what sounds
let scene = { routes: [[], [], [], []], kick: null, bass: null }; const MACROS = ["w_kick", "w_bass", "w_groove", "w_energy"];
function sceneFrom(d) { let i = 0; const pairs = () => { const o = []; for (let n = d[i++]; n > 0; n--) { o.push([d[i], d[i + 1]]); i += 2; } return o; }, s = { routes: [pairs(), pairs(), pairs(), pairs()] }; for (const side of ["kick", "bass"]) { const l = pairs(); s[side] = l.length ? Object.fromEntries(l) : null; } return s; }
function sceneList(s) { const d = []; for (const l of s.routes) { d.push(l.length); for (const r of l) d.push(...r); } for (const side of ["kick", "bass"]) { const l = s[side] ? Object.entries(s[side]) : []; d.push(l.length); for (const [i, v] of l) d.push(+i, v); } return d; }
/** One half alone: its macros do not hold what the other half would do. */
const ownScene = (s) => ONLY ? { ...s, routes: s.routes.map((l) => l.filter(([i]) => ownParam(P[i].id))), [ONLY === "kick" ? "bass" : "kick"]: null } : s;
const tellScene = () => post({ t: "scene", data: sceneList(scene) });
const morphs = (side, i) => P[i].id[0] === side[0] && P[i].id !== "b_root";
/** The values that are heard: the knobs, moved by the morphs and the macros. */
function heardState(s = state) {
  const v = [...s]; for (const [side, id] of [["kick", "w_kmorph"], ["bass", "w_bmorph"]]) { const way = s[index[id]], goal = scene[side]; if (way > 0 && goal) for (const [i, to] of Object.entries(goal)) if (P[i].choices) { if (way >= .5) v[i] = to; } else v[i] = way >= 1 ? to : real(+i, norm(+i, v[i]) + way * (norm(+i, to) - norm(+i, v[i]))); }
  MACROS.forEach((id, m) => { const by = s[index[id]]; if (by) for (const [i, a] of scene.routes[m]) v[i] = real(i, norm(i, v[i]) + by * a); }); return v;
}
const heardNow = (id) => heardState()[index[id]];
/** Leads a morph to a sound of the bank. */
function morphTo(side, p) {
  if (!p) return; remember(`Morph to ${p.name}`); const s = [...state]; P.forEach((q, i) => { if (q.id[0] === side[0] && q.id in p.values) s[i] = p.values[q.id]; }); if (side === "kick" && !samples[0]) { s[index.ks_level] = 0; s[index.ks_synth] = 1; } onMyNote(side, s);
  scene = { ...scene, [side]: Object.fromEntries(P.flatMap((q, i) => morphs(side, i) ? [[i, s[i]]] : [])) }; names.goals = { ...names.goals, [side]: p.name }; tellScene(); label(); if (get(side === "kick" ? "w_kmorph" : "w_bmorph") === 0) set(index[side === "kick" ? "w_kmorph" : "w_bmorph"], .5); endEdit(); refresh();
}
/** The blend becomes the sound of the knobs, and the morph goes back to 0: nothing is heard to change. */
function settle(side) {
  const id = side === "kick" ? "w_kmorph" : "w_bmorph"; if (!get(id) || !scene[side]) return; const s = [...state]; for (const m of MACROS) s[index[m]] = 0; const v = heardState(s); for (const i of Object.keys(scene[side])) if (v[i] !== state[i]) set(+i, v[i]); set(index[id], 0); names[side] = `${names[side]} / ${names.goals?.[side] || ""}`.slice(0, 40); label();
}
/** A sound that comes in is heard as it is: the morph and the character of its side go back to rest. */
const atRest = (s, kinds) => { if (kinds.includes("k")) s[index.w_kick] = s[index.w_kmorph] = 0; if (kinds.includes("b")) s[index.w_bass] = s[index.w_bmorph] = 0; return s; };

let assigning = -1;
function showAssign() {
  $("#assign").hidden = assigning < 0; if (assigning < 0) return; const list = scene.routes[assigning], change = (routes) => { scene = { ...scene, routes: scene.routes.map((l, m) => m === assigning ? routes : l) }; tellScene(); refresh(); showAssign(); };
  for (const b of $$("#awhich button")) b.setAttribute("aria-pressed", +b.dataset.v === assigning); const box = $("#aroutes"); box.replaceChildren(...list.map(([i, a], k) => {
    const row = el("div", "route"), amount = el("input"); amount.type = "range"; amount.min = -100; amount.max = 100; amount.value = Math.round(a * 100); amount.setAttribute("aria-label", `How far ${P[i].name} moves`); const text = el("b", "", `${a > 0 ? "+" : ""}${Math.round(a * 100)} %`);
    amount.onpointerdown = () => remember("Macro"); amount.oninput = () => { text.textContent = `${amount.value > 0 ? "+" : ""}${amount.value} %`; scene.routes[assigning][k] = [i, amount.value / 100]; }; amount.onchange = () => change(scene.routes[assigning].map((r) => [...r]));
    row.append(el("span", "", `${P[i].group === "KICK" ? "Kick " : P[i].group === "BASS" ? "Bass " : ""}${P[i].name}`), amount, text, el("button", "", "Remove", () => { remember("Macro"); change(list.filter((_, n) => n !== k)); })); return row;
  })); if (!list.length) box.append(el("p", "empty", "This macro moves nothing yet. Add a control below."));
  const add = $("#aadd"); add.replaceChildren(); option(add, -1, "Add a control"); for (const group of [...new Set(P.map((p) => p.group))]) { const g = document.createElement("optgroup"); g.label = group; P.forEach((p, i) => { if (p.group === group && ownParam(p.id) && !p.choices && p.id[0] !== "w" && !list.some((r) => r[0] === i)) option(g, i, p.name); }); if (g.children.length) add.append(g); } add.disabled = list.length >= 24; add.onchange = () => { if (+add.value < 0) return; remember("Macro"); change([...list, [+add.value, .3]]); };
  $("#astandard").onclick = () => { remember("Macro"); change(ownScene(sceneFrom(sounds.scene)).routes[assigning]); };
}

// ---------------------------------------------------------------- A and B, and the history
let ab = { at: "A", other: null };
/** Puts a kept moment back: sound, names, loops, macros. What concerns the window (easy or pro, locks) stays as it is now. */
function jump(s) {
  state = [...s.state]; const { view, locks, pins, motion } = names; names = { ...s.names, view, locks, pins, motion }; const had = loops; loops = [...s.loops]; tellLoops([0, 1, 2, 3].filter((k) => loops[k] !== had[k])); if (s.scene !== scene) { scene = s.scene; tellScene(); } post({ t: "load", state: [...state] }); label(); refresh(); showUndo(); showBrain();
}
function useAB(to) { if (to === ab.at) return; const mine = copy(), other = ab.other; remember(`Version ${ab.at}`); ab = { at: to, other: mine }; if (other) jump(other); else say(`${to} starts as a copy of ${to === "A" ? "B" : "A"}. Change what you like, then go back and forth.`); showBrain(); }
function showHistory(open = $("#history").hidden) {
  $("#history").hidden = !open; if (!open) return; const rows = []; past.forEach((s, k) => { const last = rows[rows.length - 1]; if (last && last.what === s.what) last.k = Math.min(last.k, k); else rows.push({ what: s.what, k, at: s.at, kick: s.names.kick, bass: s.names.bass }); });
  $("#hlist").replaceChildren(...rows.reverse().slice(0, 40).map((r) => { const b = el("button", "", undefined, () => { const s = past[r.k]; remember("History"); jump(s); showHistory(true); }); b.append(el("b", "", `Before: ${r.what}`), el("small", "", `${ONLY ? r[ONLY] : `${r.kick} + ${r.bass}`}, ${ago(r.at)}`)); return b; })); if (!rows.length) $("#hlist").append(el("p", "empty", "Nothing has changed yet. Every change you make can be found here again."));
}
const ago = (t) => { const s = Math.round((performance.now() - t) / 1000); return s < 60 ? "just now" : s < 3600 ? `${Math.floor(s / 60)} min ago` : `${Math.floor(s / 3600)} h ago`; };
function quickSave() { if (ONLY) { const n = bank(ONLY).filter((p) => p.mine).length + 1, own = names[ONLY].slice(0, 33); return savePreset(ONLY, bank(ONLY).some((p) => p.name === own) ? `${own} ${n}` : own, styleNow()); } const n = bank("pair").filter((p) => p.mine).length + 1, name = `${names.kick} + ${names.bass}`.slice(0, 33); savePreset("pair", bank("pair").some((p) => p.name === name) ? `${name} ${n}` : name, styleNow()); }

// ---------------------------------------------------------------- how well the two go together
const PARTS_OF_FIT = ["Same note", "Room for both", "Phase", "Balance", "Punch", "Tone"];
let heard = null, heardKey = "", heardWait = 0, loopIds = new WeakMap(), loopCount = 0;
const loopId = (l) => { if (!l) return 0; if (!loopIds.has(l)) loopIds.set(l, ++loopCount); return loopIds.get(l); };
const soundKey = () => [state.join(), bpm.toFixed(1), samples.map((s) => s?.name), loopId(loop), styleNow(), JSON.stringify(scene.routes), names.goals?.kick, names.goals?.bass].join("|");
/** The loop is listened to again once nothing has moved for a moment. */
function watchHearing() {
  if (ONLY || page !== "main" && page !== "mix" || smart.busy || listening) return; const key = soundKey(); if (key === heardKey) return; heardKey = key; clearTimeout(heardWait); $("#fit").classList.add("old");
  heardWait = setTimeout(() => { if (!smart.busy) ask("hear", {}, (h) => { heard = h; $("#fit").classList.remove("old"); showFit(); showSmart(); }); else heardKey = ""; }, heard ? 420 : 60);
}
const fitWord = (n) => n >= 92 ? "Locked together" : n >= 80 ? "Works well" : n >= 62 ? "Could be tighter" : "They fight";
function fitReason(s) {
  const h = heard, weak = s.parts.map((v, k) => [v, k]).sort((a, b) => a[0] - b[0])[0]; if (weak[0] >= 85) return "Same note, room for both, phases that add up";
  return [`Kick and bass are ${Math.abs(h.apart).toFixed(1)} semitones apart`, h.bassLeft > -16 ? "The bass is still there when the kick lands" : `${Math.round(h.shared * 100)} % of the low end is shared`, "Their low ends partly cancel", h.lead < 0 ? "The bass covers the kick" : `The kick is ${h.lead.toFixed(1)} dB over the bass`, h.attack < 5 ? "The attack of the kick is covered" : `The kick lasts ${Math.round(h.kick.length)} ms`, "The tone is unusual for this style"][weak[1]];
}
function showFit() {
  const mixed = smart.found && smart.applied && !touched(), gain = mixed && smart.found.after.total - smart.found.before.total; $("#mba").hidden = !mixed; for (const b of $$("#mba button")) b.setAttribute("aria-pressed", (b.dataset.v === "1") === smart.before); $("#fit").classList.toggle("mixed", !!mixed); $("#gosmart").disabled = smart.busy;
  if (smart.busy) { $("#fitword").textContent = "Listening..."; $("#fitwhy").textContent = "Trying corrections on the whole loop"; return; } if (!heard) return; const s = heard.score, silent = heard.kick.rms < -60 || heard.bass.rms < -60; const total = mixed ? smart.found[smart.before ? "before" : "after"].total : s.total; if (silent) $("#fitn").textContent = "--"; else showScore(total); $("#fitword").textContent = silent ? "One is silent" : mixed ? smart.before ? "As it was" : gain >= .5 ? `+${Math.round(gain)}` : "Smart Mix is on" : fitWord(total); $("#fitwhy").textContent = silent ? "" : mixed ? smart.before ? "Without Smart Mix" : `${Math.round(smart.found.before.total)} before Smart Mix` : fitReason(s); if (silent) $("#fit").style.setProperty("--fit", 0);
  $("#fit").title = silent ? "" : `How well kick and bass go together for ${styleLabel(styleNow())}, measured on the loop. ${PARTS_OF_FIT.map((n, k) => `${n} ${Math.round(s.parts[k])}`).join(", ")}.`;
}

/** The score on Main and on the Smart Mix page. After Smart Mix it climbs, or falls back, in front of the player. */
const climb = { at: null, from: 0, to: null, since: 0 };
function writeScore(v) { climb.at = v; for (const [id, box] of [["#fitn", $("#fit")], ["#sscore", $("#sscore").parentNode]]) { $(id).textContent = Math.round(v); box.style.setProperty("--fit", v); } }
function showScore(v) { if (climb.to !== null && Math.abs(v - climb.to) < .01) return; if (climb.at !== null && smart.applied && !touched() && motionNow() !== "still") { climb.from = climb.at; climb.to = v; climb.since = performance.now(); } else { climb.to = null; writeScore(v); } }
function climbing(now) { if (climb.to === null || !climb.since) return; const p = Math.min(1, (now - climb.since) / 900); writeScore(climb.from + (climb.to - climb.from) * (1 - (1 - p) ** 3)); if (p === 1) climb.since = 0; }
/** Smart Mix from the main page: it listens, corrects, and stays there. The page with the details is one touch on the score away. */
function mixHere() { if (smart.how === "manual") smart.how = "assisted"; runSmart(true); }

// ---------------------------------------------------------------- the generator
const MAKES = [["Quick", "quick", "A kick, a bass and a groove"], ["Kick", "kick", "New kicks for this bass"], ["Bass", "bass", "New basses for this kick"], ["Groove", "groove", "New patterns for this sound"], ["Variations", "near", "Close to what you have"], ["Experimental", "wild", "Across all styles, and further"]].filter(([, what]) => !ONLY || what !== (ONLY === "kick" ? "bass" : "kick"));
if (ONLY) for (const m of MAKES) { if (m[1] === "quick") m[2] = `A ${ONLY} and a groove`; if (m[1] === ONLY) m[2] = ONLY === "kick" ? "New kicks, on your note" : "New basses, on your note"; }
const WISHES = [["intensity", "Intensity"], ["complexity", "Complexity"], ["aggression", "Aggressive"], ["organic", "Organic"], ["clean", "Clean"], ["variation", "Variation"]];
const wish = { what: "quick", intensity: 0, complexity: 0, aggression: 0, organic: 0, clean: 0, variation: .4, type: -1 }, made = { list: [], seed: 1 + Math.floor(Math.random() * 60000), busy: false, style: "" };
class WishKnob extends Knob { info() { return this.i; } read() { return wish[this.i.id]; } write(v) { wish[this.i.id] = v; this.show(); } keep() {} }
/** What a press on Generate may touch, once the locks have had their say. */
function reach() { const w = wish.what, some = (k) => !locked(k) && (!ONLY || k === ONLY || k === "groove"); return { kick: (w === "quick" || w === "kick" || w === "near" || w === "wild") && some("kick"), bass: (w === "quick" || w === "bass" || w === "near" || w === "wild") && some("bass"), groove: (w === "groove" || w === "quick" && pristine() || w === "wild" && pristine()) && some("groove") }; }
function generate() {
  if (made.busy) return; const r = reach(); if (!r.kick && !r.bass && !r.groove) return say("Everything this would change is locked. Open a lock first."); const seed = made.seed++, style = styleNow(), count = 4, grooves = r.groove ? newGrooves(style, seed, count) : [];
  const add = (list) => { made.busy = false; made.list = [...list.map((x, k) => ({ id: `g${seed}-${k}`, what: MAKES.find((m) => m[1] === wish.what)[0], style, kick: x.kick, bass: x.bass, from: x.from, score: x.score, values: x.values, groove: grooves[k] })), ...made.list].slice(0, 32); showCreate(); $("#cards").scrollTop = 0; };
  if (!r.kick && !r.bass) return add(grooves.map((g) => ({ kick: "", bass: "", from: g.from, values: [] })));
  made.busy = true; showCreate(); ask("make", { wish: { kick: r.kick, bass: r.bass, near: wish.what === "near", wild: wish.what === "wild", intensity: wish.intensity, complexity: wish.complexity, aggression: wish.aggression, organic: wish.organic, clean: wish.clean, variation: wish.variation, type: wish.type, seed, count } }, (l) => { add(l); if (!l.length) say("Nothing good enough came out this time. Press Generate again, or open the wishes a little."); });
}
function madeState(m) { const s = [...state]; for (const [i, v] of m.values) if (!pinned(i)) s[i] = v; if (m.groove && !s[index.g_groove]) s[index.g_groove] = 2; return atRest(s, (m.kick ? "k" : "") + (m.bass ? "b" : "")); }
function keepMade(m) {
  startedByListening = false; stopListening(); remember(`Generated ${m.what}`); state = madeState(m); if (m.groove) { chosen.clear(); region = null; loop = m.groove.loop; tellLoops([get("g_slot")]); } if (m.kick) names.kick = m.kick; if (m.bass) names.bass = m.bass; names.pair = ""; post({ t: "load", state: [...state] }); label(); refresh(); showCreate(); say("Kept. Undo or the history bring back what you had.");
}
function showCreate() {
  const open = creating, box = $("#create"); box.hidden = !open; $("#main").classList.toggle("creating", open); $("#generate").setAttribute("aria-pressed", open); if (!open) return; const r = reach(), change = [r.kick && "kick", r.bass && "bass", r.groove && "groove"].filter(Boolean);
  for (const b of $$("#cwhat button")) b.setAttribute("aria-pressed", b.dataset.v === wish.what); $("#ctype").value = wish.type; $("#cstyle").value = styleNow(); $("#cabout").textContent = `${MAKES.find((m) => m[1] === wish.what)[2]}. ${change.length ? `Changes the ${change.join(", the ").replace(/, the ([^,]*)$/, " and the $1")}.` : "Everything is locked."}`; const go = $("#cgo"); go.disabled = made.busy; go.textContent = made.busy ? "Listening..." : "Generate";
  const card = (id, title, text, score, hear, buttons) => { if (ONLY) score = undefined; const c = el("div", "card"); c.classList.toggle("on", listening === id); const head = el("div", "cardhead"); head.append(el("b", "", title), ...(score === undefined ? [] : [el("i", "", String(Math.round(score)))])); const row = el("div", "seg"), b = el("button", "", listening === id ? "Stop" : "Listen", hear); b.setAttribute("aria-pressed", listening === id); row.append(b, ...buttons); c.append(head, el("p", "", text), row); return c; };
  $("#cards").replaceChildren(card("now", "What you have", ONLY ? names[ONLY] : `${names.kick} + ${names.bass}`, heard?.score.total, () => audition("now", [...state], loop, bpm), []), ...made.list.map((m) => card(m.id, m.kick || m.bass ? [m.kick, m.bass].filter(Boolean).join(" + ") : m.groove.name, [m.from, m.groove && (m.kick || m.bass) && `Groove: ${m.groove.name}`].filter(Boolean).join(". "), m.score, () => audition(m.id, madeState(m), m.groove ? m.groove.loop : loop, bpm), [el("button", "hot", "Keep", () => keepMade(m))])));
}
let creating = false; function openCreate(on) { creating = on; if (on) closeChooser(); if (on && page !== "main") go("main"); if (!on && /^g\d|^now$/.test(listening || "")) stopListening(); showCreate(); }

// ---------------------------------------------------------------- Smart Mix
const smart = { how: "assisted", amount: 1, found: null, on: new Set(), base: null, aim: null, applied: false, before: false, busy: false, spot: null };
const signed = (x, unit, digits = 1) => `${x > 0 ? "+" : ""}${x.toFixed(digits)} ${unit}`, asNote = (hz) => noteName(Math.round(69 + 12 * Math.log2(hz / 440))), percent = (x) => `${Math.round(x * 100)} %`;
const FIXES = {
  rumble: ["Clean the bottom of the kick", (a, b) => `Under its note, where nobody hears a pitch, the kick still holds a lot of energy (${signed(a, "dB")}, then ${signed(b, "dB")}). It only eats headroom.`],
  tune: ["Tune the kick to the bass", (a) => `The kick lands ${Math.abs(a).toFixed(1)} semitones ${a > 0 ? "under" : "above"} the note of the bass. On the same note they sound like one instrument.`],
  gate: ["Stop the bass before the kick", (a, b) => `When a kick lands, the bass before it is still at ${a.toFixed(0)} dB. Shorter notes leave the attack alone: ${b.toFixed(0)} dB.`],
  tail: ["Shorten the kick", (a, b) => `${percent(a)} of the low end of the bass is played over the end of the kick. A shorter kick brings that to ${percent(b)}.`],
  share: ["Let the bass step back", (a, b) => `The Booster lowers the bottom of the bass while the kick sounds. Shared low end: ${percent(a)}, then ${percent(b)}.`],
  phase: ["Put the low ends in phase", (a, b) => `Where they overlap, kick and bass ${a < 0 ? "partly cancel" : "hardly add up"}: ${signed(a, "dB")}, then ${signed(b, "dB")}. This depends on the tempo.`],
  bassring: ["Calm a ringing bass", (a, b) => `One frequency of the bass stands ${a.toFixed(0)} dB over what surrounds it. A cut right there brings it to ${b.toFixed(0)} dB.`],
  kickring: ["Calm a ringing kick", (a, b) => `One frequency of the kick stands ${a.toFixed(0)} dB over what surrounds it, ${b.toFixed(0)} dB after the cut.`],
  mud: ["Clear the low mids", (a, b) => `Between 180 and 450 Hz there is more than this style usually holds (${signed(a, "dB")} of the whole, then ${signed(b, "dB")}). It blurs both.`],
  speak: ["Let the bass be heard on small speakers", (a, b) => `Almost nothing of the bass is above its bottom (${signed(a, "dB")}). A little more on top: ${signed(b, "dB")}.`],
  attack: ["Bring the attack of the kick out", (a, b) => `Above 2 kHz the bass covers the kick: the attack is ${signed(a, "dB")} over it, ${signed(b, "dB")} after.`],
  mono: ["Keep the bottom in the middle", (a, b) => `The bass is wide where a club plays in mono (${signed(a, "dB")} on the sides, then ${signed(b, "dB")}).`],
  level: ["Balance the volumes", (a, b) => a < b ? `The kick is ${signed(a, "dB")} against the bass. Once the bass comes down it is ${b < 0 ? `only ${(-b).toFixed(1)} dB under, the usual balance here` : `${b.toFixed(1)} dB over`}.` : `The kick is ${a.toFixed(1)} dB over the bass, which gets lost. ${b.toFixed(1)} dB is what this style does.`],
  headroom: ["Leave some headroom", (a, b) => `Together they reach ${signed(a, "dB")}: the output would clip. The Master comes down to ${signed(b, "dB")}, nothing is squeezed.`],
};
const MOMENTS = { overlap: ["Low ends on top of each other", (m) => `${percent(m.amount)} of this bass note is played over the kick`], cancel: ["They cancel", (m) => `Kick and bass lose ${Math.abs(m.amount).toFixed(1)} dB against each other here`], tail: ["The bass runs into the kick", (m) => `The bass is still at ${m.amount.toFixed(0)} dB when this kick lands`], loud: ["A bass note sticks out", (m) => `This note${m.pitch ? ` (${m.pitch > 0 ? "+" : ""}${m.pitch} st)` : ""} is ${m.amount.toFixed(1)} dB louder than the others`], weak: ["A bass note gets lost", (m) => `This note${m.pitch ? ` (${m.pitch > 0 ? "+" : ""}${m.pitch} st)` : ""} is ${Math.abs(m.amount).toFixed(1)} dB quieter than the others`], clash: ["Two notes rub", (m) => `This bass note is ${m.amount.toFixed(1)} semitones from the kick it is played over`] };
/** Listens to the whole loop and looks for corrections. Automatic: they are applied at once. */
function runSmart(here = false) {
  if (smart.busy) return; stopListening(); stopTrial(); if (get("w_kmorph") || get("w_bmorph")) { remember("Smart Mix"); settle("kick"); settle("bass"); endEdit(); }
  smart.busy = true; smart.found = null; clearTimeout(heardWait); showSmart(); showFit(); const at = soundKey();
  ask("smart", {}, (r) => { smart.busy = false; if (soundKey() !== at) { say("The sound changed while it was listening. Press Smart Mix again."); showFit(); return showSmart(); } smart.found = r; smart.base = [...state]; smart.aim = null; smart.applied = smart.before = false; smart.on = new Set(r.fixes.filter((f) => !f.values.some(([i]) => frozen(i))).map((f) => f.id)); heardKey = ""; if ((smart.how === "auto" || here) && smart.on.size) applySmart(); else { showSmart(); showFit(); if (here) say(r.fixes.length ? "The corrections it found touch what you locked. The score opens the details." : "Nothing to correct: every figure is where this style wants it."); } });
}
/** Every knob as it was, plus the corrections that are on, times the amount. The macros keep their say: only the distance is added. */
function smartState() { const s = [...smart.base]; for (const f of smart.found.fixes) if (smart.on.has(f.id)) for (const [i, from, to] of f.values) s[i] = P[i].choices ? (smart.amount >= .5 ? to : s[i]) : smart.amount === 1 && s[i] === from ? to : real(i, norm(i, s[i]) + (norm(i, to) - norm(i, from)) * smart.amount); return s; }
const touched = () => !!smart.found && state.some((v, i) => v !== (smart.applied && !smart.before ? smart.aim : smart.base)[i]);
function take(s) { s.forEach((v, i) => { if (v !== state[i]) set(i, v); }); endEdit(); }
function applySmart() { if (!smart.found || touched()) return; if (!smart.applied) remember("Smart Mix"); smart.applied = true; smart.before = false; smart.aim = smartState(); take(smart.aim); showSmart(); showFit(); }
function compareSmart(before) { if (!smart.applied || smart.before === before || touched()) return; smart.before = before; take(before ? smart.base : smart.aim); showSmart(); showFit(); }
class AmountKnob extends Knob { info() { return this.i; } read() { return smart.amount; } write(v) { smart.amount = v; this.show(); if (smart.applied) applySmart(); } keep() {} }
let amountKnob;
function showSmart() {
  if (page !== "mix") return; const f = smart.found, stale = touched(), h = heard; for (const b of $$("#smode button")) b.setAttribute("aria-pressed", b.dataset.v === smart.how); const now = h?.score.total, was = f && f.before.total, then = f && f.after.total;
  $("#srun").disabled = smart.busy; $("#srun").textContent = smart.busy ? "Listening..." : smart.how === "manual" ? "Analyse" : f && !stale ? "Listen again" : "Smart Mix"; if (now === undefined) { $("#sscore").textContent = "--"; $("#sscore").parentNode.style.setProperty("--fit", 0); } else showScore(smart.applied && !stale ? smart.before ? was : then : now);
  $("#sverdict").textContent = smart.busy ? "Playing the whole loop to itself, trying corrections" : h ? h.kick.rms < -60 || h.bass.rms < -60 ? "One of the two is silent" : `${fitWord(now)}, for ${styleLabel(styleNow())}` : ""; $("#sexplain").textContent = smart.busy ? "" : !f ? h ? `${fitReason(h.score)}. ${h.moments.length ? `${h.moments.length} spot${h.moments.length > 1 ? "s" : ""} to look at in ${h.bars > 1 ? `${h.bars} bars` : "the bar"}.` : ""}` : "" : !f.fixes.length ? "Nothing to correct: every figure is where this style wants it. The rest is taste." : smart.applied && !stale ? `${Math.round(was)} before, ${Math.round(now)} now. Nothing is lost: switch corrections off, turn Amount down, or press Undo.` : stale ? "The sound has changed since. Listen again for fresh advice." : `${Math.round(was)} now, about ${Math.round(then)} with all of it.`;
  const manual = smart.how === "manual"; $("#sba").hidden = !(smart.applied && !stale); for (const b of $$("#sba button")) b.setAttribute("aria-pressed", (b.dataset.v === "1") === smart.before); $("#sapply").hidden = manual || !f || !f.fixes.length || smart.applied || stale; $("#samount").hidden = manual || !f || !f.fixes.length || stale; amountKnob?.show();
  const list = $("#sfixes"), top = list.scrollTop; if (manual || !f) list.replaceChildren(...(h ? figures(h) : [])); else list.replaceChildren(...f.fixes.map((x) => {
    const [title, text] = FIXES[x.id], on = smart.on.has(x.id), held = x.values.some(([i]) => frozen(i)), card = el("div", "advice"), head = el("div", "cardhead"), sw = el("button", "switch", on ? "On" : "Off", () => { on ? smart.on.delete(x.id) : smart.on.add(x.id); if (smart.applied) applySmart(); showSmart(); }); sw.setAttribute("aria-pressed", on); sw.setAttribute("aria-label", title); sw.disabled = stale; card.classList.toggle("off", !on || stale);
    head.append(el("b", "", title), ...(x.gain >= .5 ? [el("i", "", `+${Math.round(x.gain)}`)] : []), sw); card.append(head, el("p", "", text(x.before, x.after) + (x.at >= 0 && h?.bars > 1 ? ` Worst at ${placeName(x.at)}.` : "") + (held ? " It moves something you locked, so it starts off." : "")), el("small", "", x.values.map(([i, a, b]) => `${P[i].name} ${format(i, a)} → ${format(i, b)}`).join(", "))); return card;
  })); list.scrollTop = top; showSpot();
}
/** The measures themselves, for those who mix by hand. */
function figures(h) {
  const t = el("table"), rows = [["", "Kick", "Bass", "Both"], ["Note", h.kick.hz ? `${h.kick.hz.toFixed(1)} Hz ${asNote(h.kick.hz)}` : "none", h.bass.hz ? `${h.bass.hz.toFixed(1)} Hz ${asNote(h.bass.hz)}` : "none", `${Math.abs(h.apart).toFixed(1)} st apart`], ["RMS", signed(h.kick.rms, "dB"), signed(h.bass.rms, "dB"), `kick ${signed(h.lead, "dB")}`], ["Peak", signed(h.kick.peak, "dB"), signed(h.bass.peak, "dB"), signed(h.peak, "dB")], ["Low end", signed(h.kick.low, "dB"), signed(h.bass.low, "dB"), `${percent(h.shared)} shared`], ["Attack", signed(h.kick.top, "dB"), signed(h.bass.top, "dB"), `kick ${signed(h.attack, "dB")}`], ["Phase", "", "", h.shared < .03 ? "no overlap" : `${signed(h.together, "dB")}, ${h.together > 1 ? "they add up" : h.together > -.5 ? "neutral" : "they cancel"}`], ["Low mids", "", "", signed(h.mud, "dB")], ["Bass notes", "", h.uneven ? `${h.uneven.toFixed(1)} dB apart` : "even", ""]];
  rows.forEach((r, k) => { const tr = el("tr"); r.forEach((x, i) => tr.append(el(k && i ? "td" : "th", "", x))); t.append(tr); }); return [t, el("p", "hint", smart.how === "manual" ? "Smart Mix only measures here. The strips below are yours." : "This is what it hears now. Press Smart Mix and it tries corrections, then shows those that measure better.")];
}
/** One spot of the loop where something happens. */
function showSpot() {
  const m = heard?.moments[smart.spot] || null, box = $("#sspot"); $("#sloop").hidden = !m; $("#sloop").setAttribute("aria-pressed", circling); if (!m) { box.textContent = !heard ? "" : heard.moments.length ? "Touch a mark to see what happens there." : "No spot of the loop stands out."; return; } const [title, text] = MOMENTS[m.kind]; box.textContent = `At ${placeName(m.at)}: ${title.toLowerCase()}. ${text(m)}.`;
}
/** That beat goes round and round, with the one before it. */
function loopSpot() { const m = heard?.moments[smart.spot]; if (circling) { circle(false); region = null; showPattern(); return showSpot(); } if (!m) return; const bars = current().bars, at = m.at % (bars * BAR), from = Math.floor(at / BAR) * BAR; setRegion({ from, to: from + BAR }); circle(true); if (!playing) play(true); showSpot(); }

// ---------------------------------------------------------------- around the pages
function buildBrain() {
  scene = ownScene(scene.routes.some((l) => l.length) ? scene : sceneFrom(sounds.scene)); for (const b of $$("[data-lock]")) b.onclick = () => lock(b.dataset.lock);
  seg("#abs", [["A", "A"], ["B", "B"]], useAB); seg("#view", [["Easy", "easy"], ["Pro", "pro"]], (v) => setEasy(v === "easy")); $("#hopen").onclick = () => showHistory(); const more = (on) => { $("#sqextra").hidden = !on; $("#sqmore").setAttribute("aria-expanded", on); }; $("#sqmore").onclick = () => more($("#sqextra").hidden); addEventListener("pointerdown", (e) => { if (!$("#sqextra").hidden && !document.body.classList.contains("phone") && !e.target.closest("#sqextra, #sqmore, .sheet")) more(false); }, true); $("#hclose").onclick = () => showHistory(false); $("#hsave").onclick = quickSave;
  $("#macros").onclick = () => { assigning = +(ONLY === "bass"); showAssign(); }; seg("#awhich", [["Kick character", 0], ["Bass character", 1], ["Groove", 2], ["Energy", 3]].filter(([, k]) => k > 1 || ownLane(k)), (k) => { assigning = k; showAssign(); }); $("#aclose").onclick = () => { assigning = -1; showAssign(); };
  $("#fit").onclick = () => go("mix"); $("#gosmart").onclick = mixHere; seg("#mba", [["Before", 1], ["After", 0]], (v) => compareSmart(!!v)); $("#edown").onclick = () => moveKey(-1); $("#eup").onclick = () => moveKey(1); buildMotion(); $("#generate").onclick = () => openCreate(!creating); for (const s of styles()) option($("#cstyle"), s, styleLabel(s)); $("#cstyle").onchange = (e) => { names.style = e.target.value; freshStyle(); label(); refresh(); }; $("#cclose").onclick = () => openCreate(false); $("#cgo").onclick = generate;
  seg("#cwhat", MAKES.map(([n, v]) => [n, v]), (v) => { wish.what = v; showCreate(); }); for (const [id, name] of WISHES) $("#cwish").append(new WishKnob({ id, name, unit: "%", min: id === "variation" ? 0 : -1, max: 1, def: id === "variation" ? .4 : 0, curve: 0 }, true, name).e); option($("#ctype"), -1, "Any bass"); P[index.b_type].choices.slice(0, 7).forEach((n, k) => option($("#ctype"), k, `${n} bass`)); $("#ctype").onchange = (e) => { wish.type = +e.target.value; };
  seg("#smode", [["Auto", "auto"], ["Assisted", "assisted"], ["Manual", "manual"]], (v) => { smart.how = v; if (v === "auto" && smart.found && !smart.applied && !touched() && smart.on.size) applySmart(); showSmart(); }); seg("#sba", [["Before", 1], ["After", 0]], (v) => compareSmart(!!v)); $("#srun").onclick = () => smart.how === "manual" ? (heardKey = "", heard = null, showSmart()) : runSmart(); $("#sapply").onclick = applySmart; amountKnob = new AmountKnob({ id: "amount", name: "Amount", unit: "%", min: 0, max: 1, def: 1, curve: 0 }, true, "Amount"); $("#samount").append(amountKnob.e); $("#sloop").onclick = loopSpot;
  for (const side of ["kick", "bass"]) { const box = $(`#morph-${side}`); box.onchange = () => { morphTo(side, presetById(box.value)); }; $(`#settle-${side}`).onclick = () => { if (!get(side === "kick" ? "w_kmorph" : "w_bmorph") || !scene[side]) return say("Choose a sound to go to, then turn Morph"); savePreset(side, `${names[side]} / ${names.goals?.[side] || ""}`.slice(0, 40), styleNow()); }; }
  addEventListener("keydown", (e) => { if (!(e.metaKey || e.ctrlKey) || /^(INPUT|TEXTAREA)$/.test(e.target.tagName)) return; const k = e.key.toLowerCase(), act = { z: () => e.shiftKey ? travel(future, past) : travel(past, future), y: () => travel(future, past), s: quickSave, b: () => useAB(ab.at === "A" ? "B" : "A"), g: () => { openCreate(true); generate(); } }[k]; if (act) { e.preventDefault(); act(); } });
}
function fillMorphs() { for (const side of ["kick", "bass"]) { const box = $(`#morph-${side}`); box.replaceChildren(); option(box, "", "Morph to..."); for (const style of [styleNow(), ...styles().filter((s) => s !== styleNow())]) { const g = document.createElement("optgroup"); g.label = styleLabel(style); bank(side).forEach((p) => { if (p.style === style) option(g, p.id, p.name); }); if (g.children.length) box.append(g); } } }
function showBrain() {
  showMood(); showMotion(); $("#enote").textContent = noteName(ONLY === "kick" ? Math.round(69 + 12 * Math.log2(get("k_end") / 440)) : get("b_root")); document.body.classList.toggle("easy", names.view === "easy"); for (const b of $$("#view button")) b.setAttribute("aria-pressed", b.dataset.v === (names.view === "easy" ? "easy" : "pro")); for (const b of $$("#abs button")) b.setAttribute("aria-pressed", b.dataset.v === ab.at); for (const b of $$("[data-lock]")) { const on = locked(b.dataset.lock); b.setAttribute("aria-pressed", on); b.title = on ? `The ${b.dataset.lock} is locked` : `Lock the ${b.dataset.lock}: nothing but your hand changes it`; }
  for (const side of ["kick", "bass"]) { const box = $(`#morph-${side}`), goal = scene[side] && bank(side).find((p) => p.name === names.goals?.[side]); box.value = goal ? goal.id : ""; } showCreate(); showFit();
}
