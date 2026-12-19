#!/bin/zsh
set -eu
cd "${0:A:h}"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DGENOMA_TEST_PLUGIN=ON
cmake --build build --target Genoma TestGain_VST3 --parallel 5
ctest --test-dir build --output-on-failure
ditto build/Genoma_artefacts/Release/Genoma.app Genoma.app
codesign --force --sign - Genoma.app
codesign --verify --strict Genoma.app
