#!/bin/zsh
# Baut das Lumora-Release:
#   build/release/lumora-<version>-psp.zip      – fertiges Paket für PSP + Lumora Sync
#   build/release/lumora-<version>-source.tar.gz – vollständiger Quellcode inkl. aller Kerne
#   build/release/SHA256SUMS.txt
# Aufruf: tools/release/make_release.sh
set -e
setopt null_glob
ROOT=${0:A:h:h:h}
cd $ROOT
export PSPDEV=${PSPDEV:-$HOME/pspdev}
export PATH=$PATH:$PSPDEV/bin

mkdir -p $ROOT/build
VER=$(sed -n 's/^project(lumora VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[[ -n $VER ]] || { echo "Version nicht gefunden" >&2; exit 1; }
OUT=$ROOT/build/release
STAGE=$OUT/Lumora-$VER
SYSTEMS=(GBA GB NES SNES MD SMS GG NGP PCE WS LYNX)
print "== Lumora $VER"

# ---------------------------------------------------------------- 1. Bauen
psp-cmake -B build -S . -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build -j8 >$OUT.build.log 2>&1 || { echo "Build fehlgeschlagen, siehe $OUT.build.log" >&2; exit 1; }
for c in "" /CORES/{GBA,GB,NES,SNES,SEGA,NGP,PCE,WS,LYNX}; do
  [[ -f build/dist/PSP/GAME/LUMORA$c/EBOOT.PBP ]] || { echo "Fehlt: LUMORA$c/EBOOT.PBP" >&2; exit 1; }
done

rm -rf $STAGE $OUT/lumora-$VER-*.zip $OUT/lumora-$VER-*.tar.gz
mkdir -p $STAGE

# ---------------------------------------------------------------- 2. PSP-Teil
mkdir -p $STAGE/PSP/GAME
cp -R build/dist/PSP/GAME/LUMORA $STAGE/PSP/GAME/
for s in $SYSTEMS; do mkdir -p $STAGE/LUMORA/ROMS/$s; done
mkdir -p $STAGE/LUMORA/BIOS $STAGE/ISO

# ---------------------------------------------------------------- 3. Lumora Sync
SYNC="$STAGE/Lumora Sync"
mkdir -p "$SYNC/assets/third-party"
cp tools/lumora-sync/lumora_sync.py tools/lumora-sync/lumora_sync_gui.py "tools/lumora-sync/Lumora Sync.bat" "$SYNC/"
# Mac: signierte, notarisierte App statt .command-Skript (das macOS nach dem Download blockiert)
tools/lumora-sync/macos/build_app.sh "$SYNC" $VER
cp -R tools/lumora-sync/web "$SYNC/"
cp -R assets/brand assets/consoles "$SYNC/assets/"
cp -R assets/third-party/systems assets/third-party/sony "$SYNC/assets/third-party/"

# ---------------------------------------------------------------- 4. Anleitung & Lizenzen
# Anleitung in fünf Sprachen (de, en, es, fr, ja – alle UTF-8)
READMES=(LIESMICH.txt README.txt LEEME.txt LISEZMOI.txt README-JA.txt)
for f in $READMES; do
  [[ -f tools/release/$f ]] || { echo "Fehlt: tools/release/$f" >&2; exit 1; }
  sed "s/@VERSION@/$VER/g" tools/release/$f > $STAGE/$f
done
L=$STAGE/LIZENZEN
mkdir -p $L
cp LICENSE $L/Lumora-MIT.txt
cp assets/LICENSE.md $L/Lumora-Grafiken-CC-BY-SA-4.0.md
cp assets/fonts/OFL.txt $L/Schriften-Inter-NotoSansJP-OFL.txt
cp assets/third-party/systems/README.md $L/Logos-Systeme.md
cp assets/third-party/sony/README.md $L/Logos-Sony.md
typeset -A LIC=(
  gpsp COPYING  gambatte COPYING  fceumm Copying  snes9x2005 copyright  picodrive COPYING
  race license.txt  beetle-pce-fast COPYING  beetle-wswan COPYING )
for core file in ${(kv)LIC}; do cp third_party/cores/$core/$file $L/Kern-$core.txt; done
sed -n '1,21p' third_party/cores/handy/lynx/machine.h | sed 's|^// \{0,1\}||' > $L/Kern-handy-zlib.txt

{
  print "Lumora $VER – Quellcode"
  print "========================"
  print ""
  print "Vollständiger Quellcode dieser Version inklusive aller Emulator-Kerne:"
  print "  lumora-$VER-source.tar.gz  (Projektseite: https://github.com/KSKHugo/lumora)"
  print ""
  print "Verwendete Kerne (Repository @ Commit):"
  for d in third_party/cores/*(/); do
    print "  ${d:t}: $(git -C $d config --get remote.origin.url) @ $(git -C $d rev-parse HEAD)"
  done
  print ""
  print "Die Kerne werden im Stand von libretro verwendet. Eigene Änderungen liegen als Patch"
  print "in third_party/patches/<kern>/ und werden beim Bauen angewendet (derzeit RACE:"
  print "Warteschleifen überspringen und Tonmischung ohne double, für mehr Tempo auf der"
  print "PSP; Snes9x 2005: schnelleres Zeichnen und genauerer Klang). Lumora verbindet die"
  print "Kerne mit der eigenen Hülle (src/, MIT) zu je einer EBOOT pro System."
} > $L/QUELLCODE.txt

# ---------------------------------------------------------------- 5. ZIP
find $STAGE -name .DS_Store -delete
(cd $OUT && zip -qrX lumora-$VER-psp.zip Lumora-$VER)

# ---------------------------------------------------------------- 6. Quellcode-Archiv (inkl. Submodule)
LIST=$OUT/source-files.txt
git ls-files --recurse-submodules > $LIST
tar -czf $OUT/lumora-$VER-source.tar.gz -s ",^,lumora-$VER/," -T $LIST
rm -f $LIST

# ---------------------------------------------------------------- 7. Prüfsummen
(cd $OUT && shasum -a 256 lumora-$VER-psp.zip lumora-$VER-source.tar.gz > SHA256SUMS.txt)
ls -la $OUT
