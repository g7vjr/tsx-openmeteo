#!/bin/bash
# Install the built plugin into TheSkyX Professional Edition on this Mac.
# Quit TheSky first. Usage: scripts/install-macos.sh

set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
DYLIB="$ROOT/libOpenMeteo.dylib"
UI="$ROOT/OpenMeteo.ui"
LIST="$ROOT/weatherstationlist OpenMeteo.txt"
INSTALL_PATH_FILE="$HOME/Library/Application Support/Software Bisque/TheSkyX Professional Edition/TheSkyXInstallPath.txt"

if [[ ! -f "$DYLIB" ]]; then
    echo "Build the plugin first: scripts/build-macos.sh /path/to/x2-examples" >&2
    exit 1
fi
if [[ ! -f "$INSTALL_PATH_FILE" ]]; then
    echo "Could not find $INSTALL_PATH_FILE" >&2
    echo "Launch TheSkyX Professional once, then quit it and run this again." >&2
    exit 1
fi

THE_SKY=$(<"$INSTALL_PATH_FILE")
if [[ ! -d "$THE_SKY" ]]; then
    echo "TheSkyXInstallPath.txt points at a missing folder: $THE_SKY" >&2
    exit 1
fi

if [[ -d "$THE_SKY/PlugIns" ]]; then
    PLUGINS_DIR="$THE_SKY/PlugIns"
elif [[ -d "$THE_SKY/Resources/Common/PlugIns64" ]]; then
    PLUGINS_DIR="$THE_SKY/Resources/Common/PlugIns64"
else
    PLUGINS_DIR="$THE_SKY/Resources/Common/PlugIns"
fi

MISC="$THE_SKY/Resources/Common/Miscellaneous Files"
mkdir -p "$PLUGINS_DIR/WeatherStationPlugIns" "$MISC"

cp -f "$LIST" "$MISC/weatherstationlist OpenMeteo.txt"
cp -f "$DYLIB" "$PLUGINS_DIR/WeatherStationPlugIns/libOpenMeteo.dylib"
cp -f "$UI" "$PLUGINS_DIR/WeatherStationPlugIns/OpenMeteo.ui"

echo "Installed into $PLUGINS_DIR/WeatherStationPlugIns"
echo "Restart TheSkyX. In Telescope Setup, choose weather station Open-Meteo / Virtual Station and connect."
