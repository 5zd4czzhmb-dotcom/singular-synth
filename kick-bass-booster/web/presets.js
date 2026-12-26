// Presets: the bank (factory sounds and the player's own), and the page that searches, plays, loads, saves and shares them. Then the match assistant.
const KINDS = { pair: "Pairs", kick: "Kicks", bass: "Basses" }, PARTS = { kick: "k", bass: "b", pair: "kbgx" };
let factory = [], library = { presets: [], favourites: [], recent: [] }, browsing = "pair", filter = { style: "", show: "all", category: "", tags: new Set(), words: "", id: "" }, listening = null, startedByListening = false, dropping = "";
let keepNote = true, store = () => {}, hearing = () => {}, soundsOf = () => {}, exportPreset = () => {}, importPresets = () => {}, analyse = () => {};      // each host has its own way

const el = (tag, name, text, act) => { const e = document.createElement(tag); if (name) e.className = name; if (text !== undefined) e.textContent = text; if (tag === "button") { e.type = "button"; e.onclick = act; } return e; };
const belongs = (kind, id) => PARTS[kind].includes(id[0]) && id !== "g_slot";
const bank = (kind) => [...factory, ...library.presets].filter((p) => p.kind === kind);
const presetById = (id) => factory.find((p) => p.id === id) || library.presets.find((p) => p.id === id);
/** What a sound is, said from its own settings: nobody has to keep the words up to date. */
function describe(kind, v) {
  const words = []; const is = (yes, word) => yes && words.push(word);
  if (kind !== "bass") { const dirt = Math.max(v.k_drive, v.k_clip, v.k_fold * 2, v.k_sat * .8); is(v.k_tail + v.k_release < 145, "Short"); is(v.k_tail + v.k_release > 250, "Long"); is(v.k_lowpass < 6000, "Dark"); is(v.k_start > 5000 || v.k_bright > 2, "Sharp"); is(dirt < .16, "Clean"); is(dirt >= .35, "Dirty"); is(v.k_punch >= .6, "Punchy"); is(v.k_warm > .2 || v.k_body > .3, "Warm"); is(v.k_reverse === 1, "Reversed"); is(v.ks_synth < 1, "Sampled"); }
  if (kind !== "kick") { const dirt = Math.max(v.b_drive, v.b_clip, v.b_sat, v.b_crush, v.b_multi, v.b_fold); is(v.b_cutoff * 2 ** v.b_fenv < 2600, "Dark"); is(v.b_res >= .5, "Resonant"); is(dirt < .16, "Clean"); is(dirt >= .35, "Dirty"); is(v.b_move > .2 || v.b_organic > .3, "Alive"); is(v.b_width > .2, "Wide"); is(v.b_fm > .3, "FM"); is(v.b_root < 30, "Deep"); is(v.b_reverse === 1, "Reversed"); }
  return [...new Set(words)];
}
function categoryOf(kind, v) {
  if (kind === "bass") return `${P[index.b_type].choices[v.b_type]} Bass`; if (kind === "pair") return `${P[index.g_groove].choices[v.g_groove]} Groove`.replace("Off", "Free");
  if (v.ks_synth < 1) return "Sampled Kick"; const dirt = Math.max(v.k_drive, v.k_clip); return dirt >= .35 ? "Distorted Kick" : v.k_body > .3 || v.k_warm > .3 ? "Warm Kick" : v.k_lowpass < 6000 ? "Dark Kick" : v.k_tail < 120 ? "Short Kick" : "Clean Kick";
}
/** A preset from anywhere, made whole: unknown settings are dropped, missing ones take their default, every value is in range. */
function tidy(raw) {
  if (!raw || !PARTS[raw.kind] || typeof raw.values !== "object") return null; const v = {}, text = (s, n) => String(s ?? "").trim().slice(0, n);
  P.forEach((p) => { if (belongs(raw.kind, p.id)) { const x = Number(raw.values[p.id]); v[p.id] = raw.values[p.id] === undefined || !Number.isFinite(x) ? p.def : Math.min(p.max, Math.max(p.min, p.curve === 2 ? Math.round(x) : x)); } });
  const p = { id: String(raw.id), name: text(raw.name, 40) || "Untitled", kind: raw.kind, style: text(raw.style, 24), bpm: Math.min(300, Math.max(60, Number(raw.bpm) || 145)), kick: text(raw.kick, 40), bass: text(raw.bass, 40), values: v, samples: raw.samples, loop: Array.isArray(raw.loop) ? raw.loop : null, ids: Array.isArray(raw.ids) ? raw.ids : null, mine: !!raw.mine };
  p.category = categoryOf(p.kind, v); p.tags = describe(p.kind, v); return p;
}
const usesSample = (p) => [0, 1].map((k) => !!p.samples?.[k]);
const STYLE_CODES = { "Progressive": "PR", "Twilight": "TW", "Forest": "FR", "Darkpsy": "DK", "Hi-Tech": "HT", "Psycore": "PC", "Hypnotic": "HY", "Experimental": "EXP" };
function makeFactory() {
  const slug = (t) => t.toLowerCase().replace(/[^a-z0-9]+/g, "-"), all = starters.map((s) => ({ style: s.style, bpm: s.bpm, kick: s.kick, bass: s.bass, values: Object.fromEntries(P.map((p, i) => [p.id, s.values[i]])) }));
  const alone = (kind, list) => { const seen = new Set(list.map((s) => s.name)), first = all.filter((s) => !seen.has(s[kind]) && seen.add(s[kind])).map((s) => ({ ...s, name: s[kind] })); return styles().flatMap((style) => [...first, ...list].filter((s) => s.style === style)).map((s) => ({ ...s, kind, id: `f-${kind}-${slug(s.name)}` })); };      // the sounds of the first pairs, then the rest of the bank
  factory = [...all.map((s) => ({ ...s, kind: "pair", id: `f-pair-${slug(s.kick)}-${slug(s.bass)}`, name: `${s.kick} + ${s.bass}` })), ...alone("kick", sounds.kicks), ...alone("bass", sounds.basses)].map(tidy);
  // Each has a number of its own in its style. The bank only grows at its end, so a number never changes hands.
  const count = {}; for (const p of factory) { const key = `${STYLE_CODES[p.style] || "XX"}_${p.kind[0].toUpperCase()}`; count[key] = (count[key] || 0) + 1; p.code = key + String(count[key]).padStart(2, "0"); }
  // What failed the audit stays, marked, next to its correction.
  const old = new Set(sounds.deprecated || []); for (const p of factory) if (p.kind !== "bass" && old.has(p.kind === "pair" ? p.kick : p.name)) p.tags.push("DEPRECATED_KEEP");
}
function takeLibrary(l) { library = { presets: (l.presets || []).map((p) => tidy({ ...p, mine: true })).filter(Boolean).sort((a, b) => a.name.localeCompare(b.name)), favourites: l.favourites || [], recent: l.recent || [] }; if (knobs.length) { fillSoundChoices(); showChoices(); } showPresets(); }

