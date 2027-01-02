// Presets: the bank (factory sounds and the player's own), and the page that shelves them by style, searches, ranks, plays, loads, saves and shares them.
const KINDS = Object.fromEntries(Object.entries({ pair: "Pairs", kick: "Kicks", bass: "Basses" }).filter(([kind]) => !ONLY || kind === ONLY)), PARTS = { kick: "k", bass: "b", pair: "kbgx" };
const STAR = '<svg viewBox="0 0 20 20" aria-hidden="true"><path d="M10 2l2.4 5.2 5.6.7-4.1 3.9 1.1 5.6-5-2.8-5 2.8 1.1-5.6L2 7.9l5.6-.7z"/></svg>';
let factory = [], library = { presets: [], favourites: [], recent: [] }, browsing = ONLY || "pair", filter = { style: "", show: "all", category: "", tags: new Set(), words: "", id: "", tempo: "", force: "" }, cameFrom = "", backTo = null, toNow = false, listening = null, startedByListening = false, dropping = "";
let keepNote = true, store = () => {}, hearing = () => {}, soundsOf = () => {}, exportPreset = () => {}, importPresets = () => {};      // each host has its own way

const el = (tag, name, text, act) => { const e = document.createElement(tag); if (name) e.className = name; if (text !== undefined) e.textContent = text; if (tag === "button") { e.type = "button"; e.onclick = act; } return e; };
const belongs = (kind, id) => PARTS[kind].includes(id[0]) && id !== "g_slot";
const bank = (kind) => [...factory, ...library.presets].filter((p) => p.kind === kind);
const presetById = (id) => factory.find((p) => p.id === id) || library.presets.find((p) => p.id === id);
/** What a sound is, said from its own settings: nobody has to keep the words up to date. */
function describe(kind, v) {
  const words = []; const is = (yes, word) => yes && words.push(word);
  if (kind !== "bass") { const dirt = Math.max(v.k_drive, v.k_clip, v.k_fold * 2, v.k_sat * .8); is(v.k_tail + v.k_release < 145, "Short"); is(v.k_tail + v.k_release > 250, "Long"); is(v.k_lowpass < 6000, "Dark"); is(v.k_start > 5000 || v.k_bright > 2, "Sharp"); is(dirt < .16, "Clean"); is(dirt >= .35, "Dirty"); is(v.k_punch >= .6, "Punchy"); is(v.k_warm > .2 || v.k_body > .3, "Warm"); is(v.k_reverse === 1, "Reversed"); is(v.ks_synth < 1, "Sampled"); }
  if (kind !== "kick") { const dirt = Math.max(v.b_drive, v.b_clip, v.b_sat, v.b_crush, v.b_multi, v.b_fold); is(v.b_cutoff * 2 ** v.b_fenv < 2600, "Dark"); is(v.b_res >= .5, "Resonant"); is(dirt < .16, "Clean"); is(dirt >= .35, "Dirty"); is(v.b_move > .2 || v.b_organic > .3, "Alive"); is(v.b_width > .2, "Wide"); is(v.b_fm > .3, "FM"); is(v.b_root < 30, "Deep"); is(v.b_reverse === 1, "Reversed"); }
  return [...new Set(words)].filter((w) => w !== "Clean" || !words.includes("Dirty"));      // one dirty half makes a dirty pair
}
function categoryOf(kind, v) {
  if (kind === "bass") return `${P[index.b_type].choices[v.b_type]} Bass`; if (kind === "pair") return `${P[index.g_groove].choices[v.g_groove]} Groove`.replace("Off", "Free");
  if (v.ks_synth < 1) return "Sampled Kick"; const dirt = Math.max(v.k_drive, v.k_clip); return dirt >= .35 ? "Distorted Kick" : v.k_body > .3 || v.k_warm > .3 ? "Warm Kick" : v.k_lowpass < 6000 ? "Dark Kick" : v.k_tail < 120 ? "Short Kick" : "Clean Kick";
}
/** How hard a sound is, from its own dirt: 0 soft, 1 medium, 2 hard. */
const FORCES = ["Soft", "Medium", "Hard"];
function forceOf(kind, v) { const k = Math.max(v.k_drive, v.k_clip, v.k_fold * 1.5, v.k_sat * .8, v.k_aggr * .7), b = Math.max(v.b_drive, v.b_clip, v.b_sat, v.b_crush, v.b_multi, v.b_fold, v.b_aggr * .7), x = kind === "kick" ? k : kind === "bass" ? b : Math.max(k, b); return x < .18 ? 0 : x < .4 ? 1 : 2; }
/** Tempos a sound is at ease with: those of its style, as long as the kick is over in time. */
function tempos(p) { const s = styleInfo(p.style), v = p.values, room = p.kind === "bass" ? 300 : Math.min(300, 60000 / (v.k_tail + v.k_release) * .56); const slow = Math.min(s?.slow ?? p.bpm - 6, p.bpm), fast = Math.max(s?.fast ?? p.bpm + 6, p.bpm); return [Math.round(slow), Math.round(Math.max(slow + 2, Math.min(fast, room)))]; }
/** Styles a sound of the bank goes with besides its own: neighbours that play at a tempo its kick can follow. */
const alsoFits = (p) => (NEAR[p.style] || []).filter((id) => { const s = styleInfo(id), v = p.values; return s && s.slow <= p.range[1] + 14 && s.fast >= p.range[0] - 8 && (p.kind === "bass" || 60000 / (v.k_tail + v.k_release) * .56 >= s.slow); });
/** A preset from anywhere, made whole: unknown settings are dropped, missing ones take their default, every value is in range. */
function tidy(raw) {
  if (ONLY && raw?.kind === "pair") raw = { ...raw, kind: ONLY, loop: null };            // of a pair, one half alone keeps its own
  if (!raw || !KINDS[raw.kind] || typeof raw.values !== "object") return null; const v = {}, text = (s, n) => String(s ?? "").trim().slice(0, n);
  P.forEach((p) => { if (belongs(raw.kind, p.id)) { const x = Number(raw.values[p.id]); v[p.id] = raw.values[p.id] === undefined || !Number.isFinite(x) ? p.def : Math.min(p.max, Math.max(p.min, p.curve === 2 ? Math.round(x) : x)); } });
  const p = { id: String(raw.id), name: text(raw.name, 40) || "Untitled", kind: raw.kind, style: text(raw.style, 24), bpm: Math.min(300, Math.max(60, Number(raw.bpm) || 145)), kick: text(raw.kick, 40), bass: text(raw.bass, 40), values: v, samples: raw.samples, loop: Array.isArray(raw.loop) ? raw.loop : null, ids: Array.isArray(raw.ids) ? raw.ids : null, mine: !!raw.mine };
  p.category = categoryOf(p.kind, v); p.tags = describe(p.kind, v); p.force = forceOf(p.kind, v); p.range = tempos(p); p.also = Array.isArray(raw.also) ? raw.also.map(String).filter((x) => styleInfo(x) && x !== p.style) : p.mine ? [] : alsoFits(p); return p;
}
const usesSample = (p) => [0, 1].map((k) => !!p.samples?.[k]);
const STYLE_CODES = { "Progressive": "PR", "Twilight": "TW", "Forest": "FR", "Darkpsy": "DK", "Hi-Tech": "HT", "Psycore": "PC", "Hypnotic": "HY", "Classic": "CL", "Experimental": "EXP" };
function makeFactory() {
  const slug = (t) => t.toLowerCase().replace(/[^a-z0-9]+/g, "-"), all = starters.map((s) => ({ style: s.style, bpm: s.bpm, kick: s.kick, bass: s.bass, values: Object.fromEntries(P.map((p, i) => [p.id, s.values[i]])) }));
  const alone = (kind, list) => { const seen = new Set(list.map((s) => s.name)), first = all.filter((s) => !seen.has(s[kind]) && seen.add(s[kind])).map((s) => ({ ...s, name: s[kind] })); return styles().flatMap((style) => [...first, ...list].filter((s) => s.style === style)).map((s) => ({ ...s, kind, id: `f-${kind}-${slug(s.name)}` })); };      // the sounds of the first pairs, then the rest of the bank
  factory = [...all.map((s) => ({ ...s, kind: "pair", id: `f-pair-${slug(s.kick)}-${slug(s.bass)}`, name: `${s.kick} + ${s.bass}` })), ...alone("kick", sounds.kicks), ...alone("bass", sounds.basses)].filter((s) => KINDS[s.kind]).map(tidy);
  // Each has a number of its own in its style. The bank only grows at its end, so a number never changes hands.
  const count = {}; for (const p of factory) { const key = `${STYLE_CODES[p.style] || "XX"}_${p.kind[0].toUpperCase()}`; count[key] = (count[key] || 0) + 1; p.code = key + String(count[key]).padStart(2, "0"); }
  // What failed the audit stays, marked, next to its correction.
  const old = new Set(sounds.deprecated || []); for (const p of factory) if (p.kind === "pair" ? old.has(p.kick) || old.has(p.bass) : old.has(p.name)) p.tags.push("DEPRECATED_KEEP");
}
function takeLibrary(l) { library = { presets: (l.presets || []).map((p) => tidy({ ...p, mine: true })).filter(Boolean).sort((a, b) => a.name.localeCompare(b.name)), favourites: l.favourites || [], recent: l.recent || [] }; if (knobs.length) { fillSoundChoices(); fillMorphs(); showChoices(); showBrain(); } showPresets(); }

