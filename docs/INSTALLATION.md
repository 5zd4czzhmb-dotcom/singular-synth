# Installer SINGULAR dans FL Studio

## Windows (10 ou 11, 64 bits)
1. Ferme FL Studio et décompresse `SINGULAR-Windows.zip`.
2. Copie le dossier `SINGULAR.vst3` **entier** dans `C:\Program Files\Common Files\VST3\` (accepte la demande d'administrateur).
3. Ouvre FL Studio, puis **Options > Manage plugins**, et clique **Find installed plugins**.
4. Dans le Browser, **Plugin database > Installed > Generators > VST3 > SINGULAR**. Clique l'étoile dans le Plugin Manager pour le garder en favori.

L'interface utilise Microsoft Edge WebView2, déjà présent sur Windows 11 et sur la plupart des Windows 10. S'il manque, la fenêtre du plugin affiche un lien pour l'installer ; le son fonctionne sans.

Le plugin n'est pas signé : si Windows bloque le zip, clic droit dessus, **Propriétés**, coche **Débloquer**, puis décompresse à nouveau.

## macOS (11 ou plus récent, Apple Silicon et Intel)
1. Décompresse `SINGULAR-macOS.zip` et copie `SINGULAR.vst3` dans `/Library/Audio/Plug-Ins/VST3/`.
2. Le plugin n'est pas notarié par Apple. Dans Terminal : `sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/SINGULAR.vst3`
3. Dans FL Studio : **Options > Manage plugins > Find installed plugins**.

## Mettre à jour
Ferme FL Studio, télécharge de nouveau `SINGULAR-Setup.exe` avec le même lien et ouvre-le : il remplace l'ancienne version. Les projets et les presets personnels restent. À partir de la version 3, le plugin affiche *Update available* quand une nouvelle version existe ; rien n'est téléchargé sans clic.

Après le passage de la 2.1 à la 3, vérifie les clips d'automation posés sur *Unison* ou sur le choix d'une wavetable : ces deux réglages ont plus de choix qu'avant, donc un ancien clip n'y désigne plus la même valeur. Tous les autres sont inchangés.

**Sur Windows**, à partir de la 4.0.3 : *Update* télécharge la nouvelle version, la vérifie et l'installe. Accepte la demande d'autorisation de Windows, enregistre ton projet, ferme FL Studio et rouvre-le.

**Sur Mac**, à partir de la 3.2.1 : *Update* télécharge la nouvelle version, la vérifie et la met à la place de l'ancienne. macOS peut demander ton mot de passe. Enregistre ton projet, ferme FL Studio et rouvre-le : la nouvelle version est là. Rien à décompresser, rien à taper dans Terminal. La 3.2.1 elle-même s'installe à la main, une dernière fois.

## Utiliser le plugin
- **Départ** : l'instrument s'ouvre sur un son neutre (*Init*). Le bouton *INIT* y ramène à tout moment.
- **Automatiser** : clic droit sur un bouton pour le menu de FL Studio (*Create automation clip*, *Link to controller*). Autre chemin : bouge le bouton, puis **Tools > Last tweaked**.
- **Séquenceur** : onglet MODULATION, page *Sequencer* ; il suit le tempo et la lecture de FL Studio.
- **Onglet ATMOSPHERIC** : allume le moteur, choisis un des 8 caractères, puis règle *Mix* et *Intensity*. Il s'ajoute à n'importe quel son.
- **Wavetables** : le nom de la table, sur un oscillateur, ouvre la bibliothèque ; *Studio* sert à créer les tiennes.
- **Clavier** : une touche joue une seule note. Avec le bouton *Pattern* à côté du piano, une touche tenue joue le motif à sa hauteur ; *Notes* revient au jeu normal.
- **Play** dans la page *Sequencer* écoute le motif sans lancer FL Studio.
- **Onglet PSYCHEDELIC** : *Psychedelic Engine*, *Time & Volume* (dessine tes courbes, ou choisis un motif) et *Random Trigger* (la frise montre les prochains effets).
- **Sample en wavetable** : dépose un WAV, AIFF ou MP3 sur un oscillateur, ou clique *Sample*.
- **Moduler** : touche une source (LFO 1, Env 2...) puis tourne un bouton, ou glisse la source sur le bouton.
- **Fenêtre** : tire un coin pour l'agrandir, tout le rack suit. L'icône sous le menu, en haut à droite, réduit le bandeau.
- **Presets** : tes sons et favoris sont gardés pour tous tes projets. *Export* crée un fichier que la version web sait importer, et inversement.
- **Animation** : une note ouvre la bouche du crâne pendant trois secondes, les yeux se plissent et rougissent quand elle est tenue, les touches s'allument avec leurs notes, y compris celles du piano roll, et des vagues de lumière parcourent les branches du crâne. *Branch Colors* éteint seulement les couleurs, *Branch Animation* toute la lumière des branches ; la mâchoire continue. Réglages et arrêt dans le menu en haut à droite, *Animation*.
- **CPU** : dans MASTER, *Eco* désactive le suréchantillonnage des oscillateurs. Baisse *Voices* pour les nappes.
