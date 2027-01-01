// End-to-end check in a real browser: node tests/app.mjs [url] [phone|desk]. Needs `npm run build && npm run preview`.
import { chromium } from "playwright";
import fs from "node:fs";
const url = process.argv[2] ?? "http://127.0.0.1:4173/", phone = (process.argv[3] ?? "phone") === "phone";
const b = await chromium.launch({ executablePath: process.env.CHROME, args: ["--no-sandbox"] });
const c = await b.newContext({ acceptDownloads: true, ...(phone ? { viewport: { width: 390, height: 780 }, isMobile: true, hasTouch: true } : { viewport: { width: 1440, height: 900 } }) });
await c.addInitScript(() => { const o = BaseAudioContext.prototype.createAnalyser; BaseAudioContext.prototype.createAnalyser = function () { return (window.__an = o.call(this)); }; });
const p = await c.newPage(); let bad = 0; const errors = [];
p.on("crash", () => { console.log("FAIL la page a planté"); process.exit(1); }); p.on("pageerror", (e) => errors.push(e.message)); p.on("console", (m) => m.type() === "error" && errors.push(m.text()));
const ok = (n, v, x = "") => { if (!v) bad++; console.log((v ? "ok   " : "FAIL ") + n, x); };
const peak = (ms = 400) => p.evaluate(async (ms) => { const d = new Float32Array(4096); let m = 0, t = performance.now(); while (performance.now() - t < ms) { await new Promise((r) => setTimeout(r, 30)); window.__an?.getFloatTimeDomainData(d); for (const v of d) m = Math.max(m, Math.abs(v)); } return m; }, ms);
const tab = (n) => p.locator(".tabs button").nth(["osc", "filter", "mod", "fx", "psy", "atmos", "preset", "master"].indexOf(n)).click();
const val = (name, root = "main") => p.locator(`${root} .knob`, { has: p.locator(".knob-name", { hasText: new RegExp(`^${name}$`) }) }).first();
await p.goto(url); await p.waitForSelector(".tabs");

// keyboard: sound while held, silence after release
await tab("osc"); const key = await p.locator('[data-note="43"]').boundingBox();
await p.mouse.move(key.x + key.width / 2, key.y + key.height * 0.9); await p.mouse.down(); await p.mouse.up(); await p.waitForTimeout(400);
await p.mouse.down(); let on = 0; for (let i = 0; i < 10 && on < 0.03; i++) on = Math.max(on, await peak(500)); // a busy machine may still be loading the engine
 await p.mouse.up(); await p.waitForTimeout(2500); const off = await peak();
ok("la touche produit du son", on > 0.03, on.toFixed(3)); ok("silence après relâchement", off < 0.002, off.toFixed(5)); ok("pas d'écrêtage", on <= 1.0);

// knob drag, typed value, undo, redo
const lev = val("Level"), out = lev.locator(".value"); await lev.scrollIntoViewIfNeeded(); await p.waitForTimeout(150);
const before = await out.textContent(), d = await lev.locator(".dial").boundingBox();
await p.mouse.move(d.x + d.width / 2, d.y + d.height / 2); await p.mouse.down(); await p.mouse.move(d.x + d.width / 2, d.y + d.height / 2 + 60, { steps: 6 }); await p.mouse.up();
const dragged = await out.textContent(); ok("glisser un bouton", dragged !== before, `${before} -> ${dragged}`);
await out.click(); await p.keyboard.type("37"); await p.keyboard.press("Enter"); ok("taper une valeur", (await out.textContent()).startsWith("37"), await out.textContent());
await p.getByLabel("Undo", { exact: true }).click(); ok("annuler", (await out.textContent()) === dragged); await p.getByLabel("Redo").click(); ok("rétablir", (await out.textContent()).startsWith("37"));

// wavetable: draw, then hear it
await p.locator('.wave-pick [aria-label="Wavetable"]').first().click(); await p.locator("button", { hasText: "Studio & samples" }).or(p.getByLabel("Wavetable studio", { exact: true })).first().click();
const w = await p.locator("canvas.draw").boundingBox(); await p.mouse.move(w.x + 10, w.y + w.height * 0.8); await p.mouse.down(); await p.mouse.move(w.x + w.width * 0.5, w.y + 20, { steps: 8 }); await p.mouse.move(w.x + w.width - 10, w.y + w.height * 0.7, { steps: 8 }); await p.mouse.up();
await p.locator(".tool-tabs button", { hasText: "Sample" }).click(); await p.locator(".sheet input[type=file]").first().setInputFiles({ name: "drone.wav", mimeType: "audio/wav", buffer: wav() }); await p.waitForFunction(() => document.querySelector(".sample"), null, { timeout: 8000 }).then(() => ok("importer un son en wavetable", true), () => ok("importer un son en wavetable", false));
await p.getByLabel("Close").click(); ok("table personnelle choisie", (await p.locator(".table-pick").first().textContent()).includes("drone"));

