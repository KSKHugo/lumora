/* Lumora – Gestaltung: Farben, Schrift, Hintergrund, Kopf- und Fußzeile. MIT-Lizenz. */
#include "theme.h"

#include <intraFont.h>
#include <math.h>
#include <psppower.h>
#include <psprtc.h>
#include <stdio.h>

static intraFont *s_font[2];
static float s_time;

void theme_init(void)
{
    intraFontInit();
    s_font[FONT_REGULAR] = intraFontLoad("flash0:/font/ltn0.pgf", INTRAFONT_CACHE_ASCII | INTRAFONT_STRING_UTF8);
    s_font[FONT_BOLD] = intraFontLoad("flash0:/font/ltn4.pgf", INTRAFONT_CACHE_ASCII | INTRAFONT_STRING_UTF8);
    if (!s_font[FONT_BOLD])
        s_font[FONT_BOLD] = s_font[FONT_REGULAR];
}

void theme_shutdown(void)
{
    if (s_font[FONT_BOLD] && s_font[FONT_BOLD] != s_font[FONT_REGULAR])
        intraFontUnload(s_font[FONT_BOLD]);
    if (s_font[FONT_REGULAR])
        intraFontUnload(s_font[FONT_REGULAR]);
    intraFontShutdown();
}

void theme_tick(void) { s_time += 1.0f / 60.0f; }

static unsigned align_flag(TextAlign a)
{
    return a == ALIGN_CENTER ? INTRAFONT_ALIGN_CENTER : a == ALIGN_RIGHT ? INTRAFONT_ALIGN_RIGHT : INTRAFONT_ALIGN_LEFT;
}

float text_draw(FontKind f, float x, float y, float size, uint32_t color, TextAlign a, const char *s)
{
    intraFont *font = s_font[f];
    if (!font || !s)
        return x;
    intraFontSetStyle(font, size, color, RGBA(0, 0, 0, 0x60), 0.0f, align_flag(a));
    return intraFontPrint(font, x, y, s);
}

float text_width(FontKind f, float size, const char *s)
{
    intraFont *font = s_font[f];
    if (!font || !s)
        return 0.0f;
    intraFontSetStyle(font, size, 0xFFFFFFFF, 0, 0.0f, 0);
    return intraFontMeasureText(font, s);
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
    gfx_line_strip(pts, N, color);
}

void theme_background(uint32_t top, uint32_t bottom)
{
    gfx_rect_vgrad(0, 0, SCR_W, SCR_H, top, bottom);
    wave(186, 18, 0.012f, 0.6f, 0.0f, RGBA(0x38, 0xE1, 0xFF, 0x70));
    wave(194, 14, 0.010f, 0.45f, 1.7f, RGBA(0x8B, 0x5C, 0xF6, 0x60));
    wave(200, 20, 0.008f, 0.35f, 3.1f, RGBA(0xF4, 0x72, 0xB6, 0x40));
    wave(190, 10, 0.016f, 0.8f, 4.4f, RGBA(0xFF, 0xFF, 0xFF, 0x30));
}

/* ---------------------------------------------------------------- Kopfzeile */

static void logo_mark(float x, float y)
{
    /* Kleines Lumora-Zeichen: Kapsel mit Welle */
    gfx_rect_hgrad(x, y, 18, 10, C_CYAN, C_PINK);
    gfx_rect(x + 1.5f, y + 1.5f, 15, 7, C_NAVY_TOP);
    float pts[] = { x + 2, y + 7, x + 6, y + 3.5f, x + 9, y + 5, x + 12, y + 6.5f, x + 16, y + 3 };
    gfx_line_strip(pts, 5, C_CYAN);
}

