/* Lumora – GPU-Zeichenfunktionen (sceGu) für 480×272. MIT-Lizenz. */
#ifndef LUMORA_GFX_H
#define LUMORA_GFX_H

#include <stdint.h>

#define SCR_W 480
#define SCR_H 272

/* PSP-Farben sind ABGR. */
#define RGBA(r, g, b, a) ((uint32_t)(((a) & 0xFF) << 24 | ((b) & 0xFF) << 16 | ((g) & 0xFF) << 8 | ((r) & 0xFF)))
#define RGB(r, g, b) RGBA(r, g, b, 0xFF)

void gfx_init(void);
void gfx_shutdown(void);
void gfx_begin(uint32_t clear_color);
void gfx_end(int vsync);

void gfx_rect(float x, float y, float w, float h, uint32_t color);
void gfx_rect_vgrad(float x, float y, float w, float h, uint32_t top, uint32_t bottom);
void gfx_rect_hgrad(float x, float y, float w, float h, uint32_t left, uint32_t right);
void gfx_line_strip(const float *xy, int points, uint32_t color);
void gfx_circle(float cx, float cy, float r, uint32_t color, int filled);

/* Zeichnet eine Textur (im RAM, Cache bereits zurückgeschrieben).
 * psm: GU_PSM_5650 / GU_PSM_5551 / GU_PSM_8888, tw/th: Zweierpotenzen, tbw: Pufferbreite in Pixeln. */
void gfx_blit(const void *tex, int psm, int tw, int th, int tbw,
              int src_w, int src_h,
              float dx, float dy, float dw, float dh,
              int linear, uint32_t modulate);

#endif
