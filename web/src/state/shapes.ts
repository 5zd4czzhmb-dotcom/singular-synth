// The small picture of a sound: taken from its preview. Factory sounds were measured on the engine (presets/src/shapes.py); a sound of one's own is drawn from its envelope.
import json from "../../../presets/shapes.json";
import { P, idx } from "../engine/core";
import { roleOf, type Preset } from "./presets";

const measured = json as Record<string, string>, N = 56;
/** one colour per family of sounds */
export const FAMILY: Record<string, string> = { Bass: "#5ff0b6", Kicks: "#ffb566", Leads: "#c3e86b", Sequences: "#f5de6c", Synths: "#6cb8ff", Percussion: "#ff8f78", Textures: "#4fd3d8", FX: "#b09cff", Atmospheres: "#ef9bd0" };
export const tintOf = (p: { category: string }) => FAMILY[roleOf(p)] ?? "#9babab";

function fromEnvelope(p: Preset) {
  const v = (id: string) => { const x = p.params[id]; return typeof x === "number" ? x : P[idx(id)].def; };
  const a = v("env1.attack"), d = v("env1.decay"), s = v("env1.sustain"), r = v("env1.release"), hold = Math.max(0.5, a + d * 0.5), all = Math.min(6, hold + Math.min(2, r));
  return Array.from({ length: N }, (_, k) => { const t = ((k + 0.5) / N) * all, at = (u: number) => (u < a ? u / Math.max(a, 1e-4) : s + (1 - s) * Math.exp((-3 * (u - a)) / Math.max(d, 1e-3))); return (t < hold ? at(t) : at(hold) * Math.exp((-3 * (t - hold)) / Math.max(r, 1e-3))) * (0.82 + 0.18 * Math.abs(Math.sin(k * 2.4))); });
}
const paths = new WeakMap<Preset, string>();
/** an SVG path in a box of 112 x 24 */
export function shapePath(p: Preset, own: boolean) {
  let d = paths.get(p); if (d) return d;
  const m = own ? undefined : measured[p.category + "/" + p.name], at = (k: number) => 12 - (parseInt(m![k], 36) / 17.5 - 1) * 11.5;
  d = (m ? Array.from({ length: N }, (_, k) => [at(k * 2 + 1), at(k * 2)]) : fromEnvelope(p).map((v) => [12 - v * 11.5, 12 + v * 11.5])).map(([y0, y1], k) => `M${k * 2 + 1} ${Math.min(y0, (y0 + y1) / 2 - 0.6).toFixed(1)}V${Math.max(y1, (y0 + y1) / 2 + 0.6).toFixed(1)}`).join("");
  paths.set(p, d); return d;
}
