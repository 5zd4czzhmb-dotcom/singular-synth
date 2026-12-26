# Architecture de VORTEX

Un seul moteur en C++20 sans dépendance (`core/`), utilisé par le plugin VST3 (`plugin/`, JUCE 9) et par la version navigateur (`wasm/`). Une seule interface (`web/`), affichée dans la fenêtre du plugin et sur le téléphone.

```
piano roll, automation ─► Processor ─► Engine ─► voix (6 opérateurs + sample ─► fold ─► drive ─► filtre) ─► décimation ─► mutation ─► volume, limiteur ─► sortie
interface ◄─ messages ─► Editor          └─► niveaux et forme d'onde, lus par l'interface
```

## Modules prévus
| Module | Où | État |
|---|---|---|
| Audio Engine, voix, MIDI | `core/src/Engine.cpp` | Fait (phase 1) |
| FM Engine | `Engine.cpp`, `Dsp.h` | Première version |
| Parameter System | `core/src/Params.cpp` | Fait |
| Sample Engine | `core/src/Sample.cpp`, `Engine.cpp` ; fichiers : `plugin/source/SampleStore.cpp` | Fait (phase 2) |
| Mutation Engine | `core/src/Mutation.h`, `Pattern.cpp`, après le mélange des moteurs | Fait (phase 3) |
| Spectral Engine | après Mutation, FFT à latence déclarée | Phase 4 |
| Modulation Engine, FX Engine | entre paramètres et voix ; fin de chaîne | Phase 5 |
| Generate / Mutate | `core/src/Create.cpp` : règles par famille, puis écoute et mesure par un moteur privé, hors du thread audio (`plugin/source/SoundMaker` dans le plugin, un second moteur sur la page dans la version web) | Fait |
| Preset Manager | `plugin/`, format JSON par identifiants | Format fait, navigateur en phase 7 |

Un moteur de plus s'ajoute dans `Impl::chunk`, au même endroit que les voix : il remplit les mêmes tampons suréchantillonnés ou s'insère après la décimation.

## Décisions
- **Identifiants** : chaque paramètre a un texte fixe (`op3_ratio`). Projets et automations s'y réfèrent. On n'en renomme et n'en réutilise aucun ; un nouveau s'ajoute.
- **Thread audio** : ni allocation, ni verrou, ni fichier après `prepare()`. Un test compte les allocations. Les valeurs passent par des atomiques et des drapeaux.
- **Lissage** : les réglages continus glissent en 5 ms. Les choix qui claqueraient (algorithme, forme d'onde, filtre) attendent un creux de 3 ms du volume.
- **Repliement** : ondes à bande limitée, niveau choisi selon la largeur de la modulation, puis suréchantillonnage 1x à 8x (4x par défaut). La latence déclarée reste de 21 échantillons à tous les réglages.
- **Sortie** : transparente sous 0,8, courbe douce au-dessus, jamais plus de 0,99.
- **Interface** : page web locale dans le plugin (WebView2, WKWebView). Le son ne dépend pas d'elle. Les contrôles sont créés depuis la table des paramètres : aucun ne peut exister sans fonction. Elle est dessinée en 1344 × 756 puis mise à l'échelle ; les images viennent de `web/art/make.py`. Spectre du cadran, courbe du filtre, onde de sortie, vumètres et voyants sont calculés à partir du son réellement joué. Un même paramètre peut avoir plusieurs contrôles (page Main et page détaillée) : ils suivent tous la même valeur.
- **Samples** : le fichier est décodé et préparé hors du thread audio (copies filtrées, une par octave, pour monter sans repliement), puis passé au moteur par un pointeur atomique. L'ancien est rendu et libéré ailleurs. Lecture par interpolation à 24 points. Le projet contient le sample en FLAC 24 bits : il reste lisible si le fichier d'origine disparaît.
- **Mutation** : le son entre dans une mémoire circulaire ; chaque pas est une tête de lecture qui la relit autrement, avec un fondu entre deux têtes. Un pas sans action rend le signal à l'identique. Le hasard est tiré à chaque passage : deux rendus du même morceau diffèrent si Chance, Chaos ou Humanize agissent. Un pas ne lit que le passé, donc aucune latence de plus.
- **Pas et voix** : au début de chaque tranche de 16 échantillons, le séquenceur annonce aux voix le pas à venir (note, FM, attaque) ; le reste du pas s'applique ensuite au son. Une seule décision de probabilité pour les deux.
- **Spectral** : `core/src/Spectral.h`, quatre fenêtres de Hann par échantillon de sortie, les deux canaux dans une seule transformée. Quand rien n'est réglé, le son est seulement retardé. Le gel garde la vitesse de phase de chaque fréquence, mesurée sur deux images.
- **Effets** : `core/src/Fx.h`. Un effet au repos ne calcule rien. Une ligne de retard réveillée ignore ce qu'elle contenait avant, au lieu de l'effacer sur le thread audio.
- **LFO et matrice** : `core/include/vortex/Modulation.h`, `core/src/Modulation.h` et la partie « matrix » de `Engine.cpp`. Pour chaque note, les valeurs déplacées prennent la place des potards le temps de calculer la note (`lay`), puis les potards reviennent (`putBack`) : le reste du moteur ne sait pas que la matrice existe. Une ligne à zéro ne change pas un bit. Les liaisons sont enregistrées par identifiants texte (`matrix`), les profondeurs sont des paramètres.
- **Macros** : le réglage de l'utilisateur et la valeur jouée sont deux choses. La macro s'ajoute au réglage au moment de jouer, sans jamais l'écraser. Liaisons enregistrées par identifiant de paramètre.
- **Opérateur 1** : il est toujours une sortie, donc son *Mod amount* sert de modulation croisée vers l'opérateur 2, un échantillon plus tard.
