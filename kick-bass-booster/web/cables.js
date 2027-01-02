// ---------------------------------------------------------------- the light in the cables around the skull
// The picture is never touched: a transparent layer over it adds light where a cable is. flow.webp (made by web/art/cables.py) says, for each of its pixels, how far it is from the skull along its cable, and which cable it is.
const WAVES = 8, CABLE_VERTEX = "attribute vec2 a;varying vec2 p;void main(){p=vec2(a.x*.5+.5,.5-a.y*.5);gl_Position=vec4(a,0.,1.);}";
const CABLE_PIXEL = `precision highp float;varying vec2 p;uniform sampler2D way,body;uniform vec4 wave[${WAVES}];uniform vec3 tone[6];uniform vec2 rest;vec3 deep,main_,high;   // tone: three shades for the side of the kick, three for the side of the bass
// wave: distance reached, strength, seed, side (0 kick, 1 bass).   rest: how much shows without a note, time
float hash(float x){return fract(sin(x*127.1+3.7)*43758.5453);}
vec3 shade(float t){t=clamp(t,0.,1.)*2.;return mix(mix(deep,main_,smoothstep(0.,1.,t)),high,smoothstep(1.,2.,t));}
void main(){
  float side=p.x<.5?0.:1.;vec2 at=vec2(side<.5?p.x*2.:2.-p.x*2.,p.y);vec4 b=texture2D(body,at);if(b.g<.012){gl_FragColor=vec4(0.);return;}
  float half_=smoothstep(.47,.53,p.x);deep=mix(tone[0],tone[3],half_);main_=mix(tone[1],tone[4],half_);high=mix(tone[2],tone[5],half_);
  vec4 w=texture2D(way,at);float d=w.r*510.,id=floor(w.g*63.75+.5),own=hash(id);
  float calm=rest.x*(.55+.45*sin(d/34.-rest.y*1.1+own*6.283+side*2.)),energy=calm,weight=calm*calm;vec3 sum=shade(.5+.5*sin(d/52.-rest.y*.55+own*9.+b.r*2.2))*weight;   // the shade turns with the relief too, like oil on black metal
  for(int i=0;i<${WAVES};i++){vec4 v=wave[i];if(v.y<.003)continue;float a=hash(id+v.z*53.),c=hash(id*1.7+v.z*91.),x=v.x-a*46.-d;if(x<=0.)continue;   // each cable answers in its own time and with its own strength
    float e=v.y*smoothstep(0.,64.,x)*(exp(-x/96.)+.18*pow(.5+.5*cos(x*.07+c*6.283),4.)*exp(-x/190.))*mix(.28,1.,smoothstep(.1,.7,c))*mix(1.,.26,abs(side-v.w));
    float s=.5+.5*sin(d/52.-v.x/110.+v.z*6.283+c*3.+b.r*2.2);sum+=shade(s)*e*e;weight+=e*e;energy+=e;}                                                          // the shade changes on the way; where waves meet, the stronger one gives it
  vec3 hue=sum/max(weight,1e-6);energy=min(energy,1.);
  float cell=(d-rest.y*46.)/30.,k=floor(cell),h=hash(k*3.1+id*7.7),grain=step(h,.34)*exp(-pow((fract(cell)-.3-.4*hash(k+id))*30./2.1,2.))*b.b;                // grains of light carried along
  float crest=b.r*b.r,edge=smoothstep(0.,.09,p.y)*smoothstep(1.,.86,p.y);vec3 col=hue*energy*(2.3*crest+.30*b.r+.10*b.g+grain*.5);                       // only the crests of the cable catch the light: the black matter stays black
  float m=max(col.r,max(col.g,col.b)),top=.66*(1.-exp(-m*1.7));col*=top/max(m,1e-4)*edge;gl_FragColor=vec4(col,.75*top*edge);
}`;
const cables = { gl: null, at: null, waves: [], tone: null, last: 0, time: 0, fine: .5, pace: 1, turn: 0, slow: 0, look: "", plain: false };
function buildCables() { const img = new Image(); img.onload = () => setTimeout(() => wakeCables(img), 120); img.src = $("#cables").dataset.map; }
function wakeCables(img) {
  const c = $("#cables"), gl = c.getContext("webgl", { alpha: true, antialias: false, depth: false, powerPreference: "low-power" }), W = img.naturalWidth, H = img.naturalHeight / 2, n = W * H, s = (() => { const q = el("canvas"); q.width = W; q.height = 2 * H; const x = q.getContext("2d", { willReadFrequently: true }); x.drawImage(img, 0, 0); return x.getImageData(0, 0, W, 2 * H).data; })();
  const way = s.subarray(0, n * 4), body = s.subarray(n * 4), plain = () => { cables.gl = null; cables.plain = { way, body, W, H }; cables.look = ""; const d = el("canvas"); d.id = "cables"; d.dataset.map = c.dataset.map; d.setAttribute("aria-hidden", "true"); c.replaceWith(d); };
  if (!gl) return plain();
  const make = () => {
    const prog = gl.createProgram(); for (const [type, text] of [[gl.VERTEX_SHADER, CABLE_VERTEX], [gl.FRAGMENT_SHADER, CABLE_PIXEL]]) { const part = gl.createShader(type); gl.shaderSource(part, text); gl.compileShader(part); gl.attachShader(prog, part); } gl.linkProgram(prog); const aside = gl.getExtension("KHR_parallel_shader_compile");
    const ready = () => { if (gl.isContextLost()) return; if (aside && !gl.getProgramParameter(prog, aside.COMPLETION_STATUS_KHR)) setTimeout(ready, 40); else if (gl.getProgramParameter(prog, gl.LINK_STATUS)) start(prog); else plain(); }; ready();
  };
  const start = (prog) => {
    gl.useProgram(prog); gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer()); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW); const a = gl.getAttribLocation(prog, "a"); gl.enableVertexAttribArray(a); gl.vertexAttribPointer(a, 2, gl.FLOAT, false, 0, 0);
    [way, body].forEach((t, k) => { gl.activeTexture(gl.TEXTURE0 + k); gl.bindTexture(gl.TEXTURE_2D, gl.createTexture()); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, W, H, 0, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(t)); const f = k ? gl.LINEAR : gl.NEAREST; for (const [q, v] of [[gl.TEXTURE_MIN_FILTER, f], [gl.TEXTURE_MAG_FILTER, f], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, q, v); });   // distances are read exactly, the relief is smoothed
    cables.at = Object.fromEntries(["way", "body", "wave", "tone", "rest"].map((k) => [k, gl.getUniformLocation(prog, k)])); gl.uniform1i(cables.at.way, 0); gl.uniform1i(cables.at.body, 1); cables.gl = gl; cables.look = ""; measureCables();
  };
  c.addEventListener("webglcontextlost", (e) => { e.preventDefault(); cables.gl = null; }); c.addEventListener("webglcontextrestored", make); make();
}
/** What a picture with every wave really costs, waiting for the card to finish. Without a graphics card the light gets fewer points, then fewer pictures: the sound and the rest of the window come first. */
function measureCables() {
  const { gl, at } = cables, one = new Uint8Array(4), all = new Float32Array(WAVES * 4).map((_, i) => [120 + i * 9, .6, i * .07, i >> 2 & 1][i % 4]); if (!gl) return; if (!gl.canvas.clientWidth) return setTimeout(measureCables, 1000);
  const time = (q) => { cables.fine = q; fitCables(); let best = 1e9; for (let k = 0; k < 3; k++) { const t = performance.now(); gl.uniform4fv(at.wave, all); gl.uniform2f(at.rest, .2, k); gl.drawArrays(gl.TRIANGLES, 0, 3); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, one); best = Math.min(best, performance.now() - t); } return best; };
  let good = .3, cost = time(good); for (const q of [.5, .8, 1.25]) { if (cost > 5) break; const c = time(q); if (c > 6) break; good = q; cost = c; } cables.fine = good; cables.pace = Math.min(5, Math.max(1, Math.ceil(cost / 6))); cables.look = ""; fitCables();
}
function fitCables() { const { gl } = cables, c = gl.canvas, k = Math.min(cables.fine, (devicePixelRatio || 1) * scale * (c.getBoundingClientRect().width / scale / c.clientWidth || 1)), W = Math.round(c.clientWidth * k), H = Math.round(c.clientHeight * k); if (c.width !== W || c.height !== H) { c.width = W; c.height = H; gl.viewport(0, 0, W, H); } }
/** A note starts: a wave of light leaves the skull for the wall, the kick through the cables on the left, the bass through those on the right. */
function cableNote(kick, force) { const way = motionNow(); if (way === "still") return; const fresh = { head: 0, gain: (ONLY ? 1.1 : kick ? .9 : .75) * (.55 + .45 * force) * (way === "calm" ? .4 : 1), seed: Math.random(), side: ONLY ? .5 : kick ? 0 : 1, speed: way === "calm" ? 190 : 430 }; if (cables.waves.length >= WAVES) cables.waves.splice(cables.waves.reduce((a, v, i, all) => v.gain < all[a].gain ? i : a, 0), 1); cables.waves.push(fresh); }
const cableStyles = () => `${styleOfHalf(ONLY || "kick")}|${styleOfHalf(ONLY || "bass")}`, cableTone = () => ["kick", "bass"].flatMap((k) => (MOODS[styleOfHalf(ONLY || k)] || moodNow()).cable.flat());
function drawCables(now) {
  const dt = Math.min(.05, (now - cables.last) / 1000), late = now - cables.last; if (page !== "main") { cables.waves = []; cables.last = now; return; } const way = motionNow(), goal = cableTone(), before = cables.tone, tone = cables.tone = !before || way === "still" ? goal : before.map((v, i) => v + (goal[i] - v) * (1 - Math.exp(-dt / .14))), turning = tone.some((v, i) => Math.abs(v - goal[i]) > .004);
  cables.last = now; for (const v of cables.waves) { v.head += v.speed * dt; v.gain *= Math.exp(-dt / (v.speed < 400 ? 1.1 : .42)); } cables.waves = way === "still" ? [] : cables.waves.filter((v) => v.gain > .012 && v.head < 700); if (way !== "still") cables.time = (cables.time + dt * (way === "calm" ? .5 : 1)) % 3600;
  if (cables.plain) return plainCables(way, turning ? null : goal); const { gl, at } = cables; if (!gl) return;
  const c = gl.canvas, look = `${cableStyles()}|${way}|${c.clientWidth}|${scale}`, fresh = look !== cables.look; if (way === "still" && !fresh) return; const busy = cables.waves.length || turning;   // nothing plays: the light only breathes, a few pictures a second are enough
  if (!fresh && ++cables.turn % (busy ? cables.pace : Math.max(3, cables.pace))) return; cables.look = look; if (fresh) fitCables(); if (!c.width) return;
  cables.slow = busy && late > 34 ? cables.slow + 1 : Math.max(0, cables.slow - .5); if (cables.slow > 25) { cables.slow = 0; if (cables.fine > .3) cables.fine = Math.max(.3, cables.fine * .7); else cables.pace = Math.min(5, cables.pace + 1); fitCables(); }
  const data = new Float32Array(WAVES * 4); cables.waves.forEach((v, i) => data.set([v.head, v.gain * (.75 + .25 * get("w_energy")), v.seed, v.side], i * 4)); gl.uniform4fv(at.wave, data); gl.uniform3fv(at.tone, tone); gl.uniform2f(at.rest, .34, cables.time); gl.drawArrays(gl.TRIANGLES, 0, 3);
}
/** Without WebGL: the cables keep the colours of the style, painted once, and the whole of them brightens with the notes. */
function plainCables(way, tone) {
  const c = $("#cables"), { body, way: far, W, H } = cables.plain, most = Math.max(0, ...cables.waves.map((v) => v.gain)); c.style.opacity = Math.min(1, .45 + .55 * most).toFixed(2); if (!tone || cables.look === cableStyles()) return; cables.look = cableStyles();
  const w = W / 2, h = H / 2, x = c.getContext("2d"), out = x.createImageData(w * 2, h); c.width = w * 2; c.height = h; for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) { const q = 4 * (2 * j * W + 2 * i), r = body[q] / 255, g = body[q + 1] / 255; if (g < .012) continue; const s = .5 + .5 * Math.sin(far[q] / 22 + far[q + 1]), a = s < .5 ? 0 : 3, f = s < .5 ? s * 2 : s * 2 - 1, m = .7 * (2.3 * r * r + .3 * r + .1 * g); for (const at of [i, 2 * w - 1 - i]) { const o = 4 * (j * w * 2 + at), b = a + (at < w ? 0 : 9); for (let k = 0; k < 3; k++) out.data[o + k] = 255 * (tone[b + k] * (1 - f) + tone[b + 3 + k] * f); out.data[o + 3] = 160 * (1 - Math.exp(-m * 1.6)); } } x.putImageData(out, 0, 0);
}
