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

## Utiliser le plugin
- **Automatiser** : bouge un bouton, puis dans FL Studio **Tools > Last tweaked > Create automation clip**.
- **Bassline** : onglet BASSLINE, active le séquenceur ; il suit le tempo et la lecture de FL Studio.
- **Clavier** : une touche joue une seule note. Avec le bouton *Pattern* à côté du piano, une touche tenue joue le motif à sa hauteur ; *Notes* revient au jeu normal.
- **Play** dans l'onglet BASSLINE écoute le motif sans lancer FL Studio.
- **Onglet PSYCHEDELIC** : *Psychedelic Engine*, *Time & Volume* (dessine tes courbes, ou choisis un motif) et *Random Trigger* (la frise montre les prochains effets).
- **Sample en wavetable** : dépose un WAV, AIFF ou MP3 sur un oscillateur, ou clique *Sample*.
- **Moduler** : touche une source (LFO 1, Env 2...) puis tourne un bouton, ou glisse la source sur le bouton.
- **Fenêtre** : tire un coin pour l'agrandir, tout le rack suit. L'icône sous le menu, en haut à droite, réduit le bandeau.
- **Presets** : tes sons et favoris sont gardés pour tous tes projets. *Export* crée un fichier que la version web sait importer, et inversement.
- **CPU** : dans MASTER, *Eco* désactive le suréchantillonnage des oscillateurs. Baisse *Voices* pour les nappes.
