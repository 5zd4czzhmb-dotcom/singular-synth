// The Mix page: what the engine measures while it plays, and the analyser of the output. The knobs are ordinary parameters.
const level = Array(12).fill(0), scan = { spectrum: null, peaks: null }, IS_PEAK = [0, 1, 2, 3, 6, 7, 8], inDb = (v) => 20 * Math.log10(v + 1e-6);      // see Engine::Meter for the order
const tops = Array(12).fill(0), since = Array(12).fill(0);      // the numbers show the highest peak of the last second and a half
let clipped = false, watching = false, watch = () => {};
/** New measures from the engine. Peaks add up until they are drawn, the rest is what is true now. */
function takeMeters(d, samplesOrBands) {
  d.forEach((v, i) => { meters[i] = IS_PEAK.includes(i) ? Math.max(meters[i] || 0, v) : v; }); if (d[8] >= 1) clipped = true; rexMeters(d[0], d[1]);
  if (samplesOrBands) { const s = samplesOrBands; scan.spectrum = scan.spectrum ? scan.spectrum.map((v, i) => Math.max(s[i], v - 2.2)) : [...s]; scan.peaks = scan.peaks ? scan.peaks.map((v, i) => Math.max(s[i], v - .25)) : [...s]; }
}
function settleMeters() { for (const i of IS_PEAK) { level[i] = Math.max(meters[i] || 0, level[i] * .9); if (level[i] < .002) level[i] = 0; meters[i] = 0; if (level[i] >= tops[i] || performance.now() - since[i] > 1500) { tops[i] = level[i]; since[i] = performance.now(); } } for (const i of [9, 10, 11]) level[i] = playing || meters[4] >= 0 || meters[i] > .002 ? meters[i] || 0 : 0; }
let scopeOf = ONLY ? "live" : "loop";                                                // what the big picture shows: the analysis of the loop, or the output as it plays
function buildMix() {
  $("#clip").onclick = () => { clipped = false; drawn = ""; }; seg("#scopeof", [["Whole loop", "loop"], ["Live output", "live"]], (v) => { scopeOf = v; drawn = ""; });
  const c = $('[data-draw="timeline"]'); c.addEventListener("pointerdown", (e) => { const r = c.getBoundingClientRect(), at = (e.clientX - r.left) / r.width * (heard?.bars || 1) * BAR; let best = null; heard?.moments.forEach((m, k) => { const d = Math.abs(m.at - at); if (best === null || d < Math.abs(heard.moments[best].at - at)) best = k; }); smart.spot = best; if (circling) circle(false); showSpot(); drawn = ""; });
}
const mixKey = () => page === "mix" ? level.map((v) => v.toFixed(3)).join() + clipped + scopeOf + smart.spot + headAt() + (scan.spectrum?.[20] ?? 0) : 0;
function drawMix() {
  const text = (v) => v < .002 ? "Silent" : `${inDb(v).toFixed(1)} dB`; for (const [id, peak, rms] of [["kick", level[0], level[9]], ["bass", level[1], level[10]], ["out", level[2], level[11]]]) { drawBar($(`[data-draw="vu-${id}"]`), id === "out" ? [level[6], level[7]] : [peak], rms); $(`#vu-${id}`).textContent = `${text(tops[id === "out" ? 2 : +(id === "bass")])} peak, ${text(rms).replace("Silent", "none")} RMS`; }
  $("#clip").setAttribute("aria-pressed", clipped); $("#clip").textContent = clipped ? "Clipped" : "No clip"; $("#cut").textContent = get("m_limit") ? `Limiter takes ${level[3] < .005 ? "nothing" : `${(-20 * Math.log10(1 - Math.min(.99, level[3]))).toFixed(1)} dB`}` : "Limiter off"; for (const b of $$("#scopeof button")) b.setAttribute("aria-pressed", b.dataset.v === scopeOf); $("#scopekey").hidden = scopeOf !== "loop"; scopeOf === "loop" ? drawLoopSpectra() : drawAnalyser(); drawTimeline(); drawCross($('[data-draw="cross"]'));
}
/** Lying meter from -48 dB to 0: the bar is the peak, the white line inside it the RMS level. */
function drawBar(c, peaks, rms) {
  const s = surface(c); if (!s) return; const [g, w, h] = s, x = (v) => w * Math.max(0, Math.min(1, (inDb(v) + 48) / 48)), each = h / peaks.length, colour = g.createLinearGradient(0, 0, w, 0); colour.addColorStop(0, "#6d1a20"); colour.addColorStop(.75, "#e8444b"); colour.addColorStop(1, "#ffe3d5");
  peaks.forEach((v, i) => { g.fillStyle = colour; g.fillRect(0, i * each + 1, x(v), each - 2); }); g.fillStyle = "#0b0809"; for (let k = 6; k < 48; k += 6) g.fillRect(w * k / 48 - .5, 0, 1, h); g.fillStyle = "#fff"; if (rms > .002) g.fillRect(x(rms) - 1, 0, 2, h);
}
/** Kick, bass, what they share and what the two make of it, over the whole loop as it is played. All from Hearing (Smart.h). */
function drawLoopSpectra() {
  const s = surface($('[data-draw="analyser"]')); if (!s) return; const [g, w, h] = s, floor = h - 18, top = heard ? Math.max(...heard.kick.bands, ...heard.bass.bands, ...heard.bands) : 0, y = (v) => 6 + Math.min(1, Math.max(0, (top - v) / 60)) * (floor - 6), hz = (f) => w * Math.log(f / 20) / Math.log(1000); scale20(g, w, h, floor, hz); if (!heard) return;
  const n = heard.bands.length, x = (i) => w * i / (n - 1), area = (l, colour) => { g.fillStyle = colour; g.beginPath(); g.moveTo(0, floor); l.forEach((v, i) => g.lineTo(x(i), y(v))); g.lineTo(w, floor); g.fill(); }, k = heard.kick.bands, b = heard.bass.bands, both = k.map((v, i) => Math.min(v, b[i]));
  area(k, "#eadfcb1c"); area(b, "#e8444b26"); area(both, "#ff7a5a66"); line(g, heard.bands, w, y, "#ffffff70", 1.2, [2, 4]); line(g, b, w, y, RED, 2.2); line(g, k, w, y, BONE, 2.2);
  for (const [v, colour, name] of [[heard.kick, BONE, "Kick"], [heard.bass, HOT, "Bass"]]) if (v.hz > 0) { const X = hz(v.hz); g.strokeStyle = colour; g.globalAlpha = .5; g.setLineDash([3, 4]); g.beginPath(); g.moveTo(X, 0); g.lineTo(X, floor); g.stroke(); g.setLineDash([]); g.globalAlpha = 1; }
  g.font = "600 13px Saira,sans-serif"; g.textAlign = "right"; [[`Kick ${heard.kick.hz ? `${heard.kick.hz.toFixed(1)} Hz, ${asNote(heard.kick.hz)}` : "no note"}`, BONE], [`Bass ${heard.bass.hz ? `${heard.bass.hz.toFixed(1)} Hz, ${asNote(heard.bass.hz)}` : "no note"}`, HOT], [`${percent(heard.shared)} of the low end shared`, "#ffb199"], [`${heard.shared < .03 ? "No overlap" : heard.together > .5 ? `In phase, ${signed(heard.together, "dB")}` : `Phase ${signed(heard.together, "dB")}`}`, DIM]].forEach(([t, c], i) => { g.fillStyle = c; g.fillText(t, w - 10, 20 + 18 * i); }); g.textAlign = "left";
}
/** The low end of kick and bass through the loop, and the spots where something happens. */
function drawTimeline() {
  const s = surface($('[data-draw="timeline"]')); if (!s || !heard) return; const [g, w, h] = s, t = heard.timeline, n = t.length / 3, long = heard.bars * BAR, foot = h - 16, top = Math.max(...t), y = (v) => 14 + Math.min(1, Math.max(0, (top - v) / 30)) * (foot - 14), x = (at) => w * at / long;
  for (let b = 0; b < heard.bars * 4; b++) { g.fillStyle = b % 4 ? "#ffffff10" : "#ffffff38"; g.fillRect(x(b * BEAT), 0, 1, foot); if (b % 4 === 0 || heard.bars < 3) { g.fillStyle = DIM; g.font = "12px Saira,sans-serif"; g.textAlign = "left"; g.fillText(b % 4 ? `${Math.floor(b / 4) + 1}.${b % 4 + 1}` : `${b / 4 + 1}`, x(b * BEAT) + 4, h - 4); } }
  for (const [k, colour, edge] of [[1, "#e8444b55", RED], [0, "#eadfcb33", BONE]]) { g.fillStyle = colour; g.strokeStyle = edge; g.lineWidth = 1.4; g.beginPath(); g.moveTo(0, foot); for (let i = 0; i < n; i++) g.lineTo(x((i + .5) * heard.cell), y(t[3 * i + k])); g.lineTo(w, foot); g.fill(); g.beginPath(); for (let i = 0; i < n; i++) g.lineTo(x((i + .5) * heard.cell), y(t[3 * i + k])); g.stroke(); }
  heard.moments.forEach((m, k) => { const X = x(m.at), on = k === smart.spot; g.fillStyle = on ? "#fff" : { overlap: "#ff9a6b", cancel: "#ffd23f", tail: "#ff6a66", loud: "#ff9a6b", weak: "#b9aca2", clash: "#ffd23f" }[m.kind]; g.beginPath(); g.moveTo(X - (on ? 7 : 5), 0); g.lineTo(X + (on ? 7 : 5), 0); g.lineTo(X, on ? 13 : 9); g.fill(); if (on) { g.fillStyle = "#ffffff30"; g.fillRect(X, 0, Math.max(3, x(240)), foot); } });
  const head = headAt(); if (head >= 0) { g.fillStyle = "#fff"; g.fillRect(x(head % long), 0, 2, foot); }
}
function scale20(g, w, h, floor, hz) { g.font = "12px Saira,sans-serif"; g.lineWidth = 1; for (const [f, t] of [[30, "30"], [50, "50"], [100, "100"], [200, "200"], [500, "500"], [1000, "1k"], [2000, "2k"], [5000, "5k"], [10000, "10k"]]) { g.strokeStyle = "#ffffff12"; g.beginPath(); g.moveTo(hz(f), 0); g.lineTo(hz(f), floor); g.stroke(); g.fillStyle = DIM; g.textAlign = "center"; g.fillText(t, hz(f), h - 4); } g.textAlign = "left"; }
function drawAnalyser() {
  const s = surface($('[data-draw="analyser"]')); if (!s) return; const [g, w, h] = s, floor = h - 18, y = (v) => 4 + Math.min(1, Math.max(0, -v / 72)) * (floor - 4), hz = (f) => w * Math.log(f / 20) / Math.log(1000);
  scale20(g, w, h, floor, hz);
  g.textAlign = "left"; for (const v of [-12, -24, -36, -48, -60]) { g.strokeStyle = "#ffffff10"; g.beginPath(); g.moveTo(0, y(v)); g.lineTo(w, y(v)); g.stroke(); g.fillStyle = "#8f8580"; g.fillText(`${v}`, 4, y(v) - 3); }
  const b = scan.spectrum; if (!b) return; const x = (i) => w * i / (b.length - 1), fill = g.createLinearGradient(0, 0, 0, floor); fill.addColorStop(0, "#ff6a5fcc"); fill.addColorStop(1, "#5a141a66"); g.fillStyle = fill; g.beginPath(); g.moveTo(0, floor); b.forEach((v, i) => g.lineTo(x(i), y(v))); g.lineTo(w, floor); g.fill();
  line(g, b.map((v) => Math.max(-72, v)), w, y, "#ff8a80", 1.6); line(g, scan.peaks.map((v) => Math.max(-72, v)), w, y, "#eadfcb88", 1);
}
