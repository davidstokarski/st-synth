#!/bin/zsh
# shot.sh <out dir> <png dir> <ids...>: renders the mockups at 2x with headless Chrome
O="$1"; D="$2"; shift 2; mkdir -p "$D"
for n in "$@"; do "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" --headless=new --disable-gpu --hide-scrollbars --allow-file-access-from-files --user-data-dir="$O/.c-$n" --force-device-scale-factor=2 --window-size=1280,800 --virtual-time-budget=4000 --screenshot="$D/$n.png" "file://$O/$n.html" >/dev/null 2>&1 & done; wait
