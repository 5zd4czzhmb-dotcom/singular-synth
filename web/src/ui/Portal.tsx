// The living place of the Atmospheric Engine: a portal of roots and cables between trees, mirrored like the skull above it. Drawn by the graphics card.
import { useEffect, useRef, useState } from "react";
import { audio } from "../engine/audio";
import { idx } from "../engine/core";
import { store } from "../state/store";
import { alive, onAlive } from "./alive";
import { reducedMotion, stage } from "./frame";

const VERTEX = `attribute vec2 p; varying vec2 uv; void main(){ uv = p; gl_Position = vec4(p * 2. - 1., 0., 1.); }`;
const FRAGMENT = `precision highp float; varying vec2 uv;
uniform vec4 size;  // ratio, travelled way, slow time, light 0..1
uniform vec4 heard; // level of the engine, lows, highs, loudness
uniform vec4 k1;    // density, texture, harmonics, organic
uniform vec4 k2;    // space, darkness, movement, width
uniform vec4 moon;  // the two filters 0..1, pulse of the geometry, turn of the geometry
uniform vec4 look;  // sides of the figure, twist, stretch of the roots, start on the road of colours
uniform vec4 look2; // sharpness of the roots, trees, figure, broken space
float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float noise(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * f * (f * (f * 6. - 15.) + 10.); return mix(mix(hash(i), hash(i + vec2(1.,0.)), f.x), mix(hash(i + vec2(0.,1.)), hash(i + vec2(1.,1.)), f.x), f.y); }
const mat2 TURN = mat2(.8, .6, -.6, .8);
float fbm(vec2 p) { float s = 0., a = .5; for (int i = 0; i < 4; i++) { s += a * noise(p); p = TURN * p * 2.03 + 7.1; a *= .5; } return s; }
// the same road of colours as the light in the branches of the skull
vec3 road(float t) {
  t = abs(fract(t * .5) * 2. - 1.) * 5.;
  vec3 c = mix(vec3(.05,.70,.38), vec3(.05,.84,.72), smoothstep(0.,1.,t)); c = mix(c, vec3(.10,.66,.95), smoothstep(1.,2.,t)); c = mix(c, vec3(.16,.32,.95), smoothstep(2.,3.,t));
  c = mix(c, vec3(.46,.20,.92), smoothstep(3.,4.,t)); return mix(c, vec3(.82,.18,.72), smoothstep(4.,5.,t));
}
void main() {
  vec2 p = (uv - .5) * 2.; p.x *= size.x; p.y += .06; p.x = abs(p.x) / (.78 + .4 * k2.w);
  float r = length(p) + 1e-3, a = atan(p.x, -p.y), way = size.y, slow = size.z;
  // roots: a warped map of the way into the portal; far things are small and close to the middle
  float deep = log(r) * (1.5 + 1.1 * k2.x);
  float jolt = look2.w * step(.72, noise(vec2(floor(deep * 5. + way * 2.), floor(slow * 1.5)))) * .35;
  vec2 u = vec2(a * (1.5 + .9 * k1.x) + look.y * deep + jolt, deep * look.z - way);
  vec2 bend = vec2(fbm(u * .9 + vec2(0., slow * .21)), fbm(u * .9 + vec2(5.2, 1.3 - slow * .17))) - .5;
  vec2 v = u + bend * (1.1 + 1.5 * k1.w + 1.1 * k2.z);
  float n = fbm(v * 1.35 + bend * 1.2), root = 1. - abs(n * 2. - .95) * look2.x; root = clamp(root, 0., 1.);
  float cable = smoothstep(.42, 1., root), edge = smoothstep(.80, .99, root);
  float ribs = .62 + .38 * sin((v.y * 2.4 + v.x) * 26.) * smoothstep(.25, .7, fbm(v * .7 + 3.));   // the ribbed cables of the instrument
  float m = fbm(v * 3.1 - bend * 2.), vein = pow(clamp(1. - abs(m * 2. - 1.) * (3.4 - 1.2 * k1.x), 0., 1.), 5.);   // thin glowing threads between them
  float tone = look.w + .42 * bend.x * 2. + .20 * deep - .05 * way + .22 * n + .12 * heard.x;
  vec3 hue = road(tone), other = road(tone + .55 + .4 * bend.y);
  r = max(r, 1e-3); float beat = .5 + .5 * sin(deep * 5.5 - way * 5. + bend.x * 5.);                                 // light travelling out of the portal
  float power = .40 + .9 * heard.x + .35 * heard.w * size.w;
  vec3 col = vec3(.020,.030,.034) + vec3(.085,.115,.120) * cable * ribs * (.45 + .55 * smoothstep(.1, 1.3, r));
  col += hue * edge * ribs * (.16 + .62 * beat * beat) * power + hue * cable * .10 * power;
  col += other * vein * (.30 + .6 * beat) * power * (1. - .55 * cable) * (1. + .8 * heard.z);
  col += hue * .16 * k1.y * (noise(v * 34.) - .35) * cable * power;
  // geometry: figures inside one another, going away
  float sides = look.x, turn = moon.w, g = 0.;
  for (int i = 0; i < 4; i++) {
    float f = fract(float(i) * .25 + moon.z), big = .17 * exp(f * 1.95), fade = sin(3.1416 * f); vec2 q = p; float s = (mod(float(i), 2.) < .5 ? 1. : -1.) * turn, x0 = q.x * cos(s) - q.y * sin(s); q = vec2(x0, q.x * sin(s) + q.y * cos(s));
    float w = 6.2832 / sides, b = atan(q.x, q.y), d1 = cos(floor(.5 + b / w) * w - b) * r - big, d2 = cos(floor(.5 + (b + w * .5) / w) * w - b - w * .5) * r - big;
    float thin = .0035 + .003 * big; g += fade * (1.5 * thin / (abs(d1) + thin) + 1.5 * thin / (abs(d2) + thin) + .45 * thin / (abs(r - big * 1.0) + thin));
  }
  col += mix(vec3(.25,.95,.68), other, .45) * g * look2.z * (.16 + .42 * k1.z) * (.45 + .9 * power) * smoothstep(1.7, .2, r);
  // the eye in the middle: the same green as the eyes of the skull
  float eye = .15 + .03 * heard.y + .008 * sin(slow * 1.3), e = r / eye, around = atan(p.x, p.y);
  float pupil = length(vec2(p.x / (.16 + .16 * heard.w), p.y / .62) / eye), fibre = fbm(vec2(around * 7. + .6 * sin(e * 5.), e * 3.2 - slow * .25));
  float iris = smoothstep(1., .90, e) * smoothstep(.72, 1.15, pupil), glow = (.30 + .70 * power);
  col *= smoothstep(.75, 2.1, e) * .9 + .10;
  vec3 mint = vec3(.16,.95,.62); col += mint * iris * (.10 + 1.25 * pow(fibre, 1.6) * (1.25 - .55 * e)) * glow + road(look.w + .5) * iris * smoothstep(.55, 1., e) * .35 * glow;
  col += mint * (exp(-pow((e - 1.) * 11., 2.)) * .75 + exp(-pow((e - 1.22) * 26., 2.)) * .35 * (.5 + .5 * sin(around * 24. + slow)) + .30 * exp(-max(0., e - 1.) * 2.2) * step(1., e)) * glow;
  // the two filters: two moons that climb when they open
  vec2 at0 = vec2(uv.x * 2. * size.x - size.x, uv.y * 2. - 1.); vec2 c1 = vec2(-.62 * size.x, -.35 + 1.1 * moon.x), c2 = vec2(.62 * size.x, -.35 + 1.1 * moon.y); float r1 = length(at0 - c1), r2 = length(at0 - c2);
  col += (vec3(.10,.80,.58) * (smoothstep(.062,.050, r1) * .8 + .010 / (.012 + r1 * r1 * 1.5)) + vec3(.42,.28,.95) * (smoothstep(.062,.050, r2) * .8 + .010 / (.012 + r2 * r2 * 1.5))) * (.25 + .6 * power) * .75;
  // mist
  float fog = fbm(vec2(at0.x * 1.1 + slow * .12, at0.y * 2.4 - slow * .05)); col += mix(vec3(.05,.28,.25), hue * .35, .4) * smoothstep(.35, .95, fog) * smoothstep(.35, -1., at0.y) * (.35 + .8 * k1.x) * (.5 + .5 * power);
  // trees on both sides: dark, only their edge takes the light
  float ax = abs(at0.x) / size.x;
  for (int i = 0; i < 3; i++) {
    float f = float(i), y = at0.y, lean = (fbm(vec2(y * 1.5 + f * 4., f * 7.3)) - .5) * .22 + .012 * sin(slow * .6 + y * 2. + f), wide = (.026 + .020 * f) * (1. + .9 * smoothstep(-.35, -1.05, y) + .35 * smoothstep(.45, 1.1, y));
    float d = abs(ax - (.66 + .145 * f) - lean) - wide, limb = abs(fract(y * (1.15 + .25 * f) + f * .37) - .5 - (ax - .66 - .145 * f) * 1.6 * (mod(f, 2.) < .5 ? 1. : -1.) - lean * 1.5) - .016 * smoothstep(.42, .0, abs(ax - .66 - .145 * f)); 
    limb = max(limb * .55, abs(ax - .66 - .145 * f - lean) - .13 - .05 * noise(vec2(y * 3., f))); d = min(d, limb); d += (noise(vec2(ax * 60., y * 13.)) - .5) * .009;
    float body = smoothstep(.004, -.004, d) * look2.y; col = mix(col, vec3(.010,.016,.018) + hue * .018, body * .94); col += road(look.w + .25 + .2 * f + .2 * y) * exp(-abs(d) * 95.) * look2.y * (.05 + .34 * power * (.5 + .5 * sin(y * 5. - way * 6. + f * 2.)));
  }
  col *= (1.18 - .72 * k2.y) * smoothstep(2.5, .5, length(at0 * vec2(.72 / size.x * 1.35, .8)) * 1.35);
  float grey = dot(col, vec3(.3,.55,.15)); col = mix(vec3(grey) * vec3(.80,1.06,1.), col, .62 + .38 * size.w) * (1.25 + .10 * size.w);
  float top = max(col.r, max(col.g, col.b)), soft = 1. - exp(-top * 1.35); gl_FragColor = vec4(col * soft / max(top, 1e-4), 1.);    // bright, never white
}`;
// one place for each character. sides, twist, stretch, colour | sharpness, trees, figure, broken space
const PLACES = [[6, 0.25, 1, 0.12, 2.0, 1, 0.8, 0], [3, 0.05, 0.62, 0.34, 1.5, 0.55, 0.6, 0], [5, 0.75, 0.85, 0.02, 1.35, 0.8, 0.45, 0], [7, -0.9, 1.5, 0.62, 2.9, 0.25, 1.15, 0], [4, 0.12, 0.8, 0.5, 1.7, 1, 0.5, 0], [12, 0, 1.15, 0.78, 2.3, 0.6, 1.5, 0], [5, 1.7, 1.3, 0.9, 2.6, 0.7, 0.8, 0.35], [8, -0.35, 2.3, 0.7, 2.2, 0.15, 1, 1]];

