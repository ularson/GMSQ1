#!/usr/bin/env bash
# Clean build of GMSQ1 on macOS / Linux.
#   ./build.sh            Release build
#   CONFIG=Debug ./build.sh
set -euo pipefail
cd "$(dirname "$0")"

CONFIG="${CONFIG:-Release}"

echo "Removing the old build folder..."
rm -rf build

ARGS=(-B build -DCMAKE_BUILD_TYPE="$CONFIG")
if [[ "$(uname)" == "Darwin" ]]; then
    # one build that runs on Apple Silicon and Intel Macs
    ARGS+=(-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=10.13)
fi

cmake "${ARGS[@]}"
cmake --build build --config "$CONFIG" --parallel

echo
echo "Done. Plug-ins and app are in build/GMSQ1_artefacts/$CONFIG/"
