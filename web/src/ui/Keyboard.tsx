import { useEffect, useRef, useState } from "react";
import { audio, plugin } from "../engine/audio";
import { idx, noteName } from "../engine/core";
import { store, useParam, useTopic } from "../state/store";
import { alive, onAlive, tint } from "./alive";
import { stage } from "./frame";

export const Octave = ({ oct, setOct }: { oct: number; setOct: (f: (o: number) => number) => void }) => <div className="oct"><button aria-label="Octave up" onClick={() => setOct((o) => o + 1)}>+</button><span>{noteName(oct * 12)}</span><button aria-label="Octave down" onClick={() => setOct((o) => o - 1)}>−</button></div>;

/** What a key does: one note, or the 16-step pattern transposed to that key. */
export function KeyMode() {
  const [on] = useParam("seq.on"), [mode] = useParam("seq.mode"), pattern = on > 0.5 && mode > 0.5;
  const pick = (p: boolean) => store.edit(() => { if (p) store.set(idx("seq.on"), 1); store.set(idx("seq.mode"), p ? 1 : 0); });
  return <div className="key-mode" role="radiogroup" aria-label="What a key plays"><button role="radio" aria-checked={!pattern} title="One key plays one note" onClick={() => pick(false)}>Notes</button><button role="radio" aria-checked={pattern} title="Hold a key to run the 16-step pattern from that note" onClick={() => pick(true)}>Pattern</button></div>;
}

/** One light per key, over the piano: velocity and envelope of its notes, spilling a little on its neighbours. Nothing is drawn while no key shines. */
function KeyLights({ first, count }: { first: number; count: number }) {
  const ref = useRef<HTMLCanvasElement>(null);
  useEffect(() => {
    const el = ref.current!, c = el.getContext("2d")!; let w = 0, h = 0, r = 1, clear = true, keys: { n: number; x: number; w: number; h: number; black: boolean }[] = [];
    const fit = () => { const box = el.parentElement!; r = Math.min(2, (devicePixelRatio || 1) * stage.scale); w = box.clientWidth; h = box.clientHeight; el.width = Math.max(1, w * r); el.height = Math.max(1, h * r);
      keys = [...box.querySelectorAll<HTMLElement>("[data-note]")].map((k) => { const black = k.className.includes("black"); return { n: +k.dataset.note!, x: k.offsetLeft - (black ? k.offsetWidth / 2 : 0), w: k.offsetWidth, h: k.offsetHeight, black }; }); clear = false; };
    fit(); const ro = new ResizeObserver(fit); ro.observe(el.parentElement!); addEventListener("stage", fit);
    const stop = onAlive(() => {
      if (alive.dark && clear) return;
      c.setTransform(r, 0, 0, r, 0, 0); c.globalCompositeOperation = "source-over"; c.clearRect(0, 0, w, h); clear = alive.dark; if (clear) return;
      const power = 0.35 + 0.65 * alive.set.keys, col = alive.set.colour;
      for (const pass of [false, true]) {
        if (pass) { c.globalCompositeOperation = "destination-out"; c.fillStyle = "rgba(0,0,0,.82)"; for (const k of keys) if (k.black) c.fillRect(k.x, 0, k.w, k.h); } // the black keys stand in front of the light
        c.globalCompositeOperation = "lighter";
        for (const k of keys) { const v = k.black === pass ? Math.min(1, alive.keys[k.n]) * power : 0; if (v <= 0) continue;
          const t = tint(k.n, col), m = k.x + k.w / 2, reach = k.w * (pass ? 2.2 : 2.4), y = k.h * 0.92, halo = c.createRadialGradient(m, y, 0, m, y, reach);
          halo.addColorStop(0, `rgba(${t},${0.3 * v})`); halo.addColorStop(0.45, `rgba(${t},${0.12 * v})`); halo.addColorStop(1, `rgba(${t},0)`); c.fillStyle = halo; c.fillRect(m - reach, 0, reach * 2, h);
          const g = c.createLinearGradient(0, 0, 0, k.h); g.addColorStop(0, `rgba(${t},${0.05 * v})`); g.addColorStop(0.55, `rgba(${t},${0.34 * v})`); g.addColorStop(0.93, `rgba(${t},${0.95 * v})`); g.addColorStop(1, `rgba(${t},${0.7 * v})`); c.fillStyle = g; c.fillRect(k.x + 1, 0, k.w - 2, k.h - 1);
          c.fillStyle = `rgba(235,255,248,${0.55 * v * v})`; c.fillRect(k.x + k.w * 0.2, k.h - 4, k.w * 0.6, 1.5); }
      }
    });
    return () => { stop(); ro.disconnect(); removeEventListener("stage", fit); };
  }, [first, count]);
  return <canvas ref={ref} className="key-lights" aria-hidden="true" />;
}

