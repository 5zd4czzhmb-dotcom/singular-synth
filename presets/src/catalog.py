"""Where the sounds of version 2 live in the library of version 3."""
MOVED = {}
for cat, names in {
    "Forest Bass": "Root System, Moss Roller, Hollow Oak, Undergrowth, Fern Pulse, Rolling Third Eye", "Deep Forest Bass": "Peat Bog, Mist Walker, Ritual Sub", "Darkpsy Bass": "Black Marrow, Acid Grave, Possessed, Mind Eater",
    "FM Bass": "Gravel Throat, Nerve Root", "Organic Bass": "Tree Frog Bass", "Distorted Bass": "Tar Pit, Razor Bark",
    "Psychedelic Leads": "Third Eye, Spiral Mantis, Melting Oracle, Kaleido Saw, Hex Sequence, Lucid Wire, Fold In Time", "Organic Leads": "Swamp Flute, Night Bird, Vine Whisper, Bone Pipe, Toad Choir",
    "FM Leads": "Serpent Tongue, Glass Hornet, Neuro Sprout, Dryad Bell Lead", "Metallic Leads": "Iron Orchid", "Acid Leads": "Toxic 3O3, Acid Lichen, Burning Sap, Slow Venom, Twin Fangs, Acid Mosquito, Liquid Serpent",
    "Alien Leads": "Plasma Tongue, Xeno Larynx, Signal From Below, Transmission 9", "Insect Sounds": "Cicada Swarm, Night Cricket, Mosquito Flyby, Beetle Click, Hive Mind, Moth Wings",
    "Organic Textures": "Bark Crackle, Wet Soil, Dry Leaves, Fungal Growth, Stone Creek, Reversed Moss", "Experimental Textures": "Recursive Dream, Broken Compass, Bit Rot, Negative Space, Slime Logic",
    "Plucks": "Dew Drop, Twig Snap, Resin String, Mushroom Bounce, Black Harp", "Sequences": "Forest Machine, Clockwork Spores, Goblin March, Tidal Pattern, Machine Elf Code", "Percussive Synths": "Log Drum, Bone Rattle, Kick of Clay, Skin Tabla, Metal Seed, Swamp Tom",
    "Risers": "Sap Rising, Storm Front, Panic Spiral, Spore Cloud Lift", "Impacts": "Meteor Root, Falling Oak, Gong of Moss, Thunder Seed, Short Circuit Hit", "Glitches": "Poltergeist, Probe Contact", "Transitions": "Descent, Underworld Gate",
    "Reverse Effects": "Reverse Exhale", "Psychedelic Effects": "Chain Ghost, Time Tear, Ego Collapse, Gravity Lens", "Forest Atmospheres": "Cathedral of Pines, Fog Over Roots, Moonlit Clearing, Breathing Canopy, Rain on Leaves, Gated Canopy",
    "Dark Ambient": "Forgotten Temple, Black Lake", "Organic Drones": "Mycelium Network, Earth Hum, Overtone Shaman, Wormwood Engine, Pump Ritual", "Alien Environments": "Hatchery"}.items():
    MOVED.update({n.strip(): cat for n in names.split(",")})

GROUPS = {"Bass": ["Forest Bass", "Deep Forest Bass", "Darkpsy Bass", "FM Bass", "Organic Bass", "Distorted Bass", "Experimental Bass"],
          "Kicks": ["Forest Kicks", "Darkpsy Kicks"],
          "Leads": ["Psychedelic Leads", "Organic Leads", "FM Leads", "Acid Leads", "Metallic Leads", "Alien Leads", "Dark Leads"],
          "Textures": ["Insect Sounds", "Organic Textures", "Metallic Textures", "Evolving Textures", "Experimental Textures", "Granular Textures"],
          "Synths": ["Plucks", "Stabs", "Sequences", "Percussive Synths", "Harmonic Synths", "Distorted Synths"],
          "FX": ["Risers", "Impacts", "Glitches", "Transitions", "Reverse Effects", "Psychedelic Effects"],
          "Atmospheres": ["Forest Atmospheres", "Dark Ambient", "Organic Drones", "Alien Environments", "Evolving Soundscapes"]}
ORDER = [c for g in GROUPS.values() for c in g]
GROUP = {c: g for g, l in GROUPS.items() for c in l}
