/* Lumora – GPU-Zeichenfunktionen (sceGu) für 480×272. MIT-Lizenz. */
#ifndef LUMORA_GFX_H
#define LUMORA_GFX_H

#include <stdint.h>

#define SCR_W 480
#define SCR_H 272

/* PSP-Farben sind ABGR. */
#define RGBA(r, g, b, a) ((uint32_t)(((a) & 0xFF) << 24 | ((b) & 0xFF) << 16 | ((g) & 0xFF) << 8 | ((r) & 0xFF)))
#define RGB(r, g, b) RGBA(r, g, b, 0xFF)

void lm_gfx_init(void);
void lm_gfx_shutdown(void);
void lm_gfx_begin(uint32_t clear_color);
/* vsync: 0 = nicht warten, 1 = immer auf den V-Blank warten,
 * GFX_VSYNC_ADAPTIVE = nur warten, wenn der Frame rechtzeitig fertig ist (Spiele). */
#define GFX_VSYNC_ADAPTIVE 2
void lm_gfx_end(int vsync);
/* Für Spiele mit weniger als 60 Hz: Das Bild bleibt vblanks Bildwechsel (≥ 1) lang stehen, nach
 * einem festen Zeitplan – Verspätung wird aufgeholt statt verschenkt. So laufen 50-Hz-Spiele auf
 * dem 60-Hz-Bildschirm im richtigen Tempo. */
void lm_gfx_end_vblanks(unsigned vblanks);
/* Gilt für das nächste lm_gfx_end_vblanks() bzw. lm_gfx_end(GFX_VSYNC_ADAPTIVE): nicht auf den
 * Bildwechsel warten, auch wenn das Bild rechtzeitig fertig ist. */
void lm_gfx_set_hurry(int on);
/* Fortlaufende Mikrosekunden: Warten auf den Grafikchip (sceGuSync) bzw. auf den Bildwechsel */
void lm_gfx_timing(uint32_t *gpu_us, uint32_t *wait_us);
/* Spielmodus (während ein Spiel läuft):
 * - Das Spielbild wird mit lm_gfx_upload in den Grafikspeicher (VRAM) kopiert, denn aus dem
 *   normalen RAM liest der Grafikchip langsam (Mega Drive: 1,64 statt 2,33 ms pro Bild).
 * - Ist ein Bild zu spät dran, zeichnet der Grafikchip es, während der Prozessor schon das
 *   nächste rechnet; ein eigener Thread wechselt das Bild, sobald der Grafikchip fertig ist.
 *   Kerne, die den Grafikchip selbst nutzen (Snes9x, FCEUmm), warten dafür in sceGuStart. */
void lm_gfx_set_game_mode(int on);
/* Vor dem Zeichnen jedes Spielbilds aufrufen (nur im Spielmodus wirksam). Kopiert ein 16-Bit-Bild
 * aus dem RAM in den Grafikspeicher bzw. wartet, bis der Kern sein Bild selbst dorthin kopiert hat.
 * Danach darf der Kern seinen Bildpuffer wieder beschreiben. Gilt bis zum nächsten lm_gfx_end*.
 * Die Zeilenbreite tbw muss ein Vielfaches von 8 Pixeln sein, die Adresse nicht ausgerichtet. */
int lm_gfx_upload(const void *tex, int psm, int tbw, int width, int height);   /* 1 = im VRAM */
/* Frames, die bei GFX_VSYNC_ADAPTIVE zu spät fertig waren (für das Protokoll). */
unsigned lm_gfx_late_frames(void);
/* Kopiert das gerade angezeigte Bild (512 × 272 Pixel, 8888) nach dst (≥ 557 056 Bytes, 64-Byte-ausgerichtet). */
void lm_gfx_snapshot(void *dst);

void lm_gfx_rect(float x, float y, float w, float h, uint32_t color);
void lm_gfx_rect_vgrad(float x, float y, float w, float h, uint32_t top, uint32_t bottom);
void lm_gfx_rect_hgrad(float x, float y, float w, float h, uint32_t left, uint32_t right);
void lm_gfx_line_strip(const float *xy, int points, uint32_t color);
void lm_gfx_circle(float cx, float cy, float r, uint32_t color, int filled);

/* Zeichnet eine Textur (im RAM, Cache bereits zurückgeschrieben).
 * psm: GU_PSM_5650 / GU_PSM_5551 / GU_PSM_8888, tw/th: Zweierpotenzen, tbw: Pufferbreite in Pixeln. */
void lm_gfx_blit(const void *tex, int psm, int tw, int th, int tbw,
              int src_w, int src_h,
              float dx, float dy, float dw, float dh,
              int linear, uint32_t modulate);
/* Wie lm_gfx_blit, berücksichtigt aber den Alphakanal der Textur (Logos, Symbole). */
void lm_gfx_blit_alpha(const void *tex, int psm, int tw, int th, int tbw,
                       int src_w, int src_h,
                       float dx, float dy, float dw, float dh,
                       int linear, uint32_t modulate);
/* Wie lm_gfx_blit_alpha, aber um 90° gegen den Uhrzeigersinn gedreht (hochkant, von unten
 * nach oben zu lesen). dw/dh sind Breite und Höhe auf dem Bildschirm (dw ≙ Bildhöhe). */
void lm_gfx_blit_alpha_up(const void *tex, int psm, int tw, int th, int tbw, int src_w, int src_h,
                          float dx, float dy, float dw, float dh, uint32_t modulate);
/* Zeichnen auf ein Rechteck beschränken bzw. wieder den ganzen Bildschirm freigeben. */
void lm_gfx_clip(float x, float y, float w, float h);
void lm_gfx_clip_reset(void);

#endif
