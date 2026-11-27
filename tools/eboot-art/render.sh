#!/bin/zsh
# Erzeugt ICON0.PNG (144×80) und PIC1.PNG (480×272) je System über Microsoft Edge (headless).
set -e
ROOT=${0:A:h:h:h}
EDGE="/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge"
PROFILE=${EDGE_PROFILE:-/tmp/lumora-edge-profile}
q() { python3 -c 'import urllib.parse,sys;print(urllib.parse.quote(sys.argv[1]))' "$1"; }
render() { # SYS LOGO MODE C1 C2 LABEL
  local sys=$1 logo=$2 mode=$3 c1=$4 c2=$5 label=$6
  mkdir -p "$ROOT/assets/eboot/$sys"
  local logo_arg=""; [ -n "$logo" ] && logo_arg="../../assets/third-party/systems/$logo"
  local base="file://$ROOT/tools/eboot-art/render.html?logo=$(q "$logo_arg")&mode=$mode&c1=$(q $c1)&c2=$(q $c2)&label=$(q "$label")"
  "$EDGE" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=1 --window-size=144,80 --virtual-time-budget=3000 --user-data-dir=$PROFILE --allow-file-access-from-files --screenshot="$ROOT/assets/eboot/$sys/ICON0.PNG" "$base&kind=icon" >/dev/null 2>&1
  "$EDGE" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=1 --window-size=480,272 --virtual-time-budget=3000 --user-data-dir=$PROFILE --allow-file-access-from-files --screenshot="$ROOT/assets/eboot/$sys/PIC1.PNG" "$base&kind=pic" >/dev/null 2>&1
}
render GBA  gba.svg        color "#3a1f9e" "#1a0f52" ""
render GB   gbc.svg        ""    "#0f8a7e" "#073d3a" ""
render NES  nes.svg        chip  "#b3141b" "#4a070b" ""
render SNES snes.svg       ""    "#5a5f8c" "#262842" ""
render SEGA megadrive.svg  color "#3b0a0a" "#1d1d1d" ""
render NGP  ngpc.svg       ""    "#2a0f63" "#0d0430" ""
render PCE  ""             ""    "#7a1d22" "#2b0709" "PC Engine"
render WS   wonderswan.svg ""    "#2f5d8a" "#0e2236" ""
render LYNX ""             ""    "#5a3a12" "#1c1105" "Atari Lynx"
