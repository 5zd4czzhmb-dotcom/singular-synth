// Psychedelic Engine, Time & Volume, Random Trigger and the wavetable editor, in a real browser:
// node tests/modules.mjs [url] [phone|desk] [file.mp3]. Needs `npm run build && npm run preview`.
import { chromium } from "playwright";
const url = process.argv[2] ?? "http://127.0.0.1:4173/", phone = (process.argv[3] ?? "phone") === "phone", mp3 = process.argv[4];
const b = await chromium.launch({ executablePath: process.env.CHROME, args: ["--no-sandbox"] }), errors = []; let bad = 0;
const p = await (await b.newContext(phone ? { viewport: { width: 390, height: 780 }, isMobile: true, hasTouch: true } : { viewport: { width: 1440, height: 900 } })).newPage();
p.setDefaultTimeout(8000); p.on("pageerror", (e) => errors.push(e.message)); p.on("console", (m) => m.type() === "error" && errors.push(m.text()));
const ok = (n, v, x = "") => { if (!v) bad++; console.log((v ? "ok   " : "FAIL ") + n, x); };
await p.addInitScript(() => { const o = BaseAudioContext.prototype.createAnalyser; BaseAudioContext.prototype.createAnalyser = function () { return (window.__an = o.call(this)); }; });
/** loudest and quietest moments of the output, 20 ms at a time */
const levels = (ms) => p.evaluate(async (ms) => { const d = new Float32Array(1024), l = [], t = performance.now(); while (performance.now() - t < ms) { await new Promise((r) => setTimeout(r, 20)); window.__an.getFloatTimeDomainData(d); l.push(Math.sqrt(d.reduce((s, v) => s + v * v, 0) / 1024)); } l.sort((a, b) => a - b); return { quiet: l[Math.floor(l.length * 0.1)], loud: l[Math.floor(l.length * 0.9)] }; }, ms);
const tab = (n) => p.locator(".tabs button").nth(["osc", "filter", "mod", "fx", "psy", "atmos", "preset", "master"].indexOf(n)).click(), page = (n) => p.locator('main > [role="tablist"], main .segments.page').first().locator("button").nth(n).click();
const session = async () => { await p.waitForTimeout(750); return p.evaluate(() => JSON.parse(localStorage.getItem("singular.v1.session")).preset); };
const drag = async (el, points) => { await el.scrollIntoViewIfNeeded(); const r = await el.boundingBox(), at = ([x, y]) => [r.x + r.width * x, r.y + r.height * y]; await p.mouse.move(...at(points[0])); await p.mouse.down(); for (const q of points.slice(1)) await p.mouse.move(...at(q), { steps: 8 }); await p.mouse.up(); };
await p.goto(url); await p.waitForSelector(".tabs");

// a steady sound held by the pattern of a drone, so that every change in level comes from the module under test
await tab("psy"); await p.locator(".activate").click(); ok("Psychedelic Engine on", (await p.locator(".activate").getAttribute("aria-checked")) === "true" && (await p.locator(".app.psy-on").count()) === 1);
await p.getByLabel("Play", { exact: true }).click(); await p.waitForTimeout(1500);
for (const n of ["Acid", "Chaotic"]) { await p.locator(".characters button", { hasText: n }).click(); await p.waitForTimeout(150); const l = await levels(500); ok(`${n} is heard`, l.loud > 0.02 && l.loud < 0.9, l.loud.toFixed(3)); }
let s = await session(); ok("character stored by name", s.params["psy.character"] === "Chaotic" && s.params["psy.on"] === 1);
await p.locator(".activate").click();

