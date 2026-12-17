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

static void wait_pending(void);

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
    wait_pending();
    sceGuTerm();
}

void lm_gfx_begin(uint32_t clear_color)
{
    wait_pending();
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
    wait_pending();
    /* Angezeigten Puffer (512 × 272, 8888) in den RAM kopieren. */
    const void *src = (const void *)(VRAM_UNCACHED + s_front);
    memcpy(dst, src, BUF_W * SCR_H * 4);
    sceKernelDcacheWritebackRange(dst, BUF_W * SCR_H * 4);
}

static unsigned s_last_vcount;
static unsigned s_late_frames;
static uint32_t s_gpu_us, s_wait_us;   /* fortlaufend: Warten auf den Grafikchip bzw. Bildwechsel */

void lm_gfx_timing(uint32_t *gpu_us, uint32_t *wait_us)
{
    *gpu_us = s_gpu_us;
    *wait_us = s_wait_us;
}

/* ---------------------------------------------------------------- Spielmodus */

/* Freier Grafikspeicher für das Spielbild: hinter dem Tiefenpuffer (endet bei 0x154000),
 * 512 × 256 × 2 Byte = 256 KB, also bis 0x1A0000 (VRAM: 2 MB). */
#define VRAM_TEX ((void *)(0x04000000u + 0x160000u))

static int s_game_mode;                 /* Bild in den Grafikspeicher kopieren */
static int s_async;                     /* zu späte Bilder ohne Warten auf den Grafikchip */
static const void *s_up_src;            /* zuletzt kopiertes Bild (gilt bis lm_gfx_end*) */
static int s_frame_safe;                /* Spielbild liegt sicher im VRAM: parallel zeichnen erlaubt */
static int s_up_psm, s_up_tbw;
static SceUID s_kick_sema = -1, s_done_sema = -1, s_swap_thread = -1;
static volatile int s_pending;          /* Grafikchip zeichnet noch, Thread wechselt danach das Bild */

static void swap(void);

/* Wartet, bis der Grafikchip fertig ist und der Thread das Bild gewechselt hat. Vorher darf
 * nichts den Grafikchip, die Befehlsliste oder die Bildpuffer anfassen. */
static void wait_pending(void)
{
    if (!s_pending)
        return;
    uint32_t t0 = sceKernelGetSystemTimeLow();
    sceKernelWaitSema(s_done_sema, 1, NULL);
    s_pending = 0;
    s_gpu_us += sceKernelGetSystemTimeLow() - t0;
}

static int swap_thread(SceSize args, void *argp)
{
    (void)args; (void)argp;
    for (;;) {
        if (sceKernelWaitSema(s_kick_sema, 1, NULL) < 0)
            break;
        sceGuSync(0, 0);
        swap();
        sceKernelSignalSema(s_done_sema, 1);
    }
    return 0;
}

void lm_gfx_set_game_mode(int on)
{
    wait_pending();
    s_up_src = NULL;
    s_frame_safe = 0;
    s_game_mode = on;
    s_async = 0;
    if (!on)
        return;
    if (s_swap_thread < 0) {
        s_kick_sema = sceKernelCreateSema("lumora_gpu_kick", 0, 0, 1, NULL);
        s_done_sema = sceKernelCreateSema("lumora_gpu_done", 0, 0, 1, NULL);
        /* Höhere Priorität als der Hauptthread (0x20): wechselt das Bild, sobald der Grafikchip fertig ist */
        if (s_kick_sema >= 0 && s_done_sema >= 0)
            s_swap_thread = sceKernelCreateThread("lumora_swap", swap_thread, 0x11, 0x1000, PSP_THREAD_ATTR_USER, NULL);
        if (s_swap_thread >= 0 && sceKernelStartThread(s_swap_thread, 0, NULL) < 0) {
            sceKernelDeleteThread(s_swap_thread);
            s_swap_thread = -1;
        }
    }
    s_async = s_swap_thread >= 0;
}

