"""Listens to presets with numbers: each one is played the way a track would play it (a key, not its demo pattern, except sequences) and described.

  python3 presets/src/audit.py <render_tool> out.json [bank.json]

Used by build.py's authors to judge a bank: what does not move, what is slow to speak, what hides its fundamental, what has a twin."""
import json, os, subprocess, sys, tempfile, wave, concurrent.futures as cf
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); SR = 44100; N = 2048; HOP = 1024
sys.path.insert(0, HERE)


def load(R):
    T = json.loads(subprocess.run([R, "table"], capture_output=True, text=True, check=True).stdout)
    return T, {p["id"]: i for i, p in enumerate(T["params"])}


def line(p, T, AT, out, hold, tail, note, pattern=0, extra=""):
    P = T["params"]; v = {AT[k]: P[AT[k]]["choices"].index(x) if isinstance(x, str) else x for k, x in p["params"].items()}
    for n, m in enumerate(p["mods"], 1):
        n = m.get("slot", n); v[AT[f"mod{n}.src"]] = T["sourceIds"].index(m["src"]); v[AT[f"mod{n}.dst"]] = AT[m["dst"]]; v[AT[f"mod{n}.amt"]] = m["amt"]
    for n, f in enumerate(p.get("fxOrder", []), 1):
        v[AT[f"order.{n}"]] = T["fxIds"].index(f)
    return f"{out} {hold + tail} {hold} {p.get('bpm', 148)} {note} {pattern} " + " ".join(f"{k}={x}" for k, x in v.items()) + extra


def sound(R, text):
    with tempfile.TemporaryDirectory() as d:
        f = d + "/a.wav"; subprocess.run([R, "render"], input=text.replace("OUT", f, 1) + "\n", capture_output=True, text=True, check=True)
        w = wave.open(f); return np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2) / 32768


FR = np.fft.rfftfreq(N, 1 / SR); EDGE = np.geomspace(40, 16000, 33); W = np.hanning(N)
BAND = np.array([(FR >= a) & (FR < b) for a, b in zip(EDGE, EDGE[1:])], float)
for k in range(32):                                                           # the lowest bands are narrower than a bin
    if not BAND[k].any(): BAND[k][np.argmin(abs(FR - np.sqrt(EDGE[k] * EDGE[k + 1])))] = 1


def describe(a, hold, note):
    m = a.mean(1); s = (a[:, 0] - a[:, 1]) / 2; f0 = 440 * 2 ** ((note - 69) / 12)
    hop = 128; c = np.cumsum(np.r_[0, (a ** 2).mean(1)]); i = np.arange(0, len(m) - 512, hop); env = np.sqrt((c[i + 512] - c[i]) / 512); t = i / SR
    pk = env.max() + 1e-9; db = 20 * np.log10(env / pk + 1e-6); on = t[np.argmax(db > -40)]
    fr = np.lib.stride_tricks.sliding_window_view(m, N)[::HOP] * W; X = abs(np.fft.rfft(fr, axis=1)) ** 2; M = X @ BAND.T; L = 10 * np.log10(M + 1e-7)
    tf = np.arange(len(M)) * HOP / SR; loud = 10 * np.log10(M.sum(1) + 1e-9); live = (tf < hold - .03) & (tf > on + .02) & (loud > loud.max() - 25)
    move = 0.; drift = 0.; rhythm = 0.
    if live.sum() > 5:
        Z = L[live]; Z = np.maximum(Z, Z.max() - 45); flat = Z - Z.mean(1, keepdims=True); wt = 10 ** (Z / 20); wt /= wt.sum()
        move = float((abs(np.diff(flat, axis=0)) * wt[1:]).sum() / wt[1:].sum()); q = max(2, len(flat) // 4); drift = float((abs(flat[:q].mean(0) - flat[-q:].mean(0)) * wt.sum(0)).sum()); rhythm = float(loud[live].std())
    big = np.fft.rfft(m * np.hanning(len(m))); E = abs(big) ** 2; F = np.fft.rfftfreq(len(m), 1 / SR); tot = E.sum() + 1e-9
    near = lambda f: E[(F > f * .94) & (F < f * 1.06)].sum() / tot; share = lambda lo, hi: float(E[(F >= lo) & (F < hi)].sum() / tot)
    AW = (12194 ** 2 * F ** 4 / ((F ** 2 + 20.6 ** 2) * np.sqrt((F ** 2 + 107.7 ** 2) * (F ** 2 + 737.9 ** 2)) * (F ** 2 + 12194 ** 2) + 1e-9)) ** 2; EA = E * AW; EA /= EA.sum() + 1e-12
    cen = float(np.exp((EA[1:] * np.log(F[1:])).sum()))
    near_end = (t > hold * .8) & (t < hold - .02); after = db[t > hold]
    tail = t[len(db) - 1 - np.argmax(db[::-1] > -35)] - hold if (db > -35).any() else 0
    k = np.linspace(0, len(L) - 1, 24).astype(int); G = np.maximum(L[k], L.max() - 50) - L.max()
    return dict(attack=round(float(t[np.argmax(db > -3)] - on), 4), sustain=round(float(db[near_end].mean()) if near_end.any() else -60, 1), tail=round(float(tail), 2), move=round(move, 2), drift=round(drift, 2), rhythm=round(rhythm, 2), f0=round(float(near(f0)), 3), low=round(share(20, 120), 3), mud=round(share(120, 350), 3), mid=round(share(350, 2500), 3), high=round(share(2500, 18000), 3), phone=round(float(EA[(F > 250)].sum()), 3),
                centroid=round(cen), width=round(float(np.sqrt((s ** 2).sum() / ((m ** 2).sum() + 1e-9))), 2), peak=round(float(abs(a).max()), 2), picture=(G[:, ::2] + G[:, 1::2]).round(0).astype(int).tolist())


def play(p, group):
    """(hold, tail, note, pattern)"""
    v = p["preview"]; own = p["params"].get("seq.on") and p["params"].get("seq.mode") == "Key Held"
    if group == "Bass": return .16, .4, v["note"], 0
    if group == "Kicks": return .3, .5, v["note"], 0
    return (v["seconds"] if not v["sequence"] else 1.6), 1.5, v["note"], 0


def main(R, out, bank):
    import catalog
    T, AT = load(R); ps = json.load(open(bank))
    def one(p):
        g = catalog.GROUP.get(p["category"], "Leads"); h, tl, n, q = play(p, g); return describe(sound(R, line(p, T, AT, "OUT", h, tl, n, q)), h, n)
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex: res = list(ex.map(one, ps))
    json.dump({f"{p['category']}/{p['name']}": r for p, r in zip(ps, res)}, open(out, "w"))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else os.path.join(HERE, "..", "factory.json"))
