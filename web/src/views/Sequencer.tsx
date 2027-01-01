import { useState } from "react";
import { audio } from "../engine/audio";
import { idx } from "../engine/core";
import { store, useParam, useTopic } from "../state/store";
import { Knob } from "../ui/Knob";
import { menuAt } from "../ui/menu";
import { Choice, Icon, Pod, Row, Segments, Toggle } from "../ui/controls";
import { COLORS, reducedMotion, useCanvas, useWide } from "../ui/frame";
import { LIVING, cable, reach, root, spine } from "../ui/organic";

const LANES = [["pitch", "Pitch"], ["vel", "Velocity"], ["gate", "Gate"], ["time", "Timing"]] as const;
type Lane = (typeof LANES)[number][0];
const s = (k: number, f: string) => idx(`seq${k + 1}.${f}`);

const PATTERNS: Record<string, { on: string; pitch?: number[]; vel?: number[]; gate?: number; accent?: string; slide?: string }> = {
  "Rolling KBBB": { on: "0111011101110111", vel: [0, 0.75, 0.85, 1] },
  "Gallop": { on: "0011001100110011", vel: [0, 0, 0.8, 1], gate: 0.5 },
  "Offbeat": { on: "0010001000100010", gate: 0.9 },
  "Moving forest": { on: "0111011101110110", pitch: [0, 0, 0, 0, 0, 0, 0, -2, 0, 0, 0, 0, 0, 3, 5, 0], vel: [0, 0.7, 0.8, 0.95] },
  "Tight dark": { on: "0111111101111111", pitch: [0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 6, 0], gate: 0.4, vel: [0, 0.8, 0.65, 1] },
  "Acid slide": { on: "1101110111011011", pitch: [0, 0, 0, 12, 0, 3, 0, 0, 0, 10, 0, 0, 7, 0, 0, 5], accent: "1001000100100100", slide: "0100010001000010", gate: 0.65 },
};
function applyPattern(n: string) {
  const p = PATTERNS[n];
  store.edit(() => { store.setId("seq.length", 16); for (let k = 0; k < 16; k++) { store.set(s(k, "on"), +p.on[k]); store.set(s(k, "pitch"), p.pitch?.[k] ?? 0); store.set(s(k, "vel"), p.vel?.[k % p.vel.length] || 0.8); store.set(s(k, "gate"), p.gate ?? 0.55); store.set(s(k, "accent"), +(p.accent?.[k] ?? 0)); store.set(s(k, "slide"), +(p.slide?.[k] ?? 0)); store.set(s(k, "time"), 0); } });
}
const FIELDS = ["on", "pitch", "vel", "gate", "accent", "slide", "time"];
function shift(d: number) { const all = Array.from({ length: 16 }, (_, k) => FIELDS.map((f) => store.get(s(k, f)))), n = store.get(idx("seq.length")); store.edit(() => { for (let k = 0; k < n; k++) FIELDS.forEach((f, j) => store.set(s(k, f), all[(k - d + n) % n][j])); }); }
function vary() { const scale = [0, 0, 0, 0, 0, 1, 3, 5, 7, -2, -5, 12]; store.edit(() => { for (let k = 0; k < 16; k++) { if (store.get(s(k, "on")) < 0.5) continue; if (Math.random() < 0.3) store.set(s(k, "pitch"), scale[Math.floor(Math.random() * scale.length)]); store.set(s(k, "vel"), 0.6 + Math.random() * 0.4); if (Math.random() < 0.18) store.set(s(k, "accent"), Math.random() < 0.5 ? 1 : 0); if (Math.random() < 0.14) store.set(s(k, "slide"), Math.random() < 0.45 ? 1 : 0); } }); }

