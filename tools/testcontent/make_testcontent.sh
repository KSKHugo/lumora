#!/bin/zsh
# Erzeugt eigene PSP-Testinhalte (keine fremden Spiele) in tests/psp/:
#   ISO/LUMORA_TEST.iso, ISO/LUMORA_TEST2.cso  – PSP-Spiel-Abbilder mit PARAM.SFO, ICON0, PIC1
#   GAME/LMRTPS1/EBOOT.PBP                     – PS1-artiges EBOOT (CATEGORY=ME)
#   GAME/LMRTHB/EBOOT.PBP                      – Homebrew-EBOOT (CATEGORY=MG)
# Diese Inhalte lassen sich in Lumora auflisten, aber nicht wirklich spielen.
set -e
ROOT=${0:A:h:h:h}
OUT=$ROOT/tests/psp
TMP=$(mktemp -d)
EDGE="/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge"
PROFILE=${EDGE_PROFILE:-/tmp/lumora-edge-profile}
export PATH=$PATH:${PSPDEV:-$HOME/pspdev}/bin
q() { python3 -c 'import urllib.parse,sys;print(urllib.parse.quote(sys.argv[1]))' "$1"; }
art() { # titel c1 c2 zielordner
  local base="file://$ROOT/tools/testcontent/art.html?t=$(q "$1")&c1=$(q $2)&c2=$(q $3)"
  "$EDGE" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=1 --window-size=144,80 --virtual-time-budget=1500 --user-data-dir=$PROFILE --screenshot="$4/ICON0.PNG" "$base&kind=icon" >/dev/null 2>&1
  "$EDGE" --headless=new --disable-gpu --hide-scrollbars --force-device-scale-factor=1 --window-size=480,272 --virtual-time-budget=1500 --user-data-dir=$PROFILE --screenshot="$4/PIC1.PNG" "$base&kind=pic" >/dev/null 2>&1
}
rm -rf "$OUT"; mkdir -p "$OUT/ISO" "$OUT/GAME/LMRTPS1" "$OUT/GAME/LMRTHB"

# PSP-Abbild 1 (ISO)
mkdir -p $TMP/disc1/PSP_GAME/SYSDIR
art "Lumora Testspiel" "#1e3a8a" "#7c3aed" $TMP/disc1/PSP_GAME
mksfoex -s DISC_ID=LMRT00001 -s CATEGORY=UG -s DISC_VERSION=1.00 "Lumora Testspiel" $TMP/disc1/PSP_GAME/PARAM.SFO
print -n "LUMORA" > $TMP/disc1/PSP_GAME/SYSDIR/EBOOT.BIN
hdiutil makehybrid -quiet -iso -default-volume-name LUMORA_TEST -o "$OUT/ISO/LUMORA_TEST.iso" $TMP/disc1

# PSP-Abbild 2 (als CSO)
mkdir -p $TMP/disc2/PSP_GAME/SYSDIR
art "Wellenreiter Demo" "#0f766e" "#f472b6" $TMP/disc2/PSP_GAME
mksfoex -s DISC_ID=LMRT00002 -s CATEGORY=UG "Wellenreiter Demo" $TMP/disc2/PSP_GAME/PARAM.SFO
print -n "LUMORA" > $TMP/disc2/PSP_GAME/SYSDIR/EBOOT.BIN
hdiutil makehybrid -quiet -iso -default-volume-name LUMORA_TEST2 -o $TMP/disc2.iso $TMP/disc2
python3 -I "$ROOT/tools/testcontent/make_cso.py" $TMP/disc2.iso "$OUT/ISO/LUMORA_TEST2.cso"

# PS1-artiges EBOOT und Homebrew-EBOOT
for spec in "LMRTPS1|Lumora PS1-Test|ME|#7f1d1d|#f59e0b" "LMRTHB|Lumora Homebrew-Test|MG|#14532d|#38e1ff"; do
  IFS='|' read dir title cat c1 c2 <<< "$spec"
  mkdir -p $TMP/$dir
  art "$title" "$c1" "$c2" $TMP/$dir
  mksfoex -s CATEGORY=$cat -s DISC_ID=LMRT9000${#dir} "$title" $TMP/$dir/PARAM.SFO
  (cd $TMP/$dir && pack-pbp "$OUT/GAME/$dir/EBOOT.PBP" PARAM.SFO ICON0.PNG NULL NULL PIC1.PNG NULL NULL NULL >/dev/null)
done
rm -rf $TMP
find "$OUT" -type f | sed "s|$ROOT/||"
