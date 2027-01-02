# KICK BASS BOOSTER

Instrument VST3 pour la Psytrance : le kick et la basse dans un seul plugin, accordés l'un à l'autre. Windows et macOS, FL Studio et autres hôtes VST3.

Les mêmes sources font aussi deux plugins séparés, **KICK BOOSTER** (le kick seul, crâne de raptor) et **BASS BOOSTER** (la basse seule, crâne de T-Rex) : voir « Une moitié seule » dans [Architecture](docs/ARCHITECTURE.md).

| Dossier | Contenu |
|---|---|
| `core/` | Le moteur audio, en C++20 sans dépendance, et ses tests |
| `plugin/` | L'enveloppe VST3 (JUCE 9) et un test qui charge le plugin comme un logiciel de musique |
| `wasm/`, `web/` | L'interface, unique, et la version navigateur qui fait tourner le même moteur |
| `docs/` | [Architecture](docs/ARCHITECTURE.md), [État et suite](docs/ETAT.md), [Compilation](docs/COMPILATION.md), [Installation](docs/INSTALLATION.md) |

Ce dossier est indépendant de SINGULAR et de VORTEX, qui vivent dans le même dépôt : aucun fichier n'est partagé.
