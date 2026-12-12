#!/bin/sh
# The Graphite match (wiki/redesign-brief.md section 8): render design/target.html at 2x, snapshot the build in the
# target's state at 2x, and compare them region by region (lever-design's compare.py). Shift 0,0 everywhere except the
# well's live parts (waveform, readout, tape strip) is the pass.
set -e
cd "$(dirname "$0")/.."
python3 design/splinter_build.py design/local.json design/target.html
design/render.sh target.html "$PWD/wiki/mockups/splinter-graphite@2x.png"
build/tools/presets/FaultPresets_artefacts/Release/FaultPresets --snapshot wiki/mockups/splinter-build@2x.png --in build/fixtures/drums.wav --seconds 5 --target --2x
python3 third_party/lever-design/tools/compare.py wiki/mockups/splinter-graphite@2x.png wiki/mockups/splinter-build@2x.png --regions checks/regions.json --out build/compare-target.png
