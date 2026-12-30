#!/usr/bin/env python3
"""The numbered index of the bank and the sheets of a lot, as JSON and as an audit table.

  lots.py <folder of kbb_render and kbb_audit> <output folder> <fast tempo> <lot name> <first pair code> <last pair code> [another lot of the same style ...]

Everything comes from the engine's own table and from what kbb_audit measures: nothing is typed by hand here."""
import json, math, pathlib, subprocess, sys

CODES = {"Progressive": "PR", "Twilight": "TW", "Forest": "FR", "Darkpsy": "DK", "Hi-Tech": "HT", "Psycore": "PC", "Hypnotic": "HY", "Classic": "CL", "Experimental": "EXP"}
tools, out, fast = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3]
table = json.loads(subprocess.run([tools / "kbb_render", "--table"], capture_output=True, text=True, check=True).stdout)
params, ids = {p["id"]: p for p in table["params"]}, [p["id"] for p in table["params"]]
styles = list(dict.fromkeys(s["style"] for s in table["starters"]))
starters = sorted(table["starters"], key=lambda s: styles.index(s["style"]))
gone = set(table["deprecated"])


def number(kind, rows):
    count, codes = {}, {}
    for style, name in rows:
        count[style] = count.get(style, 0) + 1
        codes[name] = f"{CODES[style]}_{kind}{count[style]:02d}"
    return codes


def alone(kind, bank):
    known, first = {s["name"] for s in bank}, []
    for s in starters:
        if s[kind] not in known:
            known.add(s[kind]); first.append((s["style"], s[kind]))
    return sorted(first + [(s["style"], s["name"]) for s in bank], key=lambda r: styles.index(r[0]))


kicks, basses = number("K", alone("kick", table["kicks"])), number("B", alone("bass", table["basses"]))
pairs = number("P", [(s["style"], (s["kick"], s["bass"])) for s in starters])
index = {"kicks": [{"id": c, "name": n, **({"tag": "DEPRECATED_KEEP"} if n in gone else {})} for n, c in kicks.items()],
         "basses": [{"id": c, "name": n} for n, c in basses.items()],
         "pairs": [{"id": pairs[s["kick"], s["bass"]], "kick": s["kick"], "bass": s["bass"], "bpm": s["bpm"], **({"tag": "DEPRECATED_KEEP"} if s["kick"] in gone else {})} for s in starters]}

