/* Lumora – Startbildschirm: Favoriten, alle Systeme, ROM-Listen und PSP-/PS1-Spiele vom Memory Stick.
 * Startet die Emulator-Kerne (CORES/<ID>/EBOOT.PBP) und PSP-Inhalte über die CFW. MIT-Lizenz. */
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <psppower.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "../platform/fs.h"
#include "../platform/gfx.h"
#include "../platform/input.h"
#include "../ui/lang.h"
#include "../ui/theme.h"
#include "autostart.h"
#include "image.h"
#include "launch.h"
#include "logo_data.h"
#include "pspcontent.h"

PSP_MODULE_INFO("Lumora", PSP_MODULE_USER, 0, 1);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-1024);

static volatile int g_quit;

/* ---------------------------------------------------------------- Systeme */

#define PG_NONE (-1)   /* kein PSP-Inhalt (Emulator-System oder Favoriten) */

typedef struct {
    const char *id;        /* Logo-/Ordner-Kennung */
    const char *name;      /* Anzeigename (bei FAV/PSP aus der Sprachtabelle) */
    const char *core_id;   /* Kern-EBOOT unter CORES/, NULL = PSP-Inhalt bzw. Favoriten */
    const char *core_name;
    const char *exts;
    uint32_t c1, c2;       /* Kachelfarben */
    int psp_group;         /* für PSP-Inhalte: PspGroup, sonst PG_NONE */
    int count;
    Image logo;
    int has_logo;
} System;

static System s_sys[] = {
    { "FAV",  "",                     NULL,   "",                     "",                RGB(0xc8,0x86,0x1c), RGB(0x46,0x24,0x06), PG_NONE, 0, {0}, 0 },
    { "PSP",  "",                     NULL,   "",                     "",                RGB(0x2a,0x3a,0x9b), RGB(0x14,0x12,0x4a), PG_PSP, 0, {0}, 0 },
    { "PS1",  "PlayStation",          NULL,   "",                     "",                RGB(0x3a,0x40,0x50), RGB(0x12,0x14,0x1a), PG_PS1, 0, {0}, 0 },
    { "GBA",  "Game Boy Advance",     "GBA",  "gpSP",                 "gba|bin|agb|gbz", RGB(0x4a,0x2a,0xc0), RGB(0x1a,0x0f,0x52), PG_NONE, 0, {0}, 0 },
    { "GB",   "Game Boy / Color",     "GB",   "Gambatte",             "gb|gbc|dmg",      RGB(0x12,0x9a,0x8c), RGB(0x07,0x3d,0x3a), PG_NONE, 0, {0}, 0 },
    { "NES",  "NES / Famicom",        "NES",  "FCEUmm",               "nes|fds|unf|unif",RGB(0xc0,0x18,0x22), RGB(0x4a,0x07,0x0b), PG_NONE, 0, {0}, 0 },
    { "SNES", "Super Nintendo",       "SNES", "Snes9x 2005",          "smc|sfc|swc|fig", RGB(0x6a,0x6f,0xa0), RGB(0x26,0x28,0x42), PG_NONE, 0, {0}, 0 },
    { "MD",   "Mega Drive",           "SEGA", "PicoDrive",            "md|bin|gen|smd|68k", RGB(0x30,0x30,0x34), RGB(0x3b,0x0a,0x0a), PG_NONE, 0, {0}, 0 },
    { "SMS",  "Master System",        "SEGA", "PicoDrive",            "sms",             RGB(0xd0,0x1a,0x22), RGB(0x4b,0x07,0x09), PG_NONE, 0, {0}, 0 },
    { "GG",   "Game Gear",            "SEGA", "PicoDrive",            "gg",              RGB(0x2c,0x3c,0x5d), RGB(0x0b,0x12,0x20), PG_NONE, 0, {0}, 0 },
    { "NGP",  "Neo Geo Pocket",       "NGP",  "RACE",                 "ngp|ngc",         RGB(0x3a,0x18,0x80), RGB(0x0d,0x04,0x30), PG_NONE, 0, {0}, 0 },
    { "PCE",  "PC Engine",            "PCE",  "Beetle PCE Fast",      "pce|cue|ccd|chd", RGB(0x8a,0x22,0x28), RGB(0x2b,0x07,0x09), PG_NONE, 0, {0}, 0 },
    { "WS",   "WonderSwan",           "WS",   "Beetle WonderSwan",    "ws|wsc",          RGB(0x36,0x6a,0x9a), RGB(0x0e,0x22,0x36), PG_NONE, 0, {0}, 0 },
    { "LYNX", "Atari Lynx",           "LYNX", "Handy",                "lnx|o",           RGB(0x6a,0x46,0x16), RGB(0x1c,0x11,0x05), PG_NONE, 0, {0}, 0 },
};
#define NSYS ((int)(sizeof(s_sys) / sizeof(s_sys[0])))
#define SYS_FAV 0
#define SYS_DEFAULT 3   /* GBA */

static int is_psp_sys(const System *s) { return s->psp_group != PG_NONE; }

/* Sprachabhängige Namen nach dem Start und nach einem Sprachwechsel setzen. */
static void apply_lang(void)
{
    s_sys[SYS_FAV].name = T(T_SYS_FAV);
    s_sys[SYS_FAV].core_name = T(T_SYS_FAV_SUB);
    s_sys[1].name = T(T_SYS_PSP);
    s_sys[1].core_name = T(T_VIA_CFW);
    s_sys[2].core_name = T(T_VIA_POPS);
}

#define MAX_PSP 512
#define MAX_ROMS 1024
static PspGame s_psp[MAX_PSP];
static int s_psp_count;
static FsEntry s_roms[MAX_ROMS];
static int s_rom_count;

static int s_psp_group;   /* in der PSP-Ansicht gewählte Kategorie (PspGroup) */
static char s_self[FS_PATH_MAX];     /* eigener EBOOT-Pfad (Rücksprungziel der Kerne) */
static char s_base[FS_PATH_MAX];     /* Ordner der Launcher-EBOOT */

/* ---------------------------------------------------------------- Zustand & Verlauf */

typedef enum { SCR_HOME, SCR_LIST, SCR_PSP, SCR_DETAIL, SCR_SETTINGS } Screen;
static struct { Screen screen; int sys, row, focus_recent, recent_sel; } st = { SCR_HOME, SYS_DEFAULT, 0, 0, 0 };

#define STATE_FILE   LUMORA_ROOT "/launcher.state"
#define HISTORY_FILE LUMORA_ROOT "/history.txt"
#define FAV_FILE     LUMORA_ROOT "/favorites.txt"
#define MAX_RECENT 6

typedef struct { char sys[8]; char path[256]; Image cover; int has_cover; char title[96]; } Recent;
static Recent s_recent[MAX_RECENT];
static int s_recent_count;

/* Zustand: Ansicht, System-Kennung, Zeile, PSP-Kategorie */
static void save_state(void)
{
    char buf[64];
    int n = snprintf(buf, sizeof(buf), "%d %s %d %d\n", (int)st.screen, s_sys[st.sys].id, st.row, s_psp_group);
    lm_fs_write_all(STATE_FILE, buf, (size_t)n);
}

static void load_state(void)
{
    size_t n = 0;
    char *buf = lm_fs_read_all(STATE_FILE, &n);
    if (!buf)
        return;
    char tmp[64];
    size_t k = n < sizeof(tmp) - 1 ? n : sizeof(tmp) - 1;
    memcpy(tmp, buf, k);
    tmp[k] = 0;
    free(buf);
    int scr, row, grp = 0;
    char id[8];
    if (sscanf(tmp, "%d %7s %d %d", &scr, id, &row, &grp) < 3 || scr < 0 || scr > SCR_DETAIL)
        return;
    for (int i = 0; i < NSYS; i++)
        if (strcmp(s_sys[i].id, id) == 0) {
            st.screen = scr == SCR_DETAIL ? SCR_LIST : (Screen)scr;
            st.sys = i;
            st.row = row < 0 ? 0 : row;
            s_psp_group = grp >= 0 && grp <= 2 ? grp : 0;
        }
}

static void load_history(void)
{
    size_t n = 0;
    char *buf = lm_fs_read_all(HISTORY_FILE, &n);
    s_recent_count = 0;
    if (!buf)
        return;
    char *p = buf, *end = buf + n;
    while (p < end && s_recent_count < MAX_RECENT) {
        char *nl = memchr(p, '\n', (size_t)(end - p));
        size_t len = nl ? (size_t)(nl - p) : (size_t)(end - p);
        char *tab = memchr(p, '\t', len);
        if (tab && tab - p < 8 && len - (size_t)(tab - p) - 1 < 256) {
            Recent *r = &s_recent[s_recent_count++];
            memcpy(r->sys, p, (size_t)(tab - p));
            r->sys[tab - p] = 0;
            size_t pl = len - (size_t)(tab - p) - 1;
            memcpy(r->path, tab + 1, pl);
            r->path[pl] = 0;
            r->has_cover = 0;
            r->title[0] = 0;
        }
        p += len + 1;
    }
    free(buf);
}

static void add_history(const char *sys, const char *path)
{
    char out[MAX_RECENT * 280];
    int n = snprintf(out, sizeof(out), "%s\t%s\n", sys, path);
    for (int i = 0; i < s_recent_count && n < (int)sizeof(out) - 280; i++)
        if (strcmp(s_recent[i].path, path) != 0)
            n += snprintf(out + n, sizeof(out) - n, "%s\t%s\n", s_recent[i].sys, s_recent[i].path);
    lm_fs_write_all(HISTORY_FILE, out, (size_t)n);
}

