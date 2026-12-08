/* Lumora – PNG laden und als GPU-Textur bereitstellen. MIT-Lizenz. */
#ifndef LUMORA_IMAGE_H
#define LUMORA_IMAGE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t *pixels;   /* 8888 (ABGR), Breite tbw, 64-Byte-ausgerichtet */
    int w, h;           /* Bildgröße */
    int tw, th, tbw;    /* Texturgröße (Zweierpotenzen) und Pufferbreite */
} Image;

/* Dekodiert PNG-Daten; max_w/max_h begrenzen die Größe. 0 = Erfolg. */
int lm_image_from_png(Image *img, const void *png, size_t len, int max_w, int max_h);
/* Bild aus RGBA-Rohdaten (eingebettete Logos) – kopiert nicht, nur Verweis. */
void lm_image_from_rgba(Image *img, const uint8_t *rgba, int w, int h);
void lm_image_free(Image *img);
void lm_image_draw(const Image *img, float x, float y, float w, float h, uint32_t modulate);
/* Hochkant (90° gegen den Uhrzeigersinn); w/h sind die Maße auf dem Bildschirm. */
void lm_image_draw_up(const Image *img, float x, float y, float w, float h, uint32_t modulate);

#endif