await page(1); await p.locator(".activate").click(); await p.getByLabel("time pattern", { exact: true }).selectOption({ label: "Repeat beat" }); s = await session(); ok("time pattern", s.params["warp.t32"] === 24 && s.params["warp.u8"] === undefined, s.params["warp.t32"]);
await p.locator(".tools-pick button", { hasText: "Reverse" }).click(); await drag(p.locator('canvas[aria-label^="Time curve"]'), [[0.26, 0.5], [0.45, 0.5]]); s = await session(); ok("draw a reversal", Math.abs(s.params["warp.u16"] - 16) < 0.01 && Math.abs(s.params["warp.t10"] - 2) < 0.01, `${s.params["warp.t10"]} ${s.params["warp.u16"]}`);
if (phone) await p.locator('main .segments button', { hasText: /^Volume$/ }).click();
await p.getByLabel("volume pattern", { exact: true }).selectOption({ label: "Gate 1/8" }); s = await session(); ok("volume pattern", s.params["warp.v3"] === 0 && s.params["warp.v1"] === undefined);
await p.locator(".tools-pick").last().locator("button", { hasText: "Draw" }).click(); await drag(p.locator('canvas[aria-label^="Volume curve"]'), [[0.01, 0.12], [0.99, 0.9]]); s = await session();
{ const v = Array.from({ length: 32 }, (_, k) => s.params[`warp.v${k + 1}`] ?? 1); ok("draw a freehand curve", v[1] > 0.85 && v[30] < 0.15 && v.every((x, k) => !k || x <= v[k - 1] + 0.01), v.filter((_, k) => k % 6 === 0).join(" ")); }
await p.getByLabel("Pattern name").fill("Test fade"); await p.locator(".mine .soft").first().click(); await p.getByLabel("volume pattern", { exact: true }).selectOption({ label: "Open" }); await p.getByLabel("Saved patterns").selectOption("0"); s = await session(); ok("own pattern saved and recalled", s.params["warp.v31"] < 0.15);
await drag(p.locator(".loop-bar").first(), [[0.99, 0.5], [0.5, 0.5]]); s = await session(); ok("active part of the pattern", s.params["warp.loopend"] === 16, s.params["warp.loopend"]);
await p.locator(".activate").click();

await page(2); await p.locator(".activate").click(); await p.locator(".trigger select").nth(1).selectOption({ index: 0 }); await p.waitForTimeout(5000);
const fired = await p.locator(".recent b").allTextContents(); ok("triggers fire", fired.length >= 2, fired.join(", ")); ok("they follow each other as announced", new Set(fired).size === fired.length); await p.locator(".activate").click();
await p.getByLabel("Stop", { exact: true }).click();

