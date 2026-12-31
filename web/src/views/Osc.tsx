import { useMemo, useRef, useState } from "react";
import { audio } from "../engine/audio";
import { P, idx, viewOsc, viewTable } from "../engine/core";
import { store, useParam, useTopic } from "../state/store";
import { Knob } from "../ui/Knob";
import { Choice, Icon, Pod, Row, Stepper, Toggle } from "../ui/controls";
import { tables } from "../state/tables";
import { TableBrowser, TablePick, type Side } from "./Tables";
import { DropHint, WavetableEditor, slotFor, useDrop } from "./Wavetable";
import { ridges } from "../ui/art";
import { useCanvas, useWide } from "../ui/frame";

const WAVES = ["M2 12c3-11 7-11 10 0s7 11 10 0", "M2 19L12 5v14L22 5v14", "M2 19V5h10v14h10V5", "M2 12l5-7 10 14 5-7", "M2 19V5h5v14h15V5", "M2 12l2-6 2 11 2-13 2 15 2-9 2 5 2-12 2 14 2-9 2 5", "M2 9c5-8 6 8 10 0s6 6 10-1M2 17c5-8 6 8 10 0s6 6 10-1"];

function WaveView({ o }: { o: number }) {
  for (const f of ["wave", "pw", "shape", "shapeamt", "fold", "tableA", "tableB", "tablemix", "position", "phase"]) useTopic("p" + idx(`osc${o}.${f}`));
  useTopic("tables");
  const cache = useRef<{ key: string; d: Float32Array }>({ key: "", d: new Float32Array(2) });
  const names = ["pw", "shapeamt", "fold", "tablemix", "position"].map((f) => idx(`osc${o}.${f}`));
  const base = names.map((i) => store.get(i)).join() + ["wave", "shape", "tableA", "tableB", "phase"].map((f) => store.get(idx(`osc${o}.${f}`))).join() + store.version("tables");
  const on = store.get(idx(`osc${o}.on`)) > 0.5;
  // wavetables show all their frames in depth with the current position lit; other waves show the effect of shaping in depth
  const wt = store.get(idx(`osc${o}.wave`)) === 6, tA = store.get(idx(`osc${o}.tableA`)), tB = store.get(idx(`osc${o}.tableB`)), mix = store.get(idx(`osc${o}.tablemix`)), tables = store.version("tables");
  const back = useMemo(() => wt ? Array.from({ length: 18 }, (_, k) => { const a = viewTable(tA, k / 17, 96), b = mix > 0.01 ? viewTable(tB, k / 17, 96) : a; return a.map((v, i) => v + (b[i] - v) * mix); }) : [], [wt, tA, tB, mix, tables]);
  const ref = useCanvas((c, w, h) => {
    const s = store.values.slice(); let key = base;
    if (audio.meta(2) > 0) for (const i of names) { const l = audio.live(i); if (l !== null) { s[i] = P[i].min + (P[i].max - P[i].min) * l; key += "|" + l.toFixed(2); } }
    if (cache.current.key !== key) cache.current = { key, d: viewOsc(s, o - 1, 192) };
    const d = cache.current.d;
    if (wt) { const pos = s[idx(`osc${o}.position`)], k = Math.round(pos * 17), rows: ArrayLike<number>[] = back.slice(); rows[k] = d.map((v) => v * 0.8); ridges(c, w, h, rows, { lit: k, amp: 0.17, dim: !on }); }
    else ridges(c, w, h, Array.from({ length: 11 }, (_, k) => d.map((v) => v * (0.35 + 0.5 * (k / 10)))), { lit: 10, amp: 0.22, dim: !on });
  }, true, [base, on]);
  return <canvas ref={ref} className="wave-view" role="img" aria-label={`Waveform of oscillator ${o}`} />;
}

