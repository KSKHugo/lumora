#!/bin/zsh
# Installiert das fertige Paket (build/dist) samt eigenen Testinhalten auf den
# PPSSPP-Memory-Stick und startet den Lumora-Startbildschirm.
#   tools/install-ppsspp.sh [--no-run] [--reset]
set -e
ROOT=${0:A:h:h}
MS=${PPSSPP_MEMSTICK:-$HOME/.config/ppsspp}
RUN=1
for a in "$@"; do
  [[ $a == --no-run ]] && RUN=0
  [[ $a == --reset ]] && rm -f "$MS/LUMORA/launcher.state" "$MS/LUMORA/history.txt"
done

mkdir -p "$MS/PSP/GAME" "$MS/ISO" "$MS/LUMORA/ROMS"
rm -rf "$MS/PSP/GAME/LUMORA"
cp -R "$ROOT/build/dist/PSP/GAME/LUMORA" "$MS/PSP/GAME/"

# eigene Test-ROMs
python3 -I "$ROOT/tools/testroms/make_testroms.py" >/dev/null
for spec in GBA:lumora-test.gba GB:lumora-test.gbc NES:lumora-test.nes SMS:lumora-test.sms; do
  mkdir -p "$MS/LUMORA/ROMS/${spec%%:*}"
  cp "$ROOT/tests/roms/${spec#*:}" "$MS/LUMORA/ROMS/${spec%%:*}/"
done
# eigene PSP-Testinhalte
[[ -d "$ROOT/tests/psp" ]] || "$ROOT/tools/testcontent/make_testcontent.sh" >/dev/null
cp "$ROOT"/tests/psp/ISO/* "$MS/ISO/"
cp -R "$ROOT"/tests/psp/GAME/* "$MS/PSP/GAME/"
rm -f "$MS/LUMORA/autostart.txt"

print "Installiert nach $MS"
if (( RUN )); then exec /Applications/PPSSPPSDL.app/Contents/MacOS/PPSSPPSDL "$MS/PSP/GAME/LUMORA/EBOOT.PBP"; fi
