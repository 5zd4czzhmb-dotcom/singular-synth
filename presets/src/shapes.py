"""The small picture of each factory preset, taken from its own sound: 56 columns, lowest then highest point, one base-36 digit each.
Sounds that play a pattern (basses, kicks) show the start of one note, close enough to see the wave; the others show their whole preview.
Run after build.py: python3 presets/src/shapes.py <render_tool>. Writes presets/shapes.json, read by the web interface."""
import array, concurrent.futures as cf, json, math, os, subprocess, sys, tempfile, wave

HERE = os.path.dirname(os.path.abspath(__file__)); RENDER = sys.argv[1]; COLUMNS = 56; NOTE = .15; DIGITS = "0123456789abcdefghijklmnopqrstuvwxyz"
T = json.loads(subprocess.run([RENDER, "table"], capture_output=True, text=True, check=True).stdout); P = T["params"]; AT = {p["id"]: k for k, p in enumerate(P)}
presets = json.load(open(os.path.join(HERE, "..", "factory.json")))


def line(p, out):
    v = {AT[k]: P[AT[k]]["choices"].index(x) if isinstance(x, str) else x for k, x in p["params"].items()}
    for n, m in enumerate(p["mods"], 1):
        n = m.get("slot", n); v[AT[f"mod{n}.src"]] = T["sourceIds"].index(m["src"]); v[AT[f"mod{n}.dst"]] = AT[m["dst"]]; v[AT[f"mod{n}.amt"]] = m["amt"]
    for n, f in enumerate(p.get("fxOrder", []), 1):
        v[AT[f"order.{n}"]] = T["fxIds"].index(f)
    s = p["preview"]; long = NOTE if s["sequence"] else s["seconds"]
    return f"{out} {long + (0 if s['sequence'] else .4)} {long} {p.get('bpm', 148)} {s['note']} 0 " + " ".join(f"{k}={x}" for k, x in v.items())


def shape(p):
    with tempfile.TemporaryDirectory() as d:
        f = os.path.join(d, "a.wav"); subprocess.run([RENDER, "render"], input=line(p, f) + "\n", capture_output=True, text=True, check=True)
        w = wave.open(f); a = array.array("h", w.readframes(w.getnframes()))
    a = [(a[k] + a[k + 1]) / 2 for k in range(0, len(a), 2)]; n = len(a) // COLUMNS; top = max(max(a), -min(a), 1); digit = lambda x: DIGITS[round(17.5 + 17.5 * math.copysign((abs(x) / top) ** .8, x))]
    cut = [a[max(0, k * n - 1):(k + 1) * n] for k in range(COLUMNS)]                # each column starts where the last one ended, so that the line never breaks
    return "".join(digit(min(c)) + digit(max(c)) for c in cut)


with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
    out = {f"{p['category']}/{p['name']}": s for p, s in zip(presets, ex.map(shape, presets))}
json.dump(out, open(os.path.join(HERE, "..", "shapes.json"), "w"), ensure_ascii=False, separators=(",", ":"))
print(len(out), "shapes,", len(set(out.values())), "different")
