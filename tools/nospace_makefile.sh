#!/bin/sh
# Kopiert ein Kern-Makefile ohne die Zeile, die das Makefile-Verzeichnis per
# realpath als Include-Pfad einträgt. Der Pfad enthält Leerzeichen
# ("All-in-One Emulator for PSP") und würde den Compileraufruf zerreißen.
# Aufruf: nospace_makefile.sh <eingabe> <ausgabe>
grep -v 'realpath $(firstword' "$1" > "$2"
