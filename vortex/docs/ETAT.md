# État des fonctions

## Fait et testé automatiquement
6 opérateurs (ratio, accord fin, phase, niveau, panoramique, feedback, ADSR) ; ondes sinus, triangle, scie, carré ; modulation PM, FM, AM, anneau ; modulation croisée 1 > 2 ; 12 algorithmes ; sub, bruit ; fold, drive ; filtre 5 types avec enveloppe ; bouche à quatre formants (OU, O, A, E, I) qui glisse d'une voyelle à l'autre, avec taille de gorge, finesse et suivi de l'enveloppe ; courbes d'enveloppe Exp, Lin, Log ou S, au choix pour chaque opérateur, le filtre, la hauteur, le sample et la modulation ; balayage de hauteur ; poly 1 à 16 voix, mono, legato, glide ; vélocité, pitch bend, molette, aftertouch, pédale ; suréchantillonnage 1x à 8x ; limiteur de sécurité ; 290 paramètres automatisables ; projet enregistré et relu ; Init.

**Samples (phase 2)** : import WAV, AIFF, FLAC, OGG et MP3, 60 secondes au plus ; bouton Load ou fichier déposé dans la fenêtre ; sample enregistré dans le projet ; lecture suivant le clavier, note de base, hauteur en demi-tons et centièmes ; début et fin ; reverse ; boucle avant ou aller-retour avec fondu ; mode One shot ; mode Slices (une tranche par touche, 128 au plus) ; découpe en grille, par détection des attaques et à la main ; forme d'onde avec zoom, sélection, défilement et tête de lecture ; enveloppe, volume, panoramique ; passage dans fold, drive et filtre, ou sortie directe.

**Mutation (phase 3)** : séquenceur de 16, 32, 64 ou 128 pas après le mélange FM + sample ; neuf actions (stutter, roll, reverse, tape stop, scratch, micro loop, grains, shuffle, shift) ; pour chaque pas : intensité, volume, hauteur, panoramique, probabilité, durée ; pas de 1/4 à 1/32, triolets, swing, humanize ; calé sur le tempo et la position du morceau, ou relancé à chaque note ; Keep bass laisse passer les graves sans les toucher ; 34 motifs prêts, motif au hasard, annuler, copier, coller, doubler, décaler, effacer ; motif enregistré dans le projet.

**Une note longue découpée** : bouton Long note (Retrigger, Pitch sur Notes, Follows sur Note). Chaque pas relance les enveloppes de la note tenue, joue sa propre note, ajoute ou retire de la FM, passe dans son filtre (passe-bas ou passe-haut, avec résonance et mouvement) et peut n'agir que sur les graves, les médiums ou les aigus, frontières réglables. Les bandes qu'un pas ne touche pas passent sans être coupées.

**Spectral (phase 4)** : analyse du son par fenêtres de 512, 1024, 2048 ou 4096 échantillons ; gel (Freeze) tenu tant que la touche est enfoncée, dosé avec le son vivant ; flou ; isolement des notes ou du souffle ; formants indépendants de la hauteur ; étirement des harmoniques ; brouillage et mouvement calés sur le tempo ; image du spectre en direct. Éteint, il n'ajoute aucune latence ; allumé, il ajoute une fenêtre, annoncée au logiciel hôte.

**Effets (phase 5)** : crusher, résonateur accordé sur la note, phaser, punch (compresseur), tone (3 bandes), stéréo avec graves en mono, delay calé sur le tempo (ping-pong, duck), reverb (duck). Ordre libre : chaque effet se glisse dans la chaîne (ou se déplace avec les flèches), et les deux ordres tout faits restent là. Clean, sur le crusher et le résonateur : le crusher garde son grain sans le repliement ajouté par l'ordinateur (28 dB de moins sur la mesure du test, contre dix échantillons de retard), le résonateur garde ses aigus (20 dB de plus). Au repos, ils ne changent pas un seul bit du son. La macro Space ouvre aussi le delay et la reverb.

**Presets** : enregistrer, remplacer, renommer, supprimer, favoris, recherche, familles, import et export. Le motif, les macros et, dans le plugin, le sample sont dans le fichier. Même format dans le plugin et sur le web.

**LFO et matrice (phase 6)** : quatre LFO (sinus, triangle, rampes, carré, pas au hasard, dérive), calés sur le tempo de 8 mesures à 1/32, ou libres de 0,02 à 60 Hz ; départ sur le morceau ou sur la note, phase, arrivée progressive. Une enveloppe de modulation. Matrice de 16 lignes : onze sources (LFO, enveloppe, vélocité, molette, aftertouch, pitch bend, touche, hasard par note) vers tous les réglages continus, avec une deuxième source qui dose la première. Chaque note a son propre mouvement pour les réglages de voix ; les effets et la mutation suivent la dernière note. Les profondeurs sont automatisables. « Send to a knob » : une touche sur la source, une touche sur le potard. Un point violet montre la position réelle du potard. En mode Long note, chaque pas relance l'enveloppe et les LFO réglés sur Note. Nouveau potard Transpose, modulable.

