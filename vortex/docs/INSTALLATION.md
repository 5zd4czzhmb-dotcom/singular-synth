# Installer VORTEX dans FL Studio

Version 0.9 : 255 sons, Generate, Mutate, Lock et Revert, le moteur FM, les LFO et la matrice de modulation, les samples, le séquenceur de glitch, les notes longues découpées, le spectral, huit effets, les macros et tes propres presets. Garde une copie de tes projets importants avant de les utiliser avec une version d'essai.

## Windows (10 ou 11, 64 bits)
Le plus simple : ouvre `VORTEX-Setup.exe`, qui met le plugin au bon endroit, puis fais l'étape 3. À la main :
1. Ferme FL Studio et décompresse `VORTEX-Windows.zip`.
2. Copie le dossier `VORTEX.vst3` **entier** dans `C:\Program Files\Common Files\VST3\`.
3. Dans FL Studio : **Options > Manage plugins > Find installed plugins**.
4. Ajoute VORTEX depuis **Plugin database > Installed > Generators > VST3**.

Le plugin n'est pas signé. Si Windows bloque le zip : clic droit, **Propriétés**, **Débloquer**, puis décompresse à nouveau. L'interface utilise Microsoft Edge WebView2, déjà présent sur Windows 11 et la plupart des Windows 10 ; sinon la fenêtre du plugin donne le lien.

## macOS (11 ou plus récent, Apple Silicon et Intel)
1. Décompresse `VORTEX-macOS.zip` et copie `VORTEX.vst3` dans `/Library/Audio/Plug-Ins/VST3/`.
2. Le plugin n'est pas notarié par Apple. Dans Terminal : `sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/VORTEX.vst3`
3. Dans FL Studio : **Options > Manage plugins > Find installed plugins**.

## Mises à jour (à partir de la 0.11.1)
Quand une nouvelle version existe, une bande l'annonce dans le plugin. **Sur Mac**, *Mettre à jour* la télécharge, la vérifie et la met à la place de l'ancienne ; macOS peut demander ton mot de passe. Enregistre ton projet, ferme FL Studio et rouvre-le : la nouvelle version est là. **Sur Windows**, le bouton ouvre la page de téléchargement.

## À vérifier dans FL Studio
- Le plugin apparaît, s'ouvre, et joue depuis le piano roll.
- Clic droit sur un potard : *Create automation clip* et *Link to controller*.
- Un clip d'automation bouge le potard et s'entend.
- Projet enregistré, FL Studio fermé puis rouvert : le son et l'automation sont intacts.

- Page **Sample** : bouton **Load**, puis un fichier glissé depuis le navigateur de FL Studio.

## Tes sons
Ils sont dans `Documents/VORTEX/Sounds`, un fichier par son. Bouton **Folder** de la page Presets pour ouvrir ce dossier, **Import** pour en ajouter.

## Gestes
Forme d'onde : glisse pour sélectionner, molette (ou deux doigts) pour zoomer, double-clic pour ajouter un point de découpe, tire un trait pour le déplacer.

Potard : glisse vers le haut ou le bas, **Maj** pour la précision, double-clic pour la valeur de départ, clic sur la valeur pour l'écrire. Les points des enveloppes se tirent aussi. Coin de la fenêtre : taille.
