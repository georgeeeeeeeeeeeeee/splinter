#!/bin/sh
# Render a design page at 2x (2560 x 1640): render.sh page.html out.png
cd "$(dirname "$0")"
"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless=new --disable-gpu --hide-scrollbars \
  --force-device-scale-factor=2 --window-size=1280,820 --screenshot="$2" "file://$PWD/$1" >/dev/null 2>&1
