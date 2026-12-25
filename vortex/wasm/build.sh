#!/usr/bin/env bash
# Compiles the C++ engine to WebAssembly (needs an activated emsdk). Usage: build.sh <output folder>
set -euo pipefail
out=$(realpath -m "${1:-build/web}"); cd "$(dirname "$0")/.."; mkdir -p "$out"
em++ -std=c++20 -O3 -fno-math-errno -fno-trapping-math -msimd128 -fno-exceptions -fno-rtti -Icore/include wasm/bridge.cpp core/src/*.cpp \
  --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=33554432 -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=536870912 -sSTACK_SIZE=1048576 -sFILESYSTEM=0 -sASSERTIONS=0 -o "$out/vortex.wasm"
ls -l "$out/vortex.wasm"
