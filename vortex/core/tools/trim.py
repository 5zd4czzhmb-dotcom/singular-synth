# Lowers the candidates that come too close to the limiter once their whole audit is made: python3 trim.py chosen.json audit.json
import json, sys
chosen, sheets = json.load(open(sys.argv[1])), json.load(open(sys.argv[2]))["presets"][-200:]
order = [f for f in dict.fromkeys(c["family"] for c in chosen)]; rows = sorted(chosen, key=lambda c: order.index(c["family"])); n = 0
for c, s in zip(rows, sheets):
    over = s["audit"]["worst_peak_4_notes_dbfs"] + 2.4
    if over > 0: n += 1; c["volume"] = round(c["volume"] - over - (1.2 if over > .46 else .1), 1)
json.dump(chosen, open(sys.argv[1], "w"), separators=(",", ":")); print(n, "lowered")
