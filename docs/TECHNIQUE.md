# Documentation technique

## Principe
```
core/ (C++20, sans dépendance) ─┬─ plugin/ : processeur VST3 ⇄ interface web embarquée (WebView)
                                └─ wasm/   : WebAssembly dans un AudioWorklet ⇄ même interface dans le navigateur
```
`core/include/singular/Params.h` décrit toutes les valeurs du synthé (identifiant, plage, courbe, unité). Moteur, plugin, interface et presets lisent cette même table.

## Moteur (`core/src`)
- **Chaîne d'une voix** : 3 oscillateurs + sub + bruit → mixage → 2 filtres (série ou parallèle) → amplitude. Puis 12 effets dans l'ordre choisi → Atmospheric Engine → Psychedelic Engine → Time & Volume → Random Trigger → correction de tonalité → volume → limiteur.
- **Oscillateurs** (`Oscillator.h`, `Wavetable.cpp`) : tables limitées en bande, une par octave, avec interpolation ; 226 wavetables d'usine en 15 familles (`Recipes.cpp`, `Library.cpp`) et 6 personnelles ; unison 1 à 16 ; FM, PM, AM, ring et sync entre sources ; shaper et wavefold. Suréchantillonnage 2x des voix et 4x des distorsions.
- **Filtres** (`Filter.h`) : 13 types. La courbe affichée est calculée avec le code du filtre lui-même.
- **Modulation** : mise à jour toutes les 16 échantillons ; 4 LFO, 4 enveloppes, aléatoire, S&H, 16 pas, vélocité, note, molette, pression ; 24 liaisons libres ; 8 macros, chacune câblée sur plusieurs paramètres dans `Params.cpp`.
- **Macros à niveau constant** (3.2, `steadyMacros` dans `Engine.cpp`) : Darkness, Acid et Aggression changent le timbre sans changer le volume. Le moteur calcule le gain que la macro ajoute (saturation, filtre, distorsion, mesurée en sortie) et le retire ; les presets d'usine portent en plus un réglage mesuré (`trim.*`, `presets/src/trims.json`). Interrupteur `macro.steady` : éteint dans les projets plus anciens, qui sonnent à l'identique.
- **Qualité** : Eco, HQ 2x (défaut), Ultra 4x (3.2), environ 1,5 fois plus de calcul, 7 à 24 dB de repliement en moins sur les ondes pliées, tordues ou FM.
- **Presets 3.2** : kicks (`kick3.py`), harmoniques pour petits haut-parleurs (`presence.py`), molette et vélocité (`expression.py`, `wheel.json`).
- **Temps réel** : `render()` n'alloue pas et ne verrouille pas. Un changement de preset fait un fondu de quelques millisecondes ; les notes reçues pendant ce fondu sont rejouées ensuite.
- **Latence** : 63 échantillons (anticipation du limiteur), annoncée à l'hôte.

- **Atmospheric Engine** (`Atmosphere.cpp`), éteint par défaut : voix de synthèse accordées sur la note, nuages de grains pris dans le son, filtres mobiles, résonances et espace, dosés par le caractère choisi.
- **Silences** : un bruit de fond de -200 dB (`breathe` dans `Engine.cpp`) évite les nombres dénormalisés, que le navigateur ne sait pas désactiver et qui rendaient les fins de note 10 à 20 fois plus lourdes.
- **Contrôles de qualité** : `singular_quality` mesure le repliement et la justesse, `singular_library` compare les wavetables entre elles, `presets/src/build.py` mesure chaque preset (sonie, crêtes, mono, graves, charge) et règle son volume.
- **Trois derniers étages** (`Mutation.cpp`), éteints par défaut, donc sans effet sur les anciens sons :
  - *Psychedelic Engine* : modulation de phase à la hauteur de la note, peigne accordé, saturation et repli, deux filtres dont la coupure suit des mouvements calés au BPM, anneau, panoramique, écho. Un caractère est une ligne du tableau `kRecipes`. Les graves sous *Keep Lows* restent intacts et le niveau est compensé.
  - *Time & Volume* : 32 cases sur 1 temps à 4 mesures ; chaque case garde la valeur de son bord gauche et droit. Le temps est un retard en cases (0 = maintenant), lu dans un tampon de 8 s, avec fondu à chaque saut. *Tape* déplace la hauteur, *Stretch* la garde (grains de 70 ms).
  - *Random Trigger* : 6 déclencheurs. `triggerEvent()` décide de tout à partir du numéro de l'occurrence et de *Variation* ; l'interface appelle la même fonction, donc la frise montre exactement ce qui va se passer.
- **Sample to wavetable** (`web/src/engine/sample.ts`, `web/src/views/Wavetable.tsx`) : détection de hauteur en 40 points, cycles, tranches ou marqueurs manuels, 64 images de 512 points au plus. Le preset garde les images, pas l'enregistrement.