// ---------------------------------------------------------------- a preset in the instrument
/** The whole state with this preset in it. A sample that was imported for another sound stays out of it. */
function stateWith(p, parts = PARTS[p.kind]) {
  const s = [...state], own = usesSample(p); P.forEach((q, i) => { if (parts.includes(q.id[0]) && q.id in p.values && !pinned(i)) s[i] = p.values[q.id]; }); atRest(s, parts);
  if (parts.includes("k") && samples[0] && !own[0]) s[index.ks_level] = 0; if (keepNote && p.kind !== "pair") onMyNote(p.kind, s); else if (p.kind === "pair" && !parts.includes("b") && parts.includes("k")) onMyNote("kick", s); else if (p.kind === "pair" && !parts.includes("k") && parts.includes("b")) onMyNote("bass", s); return s;
}
/** Tunes a sound that was just put into `s` to the note of the bass the player has. */
function onMyNote(kind, s) {
  if (kind === "bass") { for (const id of ["b_root", "b_pitch", "b_fine"]) s[index[id]] = get(id); return; } if (s[index.ks_synth] < 1) return; const i = index.k_end, root = ONLY ? get("k_end") : 440 * 2 ** ((get("b_root") + get("b_pitch") + get("b_fine") / 100 - 69) / 12); let hz = s[i], by = Math.log2(root / hz); hz *= 2 ** (by - Math.round(by)); while (hz < P[i].min) hz *= 2; while (hz > P[i].max) hz /= 2; s[i] = hz;
}
/** Loops name settings by number, and the numbers may change with the version: a preset keeps the names next to them. */
function loopFrom(p) {
  const l = p.loop && unflat(p.loop); if (!l) return null; const move = (o) => o && Object.fromEntries(Object.entries(o).map(([i, v]) => [p.ids ? index[p.ids[i]] : i, v]).filter(([i]) => i !== undefined)); return { ...l, notes: l.notes.map((n) => ({ ...n, look: move(n.look) })), curves: move(l.curves) };
}
const nowIn = (kind) => kind === "pair" ? bank("pair").find((p) => p.id === names.pair && p.kick === names.kick && p.bass === names.bass) || bank("pair").find((p) => p.kick === names.kick && p.bass === names.bass) : bank(kind).find((p) => p.name === names[kind]);
function loadPreset(p) {
  clipped = false;                                              // the light spoke of the sound before
  let parts = PARTS[p.kind]; if (locked("kick")) parts = parts.replace("k", ""); if (locked("bass")) parts = parts.replace("b", ""); if (p.kind === "pair" && !(parts.includes("k") && parts.includes("b"))) parts = parts.replace("x", ""); if (!/[kb]/.test(parts)) return say(p.kind === "pair" ? "Kick and bass are locked" : `The ${p.kind} is locked. Open the lock on the Main page to change it.`); const kick = parts.includes("k"), bass = parts.includes("b"); if (locked("groove")) parts = parts.replace("g", "");
  startedByListening = false; remember(p.name); const keep = parts.includes("g") && !pristine(); if (keep) parts = parts.replace("g", ""); state = stateWith(p, parts);
  if (parts.includes("g")) { const had = [0, 1, 2, 3].filter((i) => loops[i]), mine = loopFrom(p); loops = [null, null, null, null]; chosen.clear(); if (mine) loop = mine; tellLoops([...new Set([...had, get("g_slot")])]); } else if (keep && p.loop) say("The loops you made were kept. This pair has its own: clear yours to hear it.");
  if (kick) names.kick = p.kind === "kick" ? p.name : p.kick || p.name; if (bass) names.bass = p.kind === "bass" ? p.name : p.bass || p.name; if (p.kind === "pair") { names.style = p.style; names.pair = kick && bass ? p.id : ""; if (!native) tempo(p.bpm); }
  if (styles().includes(p.style)) $("#psavestyle").value = p.style; { const a = nowIn("kick")?.style, was = names.style; if (p.kind !== "pair" && a && a === nowIn("bass")?.style) names.style = a; if (ONLY && styleInfo(p.style)) names.style = p.style; if (names.style !== was) freshStyle(); } if (usesSample(p).some(Boolean)) soundsOf(p); post({ t: "load", state: [...state] }); label(); store("used", p.id); refresh(); showPresets();
}
/** Where a sound is on the shelves, said under its name: its style, and its place in it. */
function placeOf(kind) { const now = nowIn(kind); if (!now) return `Your own ${kind}`; const shelf = bank(kind).filter((p) => p.style === now.style); return `${styleLabel(now.style)}, ${shelf.indexOf(now) + 1} of ${shelf.length}`; }
/** The sounds in the order of the shelves: style after style, the player's own at the end of theirs. */
const shelved = (list, first) => { const order = [...new Set([...(first ? [first] : []), ...styles()])], at = (p) => { const k = order.indexOf(p.style); return k < 0 ? order.length : k; }; return [...list].sort((a, b) => at(a) - at(b)); };
function pick(kind, by) { const all = shelved(bank(kind)), now = all.indexOf(nowIn(kind)); loadPreset(all[((now < 0 ? (by > 0 ? -1 : 0) : now) + by + all.length) % all.length]); }
/** Heard in the loop, with everything else as it is: nothing of the project changes. */
function listen(p) {
  const s = stateWith(p); if (!s[index.g_groove]) s[index.g_groove] = 2;
  const plainly = (l) => l && { bars: l.bars, notes: l.notes.filter((n) => !n.f).map((n) => ({ ...n, look: null })), curves: {}, fills: [] }; audition(p.id, s, p.kind === "pair" ? loopFrom(p) : get("g_groove") ? plainly(loop) : null, p.kind === "pair" ? p.bpm : bpm, usesSample(p).some(Boolean) ? p.id : "");
}
/** Plays a whole sound for a while in place of the one that is there. The same again stops it; another one takes over without a break. */
function audition(id, s, l, tempo, from = "") { if (listening === id) return stopListening(); stopTrial(); listening = id; if (!playing) { startedByListening = true; play(true); } hearing({ state: s, pattern: flat(l), id: from, bpm: tempo }); showPresets(); showCreate(); }
function stopListening() { if (!listening) return; listening = null; hearing(null); if (startedByListening && playing) play(false); startedByListening = false; showPresets(); showCreate(); }

