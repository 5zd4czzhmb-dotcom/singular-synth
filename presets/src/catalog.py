"""The library. MOVED: where the sounds of version 2 lived in version 3; rework.py says what version 4 made of them."""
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

B = lambda names, tail: [n + " " + tail for n in names.split(", ")]
GROUPS = {"Bass": B("Forest, Deep Forest, Rolling, Organic, Psychedelic, Acid, FM, Metallic, Guttural, Liquid, Distorted, Darkpsy, Aggressive Darkpsy, Experimental, Glitch, Morphing, Triplet, Stab, Reese, Sub, Texture", "Bass"),
          "Kicks": B("Forest, Deep Forest, Organic, Darkpsy, Fast Darkpsy, Hard", "Kicks"),
          "Leads": B("Forest, Darkpsy, Psychedelic, Hypnotic, FM, Acid, Alien, Organic, Insect, Metallic, Screaming, Guttural, Formant, Talking, Liquid, Morphing, Glitch, Neuro, Distorted, Experimental, Sequence", "Leads"),
          "Sequences": B("Hypnotic, Darkpsy, FM, Acid, Organic, Metallic, Random, Evolving, Rhythmic, Psychedelic, Fast", "Sequences") + ["Arpeggiators"],
          "Synths": B("Psychedelic, Dark, Organic, Metallic, Acid", "Stabs") + B("FM, Liquid, Wooden, Distorted", "Plucks") + B("Psychedelic, Dark", "Chords") + B("Rhythmic, Percussive, Short FM, Experimental", "Synths"),
          "Percussion": B("Organic, Biological, Metallic, Wooden, Dark, Glitch", "Percussion") + ["Short Impacts", "Clicks & Ticks", "Pulsations", "Synthetic Rhythms", "Machine Sounds", "Creature Sounds", "Rhythmic Fillers"],
          "FX": ["Risers", "Downlifters", "Impacts", "Reverse FX", "Glitches", "Stutters", "Pitch Drops", "Psychedelic Sweeps", "Modulation FX", "Granular FX", "Acid FX", "Transitions"],
          "Textures": B("Insect, Organic, Metallic, Evolving, Experimental, Granular", "Textures"),
          "Atmospheres": ["Forest Intros", "Dark Breaks", "Organic Drones", "Alien Scenes", "Cinematic Transitions"]}
ORDER = [c for g in GROUPS.values() for c in g]
GROUP = {c: g for g, l in GROUPS.items() for c in l}
