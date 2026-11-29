/* Lumora – andere PSP-Programme starten (mit oder ohne Custom Firmware). MIT-Lizenz. */
#ifndef LUMORA_EXEC_H
#define LUMORA_EXEC_H

#include "fs.h"

/* 1, wenn eine Custom Firmware mit SystemControl-API (ARK, PRO …) läuft. */
int lm_cfw_available(void);

/* Startet eine Homebrew-EBOOT. args: NUL-getrennte Argumente (argv[0] = Programm), len = Gesamtlänge.
 * Kehrt nur bei einem Fehler zurück. */
int lm_exec_homebrew(const char *pbp, const char *args, unsigned len);

/* Marken für das Autostart-Plugin (nur wirksam, wenn der Autostart eingeschaltet ist):
 * quit   – Lumora bzw. ein Emulator wird zum XMB beendet → XMB bleibt.
 * return – ein PSP-/PS1-/Homebrew-Spiel wird aus Lumora gestartet → danach zurück zu Lumora. */
#define BOOT_TXT LUMORA_ROOT "/boot.txt"
void lm_boot_note_quit(void);
void lm_boot_note_return(void);

#endif
