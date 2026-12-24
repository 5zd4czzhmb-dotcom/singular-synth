# Documentation technique

## Principe
```
core/ (C++20, sans dépendance) ─┬─ plugin/ : processeur VST3 ⇄ interface web embarquée (WebView)
                                └─ wasm/   : WebAssembly dans un AudioWorklet ⇄ même interface dans le navigateur
```
`core/include/singular/Params.h` décrit les 559 valeurs du synthé (identifiant, plage, courbe, unité). Moteur, plugin, interface et presets lisent cette même table.

## Moteur (`core/src`)
- **Chaîne d'une voix** : 3 oscillateurs + sub + bruit → mixage → 2 filtres (série ou parallèle) → amplitude. Puis 12 effets dans l'ordre choisi → correction de tonalité → volume → limiteur.
- **Oscillateurs** (`Oscillator.h`, `Wavetable.cpp`) : tables limitées en bande, une par octave, avec interpolation ; 16 wavetables d'usine et 2 personnelles ; unison 1 à 7 ; FM, PM, AM, ring et sync entre sources ; shaper et wavefold. Suréchantillonnage 2x des voix et 4x des distorsions.
- **Filtres** (`Filter.h`) : 13 types. La courbe affichée est calculée avec le code du filtre lui-même.
- **Modulation** : mise à jour toutes les 16 échantillons ; 4 LFO, 4 enveloppes, aléatoire, S&H, 16 pas, vélocité, note, molette, pression ; 24 liaisons libres ; 8 macros, chacune câblée sur plusieurs paramètres dans `Params.cpp`.
- **Temps réel** : `render()` n'alloue pas et ne verrouille pas. Un changement de preset fait un fondu de quelques millisecondes ; les notes reçues pendant ce fondu sont rejouées ensuite.
- **Latence** : 63 échantillons (anticipation du limiteur), annoncée à l'hôte.

## Plugin (`plugin/source`)
- `Processor` : les valeurs sont des atomiques ; un preset complet passe par une zone d'échange protégée par un verrou que le thread audio n'attend jamais ; les wavetables passent par des files sans verrou et sont libérées hors du thread audio. Les événements MIDI et la synchro sont précis à l'échantillon près.
- `Editor` : affiche `web/dist-single/index.html`. Messages décrits dans `web/src/engine/plugin.ts`.
- `PresetFormat` : lecture et écriture des presets. L'état sauvegardé dans le projet est un preset.

## Application web (`web/src`)
`engine/` (table, audio, liaison plugin), `state/` (valeurs, annulation, presets), `ui/` (boutons, clavier, affichages), `views/` (les 7 onglets), `styles/`. Si l'AudioWorklet manque, le même moteur tourne sur le thread principal.

## Format de preset
```json
{ "format": "singular-preset", "version": 1, "name": "…", "category": "Forest Bass", "tags": ["dark"],
  "params": { "filter1.type": "LP 24", "filter1.cutoff": 320 },
  "mods": [{ "src": "lfo1", "dst": "filter1.cutoff", "amt": 0.2 }],
  "fxOrder": ["sat", "multi", "…"], "userTables": [null, null] }
```
Seules les valeurs différentes du réglage de départ sont écrites, en unités réelles (Hz, secondes, dB). Un identifiant inconnu est ignoré. Une banque est un tableau de presets.

## Limites connues
- Les noms de paramètres vus par le DAW sont en anglais.
- Pas de MPE. Le MIDI matériel dans la version web dépend du navigateur (Safari ne le propose pas).
