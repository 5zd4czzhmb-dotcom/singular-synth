// The Atmospheric Engine: an environment grown out of whatever is played.
import { useRef } from "react";
import { audio } from "../engine/audio";
import { idx } from "../engine/core";
import { store, useParam } from "../state/store";
import { Knob } from "../ui/Knob";
import { Pod, Row } from "../ui/controls";
import { Portal, usePortal } from "../ui/Portal";
import { COLORS, reducedMotion, useCanvas, useWide } from "../ui/frame";
import { Activate, Characters } from "./Psyche";

const MOODS: [string, string][] = [["Forest", "Night woods and insects"], ["Deep", "Drones under the roots"], ["Organic", "Breathing, living matter"], ["Alien", "Glassy, inharmonic sky"], ["Dark", "Heavy fog, little light"], ["Mystical", "Tuned bells, long halos"], ["Chaotic", "Restless swarms, wind"], ["Experimental", "Stretched, broken space"]];
// how the ridges of the landscape are drawn: roughness, spikes, tilt of the light
const SHAPE = [[0.5, 0.75], [0.2, 0.15], [0.35, 0.35], [0.3, 1], [0.6, 0.5], [0.12, 0.3], [1, 0.8], [0.8, 0.1]];
const wave = (x: number, s: number, rough: number) => Math.sin(x * 2.1 + s) * 0.5 + Math.sin(x * 4.7 + s * 2.3) * 0.28 + Math.sin(x * 11.3 + s * 5.1) * 0.22 * rough;
const live = (id: string) => { const i = idx(id), v = audio.meta(2) > 0 ? audio.live(i) : null; return v ?? store.get(i); };

/** The portal; each spark above it is a grain at work. */
function Place() {
  const [on] = useParam("atmos.on"), [mood] = useParam("atmos.character"), [ok, missing] = usePortal(), was = useRef(0), sparks = useRef<{ x: number; y: number; life: number; v: number }[]>([]), clean = useRef(false);
  const ref = useCanvas((c, w, h, t) => {
    const dt = Math.min(0.1, (t - was.current) / 1000), s = sparks.current, alive = on > 0.5 && !reducedMotion() ? Math.min(40, audio.meta(20)) : 0; was.current = t;
    while (s.length < alive) s.push({ x: Math.random(), y: 0.2 + Math.random() * 0.75, life: 1, v: 0.35 + Math.random() }); if (!s.length && clean.current) return;
    c.clearRect(0, 0, w, h); clean.current = !s.length; const move = live("atmos.movement");
    for (const q of s) { q.life -= dt * q.v * 1.1; q.x += dt * 0.05 * (0.5 - q.x) * -(1 + 3 * move); q.y -= dt * 0.05 * q.v; const a = Math.sin(Math.PI * Math.max(0, q.life)), col = q.v > 1.05 ? COLORS.violet : q.v > 0.7 ? COLORS.alt : COLORS.osc, r = 1 + 1.3 * a, g = c.createRadialGradient(q.x * w, q.y * h, 0, q.x * w, q.y * h, r * 5); g.addColorStop(0, "#d6fff0"); g.addColorStop(0.2, col); g.addColorStop(1, "transparent"); c.globalAlpha = a * 0.9; c.fillStyle = g; c.fillRect(q.x * w - r * 5, q.y * h - r * 5, r * 10, r * 10); }
    c.globalAlpha = 1; sparks.current = s.filter((q) => q.life > 0);
  }, true, [on]);
  return ok ? <div className="mandala place"><Portal on={on > 0.5} mood={mood} onMissing={missing} /><canvas ref={ref} aria-hidden="true" /></div> : <Landscape />;
}

