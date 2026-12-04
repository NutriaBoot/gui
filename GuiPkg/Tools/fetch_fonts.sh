#!/bin/sh
# Download the Japanese fonts used to generate GuiPkg / SetupPkg glyphs
# (build-preparation only; the generated C files are checked in).
#   BIZ UDPGothic (proportional, GUI) and BIZ UDGothic (fixed, TUI console),
#   Morisawa, SIL Open Font License 1.1 (see GuiPkg/Fonts/LICENSE-BIZUDGothic.txt).
# Usage: fetch_fonts.sh [DIR]   (default ~/.cache/edk2-ui-fonts)
set -eu
DIR=${1:-$HOME/.cache/edk2-ui-fonts}
BASE=https://raw.githubusercontent.com/google/fonts/main/ofl
mkdir -p "$DIR"
fetch() {
  f="$DIR/$(basename "$1")"
  [ -f "$f" ] || curl -fsSL -o "$f" "$BASE/$1"
  echo "$2  $f" | sha256sum -c -
}
fetch bizudpgothic/BIZUDPGothic-Regular.ttf 258d7156c165f2ff774b6efee637c22c3b950de0d8a10e501137061bc8085d01
fetch bizudgothic/BIZUDGothic-Regular.ttf 709fcd41e3209fb765da750472f55ccdf925653e9fa7e1eb007cb65c8f749c75
