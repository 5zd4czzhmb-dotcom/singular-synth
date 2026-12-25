// Light in the branches of the skull, measured on the screen itself: node tests/branches.mjs [url]
import { chromium } from "playwright";
const url = process.argv[2] ?? "http://127.0.0.1:4173/", b = await chromium.launch({ executablePath: process.env.CHROME, args: ["--no-sandbox", "--enable-unsafe-swiftshader"] });
let bad = 0; const ok = (n, v, x = "") => { if (!v) bad++; console.log((v ? "ok   " : "FAIL ") + n, x); }, errors = [];
const lab = await (await b.newContext()).newPage(); await lab.goto("about:blank");                          // compares pictures
/** ui: animation settings, as the settings sheet keeps them */
const open = async (ui, phone) => {
  const c = await b.newContext(phone ? { viewport: { width: 390, height: 780 }, deviceScaleFactor: 2, isMobile: true, hasTouch: true } : { viewport: { width: 1440, height: 900 } });
  await c.addInitScript((ui) => { if (!sessionStorage.seen) { sessionStorage.seen = "1"; localStorage.setItem("singular.v1.ui", JSON.stringify({ compact: false, alive: ui })); } }, ui);
  const p = await c.newPage(); p.on("pageerror", (e) => errors.push(e.message)); await p.goto(url); await p.waitForSelector(".tabs"); await p.waitForTimeout(500);
  const o = { p, box: phone ? { x: 12, y: 108, width: 366, height: 104 } : { x: 340, y: 0, width: 750, height: 111 }, shot: async () => (await p.screenshot({ clip: o.box })).toString("base64"),
    state: () => p.locator(".flow").evaluate((e) => ({ waves: +e.dataset.waves, gain: +e.dataset.gain, off: e.dataset.off })), jaw: () => p.locator(".jaw").evaluate((e) => +e.dataset.open || 0),
    key: (n) => p.locator(`[data-note="${n}"]`), up: (n) => (async () => { for (let i = 0; i < n; i++) await p.locator("footer").getByLabel("Octave up").click(); })() };
  o.rest = await o.shot(); await p.mouse.move(5, 895); await o.key(phone ? 40 : 40).click({ position: { x: 5, y: phone ? 100 : 84 } }); await p.waitForTimeout(3200); return o;
};
/** what changed between two pictures: how much in five zones from the skull to the sides, mean colour of the change, over the face, brightest new white */
const diff = (a, c) => lab.evaluate(async ([a, c]) => {
  const get = async (s) => { const i = new Image(); i.src = "data:image/png;base64," + s; await i.decode(); const k = document.createElement("canvas"); k.width = i.width; k.height = i.height; const x = k.getContext("2d"); x.drawImage(i, 0, 0); return x.getImageData(0, 0, k.width, k.height); };
  const A = await get(a), B = await get(c), W = A.width, H = A.height, zones = [0, 0, 0, 0, 0], col = [0, 0, 0]; let face = 0, white = 0, total = 0, area = 0;
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) { const i = (y * W + x) * 4, d = [0, 1, 2].map((k) => B.data[i + k] - A.data[i + k]), m = Math.max(...d.map(Math.abs)), r = Math.abs(x / W - 0.5) * 2, on = Math.abs(x / W - 0.5) * W < 0.13 * H * 2 && y > H * 0.25; if (on) area++;
    if (m < 5) continue; total += m; zones[Math.min(4, Math.floor(r * 5))] += m; for (let k = 0; k < 3; k++) col[k] += Math.max(0, d[k]); if (on) face += m; if (Math.min(B.data[i], B.data[i + 1], B.data[i + 2]) > 235 && Math.min(A.data[i], A.data[i + 1], A.data[i + 2]) < 225) white++; }
  return { total, zones, col, face, white, skin: face / area };   // skin: mean change over the face, in levels out of 255
}, [a, c]);
const only = { on: true, skull: false, piano: true };                                                          // the light alone, without the jaw and the eyes
const parts = {
  async travel() {
    const o = await open(only), { p } = o; console.log("     cost of the light:", await p.locator(".flow").getAttribute("data-cost")); const back = await diff(o.rest, await o.shot()); ok("silent: the picture is the original, pixel for pixel", back.total === 0 && !(await o.state()).off, back.total);
    await p.keyboard.down("a"); const seen = []; for (let i = 0; i < 5; i++) { await p.waitForTimeout(260); seen.push(await diff(o.rest, await o.shot())); }
    const far = seen.map((s) => s.zones[3] + s.zones[4]), near = seen.map((s) => s.zones[0] + s.zones[1]); ok("the light leaves the skull and reaches the sides later", near[0] > 200 && far[0] < near[0] * 0.5 && Math.max(...far.slice(2)) > far[0] * 3, `near ${near} | sides ${far}`);
    ok("the face stays as it is, nothing turns white", seen.every((s) => s.skin < 0.5 && s.white < 12), seen.map((s) => `${s.skin.toFixed(2)}/${s.white}`).join());
    await p.keyboard.up("a"); const g = []; for (let i = 0; i < 10; i++) { g.push((await o.state()).gain); await p.waitForTimeout(150); } ok("it fades little by little", g.every((v, i) => !i || v <= g[i - 1] + 0.01) && g[1] > g[0] * 0.35 && g.at(-1) < g[0] * 0.15, g.join());
    await p.waitForTimeout(2500); ok("then the original again", (await diff(o.rest, await o.shot())).total === 0);
  },
  async notes() {
    const o = await open(only), { p } = o, dip = async (n, y) => { const k = await o.key(n).boundingBox(); await p.mouse.move(k.x + 4, k.y + k.height * y); await p.mouse.down(); await p.waitForTimeout(900); const d = await diff(o.rest, await o.shot()), g = (await o.state()).gain; await p.mouse.up(); await p.waitForTimeout(3300); return { ...d, g }; };
    const soft = await dip(48, 0.7), hard = await dip(48, 0.97); ok("a harder note shines more", hard.g > soft.g * 1.02, `${soft.g} ${hard.g}`);
    const low = await dip(24, 0.95), high = await dip(84, 0.95), warm = (d) => d.col[0] / (d.col[1] + 1), blue = (d) => d.col[2] / (d.col[1] + 1); ok("low notes green and turquoise, high ones violet and magenta", warm(high) > warm(low) * 2 && blue(high) > blue(low), `red/green ${warm(low).toFixed(2)} ${warm(high).toFixed(2)}, blue/green ${blue(low).toFixed(2)} ${blue(high).toFixed(2)}`);
    for (const k of "adgk") { await p.keyboard.down(k); await p.waitForTimeout(200); } const four = await o.state(); ok("four notes, four waves", four.waves >= 4, four.waves); for (const k of "adgk") await p.keyboard.up(k);
    await p.waitForTimeout(2500); let most = 0; await p.locator(".transport").click(); for (let i = 0; i < 25; i++) { most = Math.max(most, (await o.state()).waves); await p.waitForTimeout(100); } await p.locator(".transport").click(); ok("the sequencer sets waves off, never too many", most >= 1 && most <= 10, most);
  },
  async release() {
    const o = await open(only), { p } = o, long = async (v) => { await p.evaluate((v) => 0, v); await p.locator(".tabs button").nth(2).click(); await p.locator("main .knob", { has: p.locator(".knob-name", { hasText: /^Release$/ }) }).first().locator(".value").click(); await p.keyboard.type(v); await p.keyboard.press("Enter"); await p.keyboard.down("a"); await p.waitForTimeout(700); await p.keyboard.up("a"); const t = Date.now(); while ((await o.state()).gain > 0.05 && Date.now() - t < 9000) await p.waitForTimeout(40); const ms = Date.now() - t; await p.waitForTimeout(1500); return ms; };
    const a = await long("0.05"), c = await long("3"); ok("the light lasts as long as the release of the sound", c > a * 1.6, `${a} ms and ${c} ms`);
  },
  async settings() {
    const o = await open({ on: true, skull: true, piano: true, colours: false }), { p } = o; await p.keyboard.down("a"); await p.waitForTimeout(700); const j = await o.jaw(), s = await o.state(); await p.keyboard.up("a"); ok("colours off: light and jaw still move", j > 3 && s.gain > 0.1, `${j} px, ${s.gain}`);
    await p.waitForTimeout(1500); await p.getByLabel("Settings").first().click(); await p.locator(".animation summary").click(); await p.locator(".animation .toggle", { hasText: "Branch Animation" }).click(); await p.getByLabel("Close").click(); await p.keyboard.down("a"); await p.waitForTimeout(700); ok("branches off: the jaw goes on", (await o.jaw()) > 3 && (await o.state()).waves === 0); await p.keyboard.up("a");
    await p.context().close();
    const g = await open({ ...only, colours: false }); await g.p.locator("footer").getByLabel("Octave up").click(); await g.p.locator("footer").getByLabel("Octave up").click(); await g.p.keyboard.down("k"); await g.p.waitForTimeout(800); const d = await diff(g.rest, await g.shot()); ok("colours off: only the green of the picture", d.total > 200 && d.col[1] > d.col[2] && d.col[1] > d.col[0] * 3, d.col.join());
  },
  async phone() {
    const o = await open(only, true), { p } = o; await p.keyboard.down("a"); await p.waitForTimeout(700); const d = await diff(o.rest, await o.shot()); ok("phone: light in the branches, not on the face", d.total > 1000 && d.face < d.total * 0.05, `${d.total}, face ${d.face}`); await p.keyboard.up("a"); await p.waitForTimeout(3500); ok("phone: back to the original", (await diff(o.rest, await o.shot())).total < 50);
  },
};
// one page at a time: without a graphics card, several would slow each other down and the times measured would mean nothing
for (const [n, f] of Object.entries(parts).filter(([n]) => !process.argv[3] || n === process.argv[3])) { await f().catch((e) => ok(n, false, e.message.slice(0, 300))); for (const c of b.contexts()) if (c !== lab.context()) await c.close(); }
ok("no error", errors.length === 0, errors.join(" | ")); await b.close(); console.log(bad ? `${bad} failed` : "all good"); process.exit(bad ? 1 : 0);
