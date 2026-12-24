# Compiler SINGULAR

Le plus simple : ne rien installer. GitHub compile Windows et macOS à chaque envoi (`.github/workflows/build.yml`). Pour ranger les fichiers d'une compilation réussie dans *Releases* sans recompiler : *Actions > release > Run workflow*, avec le numéro de la compilation et un nom comme `v1.0.0`. `git tag v1.0.0 && git push --tags` recompile puis fait la même chose.

## Sur ta machine
Il faut [Node.js 22](https://nodejs.org), [CMake 3.22+](https://cmake.org) et Git. JUCE 9.0.7 est téléchargé automatiquement (ou `-DJUCE_DIR=chemin`).

L'interface d'abord, sur tous les systèmes :
```
cd web && npm ci && npm run build:single && cd ..
```
**Windows**, avec Visual Studio 2022 (*Développement Desktop en C++*), dans PowerShell :
```
nuget install Microsoft.Web.WebView2 -Version 1.0.1901.177 -OutputDirectory packages
cmake -B build -S plugin -A x64 -DJUCE_WEBVIEW2_PACKAGE_LOCATION="$PWD/packages"
cmake --build build --config Release
```
**macOS**, avec Xcode :
```
cmake -B build -S plugin -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release -j8
```
Le résultat est dans `build/Singular_artefacts/Release/VST3/SINGULAR.vst3`.

## Tests
```
cmake -B build-core -S core -DCMAKE_BUILD_TYPE=Release && cmake --build build-core && ./build-core/singular_tests
build/singular_host_test_artefacts/Release/singular_host_test build/Singular_artefacts/Release/VST3/SINGULAR.vst3
cd web && npm run build && npx vite preview --port 4173 &  node web/tests/app.mjs http://127.0.0.1:4173/ phone
```

## Modifier le moteur ou les presets
- Après un changement dans `core/`, régénérer la version navigateur : activer [emsdk](https://emscripten.org/docs/getting_started/downloads.html) puis `bash wasm/build.sh`.
- Les presets d'usine s'écrivent dans `presets/src/*.py`, puis `cd presets/src && python3 build.py ../../build-core/singular_render`. Le script rend chaque preset, vérifie qu'il sonne et égalise les volumes.
