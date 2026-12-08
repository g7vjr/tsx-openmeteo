#!/bin/bash
# Build libOpenMeteo.dylib against a local copy of Software Bisque's X2 examples.
# Usage: scripts/build-macos.sh /path/to/x2-examples

set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "Usage: scripts/build-macos.sh /path/to/x2-examples" >&2
    exit 1
fi

X2=$(cd "$1" && pwd)
HEADER="$X2/licensedinterfaces/weatherstationdatainterface.h"
if [[ ! -f "$HEADER" ]]; then
    echo "Could not find $HEADER" >&2
    echo "Download X2 Examples from bisque.com (free account, Other Downloads) and unzip them." >&2
    exit 1
fi

ROOT=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$X2/weatherplugins"
DEST="$X2/weatherplugins/OpenMeteo"

# Clang realpaths the source file, so a symlink to this project does not
# make ../../licensedinterfaces resolve. The sources have to sit in the
# examples tree for real. Bisque's headers then include
# ../../licensedinterfaces a second time, which lands next to the examples
# folder rather than inside it.
if [[ -L "$DEST" ]]; then
    rm "$DEST"
fi
mkdir -p "$DEST"
cp -f \
    "$ROOT/Makefile" \
    "$ROOT/main.cpp" \
    "$ROOT/main.h" \
    "$ROOT/x2weatherstation.cpp" \
    "$ROOT/x2weatherstation.h" \
    "$ROOT/openmeteo.cpp" \
    "$ROOT/openmeteo.h" \
    "$ROOT/openmeteo_fetch.h" \
    "$ROOT/openmeteo_fetch_mac.mm" \
    "$ROOT/OpenMeteo.ui" \
    "$DEST/"

PARENT=$(dirname "$X2")
LINK="$PARENT/licensedinterfaces"
if [[ -L "$LINK" ]]; then
    ln -sfn "$X2/licensedinterfaces" "$LINK"
elif [[ ! -e "$LINK" ]]; then
    ln -sfn "$X2/licensedinterfaces" "$LINK"
elif [[ ! -f "$LINK/weatherstationdatainterface.h" ]]; then
    echo "Need $LINK to be the X2 licensedinterfaces directory." >&2
    echo "A different folder is already there, so the Bisque headers cannot be included." >&2
    exit 1
fi

make -C "$DEST" plugin
cp -f "$DEST/libOpenMeteo.dylib" "$ROOT/libOpenMeteo.dylib"
echo "Built $ROOT/libOpenMeteo.dylib"
