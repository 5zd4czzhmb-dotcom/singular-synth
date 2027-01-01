# SINGULAR, Forest / Darkpsy

Un synthétiseur, un seul moteur audio en C++20, deux formes : un plugin **VST3** (FL Studio, Windows et macOS) et une **application web** indépendante (iPhone, PWA). Les presets sont les mêmes fichiers des deux côtés.

| Dossier | Contenu |
|---|---|
| `core/` | Moteur audio, sans dépendance, et ses tests |
| `plugin/` | Plugin VST3 (JUCE 9) et test qui le charge comme un DAW |
| `web/` | Application web (React, TypeScript, Vite), aussi utilisée comme interface du plugin |
| `wasm/` | Compilation du moteur pour le navigateur |
| `presets/` | Sources des 1026 presets et banque générée `factory.json` |
| `docs/` | [Installer dans FL Studio](docs/INSTALLATION.md) · [Compiler](docs/COMPILATION.md) · [Mettre le site à jour](docs/SITE.md) · [Documentation technique](docs/TECHNIQUE.md) |

Chaque envoi sur `main` teste tout et compile les plugins Windows et macOS (onglet *Actions* de GitHub, section *Artifacts*).

**Licences.** JUCE est sous AGPLv3 ou sous licence commerciale JUCE : distribuer le plugin demande soit de publier son code sous AGPLv3, soit d'accepter la licence JUCE adaptée (https://juce.com/get-juce). VST est une marque de Steinberg Media Technologies GmbH. Les illustrations du crâne viennent des images fournies par l'auteur du projet.
