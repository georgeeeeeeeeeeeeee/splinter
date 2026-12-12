#!/bin/sh
# The states sheet (B12): the plug-in in each state at 2x, cut and laid out by design/splinter_states.py, rendered to
# wiki/mockups/splinter-states@2x.png. Look at it against B1-B9 (no automatic pass: it is for George's eye).
set -e
cd "$(dirname "$0")/.."
P=build/tools/presets/FaultPresets_artefacts/Release/FaultPresets
mkdir -p build/states
for st in "busy 5" "micro 5" "freeze 5" "armed 4.5" "playing 5.75" "fast 4" "shared 5"; do
  set -- $st
  "$P" --snapshot "build/states/$1.png" --in build/fixtures/drums.wav --seconds "$2" --state "$1" --2x > /dev/null
done
python3 design/splinter_states.py build/states design/states
"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=2 \
  --window-size=1664,1560 --screenshot="$PWD/wiki/mockups/splinter-states@2x.png" "file://$PWD/design/states.html" > /dev/null 2>&1
echo "wrote wiki/mockups/splinter-states@2x.png"