// ---------------------------------------------------------------- a preset in the instrument
/** The whole state with this preset in it. A sample that was imported for another sound stays out of it. */
function stateWith(p, parts = PARTS[p.kind]) {
  const s = [...state], own = usesSample(p); P.forEach((q, i) => { if (parts.includes(q.id[0]) && q.id in p.values) s[i] = p.values[q.id]; });
  if (parts.includes("k") && samples[0] && !own[0]) s[index.ks_level] = 0; if (keepNote && p.kind !== "pair") onMyNote(p.kind, s); return s;
}
/** Tunes a sound that was just put into `s` to the note of the bass the player has. */
function onMyNote(kind, s) {
  if (kind === "bass") { for (const id of ["b_root", "b_pitch", "b_fine"]) s[index[id]] = get(id); return; } if (s[index.ks_synth] < 1) return; const i = index.k_end, root = 440 * 2 ** ((get("b_root") + get("b_pitch") + get("b_fine") / 100 - 69) / 12); let hz = s[i], by = Math.log2(root / hz); hz *= 2 ** (by - Math.round(by)); while (hz < P[i].min) hz *= 2; while (hz > P[i].max) hz /= 2; s[i] = hz;
}
/** Loops name settings by number, and the numbers may change with the version: a preset keeps the names next to them. */
function loopFrom(p) {
  const l = p.loop && unflat(p.loop); if (!l) return null; const move = (o) => o && Object.fromEntries(Object.entries(o).map(([i, v]) => [p.ids ? index[p.ids[i]] : i, v]).filter(([i]) => i !== undefined)); return { ...l, notes: l.notes.map((n) => ({ ...n, look: move(n.look) })), curves: move(l.curves) };
}
const nowIn = (kind) => kind === "pair" ? bank("pair").find((p) => p.id === names.pair && p.kick === names.kick && p.bass === names.bass) || bank("pair").find((p) => p.kick === names.kick && p.bass === names.bass) : bank(kind).find((p) => p.name === names[kind]);
function loadPreset(p) {
  startedByListening = false; remember(); let parts = PARTS[p.kind]; const keep = parts.includes("g") && !pristine(); if (keep) parts = parts.replace("g", ""); state = stateWith(p, parts);
  if (parts.includes("g")) { const had = [0, 1, 2, 3].filter((i) => loops[i]), mine = loopFrom(p); loops = [null, null, null, null]; chosen.clear(); if (mine) loop = mine; tellLoops([...new Set([...had, get("g_slot")])]); } else if (keep && p.loop) say("The loops you made were kept. This pair has its own: clear yours to hear it.");
  if (p.kind !== "bass") names.kick = p.kind === "kick" ? p.name : p.kick || p.name; if (p.kind !== "kick") names.bass = p.kind === "bass" ? p.name : p.bass || p.name; if (p.kind === "pair") { names.style = p.style; names.pair = p.id; if (!native) tempo(p.bpm); }
  if (styles().includes(p.style)) $("#psavestyle").value = p.style; if (usesSample(p).some(Boolean)) soundsOf(p); ignored.clear(); post({ t: "load", state: [...state] }); label(); store("used", p.id); refresh(); showPresets();
}
function pick(kind, by) { const all = bank(kind), now = all.indexOf(nowIn(kind)); loadPreset(all[((now < 0 ? (by > 0 ? -1 : 0) : now) + by + all.length) % all.length]); }
/** Heard in the loop, with everything else as it is: nothing of the project changes. */
function listen(p) {
  const same = listening === p.id; stopListening(); if (same) return; stopTrial(); listening = p.id; const s = stateWith(p); if (!s[index.g_groove]) s[index.g_groove] = 2;
  const plainly = (l) => l && { bars: l.bars, notes: l.notes.filter((n) => !n.f).map((n) => ({ ...n, look: null })), curves: {}, fills: [] }; const l = p.kind === "pair" ? loopFrom(p) : get("g_groove") ? plainly(loop) : null;
  if (!playing) { startedByListening = true; play(true); } hearing({ state: s, pattern: flat(l), id: usesSample(p).some(Boolean) ? p.id : "", bpm: p.kind === "pair" ? p.bpm : bpm }); showPresets();
}
function stopListening() { if (!listening) return; listening = null; hearing(null); if (startedByListening && playing) play(false); startedByListening = false; showPresets(); }

