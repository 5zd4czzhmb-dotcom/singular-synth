# État des fonctions

## Fait et testé automatiquement
6 opérateurs (ratio, accord fin, phase, niveau, panoramique, feedback, ADSR) ; ondes sinus, triangle, scie, carré ; modulation PM, FM, AM, anneau ; modulation croisée 1 > 2 ; 12 algorithmes ; sub, bruit ; fold, drive ; filtre 5 types avec enveloppe ; balayage de hauteur ; poly 1 à 16 voix, mono, legato, glide ; vélocité, pitch bend, molette, aftertouch, pédale ; suréchantillonnage 1x à 8x ; limiteur de sécurité ; 135 paramètres automatisables ; projet enregistré et relu ; Init ; 13 sons de démonstration.

**Samples (phase 2)** : import WAV, AIFF, FLAC, OGG et MP3, 60 secondes au plus ; bouton Load ou fichier déposé dans la fenêtre ; sample enregistré dans le projet ; lecture suivant le clavier, note de base, hauteur en demi-tons et centièmes ; début et fin ; reverse ; boucle avant ou aller-retour avec fondu ; mode One shot ; mode Slices (une tranche par touche, 128 au plus) ; découpe en grille, par détection des attaques et à la main ; forme d'onde avec zoom, sélection, défilement et tête de lecture ; enveloppe, volume, panoramique ; passage dans fold, drive et filtre, ou sortie directe.

## À vérifier par une personne
Tout ce qui se passe dans FL Studio : glisser un fichier depuis le navigateur de FL Studio ou l'explorateur (le trajet du fichier est testé, pas le geste), fenêtre du bouton Load, chargement, piano roll, clic droit, clips d'automation, réouverture d'un projet. L'oreille : aucun test ne dit si un son est bon.

## Partiel
- Hauteur du sample : elle change aussi la durée, comme sur un sampler classique. Time stretching et granulaire ne sont pas commencés.
- Navigateur : le sample importé n'est pas gardé après rechargement de la page. Le plugin, lui, le garde dans le projet.
- Interface : quatre pages (Main, Synth, Sample, Presets), d'après la photo de référence. Mutation, Spectral, séquenceur de glitch, FX de destruction et Generate / Mutate y prendront place quand leur moteur existera. Le panneau « Destruction FX » contient seulement la saturation, le repliement, le bruit et le glissement de hauteur ; « Modulation matrix » montre les sept liaisons câblées, pas encore librement assignables ; « Spectral filter » est le filtre avec le spectre de la sortie, pas un traitement spectral.
- Presets : les 13 sons de démonstration seulement, pas d'enregistrement ni de navigateur.

## Pas commencé
Dans le moteur FM : wavetable, hard sync, phase distortion. Pour les samples : time stretching, granulaire. Puis phases 3 à 6 et 8 : mutation, séquenceur, spectral, multibande, LFO, matrice, macros, effets, Generate, Mutate, Lock, Revert, les 300 presets, l'installateur.