const BLACK = new Set([1, 3, 6, 8, 10]);
/** `lead`: octaves between the first key shown and the one under the letter A. */
export function Keyboard({ octaves, oct, setOct, lead = 0 }: { octaves: number; oct: number; setOct: (f: (o: number) => number) => void; lead?: number }) {
  const held = useRef(new Map<number, number>()), [down, setDown] = useState<Set<number>>(new Set());
  useTopic("ui"); const lit = alive.set.on && alive.set.piano;
  const first = oct * 12, notes = Array.from({ length: octaves * 12 + 1 }, (_, k) => first + k), whites = notes.filter((n) => !BLACK.has(n % 12));
  const press = (id: number, n: number | null, v: number) => {
    const old = held.current.get(id);
    if (old === n) return;
    if (n !== null) { audio.noteOn(n, v); held.current.set(id, n); alive.held.set(n, (0.25 + 0.75 * v) * 0.6); }
    if (old !== undefined) { if (![...held.current].some(([k, m]) => k !== id && m === old)) audio.noteOff(old); if (n === null) held.current.delete(id); }
    if (old !== undefined && ![...held.current.values()].includes(old)) alive.held.delete(old);
    setDown(new Set(held.current.values()));
  };
  const at = (e: React.PointerEvent) => {
    const el = document.elementFromPoint(e.clientX, e.clientY) as HTMLElement | null, n = el?.dataset.note;
    if (n === undefined) return null;
    const r = el!.getBoundingClientRect();
    return { n: +n, v: Math.min(1, 0.45 + (0.55 * (e.clientY - r.top)) / r.height) };
  };
  useEffect(() => {
    const map: Record<string, number> = { KeyA: 0, KeyW: 1, KeyS: 2, KeyE: 3, KeyD: 4, KeyF: 5, KeyT: 6, KeyG: 7, KeyY: 8, KeyH: 9, KeyU: 10, KeyJ: 11, KeyK: 12, KeyO: 13, KeyL: 14, KeyP: 15, Semicolon: 16 };
    const typing = (e: KeyboardEvent) => /INPUT|SELECT|TEXTAREA/.test((e.target as HTMLElement).tagName);
    const d = (e: KeyboardEvent) => {
      if (e.repeat || e.metaKey || e.ctrlKey || e.altKey || typing(e)) return;
      if (e.code === "KeyZ") return setOct((o) => o - 1);
      if (e.code === "KeyX") return setOct((o) => o + 1);
      const k = map[e.code]; if (k !== undefined) press(1000 + k, first + lead * 12 + k, 0.85);
    };
    const u = (e: KeyboardEvent) => { const k = map[e.code]; if (k !== undefined && held.current.has(1000 + k)) press(1000 + k, null, 0); };
    const blur = () => { for (const id of [...held.current.keys()]) press(id, null, 0); };
    addEventListener("keydown", d); addEventListener("keyup", u); addEventListener("blur", blur);
    return () => { removeEventListener("keydown", d); removeEventListener("keyup", u); removeEventListener("blur", blur); };
  }, [first]);
  useEffect(() => { // hardware MIDI, where the browser offers it: asked on the first touch, never in the plugin (the host sends the notes)
    let access: any; const nav = navigator as any;
    if (plugin || !nav.requestMIDIAccess) return;
    const msg = (e: any) => { const [s, a, b] = e.data, t = s & 0xf0; if (t === 0x90 && b) audio.noteOn(a, b / 127); else if (t === 0x80 || t === 0x90) audio.noteOff(a); else if (t === 0xe0) audio.bend(((b << 7) + a - 8192) / 8192); else if (t === 0xb0 && a === 1) audio.wheel(b / 127); };
    const ask = () => nav.requestMIDIAccess().then((m: any) => { access = m; const bind = () => m.inputs.forEach((i: any) => (i.onmidimessage = msg)); bind(); m.onstatechange = bind; }, () => {});
    addEventListener("pointerdown", ask, { once: true });
    return () => { removeEventListener("pointerdown", ask); access?.inputs.forEach((i: any) => (i.onmidimessage = null)); };
  }, []);
  return (
    <div className="keyboard">
      <div className={"keys" + (lit ? " lit" : "")} onPointerDown={(e) => { const k = at(e); if (k) { (e.target as HTMLElement).releasePointerCapture?.(e.pointerId); press(e.pointerId, k.n, k.v); } }}
        onPointerMove={(e) => { if (held.current.has(e.pointerId)) { const k = at(e); if (k) press(e.pointerId, k.n, k.v); } }}
        onPointerUp={(e) => held.current.has(e.pointerId) && press(e.pointerId, null, 0)} onPointerCancel={(e) => held.current.has(e.pointerId) && press(e.pointerId, null, 0)} onPointerLeave={(e) => held.current.has(e.pointerId) && press(e.pointerId, null, 0)}>
        {whites.map((n) => <i key={n} data-note={n} className={"white" + (down.has(n) ? " down" : "")}>{n % 12 === 0 && <span>{noteName(n)}</span>}</i>)}
        {notes.filter((n) => BLACK.has(n % 12)).map((n) => <i key={n} data-note={n} className={"black" + (down.has(n) ? " down" : "")} style={{ left: `${(whites.filter((w) => w < n).length / whites.length) * 100}%`, width: `${62 / whites.length}%` }} />)}
        {lit && <KeyLights first={first} count={notes.length} />}
      </div>
    </div>
  );
}