int lm_gfx_upload(const void *tex, int psm, int tbw, int width, int height)
{
    if (!s_game_mode)
        return 0;
    wait_pending();
    s_up_src = NULL;
    s_frame_safe = 0;
    if (!tex)
        return 0;
    uintptr_t phys = (uintptr_t)tex & 0x1FFFFFFFu;
    uint32_t t0 = sceKernelGetSystemTimeLow();
    if (phys >= 0x04000000u && phys < 0x04200000u) {
        /* Der Kern hat sein Bild selbst per Grafikchip in den VRAM kopiert (Snes9x, FCEUmm), ohne
         * darauf zu warten. Hier warten: Danach darf er seinen Puffer wieder beschreiben. */
        sceGuSync(0, 0);
        s_gpu_us += sceKernelGetSystemTimeLow() - t0;
        s_frame_safe = 1;
        return 1;
    }
    if ((psm != GU_PSM_5650 && psm != GU_PSM_5551 && psm != GU_PSM_4444) ||
        tbw > 512 || width > 512 || height > 256 || (tbw & 7) || ((uintptr_t)tex & 1))
        return 0;               /* z. B. 32-Bit-Bilder: aus dem RAM zeichnen, nicht parallel */
    /* Eigene kurze Befehlsliste, auf die gewartet wird: Danach liest der Grafikchip nur noch
     * aus dem Grafikspeicher, und der Kern darf schon das nächste Bild in seinen Puffer schreiben.
     * Die Quelladresse auf 16 Byte abrunden und den Rest als Spaltenversatz angeben. */
    uintptr_t base = (uintptr_t)tex & ~(uintptr_t)15;
    int sx = (int)(((uintptr_t)tex & 15) / 2);
    sceGuStart(GU_DIRECT, s_list);
    sceGuCopyImage(psm, sx, 0, width, height, tbw, (void *)base, 0, 0, 512, VRAM_TEX);
    sceGuTexSync();
    sceGuFinish();
    sceGuSync(0, 0);
    s_gpu_us += sceKernelGetSystemTimeLow() - t0;
    s_up_src = tex;
    s_up_psm = psm;
    s_up_tbw = tbw;
    s_frame_safe = 1;
    return 1;
}

/* Alle sceGuStart-Aufrufe (Lumora und Kerne) laufen hierüber (Linker: --wrap=sceGuStart):
 * Solange der Grafikchip parallel zeichnet, darf keine neue Befehlsliste beginnen. */
int __real_sceGuStart(int ctype, void *list);
int __wrap_sceGuStart(int ctype, void *list)
{
    wait_pending();
    return __real_sceGuStart(ctype, list);
}

static int s_hurry;                     /* nicht auf den Bildwechsel warten (Tonvorrat knapp) */

void lm_gfx_set_hurry(int on)
{
    s_hurry = on;
}

/* Nicht auf den Grafikchip warten: Der Thread wechselt das Bild, sobald er fertig ist */
static void swap_async(void)
{
    s_pending = 1;
    sceKernelSignalSema(s_kick_sema, 1);
}

static void finish_sync(void)
{
    uint32_t t0 = sceKernelGetSystemTimeLow();
    sceGuFinish();
    sceGuSync(0, 0);
    s_gpu_us += sceKernelGetSystemTimeLow() - t0;
}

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
    int async = s_async && s_frame_safe;
    s_up_src = NULL;
    s_frame_safe = 0;
    if (async)
        sceGuFinish();          /* Grafikchip zeichnet, während hier gerechnet oder gewartet wird */
    else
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
    int late = (int)(now - s_sched) >= 0;
    if (late)
        s_late_frames++;
    else if (s_hurry)
        s_sched = now;          /* Plan vorziehen: Das Spiel arbeitet vor und füllt den Tonvorrat */
    if (late || s_hurry) {
        if (async) {
            swap_async();
            return;
        }
    } else {
        uint32_t t0 = sceKernelGetSystemTimeLow();
        while ((int)(sceDisplayGetVcount() - s_sched) < 0)
            sceDisplayWaitVblankStartCB();
        s_wait_us += sceKernelGetSystemTimeLow() - t0;
    }
    if (async)
        finish_sync();          /* meist längst fertig: der Grafikchip hat während des Wartens gezeichnet */
    swap();
}

