# État et suite

## Phase 1, Foundation (0.1)
Fait et testé automatiquement : moteur kick (synthèse), moteur basse, 5 grooves d'un temps calés sur l'hôte, crossover, Booster, phase, limiteur, automation, sauvegarde du projet, pages Main, Kick et Bass, 6 sons de départ (un par style).

## Phase 2, Sound design (0.2)
Fait et testé automatiquement : huit générateurs de basse, distorsions (saturation, clipping, wavefolding, bitcrush, multibande), filtres, caractère, stéréo, import de samples de kick et de basse gardés dans le projet, pages Kick et Bass complètes, 12 paires de départ (deux par style).

## Phase 3, Séquenceur (0.3)
Fait et testé automatiquement : page Pattern (ajouter, déplacer, étirer, supprimer, choisir une note, la même note de chaque temps, une mesure ou toute la boucle), Single, Double, Triplet et Rolling, placement libre, grilles 1/8 à 1/32 et ternaires, 1 à 16 mesures, copier, coller, vider, doubler, variation contrôlée d'une mesure, vélocité, hauteur, chance, swing, gate, humanisation, annuler et rétablir, export WAV 24 bits (kick, basse, les deux), boucle gardée dans le projet.

## Phase 4, Variations locales (0.4)
Fait et testé automatiquement : pour une note, la même note de chaque temps, une mesure ou la boucle : autre kick ou autre basse, type de basse, hauteur, longueur, filtre, distorsion, timbre, volume, lecture à l'envers, répétitions de 2 à 8 ; courbes dessinées pour tout réglage continu, gardées dans la boucle ; quatre boucles A à D, choisies à la main ou par l'automation de l'hôte ; reverse du kick et de la basse entiers ; projets 0.3 relus.

## Phase 5, Fills (0.5)
Fait et testé automatiquement : 12 types de fills, de 1/4 de mesure à 2 mesures, intensité, densité, choix de la batterie, nouvelle version, écoute avant insertion, place au temps près, en remplacement ou par-dessus, retouche des notes dans la page Pattern, retrait sans trace, Fill Amount automatisable ; piste de batterie dans l'éditeur ; export du mix complet en plus des parties séparées.

## Phase 6, première partie : presets et assistant (0.6)
Fait et testé automatiquement : page Presets (paires, kicks, basses ; styles, recherche, catégories, tags, favoris, récents, les siens), écoute dans la boucle avant de charger, chargement, sauvegarde, suppression, import et export en fichier, sons sur la même note proposés ensemble, presets personnels utilisables note par note dans la page Pattern. Assistant de compatibilité : note, niveaux, grave partagé, attaque, phase, crête, avec des conseils essayés et mesurés avant d'être proposés ; il ne change jamais rien seul. Il a montré que dix des douze paires de départ s'annulaient en partie dans le grave : leur phase est corrigée, et le volume de cinq d'entre elles est un peu plus bas.

## T-Rex et mises à jour (0.9.1)
Le crâne de la page Main (`web/rex.js`, WebGL) ouvre la gueule à chaque note : clavier à l'écran, lettres de l'ordinateur (version navigateur), MIDI ou boucle, vus par les niveaux du moteur. `Updater` lit la seule release `latest-kick-bass-booster`, vérifie la somme SHA-256 et lance l'installeur (`plugin/installer/windows.iss`), qui met de côté la copie ouverte dans FL Studio. Essayé sur une machine Windows par le workflow, pas dans FL Studio.

## Mise à jour en un clic sur Mac (0.12.0)
`MacUpdate.h` met la version téléchargée à la place de celle qui tourne : somme SHA-256, identifiant, version et signature vérifiés dans un dossier privé, puis l'ancienne est mise de côté, jamais réécrite. macOS demande le mot de passe si le dossier l'exige. Essayé sur une machine Mac de GitHub (Intel, macOS 26) : pendant qu'un hôte joue avec le plugin, dans un dossier administrateur, avec un mauvais mot de passe, un fichier abîmé, et la version publiée. Pas essayé : la fenêtre de mot de passe de macOS elle-même (les tests donnent le compte par commande), FL Studio, Apple Silicon. Le même fichier sert à SINGULAR et VORTEX : corriger les trois.

## Cadres des panneaux (0.11.1)
Sur macOS 26 (machine de test), le panneau Kick s'est affiché sans ses textes ni ses boutons. Le cadre en os était une couche placée derrière le texte ; il est maintenant la bordure du panneau. Même image, moins de couches.

