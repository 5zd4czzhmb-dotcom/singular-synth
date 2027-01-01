// Generate, Mutate, Lock, Revert. The sounds are made and measured by the engine (core/src/Create.cpp): in the plugin by the plugin, here by a second engine on the page.
// Joined in front of app.js by build.py: functions and plain data only.
let AREAS = [], RECIPES = [], CHARACTERS = [], versions = [], now = -1, travelling = false, opening = false, making = null, locking = false;
let tools = { recipe: 0, amount: 0.35, character: 0, speed: 0, complexity: 0.4, density: 0.5, areas: 0, knobs: [], kin: {}, follow: true, line: true };       // kin: the family of the sounds made here, by name
const HISTORY = 24, painters = [];
const familyOf = () => PRESETS.find((p) => p.name === name)?.category ?? own()?.category ?? tools.kin[name];
const lockedPart = (i) => P[i].area < AREAS.length && !!(tools.areas >> P[i].area & 1), locked = (i) => lockedPart(i) || tools.knobs.includes(P[i].id);
function useTools(t) { if (t && typeof t === "object") for (const k in tools) if (typeof t[k] === typeof tools[k]) tools[k] = t[k]; if (!Array.isArray(tools.knobs)) tools.knobs = []; if (!RECIPES[tools.recipe] && tools.recipe !== -1) tools.recipe = 0; if (!CHARACTERS[tools.character]) tools.character = 0; drawCreate(); }
let toolsTimer; function toolsChanged() { drawCreate(); clearTimeout(toolsTimer); toolsTimer = setTimeout(() => (native ? post({ t: "tools", v: tools }) : memory.put("vortex-create", tools)), 200); }

// ---------------------------------------------------------------- history: every sound that was replaced, with what the hand changed on it
const flat = () => [...val, ...steps.flat(), ...routes.flat(), ...links.flat()], shot = () => ({ name, dirty, family: familyOf() || "", patch: flat(), sample: smp.key || 0, phrase: songOut() });       // sample: which audio it was heard with
function beforeChange() { if (now < 0) { versions = []; now = 0; } versions[now] = { ...shot(), tied: versions[now]?.tied }; versions.length = now + 1; }
function afterChange() { versions.push(shot()); const drop = versions.length > HISTORY ? 1 : 0; if (drop) versions.shift(); now = versions.length - 1; tellHistory(drop, now ? [now - 1, now] : [now]); drawCreate(); }
function tellHistory(drop, put) { if (native) post({ t: "history", now, size: versions.length, drop, put: put.map((i) => [i, versions[i]]) }); }
function useHistory(h) { versions = Array.isArray(h?.list) ? h.list : []; now = versions.length ? clamp(h.now, 0, versions.length - 1) : -1; drawCreate(); }
function openFlat(a, n, isDirty) { const cut = (at, count, size) => Array.from({ length: count }, (_, k) => a.slice(at + k * size, at + (k + 1) * size)), s = P.length, r = s + STEPS * PLAIN.length, l = r + 128; bank = 0; loadAll(a.slice(0, s), n, isDirty, true, { steps: cut(s, STEPS, PLAIN.length), routes: cut(r, 64, 2), links: cut(l, LINKS, 3) }); if (val[id.smp_on] && !smp.frames) loadDemo(); }
function travel(d) {
  if (making || now < 0 || !versions[now + d]) return; versions[now] = { ...shot(), tied: versions[now].tied }; const was = now; now += d; const v = versions[now]; if (v.family) tools.kin[v.name] = v.family; travelling = true; try { if ((v.tied || versions[was].tied) && v.phrase) setSong(v.phrase); sameSample(v); openFlat(v.patch, v.name, v.dirty); } finally { travelling = false; } tellHistory(0, [was]); drawCreate(); if (riffOn) riff(true);
}

