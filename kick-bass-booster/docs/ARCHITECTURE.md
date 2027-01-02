# Architecture

```
hôte (FL Studio) ──> plugin/Processor ──> core/Engine ──> Kick, Bass, Drum, Sequencer
                          │ messages             ▲
                     plugin/Editor ── page web   │ même moteur en WebAssembly
                                      web/app.js ┘ (navigateur, iPhone)
```

## Moteur (`core/`)
- `Params` : la table des 161 paramètres (identifiant texte, limites, courbe, valeur de départ) et les 12 paires de départ. **Un identifiant publié ne change jamais.** Tous sont automatisables depuis la 0.14.1 : la liste d'un choix publié est donc fermée (un test la vérifie), car un nouveau choix décalerait les anciens clips d'automation ; il va dans un nouveau paramètre. Dans la page, tout élément qui règle un paramètre porte `data-p` : c'est ce qui ouvre le menu de l'hôte au clic droit.
- `Kick` : sinus dont la hauteur tombe, clic, punch. Le grave propre contourne la distorsion avec la même onde : les deux ne se combattent pas.
- `Bass` : huit générateurs (Psy, Analog, FM, Wavetable, Distorted, Organic, Sub, Sample), sub, filtre en échelle (passe-bas, passe-bande, passe-haut) avec sa saturation, enveloppes de volume, filtre et hauteur, glide.
- `Sample` : lecture d'un son importé (10 s au plus, ramené en mono) : début, fin, à l'envers, en boucle, étiré sans changer la hauteur ; reconnaissance de la note. `Engine::setSample` passe le son au thread audio par un pointeur atomique ; l'ancien n'est libéré que lorsqu'aucune voix ne le joue plus.
- `Shape` : distorsions (x4) et partie linéaire de chaque bus, avec l'image stéréo. La largeur ne change jamais la somme mono, et rien ne s'élargit sous **Mono Under**.
- `Pattern` : la boucle (1 à 16 mesures, 960 ticks par noire : double croche 240, triolet 320 exactement) et le `Sequencer`, qui la lit depuis la position de l'hôte à l'échantillon près, avec swing, humanisation et probabilité. Une boucle est une liste plate de nombres `[mesures, (piste, position, longueur, vélocité, hauteur, chance)…]`, la même dans la page, le projet et le moteur. Sans boucle écrite, `g_groove` joue son motif d'un temps.
- Variations locales : une note peut porter un `look` (des paramètres de sa piste qui prennent une autre valeur jusqu'à la note suivante) et des répétitions ; une boucle peut porter des courbes (`Motion`, une valeur par triple croche). Ordre de priorité : son de la note, puis courbe, puis bouton. `Engine` garde `knobs` (réglé de l'extérieur) et `p` (entendu à cet instant).
- Quatre boucles, `g_slot` choisit celle qui joue. Le projet garde la liste des identifiants à côté des boucles, pour que les numéros de paramètres puissent changer d'une version à l'autre.
- `Drum` : huit sons de batterie synthétisés, pour les fills.
- Fills : une boucle porte une liste de fills (place, longueur, en remplacement ou par-dessus) et leurs notes, marquées de leur numéro. Les notes de la boucle ne sont jamais modifiées : le `Sequencer` les tait pendant un fill qui remplace. `g_fill` (Fill Amount) dose les fills, 0 rend la boucle d'origine. Les 12 générateurs sont dans `web/fills.js` et ne font que des notes, jouées par le moteur.
- `renderLoop` : rend la boucle en audio, longueur exacte, sans couture (kick seul, basse seule ou les deux).
- `Engine` : voix, suréchantillonnage x4, partage du grave, limiteur.
- Après `prepare()`, le moteur n'alloue rien, ne verrouille rien et ne touche à aucun fichier. Un test compte les allocations.

## Une moitié seule (KICK BOOSTER, BASS BOOSTER)
Trois plugins sortent des mêmes sources. `KBB_PART` (CMake : vide, `kick` ou `bass`) et le dernier argument de `web/build.py` choisissent lequel.
- Moteur : `Engine::only` ne fait jouer qu'une piste, au clavier comme dans la boucle ; `renderLoop` et `Make` suivent.
- `plugin/source/Part.h` : nom, dossiers, identifiants et release de chacun. **Ils ne changent jamais** : les projets et les mises à jour s'en servent. `part::owns` dit quels paramètres l'hôte voit ; `ownParam` dans `web/app.js` dit la même chose à la page.
- Page : `solo()` dans `build.py` et `solo.css` cachent l'autre moitié, `ONLY` dans le code choisit les sons, les patterns, les fills et les textes. **Low Boost** remplace le partage du grave.
- Presets : même format de fichier. D'une paire, chaque plugin garde sa moitié. À la première ouverture, `Library::welcome` copie les presets enregistrés dans KICK BASS BOOSTER.
- Raptor : sculpté et rendu par `web/art/raptor.py` (Blender), deux images, la tête et la mâchoire, et leurs lumières ; `cables.py ... raptor` fait les câbles qui vont avec, `title.py` les titres.

