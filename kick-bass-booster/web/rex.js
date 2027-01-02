// ---------------------------------------------------------------- the skull bites every note, from the keys on the page, the host or the loop
const REX_VERTEX = "attribute vec2 a;varying vec2 p;void main(){p=vec2(a.x*.5+.5,.5-a.y*.5);gl_Position=vec4(a,0.,1.);}";
/** Works in pixels of the picture, 470 by 556. The jaw is everything under the upper teeth: it hangs from its hinges, and the dark of the mouth stretches. */
const REX_PIXEL = `precision highp float;varying vec2 p;uniform sampler2D skull;uniform float jaw,lift,tilt,glow,flash,ring,time,seed,wild;uniform vec3 light,tint;
float hash(float n){return fract(sin(n*127.1+seed*3.7)*43758.5453);}
float blob(vec2 v,vec2 c,vec2 r){v=(v-c)/r;return exp(-dot(v,v));}
float gum(float x){return x<20.?316.:x<65.?mix(316.,358.,(x-20.)/45.):x<90.?mix(358.,344.,(x-65.)/25.):x<118.?mix(344.,252.,(x-90.)/28.):252.;}
void main(){
  vec2 q=p*vec2(470.,556.),c=vec2(235.,250.),d=q-c;
  d/=1.+.03*lift;float s=sin(tilt),k=cos(tilt);d=vec2(k*d.x+s*d.y,k*d.y-s*d.x);
  float r=length(q-vec2(235.,350.)),wave=exp(-pow((r-ring*460.)/28.,2.))*max(0.,1.-ring*1.3)*smoothstep(.04,.2,ring);d+=normalize(q-vec2(235.,350.)+.01)*wave*-6.;
  vec2 u=c+d;float x=abs(u.x-235.),hang=smoothstep(190.,80.,x),up=max(jaw,0.)*.22,e=gum(x)-up;
  float w=mix(84.,28.,smoothstep(10.,50.,x))+20.*smoothstep(90.,115.,x),down=smoothstep(e,e+w+abs(jaw),u.y);
  u.y+=up*(1.-down)-jaw*hang*down*(1.-smoothstep(522.,556.,u.y));
  vec4 t=texture2D(skull,u/vec2(470.,556.));vec3 col=t.rgb*tint;float lum=dot(col,vec3(.3,.6,.1)),dark=smoothstep(.30,.03,lum);
  vec2 v=vec2(abs(u.x-235.),u.y);
  float eye=blob(v,vec2(73.,142.),vec2(19.,36.))+.75*blob(v,vec2(109.,122.),vec2(16.,34.)),core=blob(v,vec2(72.,146.),vec2(9.,17.)),spill=blob(v,vec2(88.,140.),vec2(62.,72.));
  float throat=blob(u,vec2(235.,372.+jaw*.5),vec2(64.,52.)),teeth=blob(u,vec2(235.,350.),vec2(120.,70.));
  float power=.55+.9*wild,el=(.34+glow*1.0+flash*.55)*power,tl=(.16+flash*.95+glow*.25)*power;
  col+=light*dark*eye*el+mix(light,vec3(1.,.8,.5),.5)*dark*core*el*el*.75;
  col+=(light+vec3(0.,.07,0.))*dark*throat*tl;
  col+=(light+.03)*lum*(spill*(glow*.55+flash*.35)+teeth*flash*.75);
  col+=vec3(1.,.25,.2)*wave*.14;
  float a=t.a;
  if(ring<1.4)for(int i=0;i<30;i++){float n=float(i);if(n>6.+24.*wild)break;float life=ring*(.75+hash(n)*.7);if(life>0.&&life<1.){float way=(hash(n+20.)-.5)*2.6;vec2 at=vec2(235.+(hash(n+40.)-.5)*80.,380.)+vec2(sin(way)*220.,-cos(way)*170.)*life*(.5+hash(n+60.))*(.75+.5*wild)+vec2(0.,90.*life*life);float spark=exp(-dot(q-at,q-at)/(1.4+3.*hash(n+80.)))*(1.-life);col+=vec3(1.,.5,.22)*spark*1.6;a=max(a,spark);}}
  gl_FragColor=vec4(min(col,1.)*a,a);
}`;
/** The raptor of KICK BOOSTER: two layers of one sculpture, the head and the lower jaw (art/raptor.py), and the light of the eyes and of the throat on each. `jaw` is in degrees. */
const RAPTOR_PIXEL = `precision highp float;varying vec2 p;uniform sampler2D skull,beam;uniform float jaw,lift,tilt,glow,flash,ring,time,seed,wild;uniform vec3 light,tint;
float hash(float n){return fract(sin(n*127.1+seed*3.7)*43758.5453);}
float blob(vec2 v,vec2 c,vec2 r){v=(v-c)/r;return exp(-dot(v,v));}
vec4 cell(sampler2D s,vec2 v,float n){vec2 k=v/vec2(470.,556.);return k.x<.002||k.x>.998||k.y<.002||k.y>.998?vec4(0.):texture2D(s,vec2((k.x+n)*.5,k.y));}
vec4 bone(vec2 v,float n,float el,float tl){
  vec4 t=cell(skull,v,n);vec2 b=cell(beam,v,n).rg;vec3 c=t.rgb*tint;float lum=dot(c,vec3(.3,.6,.1));
  c+=(light+.02)*b.r*(.25+lum)*el+(light+vec3(0.,.07,.02))*b.g*(.2+lum)*tl;
  return vec4(c,t.a);}
void main(){
  vec2 q=p*vec2(470.,556.),c=vec2(235.,250.),m=vec2(290.,330.),d=q-c;
  d/=1.+.03*lift;float s=sin(tilt),k=cos(tilt);d=vec2(k*d.x+s*d.y,k*d.y-s*d.x);
  float r=length(q-m),wave=exp(-pow((r-ring*460.)/28.,2.))*max(0.,1.-ring*1.3)*smoothstep(.04,.2,ring);d+=normalize(q-m+.01)*wave*-6.;
  vec2 u=c+d,v=u-jaw*vec2(-.001705*u.x-.007099*u.y+1.858332,.004205*u.x+.016858*u.y-4.394276);
  float power=.55+.9*wild,el=(.5+glow*2.2+flash*2.4)*power,tl=(.3+flash*1.9+glow*.5)*power;
  vec4 head=bone(u,0.,el,tl),low=bone(v,1.,el,tl);
  float dark=smoothstep(.22,.02,dot(head.rgb,vec3(.3,.6,.1)))*head.a,eye=blob(u,vec2(157.6,129.5),vec2(21.,27.)),core=blob(u,vec2(160.,131.),vec2(8.,10.));
  head.rgb+=light*dark*eye*(.28+glow*.6+flash*.8)*power+mix(light,vec3(1.,.8,.5),.5)*dark*core*(.3+glow*.7+flash*.9)*power;
  float a=head.a+low.a*(1.-head.a);vec3 col=(head.rgb*head.a+low.rgb*low.a*(1.-head.a))/max(a,.001);
  col+=vec3(1.,.25,.2)*wave*.14;
  if(ring<1.4)for(int i=0;i<30;i++){float n=float(i);if(n>6.+24.*wild)break;float life=ring*(.75+hash(n)*.7);if(life>0.&&life<1.){float way=(hash(n+20.)-.35)*2.4;vec2 at=vec2(320.+(hash(n+40.)-.5)*90.,350.)+vec2(sin(way)*230.,-cos(way)*150.)*life*(.5+hash(n+60.))*(.75+.5*wild)+vec2(0.,90.*life*life);float spark=exp(-dot(q-at,q-at)/(1.4+3.*hash(n+80.)))*(1.-life);col+=vec3(1.,.5,.22)*spark*1.6;a=max(a,spark);}}
  gl_FragColor=vec4(min(col,1.)*a,a);
}`, RAPTOR = ONLY === "kick", JAW = RAPTOR ? { rest: -10, open: 13.5, more: 2 } : { rest: -14, open: 32, more: 12 };
const rex = { gl: null, hit: 0, bite: 0, hold: 0, held: 0, jaw: 0, lift: 0, lean: 1, last: [0, 0], struck: -1e9, look: "", own: 0, awake: false, count: 0, fine: 1.5, took: 16, drew: 0 };
/** The page is seen first: without a graphics card, building the shader can hold it for many seconds. */
function buildRex() {
  const img = $("#rex img"), go = () => setTimeout(() => requestAnimationFrame(() => setTimeout(wakeRex, 60)), 0), load = (src) => { const i = new Image(); i.src = src; return i; };
  rex.sheets = RAPTOR ? [load(img.dataset.move), load(img.dataset.light)] : [img]; Promise.all([img, ...rex.sheets].map((i) => i.decode())).then(go, go);
}
function wakeRex() {
  const img = $("#rex img"), c = $("#rex canvas"), gl = c.getContext("webgl", { alpha: true, antialias: false }); if (!gl) return;                        // without WebGL the picture itself moves, see drawRex
  const part = (type, text) => { const s = gl.createShader(type); gl.shaderSource(s, text); gl.compileShader(s); return s; };
  const make = () => {
    const prog = gl.createProgram(); gl.attachShader(prog, part(gl.VERTEX_SHADER, REX_VERTEX)); gl.attachShader(prog, part(gl.FRAGMENT_SHADER, RAPTOR ? RAPTOR_PIXEL : REX_PIXEL)); gl.linkProgram(prog); const aside = gl.getExtension("KHR_parallel_shader_compile");
    const ready = () => { if (gl.isContextLost()) return; if (aside && !gl.getProgramParameter(prog, aside.COMPLETION_STATUS_KHR)) setTimeout(ready, 40); else if (gl.getProgramParameter(prog, gl.LINK_STATUS)) start(prog); }; ready();
  };
  const start = (prog) => {
    gl.useProgram(prog); gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer()); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW); const a = gl.getAttribLocation(prog, "a"); gl.enableVertexAttribArray(a); gl.vertexAttribPointer(a, 2, gl.FLOAT, false, 0, 0);
    rex.sheets.forEach((sheet, unit) => { gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, gl.createTexture()); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, sheet); for (const [k, v] of [[gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE], [gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR]]) gl.texParameteri(gl.TEXTURE_2D, k, v); }); if (RAPTOR) gl.uniform1i(gl.getUniformLocation(prog, "beam"), 1);
    rex.at = Object.fromEntries(["jaw", "lift", "tilt", "glow", "flash", "ring", "time", "seed", "wild", "light", "tint"].map((n) => [n, gl.getUniformLocation(prog, n)])); rex.gl = gl; rex.awake = true; img.style.opacity = 0;
  };
  c.addEventListener("webglcontextlost", (e) => { e.preventDefault(); rex.gl = null; img.style.opacity = 1; }); c.addEventListener("webglcontextrestored", make); make();
}
/** A note starts: a kick opens the jaws wide and snaps them shut, a bass holds them half open as long as it sounds. */
function rexNote(kick, force = 1) { if (ONLY === "bass" && !kick) { const now = performance.now(); rex.count++; rex.awake = true; cableNote(false, force); rex.hit = rex.struck = rex.held = now; rex.bite = .62 * force; rex.hold = Math.max(rex.hold, .34 * force); rex.lean = -rex.lean; return; } rex.count++; rex.awake = true; cableNote(kick, force); const now = performance.now(); if (kick) { rex.hit = now; rex.bite = force; rex.lean = -rex.lean; } else { rex.struck = now; rex.held = now; rex.hold = Math.max(rex.hold, .55 * force); } }
/** Notes that do not come from this page are seen in the levels of the engine. */
function rexMeters(kick, bass) {
  const now = performance.now(), was = rex.last; rex.last = [kick, bass]; if (now - rex.own < 140) return;
  if (kick > .05 && kick > was[0] * 1.3 && now - rex.hit > 70) rexNote(true, Math.min(1, .55 + kick * .6));
  if (bass > .04 && bass > was[1] * 1.15 && now - rex.held > 50) rexNote(false, Math.min(1, .5 + bass * .7)); else if (bass > was[1] * .8 && bass > .04) rex.held = now;
}
const calmly = matchMedia("(prefers-reduced-motion: reduce)");
/** How much the skull moves: all of it, a little, or not at all. The computer's own wish for less motion counts until the player chooses. */
const MOTIONS = { full: "The skull moves with every note.", calm: "The skull moves gently, without flashes.", still: "The skull stays still." }, motionNow = () => names.motion in MOTIONS ? names.motion : calmly.matches ? "calm" : "full";
function showMotion() { const b = $("#motion"), way = motionNow(), text = `Animation: ${way}. ${MOTIONS[way]}`; b.dataset.way = way; b.title = text; b.setAttribute("aria-label", text); }
function buildMotion() { $("#motion").onclick = () => { const all = Object.keys(MOTIONS); names.motion = all[(all.indexOf(motionNow()) + 1) % 3]; label(); showMotion(); say(`Animation: ${names.motion}. ${MOTIONS[names.motion]}`); }; showMotion(); }
/** The light and the air of each style. light: eyes and throat. tint: on the bone. cable: the three shades that run through the cables. scene: a filter on the place behind. fog: its colour and how thick it is. */
const MOODS = {
  Progressive: { cable: [[.34, .1, .06], [.82, .35, .14], [.93, .62, .37]], light: [1, .26, .06], tint: [1.05, .99, .9], scene: "sepia(.2) saturate(1.1) brightness(1.06)", fog: ["#b5653a", .08] },
  Twilight: { cable: [[.07, .12, .44], [.2, .3, .78], [.76, .29, .7]], light: [1, .06, .17], tint: [1, .94, 1.02], scene: "hue-rotate(-14deg) saturate(1.1) brightness(1.01)", fog: ["#6b2f42", .15] },
  Forest: { cable: [[.05, .23, .12], [.16, .55, .21], [.54, .76, .27]], light: [1, .2, .05], tint: [.95, 1, .87], scene: "sepia(.25) hue-rotate(18deg) brightness(1.01)", fog: ["#8b9a78", .24] },
  Darkpsy: { cable: [[.09, .03, .2], [.21, .07, .41], [.38, .16, .6]], light: [.9, .03, .03], tint: [.86, .8, .8], scene: "brightness(.88) saturate(.9)", fog: ["#4a0a10", .22] },
  "Hi-Tech": { cable: [[.07, .22, .34], [.18, .59, .74], [.64, .86, .92]], light: [1, .2, .2], tint: [.95, .99, 1.07], scene: "saturate(.4) contrast(1.1) brightness(1.06)", fog: ["#8b9096", .07] },
  Psycore: { cable: [[.39, .04, .07], [.81, .12, .1], [.91, .36, .32]], light: [1, .06, .02], tint: [1.12, .9, .86], scene: "saturate(1.6) brightness(1.11)", fog: ["#b3131c", .25] },
  Hypnotic: { cable: [[.09, .15, .29], [.27, .43, .69], [.62, .75, .88]], light: [.95, .15, .2], tint: [.86, .96, 1.1], scene: "saturate(.35) hue-rotate(-20deg) brightness(1.01)", fog: ["#8fa3b8", .21] },
  Classic: { cable: [[.34, .18, .05], [.79, .53, .14], [.92, .79, .41]], light: [1, .36, .08], tint: [1.1, 1.01, .84], scene: "sepia(.4) brightness(1.06)", fog: ["#c08a4a", .11] },
  Experimental: { cable: [[.07, .32, .34], [.18, .69, .6], [.82, .29, .59]], light: [1, .04, .3], tint: [1, .95, 1.06], scene: "hue-rotate(-32deg) saturate(1.1) brightness(1.01)", fog: ["#7a4468", .2] },
}, moodNow = () => MOODS[styleNow()] || MOODS.Darkpsy;
function showMood() { const m = moodNow(), beast = $("#beast"); if (beast.dataset.mood === styleNow()) return; beast.dataset.mood = styleNow(); $("#scene").style.filter = m.scene; beast.style.setProperty("--fog", m.fog[0]); beast.style.setProperty("--thick", m.fog[1]); beast.style.setProperty("--light", `rgb(${m.light.map((v) => Math.round(255 * v)).join()})`); }
function drawRex(now) {
  const look = `${styleNow()}|${motionNow()}|${get("w_energy")}`; if (look !== rex.look) { rex.look = look; rex.awake = true; } if (page !== "main" || !rex.awake) return; if (motionNow() === "still") { rex.hold = rex.bite = rex.jaw = 0; } const t = (now - rex.hit) / 1000, bite = t < .035 ? t / .035 : t < .07 ? 1 : Math.exp(-(t - .07) / .075), way = motionNow(), quiet = way === "full" ? 1 : way === "calm" ? .35 : 0, wild = .5 + .5 * get("w_energy");
  if (now - rex.held > 110) rex.hold *= .86; const kick = rex.bite * bite, want = Math.max(kick, rex.hold); rex.jaw += (want - rex.jaw) * (want > rex.jaw ? .75 : .5); rex.lift += (kick - rex.lift) * .55;
  const ring = Math.min(1.2, t / .55), glow = Math.min(1, rex.hold * 1.7) * (way === "full" ? 1 : .55), flash = rex.bite * Math.exp(-t / .09) * (way === "full" ? 1 : .25), still = rex.jaw < .004 && ring >= 1.2 && now - rex.struck > 200 && rex.hold < .004; if (still) { rex.jaw = rex.lift = rex.hold = 0; rex.awake = false; }
  $("#halo").style.opacity = Math.min(1, (.7 * flash + .45 * glow) * (.6 + .8 * wild)).toFixed(2);
  if (!rex.gl) { $("#rex img").style.transform = `scale(${1 + (.05 * rex.lift + .03 * rex.jaw) * quiet}) rotate(${rex.lean * rex.lift * quiet}deg)`; $("#rex img").style.filter = `brightness(${1 + .5 * flash}) saturate(${1 + glow})`; return; }
  // a machine without a graphics card gets fewer points, then the plain picture that moves: the sound and the rest of the window come first
  const step = now - rex.drew; rex.drew = now; if (step < 400) rex.took += (step - rex.took) * .15; if (rex.took > 45) { rex.took = 16; rex.fine /= 2; if (rex.fine < .5) { rex.gl = null; $("#rex canvas").hidden = true; $("#rex img").style.opacity = 1; return; } }
  const gl = rex.gl, c = gl.canvas, k = Math.min(rex.fine, (devicePixelRatio || 1) * scale), W = Math.round(c.clientWidth * k), H = Math.round(c.clientHeight * k); if (!W) return; if (c.width !== W || c.height !== H) { c.width = W; c.height = H; }
  gl.viewport(0, 0, W, H); const u = (n, v) => gl.uniform1f(rex.at[n], v); u("jaw", (JAW.open + JAW.more * (wild - .5)) * rex.jaw * quiet + JAW.rest); u("lift", rex.lift * quiet); u("tilt", rex.lean * .014 * rex.lift * quiet); u("glow", glow); u("flash", flash); u("wild", wild); { const m = moodNow(); gl.uniform3fv(rex.at.light, m.light); gl.uniform3fv(rex.at.tint, m.tint); } u("ring", quiet === 1 ? ring : 1.5); u("time", now / 1000); u("seed", rex.lean * (rex.count % 97)); gl.drawArrays(gl.TRIANGLES, 0, 3);
}