// ---------------------------------------------------------------- making
const FIRST = ["Rusted", "Split", "Toxic", "Bent", "Static", "Feral", "Cold", "Magnetic", "Blind", "Razor", "Burnt", "Hollow", "Nerve", "Twin", "Rogue", "Zero", "Warped", "Liquid", "Carbon", "Venom", "Lunar", "Hyper", "Cursed", "Raw"];
const SECOND = [["Screech", "Turbine", "Howl", "Siren"], ["Gear", "Rivet", "Chain", "Blade"], ["Larva", "Throat", "Visitor", "Dialect"], ["Neuron", "Piston", "Growl", "Engine"], ["Filament", "Worm", "Squelch", "Drip"], ["Relay", "Error", "Packet", "Circuit"], ["Pulse", "Kernel", "Pressure", "Motor"], ["Stab", "Strike", "Latch", "Shard"], ["Tongue", "Syllable", "Choir", "Mouth"], ["Riser", "Anomaly", "Signal", "Warp"], ["Click", "Snap", "Pellet", "Hammer"], ["Swarm", "Machine", "Conveyor", "Hive"]];
const any = (l) => l[Math.floor(Math.random() * l.length)], taken = (n) => sounds().some((s) => s.name === n) || versions.some((v) => v.name === n);
const newName = (kind) => { let n; for (let k = 0; k < 40; k++) if (!taken((n = `${any(FIRST)} ${any(SECOND[kind])}`))) return n; for (let k = 2; ; k++) if (!taken(`${n} ${k}`)) return `${n} ${k}`; };
const nextName = () => { const base = name.replace(/ M\d+$/, ""); for (let k = 1; ; k++) if (!taken(`${base} M${k}`)) return `${base} M${k}`; };
/** gives the sample to the engine of the page, when it does not have it yet */
function bringSample(x) { if (bringSample.last === pcm) return; bringSample.last = pcm; if (!pcm) return x.vx_forget(); const n = pcm.l.length, ch = pcm.r ? 2 : 1, a = new Float32Array(x.memory.buffer, x.vx_room(n, ch), n * ch); a.set(pcm.l); if (pcm.r) a.set(pcm.r, n); x.vx_commit(ch, pcm.rate, 0, 1); }
async function create(what) {
  if (making) return; if (!native) start(); const kind = tools.recipe < 0 ? Math.floor(Math.random() * RECIPES.length) : tools.recipe, bass = ["Psy Bass", "Hi-Tech Kick"].includes(familyOf()), seed = Math.floor(Math.random() * 2 ** 31), knobs = tools.knobs.map((n) => id[n]).filter((i) => i >= 0);
  making = what === "generate" ? { name: newName(kind), family: RECIPES[kind].family, kind, line: follows() && tools.line } : { name: nextName(), family: familyOf() || "Glitch" }; drawCreate();
  if (native) { making.timer = setTimeout(() => gotMade(null), 15000); return post({ t: "create", what, follow: what === "generate" && follows(), kind, seed, areas: tools.areas, knobs, bass, amount: tools.amount, character: tools.character, speed: tools.speed, complexity: tools.complexity, density: tools.density }); }
  try {
    await new Promise((r) => setTimeout(r, 30)); const x = await wasmHere(), ints = (l) => (new Int32Array(x.memory.buffer, x.vx_ints(), l.length).set(l), l.length); bringSample(x);
    const size = x.vx_patch_size(); new Float32Array(x.memory.buffer, x.vx_patch(), size).set(flat()); x.vx_lock(tools.areas, ints(knobs)); const cutsAt = pcm ? ints(smp.slices.slice(0, 128)) : 0; if (what === "generate") bringBass(x), x.vx_generate(kind, seed, cutsAt); else x.vx_mutate(tools.amount, tools.character, tools.speed, tools.complexity, tools.density, seed, bass ? 1 : 0, cutsAt);
    gotMade(Array.from(new Float32Array(x.memory.buffer, x.vx_patch(), size)));
  } catch (e) { console.warn(e); gotMade(null); }
}
function gotMade(a) {
  const m = making; if (!m) return; clearTimeout(m.timer); making = null; if (!a) { drawCreate(); return notice("Le son n'a pas pu être fabriqué. Réessaie."); } const was = flat(); if (a.every((v, i) => Math.abs(v - was[i]) < 1e-6 * Math.max(1, Math.abs(v)))) { drawCreate(); return notice(tools.areas || tools.knobs.length ? "Rien n'a changé : ce qui reste déverrouillé ne suffit pas." : "Rien n'a changé : monte Amount."); }
  const kin = Object.entries(tools.kin).slice(-60); tools.kin = Object.fromEntries([...kin, [m.name, m.family]]); openFlat(a, m.name, false); toolsChanged(); followSound(); if (m.line) lineFor(m.kind); else if (!native && !songOn) riff(true);
}

// ---------------------------------------------------------------- locks
function lockMode(on) { locking = on; if (on && armed) arm(armed); document.body.classList.toggle("locking", on); $("#lock-hint").hidden = !on; drawCreate(); }
function lockKnob(i) {
  const p = P[i]; if (p.area >= AREAS.length && p.id !== "volume") return notice("Generate et Mutate ne touchent jamais à ce réglage."); if (lockedPart(i)) return notice(`Toute la partie ${AREAS[p.area]} est déjà verrouillée.`);
  const k = tools.knobs.indexOf(p.id); k < 0 ? tools.knobs.push(p.id) : tools.knobs.splice(k, 1); toolsChanged();
}
function drawCreate() { painters.forEach((f) => f()); document.querySelectorAll("[data-i]").forEach((e) => e.classList.toggle("locked", locked(+e.dataset.i))); }

