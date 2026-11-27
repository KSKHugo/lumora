/* Lumora – Spiele starten: Emulator-Kerne, PSP-ISOs, PSN-, PS1- und Homebrew-EBOOTs. MIT-Lizenz. */
#ifndef LUMORA_LAUNCH_H
#define LUMORA_LAUNCH_H

#include "pspcontent.h"

#include "../platform/exec.h"

/* Startet eine Kern-EBOOT mit ROM-Pfad; nach dem Spiel kehrt der Kern zu return_pbp zurück.
 * Kehrt nur bei einem Fehler zurück. */
int lm_launch_core(const char *core_pbp, const char *rom, const char *return_pbp);

/* Startet ein PSP-/PS1-/Homebrew-Spiel über die Custom Firmware. Kehrt nur bei Fehler zurück. */
int lm_launch_psp(const PspGame *g);

#endif
