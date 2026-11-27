#!/bin/zsh
# Baut NJEMU (MVSPSP, Neo Geo) für Lumora und legt die EBOOT nach <ausgabe>/EBOOT.PBP.
#   tools/njemu/build.sh <ausgabeordner>
# Wendet vorher tools/njemu/lumora.patch an (Anpassungen an GCC 15/newlib und Start aus Lumora).
set -e
ROOT=${0:A:h:h:h}
OUT=${1:?Ausgabeordner fehlt}
OUT=${OUT:A}   # absolut, weil das Skript in den NJEMU-Ordner wechselt
NJ=$ROOT/third_party/njemu
export PATH=$PATH:${PSPDEV:?PSPDEV nicht gesetzt}/bin
ARGS=(RM=rm USE_PSPSDK_LIBC= PSPSDK_LIBC_LIB= BUILD_MVSPSP=1 BUILD_CPS2PSP=)

cd $NJ
# Patch nur auf unverändertem Quellcode anwenden (sonst ist er schon drin bzw. wird gerade bearbeitet)
if git diff --quiet && [[ ! -e src/lumora_compat.h ]]; then
  git apply $ROOT/tools/njemu/lumora.patch
fi
O=obj_mvs
mkdir -p $O/cpu/m68000 $O/cpu/z80 $O/common $O/sound $O/zip $O/zlib $O/libmad $O/psp/font $O/psp/icon $O/mvs slim/mvs
make $ARGS -j8 MVSPSP.elf >/dev/null
make $ARGS >/dev/null
[[ -f slim/mvs/EBOOT.PBP && slim/mvs/EBOOT.PBP -nt MVSPSP.elf || -f slim/mvs/EBOOT.PBP ]] || { echo "NJEMU-Build fehlgeschlagen" >&2; exit 1; }
mkdir -p $OUT
cp slim/mvs/EBOOT.PBP $OUT/EBOOT.PBP
# Datendateien, die NJEMU neben der EBOOT erwartet (Spielnamen, ROM-Infos)
cp data/zipname/*.mvs $OUT/
cp data/rominfo/rominfo.mvs $OUT/
cp $NJ/Licence.txt $OUT/LICENSE-NJEMU.txt
