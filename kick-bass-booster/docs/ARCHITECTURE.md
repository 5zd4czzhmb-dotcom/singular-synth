# Architecture

```
hôte (FL Studio) ──> plugin/Processor ──> core/Engine ──> Kick, Bass, Groove
                          │ messages             ▲
                     plugin/Editor ── page web   │ même moteur en WebAssembly
                                      web/app.js ┘ (navigateur, iPhone)
```

## Moteur (`core/`)
- `Params` : la table des 44 paramètres (identifiant texte, limites, courbe, valeur de départ) et les 6 sons de départ. **Un identifiant publié ne change jamais.** Les choix dont la liste grandira (`b_wave`, `g_groove`) ne sont pas automatisables.
- `Kick` : sinus dont la hauteur tombe, clic, punch. Le grave propre contourne la distorsion avec la même onde : les deux ne se combattent pas.
- `Bass` : oscillateur anti-repliement, sub, FM, filtre en échelle avec sa saturation, enveloppes de volume, filtre et hauteur.
- `Groove` : motifs fixes d'un temps (phase 1) calculés depuis la position de l'hôte, à l'échantillon près. Triplet est une vraie division par trois.
- `Engine` : voix, suréchantillonnage x4, partage du grave, limiteur.
- Après `prepare()`, le moteur n'alloue rien, ne verrouille rien et ne touche à aucun fichier. Un test compte les allocations.

## Partage du grave
Sous **Crossover**, la basse s'efface pendant que le kick sonne, et **Booster** relève le grave de l'ensemble (jusqu'à 6 dB, en douceur). **Phase** tourne la phase du grave de la basse, de 0 à 180° à 50 Hz.

## MIDI
Les notes à partir de 60 (C5 dans FL Studio) jouent le kick, celles en dessous la basse. Une note de basse tenue prend la place de la basse du groove. Latence déclarée : 100 échantillons à 48 kHz.

## État sauvegardé
JSON, valeurs en unités réelles rangées par identifiant (`"format": "kick-bass-booster"`). Une valeur absente prend celle de départ, une valeur inconnue est ignorée : les anciens projets restent lisibles.

## Interface
Une page web autonome embarquée dans le VST3 (WebView2 sous Windows, WKWebView sous macOS). La version navigateur est la même page avec le moteur en WebAssembly. Les courbes affichées sont calculées par les vraies voix (`previewKick`, `previewBass`). Une page n'est montrée que lorsque ses commandes agissent sur le son.