// ---------------------------------------------------------------- the keyboard of the main page
const isKick = (n) => ONLY ? ONLY === "kick" : n >= KICK_KEY, FIRST_KEY = ONLY === "kick" ? 48 : 24;      // one half alone has every key
const keyboard = { on: false, low: ONLY === "kick" ? 60 : 24, down: new Map(), size: 0 };
function keyDown(id, n) { if (keyboard.down.get(id) === n) return; keyUp(id); keyboard.down.set(id, n); post({ t: "on", n, v: 1 }); rex.own = performance.now(); rexNote(isKick(n)); for (const k of $$(`#keys [data-key="${n}"]`)) k.classList.add("down"); }
function keyUp(id) { const n = keyboard.down.get(id); if (n === undefined) return; keyboard.down.delete(id); if (![...keyboard.down.values()].includes(n)) { for (const k of $$(`#keys [data-key="${n}"]`)) k.classList.remove("down"); if (!isKick(n)) post({ t: "off", n }); } if (!isKick(n)) rex.held = performance.now() - 80; }
function showKeyboard() {
  const phone = document.body.classList.contains("phone"), size = phone ? 12 : 36, box = $("#keys"); $("#main").classList.toggle("keys", keyboard.on); $("#showkeys").setAttribute("aria-pressed", keyboard.on); $("#keyboard").hidden = !keyboard.on; $('[data-draw="sequencer"]').hidden = keyboard.on && !phone; $("#lower").hidden = $("#higher").hidden = !phone; if (!keyboard.on) return;
  if (!phone) keyboard.low = FIRST_KEY; box.replaceChildren(); const white = [0, 2, 4, 5, 7, 9, 11], whites = size / 12 * 7;
  for (let n = keyboard.low; n < keyboard.low + size; n++) { const o = n % 12, light = white.includes(o), at = Math.floor((n - keyboard.low) / 12) * 7 + white.filter((w) => w < o).length, k = el("button", light ? "white" : "black", o ? "" : noteName(n)); k.type = "button"; k.tabIndex = -1; k.dataset.key = n; k.setAttribute("aria-label", noteName(n)); const w = 100 / whites; k.style.left = `${light ? at * w : at * w - w * .3}%`; k.style.width = `${light ? w : w * .6}%`; box.append(k); }
  drawn = "";
}
function buildKeyboard() {
  const box = $("#keyboard"), key = (e) => document.elementFromPoint(e.clientX, e.clientY)?.closest("#keyboard [data-key]");
  box.addEventListener("pointerdown", (e) => { const k = e.target.closest("[data-key]"); if (!k || e.button) return; e.preventDefault(); box.setPointerCapture(e.pointerId); keyDown(e.pointerId, +k.dataset.key); });
  box.addEventListener("pointermove", (e) => { if (!keyboard.down.has(e.pointerId)) return; const k = key(e); if (k) keyDown(e.pointerId, +k.dataset.key); });
  for (const t of ["pointerup", "pointercancel"]) box.addEventListener(t, (e) => keyUp(e.pointerId));
  $("#showkeys").onclick = () => { keyboard.on = !keyboard.on; showKeyboard(); }; const by = (d) => { keyboard.low = Math.min(ONLY ? 84 : 48, Math.max(12, keyboard.low + d)); showKeyboard(); }; $("#lower").onclick = () => by(-12); $("#higher").onclick = () => by(12);
  // the letters of the computer play too, by their place: A W S E D... from C2, the space bar is the kick. In the plugin the host keeps its own.
  const LETTERS = "KeyA KeyW KeyS KeyE KeyD KeyF KeyT KeyG KeyY KeyH KeyU KeyJ KeyK KeyO KeyL".split(" "), noteOf = (e) => native || page !== "main" || !keyboard.on || e.ctrlKey || e.metaKey || e.altKey || /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName) ? -1 : e.code === "Space" && ONLY !== "bass" ? KICK_KEY : LETTERS.includes(e.code) ? (ONLY === "kick" ? 60 : 24) + LETTERS.indexOf(e.code) : -1;
  addEventListener("keydown", (e) => { const n = noteOf(e); if (n < 0) return; e.preventDefault(); if (!e.repeat) keyDown(e.code, n); }); addEventListener("keyup", (e) => { if (keyboard.down.has(e.code)) { e.preventDefault(); keyUp(e.code); } }); addEventListener("blur", () => { for (const id of [...keyboard.down.keys()]) keyUp(id); });
  keyboard.on = document.body.classList.contains("phone");       // on a phone it sits right under the skull
  showKeyboard();
}
