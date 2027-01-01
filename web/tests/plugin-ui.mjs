// The interface as it runs inside the plugin, with a stand-in for the JUCE side: node tests/plugin-ui.mjs [url]
import { chromium } from "playwright";
import fs from "node:fs";
const url = process.argv[2] ?? "http://127.0.0.1:4173/", factory = JSON.parse(fs.readFileSync(new URL("../../presets/factory.json", import.meta.url)));
const b = await chromium.launch({ executablePath: process.env.CHROME, args: ["--no-sandbox"] }), p = await (await b.newContext({ viewport: { width: 1240, height: 800 } })).newPage();
let bad = 0; const ok = (n, v, x = "") => { if (!v) bad++; console.log((v ? "ok   " : "FAIL ") + n, x); }, errors = []; p.on("pageerror", (e) => errors.push(e.message));
await p.addInitScript((preset) => {
  window.__midi = 0; navigator.requestMIDIAccess = () => { window.__midi++; return Promise.reject(new Error("no")); };
  const l = {}; window.__sent = []; window.__host = (n, m) => (l[n] ?? []).forEach((f) => f(m));
  window.__JUCE__ = { backend: { addEventListener: (n, f) => (l[n] ??= []).push(f), emitEvent: (n, m) => { window.__sent.push(m); if (m.t === "ready") setTimeout(() => window.__host("host", { t: "init", state: Array(791).fill(0).map((_, i) => window.__def?.[i] ?? 0), preset, dirty: false, store: { favourites: '["Forest Bass/Moss Roller"]' }, standalone: false }), 20); } } };
}, factory[0]);
await p.goto(url); await p.waitForSelector(".tabs");
const sent = (t) => p.evaluate((t) => window.__sent.filter((m) => m.t === t), t);
ok("état demandé au plugin", (await sent("ready")).length === 1); ok("nom du preset reçu", (await p.locator(".preset-name b").textContent()) === factory[0].name);
await p.getByLabel("Next preset").click(); await p.waitForTimeout(100); const load = await sent("load"); ok("preset envoyé en entier", load.length === 1 && load[0].state.length === 799 && load[0].state.every(Number.isFinite)); ok("nom envoyé", (await sent("info")).at(-1)?.name === factory[1].name);
const dial = await p.locator("main .knob .dial").first().boundingBox(); await p.mouse.move(dial.x + 30, dial.y + 30); await p.mouse.down(); await p.mouse.move(dial.x + 30, dial.y + 70, { steps: 5 }); const mid = (await sent("end")).length; await p.mouse.up(); await p.waitForTimeout(50);
ok("réglage envoyé pendant le geste", (await sent("p")).length >= 3); ok("fin de geste envoyée une fois", (await sent("end")).length === mid + 1);
const v0 = await p.locator("main .knob .value").first().textContent(); await p.evaluate(() => { const m = window.__sent.filter((x) => x.t === "p").at(-1); window.__host("host", { t: "changes", list: [m.i, 0.9] }); }); ok("automation du DAW affichée", (await p.locator("main .knob .value").first().textContent()) !== v0, await p.locator("main .knob .value").first().textContent());
await p.evaluate(() => { const f = new Float32Array(791 + 27 + 24 + 128 + 17), s = new Int16Array(4096).map((_, i) => 12000 * Math.sin(i * 0.05)), e = (a) => { let t = ""; for (const x of new Uint8Array(a.buffer)) t += String.fromCharCode(x); return btoa(t); }; f[791 + 27] = 0.5; f[791 + 28] = 0.5; window.__host("snap", { f: e(f), s: e(s), sr: 48000, bpm: 151.5, play: true, local: false }); });
await p.waitForTimeout(150); ok("tempo du projet", (await p.locator(".tempo input").inputValue()) === "151.5" && (await p.locator(".tempo button").count()) === 0);
const k = await p.locator('[data-note="43"]').boundingBox(); await p.mouse.click(k.x + 5, k.y + k.height - 6); ok("clavier", (await sent("on")).length === 1 && (await sent("off")).length === 1);
await p.locator(".tabs button").nth(6).click(); await p.getByText("Export", { exact: true }).click(); ok("export par le plugin", JSON.parse((await sent("export"))[0].text).format === "singular-preset"); await p.locator(".star").first().click(); ok("favoris gardés par le plugin", JSON.parse((await sent("store")).at(-1).v).length === 2);
ok("aucune demande MIDI dans le plugin", (await p.evaluate(() => window.__midi)) === 0);
ok("sources sur une ligne", (await p.locator(".dock .sources").boundingBox()).height < 60);
{ const see = async (m) => { await p.evaluate((q) => window.__host("host", { t: "update", version: "9.9.9", ...q }), m); await p.waitForTimeout(60); return (await p.locator(".update").count()) ? p.locator(".update").innerText() : ""; }; // the update notice, on Windows then on a Mac
  ok("mise à jour annoncée", /9\.9\.9 is available/.test(await see({ state: "available" }))); await p.locator(".update .primary").click(); ok("demandée d'un clic", (await sent("update")).at(-1)?.what === "install"); ok("suivie", /42%/.test(await see({ state: "downloading", progress: 0.42, message: "" })) && /password/.test(await see({ state: "downloading", progress: 1, message: "Your password" })));
  ok("installée", /Installer started/.test(await see({ state: "ready", message: "" })) && /9\.9\.9 is installed[^]*open it again/.test(await see({ state: "ready", message: "open it again" }))); await see({ state: "idle" }); }
ok("aucune erreur", !errors.length, errors.join(" | ")); await p.locator(".tabs button").first().click(); await p.waitForTimeout(200); await p.screenshot({ path: "/tmp/plugin-ui.png" }); await b.close(); process.exit(bad ? 1 : 0);
