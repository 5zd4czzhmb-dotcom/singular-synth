import { useRef } from "react";
import { audio } from "../engine/audio";
import { P, format, idx, toNorm, toReal, viewFilter } from "../engine/core";
import { store, useTopic } from "../state/store";
import { Knob } from "../ui/Knob";
import { Choice, Pod, Row, Segments } from "../ui/controls";
import { COLORS, useCanvas, useWide } from "../ui/frame";
import { EnvPod } from "./Modulation";

const N = 160, TINT = [COLORS.filter, COLORS.filter2];
const xOf = (hz: number) => Math.log(hz / 20) / Math.log(1000);
function Response() {
  const memo = useRef(["", ""]), curves = useRef([new Float32Array(N), new Float32Array(N)]), spec = useRef(new Uint8Array(2048)), drag = useRef(0);
  const ref = useCanvas((c, w, h) => {
    const y = (db: number) => h * 0.3 - (db / 60) * h * 0.72;
    c.font = "500 12px Barlow, sans-serif"; c.fillStyle = "#849696"; c.lineWidth = 1;
    for (const hz of [50, 100, 200, 500, 1000, 2000, 5000, 10000]) { const x = xOf(hz) * w; c.strokeStyle = "rgba(140,190,180,.11)"; c.beginPath(); c.moveTo(x, 0); c.lineTo(x, h - 18); c.stroke(); if (w > 520 || [100, 1000, 10000].includes(hz)) c.fillText(hz >= 1000 ? hz / 1000 + "k" : String(hz), x + 4, h - 6); }
    if (audio.running && audio.analyser) { // what is actually coming out, behind the curve
      const an = audio.analyser, d = spec.current, sr = audio.ctx!.sampleRate; an.getByteFrequencyData(d); c.beginPath(); c.moveTo(0, h);
      for (let k = 0; k <= 120; k++) { const hz = 20 * Math.pow(1000, k / 120), b = (hz / sr) * an.fftSize, i = Math.floor(b), v = d[i] + ((d[i + 1] ?? 0) - d[i]) * (b - i); c.lineTo((k / 120) * w, h - (v / 255) * h * 0.72); }
      c.lineTo(w, h); const g = c.createLinearGradient(0, h * 0.2, 0, h); g.addColorStop(0, "rgba(63,208,216,.30)"); g.addColorStop(1, "rgba(63,208,216,.03)"); c.fillStyle = g; c.fill();
    }
    for (const f of [1, 0]) {
      const p = (n: string) => idx(`filter${f + 1}.${n}`);
      if (store.get(p("on")) < 0.5) continue;
      const lv = (n: string) => { const l = audio.meta(2) > 0 ? audio.live(p(n)) : null; return l === null ? store.get(p(n)) : toReal(p(n), l); };
      let cut = lv("cutoff");
      if (audio.meta(2) > 0) cut = Math.min(21000, Math.max(16, cut * Math.pow(2, lv("env") * 10 * audio.source(6) + store.get(p("keytrack")) * audio.source(13) * 3)));
      const args: [number, number, number, number, number] = [store.get(p("type")), cut, lv("resonance"), lv("mix"), lv("morph")], key = args.map((a) => a.toPrecision(4)).join();
      if (memo.current[f] !== key) { memo.current[f] = key; curves.current[f] = viewFilter(...args, N); }
      const d = curves.current[f]; const path = () => { c.beginPath(); for (let k = 0; k < N; k++) c[k ? "lineTo" : "moveTo"]((k / (N - 1)) * w, y(Math.max(-70, d[k]))); };
      path(); c.lineTo(w, h); c.lineTo(0, h); const g = c.createLinearGradient(0, 0, 0, h); g.addColorStop(0, TINT[f] + "40"); g.addColorStop(1, TINT[f] + "00"); c.fillStyle = g; c.fill();
      path(); c.strokeStyle = TINT[f]; c.lineWidth = 2.6; c.lineJoin = "round"; c.shadowColor = TINT[f]; c.shadowBlur = 14; c.stroke(); c.shadowBlur = 0;
      const hx = xOf(store.get(p("cutoff"))) * w, hy = h * 0.72 - store.get(p("resonance")) * h * 0.55; // handle: x = cutoff, y = resonance
      c.fillStyle = "#10181c"; c.strokeStyle = TINT[f]; c.lineWidth = 2; c.beginPath(); c.arc(hx, hy, 11, 0, 7); c.fill(); c.stroke(); c.fillStyle = "#fff"; c.textAlign = "center"; c.fillText(String(f + 1), hx, hy + 4); c.textAlign = "left";
    }
  }, true);
  const move = (e: React.PointerEvent) => {
    if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
    const r = e.currentTarget.getBoundingClientRect(), f = drag.current;
    store.set(idx(`filter${f}.cutoff`), 20 * Math.pow(1000, Math.min(1, Math.max(0, (e.clientX - r.left) / r.width))));
    store.set(idx(`filter${f}.resonance`), Math.min(1, Math.max(0, (0.72 - (e.clientY - r.top) / r.height) / 0.55)));
  };
  return <canvas ref={ref} className="response" role="img" aria-label="Frequency response of the filters. Drag to set cutoff and resonance." onPointerDown={(e) => {
    const r = e.currentTarget.getBoundingClientRect(), x = (e.clientX - r.left) / r.width, dist = (f: number) => (store.get(idx(`filter${f}.on`)) > 0.5 ? Math.abs(xOf(store.get(idx(`filter${f}.cutoff`))) - x) : 9);
    if (dist(1) === 9 && dist(2) === 9) return;
    drag.current = dist(1) <= dist(2) ? 1 : 2; store.begin(); e.currentTarget.setPointerCapture(e.pointerId); move(e);
  }} onPointerMove={move} onPointerUp={() => store.end()} onPointerCancel={() => store.end()} />;
}
function Cutoff({ f }: { f: number }) {
  const i = idx(`filter${f}.cutoff`); useTopic("p" + i);
  const v = store.get(i);
  return <input className="fader" type="range" min={0} max={1} step={0.0005} value={toNorm(i, v)} aria-label={`Cutoff of filter ${f}`} aria-valuetext={format(i, v)} onPointerDown={() => store.begin()} onPointerUp={() => store.end()} onChange={(e) => store.set(i, toReal(i, +e.target.value))} style={{ "--n": toNorm(i, v) } as React.CSSProperties} />;
}
function FilterPod({ f }: { f: number }) {
  const id = (n: string) => `filter${f}.${n}`; useTopic("p" + idx(id("type")));
  const type = P[idx(id("type"))].choices![store.get(idx(id("type")))], morph = type === "Formant" ? "Vowel" : type.startsWith("Comb") ? "Damping" : null;
  if (useWide()) return (
    <Pod title={`Filter ${f}`} on={id("on")} className={"filter f" + f} actions={<Choice id={id("type")} label="Type" />}>
      <div className="main4"><Knob id={id("cutoff")} size="xl" /><Knob id={id("resonance")} size="l" /><Knob id={id("drive")} size="l" /><Knob id={id("keytrack")} size="l" label="Keytrack" /></div>
      <div className="even"><Knob id={id("env")} label="Env Amt" /><Knob id={id("saturation")} label="Saturation" /><Knob id={id("morph")} label={morph ?? "Morph"} idle={!morph} title="For the Formant and Comb types" /><Knob id={id("mix")} label="Mix" /></div>
    </Pod>
  );
  return (
    <Pod title={`Filter ${f}`} on={id("on")} className={"filter f" + f}>
      <Row><Knob id={id("cutoff")} size="xl" /><div className="side"><Choice id={id("type")} /><Row><Knob id={id("resonance")} size="l" /><Knob id={id("drive")} size="l" /></Row></div></Row>
      <Cutoff f={f} />
      <Row><Knob id={id("env")} label="Env Amt" /><Knob id={id("keytrack")} label="Keytrack" /><Knob id={id("saturation")} /><Knob id={id("mix")} label="Mix" />{morph && <Knob id={id("morph")} label={morph} />}</Row>
    </Pod>
  );
}
export function FilterView() {
  const response = <Pod className="hero" title="Live response" actions={<Segments id="filter.routing" names={["Serial", "Parallel"]} />}><Response /></Pod>, env = <EnvPod e={2} title="Filter envelope" />;
  if (useWide()) return <div className="rack filter-rack">{response}<FilterPod f={1} /><FilterPod f={2} />{env}</div>;
  return <>{response}<FilterPod f={1} /><FilterPod f={2} />{env}</>;
}