const RATIOS = [0.25, 0.5, 0.75, 1, 1.5, 2, 2.5, 3, 3.5, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16];
/** The Operator source has a ratio of its own; another oscillator shows the ratio its tuning gives. */
function Ratio({ o }: { o: number }) {
  const [src] = useParam(`osc${o}.source`);
  for (const k of [1, 2, 3]) for (const f of ["octave", "coarse", "fine"]) useTopic("p" + idx(`osc${k}.${f}`));
  useTopic("p" + idx("sub.octave"));
  if (src === 5) return <Knob id={`osc${o}.ratio`} label="FM Ratio" snap={RATIOS} title="Modulator pitch relative to this oscillator. Snaps to musical ratios; hold Shift to set it freely." />;
  const at = (k: number) => store.get(idx(`osc${k}.octave`)) + (store.get(idx(`osc${k}.coarse`)) + store.get(idx(`osc${k}.fine`)) / 100) / 12;
  const from = src < 3 ? at(src + 1) : src === 3 ? store.get(idx("sub.octave")) : NaN, r = Math.pow(2, from - at(o));
  return <div className="knob readout" title="Set by the tuning of the source. Choose the Operator source to set a ratio directly."><b>{Number.isNaN(r) ? "noise" : r < 10 ? r.toFixed(2) : r.toFixed(1)}</b><span className="knob-name">FM Ratio</span><button className="value" onClick={() => store.edit(() => store.setId(`osc${o}.source`, 5))}>Operator</button></div>;
}
const WavePick = ({ o }: { o: number }) => { const [wave, setWave] = useParam(`osc${o}.wave`), names = P[idx(`osc${o}.wave`)].choices!; return <div className="wave-pick" role="radiogroup" aria-label="Waveform">{WAVES.map((d, k) => <button key={k} role="radio" aria-checked={wave === k} aria-label={names[k]} title={names[k]} onClick={() => setWave(k)}><svg viewBox="0 0 24 24"><path d={d} /></svg></button>)}</div>; };

// ---- the parts of an oscillator that fold away while the sound does not use them
type Part = "table" | "warp" | "fm";
const PARTS: Record<Part, string[]> = { table: ["position", "tablemix"], warp: ["shape", "shapeamt", "fold", "pw"], fm: ["source", "sync", "fm", "pm", "am", "ring"] };
const folds: { of: unknown; open: Record<string, boolean> } = { of: null, open: {} }; // what was opened or closed by hand, for the preset being played
const got = (o: number, f: string) => store.get(idx(`osc${o}.${f}`));
const moved = (o: number, ...f: string[]) => { const to = f.map((n) => idx(`osc${o}.${n}`)); return store.routes().some((r) => to.includes(r.dst)); };
function uses(o: number, part: Part) {
  if (part === "table") return got(o, "wave") === 6;
  if (part === "warp") return got(o, "shape") > 0 || got(o, "fold") > 0.001 || got(o, "wave") === 4 || got(o, "wave") === 5 || moved(o, "shapeamt", "fold");
  return ["fm", "pm", "am", "ring", "sync"].some((f) => got(o, f) > 0.001) || moved(o, "fm", "pm", "am", "ring");
}
function isOpen(o: number, part: Part) {
  if (folds.of !== store.preset) { folds.of = store.preset; folds.open = {}; }
  const k = o + part, use = got(o, "on") > 0.5 && uses(o, part);
  if (use && part !== "table") folds.open[k] ??= true; // stays open when a knob comes back to zero under the hand
  return folds.open[k] ?? use;
}
const pc = (v: number) => Math.round(v * 100) + "%";
function summary(o: number, part: Part) {
  if (part === "table") return got(o, "wave") === 6 ? tables.playing(o, "tableA") : "Not used";
  if (part === "warp") { const w = got(o, "shape"); return [w > 0 && `${P[idx(`osc${o}.shape`)].choices![w]} ${pc(got(o, "shapeamt"))}`, got(o, "fold") > 0.001 && `Fold ${pc(got(o, "fold"))}`].filter(Boolean).join(", ") || "Off"; }
  return [["fm", "FM"], ["pm", "PM"], ["am", "AM"], ["ring", "Ring"]].filter(([f]) => got(o, f) > 0.001).map(([f, n]) => `${n} ${pc(got(o, f))}`).concat(got(o, "sync") > 0.5 ? ["Sync"] : []).join(", ") || "Off";
}
const TITLES: Record<Part, string> = { table: "Wavetable", warp: "Warp & fold", fm: "FM, ring & sync" };
type Folding = { open: Record<Part, boolean>; toggle: (p: Part) => void };
function useFolds(list: number[]): Folding[] {
  const [, again] = useState(0); useTopic("preset"); useTopic("mods"); useTopic("tables");
  for (const o of [1, 2, 3]) for (const f of ["on", "wave", ...PARTS.warp, ...PARTS.fm]) useTopic("p" + idx(`osc${o}.${f}`));
  return list.map((o) => ({ open: { table: isOpen(o, "table"), warp: isOpen(o, "warp"), fm: isOpen(o, "fm") }, toggle: (p) => { folds.open[o + p] = !isOpen(o, p); again((n) => n + 1); } }));
}