**Generate, Mutate, Lock, Revert (phase 6)** : Generate fabrique un son complet dans une des 12 familles, avec des règles propres à chacune (rapports FM, attaques courtes, mouvements calés sur le tempo, motif ou note longue découpée). Chaque son est joué et mesuré avant d'être proposé : muet, trop faible, trop lent ou hors registre, il est refait ; son volume est égalisé. Mutate transforme le son actuel : Amount, caractère (Free, Metal, Acid, Alien, Dirty, Broken, Clean), Speed, Complexity, Density. Lock protège huit parties du son ou n'importe quel potard seul. Revert et › parcourent les 24 derniers sons, retouches comprises, y compris après le choix d'un preset. Tout est calculé sur place, sans Internet. Les verrous et les réglages sont dans le projet.

**Banque de sons** : 255 sons ; un test vérifie que les sons déjà livrés ne changent pas. Index complet : `docs/bank/index.json`. Les 5 nappes hors sujet retirées en 0.7 restent retirées, sur décision de Theo. 4 sons « v1 » ajoutent un mouvement calé sur le tempo à d'anciens sons laissés intacts. 8 sons et 2 motifs inspirés de mesures (leads larges, basse au centre, découpes binaires). Lot 01 (kick, basse, lead FM, formant, glitch) : fiches et audit à 190 BPM dans `docs/bank/lot-01.json`, écrits par `vortex_bank` à partir du moteur. Les 200 suivants (0.9) : 24 kicks, 36 basses, 40 leads FM, 32 squelchs et formants, 20 textures, 24 glitchs, 14 percussions, 10 transitions. 51 architectures écrites à la main donnent environ 15 000 candidats ; `core/tools/forge.cpp` les joue à 190 BPM, refuse ceux qui sortent des règles (niveau, grave, mono, durée, fixité) et garde les plus éloignés de tous les autres. Fiches et audit : `docs/bank/lot-02.json`. Aucun n'a encore été jugé à l'oreille. Séquenceur, LFO et delay suivent le tempo du projet ; les voix découpées partent sur le tempo mais gardent leur vitesse (pas de time-stretch).

**Ce que le moteur ne fait pas (demandé pour les fiches)** : choix du retrigger ou de la phase libre par oscillateur, lecture granulaire.

**Macros** : FM, Mutation, Glitch, Filter, Drive, Length, Chaos, Space. Chacune déplace jusqu'à 8 réglages, liaisons modifiables, automatisables, enregistrées dans le projet. Un anneau de couleur montre sur chaque potard où la macro l'emmène.

**Interface** : neuf pages. Le crâne du cadran suit le séquenceur : il est découpé par l'action en cours, ses orbites et sa gueule s'éclairent avec le niveau.

## À vérifier par une personne
Tout ce qui se passe dans FL Studio : glisser un fichier depuis le navigateur de FL Studio ou l'explorateur (le trajet du fichier est testé, pas le geste), fenêtre du bouton Load, chargement, piano roll, clic droit, clips d'automation, réouverture d'un projet. L'oreille : aucun test ne dit si un son est bon.

## Partiel
- Hauteur du sample : elle change aussi la durée, comme sur un sampler classique. Le time stretching n'est pas commencé ; les grains existent dans le séquenceur, pas comme mode de lecture du sample.
- Navigateur : le sample importé n'est pas gardé après rechargement de la page. Le plugin, lui, le garde dans le projet.
- Matrice : les choix (type de filtre, algorithme, durée du delay) et les LFO eux-mêmes ne se modulent pas. Pas encore de LFO dessiné à la main.
- Mutation : chaque pas choisit les bandes qu'il touche, mais une seule action à la fois : pas encore un stutter sur les médiums et un shift sur les aigus en même temps. Les pas du motif sont dans le projet, mais pas automatisables un par un. Filter et Length occupent la place des macros Spectral et Movement du cahier des charges.
- Spectral : pas encore de réglage par pas, ni de passage progressif entre deux spectres gelés.
- Effets : pas de flanger ni de chorus.
- Presets : 255 sons d'origine sur les 300 prévus. Dans la version web, les sons enregistrés restent dans le navigateur de l'appareil : Export en fait des fichiers.

- Generate : les mesures écartent les sons ratés, elles ne disent pas si un son est beau. L'historique de Revert reste quand la fenêtre se ferme, mais pas quand le projet se ferme ; dans le navigateur, il se vide au rechargement. Il ne garde pas le sample importé.

## Pas commencé
Dans le moteur FM : wavetable, hard sync, phase distortion. Pour les samples : time stretching, lecture granulaire. Puis : actions différentes par bande au même pas, les 300 presets, l'installateur.
