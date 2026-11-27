/* Lumora – andere PSP-Programme starten (mit oder ohne Custom Firmware). MIT-Lizenz. */
#ifndef LUMORA_EXEC_H
#define LUMORA_EXEC_H

/* 1, wenn eine Custom Firmware mit SystemControl-API (ARK, PRO …) läuft. */
int lm_cfw_available(void);

/* Startet eine Homebrew-EBOOT. args: NUL-getrennte Argumente (argv[0] = Programm), len = Gesamtlänge.
 * Kehrt nur bei einem Fehler zurück. */
int lm_exec_homebrew(const char *pbp, const char *args, unsigned len);

#endif
