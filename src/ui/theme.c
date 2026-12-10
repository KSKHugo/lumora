/* Lumora – Gestaltung: Farben, Schrift, Hintergrund, Kopf- und Fußzeile. MIT-Lizenz. */
#include "theme.h"

#include <math.h>
#include <pspgu.h>
#include <pspkernel.h>
#include <psppower.h>
#include <psprtc.h>
#include <stdio.h>
#include <string.h>

#include "font_data.h"
#include "../platform/fs.h"

static float s_time;

/* ---------------------------------------------------------------- Schrift (eingebettete Atlanten)
 * Inter für lateinische Schrift, Noto Sans JP für Japanisch. Die Atlanten sind 4-Bit-Alphawerte
 * (GU_PSM_T4, zwei Pixel pro Byte). Eine Graustufen-CLUT macht daraus weiße Pixel mit Alpha;
 * die Textfarbe kommt per GU_TFX_MODULATE aus der Vertex-Farbe. */

static uint32_t __attribute__((aligned(64))) s_clut[16];
#define GLYPH_TABLE 0x2600
static uint16_t s_glyph_of[GLYPH_TABLE];   /* Codepoint → Glyphindex + 1 (0 = fehlt) */

typedef struct { float u, v; uint32_t color; float x, y, z; } GlyphVert;

void lm_theme_init(void)
{
    for (int i = 0; i < 16; i++)
        s_clut[i] = ((uint32_t)(i * 17) << 24) | 0x00FFFFFFu;
    sceKernelDcacheWritebackRange(s_clut, sizeof(s_clut));
    for (int f = 0; f < FONT_FACES; f++)
        sceKernelDcacheWritebackRange(font_faces[f].atlas, font_faces[f].w * font_faces[f].h / 2);
    memset(s_glyph_of, 0, sizeof(s_glyph_of));
    for (int i = 0; i < FONT_GLYPHS; i++)
        if (font_codepoints[i] < GLYPH_TABLE)
            s_glyph_of[font_codepoints[i]] = (uint16_t)(i + 1);
}

void lm_theme_shutdown(void) {}

void lm_theme_debug(const char *when)
{
    uint32_t a = 0, c = 0;
    for (int f = 0; f < FONT_FACES; f++)
        for (int i = 0; i < font_faces[f].w * font_faces[f].h / 2; i++)
            a += font_faces[f].atlas[i];
    for (int i = 0; i < 16; i++)
        c += s_clut[i];
    lm_fs_log("[Lumora] Debug %s: Atlas-Summe=%u CLUT-Summe=%u clut=%p atlas0=%p\n", when, (unsigned)a, (unsigned)c,
              (void *)s_clut, (const void *)font_faces[0].atlas);
}

void lm_theme_tick(void) { s_time += 1.0f / 60.0f; }

/* size wie bisher (0,5–0,8) → Pixelhöhe ≈ size × 20 */
static const FontFace *pick_face(FontKind f, float size, float *scale)
{
    float px = size * 20.0f;
    const FontFace *best = &font_faces[0];
    float best_d = 1e9f;
    for (int i = 0; i < FONT_FACES; i++) {
        const FontFace *ff = &font_faces[i];
        if (ff->bold != (f == FONT_BOLD))
            continue;
        float d = fabsf((float)ff->px - px);
        if (d < best_d) { best_d = d; best = ff; }
    }
    *scale = px / (float)best->px;
    if (fabsf(*scale - 1.0f) < 0.08f)
        *scale = 1.0f;   /* nahe am Raster: pixelgenau und scharf zeichnen */
    return best;
}

static uint32_t utf8_next(const char **p)
{
    const unsigned char *s = (const unsigned char *)*p;
    uint32_t c = s[0];
    int n = 1;
    if (c >= 0xF0 && s[1] && s[2] && s[3]) { c = ((c & 7) << 18) | ((s[1] & 63) << 12) | ((s[2] & 63) << 6) | (s[3] & 63); n = 4; }
    else if (c >= 0xE0 && s[1] && s[2]) { c = ((c & 15) << 12) | ((s[1] & 63) << 6) | (s[2] & 63); n = 3; }
    else if (c >= 0xC0 && s[1]) { c = ((c & 31) << 6) | (s[1] & 63); n = 2; }
    *p += n;
    return c;
}

static int glyph_index(uint32_t cp)
{
    if (cp < GLYPH_TABLE) {
        int g = s_glyph_of[cp];
        return g ? g - 1 : s_glyph_of['?'] - 1;
    }
    /* Zusätzliche Zeichen (Kana, Kanji …) liegen aufsteigend sortiert hinter den Grundzeichen. */
    int lo = FONT_BASE_GLYPHS, hi = FONT_GLYPHS - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (font_codepoints[mid] == cp) return mid;
        if (font_codepoints[mid] < cp) lo = mid + 1; else hi = mid - 1;
    }
    return s_glyph_of['?'] - 1;
}