export function Portal({ on, mood, onMissing }: { on: boolean; mood: number; onMissing: () => void }) {
  const ref = useRef<HTMLCanvasElement>(null), now = useRef({ on, mood }); now.current = { on, mood };
  useEffect(() => {
    const el = ref.current!, gl = el.getContext("webgl", { alpha: false, antialias: false, depth: false, stencil: false, powerPreference: "low-power" }); if (!gl) { onMissing(); return; }
    let program: WebGLProgram | null = null, u: Record<string, WebGLUniformLocation | null> = {}, quality = 0.5, pace = 1, turn = 0, w = 0, last = 0, way = 0, slow = 0, rot = 0, zoom = 0, heat = 0, lit = on ? 1 : 0, dirty = true, gone = false, late = 0, seen = "";
    const place = [...PLACES[mood]], knobs = new Float32Array(8), moons = [0.5, 0.5];
    const wished = () => (globalThis as { portalQuality?: number }).portalQuality;  // for pictures taken on a machine without a graphics card
    const build = () => {
      if (gone || gl.isContextLost()) return; program = gl.createProgram()!;
      for (const [type, text] of [[gl.VERTEX_SHADER, VERTEX], [gl.FRAGMENT_SHADER, FRAGMENT]] as const) { const s = gl.createShader(type)!; gl.shaderSource(s, text); gl.compileShader(s); if (!gl.getShaderParameter(s, gl.COMPILE_STATUS) && !gl.isContextLost()) console.warn("SINGULAR portal:", gl.getShaderInfoLog(s)); gl.attachShader(program, s); }
      gl.bindAttribLocation(program, 0, "p"); gl.linkProgram(program); if (!gl.getProgramParameter(program, gl.LINK_STATUS)) { program = null; if (!gl.isContextLost()) onMissing(); return; }
      gl.useProgram(program); gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer()); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([0, 0, 1, 0, 0, 1, 1, 1]), gl.STATIC_DRAW); gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
      u = Object.fromEntries(["size", "heard", "k1", "k2", "moon", "look", "look2"].map((k) => [k, gl.getUniformLocation(program!, k)])); dirty = true;
    };
    const fit = () => { w = el.clientWidth; const h = el.clientHeight, k = Math.min(1100, w * stage.scale * Math.min(2, devicePixelRatio || 1)) * quality / Math.max(1, w); el.width = Math.max(2, Math.round(w * k)); el.height = Math.max(2, Math.round(h * k)); dirty = true; };
    const draw = () => {
      gl.viewport(0, 0, el.width, el.height); const s = (n: string, a: number, b: number, c: number, d: number) => gl.uniform4f(u[n], a, b, c, d);
      s("size", el.width / el.height, way, slow, lit); s("heard", heat, alive.low * lit, alive.high * lit, alive.light * lit); s("k1", knobs[0], knobs[1], knobs[2], knobs[3]); s("k2", knobs[4], knobs[5], knobs[6], knobs[7]);
      s("moon", moons[0], moons[1], zoom, rot); s("look", place[0], place[1], place[2], place[3]); s("look2", place[4], place[5], place[6], place[7]); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
    };
    // the real cost of a picture, waiting for the card: decides how fine the picture is, and without a graphics card how often it is drawn
    const measure = () => {
      if (gone || !program || !w) return; const one = new Uint8Array(4), time = (q: number) => { quality = q; fit(); let best = 1e9; for (let k = 0; k < 2; k++) { const t0 = performance.now(); draw(); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, one); best = Math.min(best, performance.now() - t0); } return best; };
      const wish = wished(); let good = wish ?? 0.4, cost = time(good); if (!wish) for (const q of [0.55, 0.75, 1]) { if (cost > 5) break; const c = time(q); if (c > 7) break; good = q; cost = c; }
      quality = good; pace = wish ? 1 : Math.min(4, Math.max(1, Math.ceil(cost / 8))); fit(); el.dataset.cost = `${cost.toFixed(1)} ms at ${good}, 1 in ${pace}`;
    };
    build(); fit(); measure(); const again = setTimeout(measure, 700), ro = new ResizeObserver(fit); ro.observe(el); addEventListener("stage", fit);
    const lost = (e: Event) => { e.preventDefault(); program = null; }; el.addEventListener("webglcontextlost", lost); el.addEventListener("webglcontextrestored", build);
    const ids = ["density", "texture", "harmonic", "organic", "space", "darkness", "movement", "width"].map((n) => idx("atmos." + n)), speed = idx("atmos.speed");
    const stop = onAlive((t) => {
      const gap = t - last, dt = Math.min(0.1, gap / 1000), { on, mood } = now.current, still = reducedMotion(), run = on && audio.meta(2) > 0; last = t; if (!program || !w) return;
      const get = (i: number) => (run ? audio.live(i) : null) ?? store.get(i), ease = 1 - Math.exp(-dt * 3.2);
      heat += (Math.min(1, on ? audio.meta(17) : 0) - heat) * (1 - Math.exp(-dt * (audio.meta(17) > heat ? 9 : 2.5))); if (heat < 0.001) heat = 0; lit += ((on ? 1 : 0) - lit) * ease; if (Math.abs((on ? 1 : 0) - lit) < 0.003) lit = on ? 1 : 0;
      ids.forEach((i, k) => { knobs[k] += (get(i) - knobs[k]) * (dirty && !el.dataset.drawn ? 1 : ease * 2 > 1 ? 1 : ease * 2); });
      place.forEach((v, k) => { place[k] = k === 0 ? PLACES[mood][0] : v + (PLACES[mood][k] - v) * ease; }); moons.forEach((v, k) => { moons[k] = v + ((on ? audio.meta(18 + k) : 0.5) - v) * ease * 1.5; });
      // off, the place sleeps: one picture, redrawn only when something changes
      if (!still) { const go = dt * lit * (0.25 + 1.5 * get(speed)) * (0.35 + 0.65 * knobs[6]); way += go * (0.16 + 0.5 * heat); slow += go * 1.6; zoom = (zoom + go * (0.07 + 0.12 * heat)) % 1; rot = (rot + go * 0.12) % 6.2832; }
      const state = on ? "" : [mood, el.width, ...[...knobs, ...place, lit].map((v) => v.toFixed(3))].join(); if (!on && state === seen && !dirty) return; seen = state;
      if (pace > 1 && ++turn % pace && !dirty) return;
      late = gap > 40 ? late + 1 : Math.max(0, late - 0.5); if (late > 20 && quality > 0.4 && !wished()) { quality = Math.max(0.4, quality * 0.7); late = 0; fit(); }
      dirty = false; draw(); el.dataset.drawn = String((+(el.dataset.drawn ?? 0) + 1) % 1e6);
    });
    return () => { gone = true; clearTimeout(again); stop(); ro.disconnect(); removeEventListener("stage", fit); el.removeEventListener("webglcontextlost", lost); el.removeEventListener("webglcontextrestored", build); gl.getExtension("WEBGL_lose_context")?.loseContext(); };
  }, []);
  return <canvas ref={ref} className="portal" role="img" aria-label="Movement of the Atmospheric Engine" />;
}
/** true as long as this browser can draw the portal */
export const usePortal = () => { const [ok, set] = useState(true); return [ok, () => set(false)] as const; };
