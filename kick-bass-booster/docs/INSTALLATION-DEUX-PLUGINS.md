# Installer KICK BOOSTER et BASS BOOSTER dans FL Studio

Deux plugins séparés : KICK BOOSTER ne fait que le kick (et la batterie des fills), BASS BOOSTER ne fait que la basse. Ils s'installent l'un à côté de l'autre, et à côté de KICK BASS BOOSTER, qui reste nécessaire pour ouvrir les projets faits avec lui.

Version d'essai : garde une copie de tes projets importants avant de les utiliser.

## macOS (11 ou plus récent, Apple Silicon et Intel)
1. Décompresse `KICK-BOOSTER-macOS.zip` et `BASS-BOOSTER-macOS.zip`, puis copie `KICK BOOSTER.vst3` et `BASS BOOSTER.vst3` dans `/Library/Audio/Plug-Ins/VST3/`.
2. Les plugins ne sont pas notariés par Apple. Dans Terminal :
   `sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/KICK BOOSTER.vst3" "/Library/Audio/Plug-Ins/VST3/BASS BOOSTER.vst3"`
3. Dans FL Studio : **Options > Manage plugins > Find installed plugins**.

## Windows (10 ou 11, 64 bits)
1. Ouvre `KICK-BOOSTER-Setup.exe`, puis `BASS-BOOSTER-Setup.exe`, et accepte la demande de Windows. Si « Windows a protégé votre ordinateur » s'affiche, choisis **Informations complémentaires**, puis **Exécuter quand même**.
2. Dans FL Studio : **Options > Manage plugins > Find installed plugins**.

**Mises à jour** : une bande annonce la nouvelle version dans chaque plugin. **Update** la télécharge, la vérifie et l'installe. Enregistre ton projet, ferme FL Studio et rouvre-le.

## Jouer
- Mets chaque plugin sur sa piste et lance la lecture : les deux suivent le tempo de FL Studio. **Off** dans le séquenceur pour tout jouer depuis le piano roll.
- KICK BOOSTER : toutes les touches jouent le kick, **C5** à sa propre hauteur. BASS BOOSTER : toutes les touches jouent la basse.
- **Key** dans chaque plugin règle la note : mets la même des deux côtés.
- Tes presets enregistrés dans KICK BASS BOOSTER sont copiés à la première ouverture ; les originaux restent en place.