function savePreset(kind, name, style) {
  name = name.trim(); if (!name) return say("Give it a name first"); const own = [PARTS[kind].includes("k") && !!samples[0] && get("ks_level") > 0, PARTS[kind].includes("b") && !!samples[1] && get("b_type") === 7]; if (!native && own.some(Boolean)) return say("A sound made from your own file can only be saved in the plugin.");
  if (kind === "kick" && get("ks_synth") === 0 && !own[0]) return say("This kick is silent: there is nothing to save.");
  const p = { format: "kick-bass-booster-preset", version: 1, name, kind, style, bpm, values: Object.fromEntries(P.flatMap((q, i) => belongs(kind, q.id) ? [[q.id, state[i]]] : [])) }; if (kind === "pair") { p.kick = names.kick; p.bass = names.bass; if (loop && !pristine()) { p.loop = flat(loop); p.ids = P.map((q) => q.id); } } else { names[kind] = name; label(); }
  if (own.some(Boolean)) p.own = own; store("save", p); say(`Saved: ${name}`);
}

const onFile = (p) => ({ format: "kick-bass-booster-preset", version: 1, ...Object.fromEntries(["name", "kind", "style", "bpm", "kick", "bass", "values", "loop", "ids"].filter((k) => p[k]).map((k) => [k, p[k]])) });
function importedPresets(good, bad, id) { if (good) { filter = { style: "", show: "mine", category: "", tags: new Set(), words: "", id }; $("#psearch").value = ""; browsing = presetById(id)?.kind || browsing; showPresets(); } say([good && `${good} preset${good > 1 ? "s" : ""} imported.`, bad && `${bad} file${bad > 1 ? "s are" : " is"} not a preset of this instrument${native ? "" : ", or needs the plugin for its sample"}.`].filter(Boolean).join(" ")); }

