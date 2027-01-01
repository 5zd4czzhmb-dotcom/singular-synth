// The bass of the song: where it comes from, what was understood of it, and how Generate and the phrases follow it.
// The listening is done by core/src/Bass.cpp; in the plugin, a bass that shares its notes needs no file (shared/BassLink.h).
// Joined in front of app.js by build.py: functions and plain data only.
let bassNow = null, hearing = false;                             // { text, name, linked, bpm, root, scale, steps, bars }
const KEY_A = 65, keyIn = (c) => (c === "." ? -1 : c === "?" ? -2 : c < "a" ? c.charCodeAt(0) - KEY_A + 24 : c.charCodeAt(0) - 97 + 50), keyOut = (k) => (k === -1 ? "." : k < 0 ? "?" : String.fromCharCode(k < 50 ? KEY_A + k - 24 : 97 + k - 50));
function readBass(v) { const f = String(v?.text || "").split("|"); if (f.length !== 5 || f[0] !== "1" || !/[A-Za-z]/.test(f[4]) || f[4].length % 16) return null; return { text: v.text, name: v.name || "", linked: !!v.linked, bpm: +f[1] / 100, root: +f[2], scale: +f[3], steps: [...f[4]].map(keyIn), bars: f[4].length / 16 }; }
const restAt = (b, k) => !b.steps.slice(k * 16, k * 16 + 16).some((x) => x !== -1), breaksOf = (b) => { let n = 0; for (let k = 0; k < b.bars; k++) n += restAt(b, k) && !(k && restAt(b, k - 1)); return n; };
const follows = () => tools.follow && !!bassNow, wordsOf = (b) => { const n = breaksOf(b); return `${KEYNAMES[b.root]}${n ? ` · ${n} break${n > 1 ? "s" : ""}` : ""}`; };
/** a new bass, or none; `tell`: the user is waiting for an answer */
function gotBass(v, tell) {
  const was = bassNow, b = readBass(v); hearing = false; bassNow = b; if (b && (!was || was.root !== b.root || was.scale !== b.scale)) { song.ask.root = b.root; if (b.scale >= 0) song.ask.scale = b.scale; songChanged(); } if (!native) memory.put("vortex-bass", b && { text: b.text, name: b.name }); drawCreate(); sings.forEach((f) => f());
  if (tell) notice(b ? `Basse trouvée : ${KEYNAMES[b.root]}, ${b.bars} mesure${b.bars > 1 ? "s" : ""}, ${breaksOf(b) || "aucun"} break${breaksOf(b) > 1 ? "s" : ""}. Generate la suit.` : "");
}
const noBass = () => { hearing = false; drawCreate(); notice("Je n'entends pas de basse dans ce fichier."); };
/** the audio, in mono at a low rate: a whole song stays light */
async function bassFile(f) {
  if (!f || hearing) return; if (f.size > 400e6) return notice("Ce fichier est trop lourd."); hearing = true; drawCreate();
  try {
    const data = await f.arrayBuffer(); let a = null; for (const rate of [11025, 22050, 44100]) try { a = await new OfflineAudioContext(1, 1, rate).decodeAudioData(data.slice(0)); break; } catch { a = null; } if (!a) { hearing = false; drawCreate(); return notice("Ce fichier n'est pas lisible ici. Essaie en WAV ou en MP3."); }
    const n = Math.min(a.length, a.sampleRate * 1500), x = new Float32Array(n); for (let c = 0; c < a.numberOfChannels; c++) { const d = a.getChannelData(c); for (let i = 0; i < n; i++) x[i] += d[i] / a.numberOfChannels; }
    if (native) { const q = new Uint8Array(n * 2), v = new DataView(q.buffer); for (let i = 0; i < n; i++) v.setInt16(2 * i, clamp(Math.round(x[i] * 32767), -32768, 32767), true); let s = ""; for (let i = 0; i < q.length; i += 32768) s += String.fromCharCode(...q.subarray(i, i + 32768)); return post({ t: "bassfile", name: f.name, rate: a.sampleRate, data: btoa(s) }); }
    await new Promise((r) => setTimeout(r, 30)); const w = await wasmHere(); new Float32Array(w.memory.buffer, w.vx_room(n, 1), n).set(x); if (!w.vx_hear(a.sampleRate, 0)) return noBass(); gotBass({ text: bassText(w), name: f.name }, true);
  } catch (e) { console.warn(e); noBass(); }
}
const bassText = (w) => { const m = new Uint8Array(w.memory.buffer, w.vx_text(), 17000); return Array.from(m.subarray(0, m.indexOf(0)), (c) => String.fromCharCode(c)).join(""); };
/** gives the bass to the engine of the page, or tells it to forget it */
function bringBass(w) { const on = follows(); if (on) { const t = bassNow.text, m = new Uint8Array(w.memory.buffer, w.vx_text(), t.length + 1); for (let i = 0; i < t.length; i++) m[i] = t.charCodeAt(i); m[t.length] = 0; } w.vx_follow(on ? 1 : 0); return on; }
/** the key was read wrong: every note moves with it, by the shortest way */
function rootBass(r) { const b = bassNow; let by = (r - b.root + 12) % 12; if (by > 6) by -= 12; if (!by) return; const f = b.text.split("|"); f[2] = r; f[4] = b.steps.map((k) => keyOut(k < 0 ? k : clamp(k + by, 24, 75))).join(""); const v = { text: f.join("|"), name: b.name }; if (native) post({ t: "bassset", ...v }); gotBass(v); }
function forgetBass() { if (native) post({ t: "bassclear" }); gotBass(null); }