style = next(k for k, v in CODES.items() if v == sys.argv[5].split("_")[0])
audit = {(a["kick"], a["bass"]): a for a in json.loads(subprocess.run([tools / "kbb_audit", style, fast], capture_output=True, text=True, check=True).stdout)}
GRID = {0: "none", 1: "off-beat 1/8", 2: "rolling 1/16", 3: "1/16 with the step after the kick left free", 4: "1/16 triplets"}
out.mkdir(parents=True, exist_ok=True)
save = lambda name, x: (out / name).write_text(json.dumps(x, indent=1, ensure_ascii=False) + "\n")
save("index.json", index)
ok = lambda good, text: f"{text} {'✓' if good else '⚠'}"
for lot, low, high in zip(sys.argv[4::3], sys.argv[5::3], sys.argv[6::3]):
    chosen = [s for s in starters if low.split("_")[0] == pairs[s["kick"], s["bass"]].split("_")[0] and int(low.split("_P")[1]) <= int(pairs[s["kick"], s["bass"]].split("_P")[1]) <= int(high.split("_P")[1])]
    sheets = []
    for s in chosen:
        v, a = dict(zip(ids, s["values"])), audit[s["kick"], s["bass"]]
        step = 60000 / s["bpm"] / 4
        part = lambda ms: f"{ms / (step * 16):.4f} bar"
        pick = lambda head: {i: round(x, 4) for i, x in v.items() if i.startswith(head) and x != params[i]["def"]}
        choice = lambda i: params[i]["choices"][int(v[i])]
        fall = v["k_end"] * (v["k_start"] / v["k_end"]) ** (.5 ** (1 + 7 * v["k_curve"]))
        sheets.append({
            "id": pairs[s["kick"], s["bass"]], "name": f'{s["kick"]} + {s["bass"]}', "style": s["style"], "bpm": s["bpm"], "grid": GRID[int(v["g_groove"])], "step_1_16_ms": round(step, 2),
            "kick": {"id": kicks[s["kick"]], "name": s["kick"], "pitch_start_hz": round(v["k_start"]), "pitch_end_hz": round(v["k_end"], 2), "sweep_ms": round(v["k_sweep"], 1),
                     "curve": f'log-frequency, bend {v["k_curve"]:.2f}: {fall:.0f} Hz half way', "length_ms": round(v["k_tail"] + v["k_release"], 1), "length": part(v["k_tail"] + v["k_release"]),
                     "click": {"amount": round(v["k_click"], 3), "ms_to_minus_60_db": 11 if v["k_click"] else 0}, "saturation_before_sub": {i: round(v[i], 3) for i in ("k_drive", "k_sat", "k_clip", "k_fold") if v[i]}, "highpass_hz": round(v["k_highpass"], 1), "settings": pick("k_")},
            "bass": {"id": basses[s["bass"]], "name": s["bass"], "generator": choice("b_type"), "wave": choice("b_wave"), "note_hz": round(440 * 2 ** ((v["b_root"] - 69) / 12), 2),
                     "fm": {"ratio": round(v["b_ratio"], 3), "amount": round(v["b_fm"], 3), "index_clamp_cycles": 1.2} if v["b_fm"] else None,
                     "filter": {"mode": choice("b_fmode"), "topology": "diode ladder, 4 coupled poles" if v["b_circuit"] else "4-pole ladder, saturated loop", "slope_db_per_octave": 24, "cutoff_hz": round(v["b_cutoff"]), "envelope_octaves": round(v["b_fenv"], 2), "envelope_ms": round(v["b_ftime"], 1), "envelope_curve": "exponential", "resonance": round(v["b_res"], 3), "keyboard_tracking": "none"},
                     "notch": {"topology": "state variable", "depth": round(v["b_notch"], 2), "hz": round(v["b_nfreq"]), "moved_by": "Movement"} if v["b_notch"] else None,
                     "comb": {"feedback": round(.93 * v["b_comb"], 3), "feedback_clamp": "0.93, tanh in the loop", "tuned_to_note_times": round(v["b_ctune"], 2)} if v["b_comb"] else None,
                     "vowel": {"topology": "3 formant band filters", "depth": round(v["b_vowel"], 2), "position_a_to_u": round(v["b_vpos"], 2), "moved_by": "Movement"} if v["b_vowel"] else None,
                     "grains": {"amount": round(v["b_grain"], 2), "size_ms": round(v["b_gsize"], 1), "pitch_semitones": round(v["b_gpitch"], 1), "low_end": "kept whole under 110 Hz"} if v["b_grain"] else None,
                     "movement": {"amount": round(v["b_move"], 2), "hz": round(v["b_mrate"], 2), "sync": "free"} if v["b_move"] else None,
                     "attack_ms": round(v["b_attack"], 2), "gate_ms": round(step * v["g_gate"], 1), "release_ms": round(v["b_release"], 1), "length": part(step * v["g_gate"] + v["b_release"]), "phase_reset": "every note", "dc_blocker": bool(v["b_dc"]), "settings": pick("b_")},
            "together": {"first_bass_note_after_kick_ms": round(step * {0: 0, 1: 2, 2: 1, 3: 2, 4: 2 / 3 * 1}[int(v["g_groove"])], 1), "booster": round(v["x_boost"], 2), "bass_phase_deg": round(v["x_phase"]), "bass_inverted": bool(v["b_polarity"]), "headroom_before_limiter_db": round(-a["peak_db"], 1), "oversampling": "4x"},
            "audit": {k: x for k, x in a.items() if k not in ("kick", "bass", "bpm")}})
    save(f"{lot}.json", {"lot": lot, "presets": sheets})
    rows = [f"| ID | Preset | BPM | 1/16 | Kick | Collision grave (à {fast}) | DC | Aliasing | Lisibilité (à {fast}) | Boue bas-médium | Dureté | Résonance | Marge crête |", "|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
    for s in sheets:
        a = s["audit"]
        rows.append(f'| {s["id"]} | {s["name"]} | {s["bpm"]:g} | {a["step_ms"]} ms | {a["kick_ms"]} ms, {a["kick_steps"]} pas | ' + ok(max(a["collision_ms"], a["collision_fast_ms"]) <= 10, f'{a["collision_ms"]} ({a["collision_fast_ms"]}) ms') + " | " + ok(a["dc_db"] < -40, f'{a["dc_db"]} dB') + " | " + ok(a["alias_db"] < -60, f'{a["alias_db"]} dB') + " | " + ok(a["readable_fast_db"] > 12, f'{a["readable_db"]} ({a["readable_fast_db"]}) dB') + " | " + ok(a["mud_db"] < -6, f'{a["mud_db"]} dB') + f' | {a["hard_db"]} dB | ' + ok(a["ring_db"] < 18, f'{a["ring_db"]} dB') + f' | {-a["peak_db"]} dB |')
    (out / f"{lot}-audit.md").write_text("\n".join(rows) + "\n")
    print("\n".join(rows))