## Partage du grave
Sous **Crossover**, la basse s'efface pendant que le kick sonne, et **Booster** relève le grave de l'ensemble (jusqu'à 6 dB, en douceur). **Phase** tourne la phase du grave de la basse, de 0 à 180° à 50 Hz.

## Mix et master
Chaque canal : égaliseur puis coupure, avant le partage du grave. Master, dans l'ordre : égaliseur, transitoires, saturation, soft clip, volume, limiteur, sécurité. `core/src/Mix.h` : saturation et soft clip travaillent à la fréquence de l'hôte avec un anti-repliement par intégrale (22 dB de repliement en moins à 9 kHz), sans latence ajoutée. À zéro, chaque étage laisse le son intact.
Le moteur garde les 16384 derniers échantillons de la sortie ; `Spectrum::of` en fait 120 bandes pour l'analyseur, hors du fil audio, seulement quand la page Mix est ouverte.

## Assistant de compatibilité (`Match`)
Depuis la 0.13 la page utilise Smart Mix ; `Match` sert encore à contrôler les paires d'usine.
`Match::of` joue un temps du kick seul et de la basse seule avec le vrai moteur (l'autre reste actif mais muet, pour que le Booster agisse), mesure, puis essaie chaque correction et ne la propose que si la mesure s'améliore. Environ une demi-seconde de calcul : le plugin le fait dans un fil à part. Le résultat part en JSON, les phrases sont dans `web/presets.js`.

## Presets
Un preset est un fichier JSON lisible : `format`, `kind` (kick, bass, pair), `name`, `style`, `values` par identifiant de paramètre, et pour une paire sa boucle avec la liste `ids`. Catégorie et tags sont déduits des réglages. Les sons d'usine viennent de `core/src/Sounds.cpp` (kicks et basses seuls, puis les paires qui les associent) et des douze premières paires de `starters()`. Patterns et fills par style : `web/styles.js`, écrits en une ligne chacun. Dans le plugin, `Library` range ceux du joueur dans les données d'application, `KICK BASS BOOSTER/Presets`, un fichier par preset (avec le sample en FLAC s'il y en a un) et `marks` pour favoris et récents ; toutes les instances partagent ce dossier, protégé par un verrou. Dans le navigateur : `localStorage`.
L'écoute avant chargement (`KbbProcessor::audition`) remplace le son dans le moteur seulement : ni l'hôte, ni le projet, ni les valeurs des boutons ne changent.

## MIDI
Les notes à partir de 60 (C5 dans FL Studio) jouent le kick, celles en dessous la basse. Une note de basse tenue prend la place de la basse du groove. Latence déclarée : 100 échantillons à 48 kHz.

## État sauvegardé
JSON, valeurs en unités réelles rangées par identifiant (`"format": "kick-bass-booster"`). Une valeur absente prend celle de départ, une valeur inconnue est ignorée : les anciens projets restent lisibles. Les samples importés sont dans le projet, en FLAC 24 bits.

## Interface
Une page web autonome embarquée dans le VST3 (WebView2 sous Windows, WKWebView sous macOS). La version navigateur est la même page avec le moteur en WebAssembly. Les courbes affichées sont calculées par les vraies voix (`previewKick`, `previewBass`). Une page n'est montrée que lorsque ses commandes agissent sur le son.

## Séquenceur de la page Main
`web/sequencer.js` montre et édite la boucle que joue le moteur (`pattern.js`) : il n'en garde pas de copie. `WAYS` donne les écritures de chaque mode (densité du Rolling, unité du Double, grille du Triplet) ; `modeOf` reconnaît le mode à partir des notes, et dit Custom dès qu'une note a été changée. Une région se choisit sur la règle, en temps entiers ; `regionLoop` en fait une boucle que le moteur joue sans qu'elle entre dans le projet (`trial`). L'image est peinte une fois dans un canevas à part ; seules la tête de lecture et la lumière des notes traversées sont redessinées. Les matières (métal, dents, lames, losanges) sont dessinées par le code, aussi sur les pages Pattern et Fills.

## Mesurer un morceau de référence
`tools/measure.py extrait.wav` trouve le tempo et la place du kick, superpose les temps pour effacer ce qui ne se répète pas, puis donne longueur, chute de hauteur, note, attaque et brillance du kick, note, longueur et brillance de la basse, et leur équilibre. Le même outil mesure les rendus de `kbb_render` : on compare à méthode égale. Essayé sur les 30 paires, seules puis noyées dans nappe, charleston, mélodie et MP3 : tempo juste 30 fois sur 30, mesures inchangées pour environ 24. Il se trompe surtout quand le kick n'a presque pas de grave. Les extraits d'autres artistes servent à mesurer et n'entrent jamais dans le dépôt.

## Lots de presets et audit

La banque ne fait que grandir par la fin : un preset livré n'est ni retiré ni modifié, et son numéro (`HT_P06`, `FR_K11`, `DK_B16`...) vient de sa place dans son style. Un kick recalé à l'audit reste, marqué `DEPRECATED_KEEP` (`keptButReplaced()`), et sa correction s'ajoute sous le nom `*_FIX`.

`kbb_audit <style> [bpm]` mesure chaque paire : durées, collision (temps où les deux graves sont à moins de 20 dB de leur maximum), continu, repliement deux octaves plus haut, lisibilité de chaque note de basse, crête. `tools/lots.py` en tire l'index numéroté, les fiches JSON d'un lot et le tableau d'audit.

`Space.h` ajoute à la basse, après sa distorsion, un peigne accordé sur la note (réinjection bornée à 0,93 et courbée), trois formants (a e i o u) et deux grains relus dans une mémoire tampon, aux mêmes places à chaque note. Les graves passent à côté (deux pôles à 110 Hz). `b_circuit` choisit le filtre : ladder ou ladder à diodes. À zéro, tout est hors du trajet : les rendus des anciens presets sont identiques bit à bit.

## Entre les boutons et le son (`Scene`, 0.13)
Les quatre macros et les deux morphings sont des paramètres ordinaires (`w_...`), automatisables. `Scene` dit ce que chaque macro déplace et vers quel son chaque morphing va ; `Scene::apply` calcule les valeurs entendues à chaque bloc, sans rien allouer et sans toucher aux boutons. À zéro, le son est exactement celui des boutons : c'est ce qui garde les anciens projets intacts. La page refait le même calcul (`heardState`) pour ses dessins, un test compare les deux. Les affectations sont dans le projet (`scene`), par identifiant de paramètre.

## Smart Mix (`Listen.h`, `Smart`)
`Listen` joue la boucle réelle avec le vrai moteur, kick seul, basse seule et ensemble, puis mesure : note, niveaux, grave partagé, attaque, phase, traîne, et ce qui se passe à chaque note (`moments`). `Smart` note le résultat selon les cibles du style (`Style.h`), essaie des corrections **sur une copie**, les écoute à nouveau, et ne garde que celles qui mesurent mieux, avec leur gain. Rien n'est changé dans le projet tant que la page n'applique pas : `smart.base` garde le son d'avant, Amount va de l'un à l'autre, chaque correction s'enlève seule, un seul Annuler reprend tout. Le calcul tourne hors du fil audio (un fil dans le plugin, un Web Worker dans la page).

## Générateur (`Make`)
Part de sons de la banque proches du style et des envies demandées, en croise deux, varie les réglages dans des limites sûres, accorde le kick et la basse, écoute chaque essai comme Smart Mix et rend les meilleurs. Les parties verrouillées ne bougent pas. Une proposition s'écoute par `audition`, sans toucher au projet, et n'est prise que par Keep.

## Styles
`Style.h` tient les profils des neuf styles : cibles de mix, tempo, grooves, envies de départ. L'identifiant interne `Hypnotic` s'affiche **Zenonesque** : les projets et presets enregistrés sous l'ancien nom restent lisibles. Un style classe les presets, il n'en cache aucun.

## Fichiers de la page (0.13)
`brain.js` (score, Smart Mix, générateur, verrous, macros, A/B, historique), `graphs.js` (poignées du kick et du filtre), `groove.js` (Groove DNA), `worker.js` (le moteur d'analyse dans son fil). `PART=smart,mix node web/tests.mjs ...` ne passe que ces parties.

## Le crâne et l'ambiance (0.14)
`rex.js` tient tout : le shader du crâne (la mâchoire est ce qui passe sous les dents du haut, en pixels de `skull.webp`), `MOTIONS`, `MOODS` (lumière, teinte de l'os, filtre du décor, brouillard de chaque style) et les impulsions des câbles (SVG). `skull.webp` et `scene.webp` sortent de la même image, à la même place : déplacer l'un sans l'autre fait un raccord visible. `brain.js` écrit le score par `showScore`, qui le fait monter après Smart Mix.

## La rondeur du kick (`k_round`, 0.15)
Dans les deux morceaux mesurés, la hauteur du kick suit à peu près un sur le temps (3 000 à 4 000 Hz·ms) : elle fait autant de tours dans chaque octave, donc elle traîne entre 150 et 60 Hz. La courbe de `k_curve` arrive sur la note deux fois plus tôt. `k_round` va de l'une à l'autre, avec les mêmes hauteurs de départ et d'arrivée ; à zéro le calcul est celui d'avant, au bit près. Pour un kick rond, `k_sweep` vaut environ 3 000 à 4 500 divisé par la note en Hz.
