# État des fonctions

## Fait et testé automatiquement
6 opérateurs (ratio, accord fin, phase, niveau, panoramique, feedback, ADSR) ; ondes sinus, triangle, scie, carré ; modulation PM, FM, AM, anneau ; modulation croisée 1 > 2 ; 12 algorithmes ; sub, bruit ; fold, drive ; filtre 5 types avec enveloppe ; balayage de hauteur ; poly 1 à 16 voix, mono, legato, glide ; vélocité, pitch bend, molette, aftertouch, pédale ; suréchantillonnage 1x à 8x ; limiteur de sécurité ; 165 paramètres automatisables ; projet enregistré et relu ; Init ; 23 sons de démonstration.

**Samples (phase 2)** : import WAV, AIFF, FLAC, OGG et MP3, 60 secondes au plus ; bouton Load ou fichier déposé dans la fenêtre ; sample enregistré dans le projet ; lecture suivant le clavier, note de base, hauteur en demi-tons et centièmes ; début et fin ; reverse ; boucle avant ou aller-retour avec fondu ; mode One shot ; mode Slices (une tranche par touche, 128 au plus) ; découpe en grille, par détection des attaques et à la main ; forme d'onde avec zoom, sélection, défilement et tête de lecture ; enveloppe, volume, panoramique ; passage dans fold, drive et filtre, ou sortie directe.

**Mutation (phase 3)** : séquenceur de 16, 32, 64 ou 128 pas après le mélange FM + sample ; neuf actions (stutter, roll, reverse, tape stop, scratch, micro loop, grains, shuffle, shift) ; pour chaque pas : intensité, volume, hauteur, panoramique, probabilité, durée ; pas de 1/4 à 1/32, triolets, swing, humanize ; calé sur le tempo et la position du morceau, ou relancé à chaque note ; Keep bass laisse passer les graves sans les toucher ; 18 motifs prêts, motif au hasard, annuler, copier, coller, doubler, décaler, effacer ; motif enregistré dans le projet.

**Une note longue découpée** : bouton Long note (Retrigger, Pitch sur Notes, Follows sur Note). Chaque pas relance les enveloppes de la note tenue, joue sa propre note, ajoute ou retire de la FM, passe dans son filtre (passe-bas ou passe-haut, avec résonance et mouvement) et peut n'agir que sur les graves, les médiums ou les aigus, frontières réglables. Les bandes qu'un pas ne touche pas passent sans être coupées.

**Macros** : FM, Mutation, Glitch, Filter, Drive, Length, Chaos, Space. Chacune déplace jusqu'à 8 réglages, liaisons modifiables, automatisables, enregistrées dans le projet. Un anneau de couleur montre sur chaque potard où la macro l'emmène.

**Interface** : six pages. Le crâne du cadran suit le séquenceur : il est découpé par l'action en cours, ses orbites et sa gueule s'éclairent avec le niveau.

## À vérifier par une personne
Tout ce qui se passe dans FL Studio : glisser un fichier depuis le navigateur de FL Studio ou l'explorateur (le trajet du fichier est testé, pas le geste), fenêtre du bouton Load, chargement, piano roll, clic droit, clips d'automation, réouverture d'un projet. L'oreille : aucun test ne dit si un son est bon.

## Partiel
- Hauteur du sample : elle change aussi la durée, comme sur un sampler classique. Le time stretching n'est pas commencé ; les grains existent dans le séquenceur, pas comme mode de lecture du sample.
- Navigateur : le sample importé n'est pas gardé après rechargement de la page. Le plugin, lui, le garde dans le projet.
- Interface : « Modulation matrix » montre les sept liaisons câblées, pas encore librement assignables. Spectral, FX et Generate / Mutate / Lock auront leur place quand leur moteur existera.
- Mutation : chaque pas choisit les bandes qu'il touche, mais une seule action à la fois : pas encore un stutter sur les médiums et un shift sur les aigus en même temps. Les pas du motif sont dans le projet, mais pas automatisables un par un. Les macros Spectral et Movement du cahier des charges attendent leur moteur ; Filter et Length occupent leur place.
- Presets : les 23 sons de démonstration seulement, pas d'enregistrement ni de navigateur.

## Pas commencé
Dans le moteur FM : wavetable, hard sync, phase distortion. Pour les samples : time stretching, lecture granulaire. Puis phases 4 à 6 et 8 : spectral, multibande, LFO, matrice libre, effets (reverb, delay...), Generate, Mutate, Lock, Revert, les 300 presets, l'installateur.