function savePreset(kind, name, style, also = []) {
  name = name.trim(); if (!name) return say("Give it a name first"); const own = [PARTS[kind].includes("k") && !!samples[0] && get("ks_level") > 0, PARTS[kind].includes("b") && !!samples[1] && get("b_type") === 7]; if (!native && own.some(Boolean)) return say("A sound made from your own file can only be saved in the plugin.");
  if (kind === "kick" && get("ks_synth") === 0 && !own[0]) return say("This kick is silent: there is nothing to save.");
  const full = heardState(), p = { format: "kick-bass-booster-preset", version: 1, name, kind, style, also: also.filter((x) => x !== style), bpm, values: Object.fromEntries(P.flatMap((q, i) => belongs(kind, q.id) ? [[q.id, full[i]]] : [])) }; if (kind === "pair") { p.kick = names.kick; p.bass = names.bass; if (loop && !pristine()) { p.loop = flat(loop); p.ids = P.map((q) => q.id); } } else { names[kind] = name; label(); }
  if (own.some(Boolean)) p.own = own; store("save", p); say(`Saved: ${name}`);
}

const onFile = (p) => ({ format: "kick-bass-booster-preset", version: 1, ...Object.fromEntries(["name", "kind", "style", "also", "bpm", "kick", "bass", "values", "loop", "ids"].filter((k) => p[k]).map((k) => [k, p[k]])) });
function importedPresets(good, bad, id) { if (good) { backTo = null; filter = { style: "", show: "mine", category: "", tags: new Set(), words: "", id, tempo: "", force: "" }; $("#psearch").value = ""; browsing = presetById(id)?.kind || browsing; showPresets(); } say([good && `${good} preset${good > 1 ? "s" : ""} imported.`, bad && `${bad} file${bad > 1 ? "s are" : " is"} not a preset of this instrument${native ? "" : ", or needs the plugin for its sample"}.`].filter(Boolean).join(" ")); }

