// Everything that stays under the hands: macros, modulation sources, wheels and keyboard.
import { useRef, useState } from "react";
import { audio } from "../engine/audio";
import { store, useTopic } from "../state/store";
import { Source } from "../views/Modulation";
import { Scope, Spectrum } from "./art";
import { Icon } from "./controls";
import { useWide } from "./frame";
import { KeyMode, Keyboard, Octave } from "./Keyboard";
import { Knob } from "./Knob";
import { MACROS } from "./macros";

function Wheel({ kind }: { kind: "pitch" | "mod" }) {
  const el = useRef<HTMLDivElement>(null);
  const put = (v: number) => { el.current!.style.setProperty("--v", String(kind === "pitch" ? (1 - v) / 2 : 1 - v)); el.current!.setAttribute("aria-valuenow", v.toFixed(2)); if (kind === "pitch") audio.bend(v); else audio.wheel(v); };
  const move = (e: React.PointerEvent) => { if (!e.currentTarget.hasPointerCapture(e.pointerId)) return; const r = e.currentTarget.getBoundingClientRect(), u = Math.max(0, Math.min(1, 1 - (e.clientY - r.top - 8) / (r.height - 16))); put(kind === "pitch" ? u * 2 - 1 : u); };
  const up = () => { if (kind === "pitch") put(0); };
  return <div ref={el} className={"wheel " + kind} role="slider" tabIndex={0} aria-label={kind === "pitch" ? "Pitch bend" : "Mod wheel"} aria-valuemin={kind === "pitch" ? -1 : 0} aria-valuemax={1} aria-valuenow={0} onPointerDown={(e) => { e.currentTarget.setPointerCapture(e.pointerId); move(e); }} onPointerMove={move} onPointerUp={up} onPointerCancel={up} onKeyDown={(e) => { const d = e.key === "ArrowUp" ? 0.1 : e.key === "ArrowDown" ? -0.1 : 0; if (d) { e.preventDefault(); put(Math.max(kind === "pitch" ? -1 : 0, Math.min(1, +el.current!.getAttribute("aria-valuenow")! + d))); } }}><i /></div>;
}
// [index in the engine's source table, short label]
const SOURCES: [number, string][] = [[1, "LFO 1"], [2, "LFO 2"], [3, "LFO 3"], [4, "LFO 4"], [5, "Env 1"], [6, "Env 2"], [7, "Env 3"], [8, "Env 4"], [9, "Random"], [10, "S&H"], [11, "Steps"], [12, "Velocity"], [13, "Key"], [14, "Note Rnd"], [15, "Accent"], [16, "Mod Wheel"], [17, "Pressure"]];
function Sources() {
  useTopic("armed");
  return <div className="sources"><span className="lead">{store.armed ? "Turn a knob to set the depth" : "Modulate"}</span>{SOURCES.map(([k, n]) => <Source key={k} k={k} label={n} />)}{store.armed > 0 && <button className="soft done" onClick={() => store.arm(store.armed)}>Done</button>}</div>;
}
const Macros = () => <div className="macros">{MACROS.map((m) => <Knob key={m} id={"macro." + m} />)}</div>;

/** Desktop: tools on one strip, then the piano on the full width of the window. */
function WideDock() {
  const octaves = 6, [oct, set] = useState(1), setOct = (f: (o: number) => number) => set((o) => Math.max(0, Math.min(8 - octaves, f(o))));
  return <footer className="dock"><Sources />
    <div className="strip"><div className="scopes"><Scope /><Spectrum /></div><Macros /><div className="wheels"><Wheel kind="pitch" /><Wheel kind="mod" /><span>Pitch</span><span>Mod</span></div><div className="key-tools"><Octave oct={oct} setOct={setOct} /><KeyMode /></div></div>
    <Keyboard octaves={octaves} oct={oct} setOct={setOct} lead={2} /></footer>;
}
function PhoneDock() {
  const [mode, setMode] = useState<"keys" | "macros" | "mod" | "">("keys"), [oct, set] = useState(3), setOct = (f: (o: number) => number) => set((o) => Math.max(0, Math.min(7, f(o))));
  const tab = (m: typeof mode, n: string) => <button aria-pressed={mode === m} onClick={() => setMode(mode === m ? "" : m)}>{n}</button>;
  return <footer className="dock"><div className="dock-tabs">{tab("keys", "Keyboard")}{tab("macros", "Macros")}{tab("mod", "Modulate")}<button className="fold" aria-label={mode ? "Fold" : "Unfold the keyboard"} onClick={() => setMode(mode ? "" : "keys")}><Icon name={mode ? "down" : "up"} /></button></div>
    {mode === "keys" && <div className="play-area"><Wheel kind="pitch" /><Wheel kind="mod" /><div className="key-tools"><Octave oct={oct} setOct={setOct} /><KeyMode /></div><Keyboard octaves={1} oct={oct} setOct={setOct} /></div>}{mode === "macros" && <Macros />}{mode === "mod" && <Sources />}</footer>;
}
export const Dock = () => (useWide() ? <WideDock /> : <PhoneDock />);