void lm_gfx_end(int vsync)
{
    int async = s_async && s_frame_safe && vsync == GFX_VSYNC_ADAPTIVE;
    s_up_src = NULL;
    s_frame_safe = 0;
    if (async) {
        sceGuFinish();
        int late = sceDisplayGetVcount() != s_last_vcount;
        if (late || s_hurry) {
            s_late_frames += late;
            swap_async();
            s_sched_valid = 0;
            return;
        }
        uint32_t t0 = sceKernelGetSystemTimeLow();
        sceDisplayWaitVblankStartCB();
        s_wait_us += sceKernelGetSystemTimeLow() - t0;
        finish_sync();
        swap();
        s_sched_valid = 0;
        return;
    }
    finish_sync();
    if (vsync == GFX_VSYNC_ADAPTIVE) {
        /* Ist seit dem letzten Bildwechsel schon ein V-Blank vergangen, kommt der
         * Frame zu spät. Dann nicht auf den nächsten warten – sonst fällt das Spiel
         * schon bei knapp 17 ms Rechenzeit auf 30 Bilder/s, also halbe Geschwindigkeit. */
        if (sceDisplayGetVcount() != s_last_vcount) {
            s_late_frames++;
        } else if (!s_hurry) {
            uint32_t t0 = sceKernelGetSystemTimeLow();
            sceDisplayWaitVblankStartCB();
            s_wait_us += sceKernelGetSystemTimeLow() - t0;
        }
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

void lm_gfx_blit_alpha_up(const void *tex, int psm, int tw, int th, int tbw, int src_w, int src_h,
                          float dx, float dy, float dw, float dh, uint32_t modulate)
{
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(psm, 0, 0, GU_FALSE);
    sceGuTexImage(0, tw, th, tbw, tex);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexFlush();
    /* Oberkante des Bilds → linker Rand, links → unten */
    float w = (float)src_w, h = (float)src_h;
    VertTC *v = sceGuGetMemory(6 * sizeof(VertTC));
    VertTC tl = { 0, 0, modulate, dx, dy + dh, 0 }, tr = { w, 0, modulate, dx, dy, 0 };
    VertTC bl = { 0, h, modulate, dx + dw, dy + dh, 0 }, br = { w, h, modulate, dx + dw, dy, 0 };
    v[0] = tl; v[1] = tr; v[2] = bl;
    v[3] = tr; v[4] = br; v[5] = bl;
    sceGuDrawArray(GU_TRIANGLES, FMT_TC, 6, 0, v);
    sceGuDisable(GU_TEXTURE_2D);
}

void lm_gfx_clip(float x, float y, float w, float h)
{
    int x0 = x < 0 ? 0 : (int)x, y0 = y < 0 ? 0 : (int)y;
    int x1 = (int)(x + w + 0.5f), y1 = (int)(y + h + 0.5f);
    if (x1 > SCR_W) x1 = SCR_W;
    if (y1 > SCR_H) y1 = SCR_H;
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    sceGuScissor(x0, y0, x1, y1);
}

void lm_gfx_clip_reset(void) { sceGuScissor(0, 0, SCR_W, SCR_H); }

static void blit_impl(const void *tex, int psm, int tw, int th, int tbw,
                      int src_w, int src_h, float dx, float dy, float dw, float dh,
                      int linear, uint32_t modulate, int use_alpha)
{
    enum { SLICE = 64 };
    int slices = (src_w + SLICE - 1) / SLICE;

    if (s_up_src && tex == s_up_src && psm == s_up_psm && tbw == s_up_tbw) {
        tex = VRAM_TEX;          /* mit lm_gfx_upload in den Grafikspeicher kopiert */
        tbw = 512;
    }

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
}
