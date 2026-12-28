// The sound library: the factory sounds, the user's own, favourites, search. Joined in front of app.js by build.py.
// A saved sound is the same JSON as a project of the plugin, so files travel between the web version and the VST3.
const FAMILIES = ["FM Screech", "Hi-Tech Stab", "Psy Bass", "Acid", "Neuro", "Alien", "Metallic", "Glitch", "Digital Percussion", "Vocal Mutation", "Texture", "Experimental FX", "Hi-Tech Kick"];
const idOf = (k) => `VX-${String(k + 1).padStart(4, "0")}`;                                   // the place of a factory sound never changes
let mine = [], favs = new Set(), shown = [], sure = 0;           // mine: { name, category, file (plugin) or data (web) }
const memory = { get(k, d) { try { return JSON.parse(localStorage.getItem(k)) ?? d; } catch { return d; } }, put(k, v) { try { const s = JSON.stringify(v); localStorage.setItem(k, s); return localStorage.getItem(k) === s; } catch { return false; } } };
const own = () => mine.find((s) => s.name === name), sounds = () => [{ name: "Init", category: "Neutral", k: -1 }, ...mine, ...PRESETS.map((p, k) => ({ name: p.name, category: p.category, k, id: idOf(k) }))];
const snapshot = (n, category) => ({ format: "vortex", version: 1, name: n, category, params: Object.fromEntries(P.map((p, i) => [p.id, val[i]])), steps: steps.map((s) => [...s]), macros: routes.flatMap(([p, d], i) => (p >= 0 ? [[i, P[p].id, d]] : [])), matrix: linksOut() });
/** what a file holds, checked; null when it is not a sound of VORTEX */
function readSound(v) {
  if (v?.format !== "vortex" || typeof v.params !== "object" || !v.params) return null; const table = Array.from({ length: 64 }, () => [-1, 0]); if (Array.isArray(v.macros)) for (const m of v.macros) if (m?.length === 3 && table[m[0]] && id[m[1]] !== undefined) table[m[0]] = [id[m[1]], clamp(+m[2] || 0, -1, 1)];
  return { name: String(v.name || "Sound").slice(0, 60), category: FAMILIES.includes(v.category) ? v.category : "Glitch", params: v.params, steps: (Array.isArray(v.steps) ? v.steps : []).filter((s) => Array.isArray(s) && s.length >= 7), macros: Array.isArray(v.macros) ? table : ROUTES, matrix: Array.isArray(v.matrix) ? v.matrix : [] };
}
function openSound(s) {
  if (s.k !== undefined) return choose(s.k); if (native) { opening = true; return post({ t: "open", file: s.file }); } const v = readSound(s.data); if (!v) return notice("Ce son est illisible.");
  loadAll(P.map((p) => { const x = +v.params[p.id]; return p.id in v.params && isFinite(x) ? clamp(x, p.min, p.max) : p.def; }), s.name, false, true, { steps: v.steps, routes: v.macros, links: linksIn(v.matrix) }); if (val[id.smp_on] && !smp.frames) loadDemo();
}
function play(s) { openSound(s); if (riffOn) riff(true); }
const keepMine = () => { if (memory.put("vortex-sounds", mine.map((s) => s.data))) return true; notice("Ce navigateur ne garde pas les sons. Utilise Export pour en faire un fichier."); return false; };
function saveSound(n, category) {
  n = n.trim().slice(0, 60); if (!n) { $("#lib-name").focus(); return notice("Donne d'abord un nom à ton son."); } if (n === "Init" || PRESETS.some((p) => p.name === n)) return notice("Ce nom est celui d'un son d'origine. Choisis-en un autre.");
  if (native) return post({ t: "save", name: n, category }); const s = { name: n, category, data: snapshot(n, category) }, at = mine.findIndex((x) => x.name === n); at < 0 ? mine.push(s) : (mine[at] = s); name = n; dirty = false; const kept = keepMine(); keep(); drawLibrary(); title(); if (kept) notice(`« ${n} » est enregistré.`);
}
function dropSound() {
  const s = own(); if (!s) return; if (!sure) { sure = setTimeout(() => { sure = 0; drawTools(); }, 3000); return drawTools(); } clearTimeout(sure); sure = 0; setFav(s.name, false); if (native) return post({ t: "remove", file: s.file }); mine = mine.filter((x) => x !== s); keepMine(); dirty = true; drawLibrary(); title();
}
function renameSound(n) {
  const s = own(); n = n.trim().slice(0, 60); if (!s || !n || n === s.name) return; if (sounds().some((x) => x.name === n)) return notice("Ce nom est déjà pris."); if (favs.has(s.name)) { setFav(s.name, false); setFav(n, true); } if (native) return post({ t: "rename", file: s.file, name: n }); s.name = s.data.name = name = n; keepMine(); keep(); drawLibrary(); title();
}
function setFav(n, yes) { yes ? favs.add(n) : favs.delete(n); if (native) post({ t: "favs", list: [...favs] }); else memory.put("vortex-favs", [...favs]); }
/** the audio recorded by Resample travels inside the file, as in a project of the plugin: WAV, 24 bits */
function soundBox() {
  if (!pcm || !resampled() || !val[id.smp_on]) return {}; const ch = pcm.r ? 2 : 1, n = pcm.l.length, b = new Uint8Array(44 + n * ch * 3), v = new DataView(b.buffer), word = (at, s) => { for (let i = 0; i < 4; i++) b[at + i] = s.charCodeAt(i); };
  word(0, "RIFF"); v.setUint32(4, b.length - 8, true); word(8, "WAVE"); word(12, "fmt "); v.setUint32(16, 16, true); v.setUint16(20, 1, true); v.setUint16(22, ch, true); v.setUint32(24, pcm.rate, true); v.setUint32(28, pcm.rate * ch * 3, true); v.setUint16(32, ch * 3, true); v.setUint16(34, 24, true); word(36, "data"); v.setUint32(40, n * ch * 3, true);
  let at = 44; for (let i = 0; i < n; i++) for (const x of ch > 1 ? [pcm.l, pcm.r] : [pcm.l]) { const s = Math.round(clamp(x[i], -1, 1) * 8388607); b[at++] = s; b[at++] = s >> 8; b[at++] = s >> 16; } let text = ""; for (let i = 0; i < b.length; i += 32768) text += String.fromCharCode.apply(null, b.subarray(i, i + 32768));
  return { sample: { name: smp.name, rate: pcm.rate, cut: false, slices: smp.slices, audio: btoa(text) } };
}
async function exportSound() {
  if (native) return post({ t: "folder" }); const n = name, blob = new Blob([JSON.stringify({ ...(own() && !dirty ? own().data : snapshot(n, $("#lib-family").value)), ...soundBox() })], { type: "application/json" }), file = new File([blob], n.replace(/[^\w -]/g, "") + ".vortex.json", { type: "application/json" });
  await saveFile(file);
}
async function saveFile(file) {
  if (window.claude?.use) {                                       // inside claude.ai a page may only save through the viewer
    const d = await window.claude.use("downloads").catch(() => null); if (!d) return notice("L'export n'est pas possible dans cette vue."); try { await d.save({ filename: file.name, data: file }); } catch (e) { if (e.code !== "declined") notice("Le fichier n'a pas pu être enregistré."); } return;
  }
  const a = el("a"); a.href = URL.createObjectURL(file); a.download = file.name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
async function importSounds(files) {
  let last = null, audio = null; for (const f of files) { try { const raw = JSON.parse(await f.text()), v = readSound(raw); if (!v) throw 0; while (sounds().some((s) => s.name === v.name)) v.name = v.name.replace(/( \d+)?$/, (m) => ` ${(+m || 1) + 1}`); const data = { format: "vortex", version: 1, ...v, macros: v.macros.flatMap(([p, d], i) => (p >= 0 ? [[i, P[p].id, d]] : [])) }; last = { name: v.name, category: v.category, data }; mine.push(last); audio = typeof raw.sample?.audio === "string" && raw.sample.audio.length > 100 ? raw.sample : null; } catch { notice(`« ${f.name} » n'est pas un son de VORTEX.`); } } if (last) { keepMine(); drawLibrary(); if (audio) { const s = atob(audio.audio), b = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i); await loadFile(new File([b], audio.name || "Sample")); cuts(audio.slices || [0]); } play(last); dirty = false; title(); }
}
function gotLibrary(m) { mine = m.list || []; favs = new Set(m.favs || []); drawLibrary(); title(); followSound(); }

