// The skull: it breaks with what the engine plays. Every cut, repeat, reverse or change of pitch moves it; nothing here is a timer of its own.
// The graphics card does the work (one picture, one small program). Without it, drawSkullFlat does the same movements in strips.
const CUT_ACT = 10, skull = { act: 0, amount: 0, f: 0, seed: 0, force: 0, mute: 0, glow: 0, hit: 0, was: 0, spin: 0 };
/** what is happening in the sound, from the meters of the engine: which cut, how strong, how far into it */
function readSkull(d, level) {
  let act = 0, amount = 0, f = 0, seed = 0, mute = 0; const place = d[SHRED_AT], count = d[SHRED_AT + 4], heard = level > 0.004;
  if (shredOn() && place >= 0 && count && heard) {                                            // Shred: each piece of the note is a cut, even the ones without a repeat
    const tick = (i) => Math.round(d[SHRED_AT + 5 + i]) % 512, last = tick(count - 1), total = last < 96 ? 96 : last < 192 ? 192 : 384, t = place * total; let i = 0; while (i + 1 < count && tick(i + 1) <= t) i++;
    const x = Math.floor(Math.round(d[SHRED_AT + 5 + i]) / 512), from = tick(i), to = i + 1 < count ? tick(i + 1) : total; act = x % 16 || CUT_ACT; f = clamp((t - from) / Math.max(1, to - from), 0, 1); amount = act === CUT_ACT ? 0.5 + (x >= 16384 ? 0.25 : 0) + (Math.floor(x / 16) % 8 ? 0.2 : 0) : 0.8; seed = d[SHRED_AT + 1] * 131 + i; mute = f * 100 > Math.floor(x / 128) % 128 ? 1 : 0;
  } else if (playing >= 0 && heard) {
    const i = Math.floor(playing), s = steps[i]; f = playing - i; seed = i; act = Math.round(d[12]); if (act) amount = s[0] === act ? Math.max(0.3, s[5] / 100) : 0.7;
    else if (val[id.mut_on] && val[id.mut_mix] > 0 && (s[2] || s[6] < 100 || s[1] < 100 || s[7] || s[8] || s[9])) { act = CUT_ACT; amount = 0.3 + Math.min(0.5, (Math.abs(s[2]) / 24 + (100 - s[6]) / 200 + (100 - s[1]) / 200 + Math.abs(s[7]) / 200 + Math.abs(s[8]) / 200 + (s[9] ? 0.3 : 0))); mute = f * 100 > s[6] ? 1 : 0; }
  }
  skull.hit *= 0.72; if (level > skull.was * 1.3 + 0.03) skull.hit = 1; skull.was += (level - skull.was) * (level > skull.was ? 0.7 : 0.35);      // a new note: a small jolt, whatever the sound
  if (act) { skull.act = act; skull.amount = amount; skull.f = f; skull.seed = seed; skull.force = act === CUT_ACT ? Math.max(skull.force * 0.6, amount * Math.exp(-3 * f)) : 1; }
  else { skull.force *= 0.62; if (skull.force < 0.04) skull.force = 0; if (!skull.force && skull.hit > 0.06 && heard) { skull.act = CUT_ACT; skull.amount = 0.3; skull.f = 1 - skull.hit; skull.seed = tick >> 3; skull.force = 0.3 * skull.hit; } }
  skull.mute += ((heard ? mute : 0) - skull.mute) * 0.6; skull.glow += (Math.min(1, level * 1.6) - skull.glow) * (level * 1.6 > skull.glow ? 0.5 : 0.12); skull.spin += 0.02 + 0.16 * skull.glow; if (!heard) { skull.force *= 0.5; skull.hit = 0; }
}