function OscPod({ o, fold }: { o: number; fold: Folding }) {
  const id = (f: string) => `osc${o}.${f}`, wide = useWide();
  const [wave] = useParam(id("wave")), [shape] = useParam(id("shape")), [uni] = useParam(id("unison"));
  const [draw, setDraw] = useState<{ slot: number; file?: File } | null>(null), open = (file?: File) => setDraw({ slot: slotFor(o), file }), [browse, setBrowse] = useState<Side | null>(null), edit = () => { setBrowse(null); open(); }, drop = useDrop(open), wt = wave === 6;
  const editor = draw !== null ? <WavetableEditor slot={draw.slot} file={draw.file} osc={o} onClose={() => setDraw(null)} onBrowse={() => { setDraw(null); setBrowse("tableA"); }} /> : browse && <TableBrowser osc={o} side={browse} onClose={() => setBrowse(null)} onStudio={edit} />;
  const pick = (side: Side) => <TablePick osc={o} side={side} label={side === "tableA" ? "Table A" : "Table B"} short={wide} onOpen={() => setBrowse(side)} />;
  const pulse = wave === 4 || wave === 5, voices = uni > 1 || moved(o, "detune", "spread");
  const unison = voices && <><Knob id={id("detune")} idle={uni < 2} title="Needs two or more unison voices" /><Knob id={id("spread")} idle={uni < 2} title="Needs two or more unison voices" /></>;
  /** the line that opens a part, and closes it again */
  const line = (p: Part) => <button className="fold-line" aria-expanded={fold.open[p]} aria-label={`${TITLES[p]} of oscillator ${o}`} onClick={() => fold.toggle(p)}><Icon name={fold.open[p] ? "up" : "down"} /><b>{TITLES[p]}</b>{!fold.open[p] && <span>{summary(o, p)}</span>}</button>;
  if (wide) {
    const studio = <button className="from-sample" title="Wavetable studio: draw, compute, layer, or cut a sample into frames. You can also drop a file anywhere on this oscillator." aria-label="Wavetable studio" onClick={edit}><Icon name="draw" />Studio</button>;
    return (
      <Pod title={`Oscillator ${o}`} on={id("on")} className="osc" drop={drop.props}>
        <DropHint show={drop.over} />
        <div className="osc-top"><WaveView o={o} /><div className="osc-tune"><Stepper id={id("octave")} label="Octave" /><Stepper id={id("coarse")} label="Semitones" /><Stepper id={id("unison")} label="Unison" /></div></div>
        <WavePick o={o} />
        <div className="osc-main"><Knob id={id("level")} /><Knob id={id("pan")} /><Knob id={id("fine")} />{unison}<Knob id={id("phase")} label="Phase" /><Knob id={id("phaserand")} label={voices ? "Rnd Ph." : "Rnd Phase"} title="Random phase. 0%: every note starts at the same phase, for a steady sub and kick" /></div>
        <div className="parts">
          {fold.open.table ? <div className="tray wt-tray"><div>{line("table")}{pick("tableA")}{pick("tableB")}</div><Knob id={id("position")} label="WT Pos" idle={!wt} title="Wavetable position" /><Knob id={id("tablemix")} label="A/B Morph" idle={!wt} title="Morph from table A to table B" />{studio}</div> : <div className="folded">{line("table")}{studio}</div>}
          {fold.open.warp ? <div className="tray"><div>{line("warp")}<Choice id={id("shape")} label="Warp" /></div>{shape > 0 && <Knob id={id("shapeamt")} label="Amount" />}<Knob id={id("fold")} label="Fold" />{pulse && <Knob id={id("pw")} label="Width" title="Pulse width" />}</div> : <div className="folded">{line("warp")}</div>}
          {fold.open.fm ? <div className="tray fm"><div>{line("fm")}<Choice id={id("source")} label="FM from" /><Toggle id={id("sync")} label="Sync" /></div><Ratio o={o} /><Knob id={id("fm")} label="FM Depth" /><Knob id={id("pm")} label="PM" /><Knob id={id("am")} label="AM" /><Knob id={id("ring")} label="Ring" /></div> : <div className="folded">{line("fm")}</div>}
        </div>
        {editor}
      </Pod>
    );
  }
  return (
    <Pod title={`Oscillator ${o}`} on={id("on")} className="osc" drop={drop.props}>
      <DropHint show={drop.over} />
      <WaveView o={o} />
      <WavePick o={o} />
      {wt && <div className="table-box">
        {pick("tableA")}{pick("tableB")}
        <Row><Knob id={id("position")} label="WT Position" size="l" /><Knob id={id("tablemix")} label="A/B Morph" /></Row>
      </div>}
      <div className="two"><button className="soft import" onClick={() => setBrowse("tableA")}><Icon name="open" />Wavetables</button><button className="soft import" onClick={edit}><Icon name="draw" />Studio & samples</button></div>
      {editor}
      <Row><Knob id={id("level")} size="l" /><Knob id={id("pan")} size="l" /><Knob id={id("fine")} size="l" /></Row>
      <Row className="steppers"><Stepper id={id("octave")} /><Stepper id={id("coarse")} /><Stepper id={id("unison")} /></Row>
      <Row>{unison}<Knob id={id("phase")} /><Knob id={id("phaserand")} label="Rnd Phase" /></Row>
      <div className="part">{line("warp")}{fold.open.warp && <div><Row><Choice id={id("shape")} label="Warp" />{shape > 0 && <Knob id={id("shapeamt")} label="Amount" />}<Knob id={id("fold")} label="Wavefold" />{pulse && <Knob id={id("pw")} label="Pulse W." />}</Row></div>}</div>
      <div className="part">{line("fm")}{fold.open.fm && <div><Row><Choice id={id("source")} label="Source" /><Ratio o={o} /><Toggle id={id("sync")} /></Row>
        <Row><Knob id={id("fm")} label="FM Depth" /><Knob id={id("pm")} /><Knob id={id("am")} /><Knob id={id("ring")} /></Row></div>}</div>
    </Pod>
  );
}
const SubPod = () => <Pod title="Sub" className="sub"><Row><Choice id="sub.wave" label="Wave" /><Stepper id="sub.octave" label="Octave" /></Row><Row><Knob id="sub.level" size="l" label="Level" /><Knob id="sub.phase" label="Phase" /><Toggle id="sub.direct" label="Skip filters" /></Row></Pod>;
const NoisePod = () => <Pod title="Noise" className="noise"><Row><Choice id="noise.type" label="Type" /></Row><Row><Knob id="noise.level" size="l" label="Level" /><Knob id="noise.tone" label="Tone" /><Knob id="noise.width" label="Width" /></Row></Pod>;
const VoicePod = () => <Pod title="Voice"><Row><Choice id="voice.mode" label="Mode" /></Row><Row><Knob id="voice.pitch" /><Knob id="voice.glide" /><Knob id="voice.drift" /><Knob id="voice.velsens" /></Row></Pod>;
const TunePod = () => <Pod title="Voice"><Row><Knob id="voice.pitch" /><Knob id="voice.drift" /><Knob id="voice.velsens" label="Velocity" /></Row></Pod>;

export function OscView() {
  const wide = useWide(), [sel, setSel] = useState(1);
  for (const o of [1, 2, 3]) useTopic("p" + idx(`osc${o}.on`));
  // the three oscillators share their heights, so that the same knob stays on the same line
  const fold = useFolds([1, 2, 3]), most = Math.max(...fold.map((f) => +f.open.table + +f.open.warp + +f.open.fm));
  if (wide) return <div className={"rack osc-rack open" + most}>{[1, 2, 3].map((o) => <OscPod key={o} o={o} fold={fold[o - 1]} />)}<div className="column"><SubPod /><NoisePod /><TunePod /></div></div>;
  return <>
    <div className="subtabs" role="tablist">{["Osc 1", "Osc 2", "Osc 3", "Sub & noise"].map((n, k) => <button key={n} role="tab" aria-selected={sel === k + 1} onClick={() => setSel(k + 1)}>{k < 3 && <i className={store.get(idx(`osc${k + 1}.on`)) > 0.5 ? "lit" : ""} />}{n}</button>)}</div>
    {sel <= 3 ? <OscPod key={sel} o={sel} fold={fold[sel - 1]} /> : <><SubPod /><NoisePod /><VoicePod /></>}
  </>;
}