float lm_text_width(FontKind f, float size, const char *s)
{
    if (!s)
        return 0.0f;
    float scale;
    const FontFace *ff = pick_face(f, size, &scale);
    float w = 0.0f;
    while (*s)
        w += ff->glyphs[glyph_index(utf8_next(&s))][3] / 16.0f;
    return w * scale;
}

void lm_text_fit(FontKind f, float size, char *s, size_t cap, float maxw)
{
    if (!s || lm_text_width(f, size, s) <= maxw)
        return;
    float scale;
    const FontFace *ff = pick_face(f, size, &scale);
    float budget = maxw - lm_text_width(f, size, "…"), w = 0.0f;
    const char *p = s, *cut = s;
    while (*p) {
        const char *q = p;
        float gw = ff->glyphs[glyph_index(utf8_next(&q))][3] / 16.0f * scale;
        if (w + gw > budget)
            break;
        w += gw;
        p = q;
        cut = p;
    }
    size_t n = (size_t)(cut - s);
    while (n > 0 && s[n - 1] == ' ')
        n--;
    if (n + 4 > cap)
        n = cap > 4 ? cap - 4 : 0;
    memcpy(s + n, "…", 4);   /* "…" = 3 Bytes + NUL */
}

static void draw_run(const FontFace *ff, float scale, float x, float y, uint32_t color, const char *s)
{
    int n = 0;
    for (const char *p = s; *p; n++)
        utf8_next(&p);
    if (!n)
        return;
    GlyphVert *v = sceGuGetMemory(n * 2 * sizeof(GlyphVert));
    float pen = x, top = y - (ff->asc + 1) * scale;
    int k = 0;
    while (*s) {
        const uint16_t *g = ff->glyphs[glyph_index(utf8_next(&s))];
        float gx = pen - 1.0f * scale;
        v[k++] = (GlyphVert){ (float)g[0], (float)g[1], color, gx, top, 0 };
        v[k++] = (GlyphVert){ (float)(g[0] + g[2]), (float)(g[1] + ff->cell_h), color,
                              gx + g[2] * scale, top + ff->cell_h * scale, 0 };
        pen += g[3] / 16.0f * scale;
    }
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, k, 0, v);
}

float lm_text_draw(FontKind f, float x, float y, float size, uint32_t color, TextAlign a, const char *s)
{
    if (!s || !*s)
        return x;
    float scale;
    const FontFace *ff = pick_face(f, size, &scale);
    float w = lm_text_width(f, size, s);
    if (a == ALIGN_CENTER) x -= w / 2.0f;
    if (a == ALIGN_RIGHT) x -= w;
    if (scale == 1.0f) { x = floorf(x + 0.5f); y = floorf(y + 0.5f); }

    sceGuEnable(GU_TEXTURE_2D);
    sceGuClutMode(GU_PSM_8888, 0, 0x0F, 0);
    sceGuClutLoad(16 / 8, s_clut);
    sceGuTexMode(GU_PSM_T4, 0, 0, GU_FALSE);
    sceGuTexImage(0, ff->w, ff->h, ff->w, ff->atlas);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(scale == 1.0f ? GU_NEAREST : GU_LINEAR, scale == 1.0f ? GU_NEAREST : GU_LINEAR);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexFlush();

    /* Weicher Schatten nur für helle Schrift (Lesbarkeit auf Wellen und Spielbild). */
    uint32_t lum = (color & 0xFF) + ((color >> 8) & 0xFF) + ((color >> 16) & 0xFF);
    if (lum > 300)
        draw_run(ff, scale, x + 1, y + 1, ((color >> 24) / 3) << 24, s);
    draw_run(ff, scale, x, y, color, s);
    sceGuDisable(GU_TEXTURE_2D);
    return x + w;
}

/* Hochkant: Text läuft von unten nach oben (um 90° gegen den Uhrzeigersinn gedreht).
 * Ein Punkt (tx, ty) der waagerechten Zeile landet bei (x + ty, y − tx). */