## Refonte du séquenceur (0.11)
Page Main : timeline Kick et Bass avec règle, zoom, tête de lecture, région, fills ; ajouter, déplacer, étirer, changer la hauteur à la main, copier, coller, dupliquer, supprimer ; inspecteur par note (vélocité, volume, hauteur, longueur, filtre, distorsion, autre son) ; modes Off, Offbeat, Rolling, Double, Triplet, Custom. La fenêtre passe de 16:9 à 3:2. Testé dans un navigateur, ordinateur et téléphone : pour onze écritures des modes, chaque basse affichée est retrouvée dans le son rendu, à sa place à 6 ms près. Pas encore essayé dans FL Studio.

## Ouverture de la fenêtre (0.10.1)
Le tableau de la banque grandit avec les presets et part vers la page à l'ouverture. `emitEvent` de JUCE l'échappait en un temps qui croît comme le carré de sa longueur : 20 secondes avec 252 paires. `Script.h` le fait en une passe, moins de 10 ms, et `kbb_store_test` surveille ce temps.

## Lots de presets (0.9)
Objectif : 250 nouvelles paires sur huit styles, en petits lots passés à l'audit. Faits (0.10.0) : 252 paires, 29 à 35 par style, dans les lots listés par les commentaires de `core/src/Sounds.cpp`. Hypnotic et Experimental sont deux nouveaux styles, avec leurs patterns et leurs fills. Trois idées n'ont pas passé l'audit et n'ont pas été gardées. La place se réduit pour les kicks : les deux plus proches sont à 2,8 dB l'un de l'autre, la limite du test `bank` ; plusieurs paires reprennent donc un son existant avec un autre partenaire. Ajoutés au moteur pour ces lots : filtre notch déplacé par Movement, DC blocker, résonateur en peigne, voyelles, grains et filtre à diodes sur la basse ; tous sans effet par défaut, les anciennes paires sont rendues au bit près. L'aliasing se mesure en comparant un rendu à 48 kHz et un à 192 kHz ; treize paires très distordues restent entre -46 et -60 dB, et HT_P08 porte plus de bas-médium que la limite fixée ensuite. Limite : les sons sont réglés par la mesure, pas à l'oreille.

## Phase 6, fin : la banque (0.8)
Fait et testé automatiquement : 60 kicks (10 par style), 90 basses (15 par style), 30 paires (5 par style), 24 patterns et 18 fills (4 et 3 par style). Le test `bank` mesure la distance entre tous les sons, sur la même note et sans compter le volume, et refuse deux voisins ; le test `match` refuse une paire à laquelle l'assistant trouve à redire. Keep my note, sur la page Presets, accorde un kick ou une basse à la note en cours.
Limite : ces sons suivent ce que le brief dit de chaque style. Ils n'ont pas encore été comparés à de vrais morceaux.

## Phase 7, page Mix / Master (0.7)
Fait et testé automatiquement : pour le kick et la basse, égaliseur trois bandes (médium à fréquence réglable), attaque, drive, largeur, volume et coupure ; volume et coupure de la batterie ; pour le master, égaliseur, contrôle des transitoires, Booster, saturation, soft clip, limiteur et sortie ; crêtes et niveau moyen de chaque canal, voyant de saturation, analyseur de spectre. Tous ces réglages sont des paramètres automatisables. Les presets ne changent jamais le mix.
Les sept pages du brief existent. Reste pour la phase 7 : l'avis de Theo sur leur allure.

Les sons ont été réglés par mesure, pas à l'oreille.

## Limites connues
- La version navigateur exporte les quatre WAV dans un zip ; le plugin enregistre un WAV à la fois.
- macOS : compilé et essayé sur des machines de GitHub, Intel et Apple Silicon (son, fenêtre ; pluginval sur Intel). Jamais essayé dans un logiciel de musique, et la mise à jour intégrée n'a pas été essayée dans FL Studio ni sur Apple Silicon.
- La fenêtre n'a pas d'interface sous Linux, qui ne sert qu'aux tests.
- Plugin ni signé ni notarié.
- Essai dans FL Studio lui-même : à faire à la main (liste dans INSTALLATION.md).

- Samples : 10 secondes au plus, lus en mono. La version navigateur les oublie quand on ferme la page.
- Un son fait à partir d'un sample ne se sauvegarde en preset que dans le plugin. Annuler le chargement d'un tel preset rend les réglages, pas le sample d'avant.
- Export : les parties séparées passent elles aussi par le master.
- L'assistant mesure un temps de la boucle de base : il ignore les sons par note et les courbes. La phase dépend du tempo.
- L'égaliseur de sample du brief passe par les filtres et l'égaliseur du canal, pas par un égaliseur propre au sample.

