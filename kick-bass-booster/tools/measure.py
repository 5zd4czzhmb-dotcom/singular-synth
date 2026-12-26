#!/usr/bin/env python3
"""Measures the kick and the bass of a recording: tempo, kick length, pitch fall, note, brightness, bass notes and balance.
Usage: measure.py [--bpm N] [--from S] [--to S] [--json] file ...     needs numpy and ffmpeg
Best on a passage with kick and bass alone. Many beats are laid on each other: what repeats at every beat stays, the rest fades.
Files are only measured. Recordings of other artists never go in the repository."""
import argparse, json, subprocess, sys
import numpy as np

SR = 44100

def load(path, start, end):
    cut = (["-ss", str(start)] if start else []) + (["-to", str(end)] if end else [])
    raw = subprocess.run(["ffmpeg", "-v", "error", "-nostdin", *cut, "-i", path, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"], capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).astype(float)

def band(x, low, high):
    """Zero-phase filter, a quarter of an octave wide at its edges."""
    f = np.fft.rfftfreq(len(x), 1 / SR); s = np.fft.rfft(x); g = np.ones(len(f)); l2 = np.log2(np.maximum(f, 1e-3))
    if low: g *= np.clip((l2 - np.log2(low)) * 4 + .5, 0, 1)
    if high: g *= np.clip((np.log2(high) - l2) * 4 + .5, 0, 1)
    return np.fft.irfft(s * g, len(x))

def level(x, ms):
    n = max(1, int(SR * ms / 1000)); c = np.cumsum(np.concatenate([np.zeros(n // 2 + 1), x * x, np.zeros(n - n // 2)]))
    return np.sqrt(np.maximum(c[n:n + len(x)] - c[:len(x)], 0) / n)

def db(x): return 20 * np.log10(np.maximum(x, 1e-9))

def rises(x, hop):
    """How much the sound grows, hop by hop, in the low end and in the highs."""
    out = 0
    for low, high in ((30, 160), (2000, 12000)):
        e = level(band(x, low, high), 6)[::hop]; e = np.log(e + e.max() * .01 + 1e-9); out = out + np.maximum(np.diff(e, prepend=e[0]), 0)
    return out - out.mean()

def tempo(x, given):
    """The beat length, in samples, and where the kicks fall."""
    hop = 64; r = rises(x, hop); n = len(r); f = np.fft.rfft(r, 2 * n); ac = np.fft.irfft(f * np.conj(f))[:n] / np.arange(n, 0, -1)
    def score(bpm, turns):
        at = 60 / bpm * SR / hop * np.arange(1, turns + 1); at = at[at < n * .9]; return np.interp(at, np.arange(n), ac).mean()
    if given: best = given
    else:
        grid = np.arange(118, 232, .25); s = np.array([score(b, 8) for b in grid]); best = grid[s.argmax()]
        for width, step, turns in ((.6, .02, 32), (.05, .002, 128)): grid = np.arange(best - width, best + width, step); best = grid[np.argmax([score(b, turns) for b in grid])]
    return best, 60 / best * SR

def kick_place(x, beat):
    """Where in the beat the kicks fall. Of the sounds that start in it, the kick is the one whose low frequencies fall: a bass note stays where it is."""
    size = int(beat); y = np.mean([x[int(k * beat):int(k * beat) + size] for k in range(int(len(x) / beat) - 1)], 0); y = np.tile(y, 3); low, deep = band(y, 25, 500), level(band(y, 25, 150), 20); best, place = -1e9, 0
    grow = sum(np.maximum(np.log(e + e.max() * .03) - np.log(np.roll(e, int(.006 * SR)) + e.max() * .03), 0) for e in (level(band(y, l, h), 4) for l, h in ((30, 150), (150, 600), (600, 2500), (2500, 12000))))
    def crossings(at, t0, t1): q = low[at + int(t0 * SR):at + int(t1 * SR)]; c = np.where(q[1:] * q[:-1] < 0)[0]; return SR / 2 / np.median(np.diff(c)) if len(c) > 1 else 30
    for at in range(size, 2 * size, 32):
        near = grow[at - 384:at + 385:32]; begin = at - int(.004 * SR)
        if grow[at] < grow.max() * .15 or grow[at] < near.max() or deep[begin + int(.03 * SR)] < deep.max() * .2: continue
        part = lambda t0, t1: centre(low[begin + int(t0 * SR):begin + int(t1 * SR)], 30); score = np.log2(crossings(begin, .002, .022) / crossings(begin, .03, .065)) + np.log2(part(0, .025) / part(.03, .065))
        if score > best: best, place = score, begin
    return float(place % size)

def one_beat(x, beat, first):
    """The average beat: each one is moved by up to 6 ms to lie on the others, and those that differ too much are left out."""
    lead, size = int(.012 * SR), int(beat); reach = int(.006 * SR); starts = [int(round(first + k * beat)) - lead for k in range(int((len(x) - first) / beat))]
    starts = [s for s in starts if s >= reach and s + size + lead + reach < len(x)]
    if len(starts) < 4: raise ValueError("at least five beats are needed")
    cuts = [x[s - reach:s + size + lead + reach] for s in starts]; focus = lead + reach + int(.12 * SR); norm = lambda a: a / (np.sqrt((a * a).sum()) + 1e-12)
    heads = np.array([norm(c[reach:focus]) for c in cuts]); like = heads @ heads.T; model = cuts[int(np.median(like, 0).argmax())]
    for _ in range(3):
        key = norm(model[reach:focus]); found = []
        for c in cuts:
            scores = np.correlate(c[0:focus + reach], key, "valid") / (np.sqrt((c[reach:focus] ** 2).sum()) + 1e-12)
            d = int(np.argmax(scores)); found.append((float(scores[d]), np.roll(c, reach - d)))
        limit = max(.5, np.median([s for s, _ in found]) - .15); good = [c for s, c in found if s >= limit] or [c for _, c in found]; model = np.mean(good, 0)
    return model[reach:reach + size + lead], len(good), float(np.median([s for s, _ in found]))

def pitch_line(x):
    """Frequency along time, from the distance between crossings of zero."""
    lo = band(x, 25, 4000); s = np.sign(lo); at = np.where(s[1:] * s[:-1] < 0)[0]; at = at + lo[at] / (lo[at] - lo[at + 1]); return (at[1:] + at[:-1]) / 2 / SR, SR / 2 / np.diff(at)

def strongest(x, low, high):
    n = len(x); w = x * np.hanning(n); f = np.linspace(low, high, 1200); t = np.arange(n) / SR; p = np.abs(np.exp(-2j * np.pi * np.outer(f, t)) @ w); return float(f[p.argmax()])

def centre(x, low=40):
    """Where the weight of the spectrum lies, in Hz."""
    s = np.abs(np.fft.rfft(x * np.hanning(len(x)), 1 << 15)) ** 2; f = np.fft.rfftfreq(1 << 15, 1 / SR); k = (f > low) & (f < 16000); return float(2 ** ((np.log2(f[k]) * s[k]).sum() / s[k].sum()))

NOTES = "C C# D D# E F F# G G# A A# B".split()
def note(hz): n = int(round(69 + 12 * np.log2(hz / 440))); return f"{NOTES[n % 12]}{n // 12 - 1}"

def measure(path, bpm=None, start=0, end=None):
    x = load(path, start, end); x = x / (np.abs(x).max() + 1e-9); bpm, beat = tempo(x, bpm); first = kick_place(x, beat); b, used, alike = one_beat(x, beat, first)
    # the start of the kick: where the average beat first comes within 20 dB of its attack
    e = level(b, 1.5); early = e[:int(.05 * SR)]; at = int(np.argmax(early > early.max() * .1)); y = np.concatenate([b[at:], b[:at]])[:int(beat)]
    low = level(band(np.tile(y, 3), 30, 200), 8)[len(y):2 * len(y)]; ms = lambda n: n / SR * 1000; quarter = beat / 4
    # the kick ends where the low end first falls 18 dB, or where it stops falling because the bass comes in
    top = int(np.argmax(low[:int(.35 * beat)])); end_at = None; after = low[top:int(.9 * beat)]; quiet = np.where(after < low[top] * 10 ** (-18 / 20))[0]
    limit = top + int(quiet[0]) if len(quiet) else len(low); dips = [i for i in range(top + int(.012 * SR), min(limit, len(low) - int(.02 * SR)), 32) if low[i] <= low[max(0, i - int(.012 * SR)):i + int(.012 * SR)].min() * 1.0001 and low[i:i + int(.03 * SR)].max() > low[i] * 1.4]
    mids = level(band(np.tile(y, 3), 250, 3000), 4)[len(y):2 * len(y)]; steps = [int(k * beat / n) for n in (4, 3) for k in range(1, n)]      # a bass that starts over the kick: its attack is heard higher up
    dips += [i for i in steps if db(mids[i - int(.004 * SR):i + int(.02 * SR)].max()) - db(mids[i - int(.018 * SR):i - int(.006 * SR)].mean()) > 6]; end_at = min([limit] + dips); end_at = min(end_at, int(.95 * beat)); kick = y[:end_at]
    def under(hz):
        """When the sweep goes below this frequency for good. What lies far under it, such as the end of a bass, is taken out first."""
        t, f = pitch_line(np.concatenate([np.zeros(200), band(np.pad(kick, (0, 2000)), hz * .55, 16000)[:len(kick)]])); t = t - 200 / SR; e = np.interp(t, np.arange(len(kick)) / SR, level(kick, 3)); ok = (t > .0005) & (e > e.max() * .02); t, f = t[ok], f[ok]
        above = np.where((f > hz) & (t < .09))[0]; run = [i for i in range(len(f)) if (f[i:i + 3] < hz * 1.05).all()]; return float(t[run[0]] * 1000) if run and len(above) else None
    tail = kick[int(len(kick) * .45):]; tail = np.pad(tail, (0, max(0, int(.05 * SR) - len(tail)))); end_hz = strongest(tail, 30, 120)
    click = y[:int(.008 * SR)]; hi, lo = level(band(y, 2000, None), 4), level(band(y, None, 200), 12); out = {
        "tempo": round(float(bpm), 2), "beats": used, "alike": round(alike, 2), "kick_ms": ms(end_at), "kick_share": end_at / beat, "kick_hz": end_hz, "kick_note": note(end_hz), "fall_1000": under(1000), "fall_200": under(200), "fall_100": under(100),
        "click_db": float(db(hi[:int(.02 * SR)].max()) - db(lo[:end_at].max())), "click_centre": centre(click, 100)}
    # the bass: every note after the kick
    loud = level(np.tile(band(y, 30, 4000), 3), 5)[len(y):2 * len(y)]; peak = loud[int(quarter):].max()
    if db(peak) - db(loud[:end_at].max()) < -30: return out
    cells = []; q = lambda k: int(k * quarter)
    for k in range(1, 4):
        a, z = q(k), min(len(y), q(k + 1)); part = loud[a:z] if z > a else np.zeros(1); cells.append(float(db(part.max()) - db(peak)))
    last = max(k for k in range(3) if cells[k] > -6) + 1; a, z = q(last), min(len(y), q(last + 1));      # the last note of the beat, the one the kick covers least
    n = y[a:z]; g = loud[a:z]; tops = int(g.argmax()); held = np.where(g[tops:] < g[tops] * 10 ** (-12 / 20))[0]
    pieces = np.array_split(n, 4); bassline = y[max(end_at, q(1)):]; root = strongest(y[a:z], 30, 130); power = lambda s: float(db(np.sqrt(np.mean(s * s))))
    out |= {"bass_hz": root, "bass_note": note(root), "bass_steps": [round(c, 1) for c in cells], "bass_ms": ms(tops + (int(held[0]) if len(held) else len(g) - tops)), "bass_centre": centre(n), "bass_open": centre(pieces[0]) / centre(pieces[2]),
            "bass_highs": power(band(y, 2000, None)[a:z]) - power(band(y, None, 200)[a:z]), "lead_db": float(db(low[:end_at].max()) - db(low[end_at:].max())), "pump_db": power(kick) - power(bassline)}
    return out

LINES = [("tempo", "Tempo", "BPM", 1), ("alike", "Beats alike, 1: the same", "", 2), ("kick_ms", "Kick, length", "ms", 0), ("kick_share", "Kick, part of the beat", "", 2), ("kick_hz", "Kick, ends on", "Hz", 1), ("fall_1000", "Kick, under 1000 Hz after", "ms", 1), ("fall_200", "Kick, under 200 Hz after", "ms", 1), ("fall_100", "Kick, under 100 Hz after", "ms", 1), ("click_db", "Kick, attack over 2 kHz / low end", "dB", 1), ("click_centre", "Kick, centre of the attack", "Hz", 0),
         ("bass_hz", "Bass, note", "Hz", 1), ("bass_ms", "Bass, length", "ms", 0), ("bass_centre", "Bass, centre", "Hz", 0), ("bass_open", "Bass, start / end brightness", "x", 2), ("bass_highs", "Bass, over 2 kHz / low end", "dB", 1), ("lead_db", "Kick over bass, low peaks", "dB", 1), ("pump_db", "Kick over bass, average", "dB", 1)]
if __name__ == "__main__":
    a = argparse.ArgumentParser(); a.add_argument("files", nargs="+"); a.add_argument("--bpm", type=float); a.add_argument("--from", dest="start", type=float, default=0); a.add_argument("--to", type=float); a.add_argument("--json", action="store_true"); a = a.parse_args(); all_of = {}
    for p in a.files:
        try: all_of[p] = measure(p, a.bpm, a.start, a.to)
        except (ValueError, subprocess.CalledProcessError) as e: print(f"{p}: {e}", file=sys.stderr)
    if a.json: print(json.dumps(all_of, indent=1)); sys.exit()
    for key, name, unit, digits in LINES: print(f"{name:34}", *(f"{m[key]:>10.{digits}f}" if m.get(key) is not None else " " * 9 + "-" for m in all_of.values()), unit)
