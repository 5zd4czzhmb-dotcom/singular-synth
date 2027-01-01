// Light running through the branches around the skull. The picture is never touched: a transparent layer above it adds light where a branch is.
// flow-*.webp (made by art-src/branches.py) says, for each pixel of a branch, how far it is from the skull along that branch, and which branch it is.
import { useEffect, useRef } from "react";
import flowBanner from "../art/flow-banner.webp";
import flowPhone from "../art/flow-phone.webp";
import { audio } from "../engine/audio";
import { alive, onAlive } from "./alive";
import { reducedMotion, stage } from "./frame";

const WAVES = 10, RANGE = 2600;
// unit: how long the way is in this picture compared with the header; ratio: shape of the whole picture
const MAPS = { banner: { src: flowBanner, unit: 1.69, ratio: 4200 / 406, longest: 2300 }, phone: { src: flowPhone, unit: 0.44, ratio: 1048 / 348, longest: 470 } };

const VERTEX = `attribute vec2 p; varying vec2 uv; void main(){ uv = vec2(p.x, 1. - p.y); gl_Position = vec4(p * 2. - 1., 0., 1.); }`;
const FRAGMENT = `precision highp float; varying vec2 uv;
uniform sampler2D way, body; uniform vec4 wave[${WAVES}]; uniform vec4 look; uniform vec4 move;
// wave: distance reached, strength, seed, pitch 0..1.   look: colour, variety, glow, particles.   move: unit, drift of the particles, time, -
float hash(float x) { return fract(sin(x * 127.1 + 3.7) * 43758.5453); }
// one road through the colours: emerald, turquoise, cyan, electric blue, violet, magenta. A note chooses its stretch of it, low ones at the beginning, high ones at the end
vec3 road(float t) {
  t = clamp(t, 0., 1.) * 5.;
  vec3 c = mix(vec3(.05,.70,.38), vec3(.05,.84,.72), smoothstep(0.,1.,t)); c = mix(c, vec3(.10,.74,1.), smoothstep(1.,2.,t)); c = mix(c, vec3(.14,.34,1.), smoothstep(2.,3.,t));
  c = mix(c, vec3(.50,.22,1.), smoothstep(3.,4.,t)); return mix(c, vec3(.92,.20,.80), smoothstep(4.,5.,t));
}
void main() {
  float side = uv.x < .5 ? 0. : 1.; vec2 at = vec2(abs(uv.x - .5) * 2., uv.y);
  vec4 b = texture2D(body, at); if (b.g < .012) { gl_FragColor = vec4(0.); return; }
  vec4 w = texture2D(way, at); float d = (floor(w.r * 255. + .5) * 256. + floor(w.g * 255. + .5)) / 65535. * ${RANGE}. / move.x, id = floor(w.b * 63.75 + .5) + side * 71.;
  vec3 sum = vec3(0.); float energy = 0., weight = 0.;
  for (int i = 0; i < ${WAVES}; i++) {
    vec4 v = wave[i]; if (v.y < .003) continue;
    float a = hash(id + v.z * 53.), c = hash(id * 1.7 + v.z * 91.);                 // each branch answers in its own time and with its own strength
    float x = v.x - a * 330. - d; if (x <= 0.) continue;
    float front = smoothstep(0., 170., x), trail = exp(-x / 300.);
    float beat = pow(.5 + .5 * cos(x * .0315 + c * 6.283), 7.) * exp(-x / 1000.) * .6; // smaller pulses follow while the note lives
    float e = v.y * front * (trail + beat + .05 * exp(-x / 1100.)) * mix(.10, 1., smoothstep(.2,.85,c)) * exp(-d / 1900.);
    float s = .22 + .5 * v.w + (.06 + .34 * look.y) * sin(d / 135. - v.x / 330. + v.z * 6.283 + c * 5. * look.y);   // the colour changes on the way
    sum += mix(vec3(.13,.88,.58), road(s), look.x) * e * e; weight += e * e; energy += e;      // where waves meet, the stronger one gives the colour: no muddy average
  }
  if (energy < .002) { gl_FragColor = vec4(0.); return; }
  vec3 hue = sum / max(weight, 1e-6); energy = min(energy, 1.4);
  float cell = (d - move.y) / 64., k = floor(cell), h = hash(k * 3.1 + id * 7.7);     // grains of light carried by the wave
  float grain = step(h, look.w * .55) * exp(-pow((fract(cell) - .3 - .4 * hash(k + id)) * 64. / 3.6, 2.)) * b.b * (.65 + .35 * sin(move.z * 2.2 + h * 40.));
  vec3 col = hue * energy * (b.r * (.5 + 3.1 * b.r) + b.g * look.z * .55 + grain * 1.2);
  float m = max(col.r, max(col.g, col.b)); float top = 1. - exp(-m * 1.5); col *= top / max(m, 1e-4) * .95;                           // bright, never white
  gl_FragColor = vec4(col, min(.86, top));                                             // the colour takes the place of the green of the branch; its relief is in b.r
}`;

