// What the skull and the piano do with the sound. One reading per picture, shared by everything that moves; nothing here reaches the audio thread.
import { audio } from "../engine/audio";
import { onFrame, reducedMotion } from "./frame";

export type AliveSettings = { on: boolean; skull: boolean; jaw: number; eyes: number; squint: number; piano: boolean; keys: number; colour: number; smooth: number; branches: boolean; colours: boolean; bColour: number; bFlow: number; bGlow: number; bGrains: number; bSense: number; bVariety: number; bSmooth: number };
export const aliveDefaults = (): AliveSettings => ({ on: !reducedMotion(), skull: true, jaw: 0.6, eyes: 0.5, squint: 0.8, piano: true, keys: 0.6, colour: 0.5, smooth: 0.4,
  branches: true, colours: true, bColour: 0.6, bFlow: 0.4, bGlow: 0.5, bGrains: 0.35, bSense: 0.5, bVariety: 0.6, bSmooth: 0.5 });

/** jaw 0 to 1; squint: 0 eyes open, 1 a slit; light, low and high 0 to 1; keys: one level per MIDI note. */
export const alive = { set: aliveDefaults(), jaw: 0, squint: 0, light: 0, low: 0, high: 0, keys: new Float32Array(128), dark: true, /** keys under the fingers light up at once, before the engine answers */ held: new Map<number, number>() };

// 0 at the bottom of the range, 1 at the top, even steps in decibels: the way loudness is heard
const loud = (x: number, floor: number, top: number) => Math.max(0, Math.min(1, (20 * Math.log10(x + 1e-9) - floor) / (top - floor)));
let speed = 0, last = 0, mood = 0, frown = 0;
const STARE = 3; // seconds: how long the eyes stay narrow and the mouth open
let open = -1, again = false; const sounding = new Uint8Array(128); // since when the mouth is open, -1 when it is shut; whether a note is waiting for it to open again
const ages = new Float32Array(128); // for how long each note has been held, in seconds
function step(t: number) {
  const dt = Math.min(0.05, Math.max(0.001, (t - last) / 1000)), s = alive.set; last = t;
  const near = (a: number, b: number, up: number, down: number) => a + (b - a) * (1 - Math.exp(-dt / (b > a ? up : down)));
  const run = s.on && audio.running;
  // a note opens the mouth once; it stays open for three seconds, then shuts, whatever the notes and the level do meanwhile: the teeth never chatter.
  // A note that comes late in that time opens it again once it is shut, so music that goes on makes it breathe slowly
  let fresh = false; for (let n = 0; n < 128; n++) { const v = run ? audio.note(n) : 0; if (v > 0.3) { if (!sounding[n]) fresh = true; sounding[n] = 1; } else if (v < 0.2) sounding[n] = 0; }
  if (open >= 0) { open += dt; if (fresh && open > STARE / 2) again = true; if (open > STARE && alive.jaw < 0.01) open = -1; }
  if (open < 0 && run && (fresh || again)) { open = 0; again = false; } if (!run) { open = -1; again = false; }
  const want = s.skull && open >= 0 && open < STARE ? 0.9 : 0, w = 46 - 34 * s.smooth, k = w * (want ? 0.45 : 0.34); // a damped spring: it shuts more slowly than it opens
  speed += (k * k * (want - alive.jaw) - 2 * k * speed) * dt; alive.jaw += speed * dt;
  if (alive.jaw < 0.008 && want === 0) alive.jaw = speed = 0;
  alive.jaw = Math.max(0, Math.min(1.04, alive.jaw));
  const m = 0.6 + s.smooth;
  alive.light = near(alive.light, run ? loud(audio.meta(21), -46, -4) : 0, 0.03 * m, 0.22 * m);
  alive.low = near(alive.low, run ? loud(audio.meta(22), -40, -8) : 0, 0.09 * m, 0.4 * m);   // slow and deep
  alive.high = near(alive.high, run ? loud(audio.meta(23), -52, -18) : 0, 0.015 * m, 0.1 * m); // quick details
  // the eyes narrow while a note is held, and open again after three seconds even if it goes on; a new note can narrow them again.
  // Loud music that goes on brings them half way, for three seconds too, then leaves them in peace for a while
  const ramp = (x: number) => { const u = Math.max(0, Math.min(1, x)); return u * u * (3 - 2 * u); }, look = (age: number) => ramp((age - 0.25) / 1.1) * (1 - ramp((age - STARE) / 0.5));
  let stare = 0, held = 0; for (let n = 0; n < 128; n++) { ages[n] = run && audio.note(n) > 0.3 ? ages[n] + dt : 0; if (ages[n]) { held = Math.max(held, ages[n]); stare = Math.max(stare, look(ages[n])); } }
  mood = near(mood, run ? alive.light : 0, 2.2, 1.6);
  const heavy = held > 0.6 ? 0 : 0.5 * ramp((mood - 0.35) / 0.4); if (heavy > 0.1 || frown > 0) frown = frown > 12 ? 0 : frown + dt;
  alive.squint = near(alive.squint, run && s.skull ? Math.max(stare * (0.95 + 0.05 * Math.sin(t / 620)), heavy * (1 - ramp((frown - STARE) / 0.5))) * Math.min(1, s.squint * 1.25) : 0, 0.16 * m, 0.4 * m); if (alive.squint < 0.004) alive.squint = 0;
  let dark = true;
  for (let n = 0; n < 128; n++) {
    const target = run && s.piano ? Math.max(audio.note(n), alive.held.get(n) ?? 0) : 0;
    let v = alive.keys[n]; v = near(v, target, 0.012 + 0.03 * s.smooth, 0.06 + 0.22 * s.smooth); if (v < 0.004) v = 0;
    alive.keys[n] = v; if (v) dark = false;
  }
  alive.dark = dark;
}
let users = 0, stop = () => {};
/** Runs `draw` after the shared reading, as long as something on screen needs it. */
export function onAlive(draw: (t: number) => void) {
  if (!users++) stop = onFrame(step);
  const off = onFrame(draw);
  return () => { off(); if (!--users) stop(); };
}
/** The colours of the instrument, from turquoise to a little magenta; each note has its own. `amount` 0 keeps the mint of the interface. */
const HUES = [[63, 224, 205], [77, 240, 160], [86, 206, 255], [143, 116, 240], [74, 236, 200], [120, 150, 250], [90, 240, 170], [66, 214, 236], [170, 112, 228], [70, 230, 180], [104, 128, 246], [196, 108, 214]], MINT = [95, 240, 182];
export const tint = (note: number, amount: number) => { const h = HUES[note % 12]; return MINT.map((m, i) => Math.round(m + (h[i] - m) * Math.min(1, amount * 1.6))).join(","); };
