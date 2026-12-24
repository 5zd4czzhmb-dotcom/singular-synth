#!/usr/bin/env bash
# Compiles the C++ engine to WebAssembly (needs an activated emsdk). Output: web/src/engine/singular.wasm
set -euo pipefail
cd "$(dirname "$0")/.."
em++ -std=c++20 -O3 -ffast-math -fno-finite-math-only -msimd128 -fno-exceptions -fno-rtti -Icore/include wasm/bridge.cpp core/src/*.cpp \
  --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=67108864 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576 -sFILESYSTEM=0 -sASSERTIONS=0 \
  -sEXPORTED_FUNCTIONS=_malloc -o web/src/engine/singular.wasm
ls -l web/src/engine/singular.wasm
