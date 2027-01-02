# Compilation

Il faut CMake 3.22, un compilateur C++20 (Visual Studio 2022, Xcode), Python 3 et emsdk 7.0.5 pour la version navigateur. Depuis ce dossier :

```bash
# moteur et tests
cmake -B build/core -S core -DCMAKE_BUILD_TYPE=Release && cmake --build build/core -j4 && build/core/kbb_tests
# interface (sans emsdk, sauter la première ligne : seule plugin.html est faite)
bash wasm/build.sh build/web && build/core/kbb_render --table > build/web/table.json
python3 web/build.py build/web build/web/table.json
# plugin (JUCE 9.0.7 est téléchargé si JUCE_DIR est vide)
cmake -B build/plugin -S plugin -DCMAKE_BUILD_TYPE=Release -DKBB_UI=$PWD/build/web/plugin.html
cmake --build build/plugin --config Release --target KickBassBooster_VST3 kbb_host_test kbb_store_test
```

Sous Windows, ajouter `-DJUCE_WEBVIEW2_PACKAGE_LOCATION=<dossier>` avec le paquet NuGet Microsoft.Web.WebView2. La recette exacte est dans `.github/workflows/kick-bass-booster.yml`, qui compile et teste chaque envoi sur la branche `kick-bass-booster`.

`build/core/kbb_render <dossier>` écrit les sons de départ en WAV.

## KICK BOOSTER et BASS BOOSTER
```bash
mkdir -p build/kick && cp build/web/kbb.wasm build/kick/ && python3 web/build.py build/kick build/web/table.json kick
cmake -B build/plugin-kick -S plugin -DCMAKE_BUILD_TYPE=Release -DKBB_PART=kick -DKBB_UI=$PWD/build/kick/plugin.html
```
De même avec `bass`. Recette exacte : `.github/workflows/kick-and-bass-boosters.yml`.
