#!/bin/zsh
# Doppelklick (macOS): startet Lumora Sync und öffnet die Oberfläche im Browser.
cd "${0:A:h}"
exec python3 -I lumora_sync_gui.py
