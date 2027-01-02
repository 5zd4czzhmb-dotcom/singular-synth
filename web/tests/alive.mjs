// The skull and the piano follow the sound: node tests/alive.mjs [url]
import { chromium } from "playwright";
const url = process.argv[2] ?? "http://127.0.0.1:4173/", b = await chromium.launch({ executablePath: process.env.CHROME, args: ["--no-sandbox"] });
let bad = 0; const ok = (n, v, x = "") => { if (!v) bad++; console.log((v ? "ok   " : "FAIL ") + n, x); };
const c = await b.newContext({ viewport: { width: 1440, height: 900 } }), p = await c.newPage(), errors = []; p.on("pageerror", (e) => errors.push(e.message));
await p.goto(url); await p.waitForSelector(".tabs"); await p.waitForTimeout(400);
const jaw = () => p.locator(".jaw").evaluate((e) => +e.dataset.open || 0), ink = (sel) => p.locator(sel).evaluate((e) => { const d = e.getContext("2d").getImageData(0, 0, e.width, e.height).data; let n = 0; for (let i = 3; i < d.length; i += 4) if (d[i] > 8) n++; return n; });
const light = (note) => p.evaluate((note) => { const k = document.querySelector(`[data-note="${note}"]`), e = document.querySelector(".key-lights"), r = e.width / e.clientWidth, d = e.getContext("2d").getImageData(Math.round((k.offsetLeft + k.offsetWidth * 0.5) * r), Math.round(k.offsetHeight * 0.85 * r), 1, 1).data; return [...d]; }, note);
const slide = (name, v) => p.locator(".animation .slide", { hasText: name }).locator("input").evaluate((e, v) => { Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, "value").set.call(e, v); e.dispatchEvent(new Event("input", { bubbles: true })); }, String(v));
const trace = async (key, hold, after) => { const t = []; await p.keyboard.down(key); const t0 = Date.now(); while (Date.now() - t0 < hold) { t.push(await jaw()); await p.waitForTimeout(25); } await p.keyboard.up(key); const t1 = Date.now(); while (Date.now() - t1 < after) { t.push(await jaw()); await p.waitForTimeout(25); } return t; };

ok("at rest nothing is drawn over the picture", (await jaw()) === 0 && (await ink(".jaw")) === 0 && (await ink(".key-lights")) === 0);
await p.locator('[data-note="40"]').click({ position: { x: 5, y: 80 } }); await p.waitForTimeout(5000);   // starts the sound engine
// one opening for a note, three seconds long even if the note is held longer, and no movement of the teeth in between
const one = await trace("a", 5200, 300), top = Math.max(...one), shut = one.slice(-8), up = one.findIndex((v) => v > top * 0.97), down = one.findLastIndex((v) => v > top * 0.97); ok("a note opens the mouth, three seconds later it is shut although the note goes on", top > 4 && shut.every((v) => v === 0), `${top} px, then ${shut.at(-1)}`);
ok("it does not move while it is open", Math.min(...one.slice(up, down)) > top * 0.96 && down - up > 12, `${Math.min(...one.slice(up, down))} to ${top}, readings ${up} to ${down} of ${one.length}`);
const moves = (t) => { let n = 0, way = 0, edge = t[0]; for (const v of t) { if (Math.abs(v - edge) > 1.5) { const d = Math.sign(v - edge); if (d !== way) n++; way = d; edge = v; } else if (way && (v - edge) * way > 0) edge = v; } return n; };
await p.waitForTimeout(500); const taps = []; for (let i = 0; i < 12; i++) taps.push(...(await trace("adg"[i % 3], 90, 130))); await p.waitForTimeout(4500); ok("quick notes do not make the teeth chatter", moves(taps) <= 3, `${moves(taps)} movements for 12 notes`);
// read inside the page, at every picture, for the time of one picture at 60 a second: a test machine without a graphics card skips some
const steps = p.evaluate(() => new Promise((done) => { const j = document.querySelector(".jaw"), t0 = performance.now(); let last = +j.dataset.open || 0, big = 0, n = 0, before = t0; const f = (t) => { const v = +j.dataset.open || 0; big = Math.max(big, Math.abs(v - last) / Math.max(1, (t - before) / 16.7)); last = v; before = t; n++; if (t - t0 < 1500) requestAnimationFrame(f); else done([big, n]); }; requestAnimationFrame(f); }));
await trace("a", 700, 1100); const [big, pictures] = await steps; ok("no jump between two pictures", big > 0 && big <= 5.9 && pictures > 30, `${big.toFixed(2)} px per picture at most, ${pictures} pictures`);

