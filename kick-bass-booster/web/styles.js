// What each style usually plays: at least four patterns, and three fills. A pattern is two lines, a sign for each step, | between bars.
// Kick: x a hit, o a softer one, : two in one step. Bass: 0 to 9, a, b, c the semitones above the root; v and w, 2 and 5 below; "," the root played softly; r, t, q the root 2, 3, 4 times in the step; _ holds the note before.
const FLOOR = "x...x...x...x...", STYLE_PATTERNS = [
  ["Progressive", "Offbeat Pulse", FLOOR, "..0_..0_..0_..0_"],
  ["Progressive", "Deep Roll", FLOOR, ".,00.,00.,00.,00"],
  ["Progressive", "Long Answer", `${FLOOR}|${FLOOR}`, "..0_..00..0_..30|..0_..00..5_..3_"],
  ["Progressive", "Lifted Bar", `${FLOOR}|x...x...x...x.o.`, ".000.000.000.00c|.000.000.000.0.."],
  ["Twilight", "Night Roll", FLOOR, ".000.000.000.003"],
  ["Twilight", "Climbing Dark", `${FLOOR}|${FLOOR}`, ".000.000.000.000|.000.000.333.531"],
  ["Twilight", "Missing Step", FLOOR, ".00,.0.0.00,.0r0"],
  ["Twilight", "Tritone", `${FLOOR}|${FLOOR}`, ".000.006.000.0c0|.000.006.000.6r0"],
  ["Forest", "Three Roots", "x..x..x..x..", ".00.00.00.00"],
  ["Forest", "Crooked Path", "x..x..x..x..|x..x..x..x.o", ".0,.00.0,.30|.0,.00.r0.v."],
  ["Forest", "Hopping", FLOOR, "..,0.0.0..,0.r.0"],
  ["Forest", "Undergrowth", `${FLOOR}|${FLOOR}`, ".0,0.0,3.0,0.v,0|.0,0.0,3.r,0.5,1"],
  ["Darkpsy", "Black Roll", FLOOR, ".000.000.000.000"],
  ["Darkpsy", "Half Step Down", `${FLOOR}|${FLOOR}`, ".000.000.000.111|.000.000.0r0.10v"],
  ["Darkpsy", "Pits", `${FLOOR}|x...x...x.......`, ".000.0.0.000.r.0|.000.0.0.00_____"],
  ["Darkpsy", "Sick Triplets", "x..x..x..x..|x..x..x..x..", ".00.00.00.01|.00.0r.00.60"],
  ["Hi-Tech", "Machine Roll", FLOOR, ".000.00r.000.0r0"],
  ["Hi-Tech", "Octave Sparks", FLOOR, ".00c.000.0c0.00r"],
  ["Hi-Tech", "Broken Clock", `${FLOOR}|x...x...x.x.x...`, ".0r0.00t.000.c0r|.0r0.00t.0.0.q.q"],
  ["Hi-Tech", "Twenty-Four", FLOOR, ".00000.00000.00000.00c00"],
  ["Hi-Tech", "Low End Out", `${FLOOR}|${FLOOR}|${FLOOR}|x...............`, ".000.000.000.000|.000.000.000.00r|.000.000.000.000|..........r.r.tq"],
  ["Psycore", "Thirds", "x..x..x..x..", ".00.00.00.0r"],
  ["Psycore", "Double Hammer", "x...x...x...x.:.", ".0r0.0r0.0r0.r.r"],
  ["Psycore", "No Mercy", `x...x...x...x...|x.x.x.x.x.x.::::`, ".r0r.r0r.r0r.t0t|.0.0.0.0.r.r...."],
  ["Psycore", "Torn Bar", "x...x..x..x.x...", ".000.r0.0r.0.q.q"],
  ["Hypnotic", "Slow Hinge", FLOOR, "..0_..0_..,0..0_"],
  ["Hypnotic", "Late Answer", `${FLOOR}|${FLOOR}`, "..0_..0_..0_..00|..0_..0_..0_.v.."],
  ["Hypnotic", "Under Water", `${FLOOR}|${FLOOR}`, ".,0_.,0_.,0_.,0_|.,0_.,0_.,3_.,0_"],
  ["Hypnotic", "Eight Bar Drift", Array(8).fill(FLOOR).join("|"), "..0_..0_..0_..0_|..0_..0_..0_..,0|..0_..0_..0_..0_|..0_..0_..3_..0_|..0_..0_..0_..0_|..0_..0_..0_..,0|..0_..0_..5_..3_|..0_..0_..0_...."],
  ["Hypnotic", "Hidden Step", `${FLOOR}|${FLOOR}`, "..0_.,0_..0_.0,.|..0_.,0_..3_.0v."],
  ["Hypnotic", "Breathing In", `${FLOOR}|${FLOOR}|${FLOOR}|x...x...x...x.o.`, "..0_..,...0_..,0|..0_..,...0_.v.0|..0_..,...0_..,0|..0_..3_..1_...."],
  ["Hypnotic", "Seven Turns", `${FLOOR}|${FLOOR}`, "..0..,0..0.0..0,|..0..,0...0..v0."],
  ["Hypnotic", "Counterweight", `${FLOOR}|${FLOOR}`, ".,00..0_.,00..0_|.,00..0_.,03..v_"],
  ["Hypnotic", "Slow Machine", `${FLOOR}|${FLOOR}|${FLOOR}|${FLOOR}`, ".,0,.,0,.,0,.,0,|.,0,.,0,.,3,.,0,|.,0,.,0,.,0,.,0,|.,0,.,5,.,3,.r.."],
  ["Hypnotic", "Off The Shoulder", `${FLOOR}|${FLOOR}`, "..0r..0_..0,..0_|..0r..0_..3,..0."],
  ["Classic", "Sixteenths Forever", FLOOR, ".,00.0,0.,00.0,0"],
  ["Classic", "Offbeat Sunrise", `${FLOOR}|${FLOOR}`, "..0...0...0...0.|..0...0...3...5."],
  ["Classic", "Gallop", FLOOR, "..00..00..00..00"],
  ["Classic", "Octave Rider", `${FLOOR}|${FLOOR}`, ".0c0.0c0.0c0.0c0|.0c0.0c0.3c3.5c3"],
  ["Classic", "Minor Climb", `${FLOOR}|${FLOOR}|${FLOOR}|${FLOOR}`, ".000.000.000.000|.333.333.333.333|.555.555.555.555|.333.333.000.00r"],
  ["Experimental", "Loose Contact", "x...x..x..x.x...", "..0,.0..,..r..0."],
  ["Experimental", "Five Against Four", FLOOR, "..0..0...0.,..0."],
  ["Experimental", "Buffer Error", `${FLOOR}|x...x...x.:.....`, ".0.t.0.0.0.r.0.0|.0.t.0.0.....tqq"],
  ["Experimental", "Bent Thirds", "x..x..x..x..|x..x..x..xo.", ".0c.0..6..0r|.0c.0..6...."],
].map(([style, name, kicks, basses]) => ({ style, name, kicks, basses }));
/** One half alone: the kick has rhythms of its own. The plain four to the floor is a mode, so it is not among them. */
const KICK_PATTERNS = [
  ["Progressive", "Soft Pickup", `${FLOOR}|x...x...x...x..o`],
  ["Progressive", "Short Breath", `${FLOOR}|${FLOOR}|${FLOOR}|x...x...x.......`],
  ["Progressive", "Two Steps In", `${FLOOR}|${FLOOR}|${FLOOR}|x...x...x...x.o.`],
  ["Twilight", "Night March", "x...x...x...x...|x...x...x..ox..."],
  ["Twilight", "Missing Third", `${FLOOR}|x...x.......x...`],
  ["Twilight", "Push Forward", `${FLOOR}|x...x...x..xx..o`],
  ["Forest", "Limping", "x.ox..x.ox.."],
  ["Forest", "Crooked Root", "x..x..x..x.o|x..xo.x..x.."],
  ["Forest", "Hollow Steps", `${FLOOR}|x..ox...x...x.o.`],
  ["Darkpsy", "The Pit", `${FLOOR}|${FLOOR}|${FLOOR}|x...x...........`],
  ["Darkpsy", "Heavy Drag", "x...x...x...xo..|x...x...x...x..."],
  ["Darkpsy", "Black Triplets", "x..x..x..x..|x..x..x..xoo"],
  ["Hi-Tech", "Micro Cuts", `${FLOOR}|x...x...x...:.:.`],
  ["Hi-Tech", "Broken Clock", `${FLOOR}|x...x...x.x.x...`],
  ["Hi-Tech", "Needle", "x...x...x...x...|x...x...x.o.x.o:"],
  ["Hi-Tech", "Machine Stop", `${FLOOR}|${FLOOR}|${FLOOR}|x...........x.x.`],
  ["Psycore", "Double Hammer", "x...x...x...x.:."],
  ["Psycore", "No Mercy", `${FLOOR}|x.x.x.x.x.x.::::`],
  ["Psycore", "Torn Bar", "x...x..x..x.x..."],
  ["Psycore", "Stampede", `${FLOOR}|x...x.xxx...x.xx`],
  ["Hypnotic", "Slow Breath", `${FLOOR}|${FLOOR}|${FLOOR}|x...x...x......o`],
  ["Hypnotic", "Hidden Foot", "x...x...x...x...|x...x..ox...x..."],
  ["Hypnotic", "Half Light", "x.......x......."],
  ["Classic", "Goa Step", `${FLOOR}|${FLOOR}|${FLOOR}|x...x...x.x.x.x.`],
  ["Classic", "Sunrise Break", `${Array(7).fill(FLOOR).join("|")}|x...............`],
  ["Classic", "Big Stomp", "x...x...x...x.x.|x...x...x.x.x..."],
  ["Experimental", "Loose Contact", "x..x...x..x...x."],
  ["Experimental", "Five Against Four", "x....x....x....x"],
  ["Experimental", "Buffer Error", `${FLOOR}|x...x...x.:.....`],
].map(([style, name, kicks]) => ({ style, name, kicks, basses: "" }));
/** What is offered here. */
const PATTERNS = ONLY === "kick" ? KICK_PATTERNS : STYLE_PATTERNS;
/** The notes a pattern stands for. */
function writeStyle({ kicks, basses }) {
  const notes = [], bars = kicks.split("|").length, tones = { ",": 0, r: 0, t: 0, q: 0, v: -2, w: -5, a: 10, b: 11, c: 12 }, cuts = { r: 2, t: 3, q: 4, ":": 2 };
  for (const [lane, text] of [[KICK, kicks], [BASS, basses]].filter(([lane]) => ownLane(lane))) text.split("|").forEach((bar, b) => { const step = BAR / bar.length; let last = null; [...bar].forEach((c, k) => {
    const at = b * BAR + k * step; if (c === "_") { if (last) last.length += step; return; } last = null; if (c === ".") return;
    last = lane === KICK ? note(KICK, at, c === ":" ? step : 240, c === "o" ? .7 : 1, 0, 1, cuts[c] || 1) : note(BASS, at, step, c === "," ? .6 : (at + step) % BEAT ? .9 : 1, tones[c] ?? +c, 1, cuts[c] || 1); notes.push(last);
  }); }); return { bars, notes: notes.sort(inOrder), curves: {}, fills: [] };
}
/** The pattern of a style this loop is, or -1: nobody has changed a note of it. */
const styleOf = (p) => { const key = (l) => JSON.stringify(l.map((n) => [n.lane, n.at, n.length, n.velocity, n.pitch, n.chance, n.repeat, n.look])), mine = key(p.notes.filter((n) => !n.f)); return PATTERNS.findIndex((s) => { const w = writeStyle(s); return p.bars % w.bars === 0 && key(tiled(w, p.bars).notes) === mine; }); };
/** The notes of the loop make way for those of the pattern. Its fills and curves stay. */
function applyStyle(k) { remember(); const p = own(), w = writeStyle(PATTERNS[k]), bars = Math.max(p.bars, w.bars); chosen.clear(); setLoop({ bars, notes: [...tiled(w, bars).notes, ...p.notes.filter((n) => n.f)], curves: p.curves, fills: p.fills }); cut = w.notes.some((n) => n.at % 240 && n.at % 160 === 0) ? 160 : 240; showPattern(); }