static void draw_run_up(const FontFace *ff, float scale, float x, float y, uint32_t color, const char *s)
{
    int n = 0;
    for (const char *p = s; *p; n++)
        utf8_next(&p);
    if (!n)
        return;
    GlyphVert *v = sceGuGetMemory(n * 6 * sizeof(GlyphVert));
    float pen = 0.0f, top = -(ff->asc + 1) * scale, bot = top + ff->cell_h * scale;
    int k = 0;
    while (*s) {
        const uint16_t *g = ff->glyphs[glyph_index(utf8_next(&s))];
        float l = pen - 1.0f * scale, r = l + g[2] * scale;
        float u0 = g[0], u1 = (float)(g[0] + g[2]), v0 = g[1], v1 = (float)(g[1] + ff->cell_h);
        GlyphVert tl = { u0, v0, color, x + top, y - l, 0 }, tr = { u1, v0, color, x + top, y - r, 0 };
        GlyphVert bl = { u0, v1, color, x + bot, y - l, 0 }, br = { u1, v1, color, x + bot, y - r, 0 };
        v[k++] = tl; v[k++] = tr; v[k++] = bl;
        v[k++] = tr; v[k++] = br; v[k++] = bl;
        pen += g[3] / 16.0f * scale;
    }
    sceGuDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, k, 0, v);
}

void lm_text_draw_up(FontKind f, float x, float y, float size, uint32_t color, TextAlign a, const char *s)
{
    if (!s || !*s)
        return;
    float scale;
    const FontFace *ff = pick_face(f, size, &scale);
    float w = lm_text_width(f, size, s);
    if (a == ALIGN_CENTER) y += w / 2.0f;
    if (a == ALIGN_RIGHT) y += w;
    sceGuEnable(GU_TEXTURE_2D);
    sceGuClutMode(GU_PSM_8888, 0, 0x0F, 0);
    sceGuClutLoad(16 / 8, s_clut);
    sceGuTexMode(GU_PSM_T4, 0, 0, GU_FALSE);
    sceGuTexImage(0, ff->w, ff->h, ff->w, ff->atlas);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexFlush();
    draw_run_up(ff, scale, x, y, color, s);
    sceGuDisable(GU_TEXTURE_2D);
}

/* ---------------------------------------------------------------- Hintergrund mit XMB-Wellen */

static void wave(float base, float amp, float freq, float speed, float phase, uint32_t color)
{
    enum { N = 49 };
    float pts[N * 2];
    for (int i = 0; i < N; i++) {
        float x = (float)i * (SCR_W / (float)(N - 1));
        float t = s_time * speed + phase;
        pts[2 * i] = x;
        pts[2 * i + 1] = base + sinf(x * freq + t) * amp + sinf(x * freq * 0.37f - t * 0.6f) * amp * 0.5f;
    }
    lm_gfx_line_strip(pts, N, color);
}

void lm_theme_background(uint32_t top, uint32_t bottom)
{
    lm_gfx_rect_vgrad(0, 0, SCR_W, SCR_H, top, bottom);
    wave(186, 18, 0.012f, 0.6f, 0.0f, RGBA(0x38, 0xE1, 0xFF, 0x70));
    wave(194, 14, 0.010f, 0.45f, 1.7f, RGBA(0x8B, 0x5C, 0xF6, 0x60));
    wave(200, 20, 0.008f, 0.35f, 3.1f, RGBA(0xF4, 0x72, 0xB6, 0x40));
    wave(190, 10, 0.016f, 0.8f, 4.4f, RGBA(0xFF, 0xFF, 0xFF, 0x30));
}

/* ---------------------------------------------------------------- Kopfzeile */

static void logo_mark(float x, float y)
{
    /* Kleines Lumora-Zeichen: Kapsel mit Welle */
    lm_gfx_rect_hgrad(x, y, 18, 10, C_CYAN, C_PINK);
    lm_gfx_rect(x + 1.5f, y + 1.5f, 15, 7, C_NAVY_TOP);
    float pts[] = { x + 2, y + 7, x + 6, y + 3.5f, x + 9, y + 5, x + 12, y + 6.5f, x + 16, y + 3 };
    lm_gfx_line_strip(pts, 5, C_CYAN);
}

void lm_theme_header(const char *title, const char *subtitle)
{
    lm_gfx_rect_vgrad(0, 0, SCR_W, 22, RGBA(0, 0, 0, 0x50), RGBA(0, 0, 0, 0x00));
    logo_mark(8, 6);
    float x = lm_text_draw(FONT_BOLD, 32, 15, 0.62f, C_TEXT, ALIGN_LEFT, title);
    if (subtitle)
        lm_text_draw(FONT_REGULAR, x + 8, 15, 0.55f, C_MUTED, ALIGN_LEFT, subtitle);

    char right[64];
    ScePspDateTime t;
    sceRtcGetCurrentClockLocalTime(&t);
    int bat = scePowerGetBatteryLifePercent();
    if (bat >= 0)
        snprintf(right, sizeof(right), "%d %%   %02d:%02d", bat, t.hour, t.minute);
    else
        snprintf(right, sizeof(right), "%02d:%02d", t.hour, t.minute);
    lm_text_draw(FONT_REGULAR, SCR_W - 8, 15, 0.55f, C_TEXT, ALIGN_RIGHT, right);
}