// ---------------------------------------------------------------- the page
const styles = () => (sounds.styles || []).map((s) => s.id), SHOWS = ["best", "new", "favourites", "recent", "mine"], TEMPOS = [["Any tempo", ""], ["My tempo", "mine"], ["Under 140", "0-139"], ["140 to 155", "140-155"], ["155 to 180", "155-180"], ["Over 180", "181-300"]];
/** The style comes first, then what goes along with it, then everything else: nothing is ever left out. */
const rankOf = (p, style) => p.style === style ? 0 : p.also.includes(style) ? 1 : 2, ranked = (list, style) => [0, 1, 2].flatMap((k) => list.filter((p) => rankOf(p, style) === k));
let rankStyle = "";
const isNew = (p) => { const l = sounds.fresh || []; return !p.mine && (l.includes(p.name) || p.kind === "pair" && (l.includes(p.kick) || l.includes(p.bass))); };
/** What the search and the filters keep, wherever it is on the shelves. */
function fitting(list) {
  const words = filter.words.toLowerCase().split(/\s+/).filter(Boolean), [slow, fast] = filter.tempo === "mine" ? [bpm, bpm] : filter.tempo ? filter.tempo.split("-").map(Number) : [0, 999];
  return list.filter((p) => p.range[0] <= fast && p.range[1] >= slow && (filter.force === "" || p.force === +filter.force) && (!words.length || (p.search ||= [p.name, p.code, p.style, styleLabel(p.style), ...p.also.map(styleLabel), p.category, FORCES[p.force], ...p.tags].join(" ").toLowerCase()) && words.every((w) => p.search.includes(w))));
}
const SHELVES = { new: isNew, favourites: (p) => library.favourites.includes(p.id), mine: (p) => p.mine };
function found(kind = browsing) {
  const named = styles().find((s) => [s, styleLabel(s)].some((l) => l.toLowerCase() === filter.words.trim().toLowerCase()));
  if (filter.show === "recent") return fitting(library.recent.map(presetById).filter((p) => p?.kind === kind)); const list = fitting(bank(kind));
  if (filter.show !== "best") return filter.show === "all" && filter.style ? ranked(list, filter.style).filter((p) => rankOf(p, filter.style) < 2) : shelved(list.filter(SHELVES[filter.show] || (() => true)), named);
  if (kind === "pair") { const near = (p) => 3 * rankOf(p, rankStyle) + Math.abs(p.bpm - bpm) / 8 - (p.kick === names.kick || p.bass === names.bass ? 4 : 0) + Math.abs(p.force - forceOf("pair", valuesNow())) * .8; return list.map((p) => [near(p), p]).sort((a, b) => a[0] - b[0]).slice(0, 24).map((x) => x[1]); }
  if (ONLY) { const near = (p) => 3 * rankOf(p, rankStyle) + Math.max(0, p.range[0] - bpm, bpm - p.range[1]) / 8 + Math.abs(p.force - forceOf(kind, valuesNow())) * .8; return list.filter((p) => p !== nowIn(kind)).map((p) => [near(p), p]).sort((a, b) => a[0] - b[0]).slice(0, 24).map((x) => x[1]); }
  return list.filter((p) => best.scores.has(p.id)).sort((a, b) => best.scores.get(b.id) - best.scores.get(a.id));
}
/** One place at a time: a style, all of them, or one of the shortcuts. */
function stand(style, show = "all") { filter.style = style; filter.show = show; filter.category = ""; filter.tags.clear(); filter.id = ""; showPresets(); $("#plist").scrollTop = 0; if (document.body.classList.contains("phone")) $(".where").scrollIntoView({ block: "start" }); }
/** The library opens on the style that plays, with the sound that is loaded in sight. */
function openLibrary() { if (rankStyle !== styleNow() && filter.show === "all" && !filter.words) { filter.style = styleNow(); filter.category = ""; filter.tags.clear(); } rankStyle = styleNow(); cameFrom = ""; toNow = true; showPresets(); }
/** From the name of a sound straight to its shelf. */
function browse(kind) {
  const now = nowIn(kind), from = page; stopListening(); browsing = kind; Object.assign(filter, { style: now && styleInfo(now.style) ? now.style : styleNow(), show: "all", category: "", tags: new Set(), words: "", id: "", tempo: "", force: "" }); $("#psearch").value = ""; backTo = null; rankStyle = styleNow(); toNow = true;
  if (from === "presets") return showPresets(); go("presets"); cameFrom = from; showPresets();
}
const valuesNow = () => Object.fromEntries(P.map((p, i) => [p.id, state[i]]));
/** Best matches: the engine plays each kick with the bass that is there (or each bass with the kick) and says how well they go together. A few at a time, those of the style first. */
const best = { key: "", scores: new Map(), left: [], all: 0 };
function watchBest() {
  if (ONLY || page !== "presets" || filter.show !== "best" || browsing === "pair" || listening) return; const other = browsing === "kick" ? "b" : "k", key = [browsing, styleNow(), bpm.toFixed(1), keepNote, ...P.flatMap((p, i) => p.id[0] === other || /^[gxw]/.test(p.id) ? [state[i]] : [])].join(); if (key === best.key) return;
  best.key = key; best.scores = new Map(); best.left = ranked(bank(browsing), styleNow()).filter((p) => !usesSample(p).some(Boolean) && rankOf(p, styleNow()) < 2).slice(0, 96); best.all = best.left.length; nextBest(key); showPresets();
}
function nextBest(key) {
  const some = best.left.splice(0, 12), letter = browsing[0]; if (!some.length) return showPresets(); ask("scores", { kicks: browsing === "kick", sounds: some.map((p) => { const s = stateWith(p); return P.flatMap((q, i) => q.id[0] === letter ? [i, s[i]] : []); }) }, (l) => { if (best.key !== key) return; l.forEach((x, k) => best.scores.set(some[k].id, x[0])); showPresets(); nextBest(key); });
}
const rootOf = (v, kind) => kind === "kick" ? 69 + 12 * Math.log2(v.k_end / 440) : v.b_root + v.b_pitch + v.b_fine / 100;
/** The other half: sounds that sit on the same note, those of the same style first. */
const partners = (p) => bank(p.kind === "kick" ? "bass" : "kick").filter((o) => { const d = rootOf(o.values, o.kind) - rootOf(p.values, p.kind); return Math.abs(d - 12 * Math.round(d / 12)) < .3; }).sort((a, b) => (b.style === p.style) - (a.style === p.style));
const saveAlso = new Set();
function buildPresets() {
  makeFactory(); const shelf = (where, act, name, more) => { const b = el("button", "", undefined, act); b.append(el("b", "", name), ...(more !== undefined ? [el("small", "", more)] : []), el("i")); $(where).append(b); return b; };
  for (const [k, about] of [["pair", "Kick and bass together"], ["kick", "Changes only the kick"], ["bass", "Changes only the bass"]].filter(([k]) => KINDS[k])) shelf("#pkind", () => { stopListening(); browsing = k; filter.id = ""; filter.category = ""; filter.tags.clear(); toNow = true; showPresets(); }, KINDS[k], about);
  shelf("#pstyle", () => stand(""), "All styles"); for (const s of styles()) shelf("#pstyle", () => stand(s), styleLabel(s), `${styleInfo(s).slow}-${styleInfo(s).fast}`).title = `${styleInfo(s).about} ${styleInfo(s).slow} to ${styleInfo(s).fast} BPM.`;
  for (const [k, n] of ["Recommended", "New", "Favourites", "Recent", "Mine"].entries()) shelf("#pshow", () => stand("", SHOWS[k]), n); $("#pback").onclick = () => go(cameFrom || "main"); $("#pmore").onclick = () => { $("#pfilters").hidden = !$("#pfilters").hidden; showPresets(); }; $("#pclear").onclick = clearFilters;
  for (const [n, v] of TEMPOS) option($("#ptempo"), v, n); option($("#pforce"), "", "Any force"); FORCES.forEach((n, k) => option($("#pforce"), k, n)); $("#ptempo").onchange = (e) => { filter.tempo = e.target.value; showPresets(); }; $("#pforce").onchange = (e) => { filter.force = e.target.value; showPresets(); };
  // A search looks in every style; once it is emptied, one is back where one was.
  $("#psearch").oninput = (e) => { const had = filter.words.trim(), has = e.target.value.trim(); filter.words = e.target.value; if (has && !had) { backTo = { style: filter.style, show: filter.show }; filter.style = ""; filter.show = "all"; } else if (!has && backTo) { Object.assign(filter, backTo); backTo = null; } showPresets(); }; $("#pkeep").onclick = () => { keepNote = !keepNote; stopListening(); showPresets(); }; $("#pcategory").onchange = (e) => { filter.category = e.target.value; showPresets(); }; for (const s of styles()) { option($("#psavestyle"), s, styleLabel(s)); const b = el("button", "", styleLabel(s), () => { saveAlso.has(s) ? saveAlso.delete(s) : saveAlso.add(s); showPresets(); }); b.dataset.v = s; $("#psavealso").append(b); } $("#psavestyle").onchange = showPresets; $("#pimport").onclick = () => importPresets(); $("#psave").onclick = () => { savePreset(browsing, $("#pname").value, $("#psavestyle").value, [...saveAlso]); $("#pname").value = ""; }; $("#pname").onkeydown = (e) => { e.stopPropagation(); if (e.key === "Enter") $("#psave").click(); }; $("#psearch").onkeydown = (e) => e.stopPropagation();
  $("#psavestyle").value = names.style || styles()[0];
}
function clearFilters() { Object.assign(filter, { category: "", tags: new Set(), tempo: "", force: "" }); showPresets(); }
function showPresets() {
  if (!factory.length || page !== "presets") return; rankStyle ||= styleNow(); const kinds = Object.keys(KINDS), press = (b, on) => b.setAttribute("aria-pressed", on), count = (b, n) => { b.querySelector("i").textContent = n; b.classList.toggle("none", n === 0); }, all = fitting(bank(browsing));
  // the shelves, each with what it holds once the search and the filters have passed
  $$("#pkind button").forEach((b, i) => { press(b, kinds[i] === browsing); count(b, fitting(bank(kinds[i])).length); });
  $$("#pstyle button").forEach((b, i) => { const s = styles()[i - 1]; press(b, filter.show === "all" && filter.style === (s || "")); count(b, s ? all.filter((p) => p.style === s).length : all.length); });
  $$("#pshow button").forEach((b, i) => { const show = SHOWS[i]; press(b, filter.show === show); count(b, show === "best" ? "" : show === "recent" ? fitting(library.recent.map(presetById).filter((p) => p?.kind === browsing)).length : all.filter(SHELVES[show]).length); if (show === "new") b.hidden = !bank(browsing).some(isNew); }); const wise = ONLY || browsing === "pair" ? "Recommended" : `Best for this ${browsing === "kick" ? "bass" : "kick"}`; $("#pshow b").textContent = wise;
  for (const b of $$("#psavealso button")) { b.hidden = b.dataset.v === $("#psavestyle").value; press(b, saveAlso.has(b.dataset.v)); } $("#ptempo").value = filter.tempo; $("#pforce").value = filter.force;
  const back = $("#pback"); back.hidden = !cameFrom; if (cameFrom) back.textContent = `Back to ${cameFrom}`;
  const s = styleInfo(filter.style), spot = filter.show === "all" ? s ? s.label : filter.words.trim() ? "Search in every style" : "All styles" : { best: wise, new: "New", favourites: "Favourites", recent: "Recent", mine: "Mine" }[filter.show]; $("#ppath").textContent = `${KINDS[browsing]} / ${spot}`;
  $("#pabout").textContent = filter.show === "all" ? s ? s.about : filter.words.trim() ? "By name, style, category or word." : "Choose a style to see only its sounds." : { best: best.left.length && browsing !== "pair" ? `${best.scores.size} of ${best.all} tried with what you have.` : ONLY || browsing === "pair" ? "Close to what you have: style, tempo and force." : "Measured with what you have, the best first.", new: "What the last update brought.", favourites: "The sounds with a star.", recent: "The last ones you loaded.", mine: "The sounds you saved or imported." }[filter.show];
  $("#pkeep").hidden = browsing === "pair"; press($("#pkeep"), keepNote); let list = found(); const families = [...new Set(list.map((p) => p.category))].sort(), box = $("#pcategory"); if (!families.includes(filter.category)) filter.category = ""; box.replaceChildren(); option(box, "", "Every category"); families.forEach((c) => option(box, c, c)); box.value = filter.category; list = list.filter((p) => !filter.category || p.category === filter.category);
  const tags = [...new Set(list.flatMap((p) => p.tags))].filter((t) => t !== "DEPRECATED_KEEP").sort(); for (const t of filter.tags) if (!tags.includes(t)) filter.tags.delete(t); $("#ptags").replaceChildren(...tags.map((t) => { const b = el("button", "", t, () => { filter.tags.has(t) ? filter.tags.delete(t) : filter.tags.add(t); showPresets(); }); press(b, filter.tags.has(t)); return b; })); list = list.filter((p) => [...filter.tags].every((t) => p.tags.includes(t)));
  const narrowed = filter.tags.size + [filter.category, filter.tempo, filter.force].filter((x) => x !== "").length, more = $("#pmore"); more.textContent = narrowed ? `Filters: ${narrowed}` : "Filters"; press(more, narrowed > 0); more.setAttribute("aria-expanded", !$("#pfilters").hidden); $("#pclear").disabled = !narrowed;
  const now = nowIn(browsing), one = presetById(filter.id)?.kind === browsing ? presetById(filter.id) : now || list[0];
  const top = $("#plist").scrollTop, heads = ["best", "recent"].includes(filter.show) ? null : filter.style ? (p) => p.style === filter.style ? s.label : `Also fits ${s.label}` : (p) => styleLabel(p.style); let last = null;
  $("#plist").replaceChildren(...list.flatMap((p) => {
    const row = el("div", "preset"), star = el("button", "star", "", () => { store("favourite", p.id, !library.favourites.includes(p.id)); }), text = el("button", "what", undefined, () => { filter.id = p.id; dropping = ""; showPresets(); }), loved = library.favourites.includes(p.id); star.innerHTML = STAR; star.setAttribute("aria-label", `Favourite ${p.name}`); star.setAttribute("aria-pressed", loved);
    text.append(el("b", "", p.name), el("small", "", [...(heads && p.style === filter.style || heads && !filter.style ? [] : [styleLabel(p.style)]), p.category, FORCES[p.force], ...p.tags.filter((t) => !p.category.startsWith(t))].join(", "))); row.classList.toggle("now", p === now); row.classList.toggle("one", p === one); const hear = el("button", "hear", listening === p.id ? "Stop" : "Listen", () => { filter.id = p.id; listen(p); }); hear.setAttribute("aria-pressed", listening === p.id); hear.setAttribute("aria-label", `${listening === p.id ? "Stop" : "Listen to"} ${p.name}`); if (filter.show === "best" && best.scores.has(p.id) && browsing !== "pair") text.prepend(el("i", "", String(Math.round(best.scores.get(p.id))))); const speed = el("span", "speed", `${p.range[0]}-${p.range[1]}`); speed.append(el("small", "", "BPM")); row.append(star, text, speed, hear, el("button", "load", p === now ? "Loaded" : "Load", () => { filter.id = p.id; loadPreset(p); })); const head = heads?.(p); if (!heads || head === last) return [row]; last = head; const title = el("h3", "", head); title.append(el("i", "", String(list.filter((q) => heads(q) === head).length))); return [title, row];
  })); if (!list.length) $("#plist").append(el("p", "empty", { favourites: "No favourite here yet: touch the star of a sound.", recent: "Nothing loaded yet.", mine: "You have not saved any yet. Shape a sound, give it a name on this page and press Save.", best: !narrowed && !filter.words && !ONLY && browsing !== "pair" ? "Playing each of them with what you have." : "" }[!narrowed && !filter.words.trim() && filter.show] || "Nothing matches this search."));
  if (!list.length) { if (narrowed) $("#plist").append(el("button", "way", "Clear the filters", clearFilters)); for (const k of kinds) { const n = k === browsing || !filter.words.trim() ? 0 : fitting(bank(k)).length; if (n) $("#plist").append(el("button", "way", `${n} in ${KINDS[k]}`, () => { browsing = k; filter.style = ""; filter.show = "all"; showPresets(); })); } } if (toNow) { toNow = false; const row = $("#plist .now"), box = $("#plist"); box.scrollTop = row && !document.body.classList.contains("phone") ? row.offsetTop - box.offsetTop - (box.clientHeight - row.offsetHeight) / 2 : 0; } else $("#plist").scrollTop = top;
  $("#pnowlist").replaceChildren(...[...(nowIn("pair") ? ["pair"] : []), "kick", "bass"].filter((k) => KINDS[k]).map((k) => { const b = el("button", "", undefined, () => browse(k)); b.title = "Show it on its shelf"; b.append(el("small", "", k), el("span", "", k === "pair" ? `${placeOf(k)}` : names[k]), el("small", "", k === "pair" ? "" : nowIn(k) ? styleLabel(nowIn(k).style) : "Your own")); return b; }));
  $("#pone").hidden = !one; if (one) {
    $("#ponename").textContent = one.name; $("#poneabout").textContent = `${one.code ? one.code + ", " : ""}${styleLabel(one.style)}, ${one.category.toLowerCase()}, ${FORCES[one.force].toLowerCase()}. At ease from ${one.range[0]} to ${one.range[1]} BPM${one.also.length ? `, also fits ${one.also.map(styleLabel).join(", ")}` : ""}. ${one.kind === "pair" ? `${one.bpm} BPM, on ${noteName(Math.round(rootOf(one.values, "bass")))}` : `On ${noteName(Math.round(rootOf(one.values, one.kind)))}`}.`;
    $("#ponedo").replaceChildren(el("button", "", "Export", () => exportPreset(one)), ...(one.mine ? [el("button", "", dropping === one.id ? "Delete for good" : "Delete", () => { if (dropping !== one.id) { dropping = one.id; return showPresets(); } dropping = ""; filter.id = ""; stopListening(); store("delete", one.id); })] : []));
    const others = one.kind === "pair" ? [] : partners(one).slice(0, 4); $("#pwith").hidden = !others.length; $("#pwith").replaceChildren(el("small", "", `On the same note, to load together:`), ...others.map((o) => { const b = el("button", "", o.name, () => { loadPreset(one); loadPreset(o); }); return b; }));
  }
  $("#psavewhat").textContent = `SAVE THE ${browsing === "pair" ? "PAIR" : browsing.toUpperCase()} YOU HEAR`; $("#pname").placeholder = browsing === "pair" ? "Name of the pair" : `Name of the ${browsing}`;
}