/** Without WebGL. Ridges in the mist: the light follows the level of the engine, each spark is a grain at work, the two moons are the filters. */
function Landscape() {
  const [on] = useParam("atmos.on"), [mood] = useParam("atmos.character"), heat = useRef(0), drift = useRef(0), was = useRef(0), sparks = useRef<{ x: number; y: number; life: number; v: number }[]>([]);
  const ref = useCanvas((c, w, h, t) => {
    const lit = on > 0.5, still = reducedMotion(), dt = Math.min(0.1, (t - was.current) / 1000); was.current = t;
    const g = (id: string) => (lit ? live("atmos." + id) : 0.25), dark = g("darkness"), move = g("movement"), space = g("space"), dens = g("density"), act = lit ? audio.meta(17) : 0;
    heat.current += (Math.min(1, act) - heat.current) * 0.1; if (!still) drift.current += dt * (lit ? 0.04 + 0.5 * g("speed") * (0.3 + move) : 0); const [rough, spikes] = SHAPE[mood], d = drift.current, k = heat.current;
    const sky = c.createLinearGradient(0, 0, 0, h); sky.addColorStop(0, "#0a0f12"); sky.addColorStop(0.62, lit ? `rgba(${40 + 50 * (1 - dark)},${84 + 60 * (1 - dark)},${110 + 20 * (1 - dark)},${0.32 + 0.4 * k})` : "#131b1f"); sky.addColorStop(1, "#0a0f12"); c.fillStyle = sky; c.fillRect(0, 0, w, h);
    [[0.3, COLORS.osc, 18], [0.7, COLORS.violet, 19]].forEach(([x, col, m]) => { const v = lit ? audio.meta(m as number) : 0.5, r = 8 + 26 * space, cx = (x as number) * w, cy = h * (0.62 - 0.46 * v), gl = c.createRadialGradient(cx, cy, 0, cx, cy, r * 3.4); gl.addColorStop(0, lit ? "#f1fff8" : "#41504f"); gl.addColorStop(0.14, lit ? (col as string) : "#2c3836"); gl.addColorStop(1, "transparent"); c.globalAlpha = lit ? 0.35 + 0.5 * k : 0.3; c.fillStyle = gl; c.fillRect(cx - r * 4, cy - r * 4, r * 8, r * 8); c.globalAlpha = 1; });
    const layers = 7;
    for (let l = 0; l < layers; l++) {
      const f = l / (layers - 1), base = h * (0.46 + 0.5 * f), high = h * (0.07 + 0.1 * (1 - f)) * (0.7 + 0.6 * move), at = (x: number) => { const u = (x / w) * (3.2 - f) + d * (0.35 + f) * (l % 2 ? 1 : -0.7) + l * 9.7, tree = Math.pow(Math.abs(Math.sin(u * 17.3 + Math.sin(u * 5) * 2)), 7) * spikes; return base - wave(u, l * 1.7, rough) * high - tree * h * 0.085 * (0.5 + 0.7 * f) - k * 8 * (1 - f); };
      c.beginPath(); c.moveTo(0, h); for (let x = 0; x <= w; x += 3) c.lineTo(x, at(x)); c.lineTo(w, h); c.closePath();
      const body = c.createLinearGradient(0, base - high * 2, 0, h); body.addColorStop(0, `rgba(${14 + 14 * (1 - f)},${24 + 30 * (1 - f)},${28 + 28 * (1 - f)},.96)`); body.addColorStop(1, "#090d10"); c.fillStyle = body; c.fill();
      c.beginPath(); for (let x = 0; x <= w; x += 3) c[x ? "lineTo" : "moveTo"](x, at(x)); const col = !lit ? "#3d4e4d" : l % 3 === 1 ? COLORS.alt : l % 3 === 2 ? COLORS.violet : COLORS.osc; c.strokeStyle = col; c.globalAlpha = lit ? 0.25 + 0.6 * Math.max(k, 0.15) * (0.4 + 0.6 * f) : 0.4; c.lineWidth = 1.2; c.shadowColor = col; c.shadowBlur = lit ? 4 + 12 * k : 0; c.stroke(); c.shadowBlur = 0; c.globalAlpha = 1;
      if (l < layers - 1) { const mist = c.createLinearGradient(0, base - high, 0, base + h * 0.12); mist.addColorStop(0, "transparent"); mist.addColorStop(0.6, `rgba(170,225,212,${lit ? 0.03 + 0.07 * dens * (1 - dark * 0.5) : 0.02})`); mist.addColorStop(1, "transparent"); c.fillStyle = mist; c.fillRect(0, base - high, w, h * 0.12 + high); }
    }
    const s = sparks.current, alive = lit && !still ? audio.meta(20) : 0; while (s.length < alive) s.push({ x: Math.random(), y: 0.3 + Math.random() * 0.62, life: 1, v: 0.35 + Math.random() }); 
    for (const q of s) { q.life -= dt * q.v * 1.3; q.x += dt * 0.03 * (q.v - 0.8) * (1 + 3 * move); const a = Math.sin(Math.PI * Math.max(0, q.life)); c.globalAlpha = a; c.fillStyle = q.v > 1 ? "#c9ffe6" : COLORS.osc; c.shadowColor = COLORS.osc; c.shadowBlur = 9; c.beginPath(); c.arc(q.x * w, (q.y - (1 - q.life) * 0.08) * h, 1.2 + 1.6 * a, 0, 7); c.fill(); } c.shadowBlur = 0; c.globalAlpha = 1;
    sparks.current = s.filter((q) => q.life > 0);
  }, true, [on, mood]);
  return <canvas ref={ref} className="mandala" role="img" aria-label="Movement of the Atmospheric Engine" />;
}

