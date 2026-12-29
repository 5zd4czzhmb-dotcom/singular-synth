"""Version 3.2: what the engine's own correction leaves over when Darkness, Acid or Aggression stand at their maximum, measured for each sound, in dB."""
import json, os

FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "trims.json")
TRIM = json.load(open(FILE)) if os.path.exists(FILE) else {}


def apply(p):
    for macro, db in TRIM.get(p["name"], {}).items():
        if db:
            p["params"]["trim." + macro] = db
