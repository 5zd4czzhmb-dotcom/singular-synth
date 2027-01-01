// The page of the plugin (plugin.html) with a stand-in for the C++ side: everything that sets a parameter must open the host's menu on a right click.
// Usage: node host-tests.mjs <plugin.html> <table.json>. Environment: PLAYWRIGHT, CHROME, as in tests.mjs.
import fs from "node:fs"; import { pathToFileURL } from "node:url";
const { chromium } = (await import(pathToFileURL(process.env.PLAYWRIGHT))).default, table = fs.readFileSync(process.argv[3], "utf8"), params = JSON.parse(table).params;
const browser = await chromium.launch({ executablePath: process.env.CHROME, args: ["--no-sandbox"] }), p = await browser.newPage({ viewport: { width: 1344, height: 896 } }), errors = []; let failures = 0; p.on("pageerror", (e) => errors.push(e.message));
const check = (ok, what) => { if (!ok) failures++; console.log(ok ? "ok  " : "FAIL", what); };
await p.addInitScript(() => { const ears = []; window.sent = []; window.host = (m) => ears.forEach((f) => f(m)); window.__JUCE__ = { backend: { addEventListener: (n, f) => ears.push(f), emitEvent: (n, m) => window.sent.push(m) } }; Object.defineProperty(navigator, "platform", { get: () => "MacIntel" }); });
await p.goto(pathToFileURL(process.argv[2]).href); await p.evaluate((table) => host({ t: "init", names: {}, patterns: [null, null, null, null], samples: [null, null], table, state: JSON.parse(table).params.map((q) => q.def), playing: false }), table); await p.waitForTimeout(300);

// every page, and every type of bass, whose controls differ
const covered = new Set(), holes = new Set(), browserMenus = new Set();
for (const [page, type, setup] of [["main", 0, ""], ["main", 0, "more"], ["main", 0, "easy"], ["kick", 0, ""], ...[0, 1, 2, 3, 4, 5, 6, 7].map((t) => ["bass", t, ""]), ["bass", 0, "over"], ["pattern", 0, ""], ["pattern", 0, "groove"], ["fills", 0, ""], ["presets", 0, ""], ["mix", 0, ""]]) {
  const r = await p.evaluate(async ([page, type, setup]) => {
    const wait = () => new Promise((f) => setTimeout(f, 60)); setEasy(setup === "easy"); go(page); set(index.b_type, type, false); showChoices(); $("#sqextra").hidden = setup !== "more"; $("#color").classList.toggle("over", setup === "over"); if (setup === "groove") { tab = "groove"; showPattern(); } await wait();
    const seen = [], holes = [], loose = []; for (const e of $$("button, select, canvas, .knob, h2")) {
      const r = e.getBoundingClientRect(); if (r.width < 2 || r.height < 2) continue; const name = `${page} ${e.id || e.getAttribute("aria-label") || e.textContent}`.slice(0, 60); sent.length = 0; const ev = new PointerEvent("contextmenu", { bubbles: true, cancelable: true, button: 2, clientX: r.x + r.width / 2, clientY: r.y + r.height / 2 }); e.dispatchEvent(ev); const m = sent.find((q) => q.t === "menu"); if (!ev.defaultPrevented) loose.push(name); if (m) { seen.push(m.i); continue; }
      // no menu: then it must not set a single parameter either
      if (e.tagName !== "SELECT" && e.tagName !== "BUTTON" || e.closest("nav, #styles, #create, .arrow, .import, .remove") || e.closest("#sqways") || /preset|export|import|save|undo|redo|easy|pro|generate|play|smart|morph|lock|idea|style/i.test(name)) continue; const old = post, was = [...state], moves = new Set(); post = (q) => { if (q.t === "p") moves.add(q.i); }; try { if (e.tagName === "SELECT") { e.selectedIndex = (e.selectedIndex + 1) % e.options.length; e.onchange?.({ target: e }); } else e.onclick?.({ target: e }); } finally { post = old; state = was; refresh(); go(page); } if (moves.size === 1) holes.push(`${name} sets ${P[[...moves][0]].id}`);
    } return { seen, holes, loose };
  }, [page, type, setup]); r.seen.forEach((i) => covered.add(i)); r.holes.forEach((h) => holes.add(h)); r.loose.forEach((h) => browserMenus.add(h));
}
// the handles on the two pictures
for (const [page, name] of [["kick", "kick"], ["bass", "filter"]]) {
  const got = await p.evaluate(async ([page, name]) => { go(page); if (name === "kick") { pictures.kick = { seconds: .3, wave: Array(1024).fill(.1), pitch: Array(1024).fill(50), amp: Array(1024).fill(.5), spectrum: Array(160).fill(-40), strongest: 50 }; drawn = ""; } await new Promise((f) => setTimeout(f, 80)); const c = $(`[data-draw="${name}"]`), r = c.getBoundingClientRect(); return gripLists[name]().map((q) => { sent.length = 0; c.dispatchEvent(new PointerEvent("contextmenu", { bubbles: true, cancelable: true, button: 2, clientX: r.x + q.x * r.width / c.clientWidth, clientY: r.y + q.y * r.height / c.clientHeight })); return [q.id, P[sent.find((m) => m.t === "menu")?.i]?.id]; }); }, [page, name]);
  check(got.length > 1 && got.every(([a, b]) => a === b), `the handles of the ${name} picture open their own parameter: ${got.map(([, b]) => b).join(", ")}`);
}
const never = params.filter((_, i) => !covered.has(i)).map((q) => q.id);
check(!never.length, `${covered.size} of ${params.length} parameters open the host's menu from the page ${never.join(", ")}`); check(!holes.size, `no button or list sets a parameter without it ${[...holes].join("; ")}`); check(!browserMenus.size, `the browser's own menu never shows ${[...browserMenus].slice(0, 9).join("; ")}`);

await p.evaluate(() => { setEasy(false); go("main"); $("#sqextra").hidden = true; }); const k = await p.locator('#main .knob[data-p]:visible').first().boundingBox(), at = [k.x + k.width / 2, k.y + 25], moved = () => p.evaluate(() => sent.filter((m) => m.t === "p").length); await p.evaluate(() => { sent.length = 0; });
await p.mouse.move(...at); await p.mouse.down({ button: "right" }); await p.mouse.move(at[0], at[1] - 40, { steps: 3 }); await p.mouse.up({ button: "right" }); check(await moved() === 0 && await p.evaluate(() => sent.filter((m) => m.t === "menu").length) === 1, "a real right click opens one menu and turns nothing");
await p.keyboard.down("Control"); await p.mouse.move(...at); await p.mouse.down(); await p.mouse.move(at[0], at[1] - 40, { steps: 3 }); await p.mouse.up(); await p.keyboard.up("Control"); check(await moved() === 0, "Ctrl and a click, the right click of a Mac, turns nothing");
await p.mouse.move(...at); await p.mouse.down(); await p.mouse.move(at[0], at[1] - 40, { steps: 3 }); await p.mouse.up(); check(await moved() > 0, "a plain click still turns the knob");
await p.evaluate(() => host({ t: "nomenu", i: index.b_cutoff })); check(/BASS Cutoff/.test(await p.locator("#note").innerText()), "a host without a menu: the page says the name to look for");
check(!errors.length, `no error ${errors}`); await browser.close(); console.log(failures ? `${failures} failure(s)` : "all good"); process.exit(failures ? 1 : 0);
