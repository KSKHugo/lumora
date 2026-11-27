#!/bin/zsh
# Startet eine Lumora-EBOOT in PPSSPP (macOS) mit den eigenen Test-ROMs.
#   tools/run-ppsspp.sh GBA            → ROM-Auswahl
#   tools/run-ppsspp.sh GBA autostart  → Test-ROM direkt starten
#   tools/run-ppsspp.sh GB selftest    → Pause-Menü, Speichern, Laden automatisch prüfen
set -e
SYS=${1:-GBA}
MODE=${2:-}
ROOT=${0:A:h:h}
MS=${PPSSPP_MEMSTICK:-$HOME/.config/ppsspp}
EXT=$([ "$SYS" = GB ] && echo gbc || echo gba)

python3 -I "$ROOT/tools/testroms/make_testroms.py" >/dev/null
mkdir -p "$MS/LUMORA/ROMS/$SYS"
cp "$ROOT/tests/roms/lumora-test.$EXT" "$MS/LUMORA/ROMS/$SYS/"
rm -f "$MS/LUMORA/autostart.txt"
case "$MODE" in
  autostart) print "ms0:/LUMORA/ROMS/$SYS/lumora-test.$EXT" > "$MS/LUMORA/autostart.txt" ;;
  selftest)  print "ms0:/LUMORA/ROMS/$SYS/lumora-test.$EXT\nselftest" > "$MS/LUMORA/autostart.txt" ;;
esac
exec /Applications/PPSSPPSDL.app/Contents/MacOS/PPSSPPSDL "$ROOT/build/LUMORA_$SYS/EBOOT.PBP"
