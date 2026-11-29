/* Lumora – Bildschirme der Hülle: ROM-Auswahl, Pause-Menü, Meldungen. MIT-Lizenz. */
#include "screens.h"

#include <pspctrl.h>
#include <pspgu.h>
#include <pspkernel.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../core/core.h"
#include "../platform/fs.h"
#include "../platform/input.h"
#include "lang.h"
#include "theme.h"

Settings g_settings = { VIEW_ASPECT, 1, 0 };

#define MAX_ROMS 1024
#define ROWS 10
#define ROW_H 19

static FsEntry s_roms[MAX_ROMS];

/* ---------------------------------------------------------------- Spielbild */

void draw_game_frame(unsigned int modulate)
{
    const CoreFrame *f = lm_core_frame();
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
    lm_gfx_blit(f->pixels, f->psm, f->tex_w, f->tex_h, f->stride, f->width, f->height,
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

static int scan_roms(void)
{
    int count = 0;
    for (int d = 0; d < lm_core_rom_dir_count() && count < MAX_ROMS; d++) {
        int n = lm_fs_list(lm_core_rom_dir(d), lm_core_extensions(), s_roms + count, MAX_ROMS - count);
        for (int i = 0; i < n; i++)
            s_roms[count + i].tag = d;
        count += n;
    }
    lm_fs_sort(s_roms, count);
    return count;
}

int lm_screen_browser(const char *system_name, char *out_path, size_t out_size)
{
    int count = scan_roms();
    int multi = lm_core_rom_dir_count() > 1;
    int sel = 0, top = 0;
    char sub[96];

    lm_input_wait_release();
    for (;;) {
        if (g_quit_requested)
            return 0;
        lm_input_update();
        uint32_t k = lm_input_repeat();

        if (count > 0) {
            if (k & PSP_CTRL_UP) sel = (sel - 1 + count) % count;
            if (k & PSP_CTRL_DOWN) sel = (sel + 1) % count;
            if (k & PSP_CTRL_LTRIGGER) sel = sel - ROWS < 0 ? 0 : sel - ROWS;
            if (k & PSP_CTRL_RTRIGGER) sel = sel + ROWS >= count ? count - 1 : sel + ROWS;
            if (k & PSP_CTRL_CROSS) {
                snprintf(out_path, out_size, "%s/%s", lm_core_rom_dir(s_roms[sel].tag), s_roms[sel].name);
                return 1;
            }
        }
        if (k & PSP_CTRL_TRIANGLE) {
            count = scan_roms();
            sel = top = 0;
        }
        if (k & PSP_CTRL_CIRCLE)
            return 0;

        if (sel < top) top = sel;
        if (sel >= top + ROWS) top = sel - ROWS + 1;

        lm_theme_tick();
        lm_gfx_begin(C_NAVY_BOT);
        lm_theme_background(C_NAVY_TOP, C_NAVY_BOT);
        char games[32], core[64];
        snprintf(games, sizeof(games), T(count == 1 ? T_GAMES_1 : T_GAMES_N), count);
        snprintf(core, sizeof(core), T(T_CORE), lm_core_name());
        snprintf(sub, sizeof(sub), "· %s · %s", games, core);
        lm_theme_header(system_name, sub);

        if (count == 0) {
            lm_text_draw(FONT_BOLD, SCR_W / 2.0f, 110, 0.8f, C_TEXT, ALIGN_CENTER, T(T_NO_GAMES_FOUND));
            lm_text_draw(FONT_REGULAR, SCR_W / 2.0f, 134, 0.6f, C_MUTED, ALIGN_CENTER, T(T_COPY_HERE));
            char dirs[160] = "";
            for (int d = 0; d < lm_core_rom_dir_count(); d++) {
                if (d) strcat(dirs, "  ");
                if (strlen(dirs) + strlen(lm_core_rom_dir(d)) < sizeof(dirs) - 2)
                    strcat(dirs, d ? lm_core_rom_dir_label(d) : lm_core_rom_dir(d));
            }
            lm_text_draw(FONT_BOLD, SCR_W / 2.0f, 154, 0.62f, C_CYAN, ALIGN_CENTER, dirs);
            char exts[128];
            snprintf(exts, sizeof(exts), "%s", T(T_FILE_TYPES));
            const char *e = lm_core_extensions();
            while (e && *e && strlen(exts) < sizeof(exts) - 8) {
                strcat(exts, " .");
                size_t n = strcspn(e, "|");
                strncat(exts, e, n);
                e += n;
                if (*e == '|') e++;
            }
            lm_text_draw(FONT_REGULAR, SCR_W / 2.0f, 178, 0.55f, C_DIM, ALIGN_CENTER, exts);
        } else {
            for (int i = 0; i < ROWS && top + i < count; i++) {
                int idx = top + i;
                float y = 32 + i * ROW_H;
                int on = idx == sel;
                lm_theme_row(10, y, SCR_W - 20, ROW_H - 2, on);
                char stem[200], size[48];
                lm_fs_stem(s_roms[idx].name, stem, sizeof(stem));
                format_size(s_roms[idx].size, size, sizeof(size));
                if (multi) {
                    char tagged[48];
                    snprintf(tagged, sizeof(tagged), "%s · %s", lm_core_rom_dir_label(s_roms[idx].tag), size);
                    snprintf(size, sizeof(size), "%s", tagged);
                }
                lm_text_draw(on ? FONT_BOLD : FONT_REGULAR, 22, y + 13, 0.62f, on ? C_INK : C_TEXT, ALIGN_LEFT, stem);
                lm_text_draw(FONT_REGULAR, SCR_W - 22, y + 13, 0.5f, on ? RGBA(0x0B, 0x0F, 0x26, 0x99) : C_DIM, ALIGN_RIGHT, size);
            }
            /* Scrollbalken */
            if (count > ROWS) {
                float h = (ROWS * ROW_H) * ROWS / (float)count;
                float y = 32 + (ROWS * ROW_H - h) * top / (float)(count - ROWS);
                lm_gfx_rect(SCR_W - 6, 32, 2, ROWS * ROW_H, RGBA(0xFF, 0xFF, 0xFF, 0x20));
                lm_gfx_rect(SCR_W - 6, y, 2, h, C_CYAN);
            }
        }

        static const ButtonGlyph g[] = { BTN_CROSS, BTN_TRIANGLE, BTN_CIRCLE };
        const char *const l[] = { T(T_PLAY), T(T_RESCAN), T(T_QUIT) };
        lm_theme_hints(3, g, l, T(T_LR_PAGE));
        lm_gfx_end(1);
    }
}

/* ---------------------------------------------------------------- Pause-Menü */

enum { P_RESUME, P_SAVE, P_LOAD, P_SLOT, P_VIEW, P_FILTER, P_RESET, P_QUIT, P_COUNT };

PauseResult lm_screen_pause(const char *game_title)
{
    const char *views[] = { T(T_VIEW_ASPECT), T(T_VIEW_FULL), T(T_VIEW_ORIGINAL) };
    int sel = 0;
    char toast[64] = "";
    int toast_t = 0;

    uint32_t *snapshot = lm_core_borrow_frame_buffer();
    lm_gfx_snapshot(snapshot);   /* Standbild des Spiels als Hintergrund */
    lm_core_sram_save();
    lm_fs_log("[Lumora] Pause-Menü geöffnet\n");
    lm_input_wait_release();

    for (;;) {
        if (g_quit_requested)
            return PAUSE_QUIT_GAME;
        lm_input_update();
        uint32_t k = lm_input_repeat();

        if (k & PSP_CTRL_UP) sel = (sel - 1 + P_COUNT) % P_COUNT;
        if (k & PSP_CTRL_DOWN) sel = (sel + 1) % P_COUNT;
        int dir = (k & PSP_CTRL_RIGHT) ? 1 : (k & PSP_CTRL_LEFT) ? -1 : 0;
        if (dir) {
            if (sel == P_SLOT) g_settings.slot = (g_settings.slot + dir + 10) % 10;
            if (sel == P_VIEW) g_settings.view = (ViewMode)((g_settings.view + dir + VIEW_COUNT) % VIEW_COUNT);
            if (sel == P_FILTER) g_settings.smooth = !g_settings.smooth;
        }
        if (k & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) {
            lm_input_wait_release();
            return PAUSE_RESUME;
        }
        if (k & PSP_CTRL_CROSS) {
            switch (sel) {
            case P_RESUME:
                lm_input_wait_release();
                return PAUSE_RESUME;
            case P_SAVE:
                snprintf(toast, sizeof(toast), T(lm_core_state_save(g_settings.slot) == 0 ? T_SAVED_SLOT : T_SAVE_FAILED), g_settings.slot);
                lm_fs_log("[Lumora] %s\n", toast);
                toast_t = 120;
                break;
            case P_LOAD:
                if (lm_core_state_load(g_settings.slot) == 0) {
                    lm_fs_log("[Lumora] Spielstand aus Slot %d geladen\n", g_settings.slot);
                    lm_input_wait_release();
                    lm_core_osd(T(T_STATE_LOADED), 90);
                    return PAUSE_RESUME;
                }
                snprintf(toast, sizeof(toast), T(T_SLOT_EMPTY), g_settings.slot);
                toast_t = 120;
                break;
            case P_RESET:
                lm_core_reset();
                lm_input_wait_release();
                return PAUSE_RESUME;
            case P_QUIT:
                lm_input_wait_release();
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

        lm_theme_tick();
        lm_gfx_begin(RGB(0, 0, 0));
        lm_gfx_blit(snapshot, GU_PSM_8888, 512, 512, 512, SCR_W, SCR_H, 0, 0, SCR_W, SCR_H, 0, RGBA(0x60, 0x60, 0x70, 0xFF));
        lm_gfx_rect_hgrad(0, 0, 300, SCR_H, RGBA(0x07, 0x0A, 0x19, 0xF0), RGBA(0x07, 0x0A, 0x19, 0x00));
        lm_theme_header(game_title, NULL);

        char slot_label[48], items[P_COUNT][64];
        snprintf(slot_label, sizeof(slot_label), "< %d >  %s", g_settings.slot, T(lm_core_state_exists(g_settings.slot) ? T_SLOT_USED : T_SLOT_FREE));
        snprintf(items[P_RESUME], 64, "%s", T(T_RESUME));
        snprintf(items[P_SAVE], 64, "%s", T(T_SAVE_STATE));
        snprintf(items[P_LOAD], 64, "%s", T(T_LOAD_STATE));
        snprintf(items[P_SLOT], 64, "%s", T(T_SLOT));
        snprintf(items[P_VIEW], 64, "%s", T(T_VIEW));
        snprintf(items[P_FILTER], 64, "%s", T(T_FILTER));
        snprintf(items[P_RESET], 64, "%s", T(T_RESET));
        snprintf(items[P_QUIT], 64, "%s", T(g_has_launcher ? T_BACK_TO_LUMORA : T_QUIT_GAME));

        for (int i = 0; i < P_COUNT; i++) {
            float y = 34 + i * 25;
            int on = i == sel;
            lm_theme_row(12, y, 236, 21, on);
            lm_text_draw(on ? FONT_BOLD : FONT_REGULAR, 24, y + 15, 0.66f, on ? C_INK : C_TEXT, ALIGN_LEFT, items[i]);
            const char *val = NULL;
            char buf[48];
            if (i == P_SLOT) val = slot_label;
            if (i == P_VIEW) { snprintf(buf, sizeof(buf), "< %s >", views[g_settings.view]); val = buf; }
            if (i == P_FILTER) { snprintf(buf, sizeof(buf), "< %s >", T(g_settings.smooth ? T_SMOOTH : T_SHARP)); val = buf; }
            if (val)
                lm_text_draw(FONT_REGULAR, 240, y + 15, 0.55f, on ? C_INK : C_MUTED, ALIGN_RIGHT, val);
        }

        if (toast_t > 0) {
            lm_theme_toast(toast);
            toast_t--;
        }
        static const ButtonGlyph g[] = { BTN_CROSS, BTN_CIRCLE };
        const char *const l[] = { T(T_SELECT), T(T_KEEP_PLAYING) };
        lm_theme_hints(2, g, l, lm_core_name());
        lm_gfx_end(1);
    }
}

/* ---------------------------------------------------------------- Meldung */

void lm_screen_message(const char *title, const char *text)
{
    lm_input_wait_release();
    for (;;) {
        if (g_quit_requested)
            return;
        lm_input_update();
        if (lm_input_pressed() & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE))
            break;
        lm_theme_tick();
        lm_gfx_begin(C_NAVY_BOT);
        lm_theme_background(C_NAVY_TOP, C_NAVY_BOT);
        lm_theme_header("Lumora", NULL);
        lm_text_draw(FONT_BOLD, SCR_W / 2.0f, 116, 0.8f, C_TEXT, ALIGN_CENTER, title);
        lm_text_draw(FONT_REGULAR, SCR_W / 2.0f, 142, 0.6f, C_MUTED, ALIGN_CENTER, text);
        static const ButtonGlyph g[] = { BTN_CROSS };
        const char *const l[] = { T(T_OK) };
        lm_theme_hints(1, g, l, NULL);
        lm_gfx_end(1);
    }
    lm_input_wait_release();
}
