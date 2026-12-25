// Phone layout on common Android and iPhone screens: node tests/phones.mjs [url] [folder for pictures].
import { chromium } from "playwright";
const url = process.argv[2] ?? "http://127.0.0.1:4173/", out = process.argv[3], android = "Mozilla/5.0 (Linux; Android 15; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/142.0.0.0 Mobile Safari/537.36", ios = "Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1";
// visible page, browser bars deducted
const screens = [["small-android", 360, 592, 2, android], ["galaxy", 360, 660, 3, android], ["pixel", 412, 780, 2.6, android], ["large-android", 448, 860, 3, android], ["android-installed", 412, 891, 2.6, android], ["android-landscape", 823, 330, 2.6, android], ["iphone", 390, 664, 3, ios]];
const b = await chromium.launch({ executablePath: process.env.CHROME, args: ["--no-sandbox"] }); let bad = 0;
await Promise.all(screens.map(async ([name, width, height, deviceScaleFactor, userAgent]) => {
  const fails = [], p = await (await b.newContext({ viewport: { width, height }, deviceScaleFactor, userAgent, isMobile: true, hasTouch: true })).newPage(); p.setDefaultTimeout(8000); p.on("pageerror", (e) => fails.push(e.message));
  await p.goto(url); await p.waitForSelector(".tabs");
  const check = async (where) => {
    fails.push(...(await p.evaluate(() => {
      const r = [], main = document.querySelector("main"), box = (e) => e.getBoundingClientRect();
      if (document.documentElement.scrollWidth > innerWidth || main.scrollWidth > main.clientWidth + 1) r.push(`wider than the screen: ${main.scrollWidth} in ${main.clientWidth}`);
      if (box(main).height < 100) r.push(`only ${Math.round(box(main).height)} px left for the controls`);
      if (Math.abs(box(document.querySelector(".tabs")).bottom - innerHeight) > 1) r.push("navigation does not reach the bottom"); { const q = box([...document.querySelectorAll(".tabs button")].at(-1)); if (q.bottom > innerHeight + 1 || q.right > innerWidth + 1) r.push("navigation cut"); }
      for (const e of document.querySelectorAll(".top button, .dock button, .dock-tabs button")) { const q = box(e); if (q.width && (q.right > innerWidth + 0.5 || q.left < -0.5)) r.push(`off the screen: ${e.getAttribute("aria-label") ?? e.textContent}`); }
      for (const e of document.querySelectorAll("main button, main select, .tabs button, .dock button")) { const q = box(e); if (!q.width || e.closest(".tags, .cells, .frames, .value, .knob, .black")) continue; if (q.height < 28 || q.width < 24) r.push(`hard to touch: ${e.getAttribute("aria-label") ?? e.textContent} ${Math.round(q.width)}x${Math.round(q.height)}`); }
      return [...new Set(r)];
    })).map((x) => `${where}: ${x}`)); if (out) await p.screenshot({ path: `${out}/${name}-${where}.png` });
  };
  const n = await p.locator(".tabs button").count();
  for (let k = 0; k < n; k++) { await p.locator(".tabs button").nth(k).tap(); await p.waitForTimeout(60); await check(await p.locator("main").getAttribute("data-view")); const sub = p.locator('main > .subtabs button'); for (let s = 1; s < (await sub.count()); s++) { await sub.nth(s).tap(); await p.waitForTimeout(40); await check(`${await p.locator("main").getAttribute("data-view")}-${s + 1}`); } }
  await p.locator(".tabs button").first().tap(); await p.getByLabel("Settings").tap(); await p.locator(".sheet").waitFor(); await p.goBack().catch(() => {}); await p.waitForTimeout(100); if (await p.locator(".sheet").count()) fails.push("the back button does not close a panel"); if (!(await p.locator(".tabs").count())) fails.push("the back button left the page");
  if (await p.evaluate(() => document.querySelector(".dial").dispatchEvent(new MouseEvent("contextmenu", { bubbles: true, cancelable: true })))) fails.push("a long press opens the browser menu");
  // two fingers on the piano: both notes sound
  if (!(await p.locator(".keys").count())) await p.locator(".dock-tabs button").first().tap();
  const c = await p.context().newCDPSession(p), at = async (k) => { const q = await p.locator(".white").nth(k).boundingBox(); return { x: q.x + q.width / 2, y: q.y + q.height * 0.9, id: k }; }, touch = [await at(1), await at(4)];
  await c.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: touch }); await p.waitForTimeout(80); await c.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] }); await p.waitForTimeout(700);
  await c.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: touch }); await p.waitForTimeout(500); const down = await p.locator(".white.down").count(); await c.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] }); await p.waitForTimeout(100);
  if (down !== 2) fails.push(`two fingers hold ${down} keys`); if (await p.locator(".white.down").count()) fails.push("a key stays down");
  bad += fails.length; console.log((fails.length ? "FAIL " : "ok   ") + `${name} ${width}x${height}` + fails.map((f) => "\n     " + f).join("")); await p.close();
}));
await b.close(); process.exit(bad ? 1 : 0);
