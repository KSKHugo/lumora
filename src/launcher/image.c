/* Lumora – PNG laden und als GPU-Textur bereitstellen. MIT-Lizenz. */
#include "image.h"

#include <malloc.h>
#include <png.h>
#include <pspgu.h>
#include <pspkernel.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/gfx.h"

static int pow2(int v)
{
    int p = 8;
    while (p < v)
        p <<= 1;
    return p;
}

int lm_image_from_png(Image *img, const void *png, size_t len, int max_w, int max_h)
{
    memset(img, 0, sizeof(*img));
    png_image pi;
    memset(&pi, 0, sizeof(pi));
    pi.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&pi, png, len))
        return -1;
    if ((int)pi.width > max_w || (int)pi.height > max_h || pi.width == 0 || pi.height == 0) {
        png_image_free(&pi);
        return -1;
    }
    pi.format = PNG_FORMAT_RGBA;   /* Bytes R,G,B,A = PSP-ABGR als uint32 */
    img->w = (int)pi.width;
    img->h = (int)pi.height;
    img->tw = pow2(img->w);
    img->th = pow2(img->h);
    img->tbw = img->tw;
    img->pixels = memalign(64, (size_t)img->tbw * img->h * 4);
    if (!img->pixels) {
        png_image_free(&pi);
        return -1;
    }
    if (!png_image_finish_read(&pi, NULL, img->pixels, img->tbw * 4, NULL)) {
        lm_image_free(img);
        return -1;
    }
    sceKernelDcacheWritebackRange(img->pixels, (size_t)img->tbw * img->h * 4);
    return 0;
}

void lm_image_from_rgba(Image *img, const uint8_t *rgba, int w, int h)
{
    img->pixels = (uint32_t *)rgba;
    img->w = w;
    img->h = h;
    img->tw = pow2(w);
    img->th = pow2(h);
    img->tbw = w;
    sceKernelDcacheWritebackRange((void *)rgba, (size_t)w * h * 4);
}

void lm_image_free(Image *img)
{
    free(img->pixels);
    memset(img, 0, sizeof(*img));
}

void lm_image_draw(const Image *img, float x, float y, float w, float h, uint32_t modulate)
{
    if (!img->pixels)
        return;
    lm_gfx_blit_alpha(img->pixels, GU_PSM_8888, img->tw, img->th, img->tbw, img->w, img->h, x, y, w, h, 1, modulate);
}

void lm_image_draw_up(const Image *img, float x, float y, float w, float h, uint32_t modulate)
{
    if (!img->pixels)
        return;
    lm_gfx_blit_alpha_up(img->pixels, GU_PSM_8888, img->tw, img->th, img->tbw, img->w, img->h, x, y, w, h, modulate);
}