## Plugin (`plugin/source`)
- `Processor` : les valeurs sont des atomiques ; un preset complet passe par une zone d'échange protégée par un verrou que le thread audio n'attend jamais ; les wavetables passent par des files sans verrou et sont libérées hors du thread audio. Les événements MIDI et la synchro sont précis à l'échantillon près.
- `Editor` : affiche `web/dist-single/index.html`. Messages décrits dans `web/src/engine/plugin.ts`.
- `PresetFormat` : lecture et écriture des presets. L'état sauvegardé dans le projet est un preset.
- `Updater` : cherche une version plus récente dans les publications du dépôt, une fois par heure au plus. Téléchargement au clic seulement, empreinte SHA-256 vérifiée.
- `Focus` : après un clic dans la fenêtre, rend le clavier de l'ordinateur à l'hôte.
- `tests/projects-2.1.0` : projets écrits par la vraie version 2.1.0 ; chaque version doit les rouvrir à l'identique.

## Application web (`web/src`)
`engine/` (table, audio, liaison plugin), `state/` (valeurs, annulation, presets), `ui/` (boutons, clavier, affichages), `views/` (les 8 onglets), `styles/`. Si l'AudioWorklet manque, le même moteur tourne sur le thread principal.

- **Couleurs** (`styles/base.css`, `COLORS` dans `ui/frame.ts`) : vert = ce qui fait le son, bleu = ce qui le module, violet = les effets psychédéliques. Un panneau change de rôle avec les classes `hue-mod`, `hue-psy`, `hue-snd`, qui redéfinissent l'accent.
- **Page OSC** (`views/Osc.tsx`) : wavetable, warp et FM tiennent sur une ligne tant que le son ne s'en sert pas ; la place rendue agrandit le reste. L'ouverture à la main dure le temps du preset.
- **Images des presets** (`presets/shapes.json`, `state/shapes.ts`) : tirées du son lui-même par `python3 presets/src/shapes.py <render_tool>`, à relancer après `build.py`. Un preset personnel est dessiné d'après son enveloppe.
- **Animation** (`ui/alive.ts`, `ui/art.tsx`, `ui/Keyboard.tsx`) : le moteur donne le niveau entendu, les graves, les aigus et une valeur par note MIDI ; l'interface les lisse à chaque image. Une note ouvre la bouche une fois, pour trois secondes, sans suivre le volume. La mâchoire est découpée dans l'image d'origine par `art-src/jaw.py` ; bouche fermée, rien n'est dessiné par-dessus.
- **Décor de l'Atmospheric Engine** (`ui/Portal.tsx`, WebGL) : un lieu par caractère ; les boutons (densité, espace, obscurité, harmoniques…), le niveau du moteur, les graves, les aigus et ses deux filtres le transforment. Moteur éteint : une seule image. Sans WebGL, l'ancien paysage dessiné prend sa place.
- **Lumière des branches** (`ui/Flow.tsx`, WebGL) : `art-src/branches.py` décrit chaque branche visible (distance depuis le crâne le long de son tracé, numéro, relief) sans toucher aux images. Le moteur signale les huit derniers débuts de note ; chaque note lance une vague qui suit son enveloppe. Sans son, rien n'est dessiné. L'effet mesure son coût réel à l'ouverture : sans carte graphique, il prend moins de pixels, puis moins d'images par seconde, pour que la fenêtre reste rapide. Sans WebGL, cet effet seul est absent.

## Banque de sons (`presets/src`)
- **Arborescence** : `catalog.py` (9 groupes, 111 catégories), recopiée dans `web/src/state/presets.ts`.
- **Sources** : un fichier par famille et par version (`bass4.py`, `kick4.py`, `lead4.py`, `seq4.py`, `synth4.py`, `perc4.py`, `fx4.py` pour la 4.0). `rework.py` dit ce que l'audit a décidé pour les 542 sons d'avant : nouvelle place, réécriture, ajout de mouvement ou retrait.
- **Fabrication** : `build.py` (égalise les volumes et contrôle), `measure_trims.py` (volume des macros, puis relancer `build.py`), `shapes.py` (images). `audit.py` décrit chaque son par des mesures : attaque, mouvement, part de la fondamentale, brillance, jumeaux.
- **Variations du séquenceur** (`seq.chance`, `wander`, `jump`, `ratchet`, `cycle`, `seed`) : tirées de la position dans le morceau, donc identiques à la lecture et à l'export. Le premier pas et les accents jouent toujours. `seq.arp` et `seq.span` : arpégiateur sur les touches tenues. Tout est neutre par défaut : les anciens projets ne changent pas.

## Format de preset
```json
{ "format": "singular-preset", "version": 1, "name": "…", "category": "Forest Bass", "tags": ["dark"],
  "params": { "filter1.type": "LP 24", "filter1.cutoff": 320 },
  "mods": [{ "src": "lfo1", "dst": "filter1.cutoff", "amt": 0.2 }],
  "fxOrder": ["sat", "multi", "…"], "userTables": [null, null] }
```
Seules les valeurs différentes du réglage de départ sont écrites, en unités réelles (Hz, secondes, dB). Un identifiant inconnu est ignoré. Une banque est un tableau de presets.

## Limites connues
- L'ordre des effets, et la source et la destination des lignes de la matrice, ne sont pas automatisables ; tout le reste l'est.
- Les noms de paramètres vus par le DAW sont en anglais.
- Pas de MPE. Le MIDI matériel dans la version web dépend du navigateur (Safari ne le propose pas).