// what Generate asks of the phrase, by family: [part, mood]
const LINES = [[0, 3], [0, 5], [0, 2], [0, 0], [0, 1], [1, 3], [2, 0], [0, 4], [0, 5], [1, 2], [1, 5], [0, 4]];
/** after a sound made for this song, its phrases */
function lineFor(kind) { const [role, mood] = LINES[kind] || LINES[0], a = song.ask; a.role = role; a.mood = Math.random() < 0.7 ? mood : Math.floor(Math.random() * MOODS.length); a.density = 0.5 + 0.3 * Math.random(); a.wild = 0.2 + 0.3 * Math.random(); tying = name; compose(false); }

function buildBass(flip) {
  const draw = (c, f) => { const [g, w, h] = sheet(c); if (w) { g.clearRect(0, 0, w, h); f(g, w, h); } };
  const panel = el("div", "drop"); panel.id = "x-bass"; panel.hidden = true; const told = el("p", "told"), beat = el("canvas"), map = el("canvas"), file = el("input"); beat.id = "b-beat"; map.id = "b-map"; beat.setAttribute("role", "img"); map.setAttribute("role", "img"); beat.setAttribute("aria-label", "Rythme de la basse sur une mesure"); map.setAttribute("aria-label", "Basse et breaks sur le morceau"); file.type = "file"; file.accept = "audio/*,.wav,.mp3,.aif,.aiff,.flac"; file.hidden = true; file.id = "b-file"; file.onchange = () => { bassFile(file.files[0]); file.value = ""; };
  const load = press("Load bass or song", "Un fichier audio de ta basse, ou du morceau entier pour suivre aussi les breaks. Il doit commencer au début d'une mesure", () => { if (native) { hearing = true; drawCreate(); post({ t: "bassbrowse" }); } else file.click(); }, "b-load"), off = press("Forget", "Oublie cette basse : Generate redevient libre", forgetBass, "b-off"); load.classList.add("make");
  const key = el("label", "choice"), keys = el("select"); keys.id = "b-root"; KEYNAMES.forEach((n, k) => { const o = el("option", "", n); o.value = k; keys.append(o); }); keys.onchange = () => { rootBass(+keys.value); keys.blur(); }; key.title = "Si la note trouvée n'est pas la bonne, choisis-la ici"; key.append(el("span", "name", "Key"), keys);
  const flag = (k, label, title) => { const b = press(label, title, () => { tools[k] = !tools[k]; toolsChanged(); sings.forEach((f) => f()); }, "b-" + k); painters.push(() => b.setAttribute("aria-pressed", tools[k])); return b; };
  const line = (...k) => { const d = el("div", "line"); d.append(...k); return d; }; panel.append(told, beat, map, line(load, key, off), line(flag("follow", "Follow", "Generate et Compose suivent cette basse"), flag("line", "Phrase too", "Generate écrit aussi la phrase : avec la basse, pendant les breaks, et la montée avant son retour")), file);
  const show = () => { const b = bassNow; told.textContent = hearing ? "Listening…" : b ? `${b.linked ? "Live" : "File"} · ${b.name} · ${Math.round(b.bpm * 100) / 100} BPM · ${b.bars} bars` : native ? "Kick Bass Booster se branche tout seul dès que sa version partage ses notes. Pour une autre basse : charge son fichier, ou le morceau entier." : "Charge le fichier de ta basse, ou le morceau entier pour suivre aussi ses breaks."; load.disabled = hearing; beat.hidden = map.hidden = key.hidden = off.hidden = !b; keys.disabled = !!b?.linked; if (!b || panel.hidden) return; keys.value = b.root;
    draw(beat, (g, w, h) => { const n = Array(16).fill(0); let bars = 0; for (let k = 0; k < b.bars; k++) if (!restAt(b, k) && b.steps[k * 16] !== -2) { bars++; for (let i = 0; i < 16; i++) n[i] += b.steps[k * 16 + i] >= 0; } const s = w / 16; for (let i = 0; i < 16; i++) { const v = n[i] / Math.max(1, bars); g.fillStyle = "#00000055"; g.fillRect(i * s + 1, 0, s - 2, h); g.fillStyle = i % 4 ? "#9f7ccb" : "#cfc6b2"; g.globalAlpha = 0.25 + 0.75 * v; g.fillRect(i * s + 1, h * (1 - v), s - 2, h * v); g.globalAlpha = 1; } });
    draw(map, (g, w, h) => { const s = w / b.bars; for (let k = 0; k < b.bars; k++) { const rest = restAt(b, k), part = b.steps.slice(k * 16, k * 16 + 16); g.fillStyle = part.every((x) => x === -2) ? "#ffffff14" : rest ? "#f0bd84" : "#9f7ccb"; g.globalAlpha = rest ? 1 : 0.75; g.fillRect(k * s, rest ? h * 0.55 : h * 0.15, Math.max(1, s - (s > 4 ? 1 : 0)), rest ? h * 0.3 : h * 0.7); } g.globalAlpha = 1; }); };
  const open = press("Bass", "La basse de ton morceau : Generate la suit, avec ses breaks", () => { flip(panel); show(); }, "x-bass-open"); painters.push(() => { open.textContent = hearing ? "Bass…" : bassNow ? `Bass ${wordsOf(bassNow)}` : "Bass"; open.classList.toggle("live", follows()); show(); });
  return [open, panel];
}
