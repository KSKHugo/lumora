#!/bin/sh
# Kopiert ein Kern-Makefile ohne die Zeile, die das Makefile-Verzeichnis per
# realpath als Include-Pfad einträgt. Der Pfad enthält Leerzeichen
# ("All-in-One Emulator for PSP") und würde den Compileraufruf zerreißen.
# Optional:
#   --cflags=<flags>  an die PSP-Zeile „CFLAGS += -DPSP …“ anhängen
#                     (z. B. -DUSE_BGR565, damit PicoDrive direkt im Farbformat der PSP-GPU zeichnet)
#   --append=<zeile>  ans Ende des Makefiles anhängen (z. B. „CFLAGS += -DABGR1555“)
# Benannte Optionen, weil CMake leere Argumente weglässt.
# Aufruf: nospace_makefile.sh <eingabe> <ausgabe> [--cflags=…] [--append=…]
in=$1; out=$2; shift 2
cflags=""; append=""
for a in "$@"; do
  case "$a" in
    --cflags=*) cflags=${a#--cflags=} ;;
    --append=*) append=${a#--append=} ;;
  esac
done
if [ -n "$cflags" ]; then
  grep -v 'realpath $(firstword' "$in" | sed "s|^\([[:space:]]*CFLAGS += -DPSP .*\)\$|\1 $cflags|" > "$out"
else
  grep -v 'realpath $(firstword' "$in" > "$out"
fi
if [ -n "$append" ]; then
  printf '\n# Lumora\n%s\n' "$append" >> "$out"
fi
