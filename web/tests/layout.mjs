// Nothing may be cut in the desktop rack, whatever the window size: node tests/layout.mjs [url] [folder for pictures]. Needs `npm run build && npm run preview`.
import { chromium } from "playwright";
const url = process.argv[2] ?? "http://127.0.0.1:4173/", out = process.argv[3];
const sizes = [[1440, 900], [1000, 640], [1360, 850], [1920, 1080], [2560, 1080], [1100, 1000]], tabs = ["osc", "osc2", "osc3", "filter", "mod", "mod2", "mod3", "fx", "fx2", "psy", "psy2", "psy3", "atmos", "preset", "master"];
const b = await chromium.launch({ executablePath: process.env.CHROME, args: ["--no-sandbox"] }); let bad = 0;
await Promise.all((out ? sizes.slice(0, 1) : sizes).map(async ([width, height]) => {
  const p = await b.newPage({ viewport: { width, height }, reducedMotion: "reduce" }); p.on("pageerror", (e) => { bad++; console.log("FAIL", e.message); });
  await p.goto(url); await p.waitForSelector(".tabs");
  for (const compact of [false, true]) {
    if (compact) await p.getByLabel("Compact header").click();
    for (const t of tabs) {
      await p.locator(".tabs button").nth(["osc", "filter", "mod", "fx", "psy", "atmos", "preset", "master"].indexOf(t.replace(/\d/, ""))).click();
      if (/mod|fx|psy/.test(t)) await p.locator("main .segments.page button").nth((+t.slice(-1) || 1) - 1).click();
      if (t === "osc2") { await p.getByLabel("FM, ring & sync of oscillator 2").click(); await p.getByLabel("Unison up").first().click(); } // folded parts opened one by one, up to all of them
      if (t === "osc3") for (const b of await p.locator('.pod.osc .fold-line[aria-expanded="false"]').all().then((l) => l.map((_, k) => k).reverse())) await p.locator('.pod.osc .fold-line[aria-expanded="false"]').nth(b).click();
      await p.waitForTimeout(320);
      const cut = await p.evaluate(() => {
        const res = [], name = (e) => e.className?.baseVal ?? e.className, view = document.querySelector("main").getBoundingClientRect(), k = view.height / document.querySelector("main").offsetHeight;
        const scrolls = (e) => { for (let q = e; q; q = q.parentElement) if (/auto|scroll/.test(getComputedStyle(q).overflowY) && q.tagName !== "MAIN") return true; return false; };
        for (const pod of document.querySelectorAll("main .pod")) {
          const r = pod.getBoundingClientRect(), title = pod.querySelector("h2")?.textContent ?? name(pod);
          if (r.bottom > view.bottom + 1 || r.right > view.right + 1) res.push(`${title}: outside the view`);
          for (const e of pod.querySelectorAll("*")) { if (e.closest("svg") || scrolls(e)) continue; const q = e.getBoundingClientRect(); if (!q.width) continue; if (q.bottom > r.bottom + 1 || q.right > r.right + 1 || q.left < r.left - 1) { res.push(`${title}: ${e.tagName} ${name(e)} sticks out ${Math.round(Math.max(q.bottom - r.bottom, q.right - r.right, r.left - q.left) / k)}`); break; } }
          const kids = [...pod.children].filter((e) => !scrolls(e)).map((e) => e.getBoundingClientRect()); kids.forEach((q, i) => { if (i && q.top < kids[i - 1].bottom - 1) res.push(`${title}: rows ${i} and ${i + 1} overlap by ${Math.round((kids[i - 1].bottom - q.top) / k)}`); });
          for (const c of pod.querySelectorAll("canvas")) if (c.clientHeight < 14) res.push(`${title}: display only ${c.clientHeight} high`);
        }
        for (const e of document.querySelectorAll(".knob-name, .toggle, .soft, .segments button, .tabs span, .source, .node, h2, .stepper span, .value")) { const g = document.createRange(); g.selectNodeContents(e); const q = g.getBoundingClientRect(), r = e.getBoundingClientRect(); if (r.width && (q.right > r.right + 1 || q.left < r.left - 1)) res.push(`text cut: ${e.textContent}`); }
        const keys = document.querySelector(".keys").getBoundingClientRect(), app = document.querySelector(".app").getBoundingClientRect();
        if (Math.abs(keys.bottom - innerHeight) > 1.5 || keys.left > 1 || keys.right < innerWidth - 1) res.push(`piano not edge to edge: ${keys.left} ${keys.right} ${keys.bottom}`);
        if (Math.abs(app.width - innerWidth) > 1.5 || document.documentElement.scrollWidth > innerWidth) res.push("page wider than the window");
        const hs = [...document.querySelectorAll(".dock .sources > *")].map((e) => e.getBoundingClientRect()); if (Math.max(...hs.map((r) => r.right)) > innerWidth || Math.min(...hs.map((r) => r.left)) < 0) res.push("sources overflow");
        return [...new Set(res)];
      });
      if (cut.length) { bad++; console.log(`FAIL ${width}x${height}${compact ? " compact" : ""} ${t}\n   ` + cut.join("\n   ")); }
      if (out) await p.screenshot({ path: `${out}/${t}${compact ? "-compact" : ""}.png` });
    }
  }
  await p.close();
}));
await b.close(); console.log(bad ? `${bad} failures` : "ok   nothing cut, piano edge to edge"); process.exit(bad ? 1 : 0);