// the eyes: open for a short note, a slit while one is held, open again afterwards; the setting turns it off
const squint = () => p.locator(".squint").evaluate((e) => +e.dataset.squint || 0), stare = async (ms) => { await p.keyboard.down("a"); await p.waitForTimeout(ms); const v = await squint(); await p.keyboard.up("a"); await p.waitForTimeout(3200); return [v, await squint(), await ink(".squint")]; };
const tap = await stare(180), long = await stare(2000); ok("a held note narrows the eyes, a short one does not", tap[0] < 0.1 && long[0] > 0.8, `${tap} | ${long}`); ok("they open again and nothing is left over the picture", long[1] === 0 && long[2] === 0);
// three seconds at most, even if the note goes on; the drawing on the forehead lives only while the eyes are narrow
await p.keyboard.down("a"); await p.waitForTimeout(1900); const brow = [await ink(".brow"), await p.locator(".brow").evaluate((e) => e.toDataURL())]; await p.waitForTimeout(300); const turned = (await p.locator(".brow").evaluate((e) => e.toDataURL())) !== brow[1]; await p.waitForTimeout(3600); const after = [await squint(), await ink(".brow"), await ink(".squint")]; await p.keyboard.up("a"); await p.waitForTimeout(900);
ok("the drawing on the forehead moves while the eyes are narrow", brow[0] > 0 && turned, String(brow[0])); ok("after three seconds the eyes are open although the note is still held", after.every((v) => v < 0.03), String(after));

// three notes: three separate lights, their neighbours stay darker, all go out
for (const k of "adg") await p.keyboard.down(k); await p.waitForTimeout(500); const on = [await light(36), await light(40), await light(43)], off = await light(48);
ok("each key shines by itself", on.every((x) => x[3] > 90) && off[3] < 20, JSON.stringify([...on, off])); ok("notes have their own colour", new Set(on.map((x) => x.slice(0, 3).join())).size === 3);
await p.keyboard.up("d"); await p.waitForTimeout(900); const left = [await light(36), await light(40), await light(43)]; ok("a released key fades, the others stay", left[0][3] > 60 && left[1][3] < left[0][3] / 2 && left[2][3] > 60, left.map((x) => x[3]).join());
for (const k of "ag") await p.keyboard.up(k); await p.waitForTimeout(4500); ok("everything goes dark again", (await ink(".key-lights")) === 0 && (await ink(".jaw")) === 0);

// notes the page did not send itself (pattern, host, MIDI) light the piano too
await p.getByLabel("Init", { exact: true }).or(p.locator(".preset-bar button", { hasText: "INIT" })).first().click(); await p.waitForTimeout(2500); await p.locator(".transport").click(); let seen = 0; for (let i = 0; i < 40; i++) { seen = Math.max(seen, await ink(".key-lights")); await p.waitForTimeout(40); } ok("the sequencer lights the keys", seen > 100, seen); await p.locator(".transport").click(); await p.waitForTimeout(1500);

// pictures per second and time spent drawing with a chord held
for (const k of "adgk") await p.keyboard.down(k); const cd = await c.newCDPSession(p); await cd.send("Performance.enable"); const m = async () => Object.fromEntries((await cd.send("Performance.getMetrics")).metrics.map((x) => [x.name, x.value])); const m0 = await m(), n = await p.evaluate(() => new Promise((r) => { let n = 0; const t = performance.now(), f = () => { n++; performance.now() - t < 2000 ? requestAnimationFrame(f) : r(n / 2); }; f(); })), m1 = await m();
console.log(`     ${n.toFixed(0)} pictures per second, script ${(((m1.ScriptDuration - m0.ScriptDuration) / (m1.Timestamp - m0.Timestamp)) * 100).toFixed(1)} % of one core for the whole page`); for (const k of "adgk") await p.keyboard.up(k); await p.waitForTimeout(1200);

// settings: every effect by itself, kept after a reload
await p.getByLabel("Settings").first().click(); await p.locator(".animation summary").click(); await p.locator(".animation .toggle", { hasText: "Skull" }).click(); await slide("Piano Glow", 0.9); ok("the squint has its setting", (await p.locator(".animation .slide", { hasText: "Eye Squint" }).count()) === 1); await p.getByLabel("Close").click(); await p.waitForTimeout(1500);
const still = await trace("a", 500, 100); ok("skull off, piano on", Math.max(...still) === 0 && (await p.locator(".key-lights").count()) === 1); await p.waitForTimeout(1000);
await p.reload(); await p.waitForSelector(".tabs"); await p.getByLabel("Settings").first().click(); await p.locator(".animation summary").click(); ok("choices are kept", (await p.locator(".animation .toggle", { hasText: "Skull" }).getAttribute("aria-checked")) === "false" && (await p.locator(".animation .slide", { hasText: "Piano Glow" }).locator("output").textContent()) === "90%");
await p.locator(".animation .toggle").first().click(); await p.getByLabel("Close").click(); ok("all off: the old look", (await p.locator(".key-lights").count()) === 0 && (await p.locator(".keys.lit").count()) === 0);
ok("no error", errors.length === 0, errors.join(" | ")); await b.close(); console.log(bad ? `${bad} failed` : "all good"); process.exit(bad ? 1 : 0);
