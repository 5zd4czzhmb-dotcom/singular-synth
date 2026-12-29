# Installer KICK BASS BOOSTER dans FL Studio

Version d'essai : garde une copie de tes projets importants avant de l'utiliser.

## Windows (10 ou 11, 64 bits)
1. Ouvre `KICK-BASS-BOOSTER-Setup.exe` et accepte la demande de Windows. Le plugin n'est pas signé : si « Windows a protégé votre ordinateur » s'affiche, choisis **Informations complémentaires**, puis **Exécuter quand même**.
2. Dans FL Studio : **Options > Manage plugins > Find installed plugins**, puis **Plugin database > Installed > Generators > VST3**.

**Mises à jour** : quand une nouvelle version existe, une bande l'annonce dans le plugin. **Update** la télécharge et la vérifie, Windows demande ton accord, puis elle se charge à la prochaine ouverture de FL Studio. Ni site à visiter, ni recherche de plugins à refaire.

À la main : copie le dossier `KICK BASS BOOSTER.vst3` **entier** du zip dans `C:\Program Files\Common Files\VST3\`. L'interface utilise Microsoft Edge WebView2, déjà présent sur Windows 11 et la plupart des Windows 10.

## macOS (11 ou plus récent, Apple Silicon et Intel)
1. Décompresse `KICK-BASS-BOOSTER-macOS.zip` et copie `KICK BASS BOOSTER.vst3` dans `/Library/Audio/Plug-Ins/VST3/`.
2. Le plugin n'est pas notarié par Apple. Dans Terminal : `sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/KICK BASS BOOSTER.vst3"`
3. Dans FL Studio : **Options > Manage plugins > Find installed plugins**.

**Mises à jour** (à partir de la 0.12.0) : une bande annonce la nouvelle version dans le plugin. **Update** la télécharge, la vérifie et la met à la place de l'ancienne ; macOS peut demander ton mot de passe. Enregistre ton projet, ferme FL Studio et rouvre-le : la nouvelle version est là. Rien à décompresser, rien à taper dans Terminal.

## Jouer
- Lance la lecture dans FL Studio : le kick et la basse suivent le tempo. Groove **Off** pour tout jouer depuis le piano roll.
- Piano roll : à partir de **C5**, le kick ; en dessous, la basse.
- Potard : glisse vers le haut ou le bas, **Maj** pour la précision, double-clic pour la valeur de départ.

- Pages **Kick** et **Bass** (type **Sample**) : bouton **Import**, ou glisse un fichier sur la page.

## À vérifier dans FL Studio
- Le plugin apparaît, s'ouvre et joue.
- Un clip d'automation bouge un potard et s'entend.
- Projet enregistré, FL Studio fermé puis rouvert : le son et l'automation sont intacts.