const fillIdea = (style, name, type, length, intensity, density, sound = 0, replace = true) => ({ style, name, type, length, intensity, density, sound, replace });
const STYLE_FILLS = [
  fillIdea("Progressive", "Breath Before One", 6, 1920, .45, .2), fillIdea("Progressive", "Soft Claps", 2, 1920, .35, .3, 2, false), fillIdea("Progressive", "Two Bar Rise", 10, 7680, .55, .45, 5),
  fillIdea("Twilight", "Night Snares", 2, 3840, .7, .6), fillIdea("Twilight", "Climbing Bass", 1, 3840, .75, .45), fillIdea("Twilight", "Sinking", 11, 3840, .65, .5),
  fillIdea("Forest", "Falling Logs", 3, 3840, .6, .7), fillIdea("Forest", "Wood Chatter", 4, 3840, .5, .65, 4, false), fillIdea("Forest", "Swallowed", 6, 960, .7, .6),
  fillIdea("Darkpsy", "Dead Air", 9, 1920, .8, 0), fillIdea("Darkpsy", "Skull Roll", 0, 1920, .8, .55), fillIdea("Darkpsy", "Low Toms", 3, 1920, .85, .35),
  fillIdea("Hi-Tech", "Short Circuit", 7, 960, .85, .9), fillIdea("Hi-Tech", "Bullet Bass", 5, 1920, .8, .85), fillIdea("Hi-Tech", "Laser Snares", 2, 1920, .85, .95, 6),
  fillIdea("Psycore", "Jackhammer", 0, 3840, 1, .9), fillIdea("Psycore", "Stuck Machine", 8, 1920, 1, .7), fillIdea("Psycore", "Total Failure", 7, 3840, 1, .8),
  fillIdea("Hypnotic", "One Breath", 9, 960, .4, 0), fillIdea("Hypnotic", "Distant Toms", 3, 3840, .3, .25, 0, false), fillIdea("Hypnotic", "Slow Sink", 11, 7680, .35, .2),
  fillIdea("Hypnotic", "Held Back", 6, 960, .3, .2), fillIdea("Hypnotic", "Small Woods", 4, 1920, .3, .4, 4, false), fillIdea("Hypnotic", "Low Answer", 1, 1920, .35, .25), fillIdea("Hypnotic", "Far Riser", 10, 7680, .3, .2, 4),
  fillIdea("Classic", "Snare Roll", 2, 3840, .75, .7), fillIdea("Classic", "Kick Out", 9, 1920, .5, .2), fillIdea("Classic", "Big Rise", 10, 7680, .7, .6), fillIdea("Classic", "Clap Break", 2, 1920, .5, .4, 2, false),
  fillIdea("Experimental", "Bad Buffer", 8, 960, .9, .95), fillIdea("Experimental", "Lost Packets", 7, 1920, .65, .5), fillIdea("Experimental", "Wrong Way", 6, 1920, .9, .4),
];
/** One half alone: the fills that make sense without the other one. */
const KICK_FILLS = [...STYLE_FILLS.filter((s) => ![1, 5].includes(s.type)), fillIdea("Twilight", "Kick Climb", 0, 3840, .75, .45), fillIdea("Hi-Tech", "Bullet Kicks", 0, 1920, .8, .85)];
const BASS_FILLS = [
  fillIdea("Progressive", "Breath Before One", 6, 1920, .45, .2), fillIdea("Progressive", "Gentle Climb", 1, 1920, .4, .35), fillIdea("Progressive", "Opening Up", 10, 7680, .45, .4),
  fillIdea("Twilight", "Climbing Bass", 1, 3840, .75, .45), fillIdea("Twilight", "Sinking", 11, 3840, .65, .5), fillIdea("Twilight", "Night Bursts", 5, 1920, .55, .5),
  fillIdea("Forest", "Swallowed", 6, 960, .7, .6), fillIdea("Forest", "Undergrowth", 7, 1920, .45, .4), fillIdea("Forest", "Mud Slide", 11, 3840, .6, .55),
  fillIdea("Darkpsy", "Dead Air", 9, 1920, .8, 0), fillIdea("Darkpsy", "Stuck Throat", 8, 1920, .75, .5), fillIdea("Darkpsy", "Going Under", 11, 1920, .85, .5),
  fillIdea("Hi-Tech", "Short Circuit", 7, 960, .85, .9), fillIdea("Hi-Tech", "Bullet Bass", 5, 1920, .8, .85), fillIdea("Hi-Tech", "Fast Stairs", 1, 1920, .9, .8),
  fillIdea("Psycore", "Stuck Machine", 8, 1920, 1, .7), fillIdea("Psycore", "Total Failure", 7, 3840, 1, .8), fillIdea("Psycore", "Shredder", 5, 3840, 1, .95),
  fillIdea("Hypnotic", "One Breath", 9, 960, .4, 0), fillIdea("Hypnotic", "Slow Sink", 11, 7680, .35, .2), fillIdea("Hypnotic", "Held Back", 6, 960, .3, .2), fillIdea("Hypnotic", "Low Answer", 1, 1920, .35, .25),
  fillIdea("Classic", "Big Rise", 10, 7680, .7, .6), fillIdea("Classic", "Goa Stairs", 1, 3840, .7, .6), fillIdea("Classic", "Bass Out", 9, 1920, .5, 0),
  fillIdea("Experimental", "Bad Buffer", 8, 960, .9, .95), fillIdea("Experimental", "Lost Packets", 7, 1920, .65, .5), fillIdea("Experimental", "Wrong Way", 6, 1920, .9, .4),
];
const FILL_IDEAS = ONLY === "kick" ? KICK_FILLS : ONLY === "bass" ? BASS_FILLS : STYLE_FILLS;
/** The idea a fill was made from, as long as nobody has changed it. */
const ideaOf = (f) => FILL_IDEAS.findIndex((s) => ["type", "length", "intensity", "density", "sound", "replace"].every((k) => s[k] === f[k]));
function applyIdea(k) { if (pickedFill()) remember(); const { style, name, ...values } = FILL_IDEAS[k]; shape(values); }
/** A list in groups, one for each style. */
function byStyle(box, first, list) { box.replaceChildren(); option(box, -1, first); for (const style of styles()) { const group = document.createElement("optgroup"); group.label = styleLabel(style); list.forEach((s, k) => { if (s.style === style) option(group, k, s.name); }); box.append(group); } }
function buildStyles() {
  byStyle($("#pidea"), "Patterns by style", PATTERNS); $("#pidea").onchange = (e) => +e.target.value < 0 ? showPattern() : applyStyle(+e.target.value);
  byStyle($("#fidea"), "Fills by style", FILL_IDEAS); $("#fidea").onchange = (e) => +e.target.value < 0 ? showPattern() : applyIdea(+e.target.value);
}
function showStyles() { $("#pidea").value = get("g_groove") ? styleOf(current()) : -1; $("#fidea").value = ideaOf(theFill()); }
