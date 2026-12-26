# Compiler VORTEX

GitHub compile Windows et macOS à chaque envoi sur la branche `vortex` (`.github/workflows/vortex.yml`) ; les zips sont dans *Actions*, section *Artifacts*.

Sur une machine avec CMake 3.22+, un compilateur C++20 et Python 3, depuis `vortex/` :
```
cmake -B build/core -S core -DCMAKE_BUILD_TYPE=Release && cmake --build build/core && build/core/vortex_tests && build/core/vortex_create_tests
mkdir -p build/web && build/core/vortex_table > build/web/table.json && python3 web/build.py build/web build/web/table.json
cmake -B build/plugin -S plugin -DCMAKE_BUILD_TYPE=Release -DVORTEX_UI=$PWD/build/web/plugin.html && cmake --build build/plugin --config Release
```
JUCE 9.0.7 est téléchargé tout seul. Sous Windows, ajoute `-DJUCE_WEBVIEW2_PACKAGE_LOCATION=<dossier>` après `nuget install Microsoft.Web.WebView2 -Version 1.0.1901.177 -OutputDirectory <dossier>`.
Version web : active emsdk puis `bash wasm/build.sh build/web` avant `build.py`, qui produit alors aussi `index.html`.

**Licence.** JUCE est sous AGPLv3 ou licence JUCE. Distribuer VORTEX demande soit de publier son code sous AGPLv3, soit d'accepter la licence JUCE adaptée (https://juce.com/get-juce).
