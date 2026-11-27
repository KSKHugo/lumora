/* Lumora – PSP- und PS1-Spiele auf dem Memory Stick finden und ihre Metadaten lesen.
 * Unterstützt: ISO, CSO (ms0:/ISO, eine Unterordner-Ebene) und EBOOT.PBP (ms0:/PSP/GAME).
 * MIT-Lizenz. */
#ifndef LUMORA_PSPCONTENT_H
#define LUMORA_PSPCONTENT_H

#include <stddef.h>

typedef enum { PG_PSP, PG_PS1, PG_HOMEBREW } PspGroup;
typedef enum { PF_ISO, PF_CSO, PF_ZSO, PF_PBP } PspFormat;

typedef struct {
    char path[256];
    char title[128];
    char disc_id[16];
    char category[4];
    PspGroup group;
    PspFormat format;
    unsigned long size;
} PspGame;

/* Durchsucht den Memory Stick. Gibt die Anzahl gefundener Spiele zurück (sortiert nach Titel). */
int pc_scan(PspGame *out, int max);

/* Lädt ICON0.PNG (which = 0) oder PIC1.PNG (which = 1) eines Spiels in einen malloc-Puffer. */
void *pc_load_png(const PspGame *g, int which, size_t *len);

const char *pc_format_name(PspFormat f);

#endif
