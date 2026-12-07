/* Lumora – GPU-Zeichenfunktionen (sceGu) für 480×272. MIT-Lizenz. */
#include "gfx.h"

#include <math.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspkernel.h>
#include <string.h>

#define BUF_W 512

typedef struct { uint32_t color; float x, y, z; } VertC;
typedef struct { float u, v; uint32_t color; float x, y, z; } VertTC;

#define FMT_C  (GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D)
#define FMT_TC (GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D)

static unsigned int __attribute__((aligned(16))) s_list[256 * 1024];
static uint32_t s_front = BUF_W * SCR_H * 4;   /* VRAM-Offset des angezeigten Puffers */

#define VRAM_UNCACHED 0x44000000u

void lm_gfx_init(void)
{
    /* VRAM-Aufteilung: 2 × Farbpuffer 8888 + Tiefenpuffer (ungenutzt, aber gesetzt). */
    void *draw = (void *)0;
    void *disp = (void *)(BUF_W * SCR_H * 4);
    void *depth = (void *)(BUF_W * SCR_H * 8);

    sceGuInit();
    sceGuStart(GU_DIRECT, s_list);
    sceGuDrawBuffer(GU_PSM_8888, draw, BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, disp, BUF_W);
    sceGuDepthBuffer(depth, BUF_W);
    sceGuOffset(2048 - SCR_W / 2, 2048 - SCR_H / 2);
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDepthMask(GU_TRUE);
    sceGuDisable(GU_CULL_FACE);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuEnable(GU_DITHER);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void lm_gfx_shutdown(void)
{
    sceGuTerm();
}

void lm_gfx_begin(uint32_t clear_color)
{
    sceGuStart(GU_DIRECT, s_list);
    /* Zustand jedes Mal neu setzen: manche Kerne (z. B. FCEUmm) verändern ihn. */
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuClearColor(clear_color);
    sceGuClear(GU_COLOR_BUFFER_BIT);
}

void lm_gfx_snapshot(void *dst)
{
    /* Angezeigten Puffer (512 × 272, 8888) in den RAM kopieren. */
    const void *src = (const void *)(VRAM_UNCACHED + s_front);
    memcpy(dst, src, BUF_W * SCR_H * 4);
    sceKernelDcacheWritebackRange(dst, BUF_W * SCR_H * 4);
}

static unsigned s_last_vcount;
static uint32_t s_gpu_us, s_wait_us;   /* fortlaufend: Warten auf den Grafikchip bzw. Bildwechsel */

void lm_gfx_timing(uint32_t *gpu_us, uint32_t *wait_us)
{
    *gpu_us = s_gpu_us;
    *wait_us = s_wait_us;
}

static void finish_sync(void)
{
    uint32_t t0 = sceKernelGetSystemTimeLow();
    sceGuFinish();
    sceGuSync(0, 0);
    s_gpu_us += sceKernelGetSystemTimeLow() - t0;
}
static unsigned s_late_frames;

static void swap(void)
{
    sceGuSwapBuffers();
    s_last_vcount = sceDisplayGetVcount();
    s_front = s_front ? 0 : BUF_W * SCR_H * 4;
}

/* Zeitplan für getaktete Spiele: Bildwechsel (Vcount), zu dem das aktuelle Bild erscheinen soll. */
static unsigned s_sched;
static int s_sched_valid;
#define PACE_MAX_BEHIND 4    /* weiter zurück (> 4 Bildwechsel, ~67 ms): Plan neu ansetzen */

void lm_gfx_end_vblanks(unsigned vblanks)
{
    finish_sync();
    /* Fester Zeitplan statt „ab dem letzten Bildwechsel“: Ein Bild, das zwei Bildwechsel stehen
     * soll, wartet nur, soweit die Bilder davor nicht schon Zeit verbraucht haben. Liegt das
     * Spiel hinter dem Plan, wird nicht gewartet – es holt auf. Liegt es weit zurück (Pause-Menü,
     * Laden, Kern zu langsam), beginnt der Plan neu; das Spiel läuft dann langsamer, statt danach
     * vorzuspulen. */
    unsigned now = sceDisplayGetVcount();
    if (!s_sched_valid || (int)(now - s_sched) > PACE_MAX_BEHIND)
        s_sched = now;
    s_sched += vblanks ? vblanks : 1;
    s_sched_valid = 1;
    if ((int)(now - s_sched) >= 0) {
        s_late_frames++;
    } else {
        uint32_t t0 = sceKernelGetSystemTimeLow();
        while ((int)(sceDisplayGetVcount() - s_sched) < 0)
            sceDisplayWaitVblankStartCB();
        s_wait_us += sceKernelGetSystemTimeLow() - t0;
    }
    swap();
}

void lm_gfx_end(int vsync)
{
    finish_sync();
    if (vsync == GFX_VSYNC_ADAPTIVE) {
        /* Ist seit dem letzten Bildwechsel schon ein V-Blank vergangen, kommt der
         * Frame zu spät. Dann nicht auf den nächsten warten – sonst fällt das Spiel
         * schon bei knapp 17 ms Rechenzeit auf 30 Bilder/s, also halbe Geschwindigkeit. */
        if (sceDisplayGetVcount() == s_last_vcount) {
            uint32_t t0 = sceKernelGetSystemTimeLow();
            sceDisplayWaitVblankStartCB();
            s_wait_us += sceKernelGetSystemTimeLow() - t0;
        } else
            s_late_frames++;
    } else if (vsync) {
        sceDisplayWaitVblankStartCB();
    }
    swap();
    s_sched_valid = 0;       /* Menüs u. Ä. dazwischen: getaktete Spiele planen danach neu */
}

unsigned lm_gfx_late_frames(void)
{
    return s_late_frames;
}

void lm_gfx_rect(float x, float y, float w, float h, uint32_t color)
{
    VertC *v = sceGuGetMemory(2 * sizeof(VertC));
    v[0] = (VertC){ color, x, y, 0 };
    v[1] = (VertC){ color, x + w, y + h, 0 };
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDrawArray(GU_SPRITES, FMT_C, 2, 0, v);
}

static void quad4(float x, float y, float w, float h, uint32_t tl, uint32_t tr, uint32_t bl, uint32_t br)
{
    VertC *v = sceGuGetMemory(4 * sizeof(VertC));
    v[0] = (VertC){ tl, x, y, 0 };
    v[1] = (VertC){ tr, x + w, y, 0 };
    v[2] = (VertC){ bl, x, y + h, 0 };
    v[3] = (VertC){ br, x + w, y + h, 0 };
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDrawArray(GU_TRIANGLE_STRIP, FMT_C, 4, 0, v);
}

void lm_gfx_rect_vgrad(float x, float y, float w, float h, uint32_t top, uint32_t bottom)
{
    quad4(x, y, w, h, top, top, bottom, bottom);
}

void lm_gfx_rect_hgrad(float x, float y, float w, float h, uint32_t left, uint32_t right)
{
    quad4(x, y, w, h, left, right, left, right);
}

void lm_gfx_line_strip(const float *xy, int points, uint32_t color)
{
    VertC *v = sceGuGetMemory(points * sizeof(VertC));
    for (int i = 0; i < points; i++)
        v[i] = (VertC){ color, xy[2 * i], xy[2 * i + 1], 0 };
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDrawArray(GU_LINE_STRIP, FMT_C, points, 0, v);
}

void lm_gfx_circle(float cx, float cy, float r, uint32_t color, int filled)
{
    enum { SEG = 20 };
    int n = filled ? SEG + 2 : SEG + 1;
    VertC *v = sceGuGetMemory(n * sizeof(VertC));
    int k = 0;
    if (filled)
        v[k++] = (VertC){ color, cx, cy, 0 };
    for (int i = 0; i <= SEG; i++) {
        float a = (float)i / SEG * 6.2831853f;
        v[k++] = (VertC){ color, cx + cosf(a) * r, cy + sinf(a) * r, 0 };
    }
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDrawArray(filled ? GU_TRIANGLE_FAN : GU_LINE_STRIP, FMT_C, n, 0, v);
}

static void blit_impl(const void *tex, int psm, int tw, int th, int tbw,
                      int src_w, int src_h, float dx, float dy, float dw, float dh,
                      int linear, uint32_t modulate, int use_alpha);

void lm_gfx_blit(const void *tex, int psm, int tw, int th, int tbw,
              int src_w, int src_h,
              float dx, float dy, float dw, float dh,
              int linear, uint32_t modulate)
{
    blit_impl(tex, psm, tw, th, tbw, src_w, src_h, dx, dy, dw, dh, linear, modulate, 0);
}

void lm_gfx_blit_alpha(const void *tex, int psm, int tw, int th, int tbw,
                       int src_w, int src_h,
                       float dx, float dy, float dw, float dh,
                       int linear, uint32_t modulate)
{
    blit_impl(tex, psm, tw, th, tbw, src_w, src_h, dx, dy, dw, dh, linear, modulate, 1);
}

static int s_test_variant;

void lm_gfx_set_test_variant(int variant)
{
    s_test_variant = variant;
}

/* Freier Grafikspeicher für das Spielbild im Test: hinter dem Tiefenpuffer (endet bei 0x154000),
 * 512 × 256 × 2 Byte = 256 KB, also bis 0x1A0000 (VRAM: 2 MB). */
#define TEX_VRAM_OFF 0x160000u

static void blit_impl(const void *tex, int psm, int tw, int th, int tbw,
                      int src_w, int src_h, float dx, float dy, float dw, float dh,
                      int linear, uint32_t modulate, int use_alpha)
{
    enum { SLICE = 64 };
    int slices = (src_w + SLICE - 1) / SLICE;
    int opaque = !use_alpha && (modulate >> 24) == 0xFF;

    if (s_test_variant >= 2 && opaque && (psm == GU_PSM_5650 || psm == GU_PSM_5551 || psm == GU_PSM_4444) &&
        tbw <= 512 && src_w <= 512 && src_h <= 256) {
        uintptr_t phys = (uintptr_t)tex & 0x1FFFFFFFu;
        if (phys < 0x04000000u || phys >= 0x04200000u) {      /* liegt im RAM, nicht schon im VRAM */
            void *vtex = (void *)(0x04000000u + TEX_VRAM_OFF);
            sceGuCopyImage(psm, 0, 0, src_w, src_h, tbw, (void *)tex, 0, 0, 512, vtex);
            sceGuTexSync();
            tex = vtex;
            tbw = 512;
        }
    }
    if (s_test_variant >= 1 && opaque)
        sceGuDisable(GU_BLEND);

    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(psm, 0, 0, GU_FALSE);
    sceGuTexImage(0, tw, th, tbw, tex);
    sceGuTexFunc(GU_TFX_MODULATE, use_alpha ? GU_TCC_RGBA : GU_TCC_RGB);
    sceGuTexFilter(linear ? GU_LINEAR : GU_NEAREST, linear ? GU_LINEAR : GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexFlush();

    /* In Streifen zeichnen – schont den Textur-Cache der GPU. */
    VertTC *v = sceGuGetMemory(slices * 2 * sizeof(VertTC));
    float sx = dw / (float)src_w;
    for (int i = 0; i < slices; i++) {
        int u0 = i * SLICE;
        int u1 = u0 + SLICE < src_w ? u0 + SLICE : src_w;
        v[2 * i]     = (VertTC){ (float)u0, 0.0f, modulate, dx + u0 * sx, dy, 0 };
        v[2 * i + 1] = (VertTC){ (float)u1, (float)src_h, modulate, dx + u1 * sx, dy + dh, 0 };
    }
    sceGuDrawArray(GU_SPRITES, FMT_TC, slices * 2, 0, v);
    sceGuDisable(GU_TEXTURE_2D);
    if (s_test_variant >= 1 && opaque)
        sceGuEnable(GU_BLEND);
}
