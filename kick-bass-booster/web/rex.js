// ---------------------------------------------------------------- the skull bites every note, from the keys on the page, the host or the loop
const REX_VERTEX = "attribute vec2 a;varying vec2 p;void main(){p=vec2(a.x*.5+.5,.5-a.y*.5);gl_Position=vec4(a,0.,1.);}";
/** Works in pixels of the picture, 486 by 278. The jaw is everything under the upper teeth: it slides down, and the dark of the mouth stretches. */
const REX_PIXEL = `precision highp float;varying vec2 p;uniform sampler2D skull;uniform float jaw,lift,tilt,glow,flash,ring,time,seed;
float hash(float n){return fract(sin(n*127.1+seed*3.7)*43758.5453);}
float gum(float x){return x<55.?mix(210.,224.,x/55.):x<78.?mix(224.,182.,(x-55.)/23.):mix(182.,146.,min(1.,(x-78.)/47.));}
void main(){
  vec2 q=p*vec2(486.,278.),c=vec2(243.,150.),d=q-c;
  d/=1.+.045*lift;float s=sin(tilt),k=cos(tilt);d=vec2(k*d.x+s*d.y,k*d.y-s*d.x);
  float r=length(q-vec2(243.,190.)),wave=exp(-pow((r-ring*420.)/26.,2.))*max(0.,1.-ring*1.3)*smoothstep(.04,.2,ring);d+=normalize(q-vec2(243.,190.)+.01)*wave*-7.;
  vec2 u=c+d;float x=abs(u.x-243.),in_=smoothstep(152.,112.,x),up=jaw*.32*in_*(1.-smoothstep(150.,215.,u.y)*.35);
  float edge=gum(x)-up,down=smoothstep(edge,edge+24.+jaw+75.*smoothstep(50.,85.,x),u.y)*in_;
  u.y+=up*(1.-down)-jaw*down;
  vec4 t=texture2D(skull,u/vec2(486.,278.));vec3 col=t.rgb;float lum=dot(col,vec3(.3,.6,.1)),dark=smoothstep(.34,.04,lum);
  vec2 e=vec2(abs(u.x-243.),u.y);
  float eye=exp(-dot((e-vec2(83.,76.))/vec2(17.,25.),(e-vec2(83.,76.))/vec2(17.,25.)))+.8*exp(-dot((e-vec2(44.,88.))/vec2(13.,24.),(e-vec2(44.,88.))/vec2(13.,24.)))+.35*exp(-dot((e-vec2(17.,118.))/vec2(9.,16.),(e-vec2(17.,118.))/vec2(9.,16.)));
  float throat=exp(-dot((u-vec2(243.,232.))/vec2(52.,34.),(u-vec2(243.,232.))/vec2(52.,34.)));
  col+=vec3(1.,.13,.09)*dark*eye*(glow*1.15+flash*.9);
  col+=vec3(1.,.2,.08)*dark*throat*(glow*.75+flash*.5);
  col+=vec3(1.,.3,.2)*lum*(flash*.55+glow*.12)*smoothstep(190.,40.,x);
  col+=vec3(1.,.25,.2)*wave*.16;
  float a=t.a;
  if(ring<1.4)for(int i=0;i<16;i++){float n=float(i),life=ring*(.75+hash(n)*.7);if(life>0.&&life<1.){float way=(hash(n+20.)-.5)*2.6;vec2 at=vec2(243.+(hash(n+40.)-.5)*70.,222.)+vec2(sin(way)*190.,-cos(way)*150.)*life*(.5+hash(n+60.))+vec2(0.,70.*life*life);float spark=exp(-dot(q-at,q-at)/(1.4+3.*hash(n+80.)))*(1.-life);col+=vec3(1.,.5,.22)*spark*1.6;a=max(a,spark);}}
  a=max(a,0.);gl_FragColor=vec4(min(col,1.)*a,a);
}`;
const rex = { gl: null, hit: 0, bite: 0, hold: 0, held: 0, jaw: 0, lift: 0, lean: 1, last: [0, 0], own: 0, awake: false, count: 0, fine: 1.5, took: 16, drew: 0 };
/** The page is seen first: without a graphics card, building the shader can hold it for many seconds. */
function buildRex() { const go = () => setTimeout(() => requestAnimationFrame(() => setTimeout(wakeRex, 60)), 0); $("#rex img").decode().then(go, go); }
function wakeRex() {
  const img = $("#rex img"), c = $("#rex canvas"), gl = c.getContext("webgl", { alpha: true, antialias: false }); if (!gl) return;                        // without WebGL the picture itself moves, see drawRex
  const part = (type, text) => { const s = gl.createShader(type); gl.shaderSource(s, text); gl.compileShader(s); return s; };
  const make = () => {
    const prog = gl.createProgram(); gl.attachShader(prog, part(gl.VERTEX_SHADER, REX_VERTEX)); gl.attachShader(prog, part(gl.FRAGMENT_SHADER, REX_PIXEL)); gl.linkProgram(prog); const aside = gl.getExtension("KHR_parallel_shader_compile");
    const ready = () => { if (gl.isContextLost()) return; if (aside && !gl.getProgramParameter(prog, aside.COMPLETION_STATUS_KHR)) setTimeout(ready, 40); else if (gl.getProgramParameter(prog, gl.LINK_STATUS)) start(prog); }; ready();
  };
  const start = (prog) => {
    gl.useProgram(prog); gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer()); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW); const a = gl.getAttribLocation(prog, "a"); gl.enableVertexAttribArray(a); gl.vertexAttribPointer(a, 2, gl.FLOAT, false, 0, 0);
    gl.bindTexture(gl.TEXTURE_2D, gl.createTexture()); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, img); for (const [k, v] of [[gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE], [gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
    rex.at = Object.fromEntries(["jaw", "lift", "tilt", "glow", "flash", "ring", "time", "seed"].map((n) => [n, gl.getUniformLocation(prog, n)])); rex.gl = gl; rex.awake = true; img.style.opacity = 0;
  };
  c.addEventListener("webglcontextlost", (e) => { e.preventDefault(); rex.gl = null; img.style.opacity = 1; }); c.addEventListener("webglcontextrestored", make); make();
}
/** A note starts: a kick opens the jaws wide and snaps them shut, a bass holds them half open as long as it sounds. */
function rexNote(kick, force = 1) { rex.count++; rex.awake = true; const now = performance.now(); if (kick) { rex.hit = now; rex.bite = force; rex.lean = -rex.lean; } else { rex.held = now; rex.hold = Math.max(rex.hold, .55 * force); } }
/** Notes that do not come from this page are seen in the levels of the engine. */
function rexMeters(kick, bass) {
  const now = performance.now(), was = rex.last; rex.last = [kick, bass]; if (now - rex.own < 140) return;
  if (kick > .05 && kick > was[0] * 1.3 && now - rex.hit > 70) rexNote(true, Math.min(1, .55 + kick * .6));
  if (bass > .04 && bass > was[1] * 1.15 && now - rex.held > 50) rexNote(false, Math.min(1, .5 + bass * .7)); else if (bass > was[1] * .8 && bass > .04) rex.held = now;
}
const calmly = matchMedia("(prefers-reduced-motion: reduce)");
function drawRex(now) {
  if (page !== "main" || !rex.awake) return; const t = (now - rex.hit) / 1000, bite = t < .035 ? t / .035 : t < .07 ? 1 : Math.exp(-(t - .07) / .075), quiet = calmly.matches ? 0 : 1;
  if (now - rex.held > 110) rex.hold *= .86; const kick = rex.bite * bite, want = Math.max(kick, rex.hold); rex.jaw += (want - rex.jaw) * (want > rex.jaw ? .75 : .5); rex.lift += (kick - rex.lift) * .55;
  const ring = Math.min(1.2, t / .55), glow = Math.max(rex.jaw, rex.hold * 1.3), flash = rex.bite * Math.exp(-t / .09), still = rex.jaw < .004 && ring >= 1.2 && rex.hold < .004; if (still) { rex.jaw = rex.lift = rex.hold = 0; rex.awake = false; }
  if (!rex.gl) { $("#rex img").style.transform = `scale(${1 + (.05 * rex.lift + .03 * rex.jaw) * quiet}) rotate(${rex.lean * rex.lift * quiet}deg)`; $("#rex img").style.filter = `brightness(${1 + .5 * flash}) saturate(${1 + glow})`; return; }
  // a machine without a graphics card gets fewer points, then the plain picture that moves: the sound and the rest of the window come first
  const step = now - rex.drew; rex.drew = now; if (step < 400) rex.took += (step - rex.took) * .15; if (rex.took > 45) { rex.took = 16; rex.fine /= 2; if (rex.fine < .5) { rex.gl = null; $("#rex canvas").hidden = true; $("#rex img").style.opacity = 1; return; } }
  const gl = rex.gl, c = gl.canvas, k = Math.min(rex.fine, (devicePixelRatio || 1) * scale), W = Math.round(c.clientWidth * k), H = Math.round(c.clientHeight * k); if (!W) return; if (c.width !== W || c.height !== H) { c.width = W; c.height = H; }
  gl.viewport(0, 0, W, H); const u = (n, v) => gl.uniform1f(rex.at[n], v); u("jaw", 25 * rex.jaw * quiet); u("lift", rex.lift * quiet); u("tilt", rex.lean * .022 * rex.lift * quiet); u("glow", glow); u("flash", flash); u("ring", quiet ? ring : 1.2); u("time", now / 1000); u("seed", rex.lean * (rex.count % 97)); gl.drawArrays(gl.TRIANGLES, 0, 3);
}

// ---------------------------------------------------------------- the keyboard of the main page
const keyboard = { on: false, low: 24, down: new Map(), size: 0 };
function keyDown(id, n) { if (keyboard.down.get(id) === n) return; keyUp(id); keyboard.down.set(id, n); post({ t: "on", n, v: 1 }); rex.own = performance.now(); rexNote(n >= KICK_KEY); for (const k of $$(`#keys [data-key="${n}"]`)) k.classList.add("down"); }
function keyUp(id) { const n = keyboard.down.get(id); if (n === undefined) return; keyboard.down.delete(id); if (![...keyboard.down.values()].includes(n)) { for (const k of $$(`#keys [data-key="${n}"]`)) k.classList.remove("down"); if (n < KICK_KEY) post({ t: "off", n }); } if (n < KICK_KEY) rex.held = performance.now() - 80; }
function showKeyboard() {
  const phone = document.body.classList.contains("phone"), size = phone ? 12 : 36, box = $("#keys"); $("#main").classList.toggle("keys", keyboard.on); $("#showkeys").setAttribute("aria-pressed", keyboard.on); $("#keyboard").hidden = !keyboard.on; $('[data-draw="sequencer"]').hidden = keyboard.on && !phone; $("#lower").hidden = $("#higher").hidden = !phone; if (!keyboard.on) return;
  if (!phone) keyboard.low = 24; box.replaceChildren(); const white = [0, 2, 4, 5, 7, 9, 11], whites = size / 12 * 7;
  for (let n = keyboard.low; n < keyboard.low + size; n++) { const o = n % 12, light = white.includes(o), at = Math.floor((n - keyboard.low) / 12) * 7 + white.filter((w) => w < o).length, k = el("button", light ? "white" : "black", o ? "" : noteName(n)); k.type = "button"; k.tabIndex = -1; k.dataset.key = n; k.setAttribute("aria-label", noteName(n)); const w = 100 / whites; k.style.left = `${light ? at * w : at * w - w * .3}%`; k.style.width = `${light ? w : w * .6}%`; box.append(k); }
  drawn = "";
}
function buildKeyboard() {
  const box = $("#keyboard"), key = (e) => document.elementFromPoint(e.clientX, e.clientY)?.closest("#keyboard [data-key]");
  box.addEventListener("pointerdown", (e) => { const k = e.target.closest("[data-key]"); if (!k || e.button) return; e.preventDefault(); box.setPointerCapture(e.pointerId); keyDown(e.pointerId, +k.dataset.key); });
  box.addEventListener("pointermove", (e) => { if (!keyboard.down.has(e.pointerId)) return; const k = key(e); if (k) keyDown(e.pointerId, +k.dataset.key); });
  for (const t of ["pointerup", "pointercancel"]) box.addEventListener(t, (e) => keyUp(e.pointerId));
  $("#showkeys").onclick = () => { keyboard.on = !keyboard.on; showKeyboard(); }; const by = (d) => { keyboard.low = Math.min(48, Math.max(12, keyboard.low + d)); showKeyboard(); }; $("#lower").onclick = () => by(-12); $("#higher").onclick = () => by(12);
  // the letters of the computer play too, by their place: A W S E D... from C2, the space bar is the kick. In the plugin the host keeps its own.
  const LETTERS = "KeyA KeyW KeyS KeyE KeyD KeyF KeyT KeyG KeyY KeyH KeyU KeyJ KeyK KeyO KeyL".split(" "), noteOf = (e) => native || page !== "main" || !keyboard.on || e.ctrlKey || e.metaKey || e.altKey || /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName) ? -1 : e.code === "Space" ? KICK_KEY : LETTERS.includes(e.code) ? 24 + LETTERS.indexOf(e.code) : -1;
  addEventListener("keydown", (e) => { const n = noteOf(e); if (n < 0) return; e.preventDefault(); if (!e.repeat) keyDown(e.code, n); }); addEventListener("keyup", (e) => { if (keyboard.down.has(e.code)) { e.preventDefault(); keyUp(e.code); } }); addEventListener("blur", () => { for (const id of [...keyboard.down.keys()]) keyUp(id); });
  keyboard.on = document.body.classList.contains("phone");       // on a phone it sits right under the skull
  showKeyboard();
}
