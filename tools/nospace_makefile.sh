#!/bin/sh
# Kopiert ein Kern-Makefile ohne die Zeile, die das Makefile-Verzeichnis per
# realpath als Include-Pfad einträgt. Der Pfad enthält Leerzeichen
# ("All-in-One Emulator for PSP") und würde den Compileraufruf zerreißen.
# Optional hängt es zusätzliche Compiler-Flags an die PSP-Zeile „CFLAGS += -DPSP …“ an
# (z. B. -DUSE_BGR565, damit PicoDrive direkt im Farbformat der PSP-GPU zeichnet).
# Aufruf: nospace_makefile.sh <eingabe> <ausgabe> [zusatz-flags]
if [ -n "$3" ]; then
  grep -v 'realpath $(firstword' "$1" | sed "s|^\([[:space:]]*CFLAGS += -DPSP .*\)\$|\1 $3|" > "$2"
else
  grep -v 'realpath $(firstword' "$1" > "$2"
fi