## Suite
6. Recaler les sons sur des morceaux de référence, puis écouter la banque
7. Retouches de l'interface
8. Tests, finition, installeur

## Refonte (0.13.0)
Fait et testé automatiquement : Smart Mix (Auto, Assisted, Manual) sur la boucle entière, score du couple expliqué, générateur (Quick, Kick, Bass, Groove, Variations, Experimental), verrous, quatre macros affectables, morphing du kick et de la basse, kick en quatre couches, filtre de basse dessiné et déplacé à la main (12 ou 24 dB, LFO, enveloppe), Groove DNA, fills suggérés à leur place, presets classés par style avec Recommended, modes Easy et Pro, A/B, historique. Styles : Zenonesque (ancien Hypnotic) développé, Classic ajouté ; 48 sons, 37 couples, 11 patterns, 8 fills de plus. Les 250 rendus de contrôle des anciens presets sont identiques à ceux de la 0.12.
Pas fait : jugement à l'oreille, essai dans FL Studio et sur puce Apple ; Recommended ne mesure que kicks et basses (les paires sont classées par style, tempo et force) ; le multibande garde des bandes fixes.

## Nouveau visuel (0.14.0)
Fait et testé automatiquement, sur ordinateur et téléphone : crâne entier dans son décor, mâchoire sur le kick, yeux sur la basse, câbles qui portent chaque note, tout plus vif quand Energy monte, animation réglable (full, calm, still, gardée avec le projet) ; quatre macros en grand, réglages rares derrière More ; Easy réduit au crâne, au couple, au rythme, à la tonalité (kick et basse ensemble), aux macros, à Generate et à Smart Mix ; Smart Mix depuis Main, score qui monte, Before / After ; pages Kick, Bass, Sequencer, Fills et Smart Mix sur une seule plaque ; une lumière par style. Le moteur, les paramètres et les presets sont ceux de la 0.13.
Pas fait : jugement de Theo dans FL Studio, puce Apple.

## Automation au clic droit (0.14.1)
Fait et testé automatiquement : un clic droit (ou Ctrl et clic sur Mac) sur tout ce qui règle un paramètre, potards, boutons, listes, modes, boucles A à D, poignées des deux images, demande à l'hôte son menu pour ce paramètre ; les 160 paramètres ont le leur (test `web/host-tests.mjs`) et l'hôte peut tous les automatiser, types de basse, formes d'onde, circuit, LFO, type de clic et rythme compris. Si l'hôte n'a pas de menu, la page donne le nom à chercher dans sa liste. Les identifiants des paramètres et le son ne changent pas.
À savoir : Groove automatisé change le rythme de base ; sur une boucle écrite à la main il ne fait que l'allumer ou l'éteindre, et ce sont les boucles A à D qu'on automatise.
Pas fait : essai dans FL Studio sur Mac.

## Presets faciles à trouver (0.15.0)
Fait et testé automatiquement, sur ordinateur et téléphone : sur Main, le nom du kick, de la basse ou du couple est un bouton qui ouvre la page Presets au bon style, sur le son chargé, avec un retour ; les pages Kick et Bass ont le même bouton. La page Presets est rangée en rayons : neuf styles avec leur tempo et leur nombre de sons, puis Recommended, Favourites, Recent, Mine, et New quand la table du moteur donne une liste `fresh`. La recherche regarde dans tous les styles et dit combien de sons elle trouve dans chacun ; les filtres fins sont derrière Filters ; Loaded now montre ce qui est chargé. Un couple dont une moitié est Dirty n'est plus aussi dit Clean. Aucun son, paramètre ni identifiant ne change.
Pas fait : avis de Theo dans FL Studio.

