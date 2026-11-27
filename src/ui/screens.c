/* Lumora – Bildschirme der Hülle: ROM-Auswahl, Pause-Menü, Meldungen. MIT-Lizenz. */
#include "screens.h"

#include <pspctrl.h>
#include <pspkernel.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../core/core.h"
#include "../platform/fs.h"
#include "../platform/input.h"
#include "theme.h"

Settings g_settings = { VIEW_ASPECT, 1, 0 };

#define MAX_ROMS 1024
#define ROWS 10
#define ROW_H 19

static FsEntry s_roms[MAX_ROMS];

/* ---------------------------------------------------------------- Spielbild */

void draw_game_frame(unsigned int modulate)
{
    const CoreFrame *f = core_frame();
    if (!f->valid)
        return;
    float w, h;
    switch (g_settings.view) {
    case VIEW_FULL:
        w = SCR_W; h = SCR_H;
        break;
    case VIEW_ORIGINAL:
        w = (float)f->width; h = (float)f->height;
        if (w > SCR_W || h > SCR_H) { w = SCR_W; h = SCR_H; }
        break;
    case VIEW_ASPECT:
    default:
        h = SCR_H;
        w = h * f->aspect;
        if (w > SCR_W) { w = SCR_W; h = w / f->aspect; }
        break;
    }
    float x = (SCR_W - w) / 2.0f, y = (SCR_H - h) / 2.0f;
    gfx_blit(f->pixels, f->psm, f->tex_w, f->tex_h, f->stride, f->width, f->height,
             x, y, w, h, g_settings.smooth && g_settings.view != VIEW_ORIGINAL, modulate);
}

/* ---------------------------------------------------------------- ROM-Auswahl */

static void format_size(unsigned long bytes, char *out, size_t n)
{
    if (bytes >= 1024 * 1024)
        snprintf(out, n, "%lu,%lu MB", bytes / (1024 * 1024), (bytes % (1024 * 1024)) * 10 / (1024 * 1024));
    else
        snprintf(out, n, "%lu KB", bytes / 1024);
}