// a recording becomes a wavetable
const N = 44100, tone = Float32Array.from({ length: N }, (_, i) => { const t = i / N; return 0.5 * Math.sin(2 * Math.PI * 110 * t) + 0.35 * t * Math.sin(2 * Math.PI * 550 * t + 1); });
const aiff = () => { const d = Buffer.alloc(54 + N * 2); d.write("FORM"); d.writeUInt32BE(46 + N * 2, 4); d.write("AIFFCOMM", 8); d.writeUInt32BE(18, 16); d.writeInt16BE(1, 20); d.writeUInt32BE(N, 22); d.writeInt16BE(16, 26); d.writeUInt16BE(16383 + 15, 28); d.writeUInt32BE(N * 65536, 30); d.write("SSND", 38); d.writeUInt32BE(8 + N * 2, 42); tone.forEach((v, i) => d.writeInt16BE(Math.round(v * 32000), 54 + i * 2)); return d; };
const wav = () => { const d = Buffer.alloc(44 + N * 2); d.write("RIFF"); d.writeUInt32LE(36 + N * 2, 4); d.write("WAVEfmt ", 8); d.writeUInt32LE(16, 16); d.writeUInt16LE(1, 20); d.writeUInt16LE(1, 22); d.writeUInt32LE(N, 24); d.writeUInt32LE(N * 2, 28); d.writeUInt16LE(2, 32); d.writeUInt16LE(16, 34); d.write("data", 36); d.writeUInt32LE(N * 2, 40); tone.forEach((v, i) => d.writeInt16LE(Math.round(v * 32000), 44 + i * 2)); return d; };
await tab("osc"); const pod = p.locator(".pod.osc").first(), payload = await p.evaluateHandle((b64) => { const t = new DataTransfer(), s = atob(b64); t.items.add(new File([Uint8Array.from(s, (c) => c.charCodeAt(0))], "voice.wav", { type: "audio/wav" })); return t; }, wav().toString("base64"));
await pod.dispatchEvent("dragenter", { dataTransfer: payload }); ok("the oscillator announces the drop", await p.locator(".drop-hint").isVisible()); await pod.dispatchEvent("drop", { dataTransfer: payload });
await p.waitForSelector(".sample", { timeout: 8000 }); const root = await p.locator(".wt-cut .hint").first().textContent(); ok("dropped WAV analysed", /110\.\d Hz \(A2\)|109\.9 Hz/.test(root), root); ok("no hint left behind", (await p.locator(".drop-hint").count()) === 0);
const frames = async () => +(await p.locator(".strip-frames").getAttribute("aria-valuemax")); ok("32 frames extracted", (await frames()) === 32);
const table = async () => { const t = (await session()).userTables.find(Boolean), raw = Buffer.from(t.data, "base64"), a = new Int16Array(raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length)), h = (f, k) => { let r = 0, i = 0; for (let n = 0; n < 1024; n++) { const v = a[f * 1024 + n] / 32767; r += v * Math.cos((2 * Math.PI * k * n) / 1024); i += v * Math.sin((2 * Math.PI * k * n) / 1024); } return Math.hypot(r, i) / 512; }; return { ...t, h }; };
{ const t = await table(), r = (f) => t.h(f, 5) / t.h(f, 1), other = t.h(16, 3) / t.h(16, 1); ok("frames follow the recording", r(2) < 0.12 && Math.abs(r(16) - 0.36) < 0.05 && r(31) > 0.6 && other < 0.03, `5th harmonic ${r(2).toFixed(2)} ${r(16).toFixed(2)} ${r(31).toFixed(2)}, stray ${other.toFixed(3)}`); }
await p.locator('.slide input').first().fill("50"); ok("number of frames", (await frames()) === 50); await p.locator(".wt button", { hasText: "Slices" }).click(); ok("slices", (await frames()) === 50);
await p.locator(".wt button", { hasText: "Manual" }).click(); await p.locator(".wt button", { hasText: "Cycles" }).click(); await p.locator('.slide input').first().fill("2"); await p.locator(".wt button", { hasText: "Manual" }).click(); await drag(p.locator(".sample"), [[0.4, 0.3], [0.5, 0.3]]); ok("manual frame added and moved", (await frames()) === 3);
await p.locator(".wt button", { hasText: "Whole table" }).click(); ok("whole-table levels stored", (await session()).userTables.find(Boolean).keepLevels === true);
await p.locator(".strip-frames").focus(); await p.keyboard.press("ArrowLeft"); await p.keyboard.press("ArrowLeft"); const head = await p.locator(".part h3", { hasText: /^Frame \d+/ }).textContent(); ok("frame chosen", head.startsWith("Frame 1 of"), head);
await drag(p.locator(".harm"), [[(8 + 0.5) / 64, 0.02], [(8 + 0.6) / 64, 0.02]]); { const t = await table(); ok("harmonic drawn", t.h(0, 9) > 0.3, t.h(0, 9).toFixed(2)); }
await p.locator(".scan select").selectOption({ label: "LFO 1" }); s = await session(); ok("scan with an LFO", s.mods.some((m) => m.dst === "osc1.position" && m.src === "lfo1"));
await p.locator(".wt input[type=file]").first().setInputFiles({ name: "old mac.aiff", mimeType: "audio/aiff", buffer: aiff() }); await p.waitForFunction(() => document.querySelector(".wt-name").value === "old mac", null, { timeout: 8000 }); ok("AIFF read", /1(09|10)\.\d Hz/.test(await p.locator(".wt-cut .hint").first().textContent()));
if (mp3) { await p.locator(".wt input[type=file]").first().setInputFiles(mp3); await p.waitForFunction(() => document.querySelector(".wt-name").value !== "old mac", null, { timeout: 8000 }); ok("MP3 read", (await frames()) > 1, await p.locator(".wt-cut .hint").first().textContent()); }
await p.locator(".wt input[type=file]").first().setInputFiles({ name: "notes.wav", mimeType: "audio/wav", buffer: Buffer.from("not a sound") }); await p.waitForFunction(() => /could not be read/.test(document.querySelector(".wt-status").textContent)); ok("unreadable file explained", true);
await p.locator(".wt-bar .soft").first().click(); const l = await levels(700); ok("Listen plays the table", l.loud > 0.01, l.loud.toFixed(3)); if (phone) ok("no sideways scrolling", await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth && document.querySelector(".sheet").scrollWidth <= innerWidth));
ok("no error", !errors.length, errors.slice(0, 3).join(" | ")); await b.close(); console.log(bad ? `${bad} failures` : "all good"); process.exit(bad ? 1 : 0);