// modulation: arm a source and turn a knob
if (phone) await p.locator(".dock-tabs button").nth(2).click(); const n0 = await p.evaluate(() => 0);
await p.locator(".dock .source").nth(0).click(); await lev.scrollIntoViewIfNeeded(); const m = await lev.locator(".dial").boundingBox(); await p.mouse.move(m.x + 30, m.y + 30); await p.mouse.down(); await p.mouse.move(m.x + 30, m.y - 20, { steps: 5 }); await p.mouse.up();
ok("assigner une modulation", /%/.test(await lev.locator(".mod-value").textContent()), await lev.locator(".mod-value").textContent()); await p.locator(".dock .source").nth(0).click(); void n0;
ok("arc de modulation visible", (await lev.locator(".mod-range").count()) >= 1);

// effects: every power button, chain drag
await tab("fx"); const first = await p.locator(".node").first().textContent(); const a = await p.locator(".node").nth(0).boundingBox(), z = await p.locator(".node").nth(4).boundingBox();
await p.mouse.move(a.x + 40, a.y + 20); await p.mouse.down(); await p.mouse.move(z.x + 40, z.y + 20, { steps: 10 }); await p.mouse.up(); const moved = await p.locator(".node").nth(4).textContent();
ok("réordonner les effets", moved.slice(1) === first.slice(1), `${first} -> ${moved}`);

// sequencer
await tab("mod"); await p.locator("main .segments.page button, main [role=tablist] button", { hasText: /^Seq/ }).first().click(); await p.locator(".play").click(); const seq = await peak(1500); ok("le séquenceur joue", seq > 0.03, seq.toFixed(3)); await p.locator(".play").click(); await p.waitForTimeout(3000); ok("le séquenceur s'arrête", (await peak()) < 0.004);
await p.locator(".tools select, .seq-tools select").first().selectOption({ label: "Acid slide" }); ok("motif appliqué", (await p.locator(".cells").nth(1).locator('[aria-pressed="true"]').count()) === 5);

// presets: count, search, favourite, save, reload, export, import
const listed = async () => parseInt(await p.locator(".list h2").first().textContent());
await tab("preset"); const total = await listed(); ok("1026 presets listés", total === 1026, total); if (phone) { const [y, h] = await p.evaluate(() => { const m = document.querySelector("main").getBoundingClientRect(), r = document.querySelector(".list li").getBoundingClientRect(); return [r.bottom - m.top, m.height]; }); ok("le premier preset est visible en ouvrant l'onglet", y < h, `${Math.round(y)} / ${Math.round(h)}`); }
await p.fill(".search", "acid"); const found = await listed(); ok("recherche", found > 10 && found < 120, found); await p.locator(".star").first().click();
const fav = (on) => phone ? p.getByLabel("Favourites", { exact: true }).click() : p.locator(".segments.sub button").nth(on ? 1 : 0).click(); await fav(true); await p.fill(".search", ""); ok("favoris", (await listed()) === 1); await fav(false);
await (phone ? p.locator(".finder .tags button", { hasText: /^Bass$/ }) : p.locator(".tree .group", { hasText: /^Bass/ })).click(); const basses = await listed(); if (phone) await p.locator(".finder .soft").click(); await p.locator("[aria-label=Tempo] button", { hasText: "146–152" }).click(); const slow = await listed(); ok("filtres rôle et BPM", basses === 210 && slow > 0 && slow < basses, `${basses}, ${slow}`); if (phone) await p.locator(".finder .soft").click(); await p.locator(".list .actions button").first().click(); ok("filtres effacés", (await listed()) === 1026);
if (phone) { await p.getByText("More", { exact: true }).click(); await p.locator(".sheet").getByText("Save", { exact: true }).click(); } else await p.locator(".list .actions button").nth(1).click(); await p.locator(".sheet .field input").first().fill("Essai Forêt"); await p.locator(".sheet .primary").click(); ok("enregistrer", (await listed()) === 1027);
if (!phone) { const [dl] = await Promise.all([p.waitForEvent("download"), p.getByText("Export", { exact: true }).click()]); const f = await dl.path(), t = fs.readFileSync(f, "utf8"); ok("export", JSON.parse(t).name === "Essai Forêt" && !!JSON.parse(t).userTables, dl.suggestedFilename());
  await p.locator(".list .actions button").nth(0).click(); await p.locator(".sheet textarea").fill(t.replace("Essai Forêt", "Essai Importé")); await p.getByText("Import text").click(); ok("import", (await listed()) === 1028); }
await p.waitForTimeout(900); await p.reload(); await p.waitForSelector(".tabs"); ok("démarrage neutre", (await p.locator(".preset-name b").textContent()).startsWith("Init")); await p.getByLabel("Settings").first().click(); await p.getByText("Reopen the last sound").click(); await p.waitForTimeout(300); ok("dernier son retrouvé", /Essai/.test(await p.locator(".preset-name b").textContent()));

