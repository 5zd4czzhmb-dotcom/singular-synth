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
function buildMix() { $("#clip").onclick = () => { clipped = false; drawn = ""; }; }
const mixKey = () => page === "mix" ? level.map((v) => v.toFixed(3)).join() + clipped + (scan.spectrum?.[20] ?? 0) : 0;
function drawMix() {
  const text = (v) => v < .002 ? "Silent" : `${inDb(v).toFixed(1)} dB`; for (const [id, peak, rms] of [["kick", level[0], level[9]], ["bass", level[1], level[10]], ["out", level[2], level[11]]]) { drawBar($(`[data-draw="vu-${id}"]`), id === "out" ? [level[6], level[7]] : [peak], rms); $(`#vu-${id}`).textContent = `${text(tops[id === "out" ? 2 : +(id === "bass")])} peak, ${text(rms).replace("Silent", "none")} RMS`; }
  $("#clip").setAttribute("aria-pressed", clipped); $("#clip").textContent = clipped ? "Clipped" : "No clip"; $("#cut").textContent = get("m_limit") ? `Limiter takes ${level[3] < .005 ? "nothing" : `${(-20 * Math.log10(1 - Math.min(.99, level[3]))).toFixed(1)} dB`}` : "Limiter off"; drawAnalyser();
}
/** Lying meter from -48 dB to 0: the bar is the peak, the white line inside it the RMS level. */
function drawBar(c, peaks, rms) {
  const s = surface(c); if (!s) return; const [g, w, h] = s, x = (v) => w * Math.max(0, Math.min(1, (inDb(v) + 48) / 48)), each = h / peaks.length, colour = g.createLinearGradient(0, 0, w, 0); colour.addColorStop(0, "#6d1a20"); colour.addColorStop(.75, "#e8444b"); colour.addColorStop(1, "#ffe3d5");
  peaks.forEach((v, i) => { g.fillStyle = colour; g.fillRect(0, i * each + 1, x(v), each - 2); }); g.fillStyle = "#0b0809"; for (let k = 6; k < 48; k += 6) g.fillRect(w * k / 48 - .5, 0, 1, h); g.fillStyle = "#fff"; if (rms > .002) g.fillRect(x(rms) - 1, 0, 2, h);
}
function drawAnalyser() {
  const s = surface($('[data-draw="analyser"]')); if (!s) return; const [g, w, h] = s, floor = h - 18, y = (v) => 4 + Math.min(1, Math.max(0, -v / 72)) * (floor - 4), hz = (f) => w * Math.log(f / 20) / Math.log(1000);
  g.font = "12px Saira,sans-serif"; g.lineWidth = 1; for (const [f, t] of [[30, "30"], [50, "50"], [100, "100"], [200, "200"], [500, "500"], [1000, "1k"], [2000, "2k"], [5000, "5k"], [10000, "10k"]]) { g.strokeStyle = "#ffffff12"; g.beginPath(); g.moveTo(hz(f), 0); g.lineTo(hz(f), floor); g.stroke(); g.fillStyle = DIM; g.textAlign = "center"; g.fillText(t, hz(f), h - 4); }
  g.textAlign = "left"; for (const v of [-12, -24, -36, -48, -60]) { g.strokeStyle = "#ffffff10"; g.beginPath(); g.moveTo(0, y(v)); g.lineTo(w, y(v)); g.stroke(); g.fillStyle = "#8f8580"; g.fillText(`${v}`, 4, y(v) - 3); }
  const b = scan.spectrum; if (!b) return; const x = (i) => w * i / (b.length - 1), fill = g.createLinearGradient(0, 0, 0, floor); fill.addColorStop(0, "#ff6a5fcc"); fill.addColorStop(1, "#5a141a66"); g.fillStyle = fill; g.beginPath(); g.moveTo(0, floor); b.forEach((v, i) => g.lineTo(x(i), y(v))); g.lineTo(w, floor); g.fill();
  line(g, b.map((v) => Math.max(-72, v)), w, y, "#ff8a80", 1.6); line(g, scan.peaks.map((v) => Math.max(-72, v)), w, y, "#eadfcb88", 1);
}