int screen_browser(const char *system_name, char *out_path, size_t out_size)
{
    int count = fs_list(core_rom_dir(), core_extensions(), s_roms, MAX_ROMS);
    int sel = 0, top = 0;
    char sub[96];

    input_wait_release();
    for (;;) {
        if (g_quit_requested)
            return 0;
        input_update();
        uint32_t k = input_repeat();

        if (count > 0) {
            if (k & PSP_CTRL_UP) sel = (sel - 1 + count) % count;
            if (k & PSP_CTRL_DOWN) sel = (sel + 1) % count;
            if (k & PSP_CTRL_LTRIGGER) sel = sel - ROWS < 0 ? 0 : sel - ROWS;
            if (k & PSP_CTRL_RTRIGGER) sel = sel + ROWS >= count ? count - 1 : sel + ROWS;
            if (k & PSP_CTRL_CROSS) {
                snprintf(out_path, out_size, "%s/%s", core_rom_dir(), s_roms[sel].name);
                return 1;
            }
        }
        if (k & PSP_CTRL_TRIANGLE) {
            count = fs_list(core_rom_dir(), core_extensions(), s_roms, MAX_ROMS);
            sel = top = 0;
        }
        if (k & PSP_CTRL_CIRCLE)
            return 0;

        if (sel < top) top = sel;
        if (sel >= top + ROWS) top = sel - ROWS + 1;

        theme_tick();
        gfx_begin(C_NAVY_BOT);
        theme_background(C_NAVY_TOP, C_NAVY_BOT);
        snprintf(sub, sizeof(sub), "· %d %s · Kern: %s", count, count == 1 ? "Spiel" : "Spiele", core_name());
        theme_header(system_name, sub);

        if (count == 0) {
            text_draw(FONT_BOLD, SCR_W / 2.0f, 110, 0.8f, C_TEXT, ALIGN_CENTER, "Noch keine Spiele gefunden");
            text_draw(FONT_REGULAR, SCR_W / 2.0f, 134, 0.6f, C_MUTED, ALIGN_CENTER, "Kopiere deine Spiele in diesen Ordner:");
            text_draw(FONT_BOLD, SCR_W / 2.0f, 154, 0.62f, C_CYAN, ALIGN_CENTER, core_rom_dir());
            char exts[128] = "Dateitypen:";
            const char *e = core_extensions();
            while (e && *e && strlen(exts) < sizeof(exts) - 8) {
                strcat(exts, " .");
                size_t n = strcspn(e, "|");
                strncat(exts, e, n);
                e += n;
                if (*e == '|') e++;
            }
            text_draw(FONT_REGULAR, SCR_W / 2.0f, 178, 0.55f, C_DIM, ALIGN_CENTER, exts);
        } else {
            for (int i = 0; i < ROWS && top + i < count; i++) {
                int idx = top + i;
                float y = 32 + i * ROW_H;
                int on = idx == sel;
                theme_row(10, y, SCR_W - 20, ROW_H - 2, on);
                char stem[200], size[24];
                fs_stem(s_roms[idx].name, stem, sizeof(stem));
                format_size(s_roms[idx].size, size, sizeof(size));
                text_draw(on ? FONT_BOLD : FONT_REGULAR, 22, y + 13, 0.62f, on ? C_INK : C_TEXT, ALIGN_LEFT, stem);
                text_draw(FONT_REGULAR, SCR_W - 22, y + 13, 0.5f, on ? RGBA(0x0B, 0x0F, 0x26, 0x99) : C_DIM, ALIGN_RIGHT, size);
            }
            /* Scrollbalken */
            if (count > ROWS) {
                float h = (ROWS * ROW_H) * ROWS / (float)count;
                float y = 32 + (ROWS * ROW_H - h) * top / (float)(count - ROWS);
                gfx_rect(SCR_W - 6, 32, 2, ROWS * ROW_H, RGBA(0xFF, 0xFF, 0xFF, 0x20));
                gfx_rect(SCR_W - 6, y, 2, h, C_CYAN);
            }
        }

        static const ButtonGlyph g[] = { BTN_CROSS, BTN_TRIANGLE, BTN_CIRCLE };
        static const char *const l[] = { "Spielen", "Neu einlesen", "Beenden" };
        theme_hints(3, g, l, "L/R blättern");
        gfx_end(1);
    }
}

/* ---------------------------------------------------------------- Pause-Menü */

enum { P_RESUME, P_SAVE, P_LOAD, P_SLOT, P_VIEW, P_FILTER, P_RESET, P_QUIT, P_COUNT };