## Kicks et basses plus ronds (0.15.0)
Constat, en mesurant la banque et les deux morceaux envoyés par Theo avec la même méthode : 30 ms après l'attaque, un vrai kick est encore à plus de deux fois sa note ; les nôtres étaient déjà dessus (1,0 à 1,2, Progressive excepté). Et l'octave au-dessus de la fondamentale est 5 à 8 dB sous elle dans les vraies basses, contre 18 à 29 dB dans les nôtres : trop de sub, trop peu de corps.
Fait : réglage Roundness du kick (page Kick, Pitch), 36 kicks et 36 basses (4 par style), 45 couples, lots `pr-06`, `hy-11`, `cl-10`, `tw-06`, `fr-06`, `dk-06`, `ht-07`, `pc-06`, `exp-06`. Dans ces couples le kick dure de 1 à 2 doubles croches et la basse lui laisse la place par le Booster, comme dans les morceaux mesurés, au lieu de s'arrêter avant elle. Les anciens sons sont rendus au bit près. `fresh`, dans la table, nomme les sons ajoutés par la version.
Limites : seuls deux morceaux, autour de 175 BPM, ont été mesurés ; les autres styles partent de la même loi, réglée selon le tempo et les descriptions publiées. Pas encore d'avis à l'oreille.

## Un lieu par style (0.16.0)
Fait et testé automatiquement, sur ordinateur et téléphone : derrière le crâne, inchangé, chaque style a son décor sombre. Progressive, des côtes géantes dans le désert ; Twilight, des ruines de nuit ; Forest, une vieille forêt ; Darkpsy, une caverne à stalactites ; Hi-Tech, l'intérieur d'une machine ; Psycore, des lames de roche et de la lave ; Zenonesque, des pierres dressées ; Classic, un temple ; Experimental, des plis sans fin. Un lieu se fond dans le suivant, sauf si l'animation est coupée.
Fabrication : `web/art/places.py` (Blender, 3D faite par le code, aucune photo) puis `web/art/lair.py`. `scene.webp` ne sert plus. La page embarquée grossit d'environ 0,8 Mo.

## Câbles vivants (0.17)
Les neuf décors de la 0.16 sont retirés de la page (leurs fichiers `web/art/lair*` restent, sans servir). Retour au fond d'avant, le même pour tous les styles, avec plus de câbles : chacun part du crâne et entre dans le mur par une prise visible, aucun ne sort de l'image ni ne finit sous un panneau. `web/art/cables.py` les construit en 3D (Blender) et écrit `scene.webp`, `skull.webp` (les mêmes os, sans les tuyaux qui pendaient autour) et `flow.webp`, la carte qui dit, pour chaque point d'un câble, sa distance au crâne. `web/cables.js` s'en sert pour faire courir la lumière, comme dans SINGULAR : un kick part du crâne vers la gauche, une basse vers la droite, et une lueur respire quand rien ne joue. La lumière reste discrète (demande de Theo) : seules les crêtes des câbles la prennent, la matière noire reste noire, et la teinte tourne avec le relief comme de l'huile sur du métal. Trois nuances par style (`MOODS.cable` dans `rex.js`). L'œil calme ou arrête cette lumière aussi. Sans carte graphique elle perd des points puis des images ; sans WebGL les câbles gardent leur couleur et s'éclaircissent avec les notes. Testé dans un navigateur, ordinateur et téléphone.

## Un menu pour le kick, un menu pour la basse (0.18)
Demande de Theo : plus simple, plus lisible, et choisir le kick et la basse séparément, dans la même direction artistique. Sur Main, chaque moitié a un grand nom qui ouvre son menu (`web/chooser.js`) entre les deux panneaux : styles à gauche, sons à droite, recherche, favoris. Une touche charge le son et le fait entendre ; l'autre moitié ne bouge pas, et le menu dit laquelle reste. Le kick et la basse peuvent venir de deux styles : la lumière des câbles de gauche suit alors le style du kick, celle de droite celui de la basse. Un voyant On / Off coupe une moitié (Kick Mute et Bass Mute du mixeur). La rangée des neuf styles a quitté Main : on les retrouve dans chaque menu, et les couples tout faits dans « Ready-made pair ». Character est passé dans chaque panneau, Groove et Energy restent au milieu. Easy montre les deux panneaux, sans la timeline. Le générateur a sa propre liste de styles. Moteur, paramètres, identifiants et presets inchangés. Testé dans un navigateur, ordinateur et téléphone.
Pas fait : essai dans FL Studio, avis de Theo.

## Deux plugins séparés (0.19.0)
KICK BOOSTER et BASS BOOSTER, demandés par Theo : chacun n'a que sa moitié, avec ses pages, ses presets, ses patterns et ses fills. KICK BASS BOOSTER reste en 0.18.0 pour les projets faits avec lui. Essais : `core/tests` (`alone`), `web/solo-tests.mjs`, `plugin/tests/part_test.cpp` et `part_host_test.cpp`.