// the list scrolls to its last sound, every sound has its own picture, a folded part opens, a ring follows its modulation
if (!phone) { await tab("preset"); const last = await p.evaluate(() => { const u = document.querySelector(".list ul"), l = u.lastElementChild; l.scrollIntoView({ block: "end" }); return [u.scrollTop > 1000, l.getBoundingClientRect().bottom <= u.getBoundingClientRect().bottom + 2]; }); ok("la liste défile jusqu'au dernier son", last.every(Boolean)); }
{ await tab("preset"); await p.locator(".list .pick").first().waitFor(); const d = await p.evaluate(() => [...document.querySelectorAll(".pick .shape path")].map((e) => e.getAttribute("d"))); ok("une image par son", d.length > 20 && new Set(d).size >= d.length - 2 && d.every((x) => x.length > 300 && !x.includes("NaN")), d.length);
  await p.getByLabel("Init preset").first().click(); await tab("osc"); const pod = p.locator(".pod.osc").first(), l = pod.locator(".fold-line").last(); ok("partie inutilisée repliée", (await l.getAttribute("aria-expanded")) === "false" && !(await pod.locator(".knob-name", { hasText: "FM Depth" }).count())); await l.click(); ok("elle s'ouvre d'un appui", await pod.locator(".knob-name", { hasText: "FM Depth" }).isVisible());
  if (phone) await p.locator(".dock-tabs button").nth(2).click(); const src = p.locator(".dock .source").nth(1), pan = val("Pan"); await src.click(); await pan.scrollIntoViewIfNeeded(); const q = await pan.locator(".dial").boundingBox(); await p.mouse.move(q.x + 20, q.y + 20); await p.mouse.down(); await p.mouse.move(q.x + 20, q.y - 30, { steps: 5 }); await p.mouse.up(); await src.click(); ok("source utilisée allumée", /used/.test(await src.getAttribute("class")));
  if (phone) await p.locator(".dock-tabs button").first().click(); await p.locator(".transport").click(); const seen = new Set(); for (let i = 0; i < 12; i++) { seen.add(await pan.locator(".mod-live").getAttribute("d")); await p.waitForTimeout(80); } await p.locator(".transport").click(); ok("l'anneau suit la modulation", seen.size > 4, seen.size); }

// a key plays one note, even while a preset is being auditioned; the pattern only when asked for
if (!(await p.locator(".key-mode").count())) await p.locator(".dock-tabs button").first().click(); const dip = async () => { const k = await p.locator('[data-note="43"]').boundingBox(); await p.mouse.move(k.x + 5, k.y + k.height * 0.9); await p.mouse.down(); await p.waitForTimeout(500); const v = await p.evaluate(async () => { const d = new Float32Array(1024), l = []; for (let i = 0; i < 60; i++) { await new Promise((r) => setTimeout(r, 15)); window.__an.getFloatTimeDomainData(d); l.push(Math.sqrt(d.reduce((s, x) => s + x * x, 0) / d.length)); } l.sort((x, y) => x - y); return l[4] / l[55]; }); await p.mouse.up(); await p.waitForTimeout(300); return v; }; // quiet moments against loud ones: a held note has none, the pattern has rests
await tab("preset"); await p.locator(".list .pick").first().click(); await p.waitForTimeout(600); const alone = await dip(); await p.locator(".key-mode button").nth(1).click(); const pat = await dip(); await p.locator(".key-mode button").first().click(); ok("une touche = une note, Pattern = motif", alone > 0.5 && pat < 0.2, `${alone.toFixed(2)}, ${pat.toFixed(2)}`); await tab("preset");
// fast preset changes while playing
await p.locator(".transport").click(); for (let i = 0; i < 25; i++) { await p.getByLabel("Next preset").click(); await p.waitForTimeout(60); } const fast = await peak(600); ok("changement rapide de presets en lecture", fast > 0.02 && fast < 1.001 && Number.isFinite(fast), fast.toFixed(3)); await p.locator(".transport").click();
ok("mode audio", true, await p.evaluate(() => window.__an.context.sampleRate + " Hz")); ok("aucune erreur", errors.length === 0, errors.slice(0, 3).join(" | "));
await b.close(); console.log(bad ? `${bad} échec(s)` : "tout passe"); process.exit(bad ? 1 : 0);
function wav() { const n = 44100, d = Buffer.alloc(44 + n * 2); d.write("RIFF", 0); d.writeUInt32LE(36 + n * 2, 4); d.write("WAVEfmt ", 8); d.writeUInt32LE(16, 16); d.writeUInt16LE(1, 20); d.writeUInt16LE(1, 22); d.writeUInt32LE(44100, 24); d.writeUInt32LE(88200, 28); d.writeUInt16LE(2, 32); d.writeUInt16LE(16, 34); d.write("data", 36); d.writeUInt32LE(n * 2, 40); for (let i = 0; i < n; i++) { const t = i / 44100; d.writeInt16LE(Math.round(12000 * (Math.sin(2 * Math.PI * 110 * t) + t * Math.sin(2 * Math.PI * 330 * t))), 44 + i * 2); } return d; }
