import { useEffect, useRef, useState } from "react";
import { audio, plugin } from "../engine/audio";
import { noteName } from "../engine/core";

const BLACK = new Set([1, 3, 6, 8, 10]);
export function Keyboard({ octaves }: { octaves: number }) {
  const [oct, setOct] = useState(3);
  const held = useRef(new Map<number, number>()), [down, setDown] = useState<Set<number>>(new Set());
  const first = oct * 12, notes = Array.from({ length: octaves * 12 + 1 }, (_, k) => first + k), whites = notes.filter((n) => !BLACK.has(n % 12));
  const press = (id: number, n: number | null, v: number) => {
    const old = held.current.get(id);
    if (old === n) return;
    if (n !== null) { audio.noteOn(n, v); held.current.set(id, n); }
    if (old !== undefined) { if (![...held.current].some(([k, m]) => k !== id && m === old)) audio.noteOff(old); if (n === null) held.current.delete(id); }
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
      if (e.code === "KeyZ") return setOct((o) => Math.max(0, o - 1));
      if (e.code === "KeyX") return setOct((o) => Math.min(7, o + 1));
      const k = map[e.code]; if (k !== undefined) press(1000 + k, first + k, 0.85);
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
      <div className="oct"><button aria-label="Octave plus" onClick={() => setOct(Math.min(8 - octaves, oct + 1))}>+</button><span>{noteName(first)}</span><button aria-label="Octave moins" onClick={() => setOct(Math.max(0, oct - 1))}>−</button></div>
      <div className="keys" onPointerDown={(e) => { const k = at(e); if (k) { (e.target as HTMLElement).releasePointerCapture?.(e.pointerId); press(e.pointerId, k.n, k.v); } }}
        onPointerMove={(e) => { if (held.current.has(e.pointerId)) { const k = at(e); if (k) press(e.pointerId, k.n, k.v); } }}
        onPointerUp={(e) => held.current.has(e.pointerId) && press(e.pointerId, null, 0)} onPointerCancel={(e) => held.current.has(e.pointerId) && press(e.pointerId, null, 0)} onPointerLeave={(e) => held.current.has(e.pointerId) && press(e.pointerId, null, 0)}>
        {whites.map((n) => <i key={n} data-note={n} className={"white" + (down.has(n) ? " down" : "")}>{n % 12 === 0 && <span>{noteName(n)}</span>}</i>)}
        {notes.filter((n) => BLACK.has(n % 12)).map((n) => <i key={n} data-note={n} className={"black" + (down.has(n) ? " down" : "")} style={{ left: `${(whites.filter((w) => w < n).length / whites.length) * 100}%`, width: `${62 / whites.length}%` }} />)}
      </div>
    </div>
  );
}