/* ---------------------------------------------------------------- Tasten-Symbole */

void lm_theme_glyph(ButtonGlyph g, float cx, float cy)
{
    lm_gfx_circle(cx, cy, 6.0f, RGBA(0xFF, 0xFF, 0xFF, 0x28), 1);
    switch (g) {
    case BTN_CROSS: {
        float a[] = { cx - 3, cy - 3, cx + 3, cy + 3 };
        float b[] = { cx + 3, cy - 3, cx - 3, cy + 3 };
        lm_gfx_line_strip(a, 2, RGB(0x9C, 0xC2, 0xFF));
        lm_gfx_line_strip(b, 2, RGB(0x9C, 0xC2, 0xFF));
        break;
    }
    case BTN_CIRCLE:
        lm_gfx_circle(cx, cy, 3.4f, RGB(0xFF, 0x8A, 0x9B), 0);
        break;
    case BTN_TRIANGLE: {
        float t[] = { cx, cy - 3.6f, cx + 3.6f, cy + 2.6f, cx - 3.6f, cy + 2.6f, cx, cy - 3.6f };
        lm_gfx_line_strip(t, 4, RGB(0x6E, 0xF0, 0xBD));
        break;
    }
    case BTN_SQUARE: {
        float s[] = { cx - 3, cy - 3, cx + 3, cy - 3, cx + 3, cy + 3, cx - 3, cy + 3, cx - 3, cy - 3 };
        lm_gfx_line_strip(s, 5, RGB(0xFF, 0xA3, 0xE3));
        break;
    }
    }
}

void lm_theme_hints(int count, const ButtonGlyph *glyphs, const char *const *labels, const char *right)
{
    lm_gfx_rect_vgrad(0, SCR_H - 24, SCR_W, 24, RGBA(0, 0, 0, 0x00), RGBA(0, 0, 0, 0x90));
    float x = 12;
    for (int i = 0; i < count; i++) {
        lm_theme_glyph(glyphs[i], x + 6, SCR_H - 11);
        x = lm_text_draw(FONT_REGULAR, x + 15, SCR_H - 7, 0.55f, C_TEXT, ALIGN_LEFT, labels[i]) + 12;
    }
    if (right) {
        /* Rechter Hinweis: wird kleiner, wenn er sonst in die Tasten links hineinliefe; reicht das nicht,
         * entfallen mittlere Teile („A · B · C“ → „A · C“) – der erste und der letzte bleiben stehen */
        char buf[192];
        snprintf(buf, sizeof(buf), "%s", right);
        float size = 0.55f, avail = SCR_W - 10 - (x + 4), w = lm_text_width(FONT_REGULAR, size, buf);
        const char *sep = " · ";
        while (w * (0.47f / 0.55f) > avail) {
            char *last = NULL, *p = buf, *q;
            while ((q = strstr(p, sep)) != NULL) { last = q; p = q + strlen(sep); }
            if (!last || last == strstr(buf, sep))
                break;   /* nur noch zwei Teile */
            char *prev = buf, *r = buf;
            while ((r = strstr(r, sep)) != NULL && r < last) { prev = r; r += strlen(sep); }
            memmove(prev, last, strlen(last) + 1);   /* Teil vor dem letzten entfernen */
            w = lm_text_width(FONT_REGULAR, size, buf);
        }
        if (w > avail && w > 0) {
            size *= avail / w;
            if (size < 0.45f)
                size = 0.45f;
        }
        lm_text_draw(FONT_REGULAR, SCR_W - 10, SCR_H - 7, size, C_MUTED, ALIGN_RIGHT, buf);
    }
}

void lm_theme_row(float x, float y, float w, float h, int selected)
{
    if (selected) {
        lm_gfx_rect_hgrad(x, y, w, h, RGBA(0xFF, 0xFF, 0xFF, 0xF2), RGBA(0xFF, 0xFF, 0xFF, 0xD0));
        lm_gfx_rect_vgrad(x, y, 3, h, C_CYAN, C_PINK);
    }
}

void lm_theme_toast(const char *text)
{
    if (!text || !*text)
        return;
    float w = lm_text_width(FONT_REGULAR, 0.6f, text) + 24;
    float x = (SCR_W - w) / 2;
    lm_gfx_rect(x, 30, w, 22, RGBA(0x07, 0x0A, 0x19, 0xD8));
    lm_gfx_rect_hgrad(x, 50, w, 2, C_CYAN, C_PINK);
    lm_text_draw(FONT_REGULAR, SCR_W / 2.0f, 45, 0.6f, C_TEXT, ALIGN_CENTER, text);
}