const K = ({ id, label, size, title }: { id: string; label: string; size?: "m" | "l" | "xl"; title: string }) => <Knob id={"atmos." + id} label={label} size={size} title={title} />;
export function AtmosView() {
  const wide = useWide();
  const look = <Pod className="psy-look"><Place /><Activate id="atmos.on" name="Atmospheric Engine" level={() => audio.meta(17)} /></Pod>;
  const main = (s: "l" | "xl") => <><K id="intensity" label="Intensity" size={s} title="How much of the environment is grown from the sound" /><K id="mix" label="Mix" size={s} title="From the dry sound to the environment alone" /></>;
  const matter = <><K id="density" label="Density" title="How many layers and events there are at once" /><K id="texture" label="Texture" title="Wind, noise and surface detail" /><K id="granular" label="Granular" title="Grains cut from the sound being played" /><K id="harmonic" label="Harmonics" title="Harmonic complexity: how rich the drones are" /><K id="organic" label="Organic" title="Living irregularity: small creatures, unsteady pitch and time" /></>;
  const place = <><K id="space" label="Space" title="Size of the place and distance" /><K id="reverb" label="Reverb" title="How much of the sound comes back from it" /><K id="darkness" label="Darkness" title="Closes the light: lower, duller, heavier" /><K id="width" label="Width" title="Stereo width. The lows stay in the centre" /><K id="keep" label="Keep Lows" title="Everything below this frequency stays untouched, so a kick or a bass remains solid" /></>;
  const motion = <><K id="movement" label="Movement" title="How far filters, layers and grains wander" /><K id="speed" label="Evolution" title="Evolution speed: from minutes to moments" /><K id="depth" label="Mod Depth" title="Depth of all the internal modulations" /></>;
  const moods = <Characters id="atmos.character" list={MOODS} />;
  if (wide) return <div className="rack atmos-page">{look}<div className="column"><Pod title="Character">{moods}</Pod><Pod title="Atmosphere" className="air"><div className="five">{main("l")}{motion}</div><div className="five">{matter}</div><div className="five">{place}</div></Pod></div></div>;
  return <>{look}<Pod title="Character">{moods}</Pod><Pod title="Atmosphere"><Row>{main("l")}</Row><Row>{motion}</Row></Pod><Pod title="Matter"><Row>{matter}</Row></Pod><Pod title="Place"><Row>{place}</Row></Pod></>;
}
