# Installer KICK BASS BOOSTER dans FL Studio

Version 0.2, version d'essai : garde une copie de tes projets importants avant de l'utiliser.

## Windows (10 ou 11, 64 bits)
1. Ferme FL Studio et décompresse `KICK-BASS-BOOSTER-Windows.zip`.
2. Copie le dossier `KICK BASS BOOSTER.vst3` **entier** dans `C:\Program Files\Common Files\VST3\`.
3. Dans FL Studio : **Options > Manage plugins > Find installed plugins**.
4. Ajoute-le depuis **Plugin database > Installed > Generators > VST3**.

Le plugin n'est pas signé. Si Windows bloque le zip : clic droit, **Propriétés**, **Débloquer**, puis décompresse à nouveau. L'interface utilise Microsoft Edge WebView2, déjà présent sur Windows 11 et la plupart des Windows 10.

## macOS (11 ou plus récent, Apple Silicon et Intel)
1. Décompresse `KICK-BASS-BOOSTER-macOS.zip` et copie `KICK BASS BOOSTER.vst3` dans `/Library/Audio/Plug-Ins/VST3/`.
2. Le plugin n'est pas notarié par Apple. Dans Terminal : `sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/KICK BASS BOOSTER.vst3"`
3. Dans FL Studio : **Options > Manage plugins > Find installed plugins**.

## Jouer
- Lance la lecture dans FL Studio : le kick et la basse suivent le tempo. Groove **Off** pour tout jouer depuis le piano roll.
- Piano roll : à partir de **C5**, le kick ; en dessous, la basse.
- Potard : glisse vers le haut ou le bas, **Maj** pour la précision, double-clic pour la valeur de départ.

- Pages **Kick** et **Bass** (type **Sample**) : bouton **Import**, ou glisse un fichier sur la page.

## À vérifier dans FL Studio
- Le plugin apparaît, s'ouvre et joue.
- Un clip d'automation bouge un potard et s'entend.
- Projet enregistré, FL Studio fermé puis rouvert : le son et l'automation sont intacts.
