/* Lumora – Anbindung eines statisch gelinkten libretro-Kerns. MIT-Lizenz. */
#ifndef LUMORA_CORE_H
#define LUMORA_CORE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *id;       /* Kennung für Spielstände, z. B. "GBA" */
    const char *name;     /* Anzeigename, z. B. "Game Boy Advance" */
    const char *rom_dirs; /* ROM-Ordner unter ms0:/LUMORA/ROMS, kommagetrennt, z. B. "MD,SMS,GG" */
} LumoraSystem;

#define CORE_MAX_DIRS 6

/* Zuletzt vom Kern gelieferter Frame, bereits im PSP-Farbformat. */
typedef struct {
    const void *pixels;
    int psm, tex_w, tex_h, stride, width, height;
    float aspect;       /* gewünschtes Seitenverhältnis */
    int valid;
    int gpu_only;       /* Zeilenbreite taugt nicht als Textur: nur über lm_gfx_upload zeichnen */
} CoreFrame;

void lm_core_init(const LumoraSystem *sys);
void lm_core_deinit(void);

const char *lm_core_name(void);
const char *lm_core_extensions(void);
int lm_core_rom_dir_count(void);
const char *lm_core_rom_dir(int i);        /* voller Pfad */
const char *lm_core_rom_dir_label(int i);  /* z. B. "SMS" */

int lm_core_load(const char *path);
void lm_core_unload(void);
void lm_core_run_frame(void);
float lm_core_fps(void);                   /* Bildrate des Spiels laut Kern, z. B. 50.0 für PAL */

/* Taktung (main.c): Der PSP-Bildschirm wechselt 59,94-mal pro Sekunde. Spiele ab 59 Bildern/s
 * folgen ihm direkt, langsamere zeigen manche Bilder zwei Bildwechsel lang. */
#define LM_DISPLAY_HZ     59.94f
#define LM_PACE_BELOW_FPS 59.0f
unsigned lm_core_skipped_frames(void);     /* vom Kern ausgelassene Bilder (Frameskip), fortlaufend */
/* Fortlaufende Mikrosekunden in Bildübergabe (Umwandlung für die GPU) und Ton (Umrechnung) */
void lm_core_timing(uint32_t *video_us, uint32_t *audio_us);
void lm_core_reset(void);

const CoreFrame *lm_core_frame(void);
/* Macht aus einem gpu_only-Frame eine zeichenbare Kopie (wenn lm_gfx_upload ihn nicht nahm). */
void lm_core_frame_flatten(void);
/* Leiht den Frame-Puffer (512 × 272 × 4 Bytes) aus, z. B. für das Standbild im Pause-Menü. */
void *lm_core_borrow_frame_buffer(void);

int lm_core_sram_save(void);
int lm_core_state_save(int slot);
int lm_core_state_load(int slot);
int lm_core_state_exists(int slot);

/* Kurze Meldung vom Kern oder der Hülle (OSD). */
const char *lm_core_osd_text(void);
void lm_core_osd(const char *text, int frames);
void lm_core_osd_tick(void);

#endif
