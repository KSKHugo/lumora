/* Lumora – Anbindung eines statisch gelinkten libretro-Kerns. MIT-Lizenz. */
#ifndef LUMORA_CORE_H
#define LUMORA_CORE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *id;     /* Ordnername, z. B. "GBA" */
    const char *name;   /* Anzeigename, z. B. "Game Boy Advance" */
} LumoraSystem;

/* Zuletzt vom Kern gelieferter Frame, bereits im PSP-Farbformat. */
typedef struct {
    const void *pixels;
    int psm, tex_w, tex_h, stride, width, height;
    float aspect;       /* gewünschtes Seitenverhältnis */
    int valid;
} CoreFrame;

void core_init(const LumoraSystem *sys);
void core_deinit(void);

const char *core_name(void);
const char *core_extensions(void);
const char *core_rom_dir(void);

int core_load(const char *path);
void core_unload(void);
void core_run_frame(void);
void core_reset(void);

const CoreFrame *core_frame(void);

int core_sram_save(void);
int core_state_save(int slot);
int core_state_load(int slot);
int core_state_exists(int slot);

/* Kurze Meldung vom Kern oder der Hülle (OSD). */
const char *core_osd_text(void);
void core_osd(const char *text, int frames);
void core_osd_tick(void);

#endif