PauseResult screen_pause(const char *game_title)
{
    static const char *views[] = { "Seitenverhältnis", "Vollbild", "Original (1:1)" };
    int sel = 0;
    char toast[64] = "";
    int toast_t = 0;

    core_sram_save();
    fs_log("[Lumora] Pause-Menü geöffnet\n");
    input_wait_release();

    for (;;) {
        if (g_quit_requested)
            return PAUSE_QUIT_GAME;
        input_update();
        uint32_t k = input_repeat();

        if (k & PSP_CTRL_UP) sel = (sel - 1 + P_COUNT) % P_COUNT;
        if (k & PSP_CTRL_DOWN) sel = (sel + 1) % P_COUNT;
        int dir = (k & PSP_CTRL_RIGHT) ? 1 : (k & PSP_CTRL_LEFT) ? -1 : 0;
        if (dir) {
            if (sel == P_SLOT) g_settings.slot = (g_settings.slot + dir + 10) % 10;
            if (sel == P_VIEW) g_settings.view = (ViewMode)((g_settings.view + dir + VIEW_COUNT) % VIEW_COUNT);
            if (sel == P_FILTER) g_settings.smooth = !g_settings.smooth;
        }
        if (k & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) {
            input_wait_release();
            return PAUSE_RESUME;
        }
        if (k & PSP_CTRL_CROSS) {
            switch (sel) {
            case P_RESUME:
                input_wait_release();
                return PAUSE_RESUME;
            case P_SAVE:
                snprintf(toast, sizeof(toast), core_state_save(g_settings.slot) == 0 ? "Gespeichert in Slot %d" : "Speichern fehlgeschlagen (Slot %d)", g_settings.slot);
                fs_log("[Lumora] %s\n", toast);
                toast_t = 120;
                break;
            case P_LOAD:
                if (core_state_load(g_settings.slot) == 0) {
                    fs_log("[Lumora] Spielstand aus Slot %d geladen\n", g_settings.slot);
                    input_wait_release();
                    core_osd("Spielstand geladen", 90);
                    return PAUSE_RESUME;
                }
                snprintf(toast, sizeof(toast), "Slot %d ist leer", g_settings.slot);
                toast_t = 120;
                break;
            case P_RESET:
                core_reset();
                input_wait_release();
                return PAUSE_RESUME;
            case P_QUIT:
                input_wait_release();
                return PAUSE_QUIT_GAME;
            case P_FILTER:
                g_settings.smooth = !g_settings.smooth;
                break;
            case P_VIEW:
                g_settings.view = (ViewMode)((g_settings.view + 1) % VIEW_COUNT);
                break;
            case P_SLOT:
                g_settings.slot = (g_settings.slot + 1) % 10;
                break;
            }
        }

        theme_tick();
        gfx_begin(RGB(0, 0, 0));
        draw_game_frame(RGBA(0x60, 0x60, 0x70, 0xFF));
        gfx_rect_hgrad(0, 0, 300, SCR_H, RGBA(0x07, 0x0A, 0x19, 0xF0), RGBA(0x07, 0x0A, 0x19, 0x00));
        theme_header(game_title, NULL);

        char slot_label[48], items[P_COUNT][64];
        snprintf(slot_label, sizeof(slot_label), "< %d >%s", g_settings.slot, core_state_exists(g_settings.slot) ? "  belegt" : "  leer");
        snprintf(items[P_RESUME], 64, "Fortsetzen");
        snprintf(items[P_SAVE], 64, "Spielstand speichern");
        snprintf(items[P_LOAD], 64, "Spielstand laden");
        snprintf(items[P_SLOT], 64, "Slot");
        snprintf(items[P_VIEW], 64, "Bildformat");
        snprintf(items[P_FILTER], 64, "Bildfilter");
        snprintf(items[P_RESET], 64, "Neu starten");
        snprintf(items[P_QUIT], 64, "Spiel beenden");

        for (int i = 0; i < P_COUNT; i++) {
            float y = 34 + i * 25;
            int on = i == sel;
            theme_row(12, y, 236, 21, on);
            text_draw(on ? FONT_BOLD : FONT_REGULAR, 24, y + 15, 0.66f, on ? C_INK : C_TEXT, ALIGN_LEFT, items[i]);
            const char *val = NULL;
            char buf[48];
            if (i == P_SLOT) val = slot_label;
            if (i == P_VIEW) { snprintf(buf, sizeof(buf), "< %s >", views[g_settings.view]); val = buf; }
            if (i == P_FILTER) val = g_settings.smooth ? "< Weich >" : "< Scharf >";
            if (val)
                text_draw(FONT_REGULAR, 240, y + 15, 0.55f, on ? C_INK : C_MUTED, ALIGN_RIGHT, val);
        }

        if (toast_t > 0) {
            theme_toast(toast);
            toast_t--;
        }
        static const ButtonGlyph g[] = { BTN_CROSS, BTN_CIRCLE };
        static const char *const l[] = { "Auswählen", "Weiterspielen" };
        theme_hints(2, g, l, core_name());
        gfx_end(1);
    }
}

/* ---------------------------------------------------------------- Meldung */

void screen_message(const char *title, const char *text)
{
    input_wait_release();
    for (;;) {
        if (g_quit_requested)
            return;
        input_update();
        if (input_pressed() & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE))
            break;
        theme_tick();
        gfx_begin(C_NAVY_BOT);
        theme_background(C_NAVY_TOP, C_NAVY_BOT);
        theme_header("Lumora", NULL);
        text_draw(FONT_BOLD, SCR_W / 2.0f, 116, 0.8f, C_TEXT, ALIGN_CENTER, title);
        text_draw(FONT_REGULAR, SCR_W / 2.0f, 142, 0.6f, C_MUTED, ALIGN_CENTER, text);
        static const ButtonGlyph g[] = { BTN_CROSS };
        static const char *const l[] = { "OK" };
        theme_hints(1, g, l, NULL);
        gfx_end(1);
    }
    input_wait_release();
}