// ---------------------------------------------------------------- the page
const styles = () => [...new Set(starters.map((s) => s.style))];
function found() {
  const words = filter.words.toLowerCase().split(/\s+/).filter(Boolean), list = filter.show === "recent" ? library.recent.map(presetById).filter((p) => p?.kind === browsing) : bank(browsing);
  return list.filter((p) => (!filter.style || p.style === filter.style) && (filter.show !== "favourites" || library.favourites.includes(p.id)) && (filter.show !== "mine" || p.mine) && words.every((w) => [p.name, p.code, p.style, p.category, ...p.tags].join(" ").toLowerCase().includes(w)));
}
const rootOf = (v, kind) => kind === "kick" ? 69 + 12 * Math.log2(v.k_end / 440) : v.b_root + v.b_pitch + v.b_fine / 100;
/** The other half: sounds that sit on the same note, those of the same style first. */
const partners = (p) => bank(p.kind === "kick" ? "bass" : "kick").filter((o) => { const d = rootOf(o.values, o.kind) - rootOf(p.values, p.kind); return Math.abs(d - 12 * Math.round(d / 12)) < .3; }).sort((a, b) => (b.style === p.style) - (a.style === p.style));
function buildPresets() {
  makeFactory(); const row = (where, names, use) => seg(where, names.map((n, k) => [n, k]), use); row("#pkind", [...Object.values(KINDS), "Match assistant"], (k) => { stopListening(); browsing = [...Object.keys(KINDS), "match"][k]; filter.id = ""; filter.category = ""; filter.tags.clear(); showPresets(); }); row("#pstyle", ["All styles", ...styles()], (k) => { filter.style = k ? styles()[k - 1] : ""; filter.category = ""; filter.tags.clear(); showPresets(); });
  const shows = ["all", "favourites", "recent", "mine"]; row("#pshow", ["All", "Favourites", "Recent", "Mine"], (k) => { filter.show = shows[k]; showPresets(); });
  $("#psearch").oninput = (e) => { filter.words = e.target.value; showPresets(); }; $("#pkeep").onclick = () => { keepNote = !keepNote; stopListening(); showPresets(); }; $("#pcategory").onchange = (e) => { filter.category = e.target.value; showPresets(); }; for (const s of styles()) option($("#psavestyle"), s, s); $("#pimport").onclick = () => importPresets(); $("#psave").onclick = () => { savePreset(browsing, $("#pname").value, $("#psavestyle").value); $("#pname").value = ""; }; $("#pname").onkeydown = (e) => { e.stopPropagation(); if (e.key === "Enter") $("#psave").click(); }; $("#psearch").onkeydown = (e) => e.stopPropagation();
  $("#check").onclick = () => { browsing = "match"; go("presets"); }; $("#psavestyle").value = names.style || styles()[0];
}
function showPresets() {
  if (!factory.length || page !== "presets") return; const all = [...Object.keys(KINDS), "match"], on = (where, k) => $$(`${where} button`).forEach((b, i) => b.setAttribute("aria-pressed", i === k)); on("#pkind", all.indexOf(browsing)); $("#library").hidden = browsing === "match"; $("#match").hidden = browsing !== "match"; $("#pfind").hidden = browsing === "match"; if (browsing === "match") return showMatch();
  on("#pstyle", filter.style ? 1 + styles().indexOf(filter.style) : 0); on("#pshow", ["all", "favourites", "recent", "mine"].indexOf(filter.show));
  $("#pkeep").hidden = browsing === "pair"; $("#pkeep").setAttribute("aria-pressed", keepNote); let list = found(); const kinds = [...new Set(list.map((p) => p.category))].sort(), box = $("#pcategory"); if (!kinds.includes(filter.category)) filter.category = ""; box.replaceChildren(); option(box, "", "Every category"); kinds.forEach((c) => option(box, c, c)); box.value = filter.category; list = list.filter((p) => !filter.category || p.category === filter.category);
  const tags = [...new Set(list.flatMap((p) => p.tags))].sort(); for (const t of filter.tags) if (!tags.includes(t)) filter.tags.delete(t); $("#ptags").replaceChildren(...tags.map((t) => { const b = el("button", "", t, () => { filter.tags.has(t) ? filter.tags.delete(t) : filter.tags.add(t); showPresets(); }); b.setAttribute("aria-pressed", filter.tags.has(t)); return b; })); list = list.filter((p) => [...filter.tags].every((t) => p.tags.includes(t)));
  const now = nowIn(browsing), one = presetById(filter.id)?.kind === browsing ? presetById(filter.id) : now || list[0]; $("#pcount").textContent = `${list.length} ${list.length === 1 ? browsing : KINDS[browsing].toLowerCase()}`;
  const top = $("#plist").scrollTop; $("#plist").replaceChildren(...list.map((p) => {
    const row = el("div", "preset"), star = el("button", "star", "", () => { store("favourite", p.id, !library.favourites.includes(p.id)); }), text = el("button", "what", undefined, () => { filter.id = p.id; dropping = ""; showPresets(); }), loved = library.favourites.includes(p.id); star.innerHTML = '<svg viewBox="0 0 20 20" aria-hidden="true"><path d="M10 2l2.4 5.2 5.6.7-4.1 3.9 1.1 5.6-5-2.8-5 2.8 1.1-5.6L2 7.9l5.6-.7z"/></svg>'; star.setAttribute("aria-label", `Favourite ${p.name}`); star.setAttribute("aria-pressed", loved);
    text.append(el("b", "", p.name), el("small", "", [p.code, p.style, p.category, ...p.tags].filter(Boolean).join(", "))); row.classList.toggle("now", p === now); row.classList.toggle("one", p === one); const hear = el("button", "hear", listening === p.id ? "Stop" : "Listen", () => { filter.id = p.id; listen(p); }); hear.setAttribute("aria-pressed", listening === p.id); row.append(star, text, hear, el("button", "load", p === now ? "Loaded" : "Load", () => { filter.id = p.id; loadPreset(p); })); return row;
  })); if (!list.length) $("#plist").append(el("p", "empty", { favourites: "No favourite here yet: touch the star of a sound.", recent: "Nothing loaded yet.", mine: "You have not saved any yet. Shape a sound, give it a name on this page and press Save." }[filter.show] || "Nothing matches this search.")); $("#plist").scrollTop = top;
  $("#pone").hidden = !one; if (one) {
    $("#ponename").textContent = one.name; $("#poneabout").textContent = `${one.code ? one.code + ", " : ""}${one.style || "Your own"}, ${one.category}, ${one.kind === "pair" ? `${one.bpm} BPM, on ${noteName(Math.round(rootOf(one.values, "bass")))}` : `on ${noteName(Math.round(rootOf(one.values, one.kind)))}`}`;
    $("#ponedo").replaceChildren(el("button", "", "Export", () => exportPreset(one)), ...(one.mine ? [el("button", "", dropping === one.id ? "Delete for good" : "Delete", () => { if (dropping !== one.id) { dropping = one.id; return showPresets(); } dropping = ""; filter.id = ""; stopListening(); store("delete", one.id); })] : []));
    const others = one.kind === "pair" ? [] : partners(one).slice(0, 4); $("#pwith").hidden = !others.length; $("#pwith").replaceChildren(el("small", "", `On the same note, to load together:`), ...others.map((o) => { const b = el("button", "", o.name, () => { loadPreset(one); loadPreset(o); }); return b; }));
  }
  $("#psavewhat").textContent = `SAVE THE ${browsing === "pair" ? "PAIR" : browsing.toUpperCase()} YOU HEAR`; $("#pname").placeholder = browsing === "pair" ? "Name of the pair" : `Name of the ${browsing}`;
}