void theme_header(const char *title, const char *subtitle)
{
    gfx_rect_vgrad(0, 0, SCR_W, 22, RGBA(0, 0, 0, 0x50), RGBA(0, 0, 0, 0x00));
    logo_mark(8, 6);
    float x = text_draw(FONT_BOLD, 32, 15, 0.62f, C_TEXT, ALIGN_LEFT, title);
    if (subtitle)
        text_draw(FONT_REGULAR, x + 8, 15, 0.55f, C_MUTED, ALIGN_LEFT, subtitle);

    char right[64];
    ScePspDateTime t;
    sceRtcGetCurrentClockLocalTime(&t);
    int bat = scePowerGetBatteryLifePercent();
    if (bat >= 0)
        snprintf(right, sizeof(right), "%d %%   %02d:%02d", bat, t.hour, t.minute);
    else
        snprintf(right, sizeof(right), "%02d:%02d", t.hour, t.minute);
    text_draw(FONT_REGULAR, SCR_W - 8, 15, 0.55f, C_TEXT, ALIGN_RIGHT, right);
}

/* ---------------------------------------------------------------- Tasten-Symbole */

void theme_glyph(ButtonGlyph g, float cx, float cy)
{
    gfx_circle(cx, cy, 6.0f, RGBA(0xFF, 0xFF, 0xFF, 0x28), 1);
    switch (g) {
    case BTN_CROSS: {
        float a[] = { cx - 3, cy - 3, cx + 3, cy + 3 };
        float b[] = { cx + 3, cy - 3, cx - 3, cy + 3 };
        gfx_line_strip(a, 2, RGB(0x9C, 0xC2, 0xFF));
        gfx_line_strip(b, 2, RGB(0x9C, 0xC2, 0xFF));
        break;
    }
    case BTN_CIRCLE:
        gfx_circle(cx, cy, 3.4f, RGB(0xFF, 0x8A, 0x9B), 0);
        break;
    case BTN_TRIANGLE: {
        float t[] = { cx, cy - 3.6f, cx + 3.6f, cy + 2.6f, cx - 3.6f, cy + 2.6f, cx, cy - 3.6f };
        gfx_line_strip(t, 4, RGB(0x6E, 0xF0, 0xBD));
        break;
    }
    case BTN_SQUARE: {
        float s[] = { cx - 3, cy - 3, cx + 3, cy - 3, cx + 3, cy + 3, cx - 3, cy + 3, cx - 3, cy - 3 };
        gfx_line_strip(s, 5, RGB(0xFF, 0xA3, 0xE3));
        break;
    }
    }
}

void theme_hints(int count, const ButtonGlyph *glyphs, const char *const *labels, const char *right)
{
    gfx_rect_vgrad(0, SCR_H - 24, SCR_W, 24, RGBA(0, 0, 0, 0x00), RGBA(0, 0, 0, 0x90));
    float x = 12;
    for (int i = 0; i < count; i++) {
        theme_glyph(glyphs[i], x + 6, SCR_H - 11);
        x = text_draw(FONT_REGULAR, x + 15, SCR_H - 7, 0.55f, C_TEXT, ALIGN_LEFT, labels[i]) + 12;
    }
    if (right)
        text_draw(FONT_REGULAR, SCR_W - 10, SCR_H - 7, 0.55f, C_MUTED, ALIGN_RIGHT, right);
}

void theme_row(float x, float y, float w, float h, int selected)
{
    if (selected) {
        gfx_rect_hgrad(x, y, w, h, RGBA(0xFF, 0xFF, 0xFF, 0xF2), RGBA(0xFF, 0xFF, 0xFF, 0xD0));
        gfx_rect_vgrad(x, y, 3, h, C_CYAN, C_PINK);
    }
}

void theme_toast(const char *text)
{
    if (!text || !*text)
        return;
    float w = text_width(FONT_REGULAR, 0.6f, text) + 24;
    float x = (SCR_W - w) / 2;
    gfx_rect(x, 30, w, 22, RGBA(0x07, 0x0A, 0x19, 0xD8));
    gfx_rect_hgrad(x, 50, w, 2, C_CYAN, C_PINK);
    text_draw(FONT_REGULAR, SCR_W / 2.0f, 45, 0.6f, C_TEXT, ALIGN_CENTER, text);
}