function LaneView({ lane }: { lane: Lane }) {
  const [len] = useParam("seq.length");
  const range = lane === "pitch" ? [-12, 12] : lane === "time" ? [-0.5, 0.5] : [0, 1], bi = range[0] < 0;
  const ref = useCanvas((c, w, h, now) => {
    const cw = w / 16, step = audio.meta(3), zero = bi ? h / 2 : h - 4, still = reducedMotion() ? 0 : now, end = lane === "time" ? LIVING[2] : LIVING[1];
    const up = reach(c, 0, zero, 0, 8, [LIVING[0], end, LIVING[2]]), down = reach(c, 0, zero, 0, h - 8, [LIVING[0], end, LIVING[2]]); if (bi) root(c, zero, w, still);
    for (let k = 0; k < 16; k++) {
      const on = store.get(s(k, "on")) > 0.5 && k < len, v = store.get(s(k, lane)), acc = store.get(s(k, "accent")) > 0.5, hit = k === step ? 1 : 0;
      c.fillStyle = k === step ? "rgba(95,240,182,.20)" : k % 4 === 0 ? "rgba(140,190,180,.07)" : "rgba(140,190,180,.03)"; c.beginPath(); c.roundRect(k * cw + 1.5, 0, cw - 3, h, 5); c.fill();
      const y = bi ? zero - (Math.max(range[0], Math.min(range[1], v)) / range[1]) * (h / 2 - 12) : zero - v * (h - 16);
      if (store.get(s(k, "slide")) > 0.5 && on) { const next = k < 15 ? store.get(s(k + 1, lane)) : v, y2 = bi ? zero - (Math.max(range[0], Math.min(range[1], next)) / range[1]) * (h / 2 - 12) : zero - next * (h - 16), x = (k + 0.5) * cw; cable(c, () => { c.beginPath(); c.moveTo(x, y); c.bezierCurveTo(x + cw * 0.5, y, x + cw * 0.5, y2, x + cw, y2); }, COLORS.psy, still, 0.5); }
      spine(c, (k + 0.5) * cw - Math.min(14, cw * 0.38), Math.min(28, cw * 0.76), zero, y, acc ? "#e4fff2" : y <= zero ? up : down, acc ? "#dffcef" : LIVING[on && Math.abs(v) / range[1] > 0.6 ? 2 : 1], on, hit);
      if (lane === "pitch" && v && on) { c.fillStyle = "#e6f4ef"; c.font = "600 12px Barlow, sans-serif"; c.textAlign = "center"; c.fillText((v > 0 ? "+" : "") + v, k * cw + cw / 2, v > 0 ? zero + 22 : zero - 13); }
    }
  }, true, [lane, len]);
  const paint = (e: React.PointerEvent) => {
    if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
    const r = e.currentTarget.getBoundingClientRect(), k = Math.min(15, Math.max(0, Math.floor(((e.clientX - r.left) / r.width) * 16))), y = (e.clientY - r.top) / r.height;
    let v = bi ? (0.5 - y) * 2 * range[1] * 1.12 : (1 - y) * 1.04; if (lane === "time" && Math.abs(v) < 0.03) v = 0;
    store.set(s(k, lane), Math.max(range[0], Math.min(range[1], v)));
  };
  return <canvas ref={ref} className="lane" role="img" aria-label={`${lane} lane, draw to edit`} {...menuAt((x) => s(Math.min(15, Math.floor(x * 16)), lane))} onPointerDown={(e) => { store.begin(); e.currentTarget.setPointerCapture(e.pointerId); paint(e); }} onPointerMove={paint} onPointerUp={() => store.end()} onPointerCancel={() => store.end()} />;
}
function Cells({ f, label }: { f: "on" | "accent" | "slide"; label: string }) {
  for (let k = 0; k < 16; k++) useTopic("p" + s(k, f));
  return <div className="cells" role="group" aria-label={label}><span>{label}</span><div>{Array.from({ length: 16 }, (_, k) => <button key={k} data-p={s(k, f)} className={k % 4 === 0 ? "beat" : ""} aria-pressed={store.get(s(k, f)) > 0.5} aria-label={`${label}, step ${k + 1}`} onClick={() => store.edit(() => store.set(s(k, f), store.get(s(k, f)) > 0.5 ? 0 : 1))} />)}</div></div>;
}
/** The step sequencer, with the controls a bassline needs at hand. */
export function SequencerPage() {
  const [lane, setLane] = useState<Lane>("pitch"), wide = useWide(); useTopic("transport");
  const start = () => store.setPlaying(!store.playing);
  const lanes = <div className="segments sub">{LANES.map(([k, n]) => <button key={k} role="radio" aria-checked={lane === k} onClick={() => setLane(k)}>{n}</button>)}</div>;
  const run = <><button className={"play" + (store.playing ? " on" : "")} onClick={start}><Icon name={store.playing ? "stop" : "play"} />{store.playing ? "Stop" : "Play"}</button><Toggle id="seq.on" label="Active" /></>;
  const cells = <><Cells f="on" label="Step" /><Cells f="accent" label="Accent" /><Cells f="slide" label="Slide" /></>;
  const tools = <><label className="choice"><span>Pattern</span><select value="" onChange={(e) => e.target.value && applyPattern(e.target.value)}><option value="">Choose…</option>{Object.keys(PATTERNS).map((n) => <option key={n}>{n}</option>)}</select></label><button className="soft" onClick={vary}><Icon name="dice" />Vary</button><button className="soft" aria-label="Shift left" onClick={() => shift(-1)}><Icon name="prev" /></button><button className="soft" aria-label="Shift right" onClick={() => shift(1)}><Icon name="next" /></button></>;
  const mode = <Segments id="seq.mode" names={["Transport", "Key held"]} />;
  const change = <><Knob id="seq.chance" label="Chance" title="How often a step plays. Accents and the first step always do" /><Knob id="seq.wander" label="Wander" title="How often a step borrows the pitch of another step" /><Knob id="seq.jump" label="Octaves" title="How often a step jumps by an octave" /><Knob id="seq.ratchet" label="Ratchet" title="How often a step is repeated two, three or four times" /></>;
  const arp = <><Choice id="seq.arp" label="Arpeggio" /><Choice id="seq.cycle" label="New take every" /></>;
  if (wide) return <div className="bass-rack">
    <Pod title="Sequencer" className="seq" actions={<>{lanes}{run}</>}>
      <LaneView lane={lane} />{cells}
      <div className="seq-tools">{tools}<Choice id="seq.division" label="Division" /><div className="choice"><span>Trigger</span>{mode}</div></div>
      <div className="even"><Knob id="seq.root" label="Root" /><Knob id="seq.length" label="Length" /><Knob id="seq.swing" label="Swing" /><Knob id="voice.accent" label="Accent" /><Knob id="voice.glide" label="Glide" /><Knob id="seq.kick" label="Kick Guide" title="A reference kick to judge the bass against" /></div>
      <div className="even life">{change}<Knob id="seq.seed" label="Seed" title="Another number, another set of variations" /><Knob id="seq.span" label="Arp Range" title="Octaves covered by the arpeggio" />{arp}</div>
    </Pod>
    <div className="column">
      <Pod title="Bass engine" className="hue-snd"><div className="even"><Knob id="sub.level" label="Sub" /><Knob id="osc1.level" label="Osc 1" /><Knob id="osc2.level" label="Osc 2" /><Knob id="osc1.phase" label="Phase" /><Knob id="osc1.phaserand" label="Rnd Phase" /></div><div className="even"><Knob id="filter1.cutoff" label="Cutoff" /><Knob id="filter1.resonance" label="Resonance" /><Knob id="filter1.env" label="Filter Env" /><Knob id="env2.decay" label="Filter Dec" /><Knob id="filter1.drive" label="Drive" /></div></Pod>
      <Pod title="Punch & character" className="hue-snd"><div className="even"><Knob id="voice.pitchenv" label="Pitch Env" /><Knob id="env3.decay" label="Pitch Dec" /><Knob id="env1.attack" label="Amp Atk" /><Knob id="env1.decay" label="Amp Decay" /><Knob id="env1.release" label="Amp Rel" /></div><div className="split"><div><Toggle id="fx.multi.on" label="Multiband" /><Toggle id="fx.width.on" label="Mono lows" /></div><Knob id="fx.multi.lowdrive" label="Low Drive" /><Knob id="fx.multi.middrive" label="Mid Drive" /><Knob id="fx.width.monobass" label="Mono Below" /></div></Pod>
    </div></div>;
  return <>
    <Pod title="Sequencer" className="seq" actions={run}>
      {lanes}<LaneView lane={lane} />{cells}<Row className="tools">{tools}</Row>
    </Pod>
    <Pod title="Variation & arpeggio"><Row>{change}</Row><Row>{arp}</Row><Row><Knob id="seq.seed" label="Seed" /><Knob id="seq.span" label="Arp Range" /></Row></Pod>
    <Pod title="Bass engine" className="hue-snd"><Row><Knob id="sub.level" label="Sub" size="l" /><Knob id="osc1.level" label="Main Osc" size="l" /><Knob id="osc2.level" label="Osc 2" size="l" /></Row><Row><Knob id="filter1.cutoff" label="Cutoff" /><Knob id="filter1.env" label="Filter Env" /><Knob id="env2.decay" label="Env Decay" /><Knob id="filter1.drive" label="Filter Drive" /></Row><Row><Knob id="voice.pitchenv" label="Pitch Env" /><Knob id="env3.decay" label="Pitch Decay" /><Knob id="osc1.phase" label="Phase" /><Knob id="env1.decay" label="Amp Decay" /></Row></Pod>
    <Pod title="Character & playing"><Row><Toggle id="fx.multi.on" label="Multiband" /><Toggle id="fx.width.on" label="Mono lows" /></Row><Row><Knob id="fx.multi.middrive" label="Drive Mid" /><Knob id="fx.multi.lowdrive" label="Drive Low" /><Knob id="fx.width.monobass" label="Mono Below" /><Knob id="fx.width.width" label="Width" /></Row><Row><Choice id="seq.division" label="Division" />{mode}</Row><Row><Knob id="seq.root" label="Root" /><Knob id="seq.length" label="Length" /><Knob id="seq.swing" label="Swing" /><Knob id="voice.accent" label="Accent" /><Knob id="seq.kick" label="Kick Guide" /></Row></Pod>
  </>;
}
