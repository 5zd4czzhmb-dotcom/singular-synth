# Mettre le site à jour

Le site est un dossier de fichiers statiques : `web/dist` après `cd web && npm ci && npm run build`. Il lui faut seulement HTTPS (obligatoire pour l'audio et l'installation sur l'écran d'accueil).

- **GitHub Pages** (dépôt public) : *Settings > Pages > Source : GitHub Actions*, puis *Settings > Secrets and variables > Actions > Variables* : créer `PUBLISH_SITE` avec la valeur `true`. Ensuite, chaque envoi sur `main` met le site à jour (`.github/workflows/site.yml`).
- **Netlify** (dépôt privé possible) : *Add new site > Import an existing project*, choisir ce dépôt. `netlify.toml` contient les réglages.
- **Autre hébergeur** : copier le contenu de `web/dist`.

Les utilisateurs reçoivent la nouvelle version au chargement suivant. Leurs presets et favoris sont dans leur navigateur et ne sont pas touchés.

**Sur iPhone** : ouvrir l'adresse dans Safari, *Partager > Sur l'écran d'accueil*. L'application marche ensuite hors connexion.