const SKULL_DRAW = `precision highp float; uniform sampler2D art; uniform vec2 size; uniform vec4 a, b; uniform vec2 c;
const vec2 C = vec2(.4975, .5013); const float R = .272;
float h(float n, float k) { return fract(sin(n * 127.1 + k * 311.7) * 43758.5453); }
float side(float n, float k) { return h(n, k) - .5; }
vec2 turn(vec2 u, vec2 o, float q, float by) { vec2 v = u - o; float k = by * smoothstep(1., .1, length(v) / q); return o + mat2(cos(k), sin(k), -sin(k), cos(k)) * v; }
vec3 tex(vec2 u) { u = turn(u, vec2(-.417, -.463), .17, b.w); u = turn(u, vec2(.419, -.475), .16, -b.w); u = turn(u, vec2(-.003, .442), .22, b.w * .8); return texture2D(art, C + u * R * vec2(1., size.x / size.y)).rgb; }
void main() {
  float act = a.x, amt = a.y, f = a.z, seed = a.w, force = b.x, glow = b.y, time = b.z;
  vec2 q = vec2(gl_FragCoord.x, size.y - gl_FragCoord.y) / size, u = (q - C) / R * vec2(1., size.y / size.x), v = u; float edge = smoothstep(1., .985, length(u)); if (edge <= 0.) { gl_FragColor = vec4(0.); return; }
  float crush = c.y; if (crush > .003) { u = (floor(u / crush) + .5) * crush; v = u; }
  float rows = floor(4. + 9. * h(seed, 3.)), n = floor((u.y + 1.) * rows * .5 + h(seed, 5.)), thin = floor((u.y + 1.) * 34.), k; vec2 d = vec2(0.);
  if (act < 1.5) { k = floor(f * (2. + amt * 7.)); float odd = mod(k, 2.); u *= 1. - .045 * amt * k * force; d.x = odd * side(n, seed) * .75 * amt; d.y = odd * .05 * amt; }
  else if (act < 2.5) { k = floor(f * f * 14.); d.x = side(n, k + seed) * (.35 + f) * .8 * amt; u *= 1. - .22 * amt * f * f * force; }
  else if (act < 3.5) { k = floor((u.y + 1.) * 13.); d.x = (mod(k, 2.) * 2. - 1.) * .34 * amt * (1. - f) * (.5 + h(k, seed)); }
  else if (act < 4.5) { float to = 1. - 1.5 * amt * f * (.45 + h(floor((u.x + 1.) * 21.), seed)); u.y = mix(u.y, min(u.y, to), force); d.x = side(thin, floor(time)) * .05 * f; }
  else if (act < 5.5) { d.x = sin(u.y * 5. + f * 6.3 * (1. + amt * 2.)) * .26 * amt + side(thin, seed) * .05; }
  else if (act < 6.5) { d.x = side(floor((u.y + 1.) * 20.), floor(time * 2.) + seed) * .36 * amt; }
  else if (act < 7.5) { k = floor(f * 4.) + seed; vec2 g = floor((u + 1.) * (3. + 2. * h(seed, 9.))); float z = g.x + g.y * 17.; if (h(z, k) < .3 + .5 * amt) d = vec2(side(z, k + 1.), side(z, k + 2.) * .6) * .8 * amt; }
  else if (act < 8.5) { float z = floor(h(n, seed + 1.) * rows) - n; d.y = z * 2. / rows * step(.35, h(n, seed + 2.)); d.x = side(n, seed) * .16; }
  else if (act < 9.5) { d.x = sin(u.y * 3. + time * .6) * .05 * amt; }
  else { d.x = side(n, seed) * .7 * step(.3, h(n, seed + 4.)); }
  d.x += side(thin, floor(time * 1.5)) * .5 * step(1. - .1 * force * amt, h(thin, floor(time * 1.5) + 7.)); d *= force;
  float s = force * (.004 + .02 * amt) + .003 * glow; vec2 at = u - d; vec3 one = tex(at + vec2(s, 0.)), two = tex(at - vec2(s, 0.)), mid = tex(at), col = mix(mid, vec3(one.r, two.g, one.b), .8), still = tex(v);
  if (act > 8.5 && act < 9.5) { float t = .13 * amt * force; mat2 m = mat2(cos(t), sin(t), -sin(t), cos(t)); col = mix(col, max(vec3(.75, .55, 1.) * tex(m * at * .95), vec3(.6, .95, .7) * tex(at * m * 1.05)), .7 * force); }
  float far = clamp(length(d) * 3., 0., 1.); col = max(col, still * .42 * far); float lit = dot(abs(col - still), vec3(.33)); col += mix(vec3(.34, .2, .55), vec3(.2, .42, .24), step(.68, h(n, seed + 8.))) * lit * .55 * force;
  col *= 1. - .22 * force * step(.5, fract(gl_FragCoord.y / max(2., size.y / 190.))); col += (h(floor(gl_FragCoord.x * .5) + thin * 57., floor(gl_FragCoord.y * .5) + time) - .5) * .09 * force;
  float e = smoothstep(.17, .02, length(at - vec2(-.417, -.463))) + smoothstep(.16, .02, length(at - vec2(.419, -.475))) + .75 * smoothstep(.22, .02, length(at - vec2(-.003, .442)));
  col += e * glow * (col * 1.9 + vec3(.2, .13, .33)); col *= 1. + .16 * glow; col *= 1. - .6 * c.x; gl_FragColor = vec4(clamp(col, 0., 1.) * edge, edge);
}`;
const DIAL = "DIAL_PICTURE", art = new Image(); art.src = DIAL; document.querySelector("#rig").style.setProperty("--dial", `url("${DIAL}")`);      // never read back from the style sheet: Safari and the Mac window give the address back with escapes, and the picture is lost
let card;                                                                        // card: the program on the graphics card, null when there is none
function skullCard() {
  const c = $("#bone"), how = { alpha: true, premultipliedAlpha: true, antialias: false, depth: false, powerPreference: "low-power" }, two = c.getContext("webgl2", how), gl = two || c.getContext("webgl", how); if (!gl) return null;
  const make = (t, s) => { const x = gl.createShader(t); gl.shaderSource(x, s); gl.compileShader(x); return x; }, p = gl.createProgram(); gl.attachShader(p, make(gl.VERTEX_SHADER, "attribute vec2 p; void main() { gl_Position = vec4(p, 0., 1.); }")); gl.attachShader(p, make(gl.FRAGMENT_SHADER, SKULL_DRAW)); gl.linkProgram(p); if (!gl.getProgramParameter(p, gl.LINK_STATUS)) { console.warn("skull:", gl.getProgramInfoLog(p)); return null; }
  gl.useProgram(p); gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer()); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW); const where = gl.getAttribLocation(p, "p"); gl.enableVertexAttribArray(where); gl.vertexAttribPointer(where, 2, gl.FLOAT, false, 0, 0);
  gl.bindTexture(gl.TEXTURE_2D, gl.createTexture()); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGB, gl.RGB, gl.UNSIGNED_BYTE, art); for (const k of [gl.TEXTURE_WRAP_S, gl.TEXTURE_WRAP_T]) gl.texParameteri(gl.TEXTURE_2D, k, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, two ? gl.LINEAR_MIPMAP_LINEAR : gl.LINEAR); if (two) gl.generateMipmap(gl.TEXTURE_2D);
  const at = Object.fromEntries(["size", "a", "b", "c"].map((n) => [n, gl.getUniformLocation(p, n)])); if (!c.watched) { c.watched = true; c.addEventListener("webglcontextlost", (e) => { e.preventDefault(); card = null; }); c.addEventListener("webglcontextrestored", () => { card = undefined; }); } return { c, gl, at };
}
function drawSkull(g, w, h, d, level) {
  if (!art.complete || !art.naturalWidth) return; if (card === undefined) card = skullCard();
  if (d) readSkull(d, level); const calm = still.matches ? 0.3 : 1, k = skull, on = k.glow > 0.01 || k.force > 0.02;                     // the device asks for less movement: the same, much smaller
  if (!card) return on ? drawSkullFlat(g, w, h, calm) : undefined;
  const { c, gl, at } = card, z = Math.min(2, (devicePixelRatio || 1) * scale), W = Math.round(w * z), H = Math.round(h * z); if (c.width !== W || c.height !== H) { c.width = W; c.height = H; } else if (!on && !card.lit) return; card.lit = on; gl.viewport(0, 0, W, H); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT); if (!on) return;
  const grit = val[id.crush_on] && level > 0.004 ? eff(id.crush_mix) * (1 - toNorm(id.crush_rate, eff(id.crush_rate))) * 0.035 : 0;
  gl.uniform2f(at.size, W, H); gl.uniform4f(at.a, k.act, k.amount * calm, k.f, k.seed % 977); gl.uniform4f(at.b, k.force * calm, k.glow, tick % 4096, Math.sin(k.spin) * 1.1 * k.glow * calm); gl.uniform2f(at.c, k.mute, grit); gl.drawArrays(gl.TRIANGLES, 0, 3);
}
/** the same movements with strips of the picture, for a window without a graphics card */
function drawSkullFlat(g, w, h, calm) {
  const k = art.naturalWidth / w, cx = w * 0.4975, cy = h * 0.5013, r = w * 0.272, { act, f, seed, force, glow } = skull, a = skull.amount * calm; g.save(); g.beginPath(); g.arc(cx, cy, r, 0, 7); g.clip();
  if (force > 0.02) {
    const rnd = (n) => { const x = Math.sin(n * 127.1 + seed * 311.7) * 43758.5453; return x - Math.floor(x) - 0.5; }, bands = act === 7 ? 18 : 11, size = (2 * r) / bands, hit = Math.floor(f * (2 + a * 7));
    for (let n = 0; n < bands; n++) { const y = cy - r + n * size; let from = y, dx = 0;
      if (act === 1) dx = (hit % 2 ? 1 : -1) * 22 * a * (rnd(n >> 1) > 0 ? 1 : -0.4) * (hit ? 1 : 0); else if (act === 2) dx = rnd(n + Math.floor(f * f * 14) * 17) * 60 * a * f; else if (act === 3) dx = (n % 2 ? 1 : -1) * 26 * a * (1 - f); else if (act === 4) from = y - (y - cy + r) * 0.3 * a * f * f; else if (act === 5) dx = Math.sin(n * 0.7 + f * 6.3 * (1 + a * 2)) * 24 * a; else if (act === 6) dx = rnd(n * 7 + tick) * 12 * a; else if (act === 7) dx = rnd(n + Math.floor(f * 4) * 31) * 70 * a; else if (act === 8) from = cy - r + ((n + 3 + Math.floor((rnd(1) + 0.5) * 5)) % bands) * size; else if (act === 9) dx = Math.sin(n * 1.9 + tick * 0.3) * 9 * a; else dx = rnd(n >> 1) * 60 * a;
      g.drawImage(art, (cx - r) * k, from * k, 2 * r * k, size * k, cx - r + dx * force, y, 2 * r, size + 0.6); }
  }
  if (glow > 0.01) { g.globalCompositeOperation = "lighter"; for (const [x, y, q, m] of [[358, 258, 46, 1], [570, 255, 44, 1], [463, 488, 64, 0.8]]) { const X = (x / 932) * w, Y = (y / 750) * h, Q = (q / 932) * w; g.save(); g.beginPath(); g.arc(X, Y, Q, 0, 7); g.clip(); g.globalAlpha = Math.min(1, glow * m); for (let n = 0; n < 2; n++) g.drawImage(art, (X - Q) * k, (Y - Q) * k, 2 * Q * k, 2 * Q * k, X - Q, Y - Q, 2 * Q, 2 * Q); g.restore(); } }
  g.restore(); g.globalAlpha = 1; g.globalCompositeOperation = "source-over";
}
