"""Measures what Darkness, Acid and Aggression at their maximum leave over after the engine's own correction, and writes it to trims.json.

  python3 presets/src/measure_trims.py <render_tool> [only-missing]

Run after build.py, then run build.py again. A sound whose patch changed has to be taken out of trims.json first."""
import json, os, subprocess, sys, concurrent.futures as cf
from audit import load, line
import catalog, trims

R = sys.argv[1]; T, AT = load(R); HERE = os.path.dirname(os.path.abspath(__file__)); LUFS = 36; TOP = T["params"][AT["trim.acid"]]["max"]
bank = [p for p in json.load(open(os.path.join(HERE, "..", "factory.json"))) if "only-missing" not in sys.argv or p["name"] not in trims.TRIM]
MACROS = ("darkness", "acid", "aggression")


def levels(jobs):
    n = os.cpu_count(); parts = [jobs[i::n] for i in range(n)]
    run = lambda part: [[float(x) for x in l.split()] for l in subprocess.run([R, "render"], input="\n".join(part) + "\n", capture_output=True, text=True, check=True).stdout.splitlines()] if part else []
    with cf.ThreadPoolExecutor(n) as ex:
        res = list(ex.map(run, parts))
    return [res[i % n][i // n] for i in range(len(jobs))]


def measure(trim):
    jobs = []
    for p in bank:
        s = p["preview"]; secs = min(2.5, s["seconds"])
        for m in (None,) + MACROS:
            extra = f" {AT['trim.' + m]}={trim[p['name']].get(m, 0)} {AT['macro.' + m]}=1" if m else ""
            jobs.append(line(p, T, AT, "-", secs, .3, s["note"], int(s["sequence"]), extra))
    L = levels(jobs); out = {}
    for i, p in enumerate(bank):
        loud = [(s[1] + s[LUFS]) / 2 if catalog.GROUP[p["category"]] == "Bass" else s[LUFS] for s in L[i * 4:i * 4 + 4]]
        out[p["name"]] = {m: x - loud[0] for m, x in zip(MACROS, loud[1:])}
    return out


trim = {p["name"]: {} for p in bank}
for step in range(3):
    d = measure(trim); off = sorted(abs(x) for v in d.values() for x in v.values()); print(f"pass {step}: median {off[len(off) // 2]:.1f} dB, 95 % below {off[int(len(off) * .95)]:.1f} dB, worst {off[-1]:.1f} dB")
    if step < 2:
        for n, v in d.items():
            for m, x in v.items():
                trim[n][m] = round(max(-TOP, min(TOP, trim[n].get(m, 0) - x)), 1)
trims.TRIM.update(trim); keep = {p["name"] for p in json.load(open(os.path.join(HERE, "..", "factory.json")))}
json.dump({n: v for n, v in trims.TRIM.items() if n in keep}, open(trims.FILE, "w"), separators=(", ", ": "))