type Wave = { note: number; head: number; gain: number; seed: number; speed: number; force: number; calm?: boolean };

export function Flow({ kind }: { kind: keyof typeof MAPS }) {
  const ref = useRef<HTMLCanvasElement>(null);
  useEffect(() => {
    const el = ref.current!, map = MAPS[kind], gl = el.getContext("webgl", { alpha: true, premultipliedAlpha: true, antialias: false, depth: false, stencil: false, powerPreference: "low-power" });
    if (!gl) { el.dataset.off = "no WebGL"; return; }
    let calmed = 0, gone = false, ready = false, img: ImageData | null = null, u: Record<string, WebGLUniformLocation | null> = {}, blank = true, last = 0, count = -1, drift = 0, quality = 1, slow = 0, w = 0, pace = 1, turn = 0;
    const waves: Wave[] = [], data = new Float32Array(WAVES * 4);

    const setup = () => {
      if (gone || !img || gl.isContextLost()) return;
      const part = (type: number, text: string) => { const s = gl.createShader(type)!; gl.shaderSource(s, text); gl.compileShader(s); gl.attachShader(program, s); }, program = gl.createProgram()!;
      part(gl.VERTEX_SHADER, VERTEX); part(gl.FRAGMENT_SHADER, FRAGMENT); gl.linkProgram(program);
      if (!gl.getProgramParameter(program, gl.LINK_STATUS)) { el.dataset.off = "shader"; return; }
      gl.useProgram(program); gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer()); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([0, 0, 1, 0, 0, 1, 1, 1]), gl.STATIC_DRAW); gl.enableVertexAttribArray(0); gl.bindAttribLocation(program, 0, "p");
      const p = gl.getAttribLocation(program, "p"); gl.enableVertexAttribArray(p); gl.vertexAttribPointer(p, 2, gl.FLOAT, false, 0, 0);
      // distances and names are read exactly, the relief is smoothed
      const W = img.width, H = img.height / 2, n = W * H, way = new Uint8Array(n * 4), body = new Uint8Array(n * 4), s = img.data;
      for (let i = 0; i < n; i++) { const a = i * 4, b = (i + n) * 4; way[a] = s[a]; way[a + 1] = s[a + 1]; way[a + 2] = s[b]; way[a + 3] = 255; body[a] = s[a + 2]; body[a + 1] = s[b + 1]; body[a + 2] = s[b + 2]; body[a + 3] = 255; }
      [way, body].forEach((t, k) => { gl.activeTexture(gl.TEXTURE0 + k); gl.bindTexture(gl.TEXTURE_2D, gl.createTexture()); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, W, H, 0, gl.RGBA, gl.UNSIGNED_BYTE, t); const f = k ? gl.LINEAR : gl.NEAREST; for (const [q, v] of [[gl.TEXTURE_MIN_FILTER, f], [gl.TEXTURE_MAG_FILTER, f], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, q, v); });
      u = Object.fromEntries(["way", "body", "wave", "look", "move"].map((k) => [k, gl.getUniformLocation(program, k)])); gl.uniform1i(u.way, 0); gl.uniform1i(u.body, 1); gl.disable(gl.BLEND); ready = true; blank = false;
      gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);   // no wave yet, so nothing shows: the graphics card prepares the shader now instead of on the first note
      setTimeout(measure, 400);
    };
    // What a picture with every wave really costs, waiting for the card to finish: the drawing is queued, so the time between two pictures does not tell.
    // Starts small and goes up while it stays cheap. Without a graphics card the light gets fewer pixels and, if that is not enough, fewer pictures; the rest of the window stays quick.
    const measure = () => {
      if (gone || !ready || !w) return; if (waves.length) { setTimeout(measure, 1000); return; }
      const all = new Float32Array(WAVES * 4).map((_, i) => [900 + i * 30, 0.6, i * 0.07, 0.5][i % 4]), one = new Uint8Array(4); let cost = 0;
      const time = (q: number) => { quality = q; fit(); let best = 1e9; for (let k = 0; k < 3; k++) { const t0 = performance.now(); gl.viewport(0, 0, el.width, el.height); gl.uniform4fv(u.wave, all); gl.uniform4f(u.look, 1, 0.6, 1, 0.4); gl.uniform4f(u.move, map.unit, k, k, 0); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, one); best = Math.min(best, performance.now() - t0); } return best; };
      let good = 0.2; cost = time(good); for (const q of [0.35, 0.6, 1]) { if (cost > 6) break; const c = time(q); if (c > 7) break; good = q; cost = c; }
      quality = good; pace = Math.min(4, Math.max(1, Math.ceil(cost / 9))); fit(); gl.viewport(0, 0, el.width, el.height); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT); blank = true; last = performance.now(); el.dataset.cost = `${cost.toFixed(1)} ms at ${good}, 1 in ${pace}`;
    };
    const load = new Image(); load.onload = () => { const c = document.createElement("canvas"); c.width = load.naturalWidth; c.height = load.naturalHeight; const x = c.getContext("2d", { willReadFrequently: true })!; x.drawImage(load, 0, 0); img = x.getImageData(0, 0, c.width, c.height); setup(); }; load.src = map.src;
    const lost = (e: Event) => { e.preventDefault(); ready = false; }; el.addEventListener("webglcontextlost", lost); el.addEventListener("webglcontextrestored", setup);
    const fit = () => { w = el.clientWidth && Math.max(el.clientWidth, el.clientHeight * map.ratio * (kind === "phone" ? 0 : 1)); /* the sides may lie outside the window */ const px = Math.min(kind === "phone" ? 1400 : 3400, w * Math.min(2, (devicePixelRatio || 1) * stage.scale)) * quality; el.width = Math.max(2, Math.round(px)); el.height = Math.max(2, Math.round(px / map.ratio)); blank = false; };
    fit(); const ro = new ResizeObserver(fit); ro.observe(el); addEventListener("stage", fit);

    const begin = (note: number, velocity: number) => {
      const fresh = { note, head: 0, gain: 0, seed: Math.random(), speed: 0.8 + 0.45 * velocity, force: velocity };
      if (waves.length < WAVES) { waves.push(fresh); return; }
      const weak = waves.reduce((a, b) => (b.gain < a.gain ? b : a));
      if (weak.gain < 0.05) waves[waves.indexOf(weak)] = fresh;
      else { const young = waves.reduce((a, b) => (b.head < a.head ? b : a)); young.note = note; young.force = Math.max(young.force, velocity); } // very fast runs feed the wave that has just left: nothing is cut off
    };
    const stop = onAlive((t) => {
      const s = alive.set, dt = Math.min(0.05, (t - last) / 1000), late = t - last; last = t;
      const run = s.on && s.branches && audio.running, now = audio.running ? audio.begun(0) : -1;
      if (now >= 0 && count >= 0 && now !== count && run) { const n = (now - count + 4096) % 4096; if (n < 64) for (let k = Math.min(8, n); k > 0; k--) { const slot = (now - k + 4096) % 8; begin(audio.begun(1 + slot * 2), audio.begun(2 + slot * 2)); } }
      // the window opens while notes are held: they get their light too
      if (now >= 0 && count < 0 && run) for (const n of new Map(Array.from({ length: 8 }, (_, k) => [audio.begun(1 + k * 2), audio.begun(2 + k * 2)] as const))) if (audio.note(n[0]) > 0.05) begin(n[0], n[1]);
      count = now;
      // in silence a faint light leaves the skull from time to time: it breathes, it never goes out. Not without a graphics card
      if (s.on && s.branches && s.skull && kind === "banner" && quality === 1 && pace === 1 && !reducedMotion() && !waves.length && t - calmed > 5200) { calmed = t; waves.push({ note: 34 + Math.floor(Math.random() * 26), head: 0, gain: 0, seed: Math.random(), speed: 0.75, force: 0.5, calm: true }); }
      const loud = 0.45 + 0.55 * alive.light, sense = 0.35 + 1.3 * s.bSense, rise = 0.05 + 0.12 * s.bSmooth, fall = 0.14 + 0.5 * s.bSmooth;
      let most = 0;
      for (let i = waves.length - 1; i >= 0; i--) {
        const v = waves[i]; if (v.calm) { const out = v.head > 1500 || !s.on || !s.branches || waves.length > 1; v.gain += ((out ? 0 : 0.34) - v.gain) * (1 - Math.exp(-dt / 0.9)); v.head += dt * 300; if ((out && v.gain < 0.006)) waves.splice(i, 1); else most = Math.max(most, v.gain); continue; }
        const level = run ? Math.min(1, audio.note(v.note)) : 0, want = Math.min(1.15, Math.pow(level, 0.8) * loud * sense * (0.35 + 0.75 * v.force)); // the note's own envelope, then what is really heard
        v.gain += (want - v.gain) * (1 - Math.exp(-dt / (want > v.gain ? rise : fall))); v.head += dt * v.speed * (170 + 620 * s.bFlow);
        if ((v.gain < 0.004 && v.head > 60) || v.head * map.unit > map.longest + 2200) waves.splice(i, 1); else most = Math.max(most, v.gain);
      }
      // a note held for very long: a new, softer wave leaves before the last one is gone
      if (run) for (const v of [...waves]) if (!v.calm && v.head > 1150 && v.gain > 0.05 && audio.note(v.note) > 0.05 && !waves.some((o) => o !== v && o.note === v.note && o.head < v.head)) begin(v.note, v.force * 0.8);
      el.dataset.waves = String(waves.length); el.dataset.gain = most.toFixed(3);
      if (!ready || !w) return;
      if (!waves.length) { if (!blank) { gl.viewport(0, 0, el.width, el.height); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT); blank = true; } slow = 0; return; }
      // a graphics card that cannot follow gets fewer pixels, not fewer pictures
      slow = late > 26 ? slow + Math.min(8, late / 26) : Math.max(0, slow - 0.5); if (slow > 14 && quality > 0.25) { quality *= 0.7; slow = 0; fit(); }
      if (pace > 1 && !blank && ++turn % pace) return;
      drift = (drift + dt * pace * (24 + 90 * s.bFlow)) % 65536; blank = false; data.fill(0);
      waves.forEach((v, i) => data.set([v.head, v.gain, v.seed, Math.max(0, Math.min(1, (v.note - 28) / 48))], i * 4));
      gl.viewport(0, 0, el.width, el.height); gl.uniform4fv(u.wave, data); gl.uniform4f(u.look, s.colours ? Math.min(1, s.bColour * 1.45) : 0, s.bVariety, 0.2 + 1.6 * s.bGlow, s.bGrains); gl.uniform4f(u.move, map.unit, drift, (t / 1000) % 1000, 0);
      gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
    });
    return () => { gone = true; stop(); ro.disconnect(); removeEventListener("stage", fit); el.removeEventListener("webglcontextlost", lost); el.removeEventListener("webglcontextrestored", setup); gl.getExtension("WEBGL_lose_context")?.loseContext(); };
  }, []);
  return <canvas ref={ref} className="flow" />;
}
