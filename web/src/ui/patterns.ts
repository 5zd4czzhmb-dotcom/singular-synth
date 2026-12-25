// Time & Volume patterns: 32 cells, each holding the value at its left and right edge.
// Time is written as "which moment of the pattern is heard at position x"; the engine wants how far behind the present that is.
import { idx } from "../engine/core";
import { store, type SavedPattern } from "../state/store";

export const CELLS = 32;
export const LENGTHS = [1, 2, 4, 8, 16]; // beats, in the order of warp.length
export type Kind = "time" | "volume";
const EDGE = { time: ["t", "u"], volume: ["v", "w"] } as const;
export const cell = (kind: Kind, side: 0 | 1, k: number) => idx(`warp.${EDGE[kind][side]}${k + 1}`);

type Curve = (x: number) => number;
const noise = (k: number) => { const s = Math.sin(k * 127.1 + 11.7) * 43758.5453; return s - Math.floor(s); };
const SLICES = [0, 0, 1, 3, 2, 4, 4, 1], TRANCE = "1011011010110110";

/** name, length (index), what is heard at x (0..32), pitch mode (0 tape, 1 stretch) */
export const TIME: [string, number, Curve, number][] = [
  ["Straight", 2, (x) => x, 0],
  ["Stutter", 2, (x) => (x < 24 ? x : 24 + (x % 2)), 0],
  ["Stutter build", 2, (x) => (x < 16 ? x : x < 24 ? 16 + (x % 4) : x < 28 ? 16 + (x % 2) : 16 + (x % 1)), 0],
  ["Repeat beat", 2, (x) => x % 8, 0],
  ["Reverse", 2, (x) => (x < 16 ? x : 32 - x), 0],
  ["Reverse beats", 2, (x) => (x % 16 < 8 ? x : 2 * (x - (x % 8)) - x), 0],
  ["Scratch", 2, (x) => (x < 16 ? x : x - 5 * (0.5 - 0.5 * Math.cos((x - 16) * (Math.PI / 4)))), 0],
  ["Half speed", 2, (x) => x / 2, 0],
  ["Time stretch", 3, (x) => (x % 16) / 2 + x - (x % 16), 1],
  ["Tape stop", 2, (x) => (x < 24 ? x : x - (x - 24) ** 2 / 16), 0],
  ["Drag & rush", 2, (x) => (x < 16 ? x / 2 : 8 + (x - 16) * 1.5), 0],
  ["Slices", 2, (x) => SLICES[Math.floor(x / 4)] * 4 + (x % 4), 0],
  ["Glitch", 2, (x) => { const k = Math.floor(x / 2), d = noise(k), u = x % 2; return d < 0.4 ? x : d < 0.65 ? x - 2 * Math.ceil(noise(k + 40) * 3) : d < 0.85 ? k * 2 - u : k * 2 + (u % 0.5); }, 0],
];
export const VOLUME: [string, number, Curve][] = [
  ["Open", 2, () => 1],
  ["Pumping", 2, (x) => 0.04 + 0.96 * Math.min(1, (x % 8) / 6) ** 1.4],
  ["Gate 1/8", 2, (x) => (x % 4 < 2 ? 1 : 0)],
  ["Gate 1/16", 2, (x) => (x % 2 < 1 ? 1 : 0)],
  ["Rhythmic gate", 2, (x) => +TRANCE[Math.floor(x / 2)]],
  ["Slices", 2, (x) => 1 - 0.92 * ((x % 2) / 2) ** 0.7],
  ["Offbeat", 2, (x) => (x % 8 < 4 ? 0.06 : 1)],
  ["Swell", 3, (x) => (x / 32) ** 1.6],
  ["Fade out", 3, (x) => 1 - x / 32],
];
const near = 1e-4;
export function applyTime(n: number) {
  const [, length, heard, mode] = TIME[n];
  store.edit(() => {
    for (let k = 0; k < CELLS; k++) [near, 1 - near].forEach((e, side) => { const x = k + e, d = x - heard(x); store.set(cell("time", side as 0 | 1, k), Math.abs(d) < 0.01 ? 0 : d); });
    store.setId("warp.length", length); store.setId("warp.mode", mode); store.setId("warp.timeon", 1);
  });
}
export function applyVolume(n: number) {
  const [, , level] = VOLUME[n];
  store.edit(() => { for (let k = 0; k < CELLS; k++) [near, 1 - near].forEach((e, side) => store.set(cell("volume", side as 0 | 1, k), Math.round(level(k + e) * 1000) / 1000)); store.setId("warp.volumeon", 1); });
}
export function capture(name: string): SavedPattern {
  const values: number[] = [];
  for (const kind of ["time", "volume"] as const) for (const side of [0, 1] as const) for (let k = 0; k < CELLS; k++) values.push(Number(store.get(cell(kind, side, k)).toPrecision(5)));
  return { name, length: store.get(idx("warp.length")), values };
}
export function recall(p: SavedPattern) {
  store.edit(() => { let n = 0; for (const kind of ["time", "volume"] as const) for (const side of [0, 1] as const) for (let k = 0; k < CELLS; k++) store.set(cell(kind, side, k), p.values[n++] ?? (kind === "volume" ? 1 : 0)); store.setId("warp.length", p.length); });
}
/** moves the drawing sideways by whole grid steps */
export function rotate(kind: Kind, by: number) {
  const old = [0, 1].map((side) => Array.from({ length: CELLS }, (_, k) => store.get(cell(kind, side as 0 | 1, k))));
  store.edit(() => { for (let k = 0; k < CELLS; k++) for (const side of [0, 1] as const) store.set(cell(kind, side, k), old[side][(k - by + CELLS * 2) % CELLS]); });
}
export function dice(kind: Kind, step: number) {
  store.edit(() => {
    for (let k = 0; k < CELLS; k += step) {
      const r = Math.random(), back = step * Math.ceil(Math.random() * Math.min(4, k / step || 1));
      for (let j = 0; j < step; j++) {
        const pair = kind === "volume" ? (r < 0.5 ? [1, 1] : r < 0.7 ? [0, 0] : r < 0.9 ? [1 - (0.9 * j) / step, 1 - (0.9 * (j + 1)) / step] : [0.5, 0.5]) : r < 0.45 || k === 0 ? [0, 0] : r < 0.75 ? [back, back] : r < 0.9 ? [2 * j, 2 * (j + 1)] : [j / 2, (j + 1) / 2];
        store.set(cell(kind, 0, k + j), pair[0]); store.set(cell(kind, 1, k + j), pair[1]);
      }
    }
  });
}