// ---------------------------------------------------------------- match assistant: it measures and proposes, only the player applies
let match = null, matchKey = "", matchWait = 0, matchSerial = 0, ignored = new Set();
const deg = (x, unit, digits = 1) => `${x > 0 ? "+" : ""}${x.toFixed(digits)} ${unit}`, asNote = (hz) => { const n = 69 + 12 * Math.log2(hz / 440); return noteName(Math.round(n)); };
const ADVICE = {
  tune: ["Tune the kick to the bass", (m, a) => `The kick ends on ${m.kickHz.toFixed(1)} Hz (${asNote(m.kickHz)}), ${Math.abs(m.apart).toFixed(1)} semitones ${m.apart > 0 ? "under" : "above"} the note of the bass. On the same note, they sound like one instrument.`],
  phase: ["Put their low ends in phase", (m, a) => `Where they overlap, kick and bass ${a.before < 0 ? "partly cancel" : "hardly add up"}: ${deg(a.before, "dB")} now, ${deg(a.after, "dB")} after. This depends on the tempo: check again if you change it.`],
  tail: ["Shorten the kick", (m, a) => `${Math.round(a.before * 100)} % of the low end of the bass is played over the kick. A shorter kick brings it down to ${Math.round(a.after * 100)} %.`],
  share: ["Or let the bass step back", (m, a) => `Another way: the Booster lowers the bass under the crossover while the kick sounds. Overlap ${Math.round(a.before * 100)} % now, ${Math.round(a.after * 100)} % after.`],
  gate: ["Stop the bass before the kick", (m, a) => `When the kick lands, the last bass note is still at ${a.before.toFixed(0)} dB. Shorter notes leave the attack alone: ${a.after.toFixed(0)} dB.`],
  level: ["Balance the volumes", (m, a) => a.before < 0 ? `The bass is ${Math.abs(a.before).toFixed(1)} dB louder than the kick. In this music the kick usually leads.` : `The bass is ${a.before.toFixed(1)} dB under the kick, it may get lost. After: ${a.after.toFixed(1)} dB.`],
  bright: ["Darken the bass a little", (m, a) => `Above 2 kHz the bass covers the attack of the kick (${deg(a.before, "dB")} for the kick, ${deg(a.after, "dB")} after). An EQ shelf on the bass clears it.`],
  click: ["Or sharpen the kick", (m, a) => `Another way: more click, so that the attack comes through (${deg(a.after, "dB")} over the bass after).`],
  peak: ["Leave some headroom", (m, a) => `Together they reach ${deg(a.before, "dB")}: the output clips. The Master volume brings the peaks to ${a.after.toFixed(1)} dB. The Limiter is the other way.`],
};
function applyAdvice(a) { remember(); for (const [i, v] of a.values) set(i, v); endEdit(); say("Applied. Undo brings the sound before back."); matchKey = ""; }
function takeMatch(text) { match = JSON.parse(text); showMatch(); }
function watchMatch() {                                         // measured again once the sound has been still for a moment
  if (page !== "presets" || browsing !== "match" || listening) return; const key = [state, bpm.toFixed(1), samples.map((s) => s?.name)].join("|"); if (key === matchKey) return; matchKey = key; clearTimeout(matchWait); $("#mstate").textContent = "Listening to both sounds"; matchWait = setTimeout(() => analyse(++matchSerial), match ? 450 : 30);
}
function showMatch() {
  if (page !== "presets" || browsing !== "match") return; const m = match; $("#mnames").textContent = `${names.kick} + ${names.bass}`; if (!m) return; $("#mstate").textContent = "One beat, measured on the basic pattern"; const silent = m.kickRms < -60 || m.bassRms < -60, list = silent ? [] : m.advice.filter((a) => !ignored.has(a.id));
  const rows = [["Note", m.kickHz ? `${m.kickHz.toFixed(1)} Hz, ${asNote(m.kickHz)}` : "None", `${m.bassHz.toFixed(1)} Hz, ${asNote(m.bassHz)}`, m.kickHz ? (Math.abs(m.apart) < .15 ? "Same note" : `${Math.abs(m.apart).toFixed(1)} st apart`) : ""], ["Average level", deg(m.kickRms, "dB"), deg(m.bassRms, "dB"), `${deg(m.kickRms - m.bassRms, "dB")} for the kick`], ["Peak", deg(m.kickPeak, "dB"), deg(m.bassPeak, "dB"), `${deg(m.peak, "dB")} together`], ["Low end", deg(m.kickLow, "dB"), deg(m.bassLow, "dB"), `${Math.round(m.shared * 100)} % overlap`], ["Attack, over 2 kHz", deg(m.kickTop, "dB"), deg(m.bassTop, "dB"), `${deg(m.kickTop - m.bassTop, "dB")} for the kick`], ["Phase in the overlap", "", "", m.shared < .04 ? "No overlap" : `${deg(m.together, "dB")}, ${m.together > 1 ? "they add up" : m.together > -.5 ? "neutral" : "they cancel"}`]];
  $("#mrows").replaceChildren(...rows.map((r) => { const tr = el("tr"); r.forEach((t, i) => tr.append(el(i ? "td" : "th", "", silent && i ? "" : t))); return tr; }));
  $("#madvice").replaceChildren(...(list.length ? list.map((a) => { const [title, text] = ADVICE[a.id], card = el("div", "advice"); card.append(el("b", "", title), el("p", "", text(m, a)), el("small", "", a.values.map(([i, v]) => `${P[i].name} ${format(i, state[i])} → ${format(i, v)}`).join(", "))); const row = el("div", "seg"); row.append(el("button", "go", "Apply", () => applyAdvice(a)), el("button", "", "Ignore", () => { ignored.add(a.id); showMatch(); })); card.append(row); return card; }) : [el("p", "empty", silent ? "One of the two is silent: there is nothing to compare." : ignored.size && m.advice.length ? "You have ignored what was left." : "Nothing to correct: same note, room for both, phases that work together. The rest is taste.")]));
  drawn = "";
}
function drawMatch(c) {
  const s = match && surface(c); if (!s) return; const [g, w, h] = s, n = match.kick.length, x = (i) => w * i / (n - 1), y = (v) => 6 - Math.max(-60, v) / 60 * (h - 24), hz = (f) => w * Math.log(f / 20) / Math.log(1000);
  g.font = "12px Saira,sans-serif"; g.textAlign = "center"; for (const [f, t] of [[50, "50"], [100, "100"], [200, "200"], [500, "500"], [1000, "1k"], [5000, "5k"]]) { g.strokeStyle = "#ffffff14"; g.beginPath(); g.moveTo(hz(f), 0); g.lineTo(hz(f), h - 16); g.stroke(); g.fillStyle = DIM; g.fillText(t, hz(f), h - 3); }
  const both = match.kick.map((v, i) => Math.min(v, match.bass[i])); g.fillStyle = "#e8444b55"; g.beginPath(); g.moveTo(0, y(-60)); both.forEach((v, i) => g.lineTo(x(i), y(v))); g.lineTo(w, y(-60)); g.fill(); line(g, match.kick, w, y, BONE, 2); line(g, match.bass, w, y, RED, 2);
}
