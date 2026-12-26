// The web version in a real browser: real clicks, and the sound the engine makes. Usage: node tests.mjs <index.html or address> <desk|phone> [folder for pictures]
// Environment: PLAYWRIGHT (path of its index.js), CHROME (path of the browser).
import { pathToFileURL } from "node:url";
const { chromium } = (await import(pathToFileURL(process.env.PLAYWRIGHT))).default;
const browser = await chromium.launch({ executablePath: process.env.CHROME, args: ["--autoplay-policy=user-gesture-required", "--no-sandbox"] }), url = process.argv[2].startsWith("http") ? process.argv[2] : pathToFileURL(process.argv[2]).href, shots = process.argv[4]; let failures = 0;
const check = (ok, what) => { if (!ok) failures++; console.log(ok ? "ok  " : "FAIL", what); };
for (const [name, size, phone] of [["desk", { width: 1344, height: 756 }, false], ["phone", { width: 390, height: 844 }, true]].filter(([n]) => n === process.argv[3])) {
  const p = await browser.newPage({ viewport: size, hasTouch: phone, deviceScaleFactor: phone ? 2 : 1 }), errors = []; p.on("pageerror", (e) => errors.push(e.message)); p.on("console", (m) => m.type() === "error" && !/worklet module script: blob/.test(m.text()) && errors.push(m.text()));
  await p.goto(url); await p.waitForTimeout(500); const state = () => p.evaluate(() => [...kickBass.state]), press = (s) => phone ? p.locator(s).tap() : p.locator(s).click(), loud = () => p.evaluate(() => Math.max(...kickBass.meters));
  await press("#styles button:nth-child(4)"); const dark = await state(); await press("#styles button:nth-child(5)"); const tech = await state(); check(dark.join() !== tech.join() && await p.locator("#kickName").innerText() === "Laser Tap" && await p.locator("#bpm").inputValue() === "185", `${name}: a style loads its kick, bass and tempo`);
  await press("#main [data-pick=kick][data-by='1']"); const mixed = await state(); check(await p.locator("#kickName").innerText() === "Bone Breaker" && await p.locator("#bassName").innerText() === "Scalpel" && mixed.slice(16).join() === tech.slice(16).join(), `${name}: a kick can be combined with any bass`);
  await press("#undo"); check((await state()).join() === tech.join() && await p.locator("#kickName").innerText() === "Laser Tap", `${name}: Undo brings the sound before back`);
  await press("#main [data-pick=pair][data-by='-1']"); check(await p.locator("#kickName").innerText() === "Cellar Door" && await p.locator("#bassName").innerText() === "Black Throat", `${name}: the pair arrows change both`);
  await press("#play"); await p.waitForTimeout(900); const a = await p.evaluate(() => kickBass.position); check(await loud() > .1 && a > 0, `${name}: Play makes sound, level ${(await loud()).toFixed(2)}, ${await p.evaluate(() => kickBass.audio)}`); if (shots) await p.screenshot({ path: `${shots}/${name}-main.png`, fullPage: true });
  await press("#play"); await p.waitForTimeout(1200); check(await loud() < .01 && await p.evaluate(() => kickBass.position) === -1, `${name}: Stop is silent`);
  await press("#main [data-hit=bass]"); await p.waitForTimeout(60); check(await loud() > .05, `${name}: Listen plays the bass`);
  for (const page of ["main", "kick", "bass"]) {
    await press(`nav [data-page=${page}]`); await p.waitForTimeout(250); const wrong = [];
    for (const k of await p.locator(`#${page} .knob`).all()) {
      const before = await state(), label = await k.getAttribute("aria-label"); await k.scrollIntoViewIfNeeded(); const b = await k.boundingBox(), up = Number(await k.getAttribute("aria-valuenow")) < 50; await p.mouse.move(b.x + b.width / 2, b.y + 25); await p.mouse.down(); await p.mouse.move(b.x + b.width / 2, b.y + 25 + (up ? -45 : 45), { steps: 4 }); await p.mouse.up();
      const after = await state(), moved = after.filter((v, i) => v !== before[i]).length; if (moved !== 1) wrong.push(`${label}: ${moved}`);
    }
    check(!wrong.length, `${name}: every knob of ${page} moves one value ${wrong}`); if (shots) await p.screenshot({ path: `${shots}/${name}-${page}.png`, fullPage: true });
  }
  const over = await p.evaluate(async () => { const bad = []; for (const id of ["main", "kick", "bass"]) { document.querySelector(`nav [data-page=${id}]`).click(); await new Promise((r) => setTimeout(r, 60)); for (const e of document.querySelectorAll("header *, .page.on button, .page.on .knob, .page.on .panel, .page.on b, .page.on span")) { const r = e.getBoundingClientRect(); if (r.width && (r.right > innerWidth + 1 || r.left < -1 || (!document.body.classList.contains("phone") && r.bottom > innerHeight + 1))) bad.push(`${id} ${e.className || e.id || e.textContent}`); const q = e.closest(".panel")?.getBoundingClientRect(); if (q && r.width && (r.right > q.right + 1 || r.bottom > q.bottom + 1)) bad.push(`${id} outside its panel: ${e.className || e.id || e.textContent}`); } } return bad; });
  check(!over.length, `${name}: nothing leaves the window ${over.slice(0, 5)}`); check(!errors.length, `${name}: no error ${errors}`); await p.close();
}
await browser.close(); console.log(failures ? `${failures} failure(s)` : "all good"); process.exit(failures ? 1 : 0);