function drawTools() { const s = own(); $("#lib-delete").disabled = $("#lib-rename").disabled = !s; $("#lib-delete").textContent = sure ? "Sure?" : "Delete"; $("#lib-save").textContent = mine.some((x) => x.name === $("#lib-name").value.trim()) ? "Replace" : "Save"; }
function drawLibrary() {
  const words = $("#lib-search").value.trim().toLowerCase().split(/\s+/), show = $("#lib-show").value, all = sounds(); shown = all.filter((s) => (show === "all" || (show === "favs" ? favs.has(s.name) : show === "mine" ? s.k === undefined : s.category === show)) && words.every((w) => `${s.name} ${s.category} ${s.id || ""}`.toLowerCase().includes(w)));
  const card = (s) => { const c = el("div", "card"), b = el("button", "", s.name), f = el("button", "star"); c.dataset.name = s.name; b.type = f.type = "button"; b.append(el("span", "", s.k === undefined ? `${s.category}, yours` : s.id ? `${s.id} ${s.category}` : s.category)); b.onclick = () => play(s); const g = svg("svg", { viewBox: "0 0 20 20" }); g.append(svg("path", { d: "M10 2.5L12.3 7.4L17.6 8L13.7 11.7L14.7 17L10 14.4L5.3 17L6.3 11.7L2.4 8L7.7 7.4Z" })); f.append(g); const mark = () => { f.setAttribute("aria-pressed", favs.has(s.name)); f.setAttribute("aria-label", `Favori : ${s.name}`); }; mark(); f.onclick = () => { setFav(s.name, !favs.has(s.name)); mark(); if (show === "favs") drawLibrary(); }; c.append(b, f); return c; };
  $("#cards").replaceChildren(...shown.map(card)); if (!shown.length) $("#cards").append(el("p", "", show === "favs" ? "No favourite yet: touch a star." : show === "mine" ? "Nothing saved yet: write a name above, then Save." : "No sound with these words."));
  $("#list").replaceChildren(...all.map((s) => { const b = el("button", "", s.name); b.type = "button"; b.append(el("span", "", s.category)); b.onclick = () => { play(s); $("#list").hidden = true; }; return b; })); drawTools();
}
function buildLibrary() {
  const field = (i, label, x = {}) => { const e = el("input"); e.id = i; e.setAttribute("aria-label", label); e.placeholder = label; e.autocomplete = "off"; e.spellcheck = false; Object.assign(e, x); e.addEventListener("keydown", (ev) => { ev.stopPropagation(); if (ev.key === "Enter") e.blur(); }); return e; }, pick = (i, label, list) => { const s = el("select"); s.id = i; s.setAttribute("aria-label", label); s.append(...list.map(([v, t]) => { const q = el("option", "", t); q.value = v; return q; })); return s; };
  const search = field("lib-search", "Search", { type: "search" }), show = pick("lib-show", "Afficher", [["all", "All"], ["favs", "Favourites"], ["mine", "My sounds"], ...FAMILIES.map((f) => [f, f])]), label = field("lib-name", "Name", { maxLength: 60 }), family = pick("lib-family", "Famille", FAMILIES.map((f) => [f, f])), file = field("lib-file", "Fichier", { type: "file", accept: ".json,.vortex,application/json", multiple: true, hidden: true }); show.onchange = () => { show.blur(); drawLibrary(); }; search.oninput = drawLibrary; label.oninput = drawTools;
  file.onchange = () => { importSounds([...file.files]); file.value = ""; }; $("#lib-bar").append(search, show, el("i", "gap"), label, family, press("Save", "Enregistre le son actuel sous ce nom", () => saveSound(label.value, family.value), "lib-save"), press("Rename", "Donne ce nom à ton son actuel", () => renameSound(label.value), "lib-rename"), press("Delete", "Supprime ton son actuel", dropSound, "lib-delete"), press("Import", "Ajoute des sons enregistrés en fichiers", () => (native ? post({ t: "import" }) : file.click()), "lib-import"), press(native ? "Folder" : "Export", native ? "Ouvre le dossier où tes sons sont rangés" : "Fait un fichier du son actuel, à garder ou à ouvrir dans le VST3", exportSound, "lib-export"), file);
  if (!native) { mine = memory.get("vortex-sounds", []).map((data) => ({ name: data?.name, category: data?.category, data })).filter((s) => readSound(s.data)); favs = new Set(memory.get("vortex-favs", [])); } drawLibrary();
}
/** the name field follows the sound that is loaded */
function followSound() { const s = own(), f = $("#lib-name"); if (!f) return; if (document.activeElement !== f) f.value = s ? s.name : ""; const c = familyOf(); if (c) $("#lib-family").value = c; if (sure) { clearTimeout(sure); sure = 0; } drawTools(); }