/* ---------------------------------------------------------------- Hilfen */

static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_quit = 1; return 0; }
static int cb_thread(SceSize a, void *p)
{
    (void)a; (void)p;
    sceKernelRegisterExitCallback(sceKernelCreateCallback("lumora_exit", exit_cb, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

static int sys_index(const char *id)
{
    for (int i = 0; i < NSYS; i++)
        if (strcmp(s_sys[i].id, id) == 0)
            return i;
    return -1;
}

static System *sys_by_id(const char *id)
{
    int i = sys_index(id);
    return i >= 0 ? &s_sys[i] : NULL;
}

static void rom_dir(const System *s, char *out, size_t n)
{
    snprintf(out, n, LUMORA_ROOT "/ROMS/%s", s->id);
}

static void games_label(int n, char *out, size_t cap)
{
    snprintf(out, cap, T(n == 1 ? T_GAMES_1 : T_GAMES_N), n);
}

static uint32_t lerp_color(uint32_t a, uint32_t b, float t)
{
    uint32_t out = 0xFF000000u;
    for (int sh = 0; sh < 24; sh += 8) {
        float ca = (float)((a >> sh) & 0xFF), cb = (float)((b >> sh) & 0xFF);
        out |= ((uint32_t)(ca + (cb - ca) * t) & 0xFF) << sh;
    }
    return out;
}

static void format_size(unsigned long bytes, char *out, size_t n)
{
    if (bytes >= 1024UL * 1024 * 1024)
        snprintf(out, n, "%lu,%lu GB", bytes >> 30, ((bytes & ((1UL << 30) - 1)) * 10) >> 30);
    else if (bytes >= 1024 * 1024)
        snprintf(out, n, "%lu MB", bytes >> 20);
    else
        snprintf(out, n, "%lu KB", bytes >> 10);
}

/* Kurze Meldung oben im Bild (z. B. „Zu den Favoriten hinzugefügt“) */
static char s_toast[96];
static int s_toast_t;
static void toast(const char *text)
{
    snprintf(s_toast, sizeof(s_toast), "%s", text);
    s_toast_t = 100;
}

static void message(const char *title, const char *text)
{
    lm_input_wait_release();
    while (!g_quit) {
        lm_input_update();
        if (lm_input_pressed() & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE))
            break;
        lm_theme_tick();
        lm_gfx_begin(C_NAVY_BOT);
        lm_theme_background(C_NAVY_TOP, C_NAVY_BOT);
        lm_theme_header("Lumora", NULL);
        lm_text_draw(FONT_BOLD, SCR_W / 2.0f, 118, 0.8f, C_TEXT, ALIGN_CENTER, title);
        lm_text_draw(FONT_REGULAR, SCR_W / 2.0f, 142, 0.6f, C_MUTED, ALIGN_CENTER, text);
        static const ButtonGlyph g[] = { BTN_CROSS };
        const char *const l[] = { T(T_OK) };
        lm_theme_hints(1, g, l, NULL);
        lm_gfx_end(1);
    }
    lm_input_wait_release();
}

/* ---------------------------------------------------------------- Favoriten
 * ms0:/LUMORA/favorites.txt: eine Zeile pro Spiel, "<System>\t<Pfad>" (wie history.txt).
 * PSP-Inhalte stehen mit System "PSP" bzw. "PS1" und ihrem Pfad (ISO/CSO oder EBOOT.PBP). */

#define MAX_FAVS 200
typedef struct { char sys[8]; char path[256]; } Fav;
static Fav s_favs[MAX_FAVS];
static int s_fav_count;

/* Anzeigeliste der Favoriten: nur vorhandene Spiele, alphabetisch */
typedef struct { int sys; int psp; char path[256]; char name[128]; unsigned long size; } FavItem;
static FavItem s_fav_items[MAX_FAVS];
static int s_fav_item_count;

static void load_favorites(void)
{
    size_t n = 0;
    char *buf = lm_fs_read_all(FAV_FILE, &n);
    s_fav_count = 0;
    if (!buf)
        return;
    char *p = buf, *end = buf + n;
    while (p < end && s_fav_count < MAX_FAVS) {
        char *nl = memchr(p, '\n', (size_t)(end - p));
        size_t len = nl ? (size_t)(nl - p) : (size_t)(end - p);
        if (len && p[len - 1] == '\r')
            len--;
        char *tab = memchr(p, '\t', len);
        if (tab && tab - p < 8 && len - (size_t)(tab - p) - 1 < 256) {
            Fav *f = &s_favs[s_fav_count++];
            memcpy(f->sys, p, (size_t)(tab - p));
            f->sys[tab - p] = 0;
            size_t pl = len - (size_t)(tab - p) - 1;
            memcpy(f->path, tab + 1, pl);
            f->path[pl] = 0;
        }
        p = nl ? nl + 1 : end;
    }
    free(buf);
}

static void save_favorites(void)
{
    static char out[MAX_FAVS * 270];
    int n = 0;
    for (int i = 0; i < s_fav_count && n < (int)sizeof(out) - 270; i++)
        n += snprintf(out + n, sizeof(out) - n, "%s\t%s\n", s_favs[i].sys, s_favs[i].path);
    lm_fs_write_all(FAV_FILE, out, (size_t)n);
}

static int fav_find(const char *path)
{
    for (int i = 0; i < s_fav_count; i++)
        if (strcmp(s_favs[i].path, path) == 0)
            return i;
    return -1;
}

static int psp_index_of(const char *path)
{
    for (int i = 0; i < s_psp_count; i++)
        if (strcmp(s_psp[i].path, path) == 0)
            return i;
    return -1;
}

static int cmp_fav_item(const void *a, const void *b)
{
    return strcasecmp(((const FavItem *)a)->name, ((const FavItem *)b)->name);
}

/* Favoriten prüfen (Datei noch da?) und als Liste aufbauen */
static void build_fav_items(void)
{
    s_fav_item_count = 0;
    for (int i = 0; i < s_fav_count; i++) {
        int si = sys_index(s_favs[i].sys);
        if (si < 0 || si == SYS_FAV)
            continue;
        FavItem *it = &s_fav_items[s_fav_item_count];
        it->sys = si;
        it->psp = -1;
        snprintf(it->path, sizeof(it->path), "%s", s_favs[i].path);
        if (is_psp_sys(&s_sys[si])) {
            int k = psp_index_of(it->path);
            if (k < 0)
                continue;
            it->psp = k;
            it->size = s_psp[k].size;
            snprintf(it->name, sizeof(it->name), "%s", s_psp[k].title);
        } else {
            SceIoStat stt;
            if (sceIoGetstat(it->path, &stt) < 0)
                continue;
            it->size = (unsigned long)stt.st_size;
            lm_fs_stem(it->path, it->name, sizeof(it->name));
        }
        s_fav_item_count++;
    }
    qsort(s_fav_items, s_fav_item_count, sizeof(FavItem), cmp_fav_item);
    s_sys[SYS_FAV].count = s_fav_item_count;
}

/* Favorit an- oder abwählen; gibt 1 zurück, wenn das Spiel danach Favorit ist. */
static int toggle_favorite(const char *sys_id, const char *path)
{
    int i = fav_find(path);
    if (i >= 0) {
        memmove(&s_favs[i], &s_favs[i + 1], (size_t)(s_fav_count - i - 1) * sizeof(Fav));
        s_fav_count--;
        toast(T(T_FAV_REMOVED));
    } else if (s_fav_count >= MAX_FAVS) {
        toast(T(T_FAV_FULL));
        return 0;
    } else {
        Fav *f = &s_favs[s_fav_count++];
        snprintf(f->sys, sizeof(f->sys), "%s", sys_id);
        snprintf(f->path, sizeof(f->path), "%s", path);
        toast(T(T_FAV_ADDED));
    }
    save_favorites();
    lm_fs_log("[Lumora] Favorit %s: %s\n", i >= 0 ? "entfernt" : "hinzugefügt", path);
    return i < 0;
}

static void count_all(void)
{
    static FsEntry tmp[MAX_ROMS];
    for (int i = 0; i < NSYS; i++) {
        System *s = &s_sys[i];
        if (i == SYS_FAV)
            continue;
        if (is_psp_sys(s)) {
            s->count = 0;
            for (int k = 0; k < s_psp_count; k++)
                if ((int)s_psp[k].group == s->psp_group)
                    s->count++;
            continue;
        }
        char dir[FS_PATH_MAX];
        rom_dir(s, dir, sizeof(dir));
        lm_fs_mkdirs(dir);
        s->count = lm_fs_list(dir, s->exts, tmp, MAX_ROMS);
    }
    build_fav_items();
}

/* ---------------------------------------------------------------- Einträge der Spieleliste
 * Die Liste zeigt entweder die ROMs eines Systems (s_roms) oder die Favoriten (s_fav_items). */

static int in_fav(void) { return st.sys == SYS_FAV; }
static int item_count(void) { return in_fav() ? s_fav_item_count : s_rom_count; }
static System *item_sys(int i) { return in_fav() ? &s_sys[s_fav_items[i].sys] : &s_sys[st.sys]; }
static const PspGame *item_psp(int i) { return in_fav() && s_fav_items[i].psp >= 0 ? &s_psp[s_fav_items[i].psp] : NULL; }
static unsigned long item_size(int i) { return in_fav() ? s_fav_items[i].size : s_roms[i].size; }
/* Dateiname bzw. Pfad für Cover und Spielinfos */
static const char *item_file(int i) { return in_fav() ? s_fav_items[i].path : s_roms[i].name; }

static void item_path(int i, char *out, size_t n)
{
    if (in_fav()) {
        snprintf(out, n, "%s", s_fav_items[i].path);
    } else {
        char dir[FS_PATH_MAX];
        rom_dir(&s_sys[st.sys], dir, sizeof(dir));
        snprintf(out, n, "%s/%s", dir, s_roms[i].name);
    }
}

static void item_name(int i, char *out, size_t n)
{
    if (in_fav())
        snprintf(out, n, "%s", s_fav_items[i].name);
    else
        lm_fs_stem(s_roms[i].name, out, n);
}

/* ---------------------------------------------------------------- Cover & Spielinfos (von Lumora Sync) */

typedef struct { char title[96], year[8], genre[48], developer[64], publisher[64], players[8], desc[1600], source[48], license[32]; } Meta;

static void meta_path(const char *sys, const char *rom, const char *dir, const char *ext, char *out, size_t n)
{
    char stem[200];
    lm_fs_stem(rom, stem, sizeof(stem));
    snprintf(out, n, LUMORA_ROOT "/%s/%s/%s.%s", dir, sys, stem, ext);
}

static int load_meta(const char *sys, const char *rom, Meta *m)
{
    memset(m, 0, sizeof(*m));
    char p[FS_PATH_MAX];
    meta_path(sys, rom, "META", "txt", p, sizeof(p));
    size_t n = 0;
    char *buf = lm_fs_read_all(p, &n);
    if (!buf)
        return 0;
    struct { const char *key; char *dst; size_t len; } f[] = {
        { "title", m->title, sizeof(m->title) }, { "year", m->year, sizeof(m->year) },
        { "genre", m->genre, sizeof(m->genre) }, { "developer", m->developer, sizeof(m->developer) },
        { "publisher", m->publisher, sizeof(m->publisher) }, { "players", m->players, sizeof(m->players) },
        { "description", m->desc, sizeof(m->desc) }, { "description_source", m->source, sizeof(m->source) },
        { "description_license", m->license, sizeof(m->license) },
    };
    char *line = buf, *end = buf + n;
    while (line < end) {
        char *nl = memchr(line, '\n', (size_t)(end - line));
        size_t len = nl ? (size_t)(nl - line) : (size_t)(end - line);
        char *eq = memchr(line, '=', len);
        if (eq) {
            size_t kl = (size_t)(eq - line), vl = len - kl - 1;
            for (unsigned i = 0; i < sizeof(f) / sizeof(f[0]); i++)
                if (strlen(f[i].key) == kl && strncmp(line, f[i].key, kl) == 0) {
                    size_t c = vl < f[i].len - 1 ? vl : f[i].len - 1;
                    memcpy(f[i].dst, eq + 1, c);
                    f[i].dst[c] = 0;
                }
        }
        line += len + 1;
    }
    free(buf);
    return 1;
}

static int load_cover(const char *sys, const char *rom, Image *img)
{
    char p[FS_PATH_MAX];
    meta_path(sys, rom, "COVERS", "png", p, sizeof(p));
    size_t n = 0;
    void *png = lm_fs_read_all(p, &n);
    if (!png)
        return 0;
    int ok = lm_image_from_png(img, png, n, 256, 256) == 0;
    free(png);
    return ok;
}

/* Bild in ein Feld einpassen (Seitenverhältnis bleibt) */
static void draw_fit(const Image *img, float x, float y, float w, float h)
{
    float s = fminf(w / img->w, h / img->h);
    float dw = img->w * s, dh = img->h * s;
    lm_image_draw(img, x + (w - dw) / 2, y + (h - dh) / 2, dw, dh, 0xFFFFFFFF);
}

/* Cover und Infos zu einem Listeneintrag laden; bei PSP-Inhalten dient ICON0 als Bild. */
static int load_item_art(int i, Image *img, Meta *m, int *has_meta)
{
    const PspGame *g = item_psp(i);
    if (g) {
        memset(m, 0, sizeof(*m));
        *has_meta = 0;
        size_t len = 0;
        void *png = pc_load_png(g, 0, &len);
        int ok = png && lm_image_from_png(img, png, len, 256, 128) == 0;
        free(png);
        return ok;
    }
    const System *s = item_sys(i);
    *has_meta = load_meta(s->id, item_file(i), m);
    return load_cover(s->id, item_file(i), img);
}

/* ---------------------------------------------------------------- Kacheln */

static void draw_star(float cx, float cy, float r, uint32_t color)
{
    /* Fünfzackiger Stern aus Linien (unabhängig von der Schrift) */
    float pts[22];
    for (int k = 0; k <= 10; k++) {
        float a = -1.5707963f + k * 0.6283185f;
        float rr = (k & 1) ? r * 0.42f : r;
        pts[2 * k] = cx + cosf(a) * rr;
        pts[2 * k + 1] = cy + sinf(a) * rr;
    }
    lm_gfx_line_strip(pts, 11, color);
}

static void draw_tile(const System *s, float cx, float cy, float w, float h, int selected, float alpha)
{
    uint32_t a = (uint32_t)(alpha * 255.0f) & 0xFF;
    uint32_t c1 = (s->c1 & 0x00FFFFFF) | (a << 24), c2 = (s->c2 & 0x00FFFFFF) | (a << 24);
    float x = cx - w / 2, y = cy - h / 2;
    if (selected)
        lm_gfx_rect(x - 3, y - 3, w + 6, h + 6, RGBA(0xFF, 0xFF, 0xFF, 0x30));
    lm_gfx_rect_vgrad(x, y, w, h, c1, c2);
    lm_gfx_rect_vgrad(x, y, w, h * 0.45f, RGBA(0xFF, 0xFF, 0xFF, (a * 40) >> 8), RGBA(0xFF, 0xFF, 0xFF, 0));
    uint32_t edge = selected ? RGBA(0xFF, 0xFF, 0xFF, a) : RGBA(0xFF, 0xFF, 0xFF, (a * 60) >> 8);
    float t = selected ? 2.0f : 1.0f;
    lm_gfx_rect(x, y, w, t, edge);
    lm_gfx_rect(x, y + h - t, w, t, edge);
    lm_gfx_rect(x, y, t, h, edge);
    lm_gfx_rect(x + w - t, y, t, h, edge);

    if (s == &s_sys[SYS_FAV]) {
        float r = h * 0.24f;
        draw_star(cx, cy - h * 0.10f, r, RGBA(0xFF, 0xE0, 0x8A, a));
        draw_star(cx, cy - h * 0.10f, r * 0.82f, RGBA(0xFF, 0xF4, 0xD0, (a * 160) >> 8));
        lm_text_draw(FONT_BOLD, cx, cy + h * 0.32f, selected ? 0.6f : 0.5f, RGBA(0xFF, 0xFF, 0xFF, a), ALIGN_CENTER, s->name);
    } else if (s->has_logo) {
        float lw = w * 0.80f, lh = lw * s->logo.h / (float)s->logo.w;
        if (lh > h * 0.62f) { lh = h * 0.62f; lw = lh * s->logo.w / (float)s->logo.h; }
        lm_image_draw(&s->logo, cx - lw / 2, cy - lh / 2, lw, lh, RGBA(0xFF, 0xFF, 0xFF, a));
    } else {
        lm_text_draw(FONT_BOLD, cx, cy + 5, selected ? 0.75f : 0.6f, RGBA(0xFF, 0xFF, 0xFF, a), ALIGN_CENTER, s->name);
    }
}

/* ---------------------------------------------------------------- Startbildschirm */

static float s_anim = (float)SYS_DEFAULT;

static int launch_rom(System *s, const char *path);
static int launch_psp_game(const PspGame *g);
static void open_system(void);
static void open_detail(void);
static void open_settings(void);
static int launch_recent(const Recent *r);

static void draw_home(void)
{
    System *cur = &s_sys[st.sys];
    s_anim += (st.sys - s_anim) * 0.25f;

    lm_theme_background(lerp_color(C_NAVY_TOP, cur->c1, 0.55f), C_NAVY_BOT);
    lm_theme_header("Lumora", NULL);

    /* Kachelreihe (Karussell) */
    for (int i = 0; i < NSYS; i++) {
        float d = (float)i - s_anim;
        if (fabsf(d) > 3.4f)
            continue;
        int sel = i == st.sys;
        float k = 1.0f - fminf(fabsf(d), 1.0f);             /* 1 = Mitte */
        float w = 86 + 38 * k, h = 56 + 26 * k;
        float x = 240 + d * 100 + (d > 0 ? 14 : d < 0 ? -14 : 0) * fminf(fabsf(d), 1.0f);
        float alpha = 1.0f - fminf(fabsf(d) * 0.22f, 0.75f);
        draw_tile(&s_sys[i], x, 88, w, h, sel && !st.focus_recent, alpha);
    }

    /* Infozeile */
    char sub[200], games[32];
    lm_text_draw(FONT_BOLD, 240, 156, 0.85f, C_TEXT, ALIGN_CENTER, cur->name);
    games_label(cur->count, games, sizeof(games));
    if (cur->count > 0)
        snprintf(sub, sizeof(sub), "%s · %s", games, cur->core_name);
    else if (st.sys == SYS_FAV)
        snprintf(sub, sizeof(sub), "%s", T(T_NO_FAVS));
    else if (cur->core_id)
        snprintf(sub, sizeof(sub), T(T_NO_GAMES_COPY), cur->id);
    else
        snprintf(sub, sizeof(sub), "%s", T(cur->psp_group == PG_PS1 ? T_NO_GAMES_PS1 : T_NO_GAMES_ISO));
    lm_text_fit(FONT_REGULAR, 0.55f, sub, sizeof(sub), 464);
    lm_text_draw(FONT_REGULAR, 240, 174, 0.55f, C_MUTED, ALIGN_CENTER, sub);

    /* Zuletzt gespielt */
    lm_text_draw(FONT_BOLD, 14, 202, 0.5f, st.focus_recent ? C_CYAN : C_DIM, ALIGN_LEFT, T(T_RECENT));
    if (s_recent_count == 0) {
        char none[160];
        snprintf(none, sizeof(none), "%s", T(T_RECENT_NONE));
        lm_text_fit(FONT_REGULAR, 0.55f, none, sizeof(none), 452);
        lm_text_draw(FONT_REGULAR, 14, 222, 0.55f, C_DIM, ALIGN_LEFT, none);
    }
    for (int i = 0; i < s_recent_count && i < 4; i++) {
        float x = 12 + i * 116, y = 208, w = 110, h = 34;
        int on = st.focus_recent && st.recent_sel == i;
        System *rs = sys_by_id(s_recent[i].sys);
        uint32_t c = rs ? rs->c1 : C_NAVY_TOP;
        lm_gfx_rect(x, y, w, h, on ? RGBA(0xFF, 0xFF, 0xFF, 0xF0) : RGBA(0, 0, 0, 0x60));
        lm_gfx_rect(x, y, 4, h, c);
        Recent *r = &s_recent[i];
        float tx = x + 10;
        if (r->has_cover) {
            lm_gfx_rect(x + 5, y + 3, 28, 28, RGBA(0, 0, 0, 0x40));
            draw_fit(&r->cover, x + 5, y + 3, 28, 28);
            tx = x + 38;
        }
        char stem[200];
        if (r->title[0])
            snprintf(stem, sizeof(stem), "%s", r->title);
        else
            lm_fs_stem(r->path, stem, sizeof(stem));
        lm_text_fit(FONT_BOLD, 0.5f, stem, sizeof(stem), x + w - 4 - tx);
        lm_text_draw(FONT_BOLD, tx, y + 15, 0.5f, on ? C_INK : C_TEXT, ALIGN_LEFT, stem);
        char sysname[64];
        snprintf(sysname, sizeof(sysname), "%s", rs && !r->has_cover ? rs->name : r->sys);
        lm_text_fit(FONT_REGULAR, 0.45f, sysname, sizeof(sysname), x + w - 4 - tx);
        lm_text_draw(FONT_REGULAR, tx, y + 28, 0.45f, on ? RGBA(0x0B, 0x0F, 0x26, 0xA0) : C_DIM, ALIGN_LEFT, sysname);
    }

    static const ButtonGlyph g[] = { BTN_CROSS, BTN_CIRCLE };
    const char *const l[] = { T(T_OPEN), T(T_QUIT) };
    char right[96];
    if (s_recent_count)
        snprintf(right, sizeof(right), "%s · %s", T(T_HINT_RECENT), T(T_HINT_SETTINGS));
    else
        snprintf(right, sizeof(right), "%s", T(T_HINT_SETTINGS));
    lm_theme_hints(2, g, l, right);
}

static void home_input(uint32_t k)
{
    if (k & PSP_CTRL_START) {
        open_settings();
        return;
    }
    if (st.focus_recent) {
        int n = s_recent_count < 4 ? s_recent_count : 4;
        if (k & PSP_CTRL_LEFT) st.recent_sel = st.recent_sel > 0 ? st.recent_sel - 1 : 0;
        if (k & PSP_CTRL_RIGHT) st.recent_sel = st.recent_sel < n - 1 ? st.recent_sel + 1 : n - 1;
        if (k & (PSP_CTRL_UP | PSP_CTRL_CIRCLE)) st.focus_recent = 0;
        if ((k & PSP_CTRL_CROSS) && n > 0)
            launch_recent(&s_recent[st.recent_sel]);
        return;
    }
    if (k & PSP_CTRL_LEFT) st.sys = (st.sys - 1 + NSYS) % NSYS;
    if (k & PSP_CTRL_RIGHT) st.sys = (st.sys + 1) % NSYS;
    if (k & PSP_CTRL_LTRIGGER) st.sys = 0;
    if ((k & PSP_CTRL_DOWN) && s_recent_count > 0) { st.focus_recent = 1; st.recent_sel = 0; }
    if (k & PSP_CTRL_CROSS) open_system();
    if (k & PSP_CTRL_CIRCLE) g_quit = 1;
}

/* ---------------------------------------------------------------- Spieleliste (System oder Favoriten) */

#define ROWS 10
#define ROW_H 19

static Image s_cover;
static int s_has_cover, s_has_meta, s_detail_row = -1, s_detail_wait;
static Meta s_meta;

static void open_system(void)
{
    System *s = &s_sys[st.sys];
    st.row = 0;
    s_detail_row = -1;
    if (st.sys == SYS_FAV) {
        build_fav_items();
        st.screen = SCR_LIST;
        return;
    }
    if (is_psp_sys(s)) {
        s_psp_group = s->psp_group;
        st.screen = SCR_PSP;
        return;
    }
    char dir[FS_PATH_MAX];
    rom_dir(s, dir, sizeof(dir));
    s_rom_count = lm_fs_list(dir, s->exts, s_roms, MAX_ROMS);
    st.screen = SCR_LIST;
}

static int count_states(const System *s, const char *rom_name)
{
    char stem[200], p[FS_PATH_MAX];
    lm_fs_stem(rom_name, stem, sizeof(stem));
    int n = 0;
    for (int i = 0; i < 10; i++) {
        snprintf(p, sizeof(p), LUMORA_ROOT "/SAVES/%s/%s.st%d", s->core_id, stem, i);
        n += lm_fs_exists(p);
    }
    return n;
}

static void draw_list(void)
{
    System *s = &s_sys[st.sys];
    int count = item_count();
    lm_theme_background(lerp_color(C_NAVY_TOP, s->c1, 0.35f), C_NAVY_BOT);
    char sub[128], games[32];
    games_label(count, games, sizeof(games));
    snprintf(sub, sizeof(sub), "· %s · %s", games, s->core_name);
    lm_theme_header(s->name, sub);

    if (count == 0) {
        if (in_fav()) {
            lm_text_draw(FONT_BOLD, 240, 120, 0.8f, C_TEXT, ALIGN_CENTER, s->name);
            lm_text_draw(FONT_REGULAR, 240, 144, 0.6f, C_MUTED, ALIGN_CENTER, T(T_NO_FAVS));
        } else {
            char dir[FS_PATH_MAX];
            rom_dir(s, dir, sizeof(dir));
            lm_text_draw(FONT_BOLD, 240, 112, 0.8f, C_TEXT, ALIGN_CENTER, T(T_NO_GAMES_FOUND));
            lm_text_draw(FONT_REGULAR, 240, 136, 0.6f, C_MUTED, ALIGN_CENTER, T(T_COPY_HERE));
            lm_text_draw(FONT_BOLD, 240, 156, 0.62f, C_CYAN, ALIGN_CENTER, dir);
        }
    } else {
        if (st.row >= count) st.row = count - 1;
        int top = st.row - ROWS / 2;
        if (top > count - ROWS) top = count - ROWS;
        if (top < 0) top = 0;
        for (int i = 0; i < ROWS && top + i < count; i++) {
            int idx = top + i, on = idx == st.row;
            float y = 30 + i * ROW_H;
            lm_theme_row(8, y, 270, ROW_H - 2, on);
            char name[200], path[FS_PATH_MAX];
            item_name(idx, name, sizeof(name));
            float tx = 18, maxw = 254;
            if (in_fav()) {
                /* System-Kürzel rechts in der Zeile */
                const char *sid = item_sys(idx)->id;
                float sw = lm_text_width(FONT_REGULAR, 0.45f, sid);
                lm_text_draw(FONT_REGULAR, 272, y + 13, 0.45f, on ? RGBA(0x0B, 0x0F, 0x26, 0x99) : C_DIM, ALIGN_RIGHT, sid);
                maxw -= sw + 8;
            } else {
                item_path(idx, path, sizeof(path));
                if (fav_find(path) >= 0) {
                    draw_star(23, y + 8.5f, 5.0f, on ? RGB(0xC0, 0x7A, 0x10) : RGB(0xFF, 0xD0, 0x60));
                    tx = 32;
                    maxw -= 14;
                }
            }
            lm_text_fit(on ? FONT_BOLD : FONT_REGULAR, 0.58f, name, sizeof(name), maxw);
            lm_text_draw(on ? FONT_BOLD : FONT_REGULAR, tx, y + 13, 0.58f, on ? C_INK : C_TEXT, ALIGN_LEFT, name);
        }
        /* rechte Seite: Cover (oder Kachel) + Angaben */
        System *is = item_sys(st.row);
        const PspGame *g = item_psp(st.row);
        if (s_detail_row != st.row) {
            if (++s_detail_wait > 6) {   /* erst laden, wenn die Auswahl kurz stillsteht */
                lm_image_free(&s_cover);
                s_has_cover = load_item_art(st.row, &s_cover, &s_meta, &s_has_meta);
                s_detail_row = st.row;
                s_detail_wait = 0;
            }
        }
        int fresh = s_detail_row == st.row;
        if (fresh && s_has_cover) {
            lm_gfx_rect(296, 28, 168, 116, RGBA(0, 0, 0, 0x40));
            draw_fit(&s_cover, 300, 30, 160, 112);
        } else {
            draw_tile(is, 380, 86, 150, 92, 0, 1.0f);
        }
        char size[24], line[160], title[160];
        item_name(st.row, title, sizeof(title));
        if (fresh && s_has_meta && s_meta.title[0])
            snprintf(title, sizeof(title), "%s", s_meta.title);
        lm_text_fit(FONT_BOLD, 0.66f, title, sizeof(title), 176);
        float y = 162;
        lm_text_draw(FONT_BOLD, 296, y, 0.66f, C_TEXT, ALIGN_LEFT, title);
        y += 18;
        format_size(item_size(st.row), size, sizeof(size));
        if (g) {
            snprintf(line, sizeof(line), "%s%s%s", is->name, g->disc_id[0] ? " · " : "", g->disc_id);
            lm_text_fit(FONT_REGULAR, 0.52f, line, sizeof(line), 176);
            lm_text_draw(FONT_REGULAR, 296, y, 0.52f, C_MUTED, ALIGN_LEFT, line);
            snprintf(line, sizeof(line), "%s · %s", pc_format_name(g->format), size);
            lm_text_draw(FONT_REGULAR, 296, y + 15, 0.48f, C_DIM, ALIGN_LEFT, line);
        } else {
            if (in_fav()) {
                lm_text_draw(FONT_REGULAR, 296, y, 0.52f, C_MUTED, ALIGN_LEFT, is->name);
                y += 15;
            }
            if (fresh && s_has_meta && (s_meta.year[0] || s_meta.genre[0])) {
                snprintf(line, sizeof(line), "%s%s%s", s_meta.year, s_meta.year[0] && s_meta.genre[0] ? " · " : "", s_meta.genre);
                lm_text_fit(FONT_REGULAR, 0.52f, line, sizeof(line), 176);
                lm_text_draw(FONT_REGULAR, 296, y, 0.52f, C_MUTED, ALIGN_LEFT, line);
                y += 15;
            }
            if (fresh && s_has_meta && s_meta.developer[0] && !in_fav()) {
                snprintf(line, sizeof(line), "%s", s_meta.developer);
                lm_text_fit(FONT_REGULAR, 0.52f, line, sizeof(line), 176);
                lm_text_draw(FONT_REGULAR, 296, y, 0.52f, C_MUTED, ALIGN_LEFT, line);
                y += 15;
            }
            char states[48], players[32];
            int ns = count_states(is, item_file(st.row));
            snprintf(states, sizeof(states), T(ns == 1 ? T_STATES_1 : T_STATES_N), ns);
            if (fresh && s_has_meta && s_meta.players[0]) {
                snprintf(players, sizeof(players), T(T_PLAYERS), s_meta.players);
                snprintf(line, sizeof(line), "%s · %s · %s", players, size, states);
            } else {
                snprintf(line, sizeof(line), "%s · %s", size, states);
            }
            lm_text_fit(FONT_REGULAR, 0.48f, line, sizeof(line), 176);
            lm_text_draw(FONT_REGULAR, 296, y, 0.48f, C_DIM, ALIGN_LEFT, line);
            char hint[96] = "";
            uint32_t hc = C_DIM;
            if (fresh && !s_has_meta)
                snprintf(hint, sizeof(hint), "%s", T(T_SYNC_HINT));
            else if (fresh && s_meta.desc[0]) {
                snprintf(hint, sizeof(hint), "%s", T(T_DESC_IN_DETAILS));
                hc = C_CYAN;
            }
            lm_text_fit(FONT_REGULAR, 0.45f, hint, sizeof(hint), 176);
            lm_text_draw(FONT_REGULAR, 296, y + 16, 0.45f, hc, ALIGN_LEFT, hint);
        }
    }
    static const ButtonGlyph gl[] = { BTN_CROSS, BTN_TRIANGLE, BTN_SQUARE, BTN_CIRCLE };
    const char *const l[] = { T(T_PLAY), T(T_DETAILS), T(T_FAVORITE), T(T_BACK) };
    lm_theme_hints(count ? 4 : 1, count ? gl : gl + 3, count ? l : l + 3, count > ROWS ? T(T_LR_PAGE) : NULL);
}

static void launch_item(int i)
{
    const PspGame *g = item_psp(i);
    if (g) {
        launch_psp_game(g);
        return;
    }
    char path[FS_PATH_MAX];
    item_path(i, path, sizeof(path));
    launch_rom(item_sys(i), path);
}

static void list_input(uint32_t k)
{
    if (k & PSP_CTRL_CIRCLE) { st.screen = SCR_HOME; return; }
    int count = item_count();
    if (count == 0)
        return;
    if (k & PSP_CTRL_UP) st.row = (st.row - 1 + count) % count;
    if (k & PSP_CTRL_DOWN) st.row = (st.row + 1) % count;
    if (k & PSP_CTRL_LTRIGGER) st.row = st.row - ROWS < 0 ? 0 : st.row - ROWS;
    if (k & PSP_CTRL_RTRIGGER) st.row = st.row + ROWS >= count ? count - 1 : st.row + ROWS;
    if (k & PSP_CTRL_SQUARE) {
        char path[FS_PATH_MAX];
        item_path(st.row, path, sizeof(path));
        toggle_favorite(item_sys(st.row)->id, path);
        if (in_fav()) {   /* aus der Favoritenliste entfernt → Liste neu aufbauen */
            build_fav_items();
            if (st.row >= s_fav_item_count) st.row = s_fav_item_count ? s_fav_item_count - 1 : 0;
            s_detail_row = -1;
        } else {
            build_fav_items();
        }
        return;
    }
    if (k & PSP_CTRL_TRIANGLE) {
        open_detail();
        return;
    }
    if (k & PSP_CTRL_CROSS)
        launch_item(st.row);
}

/* ---------------------------------------------------------------- Spieldetails mit Beschreibung */

#define DESC_LINES 64
#define DESC_W 318.0f
#define DESC_SIZE 0.52f
static char s_desc[DESC_LINES][160];
static int s_desc_count, s_desc_top;

/* Zeilenumbruch nach Wörtern anhand der tatsächlichen Textbreite */
static int wrap_text(const char *text, float maxw, char out[][160], int max_lines)
{
    int n = 0;
    char line[160] = "";
    const char *p = text;
    while (*p && n < max_lines) {
        while (*p == ' ') p++;
        const char *w = p;
        while (*p && *p != ' ') p++;
        char cand[320];
        snprintf(cand, sizeof(cand), "%s%s%.*s", line, line[0] ? " " : "", (int)(p - w), w);
        if (line[0] && (lm_text_width(FONT_REGULAR, DESC_SIZE, cand) > maxw || strlen(cand) >= sizeof(line))) {
            snprintf(out[n++], 160, "%s", line);
            snprintf(line, sizeof(line), "%.*s", (int)(p - w) < 159 ? (int)(p - w) : 159, w);
        } else {
            snprintf(line, sizeof(line), "%s", cand);
        }
    }
    if (line[0] && n < max_lines)
        snprintf(out[n++], 160, "%s", line);
    return n;
}

static void open_detail(void)
{
    if (item_count() == 0)
        return;
    lm_image_free(&s_cover);
    s_has_cover = load_item_art(st.row, &s_cover, &s_meta, &s_has_meta);
    s_detail_row = st.row;
    s_desc_count = s_has_meta && s_meta.desc[0] ? wrap_text(s_meta.desc, DESC_W, s_desc, DESC_LINES) : 0;
    s_desc_top = 0;
    st.screen = SCR_DETAIL;
}

#define DESC_VISIBLE 9

static void draw_detail(void)
{
    System *s = item_sys(st.row);
    const PspGame *g = item_psp(st.row);
    lm_theme_background(lerp_color(C_NAVY_TOP, s->c1, 0.45f), C_NAVY_BOT);
    lm_theme_header(s_sys[st.sys].name, in_fav() ? s->name : NULL);

    /* Cover links */
    if (s_has_cover) {
        lm_gfx_rect(10, 30, 124, 150, RGBA(0, 0, 0, 0x40));
        draw_fit(&s_cover, 12, 32, 120, 146);
    } else {
        draw_tile(s, 72, 80, 116, 76, 0, 1.0f);
    }

    /* Kopfdaten rechts */
    char title[160], line[200];
    item_name(st.row, title, sizeof(title));
    if (s_has_meta && s_meta.title[0])
        snprintf(title, sizeof(title), "%s", s_meta.title);
    lm_text_fit(FONT_BOLD, 0.78f, title, sizeof(title), 318);
    lm_text_draw(FONT_BOLD, 146, 46, 0.78f, C_TEXT, ALIGN_LEFT, title);
    line[0] = 0;
    if (g) {
        char size[24];
        format_size(g->size, size, sizeof(size));
        snprintf(line, sizeof(line), "%s%s%s · %s · %s", s->name, g->disc_id[0] ? " · " : "", g->disc_id, pc_format_name(g->format), size);
    } else if (s_has_meta) {
        char players[32] = "";
        if (s_meta.players[0])
            snprintf(players, sizeof(players), T(T_PLAYERS), s_meta.players);
        snprintf(line, sizeof(line), "%s%s%s%s%s", s_meta.year, s_meta.year[0] && s_meta.genre[0] ? " · " : "", s_meta.genre,
                 players[0] && (s_meta.year[0] || s_meta.genre[0]) ? " · " : "", players);
    }
    lm_text_fit(FONT_REGULAR, 0.52f, line, sizeof(line), 318);
    lm_text_draw(FONT_REGULAR, 146, 64, 0.52f, C_MUTED, ALIGN_LEFT, line);
    if (s_has_meta && (s_meta.developer[0] || s_meta.publisher[0])) {
        snprintf(line, sizeof(line), "%s%s%s", s_meta.developer,
                 s_meta.publisher[0] && strcmp(s_meta.publisher, s_meta.developer) ? " · " : "",
                 s_meta.publisher[0] && strcmp(s_meta.publisher, s_meta.developer) ? s_meta.publisher : "");
        lm_text_fit(FONT_REGULAR, 0.48f, line, sizeof(line), 318);
        lm_text_draw(FONT_REGULAR, 146, 79, 0.48f, C_DIM, ALIGN_LEFT, line);
    } else if (g) {
        snprintf(line, sizeof(line), "%s", g->path);
        lm_text_fit(FONT_REGULAR, 0.48f, line, sizeof(line), 318);
        lm_text_draw(FONT_REGULAR, 146, 79, 0.48f, C_DIM, ALIGN_LEFT, line);
    }
    lm_gfx_rect_hgrad(146, 88, 324, 1, RGBA(0x38, 0xE1, 0xFF, 0x90), RGBA(0xF4, 0x72, 0xB6, 0x10));

    /* Beschreibung */
    if (s_desc_count == 0) {
        const char *t = g ? T(T_SFO_INFO) : s_has_meta ? T(T_NO_DESC) : T(T_NO_INFO);
        snprintf(line, sizeof(line), "%s", t);
        lm_text_fit(FONT_REGULAR, DESC_SIZE, line, sizeof(line), 324);
        lm_text_draw(FONT_REGULAR, 146, 108, DESC_SIZE, C_DIM, ALIGN_LEFT, line);
    } else {
        for (int i = 0; i < DESC_VISIBLE && s_desc_top + i < s_desc_count; i++)
            lm_text_draw(FONT_REGULAR, 146, 106 + i * 14, DESC_SIZE, C_TEXT, ALIGN_LEFT, s_desc[s_desc_top + i]);
        if (s_desc_count > DESC_VISIBLE) {   /* Scrollbalken */
            float h = 126.0f * DESC_VISIBLE / s_desc_count;
            float y = 96 + (126.0f - h) * s_desc_top / (float)(s_desc_count - DESC_VISIBLE);
            lm_gfx_rect(474, 96, 2, 126, RGBA(0xFF, 0xFF, 0xFF, 0x20));
            lm_gfx_rect(474, y, 2, h, C_CYAN);
        }
        char src[96];
        snprintf(src, sizeof(src), "%s%s%s", s_meta.source, s_meta.license[0] ? " · " : "", s_meta.license);
        snprintf(line, sizeof(line), T(T_TEXT_SOURCE), src);
        lm_text_draw(FONT_REGULAR, 146, 240, 0.42f, C_DIM, ALIGN_LEFT, line);
    }
    static const ButtonGlyph gl[] = { BTN_CROSS, BTN_SQUARE, BTN_CIRCLE };
    const char *const l[] = { T(T_PLAY), T(T_FAVORITE), T(T_BACK) };
    lm_theme_hints(3, gl, l, s_desc_count > DESC_VISIBLE ? T(T_SCROLL_TEXT) : NULL);
}

static void detail_input(uint32_t k)
{
    if (k & (PSP_CTRL_CIRCLE | PSP_CTRL_TRIANGLE)) { st.screen = SCR_LIST; return; }
    int max_top = s_desc_count > DESC_VISIBLE ? s_desc_count - DESC_VISIBLE : 0;
    if (k & PSP_CTRL_UP) s_desc_top = s_desc_top > 0 ? s_desc_top - 1 : 0;
    if (k & PSP_CTRL_DOWN) s_desc_top = s_desc_top < max_top ? s_desc_top + 1 : max_top;
    if (k & PSP_CTRL_SQUARE) {
        char path[FS_PATH_MAX];
        item_path(st.row, path, sizeof(path));
        toggle_favorite(item_sys(st.row)->id, path);
        if (in_fav()) {   /* in der Favoritenliste: Eintrag ist weg → zurück zur Liste */
            build_fav_items();
            if (st.row >= s_fav_item_count) st.row = s_fav_item_count ? s_fav_item_count - 1 : 0;
            s_detail_row = -1;
            st.screen = SCR_LIST;
        } else {
            build_fav_items();
        }
        return;
    }
    if (k & PSP_CTRL_CROSS) {
        st.screen = SCR_LIST;   /* nach dem Spiel wieder in der Liste */
        launch_item(st.row);
    }
}

/* ---------------------------------------------------------------- PSP-Spiele (XMB-Stil) */

#define ICON_CACHE 8
static struct { int idx; Image img; int ok; } s_icons[ICON_CACHE];
static int s_icon_clock;
static Image s_pic;
static int s_pic_idx = -1, s_pic_wait;
static int s_view[MAX_PSP], s_view_count;

static void build_view(void)
{
    s_view_count = 0;
    for (int i = 0; i < s_psp_count; i++)
        if ((int)s_psp[i].group == s_psp_group)
            s_view[s_view_count++] = i;
    if (st.row >= s_view_count)
        st.row = s_view_count ? s_view_count - 1 : 0;
}

static const Image *icon_for(int idx)
{
    for (int i = 0; i < ICON_CACHE; i++)
        if (s_icons[i].idx == idx + 1)
            return s_icons[i].ok ? &s_icons[i].img : NULL;
    int slot = s_icon_clock++ % ICON_CACHE;
    lm_image_free(&s_icons[slot].img);
    s_icons[slot].idx = idx + 1;
    s_icons[slot].ok = 0;
    size_t len = 0;
    void *png = pc_load_png(&s_psp[idx], 0, &len);
    if (png) {
        s_icons[slot].ok = lm_image_from_png(&s_icons[slot].img, png, len, 256, 128) == 0;
        free(png);
    }
    return s_icons[slot].ok ? &s_icons[slot].img : NULL;
}

static void draw_icon(int idx, float x, float y, float w, float h, int selected)
{
    const Image *im = icon_for(idx);
    if (im) {
        lm_image_draw(im, x, y, w, h, 0xFFFFFFFF);
    } else {
        lm_gfx_rect_vgrad(x, y, w, h, RGB(0x2a, 0x3a, 0x9b), RGB(0x14, 0x12, 0x4a));
        lm_text_draw(FONT_BOLD, x + w / 2, y + h / 2 + 4, selected ? 0.55f : 0.4f, C_TEXT, ALIGN_CENTER,
                     pc_format_name(s_psp[idx].format));
    }
    if (selected) {
        lm_gfx_rect(x - 1, y - 1, w + 2, 1, 0xFFFFFFFF);
        lm_gfx_rect(x - 1, y + h, w + 2, 1, 0xFFFFFFFF);
        lm_gfx_rect(x - 1, y, 1, h, 0xFFFFFFFF);
        lm_gfx_rect(x + w, y, 1, h, 0xFFFFFFFF);
    }
}

static const char *psp_sys_id(const PspGame *g) { return g->group == PG_PS1 ? "PS1" : "PSP"; }

static void draw_psp(void)
{
    System *s = &s_sys[st.sys];
    build_view();

    /* PIC1 des gewählten Spiels erst laden, wenn die Auswahl kurz stillsteht */
    int cur = s_view_count ? s_view[st.row] : -1;
    if (cur != s_pic_idx) {
        if (++s_pic_wait > 10) {
            lm_image_free(&s_pic);
            s_pic_idx = cur;
            s_pic_wait = 0;
            size_t len = 0;
            void *png = cur >= 0 ? pc_load_png(&s_psp[cur], 1, &len) : NULL;
            if (png) {
                lm_image_from_png(&s_pic, png, len, 480, 272);
                free(png);
            }
        }
    }
    if (s_pic.pixels && s_pic_idx == cur) {
        lm_gfx_rect(0, 0, SCR_W, SCR_H, RGB(0, 0, 0));
        lm_image_draw(&s_pic, 0, 0, SCR_W, SCR_H, 0xFFFFFFFF);
        lm_gfx_rect_hgrad(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, 0xB0), RGBA(0, 0, 0, 0x20));
    } else {
        lm_theme_background(lerp_color(C_NAVY_TOP, s->c1, 0.5f), C_NAVY_BOT);
    }
    lm_theme_header(s->name, NULL);

    /* Kategorien */
    const char *cats[] = { "PSP", "PS1", "Homebrew" };
    int group_counts[3] = { 0, 0, 0 };
    for (int i = 0; i < s_psp_count; i++)
        group_counts[s_psp[i].group]++;
    float cx = 36;
    for (int g = 0; g < 3; g++) {
        char lbl[32];
        snprintf(lbl, sizeof(lbl), "%s · %d", cats[g], group_counts[g]);
        float w = lm_text_width(FONT_BOLD, 0.45f, lbl) + 14;
        int on = g == s_psp_group;
        lm_gfx_rect(cx, 26, w, 14, on ? 0xFFFFFFFF : RGBA(0, 0, 0, 0x60));
        lm_text_draw(FONT_BOLD, cx + 7, 37, 0.45f, on ? C_INK : C_TEXT, ALIGN_LEFT, lbl);
        cx += w + 6;
    }

    if (s_view_count == 0) {
        lm_text_draw(FONT_BOLD, 240, 124, 0.75f, C_TEXT, ALIGN_CENTER, T(T_NO_GAMES_CAT));
        lm_text_draw(FONT_REGULAR, 240, 146, 0.55f, C_MUTED, ALIGN_CENTER, T(s_psp_group == PG_PSP ? T_DIRS_PSP : T_DIRS_EBOOT));
    } else {
        /* Symbol-Spalte */
        for (int d = -2; d <= 2; d++) {
            int r = st.row + d;
            if (r < 0 || r >= s_view_count)
                continue;
            if (d == 0)
                draw_icon(s_view[r], 30, 96, 144, 80, 1);
            else
                draw_icon(s_view[r], 66, d < 0 ? 96 + d * 46 - 2 : 176 + 6 + (d - 1) * 46, 72, 40, 0);
        }
        const PspGame *g = &s_psp[s_view[st.row]];
        char line[200], size[24], title[160];
        float tx = 192;
        if (fav_find(g->path) >= 0) {
            draw_star(198, 107, 6.0f, RGB(0xFF, 0xD0, 0x60));
            tx = 210;
        }
        snprintf(title, sizeof(title), "%s", g->title);
        lm_text_fit(FONT_BOLD, 0.8f, title, sizeof(title), 470 - tx);
        lm_text_draw(FONT_BOLD, tx, 112, 0.8f, C_TEXT, ALIGN_LEFT, title);
        format_size(g->size, size, sizeof(size));
        snprintf(line, sizeof(line), "%s%s%s · %s", g->disc_id[0] ? g->disc_id : "", g->disc_id[0] ? " · " : "", pc_format_name(g->format), size);
        lm_text_draw(FONT_REGULAR, 192, 132, 0.55f, C_MUTED, ALIGN_LEFT, line);
        snprintf(line, sizeof(line), "%s", g->path);
        lm_text_fit(FONT_REGULAR, 0.48f, line, sizeof(line), 278);
        lm_text_draw(FONT_REGULAR, 192, 150, 0.48f, C_DIM, ALIGN_LEFT, line);
        lm_text_draw(FONT_REGULAR, 192, 168, 0.48f, C_DIM, ALIGN_LEFT, T(T_SFO_INFO));
        if (!lm_cfw_available()) {
            snprintf(line, sizeof(line), "%s", T(T_NEED_CFW_SHORT));
            lm_text_fit(FONT_REGULAR, 0.5f, line, sizeof(line), 278);
            lm_text_draw(FONT_REGULAR, 192, 188, 0.5f, C_PINK, ALIGN_LEFT, line);
        }
    }
    static const ButtonGlyph gl[] = { BTN_CROSS, BTN_SQUARE, BTN_CIRCLE };
    const char *const l[] = { T(T_START), T(T_FAVORITE), T(T_BACK) };
    if (s_view_count)
        lm_theme_hints(3, gl, l, T(T_LR_CATEGORY));
    else
        lm_theme_hints(1, gl + 2, l + 2, T(T_LR_CATEGORY));
}

static void psp_input(uint32_t k)
{
    if (k & PSP_CTRL_CIRCLE) { st.screen = SCR_HOME; return; }
    if (k & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) {
        int dir = (k & PSP_CTRL_RTRIGGER) ? 1 : -1;
        s_psp_group = (s_psp_group + dir + 3) % 3;   /* PSP → PS1 → Homebrew */
        st.row = 0;
        s_pic_idx = -2;
        return;
    }
    if (s_view_count == 0)
        return;
    if (k & PSP_CTRL_UP) st.row = st.row > 0 ? st.row - 1 : 0;
    if (k & PSP_CTRL_DOWN) st.row = st.row < s_view_count - 1 ? st.row + 1 : s_view_count - 1;
    if (k & PSP_CTRL_SQUARE) {
        const PspGame *g = &s_psp[s_view[st.row]];
        toggle_favorite(psp_sys_id(g), g->path);
        build_fav_items();
    }
    if (k & PSP_CTRL_CROSS)
        launch_psp_game(&s_psp[s_view[st.row]]);
}

/* ---------------------------------------------------------------- Einstellungen */

enum { SET_LANG, SET_AUTOSTART, SET_COUNT };
static int s_set_sel;
static int s_autostart_on, s_autostart_ok;

static void open_settings(void)
{
    s_set_sel = 0;
    s_autostart_ok = lm_autostart_supported(s_base);
    s_autostart_on = s_autostart_ok && lm_autostart_enabled(s_self);
    st.screen = SCR_SETTINGS;
}

static void settings_change(int dir)
{
    if (s_set_sel == SET_LANG) {
        /* Reihenfolge: System, Deutsch, English, Español, Français, 日本語 */
        int v = lm_lang_setting() + 1;            /* LANG_AUTO = -1 → 0 */
        v = (v + dir + LANG_COUNT + 1) % (LANG_COUNT + 1);
        lm_lang_set(v - 1);
        apply_lang();
        lm_fs_log("[Lumora] Sprache: %s\n", lm_lang_code(lm_lang_current()));
    } else if (s_set_sel == SET_AUTOSTART) {
        if (!s_autostart_ok) {
            toast(T(T_AUTOSTART_NOCFW));
            return;
        }
        int want = !s_autostart_on;
        if (lm_autostart_set(want, s_self, s_base) == 0) {
            s_autostart_on = lm_autostart_enabled(s_self);
            toast(T(s_autostart_on ? T_AUTOSTART_ON : T_AUTOSTART_OFF));
        } else {
            toast(T(T_AUTOSTART_FAIL));
        }
    }
}

static void settings_input(uint32_t k)
{
    if (k & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) { st.screen = SCR_HOME; return; }
    if (k & PSP_CTRL_UP) s_set_sel = (s_set_sel - 1 + SET_COUNT) % SET_COUNT;
    if (k & PSP_CTRL_DOWN) s_set_sel = (s_set_sel + 1) % SET_COUNT;
    if (k & PSP_CTRL_LEFT) settings_change(-1);
    if (k & (PSP_CTRL_RIGHT | PSP_CTRL_CROSS)) settings_change(1);
}

static void draw_settings(void)
{
    lm_theme_background(C_NAVY_TOP, C_NAVY_BOT);
    lm_theme_header(T(T_SETTINGS), NULL);

    char val[96];
    for (int i = 0; i < SET_COUNT; i++) {
        float y = 40 + i * 28;
        int on = i == s_set_sel;
        lm_theme_row(12, y, 456, 24, on);
        const char *label = i == SET_LANG ? T(T_LANGUAGE) : T(T_AUTOSTART);
        lm_text_draw(on ? FONT_BOLD : FONT_REGULAR, 26, y + 17, 0.66f, on ? C_INK : C_TEXT, ALIGN_LEFT, label);
        if (i == SET_LANG) {
            if (lm_lang_setting() == LANG_AUTO)
                snprintf(val, sizeof(val), "< %s (%s) >", T(T_LANG_SYSTEM), lm_lang_name(lm_lang_system()));
            else
                snprintf(val, sizeof(val), "< %s >", lm_lang_name((Lang)lm_lang_setting()));
        } else {
            snprintf(val, sizeof(val), "< %s >", T(s_autostart_on ? T_ON : T_OFF));
        }
        lm_text_draw(FONT_REGULAR, 456, y + 17, 0.6f, on ? C_INK : (i == SET_AUTOSTART && !s_autostart_ok ? C_DIM : C_MUTED), ALIGN_RIGHT, val);
    }

    /* Erklärung zur gewählten Zeile */
    char line[160];
    float y = 122;
    if (s_set_sel == SET_AUTOSTART) {
        TextId ids[2] = { T_AUTOSTART_D1, T_AUTOSTART_D2 };
        for (int i = 0; i < 2; i++) {
            snprintf(line, sizeof(line), "%s", T(ids[i]));
            lm_text_fit(FONT_REGULAR, 0.55f, line, sizeof(line), 448);
            lm_text_draw(FONT_REGULAR, 24, y + i * 17, 0.55f, C_MUTED, ALIGN_LEFT, line);
        }
        if (!s_autostart_ok)
            lm_text_draw(FONT_REGULAR, 24, y + 40, 0.55f, C_PINK, ALIGN_LEFT, T(T_AUTOSTART_NOCFW));
    } else {
        for (int l = 0; l < LANG_COUNT; l++) {
            int cur = l == (int)lm_lang_current();
            lm_text_draw(cur ? FONT_BOLD : FONT_REGULAR, 24 + l * 88, y, 0.55f, cur ? C_CYAN : C_DIM, ALIGN_LEFT, lm_lang_name((Lang)l));
        }
    }
    snprintf(line, sizeof(line), T(T_VERSION), LUMORA_VERSION);
    lm_text_draw(FONT_REGULAR, 24, 228, 0.48f, C_DIM, ALIGN_LEFT, line);

    static const ButtonGlyph gl[] = { BTN_CROSS, BTN_CIRCLE };
    const char *const l[] = { T(T_CHANGE), T(T_BACK) };
    lm_theme_hints(2, gl, l, NULL);
}

/* ---------------------------------------------------------------- Starten */

static int launch_rom(System *s, const char *path)
{
    char core[FS_PATH_MAX];
    snprintf(core, sizeof(core), "%s/CORES/%s/EBOOT.PBP", s_base, s->core_id);
    if (!lm_fs_exists(core)) {
        message(T(T_EMU_NOT_FOUND), core);
        return -1;
    }
    save_state();
    add_history(s->id, path);
    lm_gfx_begin(C_NAVY_BOT);
    lm_theme_background(lerp_color(C_NAVY_TOP, s->c1, 0.55f), C_NAVY_BOT);
    lm_text_draw(FONT_BOLD, 240, 140, 0.8f, C_TEXT, ALIGN_CENTER, T(T_STARTING));
    lm_gfx_end(1);
    int rc = lm_launch_core(core, path, s_self);
    char err[64];
    snprintf(err, sizeof(err), T(T_ERROR_CODE), (unsigned)rc);
    message(T(T_EMU_START_FAILED), err);
    return rc;
}

static int launch_psp_game(const PspGame *g)
{
    if (!lm_cfw_available()) {
        message(T(T_CFW_NEEDED), T(T_CFW_NEEDED_TEXT));
        return -2;
    }
    save_state();
    add_history(psp_sys_id(g), g->path);
    lm_boot_note_return();   /* beim Autostart nach dem Spiel zurück zu Lumora */
    int rc = lm_launch_psp(g);
    char err[64];
    snprintf(err, sizeof(err), T(T_ERROR_CODE), (unsigned)rc);
    message(T(T_GAME_START_FAILED), err);
    return rc;
}

static int launch_recent(const Recent *r)
{
    System *s = sys_by_id(r->sys);
    if (!s)
        return -1;
    if (s->core_id)
        return launch_rom(s, r->path);
    int k = psp_index_of(r->path);
    if (k >= 0)
        return launch_psp_game(&s_psp[k]);
    message(T(T_GAME_MISSING), r->path);
    return -1;
}

/* ---------------------------------------------------------------- main */

static void splash(const char *text)
{
    char ver[48];
    snprintf(ver, sizeof(ver), T(T_VERSION), LUMORA_VERSION);
    lm_gfx_begin(C_NAVY_BOT);
    lm_theme_background(C_NAVY_TOP, C_NAVY_BOT);
    lm_text_draw(FONT_BOLD, 240, 128, 1.0f, C_TEXT, ALIGN_CENTER, "Lumora");
    lm_text_draw(FONT_REGULAR, 240, 150, 0.55f, C_MUTED, ALIGN_CENTER, text);
    lm_text_draw(FONT_REGULAR, 240, 252, 0.45f, C_DIM, ALIGN_CENTER, ver);
    lm_gfx_end(1);
}

int main(int argc, char *argv[])
{
    int th = sceKernelCreateThread("lumora_cb", cb_thread, 0x11, 0xFA0, PSP_THREAD_ATTR_USER, NULL);
    if (th >= 0)
        sceKernelStartThread(th, 0, NULL);
    scePowerSetClockFrequency(333, 333, 166);

    snprintf(s_self, sizeof(s_self), "%s", argc > 0 && argv[0] ? argv[0] : "ms0:/PSP/GAME/LUMORA/EBOOT.PBP");
    snprintf(s_base, sizeof(s_base), "%s", s_self);
    char *slash = strrchr(s_base, '/');
    if (slash)
        *slash = 0;

    lm_fs_mkdirs(LUMORA_ROOT "/ROMS");
    lm_gfx_init();
    lm_theme_init();
    lm_lang_init();
    apply_lang();
    lm_input_init();
    lm_fs_log("[Lumora] Startbildschirm " LUMORA_VERSION " gestartet: %s (CFW: %s, Sprache: %s)\n", s_self,
              lm_cfw_available() ? "ja" : "nein", lm_lang_code(lm_lang_current()));

    for (int i = 0; i < NSYS; i++)
        for (int k = 0; k < LOGO_COUNT; k++)
            if (strcmp(logo_images[k].id, s_sys[i].id) == 0) {
                lm_image_from_rgba(&s_sys[i].logo, logo_images[k].rgba, logo_images[k].w, logo_images[k].h);
                s_sys[i].has_logo = 1;
            }

    splash(T(T_READING_MS));
    s_psp_count = pc_scan(s_psp, MAX_PSP);
    load_favorites();
    count_all();
    load_history();
    for (int i = 0; i < s_recent_count && i < 4; i++) {
        Recent *r = &s_recent[i];
        if (sys_by_id(r->sys) && sys_by_id(r->sys)->core_id) {
            Meta m;
            r->has_cover = load_cover(r->sys, r->path, &r->cover);
            if (load_meta(r->sys, r->path, &m) && m.title[0])
                snprintf(r->title, sizeof(r->title), "%s", m.title);
        }
    }
    load_state();
    s_anim = (float)st.sys;
    if (st.screen == SCR_LIST)
        { int row = st.row; open_system(); st.row = row < item_count() ? row : 0; }
    else if (st.screen == SCR_SETTINGS)
        st.screen = SCR_HOME;
    lm_fs_log("[Lumora] %d PSP-Inhalte, %d Favoriten gefunden\n", s_psp_count, s_fav_item_count);

    /* Entwickler-Selbsttest: Datei ms0:/LUMORA/launcher-selftest spielt eine feste Tastenfolge ab. */
    if (lm_fs_exists(LUMORA_ROOT "/launcher-selftest")) {
        static const InputStep script[] = {
            { 60, 61, PSP_CTRL_LEFT }, { 80, 81, PSP_CTRL_LEFT },      /* → PSP-Kachel */
            { 110, 111, PSP_CTRL_CROSS },                              /* PSP-Spiele öffnen */
            { 140, 141, PSP_CTRL_DOWN },                               /* zweites Spiel (CSO) */
            { 300, 301, PSP_CTRL_RTRIGGER },                           /* Kategorie PS1 */
            { 420, 421, PSP_CTRL_CIRCLE },                             /* zurück */
            { 450, 451, PSP_CTRL_RIGHT }, { 470, 471, PSP_CTRL_RIGHT },/* → GBA */
            { 500, 501, PSP_CTRL_CROSS },                              /* ROM-Liste */
            { 640, 641, PSP_CTRL_CROSS },                              /* Spiel starten */
        };
        /* Variante "detail": in der aktuellen Liste Details öffnen und Text blättern */
        static const InputStep detail_script[] = {
            { 40, 41, PSP_CTRL_TRIANGLE }, { 260, 261, PSP_CTRL_DOWN }, { 275, 276, PSP_CTRL_DOWN },
            { 290, 291, PSP_CTRL_DOWN },
        };
        /* Variante "fav": GBA-Liste → Spiel als Favorit, zur Favoritenkachel, Liste öffnen,
         * Details, zurück, Einstellungen öffnen, Sprache umschalten, zurück */
        static const InputStep fav_script[] = {
            { 40, 41, PSP_CTRL_CROSS },                                /* GBA-Liste */
            { 90, 91, PSP_CTRL_SQUARE },                               /* Favorit */
            { 200, 201, PSP_CTRL_CIRCLE },                             /* zurück */
            { 230, 231, PSP_CTRL_LTRIGGER },                           /* → Favoriten */
            { 300, 301, PSP_CTRL_CROSS },                              /* Favoritenliste */
            { 420, 421, PSP_CTRL_TRIANGLE },                           /* Details */
            { 520, 521, PSP_CTRL_CIRCLE }, { 560, 561, PSP_CTRL_CIRCLE },
            { 600, 601, PSP_CTRL_START },                              /* Einstellungen */
            { 680, 681, PSP_CTRL_RIGHT },                              /* Sprache weiter */
            { 760, 761, PSP_CTRL_DOWN },                               /* Autostart-Zeile */
            { 840, 841, PSP_CTRL_CIRCLE },
        };
        size_t n = 0;
        char *txt = lm_fs_read_all(LUMORA_ROOT "/launcher-selftest", &n);
        int detail = txt && n >= 6 && memcmp(txt, "detail", 6) == 0;
        int cross = txt && n >= 5 && memcmp(txt, "cross", 5) == 0;   /* in aktueller Liste ✕ drücken */
        int fav = txt && n >= 3 && memcmp(txt, "fav", 3) == 0;
        static const InputStep cross_script[] = { { 60, 61, PSP_CTRL_CROSS } };
        free(txt);
        sceIoRemove(LUMORA_ROOT "/launcher-selftest");
        if (cross) {
            lm_input_set_script(cross_script, 1);
        } else if (detail) {
            lm_input_set_script(detail_script, sizeof(detail_script) / sizeof(detail_script[0]));
        } else if (fav) {
            lm_input_set_script(fav_script, sizeof(fav_script) / sizeof(fav_script[0]));
            st.screen = SCR_HOME;
            st.sys = SYS_DEFAULT;
            s_anim = (float)SYS_DEFAULT;
        } else {
            lm_input_set_script(script, sizeof(script) / sizeof(script[0]));
            st.screen = SCR_HOME;
            st.sys = SYS_DEFAULT;
            s_anim = (float)SYS_DEFAULT;
        }
        lm_fs_log("[Lumora] Startbildschirm-Selbsttest aktiv\n");
    }

    Screen prev = (Screen)-1;
    int prev_group = -1;
    lm_input_wait_release();
    while (!g_quit) {
        if (st.screen != prev || (st.screen == SCR_PSP && s_psp_group != prev_group)) {
            static const char *names[] = { "Start", "ROM-Liste", "PSP-Spiele", "Details", "Einstellungen" };
            lm_fs_log("[Lumora] Ansicht: %s (System %s, Kategorie %d)\n", names[st.screen], s_sys[st.sys].id, s_psp_group);
            prev = st.screen;
            prev_group = s_psp_group;
        }
        lm_input_update();
        uint32_t k = lm_input_repeat();
        switch (st.screen) {
        case SCR_HOME: home_input(k); break;
        case SCR_LIST: list_input(k); break;
        case SCR_PSP:  psp_input(k); break;
        case SCR_DETAIL: detail_input(k); break;
        case SCR_SETTINGS: settings_input(k); break;
        }
        lm_theme_tick();
        lm_gfx_begin(C_NAVY_BOT);
        switch (st.screen) {
        case SCR_HOME: draw_home(); break;
        case SCR_LIST: draw_list(); break;
        case SCR_PSP:  draw_psp(); break;
        case SCR_DETAIL: draw_detail(); break;
        case SCR_SETTINGS: draw_settings(); break;
        }
        if (s_toast_t > 0) {
            lm_theme_toast(s_toast);
            s_toast_t--;
        }
        lm_gfx_end(1);
    }
    save_state();
    lm_boot_note_quit();   /* beim Autostart: Beenden führt zum XMB */
    lm_gfx_shutdown();
    sceKernelExitGame();
    return 0;
}
