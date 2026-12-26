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

Les sons ont été réglés par mesure, pas à l'oreille.

## Limites connues
- La version navigateur exporte les quatre WAV dans un zip ; le plugin enregistre un WAV à la fois.
- macOS : jamais compilé avec succès, les machines de GitHub n'ont pas été disponibles.
- La fenêtre n'a pas d'interface sous Linux, qui ne sert qu'aux tests.
- Plugin ni signé ni notarié.
- Essai dans FL Studio lui-même : à faire à la main (liste dans INSTALLATION.md).

- Samples : 10 secondes au plus, lus en mono. La version navigateur les oublie quand on ferme la page.
- L'égaliseur de sample du brief passe par les filtres et les réglages Body, Bright et Weight du kick ; un égaliseur dédié viendra avec la page Mix.

## Suite
6. Presets et moteur de styles : 10 kicks, 15 basses et 5 paires par style, assistant de compatibilité
7. Interface finale des 7 pages
8. Tests, finition, installeur