function buildCreate() {
  const list = (names, label, title, key, first = 0) => { const s = el("select"); s.id = "x-" + key; s.title = title; s.setAttribute("aria-label", label); names.forEach((n, k) => { const o = el("option", "", n); o.value = k + first; s.append(o); }); s.onchange = () => { tools[key] = +s.value; toolsChanged(); s.blur(); }; painters.push(() => (s.value = tools[key])); return s; };
  const dose = (key, label, title, lo = 0) => { const box = el("label", "dose"), r = el("input", "slide"), v = el("output"); r.type = "range"; r.id = "x-" + key; r.min = lo * 100; r.max = 100; box.title = title; r.oninput = () => { tools[key] = +r.value / 100; toolsChanged(); }; r.ondblclick = () => { tools[key] = lo < 0 ? 0 : 0.5; toolsChanged(); }; painters.push(() => { r.value = Math.round(tools[key] * 100); v.textContent = (lo < 0 && tools[key] > 0 ? "+" : "") + Math.round(tools[key] * 100) + " %"; }); box.append(el("span", "name", label), r, v); return box; };
  const drop = (n, ...kids) => { const d = el("div", "drop"); d.id = n; d.hidden = true; d.append(...kids); return d; }, flip = (d, b) => { [more, locks, low].forEach((x) => x !== d && (x.hidden = true)); d.hidden = !d.hidden; bassB.setAttribute("aria-expanded", !low.hidden); moreB.setAttribute("aria-expanded", !more.hidden); lockB.setAttribute("aria-expanded", !locks.hidden); };
  const gen = press("Generate", "Fabrique un son complet, cohérent, dans la famille choisie. L'ancien reste dans Revert", () => create("generate"), "x-generate"), mut = press("Mutate", "Transforme le son actuel, plus ou moins loin selon Amount. À presser plusieurs fois", () => create("mutate"), "x-mutate"); gen.classList.add("make"); mut.classList.add("make", "violet");
  const more = drop("x-more", dose("speed", "Speed", "À gauche : les mouvements et les enveloppes ralentissent. À droite : ils accélèrent. Au milieu : inchangés", -1), dose("complexity", "Complexity", "Bas : ne bouge que ce qui existe. Haut : ajoute des opérateurs, des effets, des mouvements, un rythme"), dose("density", "Density", "Combien de réglages et de pas changent à chaque pression"));
  const parts = el("div", "parts"); AREAS.forEach((a, k) => { const b = press(a, `Generate et Mutate ne toucheront plus à cette partie`, () => { tools.areas ^= 1 << k; toolsChanged(); }); painters.push(() => b.setAttribute("aria-pressed", !!(tools.areas >> k & 1))); parts.append(b); });
  const one = press("Lock single knobs", "Touche ensuite les potards à verrouiller, sur n'importe quelle page", () => lockMode(!locking), "x-one"), free = press("Unlock all", "Déverrouille tout", () => { tools.areas = 0; tools.knobs = []; toolsChanged(); }, "x-free"); painters.push(() => { one.setAttribute("aria-pressed", locking); free.disabled = !tools.areas && !tools.knobs.length; });
  const [bassB, low] = buildBass((d) => flip(d)), locks = drop("x-locks", parts, one, free), moreB = press("More", "Speed, Complexity et Density de Mutate", () => flip(more), "x-more-open"), lockB = press("Lock", "Protège des parties du son, ou des potards, contre Generate et Mutate", () => flip(locks), "x-lock-open"), back = press("Revert", "Revient au son précédent. Rien n'est perdu : › le ramène", () => travel(-1), "x-revert"), forth = press("›", "Revient au son suivant", () => travel(1), "x-forward"), count = el("span", "count"); forth.setAttribute("aria-label", "Son suivant dans l'historique");
  painters.push(() => { const n = AREAS.filter((_, k) => tools.areas >> k & 1).length + tools.knobs.length; lockB.textContent = n ? `Lock ${n}` : "Lock"; lockB.classList.toggle("live", n > 0); gen.disabled = mut.disabled = !!making; back.disabled = !!making || now < 1; forth.disabled = !!making || now < 0 || now >= versions.length - 1; count.textContent = versions.length ? `${now + 1} / ${versions.length}` : ""; bar.classList.toggle("busy", !!making); });
  const bar = el("section", "panel p-create"); bar.append(gen, list(["Any kind", ...RECIPES.map((r) => r.name)], "Famille du son à fabriquer", "Famille du son à fabriquer", "recipe", -1), bassB, el("i", "sep"), mut, dose("amount", "Amount", "Jusqu'où Mutate transforme le son"), list(CHARACTERS, "Caractère de la mutation", "Direction de Mutate : métallique, acide, alien, sale, cassé, ou plus propre", "character"), moreB, el("i", "sep"), lockB, el("i", "sep"), back, count, forth, more, locks, low); $(".p-macros").before(bar);
  const hint = el("p", "hint"); hint.id = "lock-hint"; hint.hidden = true; hint.append(el("span", "", "Touche les potards à verrouiller ou à libérer, sur n'importe quelle page"), press("Done", "Terminer", () => lockMode(false))); document.body.append(hint);
  addEventListener("pointerdown", (e) => { if (!small.matches && !locking && !e.target.closest(".p-create")) { more.hidden = locks.hidden = low.hidden = true; moreB.setAttribute("aria-expanded", false); lockB.setAttribute("aria-expanded", false); } });
  addEventListener("keydown", (e) => { if (e.key === "Escape") { if (locking) lockMode(false); more.hidden = locks.hidden = low.hidden = true; } });
  for (const t of ["pointerdown", "click", "change"]) document.addEventListener(t, (e) => { if (!locking) return; const k = e.target.closest?.("[data-i]"); if (!k) return; e.preventDefault(); e.stopPropagation(); if (t === "pointerdown") lockKnob(+k.dataset.i); }, true); drawCreate();
}
