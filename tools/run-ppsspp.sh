#!/bin/zsh
# Startet eine Lumora-EBOOT in PPSSPP (macOS) mit den eigenen Test-ROMs.
#   tools/run-ppsspp.sh <SYSTEM> [autostart|selftest]
#   SYSTEM: GBA GB NES SNES SEGA NGP PCE WS LYNX (Ordner unter build/LUMORA_…)
#   Test-ROMs gibt es für GBA, GB, NES, SNES und SEGA (Master System).
set -e
SYS=${1:-GBA}
MODE=${2:-}
ROOT=${0:A:h:h}
MS=${PPSSPP_MEMSTICK:-$HOME/.config/ppsspp}

typeset -A ROM=( GBA "GBA lumora-test.gba" GB "GB lumora-test.gbc" NES "NES lumora-test.nes" SEGA "SMS lumora-test.sms" SNES "SNES lumora-test.sfc" )
python3 -I "$ROOT/tools/testroms/make_testroms.py" >/dev/null
rm -f "$MS/LUMORA/autostart.txt"
if [[ -n ${ROM[$SYS]} ]]; then
  set -- ${=ROM[$SYS]}
  mkdir -p "$MS/LUMORA/ROMS/$1"
  cp "$ROOT/tests/roms/$2" "$MS/LUMORA/ROMS/$1/"
  case "$MODE" in
    autostart) print "ms0:/LUMORA/ROMS/$1/$2" > "$MS/LUMORA/autostart.txt" ;;
    selftest)  print "ms0:/LUMORA/ROMS/$1/$2\nselftest" > "$MS/LUMORA/autostart.txt" ;;
  esac
fi
# PPSSPP bildet Pfade mit /PSP/GAME/ auf den eigenen Memory Stick ab und würde sonst
# eine alte Kopie dort starten. Deshalb den aktuellen Build erst dorthin kopieren.
mkdir -p "$MS/PSP/GAME/LUMORA"
rsync -a "$ROOT/build/dist/PSP/GAME/LUMORA/" "$MS/PSP/GAME/LUMORA/"
exec /Applications/PPSSPPSDL.app/Contents/MacOS/PPSSPPSDL "$MS/PSP/GAME/LUMORA/CORES/$SYS/EBOOT.PBP"
