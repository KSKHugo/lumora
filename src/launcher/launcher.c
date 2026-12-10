/* Lumora – Startbildschirm: Favoriten, alle Systeme, ROM-Listen und PSP-/PS1-Spiele vom Memory Stick.
 * Startet die Emulator-Kerne (CORES/<ID>/EBOOT.PBP) und PSP-Inhalte über die CFW. MIT-Lizenz. */
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <psppower.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "../platform/fs.h"
#include "../platform/gfx.h"
#include "../platform/input.h"
#include "../platform/sfx.h"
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
#define MAX_ROMS 4096   /* je System; der GB-Ordner eines Testers hat 1348 Spiele */
static PspGame s_psp[MAX_PSP];
static int s_psp_count;
static FsEntry s_roms[MAX_ROMS];
static int s_rom_count;

static int s_psp_group;   /* in der PSP-Ansicht gewählte Kategorie (PspGroup) */
static char s_self[FS_PATH_MAX];     /* eigener EBOOT-Pfad (Rücksprungziel der Kerne) */
static char s_base[FS_PATH_MAX];     /* Ordner der Launcher-EBOOT */

/* ---------------------------------------------------------------- Zustand & Verlauf */

typedef enum { SCR_HOME, SCR_LIST, SCR_PSP, SCR_DETAIL, SCR_SETTINGS, SCR_SEARCH } Screen;
static struct { Screen screen; int sys, row, focus_recent, recent_sel; } st = { SCR_HOME, SYS_DEFAULT, 0, 0, 0 };

#define STATE_FILE   LUMORA_ROOT "/launcher.state"
#define HISTORY_FILE LUMORA_ROOT "/history.txt"
#define FAV_FILE     LUMORA_ROOT "/favorites.txt"
#define MAX_RECENT 6

typedef struct { char sys[8]; char path[256]; Image cover; int has_cover; char title[96]; } Recent;
static Recent s_recent[MAX_RECENT];
static int s_recent_count;

/* Suche über alle Systeme (Zustand; Umsetzung weiter unten) */
#define QUERY_MAX 32
static char s_query[QUERY_MAX + 1];
static int s_search_mode;   /* Spieleliste und Details zeigen die Suchtreffer */

/* Blade-Ansicht (Einstellung "ui=blades"): ersetzt Startbildschirm und Spielelisten */
static int s_blades;
static int s_sounds = 1;   /* Klänge der Oberfläche (settings.txt: sounds=on|off) */
static int s_blade_sys = -1;   /* System, dessen Liste gerade geladen ist */
/* Wohin "Zurück" aus den Details führt */
static Screen list_screen(void) { return s_blades && !s_search_mode ? SCR_HOME : SCR_LIST; }

/* Zustand: Ansicht, System-Kennung, Zeile, PSP-Kategorie, Suche aktiv, Suchtext */
static void save_state(void)
{
    char buf[128];
    int n = snprintf(buf, sizeof(buf), "%d %s %d %d %d %s\n", (int)st.screen, s_sys[st.sys].id, st.row, s_psp_group,
                     s_search_mode, s_query);
    lm_fs_write_all(STATE_FILE, buf, (size_t)n);
}

static void load_state(void)
{
    size_t n = 0;
    char *buf = lm_fs_read_all(STATE_FILE, &n);
    if (!buf)
        return;
    char tmp[128];
    size_t k = n < sizeof(tmp) - 1 ? n : sizeof(tmp) - 1;
    memcpy(tmp, buf, k);
    tmp[k] = 0;
    free(buf);
    int scr, row, grp = 0, search = 0;
    char id[8], q[QUERY_MAX + 1] = "";
    int got = sscanf(tmp, "%d %7s %d %d %d %32[^\r\n]", &scr, id, &row, &grp, &search, q);
    if (got < 3 || scr < 0 || scr > SCR_SEARCH || scr == SCR_SETTINGS)
        return;
    for (int i = 0; i < NSYS; i++)
        if (strcmp(s_sys[i].id, id) == 0) {
            st.screen = scr == SCR_DETAIL ? SCR_LIST : (Screen)scr;
            st.sys = i;
            st.row = row < 0 ? 0 : row;
            s_psp_group = grp >= 0 && grp <= 2 ? grp : 0;
            s_search_mode = got >= 5 && search && (st.screen == SCR_LIST || st.screen == SCR_SEARCH);
            if (s_search_mode)
                snprintf(s_query, sizeof(s_query), "%s", q);
            else if (st.screen == SCR_SEARCH)
                st.screen = SCR_HOME;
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
static int index_find_rom(int sys, const char *path, unsigned long *size);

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
            /* Größe aus dem Suchverzeichnis: sceIoGetstat durchsucht auf dem Memory Stick den
             * ganzen Ordner – bei 1000+ Dateien rund 40 ms je Favorit. Mit 38 Favoriten hing jeder
             * Wechsel aufs Favoriten-Blatt 1,45 s. */
            int fi = index_find_rom(si, it->path, &it->size);
            if (fi < 0) {
                SceIoStat stt;
                if (fi == -1 || sceIoGetstat(it->path, &stt) < 0)
                    continue;   /* nicht im Ordner gefunden: Datei fehlt */
                it->size = (unsigned long)stt.st_size;
            }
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

static void index_clear(void);
static void index_add(int sys, int psp, const char *name, const char *display, unsigned long size);

/* Spiele je System zählen und dabei das Suchverzeichnis aufbauen */
static void count_all(void)
{
    static FsEntry tmp[MAX_ROMS];
    index_clear();
    for (int k = 0; k < s_psp_count; k++)
        index_add(sys_index(s_psp[k].group == PG_PS1 ? "PS1" : "PSP"), k, s_psp[k].title, s_psp[k].title, s_psp[k].size);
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
        for (int k = 0; k < s->count; k++) {
            char stem[200];
            lm_fs_stem(tmp[k].name, stem, sizeof(stem));
            index_add(i, -1, tmp[k].name, stem, tmp[k].size);
        }
    }
    build_fav_items();
}

/* ---------------------------------------------------------------- Einträge der Spieleliste
 * Die Liste zeigt entweder die ROMs eines Systems (s_roms) oder die Favoriten (s_fav_items). */

/* Suchtreffer: gleiche Form wie die Favoriten-Einträge */
#define MAX_HITS 500
static FavItem s_hits[MAX_HITS];
static int s_hit_count, s_hit_total;

/* Blade-Ansicht: PSP-/PS1-Inhalte als Liste (gleiche Form wie die Favoriten) */
static FavItem s_psp_items[MAX_PSP];
static int s_psp_item_count, s_psp_list;

static int in_fav(void) { return !s_search_mode && st.sys == SYS_FAV; }
/* Liste aus FavItem-Einträgen (Favoriten, Suchtreffer oder PSP-Inhalte im Blade) */
static int virt(void) { return s_search_mode || st.sys == SYS_FAV || s_psp_list; }
static const FavItem *vitem(int i)
{
    return s_search_mode ? &s_hits[i] : in_fav() ? &s_fav_items[i] : &s_psp_items[i];
}
static int item_count(void)
{
    return s_search_mode ? s_hit_count : in_fav() ? s_fav_item_count : s_psp_list ? s_psp_item_count : s_rom_count;
}
static System *item_sys(int i) { return virt() ? &s_sys[vitem(i)->sys] : &s_sys[st.sys]; }
static const PspGame *item_psp(int i) { return virt() && vitem(i)->psp >= 0 ? &s_psp[vitem(i)->psp] : NULL; }
static unsigned long item_size(int i) { return virt() ? vitem(i)->size : s_roms[i].size; }
/* Dateiname bzw. Pfad für Cover und Spielinfos */
static const char *item_file(int i) { return virt() ? vitem(i)->path : s_roms[i].name; }

static void item_path(int i, char *out, size_t n)
{
    if (virt()) {
        snprintf(out, n, "%s", vitem(i)->path);
    } else {
        char dir[FS_PATH_MAX];
        rom_dir(&s_sys[st.sys], dir, sizeof(dir));
        snprintf(out, n, "%s/%s", dir, s_roms[i].name);
    }
}

static void item_name(int i, char *out, size_t n)
{
    if (virt())
        snprintf(out, n, "%s", vitem(i)->name);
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
static void open_search(void);
static int launch_recent(const Recent *r);

/* Zeile „Zuletzt gespielt“ (Startansicht und Blade-Ansicht) */
static void draw_recent(float label_y, float tile_y)
{
    lm_text_draw(FONT_BOLD, 14, label_y, 0.5f, st.focus_recent ? C_CYAN : C_DIM, ALIGN_LEFT, T(T_RECENT));
    if (s_recent_count == 0) {
        char none[160];
        snprintf(none, sizeof(none), "%s", T(T_RECENT_NONE));
        lm_text_fit(FONT_REGULAR, 0.55f, none, sizeof(none), 452);
        lm_text_draw(FONT_REGULAR, 14, label_y + 20, 0.55f, C_DIM, ALIGN_LEFT, none);
    }
    for (int i = 0; i < s_recent_count && i < 4; i++) {
        float x = 12 + i * 116, y = tile_y, w = 110, h = 34;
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
}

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

    draw_recent(202, 208);

    /* Suche auf SELECT – überall gleich, auch in den Blades */
    static const ButtonGlyph g[] = { BTN_CROSS, BTN_CIRCLE };
    const char *const l[] = { T(T_OPEN), T(T_QUIT) };
    char right[128];
    if (s_recent_count)
        snprintf(right, sizeof(right), "%s · %s · %s", T(T_SELECT_SEARCH), T(T_HINT_RECENT), T(T_HINT_SETTINGS));
    else
        snprintf(right, sizeof(right), "%s · %s", T(T_SELECT_SEARCH), T(T_HINT_SETTINGS));
    lm_theme_hints(2, g, l, right);
}

static void home_input(uint32_t k)
{
    if (k & PSP_CTRL_START) {
        open_settings();
        return;
    }
    if (k & PSP_CTRL_SELECT) {
        open_search();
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
    int before = st.sys;
    if (k & PSP_CTRL_LEFT) st.sys = (st.sys - 1 + NSYS) % NSYS;
    if (k & PSP_CTRL_RIGHT) st.sys = (st.sys + 1) % NSYS;
    if (k & PSP_CTRL_LTRIGGER) st.sys = 0;
    if (st.sys != before && s_sounds)   /* mit → rücken die Kacheln nach links */
        lm_sfx_play((k & PSP_CTRL_RIGHT) ? SFX_SWOOSH_LEFT : SFX_SWOOSH_RIGHT);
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
    s_search_mode = 0;
    s_psp_list = 0;
    s_blade_sys = -1;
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

/* Spielstände zählen kostet zehn Dateizugriffe auf den Memory Stick – nur einmal je Spiel,
 * nicht in jedem Bild (Spiele laufen in eigenen Programmen, danach startet Lumora neu) */
static int states_cached(const System *s, const char *rom_name)
{
    static char key[300];
    static int n;
    char k[300];
    snprintf(k, sizeof(k), "%s/%s", s->core_id ? s->core_id : "", rom_name);
    if (strcmp(k, key) != 0) {
        n = count_states(s, rom_name);
        snprintf(key, sizeof(key), "%s", k);
    }
    return n;
}

static void draw_list(void)
{
    System *s = &s_sys[st.sys];
    int count = item_count();
    char sub[128], games[32];
    if (s_search_mode) {
        System *cs = count ? item_sys(st.row < count ? st.row : 0) : s;
        lm_theme_background(lerp_color(C_NAVY_TOP, cs->c1, 0.30f), C_NAVY_BOT);
        games_label(s_hit_total, games, sizeof(games));
        snprintf(sub, sizeof(sub), "· \"%s\" · %s", s_query, games);
        lm_text_fit(FONT_REGULAR, 0.55f, sub, sizeof(sub), 300);
        lm_theme_header(T(T_SEARCH), sub);
    } else {
        lm_theme_background(lerp_color(C_NAVY_TOP, s->c1, 0.35f), C_NAVY_BOT);
        games_label(count, games, sizeof(games));
        snprintf(sub, sizeof(sub), "· %s · %s", games, s->core_name);
        lm_theme_header(s->name, sub);
    }

    if (count == 0) {
        if (s_search_mode) {
            lm_text_draw(FONT_BOLD, 240, 130, 0.8f, C_TEXT, ALIGN_CENTER, T(T_SEARCH_NONE));
        } else if (in_fav()) {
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
            if (virt()) {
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
            if (virt()) {
                lm_text_draw(FONT_REGULAR, 296, y, 0.52f, C_MUTED, ALIGN_LEFT, is->name);
                y += 15;
            }
            if (fresh && s_has_meta && (s_meta.year[0] || s_meta.genre[0])) {
                snprintf(line, sizeof(line), "%s%s%s", s_meta.year, s_meta.year[0] && s_meta.genre[0] ? " · " : "", s_meta.genre);
                lm_text_fit(FONT_REGULAR, 0.52f, line, sizeof(line), 176);
                lm_text_draw(FONT_REGULAR, 296, y, 0.52f, C_MUTED, ALIGN_LEFT, line);
                y += 15;
            }
            if (fresh && s_has_meta && s_meta.developer[0] && !virt()) {
                snprintf(line, sizeof(line), "%s", s_meta.developer);
                lm_text_fit(FONT_REGULAR, 0.52f, line, sizeof(line), 176);
                lm_text_draw(FONT_REGULAR, 296, y, 0.52f, C_MUTED, ALIGN_LEFT, line);
                y += 15;
            }
            char states[48], players[32];
            int ns = fresh ? states_cached(is, item_file(st.row)) : -1;   /* erst, wenn die Auswahl stillsteht */
            snprintf(states, sizeof(states), T(ns == 1 ? T_STATES_1 : T_STATES_N), ns);
            if (fresh && s_has_meta && s_meta.players[0]) {
                snprintf(players, sizeof(players), T(T_PLAYERS), s_meta.players);
                snprintf(line, sizeof(line), "%s · %s · %s", players, size, states);
            } else if (ns >= 0) {
                snprintf(line, sizeof(line), "%s · %s", size, states);
            } else {
                snprintf(line, sizeof(line), "%s", size);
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
    char right[96] = "";
    if (!s_search_mode)   /* in den Suchergebnissen führt ◯ zurück zur Tastatur */
        snprintf(right, sizeof(right), "%s", T(T_SELECT_SEARCH));
    if (count > ROWS)
        snprintf(right + strlen(right), sizeof(right) - strlen(right), "%s%s", right[0] ? " · " : "", T(T_LR_PAGE));
    lm_theme_hints(count ? 4 : 1, count ? gl : gl + 3, count ? l : l + 3, right[0] ? right : NULL);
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
    if (k & PSP_CTRL_CIRCLE) { st.screen = s_search_mode ? SCR_SEARCH : SCR_HOME; return; }
    if ((k & PSP_CTRL_SELECT) && !s_search_mode) { open_search(); return; }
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


/* ---------------------------------------------------------------- Blade-Ansicht
 * Angelehnt an die „Blades“ älterer Konsolen-Oberflächen: Jedes System ist ein farbiges Blatt.
 * Die Blätter links vom gewählten liegen darunter, die rechts davon darüber; von beiden sieht
 * man nur den Rand mit dem hochkant gestellten Logo. Das gewählte Blatt zeigt Logo und Spieleliste.
 * L/R wechselt das Blatt, ↑/↓ wählt ein Spiel, ←/→ blättert seitenweise. Die Zeile „Zuletzt
 * gespielt“ liegt im Ring zwischen letztem und erstem Spiel: ↑ auf dem ersten oder ↓ auf dem
 * letzten Spiel führt hinein. */

#define BL_TOP 26.0f
#define BL_BOT 196.0f   /* darunter: Zeile „Zuletzt gespielt“ */
#define BL_SPINE 20.0f   /* Rand mit Logo */
#define BL_THIN 6.0f     /* weiter entfernte Blätter: nur ein Farbstreifen */
#define BL_NEAR 3        /* so viele Blätter je Seite zeigen ihr Logo */
#define BL_ROWS 6
#define BL_ROW_H 19

static float s_blade_anim;
static int s_blade_row[NSYS];

/* Linke Kante jedes Blatts, wenn Blatt f gewählt ist */
static void blade_edges(int f, float *x)
{
    float acc = 0;
    for (int i = 0; i <= f; i++) {
        x[i] = acc;
        acc += f - i <= BL_NEAR ? BL_SPINE : BL_THIN;
    }
    acc = SCR_W;
    for (int i = NSYS - 1; i > f; i--) {
        acc -= i - f <= BL_NEAR ? BL_SPINE : BL_THIN;
        x[i] = acc;
    }
}

static int roms_from_index(int sys);

static void blade_load(void)
{
    System *s = &s_sys[st.sys];
    s_psp_list = 0;
    s_detail_row = -1;
    if (st.sys == SYS_FAV) {
        build_fav_items();
    } else if (is_psp_sys(s)) {
        /* PSP-Blatt: Spiele und Homebrew, PS1-Blatt: PS1-Spiele */
        s_psp_item_count = 0;
        for (int k = 0; k < s_psp_count; k++) {
            int g = (int)s_psp[k].group;
            if (g != s->psp_group && !(s->psp_group == PG_PSP && g == PG_HOMEBREW))
                continue;
            FavItem *it = &s_psp_items[s_psp_item_count++];
            it->sys = st.sys;
            it->psp = k;
            it->size = s_psp[k].size;
            snprintf(it->path, sizeof(it->path), "%s", s_psp[k].path);
            snprintf(it->name, sizeof(it->name), "%s", s_psp[k].title);
        }
        qsort(s_psp_items, s_psp_item_count, sizeof(FavItem), cmp_fav_item);
        s_psp_list = 1;
    } else {
        /* aus dem beim Start gelesenen Suchverzeichnis – den Ordner bei jedem L/R neu vom
         * Memory Stick zu lesen, hat das Blättern ausgebremst */
        s_rom_count = roms_from_index(st.sys);
        if (s_rom_count != s->count) {   /* Verzeichnis unvollständig: doch vom Stick lesen */
            char dir[FS_PATH_MAX];
            rom_dir(s, dir, sizeof(dir));
            s_rom_count = lm_fs_list(dir, s->exts, s_roms, MAX_ROMS);
        }
    }
    s_blade_sys = st.sys;
    int n = item_count();
    if (st.row >= n)
        st.row = n ? n - 1 : 0;
}

static void blade_select(int sys)
{
    if (sys < 0 || sys >= NSYS || sys == st.sys)
        return;
    /* Wischen in Bewegungsrichtung: mit R rücken die Blätter nach links */
    if (s_sounds)
        lm_sfx_play(sys > st.sys ? SFX_SWOOSH_LEFT : SFX_SWOOSH_RIGHT);
    s_blade_row[st.sys] = st.row;
    st.sys = sys;
    st.row = s_blade_row[sys];
    blade_load();
}

/* Logo eines Systems waagerecht in ein Feld einpassen; gibt die genutzte Breite zurück */
static float blade_logo(const System *s, float x, float cy, float maxw, float maxh, uint32_t a)
{
    if (s == &s_sys[SYS_FAV]) {
        draw_star(x + 11, cy, 10.0f, RGBA(0xFF, 0xE0, 0x8A, a));
        return 26 + lm_text_draw(FONT_BOLD, x + 26, cy + 7, 0.85f, RGBA(0xFF, 0xFF, 0xFF, a), ALIGN_LEFT, s->name) - (x + 26);
    }
    if (s->has_logo) {
        float lh = maxh, lw = lh * s->logo.w / (float)s->logo.h;
        if (lw > maxw) { lw = maxw; lh = lw * s->logo.h / (float)s->logo.w; }
        lm_image_draw(&s->logo, x, cy - lh / 2, lw, lh, RGBA(0xFF, 0xFF, 0xFF, a));
        return lw;
    }
    char name[64];
    snprintf(name, sizeof(name), "%s", s->name);
    lm_text_fit(FONT_BOLD, 0.85f, name, sizeof(name), maxw);
    return lm_text_draw(FONT_BOLD, x, cy + 7, 0.85f, RGBA(0xFF, 0xFF, 0xFF, a), ALIGN_LEFT, name) - x;
}

/* Rand eines Blatts: Logo bzw. Name hochkant, von unten nach oben zu lesen */
static void blade_spine(const System *s, float x, uint32_t a)
{
    float cx = x + BL_SPINE / 2, top = BL_TOP + 10, len = 120;
    if (s->has_logo) {
        float lw = 14.0f, lh = lw * s->logo.w / (float)s->logo.h;   /* lh: Länge hochkant */
        if (lh > len) { lh = len; lw = lh * s->logo.h / (float)s->logo.w; }
        lm_image_draw_up(&s->logo, cx - lw / 2, top, lw, lh, RGBA(0xFF, 0xFF, 0xFF, a));
    } else {
        char name[64];
        snprintf(name, sizeof(name), "%s", s->name);
        lm_text_fit(FONT_BOLD, 0.55f, name, sizeof(name), len);
        float w = lm_text_width(FONT_BOLD, 0.55f, name);
        lm_text_draw_up(FONT_BOLD, cx + 4, top + w, 0.55f, RGBA(0xFF, 0xFF, 0xFF, a), ALIGN_LEFT, name);
        if (s == &s_sys[SYS_FAV])
            draw_star(cx, top + w + 12, 5.0f, RGBA(0xFF, 0xE0, 0x8A, a));
    }
}

/* Inhalt des gewählten Blatts: Logo, Angaben, Spieleliste und Cover */
static void blade_content(System *s, float x, float w)
{
    float l = x + BL_SPINE + 4, r = x + w - 10;
    if (r - l < 80)
        return;
    lm_gfx_clip(x, BL_TOP, w, BL_BOT - BL_TOP);
    int count = item_count();
    float used = blade_logo(s, l, BL_TOP + 20, fminf(170, r - l), 26, 0xFF);

    char sub[128], games[32];
    games_label(count, games, sizeof(games));
    if (st.sys == SYS_FAV)
        snprintf(sub, sizeof(sub), "%s", games);
    else
        snprintf(sub, sizeof(sub), "%s · %s", games, s->core_name);
    float sx = l + used + 12;
    if (r - sx > 60) {
        lm_text_fit(FONT_REGULAR, 0.5f, sub, sizeof(sub), r - sx);
        lm_text_draw(FONT_REGULAR, sx, BL_TOP + 25, 0.5f, C_MUTED, ALIGN_LEFT, sub);
    }
    lm_gfx_rect_hgrad(l, BL_TOP + 40, r - l, 1, RGBA(0xFF, 0xFF, 0xFF, 0x60), RGBA(0xFF, 0xFF, 0xFF, 0));

    float ly = BL_TOP + 48;
    if (count == 0) {
        char t1[160], t2[160];
        if (st.sys == SYS_FAV) {
            snprintf(t1, sizeof(t1), "%s", T(T_NO_FAVS));
            t2[0] = 0;
        } else if (s->core_id) {
            snprintf(t1, sizeof(t1), "%s", T(T_COPY_HERE));
            rom_dir(s, t2, sizeof(t2));
        } else {
            snprintf(t1, sizeof(t1), "%s", T(s->psp_group == PG_PS1 ? T_NO_GAMES_PS1 : T_NO_GAMES_ISO));
            t2[0] = 0;
        }
        lm_text_draw(FONT_BOLD, l, ly + 22, 0.7f, C_TEXT, ALIGN_LEFT, T(T_NO_GAMES_FOUND));
        lm_text_fit(FONT_REGULAR, 0.55f, t1, sizeof(t1), r - l);
        lm_text_draw(FONT_REGULAR, l, ly + 44, 0.55f, C_MUTED, ALIGN_LEFT, t1);
        lm_text_fit(FONT_BOLD, 0.55f, t2, sizeof(t2), r - l);
        lm_text_draw(FONT_BOLD, l, ly + 62, 0.55f, C_CYAN, ALIGN_LEFT, t2);
        lm_gfx_clip_reset();
        return;
    }

    /* rechts Cover und Angaben, wenn genug Platz ist */
    int side = r - l > 250;
    float cw = 100, lr = side ? r - cw - 10 : r;
    if (st.row >= count) st.row = count - 1;
    int top = st.row - BL_ROWS / 2;
    if (top > count - BL_ROWS) top = count - BL_ROWS;
    if (top < 0) top = 0;
    for (int i = 0; i < BL_ROWS && top + i < count; i++) {
        int idx = top + i, on = idx == st.row && !st.focus_recent;
        float y = ly + i * BL_ROW_H;
        lm_theme_row(l - 4, y, lr - l + 4, BL_ROW_H - 2, on);
        char name[200], path[FS_PATH_MAX];
        item_name(idx, name, sizeof(name));
        float tx = l + 6, maxw = lr - tx - 4;
        if (in_fav()) {
            const char *sid = item_sys(idx)->id;
            maxw -= lm_text_width(FONT_REGULAR, 0.45f, sid) + 8;
            lm_text_draw(FONT_REGULAR, lr - 4, y + 13, 0.45f, on ? RGBA(0x0B, 0x0F, 0x26, 0x99) : C_DIM, ALIGN_RIGHT, sid);
        } else {
            item_path(idx, path, sizeof(path));
            if (fav_find(path) >= 0) {
                draw_star(tx + 5, y + 8.5f, 5.0f, on ? RGB(0xC0, 0x7A, 0x10) : RGB(0xFF, 0xD0, 0x60));
                tx += 14;
                maxw -= 14;
            }
        }
        lm_text_fit(on ? FONT_BOLD : FONT_REGULAR, 0.58f, name, sizeof(name), maxw);
        lm_text_draw(on ? FONT_BOLD : FONT_REGULAR, tx, y + 13, 0.58f, on ? C_INK : C_TEXT, ALIGN_LEFT, name);
    }
    if (count > BL_ROWS) {   /* Bildlaufleiste */
        float th = BL_ROWS * BL_ROW_H - 2, bh = fmaxf(12, th * BL_ROWS / count);
        float by = ly + (th - bh) * top / (float)(count - BL_ROWS);
        lm_gfx_rect(lr + 3, ly, 2, th, RGBA(0xFF, 0xFF, 0xFF, 0x20));
        lm_gfx_rect(lr + 3, by, 2, bh, RGBA(0xFF, 0xFF, 0xFF, 0xA0));
    }

    if (side) {
        if (s_detail_row != st.row && ++s_detail_wait > 6) {   /* erst laden, wenn die Auswahl kurz stillsteht */
            lm_image_free(&s_cover);
            s_has_cover = load_item_art(st.row, &s_cover, &s_meta, &s_has_meta);
            s_detail_row = st.row;
            s_detail_wait = 0;
        }
        int fresh = s_detail_row == st.row;
        float cx = r - cw, cy = ly;
        lm_gfx_rect(cx, cy, cw, 84, RGBA(0, 0, 0, 0x40));
        if (fresh && s_has_cover)
            draw_fit(&s_cover, cx + 2, cy + 2, cw - 4, 80);
        else
            blade_logo(item_sys(st.row), cx + 10, cy + 42, cw - 20, 22, 0x60);
        char line[160], size[24];
        float y = cy + 98;
        const PspGame *g = item_psp(st.row);
        if (g) {
            snprintf(line, sizeof(line), "%s", g->disc_id[0] ? g->disc_id : pc_format_name(g->format));
        } else if (fresh && s_has_meta && (s_meta.year[0] || s_meta.genre[0])) {
            snprintf(line, sizeof(line), "%s%s%s", s_meta.year, s_meta.year[0] && s_meta.genre[0] ? " · " : "", s_meta.genre);
        } else {
            line[0] = 0;
        }
        lm_text_fit(FONT_REGULAR, 0.48f, line, sizeof(line), cw);
        lm_text_draw(FONT_REGULAR, cx, y, 0.48f, C_MUTED, ALIGN_LEFT, line);
        format_size(item_size(st.row), size, sizeof(size));
        if (g) {
            snprintf(line, sizeof(line), "%s · %s", pc_format_name(g->format), size);
        } else {
            int ns = fresh ? states_cached(item_sys(st.row), item_file(st.row)) : -1;
            char states[48];
            snprintf(states, sizeof(states), T(ns == 1 ? T_STATES_1 : T_STATES_N), ns);
            if (ns >= 0)
                snprintf(line, sizeof(line), "%s · %s", size, states);
            else
                snprintf(line, sizeof(line), "%s", size);
        }
        lm_text_fit(FONT_REGULAR, 0.45f, line, sizeof(line), cw);
        lm_text_draw(FONT_REGULAR, cx, y + 14, 0.45f, C_DIM, ALIGN_LEFT, line);
    }
    lm_gfx_clip_reset();
}

static void draw_blades(void)
{
    if (s_blade_sys != st.sys)
        blade_load();
    s_blade_anim += (st.sys - s_blade_anim) * 0.22f;
    if (fabsf(st.sys - s_blade_anim) < 0.002f)
        s_blade_anim = (float)st.sys;

    System *cur = &s_sys[st.sys];
    lm_theme_background(lerp_color(C_NAVY_TOP, cur->c1, 0.40f), C_NAVY_BOT);
    lm_theme_header("Lumora", NULL);

    /* Kanten zwischen den Zuständen der beiden benachbarten gewählten Blätter überblenden */
    int f0 = (int)floorf(s_blade_anim), f1 = f0 + 1 < NSYS ? f0 + 1 : f0;
    float t = s_blade_anim - f0, x0[NSYS], x1[NSYS], x[NSYS + 1];
    blade_edges(f0, x0);
    blade_edges(f1, x1);
    for (int i = 0; i < NSYS; i++)
        x[i] = x0[i] + (x1[i] - x0[i]) * t;
    x[NSYS] = SCR_W;

    for (int i = 0; i < NSYS; i++) {
        System *s = &s_sys[i];
        float bx = x[i], vis = x[i + 1] - bx;   /* sichtbare Breite */
        float h = BL_BOT - BL_TOP;
        /* Schatten auf das Blatt darunter, Fläche, Lichtkante */
        /* Nur den sichtbaren Streifen füllen: Bis zum rechten Rand gemalt lagen sonst bis zu
         * 15 Flächen übereinander, und der Grafikchip kam nicht mehr in einem Bildwechsel mit. */
        if (vis <= 0.0f)
            continue;
        if (i > 0)
            lm_gfx_rect_hgrad(bx - 6, BL_TOP, 6, h, RGBA(0, 0, 0, 0), RGBA(0, 0, 0, 0x70));
        lm_gfx_rect_vgrad(bx, BL_TOP, vis, h, s->c1, s->c2);
        lm_gfx_rect_vgrad(bx, BL_TOP, vis, 40, RGBA(0xFF, 0xFF, 0xFF, 0x22), RGBA(0xFF, 0xFF, 0xFF, 0));
        lm_gfx_rect(bx, BL_TOP, 1, h, RGBA(0xFF, 0xFF, 0xFF, i == st.sys ? 0xC0 : 0x50));
        lm_gfx_rect(bx, BL_TOP, vis, 1, RGBA(0xFF, 0xFF, 0xFF, 0x50));
        if (vis >= BL_SPINE - 2) {
            /* Logo am Rand; beim gewählten Blatt blasst es aus, je weiter es sich öffnet */
            float fade = i == st.sys ? fminf(1.0f, fmaxf(0.0f, (vis - 60) / 120)) : 0.0f;
            uint32_t a = (uint32_t)(0xE0 * (1.0f - fade * 0.65f));
            blade_spine(s, bx, a);
        }
        if (i == st.sys)
            blade_content(s, bx, vis);
    }

    draw_recent(207, 211);
    if (s_recent_count > 0 && !st.focus_recent) {   /* wie man in die Zeile kommt */
        char ring[96];
        snprintf(ring, sizeof(ring), "%s", T(T_RECENT_RING));
        lm_text_fit(FONT_REGULAR, 0.45f, ring, sizeof(ring), 300);
        lm_text_draw(FONT_REGULAR, SCR_W - 14, 207, 0.45f, C_DIM, ALIGN_RIGHT, ring);
    }

    static const ButtonGlyph g[] = { BTN_CROSS, BTN_TRIANGLE, BTN_SQUARE, BTN_CIRCLE };
    const char *const l[] = { T(T_PLAY), T(T_DETAILS), T(T_FAVORITE), T(T_QUIT) };
    char right[96];
    /* △ öffnet hier die Details – die Suche liegt auf SELECT und steht deshalb im Hinweis */
    snprintf(right, sizeof(right), "%s · %s · %s", T(T_SELECT_SEARCH), T(T_LR_SYSTEM), T(T_HINT_SETTINGS));
    if (st.focus_recent) {
        static const ButtonGlyph gr[] = { BTN_CROSS, BTN_CIRCLE };
        const char *const lr[] = { T(T_PLAY), T(T_BACK) };
        lm_theme_hints(2, gr, lr, right);
    } else if (item_count()) {
        lm_theme_hints(4, g, l, right);
    } else {
        lm_theme_hints(1, g + 3, l + 3, right);
    }
}

static void blade_input(uint32_t k)
{
    if (s_blade_sys != st.sys)
        blade_load();
    if (k & PSP_CTRL_START) { open_settings(); return; }
    if (k & PSP_CTRL_SELECT) { open_search(); return; }
    if (k & PSP_CTRL_LTRIGGER) { blade_select(st.sys - 1); return; }
    if (k & PSP_CTRL_RTRIGGER) { blade_select(st.sys + 1); return; }
    if (st.focus_recent) {   /* Zeile „Zuletzt gespielt“ */
        int n = s_recent_count < 4 ? s_recent_count : 4;
        if (k & PSP_CTRL_LEFT) st.recent_sel = st.recent_sel > 0 ? st.recent_sel - 1 : 0;
        if (k & PSP_CTRL_RIGHT) st.recent_sel = st.recent_sel < n - 1 ? st.recent_sel + 1 : n - 1;
        /* Ring: … letztes Spiel → Zuletzt gespielt → erstes Spiel … */
        int count = item_count();
        if (k & PSP_CTRL_UP) { st.focus_recent = 0; st.row = count ? count - 1 : 0; }
        if (k & PSP_CTRL_DOWN) { st.focus_recent = 0; st.row = 0; }
        if (k & PSP_CTRL_CIRCLE) st.focus_recent = 0;
        if ((k & PSP_CTRL_CROSS) && n > 0)
            launch_recent(&s_recent[st.recent_sel]);
        return;
    }
    if (k & PSP_CTRL_CIRCLE) { g_quit = 1; return; }
    /* Über dem ersten und unter dem letzten Spiel liegt die Zeile „Zuletzt gespielt“ – so ist sie
     * auch bei langen Listen mit einem Druck erreichbar (die Liste beginnt beim ersten Spiel) */
    int count = item_count();
    if (s_recent_count > 0 && (((k & PSP_CTRL_DOWN) && (count == 0 || st.row == count - 1)) ||
                               ((k & PSP_CTRL_UP) && st.row == 0))) {
        st.focus_recent = 1;
        st.recent_sel = 0;
        return;
    }
    /* Rest wie in der Spieleliste; ←/→ blättern seitenweise */
    uint32_t m = k & (PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_SQUARE | PSP_CTRL_TRIANGLE | PSP_CTRL_CROSS);
    if (k & PSP_CTRL_LEFT) m |= PSP_CTRL_LTRIGGER;
    if (k & PSP_CTRL_RIGHT) m |= PSP_CTRL_RTRIGGER;
    if (m)
        list_input(m);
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
    if (s_search_mode)
        lm_theme_header(T(T_SEARCH), s->name);
    else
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
    if (k & (PSP_CTRL_CIRCLE | PSP_CTRL_TRIANGLE)) { st.screen = list_screen(); return; }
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
            st.screen = list_screen();
        } else {
            build_fav_items();
        }
        return;
    }
    if (k & PSP_CTRL_CROSS) {
        st.screen = list_screen();   /* nach dem Spiel wieder in der Liste */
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
    char right[96];
    snprintf(right, sizeof(right), "%s · %s", T(T_SELECT_SEARCH), T(T_LR_CATEGORY));
    if (s_view_count)
        lm_theme_hints(3, gl, l, right);
    else
        lm_theme_hints(1, gl + 2, l + 2, right);
}

static void psp_input(uint32_t k)
{
    if (k & PSP_CTRL_CIRCLE) { st.screen = SCR_HOME; return; }
    if (k & PSP_CTRL_SELECT) { open_search(); return; }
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

/* ---------------------------------------------------------------- Suche über alle Systeme
 * Beim Start entsteht ein Verzeichnis aller Spiele (ROM-Dateinamen und Titel der PSP-/PS1-Inhalte).
 * Gesucht wird ohne Groß-/Kleinschreibung, Akzente und Satzzeichen; jedes eingegebene Wort muss
 * vorkommen. Treffer am Namensanfang zuerst, dann Treffer an Wortanfängen, dann der Rest. */

typedef struct { uint8_t sys; int16_t psp; uint32_t name, norm; unsigned long size; const char *text; } SearchEntry;
static SearchEntry *s_idx;
static int s_idx_count, s_idx_cap;
static char *s_arena;
static size_t s_arena_len, s_arena_cap;
static int *s_match, s_match_cap;
static uint8_t *s_rank;

static void index_clear(void)
{
    s_idx_count = 0;
    s_arena_len = 0;
}

static uint32_t arena_add(const char *str)
{
    size_t len = strlen(str) + 1;
    if (s_arena_len + len > s_arena_cap) {
        size_t cap = s_arena_cap ? s_arena_cap * 2 : 64 * 1024;
        while (cap < s_arena_len + len)
            cap *= 2;
        char *a = realloc(s_arena, cap);
        if (!a)
            return UINT32_MAX;
        s_arena = a;
        s_arena_cap = cap;
    }
    memcpy(s_arena + s_arena_len, str, len);
    uint32_t off = (uint32_t)s_arena_len;
    s_arena_len += len;
    return off;
}

/* Für den Vergleich: Kleinbuchstaben, Akzente weg (é → e), Apostrophe weg, alles andere wird zu
 * einem Leerzeichen. Das Ergebnis beginnt mit einem Leerzeichen, damit " wort" Wortanfänge findet. */
static void search_norm(const char *in, char *out, size_t cap)
{
    /* U+00C0 … U+00FF (UTF-8 C3 80 … C3 BF) */
    static const char fold[] = "aaaaaaaceeeeiiiidnooooo ouuuuyts" "aaaaaaaceeeeiiiidnooooo ouuuuyty";
    size_t n = 0;
    int sep = 1;
    if (cap < 2) {
        if (cap)
            out[0] = 0;
        return;
    }
    out[n++] = ' ';
    for (const unsigned char *p = (const unsigned char *)in; *p && n < cap - 1; p++) {
        unsigned char c = *p;
        char o;
        if (c >= 'A' && c <= 'Z')
            o = (char)(c + 32);
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            o = (char)c;
        else if (c == '\'')
            continue;
        else if (c == 0xE2 && p[1] == 0x80 && p[2] == 0x99) {   /* ’ */
            p += 2;
            continue;
        } else if (c == 0xC3 && p[1] >= 0x80 && p[1] <= 0xBF)
            o = fold[*++p - 0x80];
        else if (c >= 0x80)
            o = (char)c;   /* andere Schriften bleiben unverändert */
        else
            o = ' ';
        if (o == ' ') {
            if (!sep)
                out[n++] = ' ';
            sep = 1;
            continue;
        }
        out[n++] = o;
        sep = 0;
    }
    if (n > 1 && out[n - 1] == ' ')
        n--;
    out[n] = 0;
}

static void index_add(int sys, int psp, const char *name, const char *display, unsigned long size)
{
    if (sys < 0)
        return;
    if (s_idx_count == s_idx_cap) {
        int cap = s_idx_cap ? s_idx_cap * 2 : 1024;
        SearchEntry *e = realloc(s_idx, (size_t)cap * sizeof(SearchEntry));
        if (!e)
            return;
        s_idx = e;
        s_idx_cap = cap;
    }
    char norm[256];
    search_norm(display, norm, sizeof(norm));
    uint32_t a = arena_add(name), b = arena_add(norm);
    if (a == UINT32_MAX || b == UINT32_MAX)
        return;
    s_idx[s_idx_count++] = (SearchEntry){ (uint8_t)sys, (int16_t)psp, a, b, size, NULL };
}

/* ROMs eines Systems in s_roms, in der Reihenfolge des Ordners (beim Start sortiert gelesen) */
static int roms_from_index(int sys)
{
    int n = 0;
    for (int i = 0; i < s_idx_count && n < MAX_ROMS; i++) {
        if (s_idx[i].sys != sys || s_idx[i].psp >= 0)
            continue;
        snprintf(s_roms[n].name, sizeof(s_roms[n].name), "%.255s", s_arena + s_idx[i].name);
        s_roms[n].size = s_idx[i].size;
        s_roms[n].tag = 0;
        n++;
    }
    return n;
}

/* Eintrag einer ROM im Suchverzeichnis: Index, -1 = Datei liegt im ROM-Ordner, ist aber nicht
 * verzeichnet (fehlt), -2 = Pfad außerhalb des ROM-Ordners oder Verzeichnis leer (selbst prüfen) */
static int index_find_rom(int sys, const char *path, unsigned long *size)
{
    char dir[FS_PATH_MAX];
    rom_dir(&s_sys[sys], dir, sizeof(dir));
    size_t dl = strlen(dir);
    if (!s_idx_count || strncasecmp(path, dir, dl) != 0 || path[dl] != '/' || strchr(path + dl + 1, '/'))
        return -2;
    const char *file = path + dl + 1;
    for (int i = 0; i < s_idx_count; i++)
        if (s_idx[i].sys == sys && s_idx[i].psp < 0 && strcmp(s_arena + s_idx[i].name, file) == 0) {
            *size = s_idx[i].size;
            return i;
        }
    return -1;
}

static int cmp_match(const void *pa, const void *pb)
{
    int a = *(const int *)pa, b = *(const int *)pb;
    if (s_rank[a] != s_rank[b])
        return s_rank[a] - s_rank[b];
    int c = strcasecmp(s_arena + s_idx[a].name, s_arena + s_idx[b].name);
    return c ? c : s_idx[a].sys - s_idx[b].sys;
}

/* Texte zur Suche (Titel, Genre, Entwickler, Beschreibung): Lumora Sync schreibt sie zusätzlich in
 * LUMORA/META/search.txt, eine Zeile je Spiel: "SYSTEM<Tab>Dateiname ohne Endung<Tab>Text". Die einzelnen
 * Infodateien beim Start zu öffnen, dauerte auf dem Memory Stick Minuten. Geladen wird erst beim
 * ersten Öffnen der Suche; der Text wird im Lesepuffer selbst normalisiert (kein zweiter Speicher). */
static char *s_texts;
static int s_texts_loaded;

static uint32_t stem_hash(int sys, const char *s, size_t len)
{
    uint32_t h = 2166136261u ^ (uint32_t)sys;
    for (size_t i = 0; i < len; i++)
        h = (h ^ (unsigned char)s[i]) * 16777619u;
    return h;
}

static void load_search_texts(void)
{
    if (s_texts_loaded)
        return;
    s_texts_loaded = 1;
    uint32_t t0 = sceKernelGetSystemTimeLow();
    size_t n = 0;
    char *buf = lm_fs_read_all(LUMORA_ROOT "/META/search.txt", &n);
    if (!buf)
        return;
    /* Hashtabelle über System + Dateiname ohne Endung */
    int cap = 1;
    while (cap < s_idx_count * 2)
        cap <<= 1;
    int *tab = malloc((size_t)cap * sizeof(int));
    if (!tab) {
        free(buf);
        return;
    }
    for (int i = 0; i < cap; i++)
        tab[i] = -1;
    for (int i = 0; i < s_idx_count; i++) {
        if (s_idx[i].psp >= 0)
            continue;
        const char *nm = s_arena + s_idx[i].name, *dot = strrchr(nm, '.');
        size_t len = dot ? (size_t)(dot - nm) : strlen(nm);
        uint32_t h = stem_hash(s_idx[i].sys, nm, len) & (uint32_t)(cap - 1);
        while (tab[h] >= 0)
            h = (h + 1) & (uint32_t)(cap - 1);
        tab[h] = i;
    }
    int found = 0;
    char *line = buf, *end = buf + n;
    while (line < end) {
        char *nl = memchr(line, '\n', (size_t)(end - line));
        char *le = nl ? nl : end;
        char *t1 = memchr(line, '\t', (size_t)(le - line));
        char *t2 = t1 ? memchr(t1 + 1, '\t', (size_t)(le - t1 - 1)) : NULL;
        if (t2) {
            *t1 = 0;
            int sys = sys_index(line);
            const char *stem = t1 + 1;
            size_t sl = (size_t)(t2 - stem);
            if (sys >= 0) {
                uint32_t h = stem_hash(sys, stem, sl) & (uint32_t)(cap - 1);
                for (; tab[h] >= 0; h = (h + 1) & (uint32_t)(cap - 1)) {
                    SearchEntry *e = &s_idx[tab[h]];
                    const char *nm = s_arena + e->name;
                    if (e->sys == sys && strncmp(nm, stem, sl) == 0 && (nm[sl] == '.' || !nm[sl])) {
                        /* in place: die Ausgabe beginnt auf dem Tabulator und überholt das Lesen nie */
                        *le = 0;
                        search_norm(t2 + 1, t2, (size_t)(le - t2) + 1);
                        e->text = t2;
                        found++;
                        break;
                    }
                }
            }
        }
        line = le + 1;
    }
    free(tab);
    if (found) {
        s_texts = buf;
    } else {
        free(buf);
    }
    lm_fs_log("[Lumora] Suchtexte: %d Spiele mit Beschreibung (%u KB, %.0f ms)\n", found, (unsigned)(n / 1024),
              (sceKernelGetSystemTimeLow() - t0) / 1000.0f);
}

static void run_search(void)
{
    s_hit_count = s_hit_total = 0;
    load_search_texts();
    char q[96];
    search_norm(s_query, q, sizeof(q));
    if (!q[1] || !s_idx_count)
        return;
    if (s_match_cap < s_idx_count) {
        free(s_match);
        free(s_rank);
        s_match = malloc((size_t)s_idx_count * sizeof(int));
        s_rank = malloc((size_t)s_idx_count);
        s_match_cap = s_match && s_rank ? s_idx_count : 0;
        if (!s_match_cap)
            return;
    }
    /* Wörter der Anfrage, jeweils mit führendem Leerzeichen (für den Wortanfang) */
    char words[8][QUERY_MAX + 2];
    int nw = 0;
    for (char *p = q; *p && nw < 8;) {
        char *e = strchr(p + 1, ' ');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len > 1 && len < sizeof(words[0])) {
            memcpy(words[nw], p, len);
            words[nw++][len] = 0;
        }
        p += len;
    }
    size_t qlen = strlen(q);
    int nm = 0;
    for (int i = 0; i < s_idx_count; i++) {
        const char *norm = s_arena + s_idx[i].norm, *text = s_idx[i].text;
        int ok = 1, all_starts = 1, in_text = 0;
        for (int w = 0; w < nw && ok; w++) {
            if (strstr(norm, words[w]))
                continue;
            all_starts = 0;
            if (strstr(norm, words[w] + 1))
                continue;
            /* nicht im Namen: in Titel, Genre, Entwickler oder Beschreibung (nur am Wortanfang,
             * sonst findet "art" jedes "Start") */
            ok = text && strstr(text, words[w]);
            in_text = 1;
        }
        if (!ok)
            continue;
        s_rank[i] = in_text ? 3 : strncmp(norm, q, qlen) == 0 ? 0 : all_starts ? 1 : 2;
        s_match[nm++] = i;
    }
    qsort(s_match, (size_t)nm, sizeof(int), cmp_match);
    s_hit_total = nm;
    for (int m = 0; m < nm && s_hit_count < MAX_HITS; m++) {
        const SearchEntry *e = &s_idx[s_match[m]];
        FavItem *it = &s_hits[s_hit_count++];
        it->sys = e->sys;
        it->psp = e->psp;
        it->size = e->size;
        if (e->psp >= 0) {
            snprintf(it->path, sizeof(it->path), "%s", s_psp[e->psp].path);
            snprintf(it->name, sizeof(it->name), "%s", s_psp[e->psp].title);
        } else {
            char dir[FS_PATH_MAX];
            rom_dir(&s_sys[e->sys], dir, sizeof(dir));
            snprintf(it->path, sizeof(it->path), "%s/%s", dir, s_arena + e->name);
            lm_fs_stem(s_arena + e->name, it->name, sizeof(it->name));
        }
    }
}

/* Bildschirmtastatur: fünf Zeilen à zehn Spalten; Sondertasten sind breiter. */
enum { KEY_SPACE = 1, KEY_DEL, KEY_CLEAR, KEY_OK };
typedef struct { char ch; uint8_t row, col, span; } Key;
static Key s_keys[48];
static int s_key_count, s_kb_row, s_kb_col, s_blink;

#define KB_X 12.0f
#define KB_Y 64.0f
#define KB_CW 26.0f
#define KB_CH 24.0f

static void kb_init(void)
{
    static const char *rows[] = { "ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ0123", "456789" };
    s_key_count = 0;
    for (int r = 0; r < 4; r++)
        for (int c = 0; rows[r][c]; c++)
            s_keys[s_key_count++] = (Key){ rows[r][c], (uint8_t)r, (uint8_t)c, 1 };
    s_keys[s_key_count++] = (Key){ KEY_SPACE, 3, 6, 2 };
    s_keys[s_key_count++] = (Key){ KEY_DEL, 3, 8, 2 };
    s_keys[s_key_count++] = (Key){ KEY_CLEAR, 4, 0, 4 };
    s_keys[s_key_count++] = (Key){ KEY_OK, 4, 4, 6 };
}

static const Key *key_at(int row, int col)
{
    for (int i = 0; i < s_key_count; i++)
        if (s_keys[i].row == row && col >= s_keys[i].col && col < s_keys[i].col + s_keys[i].span)
            return &s_keys[i];
    return NULL;
}

static void open_search(void)
{
    if (!s_key_count)
        kb_init();
    s_search_mode = 1;
    st.screen = SCR_SEARCH;
    st.row = 0;
    s_detail_row = -1;
    run_search();
}

static void search_show_results(void)
{
    lm_fs_log("[Lumora] Suche \"%s\": %d Treffer (Verzeichnis: %d Spiele)\n", s_query, s_hit_total, s_idx_count);
    if (s_hit_count == 0) {
        toast(T(s_query[0] ? T_SEARCH_NONE : T_SEARCH_PROMPT));
        return;
    }
    st.row = 0;
    s_detail_row = -1;
    st.screen = SCR_LIST;
}

static void search_type(int ch)
{
    size_t len = strlen(s_query);
    if (ch == KEY_DEL) {
        if (len)
            s_query[len - 1] = 0;
    } else if (ch == KEY_CLEAR) {
        s_query[0] = 0;
    } else if (ch == KEY_SPACE) {
        if (len && s_query[len - 1] != ' ' && len < QUERY_MAX)
            strcat(s_query, " ");
    } else if (len < QUERY_MAX) {
        s_query[len] = (char)ch;
        s_query[len + 1] = 0;
    }
    s_blink = 0;
    run_search();
}

static void search_input(uint32_t k)
{
    if (k & PSP_CTRL_CIRCLE) {
        s_search_mode = 0;
        st.screen = SCR_HOME;
        return;
    }
    if (k & PSP_CTRL_START) { search_show_results(); return; }
    if (k & PSP_CTRL_SELECT) search_type(KEY_CLEAR);
    if (k & PSP_CTRL_SQUARE) search_type(KEY_DEL);
    if (k & PSP_CTRL_TRIANGLE) search_type(KEY_SPACE);
    const Key *cur = key_at(s_kb_row, s_kb_col);
    if (!cur) {
        s_kb_row = s_kb_col = 0;
        cur = key_at(0, 0);
    }
    if (k & PSP_CTRL_LEFT) {
        int c = cur->col - 1;
        if (c < 0) {   /* ans Ende der Zeile */
            c = 9;
            while (c > 0 && !key_at(s_kb_row, c))
                c--;
        }
        s_kb_col = key_at(s_kb_row, c)->col;
    }
    if (k & PSP_CTRL_RIGHT) {
        int c = cur->col + cur->span;
        s_kb_col = key_at(s_kb_row, c) ? c : 0;
    }
    if (k & (PSP_CTRL_UP | PSP_CTRL_DOWN)) {
        int col = s_kb_col;
        s_kb_row = (s_kb_row + ((k & PSP_CTRL_UP) ? 4 : 1)) % 5;
        while (col > 0 && !key_at(s_kb_row, col))   /* kürzere Zeile */
            col--;
        s_kb_col = col;
    }
    if (k & PSP_CTRL_CROSS) {
        cur = key_at(s_kb_row, s_kb_col);
        if (cur->ch == KEY_OK)
            search_show_results();
        else
            search_type(cur->ch);
    }
}

static void draw_search(void)
{
    lm_theme_background(C_NAVY_TOP, C_NAVY_BOT);
    char sub[64];
    snprintf(sub, sizeof(sub), "· %s", T(T_SYS_FAV_SUB));
    lm_theme_header(T(T_SEARCH), sub);

    /* Suchfeld */
    lm_gfx_rect(12, 30, 456, 26, RGBA(0, 0, 0, 0x78));
    lm_gfx_rect_hgrad(12, 55, 456, 1, C_CYAN, C_PINK);
    float x = 22;
    if (s_query[0]) {
        x = lm_text_draw(FONT_BOLD, 22, 49, 0.72f, C_TEXT, ALIGN_LEFT, s_query) + 2;
        char hits[32];
        games_label(s_hit_total, hits, sizeof(hits));
        lm_text_draw(FONT_REGULAR, 460, 48, 0.55f, s_hit_total ? C_CYAN : C_PINK, ALIGN_RIGHT, s_hit_total ? hits : T(T_SEARCH_NONE));
    } else {
        lm_text_draw(FONT_REGULAR, 30, 48, 0.58f, C_DIM, ALIGN_LEFT, T(T_SEARCH_PROMPT));
    }
    if ((s_blink++ / 30) % 2 == 0)
        lm_gfx_rect(x, 35, 2, 16, C_CYAN);

    /* Tastatur */
    for (int i = 0; i < s_key_count; i++) {
        const Key *key = &s_keys[i];
        int on = key->row == s_kb_row && s_kb_col >= key->col && s_kb_col < key->col + key->span;
        float kx = KB_X + key->col * KB_CW, ky = KB_Y + key->row * KB_CH;
        float kw = key->span * KB_CW - 3, kh = KB_CH - 3;
        if (on) {
            lm_gfx_rect(kx, ky, kw, kh, RGBA(0xFF, 0xFF, 0xFF, 0xF2));
            lm_gfx_rect_hgrad(kx, ky + kh - 2, kw, 2, C_CYAN, C_PINK);
        } else {
            lm_gfx_rect(kx, ky, kw, kh, key->ch == KEY_OK ? RGBA(0x38, 0xE1, 0xFF, 0x30) : RGBA(0xFF, 0xFF, 0xFF, 0x14));
        }
        char label[48];
        float size = 0.62f;
        FontKind f = FONT_BOLD;
        if (key->ch >= ' ' + 1 && key->ch < 127) {
            label[0] = key->ch;
            label[1] = 0;
        } else {
            static const TextId ids[] = { 0, T_KEY_SPACE, T_KEY_DEL, T_KEY_CLEAR, T_KEY_OK };
            snprintf(label, sizeof(label), "%s", T(ids[(int)key->ch]));
            size = 0.48f;
            f = key->ch == KEY_OK ? FONT_BOLD : FONT_REGULAR;
            lm_text_fit(f, size, label, sizeof(label), kw - 6);
        }
        lm_text_draw(f, kx + kw / 2, ky + kh / 2 + 5, size, on ? C_INK : C_TEXT, ALIGN_CENTER, label);
    }

    /* Treffer als Vorschau */
    const float rx = 290, rw = 178;
    lm_text_draw(FONT_BOLD, rx, KB_Y + 8, 0.45f, C_DIM, ALIGN_LEFT, T(T_SEARCH_HITS));
    int shown = s_hit_count < 6 ? s_hit_count : 6;
    for (int i = 0; i < shown; i++) {
        float y = KB_Y + 14 + i * 17;
        const FavItem *it = &s_hits[i];
        const System *hs = &s_sys[it->sys];
        lm_gfx_rect(rx, y + 2, 3, 13, hs->c1);
        float sw = lm_text_width(FONT_REGULAR, 0.42f, hs->id);
        lm_text_draw(FONT_REGULAR, rx + rw, y + 13, 0.42f, C_DIM, ALIGN_RIGHT, hs->id);
        char name[160];
        snprintf(name, sizeof(name), "%s", it->name);
        lm_text_fit(FONT_REGULAR, 0.5f, name, sizeof(name), rw - sw - 14);
        lm_text_draw(FONT_REGULAR, rx + 8, y + 13, 0.5f, C_TEXT, ALIGN_LEFT, name);
    }
    if (s_hit_total > shown) {
        char more[48];
        snprintf(more, sizeof(more), T(T_SEARCH_MORE), s_hit_total - shown);
        lm_text_draw(FONT_REGULAR, rx + 8, KB_Y + 14 + shown * 17 + 13, 0.48f, C_CYAN, ALIGN_LEFT, more);
    } else if (!s_hit_count) {
        char tip[160];
        snprintf(tip, sizeof(tip), "%s", T(s_query[0] ? T_SEARCH_NONE : T_SEARCH_TIP));
        lm_text_fit(FONT_REGULAR, 0.48f, tip, sizeof(tip), rw);
        lm_text_draw(FONT_REGULAR, rx, KB_Y + 27, 0.48f, C_MUTED, ALIGN_LEFT, tip);
    }

    static const ButtonGlyph gl[] = { BTN_CROSS, BTN_SQUARE, BTN_CIRCLE };
    const char *const l[] = { T(T_KEY_TYPE), T(T_KEY_DEL), T(T_BACK) };
    lm_theme_hints(3, gl, l, T(T_HINT_RESULTS));
}

/* ---------------------------------------------------------------- Einstellungen */

enum { SET_LANG, SET_VIEW, SET_SOUND, SET_AUTOSTART, SET_COUNT };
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
    } else if (s_set_sel == SET_VIEW) {
        s_blades = !s_blades;
        lm_setting_put("ui", s_blades ? "blades" : "classic");
        s_blade_sys = -1;
        s_psp_list = 0;
        s_blade_anim = (float)st.sys;
        lm_fs_log("[Lumora] Ansicht: %s\n", s_blades ? "Blades" : "klassisch");
    } else if (s_set_sel == SET_SOUND) {
        s_sounds = !s_sounds;
        lm_setting_put("sounds", s_sounds ? "on" : "off");
        if (s_sounds)   /* zum Probehören */
            lm_sfx_play(dir > 0 ? SFX_SWOOSH_LEFT : SFX_SWOOSH_RIGHT);
        lm_fs_log("[Lumora] Klänge: %s\n", s_sounds ? "an" : "aus");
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
        const char *label = i == SET_LANG ? T(T_LANGUAGE) : i == SET_VIEW ? T(T_UI_VIEW)
                           : i == SET_SOUND ? T(T_UI_SOUND) : T(T_AUTOSTART);
        lm_text_draw(on ? FONT_BOLD : FONT_REGULAR, 26, y + 17, 0.66f, on ? C_INK : C_TEXT, ALIGN_LEFT, label);
        if (i == SET_LANG) {
            if (lm_lang_setting() == LANG_AUTO)
                snprintf(val, sizeof(val), "< %s (%s) >", T(T_LANG_SYSTEM), lm_lang_name(lm_lang_system()));
            else
                snprintf(val, sizeof(val), "< %s >", lm_lang_name((Lang)lm_lang_setting()));
        } else if (i == SET_VIEW) {
            snprintf(val, sizeof(val), "< %s >", T(s_blades ? T_UI_BLADES : T_UI_CLASSIC));
        } else if (i == SET_SOUND) {
            snprintf(val, sizeof(val), "< %s >", T(s_sounds ? T_ON : T_OFF));
        } else {
            snprintf(val, sizeof(val), "< %s >", T(s_autostart_on ? T_ON : T_OFF));
        }
        lm_text_draw(FONT_REGULAR, 456, y + 17, 0.6f, on ? C_INK : (i == SET_AUTOSTART && !s_autostart_ok ? C_DIM : C_MUTED), ALIGN_RIGHT, val);
    }

    /* Erklärung zur gewählten Zeile */
    char line[160];
    float y = 40 + SET_COUNT * 28 + 18;
    if (s_set_sel == SET_SOUND) {
        snprintf(line, sizeof(line), "%s", T(T_UI_SOUND_D));
        lm_text_fit(FONT_REGULAR, 0.55f, line, sizeof(line), 448);
        lm_text_draw(FONT_REGULAR, 24, y, 0.55f, C_MUTED, ALIGN_LEFT, line);
    } else if (s_set_sel == SET_VIEW) {
        TextId ids[2] = { T_UI_VIEW_D1, T_UI_VIEW_D2 };
        for (int i = 0; i < 2; i++) {
            snprintf(line, sizeof(line), "%s", T(ids[i]));
            lm_text_fit(FONT_REGULAR, 0.55f, line, sizeof(line), 448);
            lm_text_draw(FONT_REGULAR, 24, y + i * 17, 0.55f, C_MUTED, ALIGN_LEFT, line);
        }
    } else if (s_set_sel == SET_AUTOSTART) {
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
    {
        char v[16];
        s_blades = lm_setting_get("ui", v, sizeof(v)) && strcmp(v, "blades") == 0;
        s_sounds = !(lm_setting_get("sounds", v, sizeof(v)) && strcmp(v, "off") == 0);
    }
    lm_input_init();
    lm_sfx_init();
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
    if (s_search_mode) {   /* zurück aus einem Spiel, das über die Suche gestartet wurde */
        int row = st.row;
        Screen scr = st.screen;
        open_search();
        if (scr == SCR_LIST && s_hit_count > 0) {
            st.screen = SCR_LIST;
            st.row = row < s_hit_count ? row : 0;
        }
    } else if (s_blades) {
        /* Blades: zurück auf das Blatt des zuletzt gespielten Systems */
        st.screen = SCR_HOME;
        s_blade_row[st.sys] = st.row;
        blade_load();
        s_blade_anim = (float)st.sys;
    } else if (st.screen == SCR_LIST) {
        int row = st.row;
        open_system();
        st.row = row < item_count() ? row : 0;
    } else if (st.screen == SCR_SETTINGS) {
        st.screen = SCR_HOME;
    }
    lm_fs_log("[Lumora] %d PSP-Inhalte, %d Favoriten, Suchverzeichnis %d Spiele (%u KB)\n", s_psp_count, s_fav_item_count,
              s_idx_count, (unsigned)((s_arena_len + (size_t)s_idx_count * sizeof(SearchEntry)) >> 10));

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
        int search = txt && n >= 6 && memcmp(txt, "search", 6) == 0;
        static const InputStep cross_script[] = { { 60, 61, PSP_CTRL_CROSS } };
        /* Variante "blades": Blade-Ansicht (nur für diesen Lauf), Blätter wechseln, Liste, Details */
        int blades = txt && n >= 6 && memcmp(txt, "blades", 6) == 0;
        /* Varianten "shots" und "shots2": feste Abläufe für die Screenshots der Projektseite
         * (tools/site/README). Zwischen den Schritten bleibt jede Ansicht einige Sekunden stehen. */
        int shots2 = txt && n >= 6 && memcmp(txt, "shots2", 6) == 0;
        int shots = !shots2 && txt && n >= 5 && memcmp(txt, "shots", 5) == 0;
        /* "shots <WORT>": das Wort wird über die Bildschirmtastatur getippt (Standard RENN) */
        static InputStep shots_script[96];
        int shots_n = 0;
        if (shots) {
            static const InputStep head[] = {
                { 240, 241, PSP_CTRL_CROSS }, { 300, 301, PSP_CTRL_DOWN },      /* Liste: 2. Spiel */
                { 540, 541, PSP_CTRL_TRIANGLE },                                /* Details */
                { 800, 801, PSP_CTRL_CIRCLE }, { 840, 841, PSP_CTRL_CIRCLE },
                { 900, 901, PSP_CTRL_LEFT }, { 930, 931, PSP_CTRL_LEFT },       /* → PSP */
                { 1000, 1001, PSP_CTRL_CROSS },                                 /* PSP-Spiele */
                { 1260, 1261, PSP_CTRL_CIRCLE },
                { 1320, 1321, PSP_CTRL_SELECT },                                /* Suche */
            };
            static const char *rows[] = { "ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ0123", "456789" };
            for (unsigned i = 0; i < sizeof(head) / sizeof(head[0]); i++)
                shots_script[shots_n++] = head[i];
            char word[16] = "RENN";
            if (n > 6 && txt[5] == ' ') {
                size_t w = 0;
                for (size_t i = 6; i < n && w < sizeof(word) - 1 && txt[i] > ' '; i++)
                    word[w++] = (char)toupper((unsigned char)txt[i]);
                word[w] = 0;
            }
            uint32_t f = 1380;
            int r = 0, c = 0;
            for (const char *p = word; *p && shots_n < 90; p++) {
                int tr = -1, tc = -1;
                for (int y = 0; y < 4 && tr < 0; y++) {
                    const char *q = strchr(rows[y], *p);
                    if (q) { tr = y; tc = (int)(q - rows[y]); }
                }
                if (tr < 0)
                    continue;
                while ((r != tr || c != tc) && shots_n < 90) {
                    uint32_t b = r < tr ? PSP_CTRL_DOWN : r > tr ? PSP_CTRL_UP : c < tc ? PSP_CTRL_RIGHT : PSP_CTRL_LEFT;
                    if (b == PSP_CTRL_DOWN) r++; else if (b == PSP_CTRL_UP) r--; else if (b == PSP_CTRL_RIGHT) c++; else c--;
                    shots_script[shots_n++] = (InputStep){ f, f + 1, b };
                    f += 10;
                }
                shots_script[shots_n++] = (InputStep){ f, f + 1, PSP_CTRL_CROSS };
                f += 20;
            }
            if (f < 1800) f = 1800;                                            /* Tastatur stehen lassen */
            shots_script[shots_n++] = (InputStep){ f + 60, f + 61, PSP_CTRL_START };   /* Ergebnisse */
            lm_fs_log("[Lumora] Aufnahme: Suche \"%s\", Tastatur bis Bild %u, Ergebnisse ab %u\n", word, f, f + 60);
        }
        static const InputStep shots2_script[] = {
            { 300, 301, PSP_CTRL_UP },                                          /* Zuletzt gespielt */
            { 330, 331, PSP_CTRL_RIGHT },
            { 540, 541, PSP_CTRL_CIRCLE },
            { 600, 601, PSP_CTRL_RTRIGGER }, { 640, 641, PSP_CTRL_RTRIGGER },  /* GBA → GB → NES */
            { 680, 681, PSP_CTRL_RTRIGGER },                                    /* → SNES */
            { 960, 961, PSP_CTRL_START },                                       /* Einstellungen */
            { 990, 991, PSP_CTRL_DOWN }, { 1005, 1006, PSP_CTRL_DOWN },         /* → Klänge */
            { 1100, 1101, PSP_CTRL_CIRCLE },                                    /* zurück zu den Blades */
            { 1160, 1161, PSP_CTRL_SELECT },                                    /* Suche aus den Blades */
            { 1300, 1301, PSP_CTRL_CIRCLE },                                    /* zurück */
        };
        static const InputStep blades_script[] = {
            { 120, 121, PSP_CTRL_RTRIGGER },                           /* GBA → GB */
            { 240, 241, PSP_CTRL_UP },                                 /* über dem ersten Spiel: */
            { 280, 281, PSP_CTRL_RIGHT },                              /* → Zuletzt gespielt */
            { 480, 481, PSP_CTRL_CIRCLE },                             /* zurück zur Liste */
            { 570, 571, PSP_CTRL_LTRIGGER }, { 585, 586, PSP_CTRL_LTRIGGER },
            { 600, 601, PSP_CTRL_LTRIGGER },                           /* → PSP */
            { 720, 721, PSP_CTRL_LTRIGGER },                           /* → Favoriten */
            { 840, 841, PSP_CTRL_RTRIGGER }, { 850, 851, PSP_CTRL_RTRIGGER }, { 860, 861, PSP_CTRL_RTRIGGER },
            { 870, 871, PSP_CTRL_RTRIGGER }, { 880, 881, PSP_CTRL_RTRIGGER }, { 890, 891, PSP_CTRL_RTRIGGER },
            { 900, 901, PSP_CTRL_RTRIGGER }, { 910, 911, PSP_CTRL_RTRIGGER }, { 920, 921, PSP_CTRL_RTRIGGER },
            { 930, 931, PSP_CTRL_RTRIGGER }, { 940, 941, PSP_CTRL_RTRIGGER }, { 950, 951, PSP_CTRL_RTRIGGER },
            { 960, 961, PSP_CTRL_RTRIGGER },                           /* bis zum letzten Blatt */
            { 1080, 1081, PSP_CTRL_START },                            /* Einstellungen */
            { 1140, 1141, PSP_CTRL_DOWN },                             /* Ansicht */
            { 1340, 1341, PSP_CTRL_RIGHT },                            /* → klassisch */
            { 1400, 1401, PSP_CTRL_DOWN }, { 1460, 1461, PSP_CTRL_RIGHT }, /* Klänge aus */
            { 1740, 1741, PSP_CTRL_CIRCLE },
        };
        /* Variante "search": Suche öffnen, „TEST“ tippen, □ löscht ein Zeichen, wieder ergänzen,
         * Ergebnisse, zweiter Treffer, Details, zurück bis zur Tastatur */
        static const InputStep search_script[] = {
            { 40, 41, PSP_CTRL_SELECT },                               /* Suche */
            { 80, 81, PSP_CTRL_DOWN }, { 95, 96, PSP_CTRL_LEFT },      /* → T */
            { 110, 111, PSP_CTRL_CROSS },
            { 125, 126, PSP_CTRL_UP },                                 /* → J */
            { 140, 141, PSP_CTRL_LEFT }, { 150, 151, PSP_CTRL_LEFT }, { 160, 161, PSP_CTRL_LEFT },
            { 170, 171, PSP_CTRL_LEFT }, { 180, 181, PSP_CTRL_LEFT },  /* → E */
            { 195, 196, PSP_CTRL_CROSS },
            { 210, 211, PSP_CTRL_DOWN },                               /* → O */
            { 225, 226, PSP_CTRL_RIGHT }, { 235, 236, PSP_CTRL_RIGHT }, { 245, 246, PSP_CTRL_RIGHT },
            { 255, 256, PSP_CTRL_RIGHT },                              /* → S */
            { 270, 271, PSP_CTRL_CROSS },
            { 285, 286, PSP_CTRL_RIGHT }, { 300, 301, PSP_CTRL_CROSS },/* T */
            { 315, 316, PSP_CTRL_SQUARE },                             /* löschen */
            { 330, 331, PSP_CTRL_CROSS },                              /* T wieder */
            { 420, 421, PSP_CTRL_START },                              /* Ergebnisse */
            { 500, 501, PSP_CTRL_DOWN },
            { 600, 601, PSP_CTRL_TRIANGLE },                           /* Details */
            { 700, 701, PSP_CTRL_CIRCLE }, { 760, 761, PSP_CTRL_CIRCLE },
        };
        free(txt);
        sceIoRemove(LUMORA_ROOT "/launcher-selftest");
        if (cross) {
            lm_input_set_script(cross_script, 1);
        } else if (shots || shots2) {
            if (shots)
                lm_input_set_script(shots_script, shots_n);
            else
                lm_input_set_script(shots2_script, sizeof(shots2_script) / sizeof(shots2_script[0]));
            s_blades = shots2;
            s_search_mode = 0;
            s_query[0] = 0;
            st.screen = SCR_HOME;
            st.sys = SYS_DEFAULT;
            st.row = 0;
            s_anim = (float)SYS_DEFAULT;
            if (shots2) {
                blade_load();
                s_blade_anim = (float)SYS_DEFAULT;
            }
        } else if (blades) {
            lm_input_set_script(blades_script, sizeof(blades_script) / sizeof(blades_script[0]));
            s_blades = 1;
            s_search_mode = 0;
            st.screen = SCR_HOME;
            st.sys = SYS_DEFAULT;
            st.row = 0;
            blade_load();
            s_blade_anim = (float)SYS_DEFAULT;
        } else if (search) {
            lm_input_set_script(search_script, sizeof(search_script) / sizeof(search_script[0]));
            st.screen = SCR_HOME;
            s_search_mode = 0;
            s_query[0] = 0;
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
    /* Bildzeiten je Ansicht: zeigt im Protokoll, ob eine Ansicht Bildwechsel verpasst */
    uint32_t fr_last = 0, fr_sum = 0, fr_max = 0;
    unsigned fr_n = 0, fr_slow = 0;
    int fr_blades = 0;
    lm_input_wait_release();
    while (!g_quit) {
        uint32_t fr_now = sceKernelGetSystemTimeLow();
        if (fr_last) {
            uint32_t d = fr_now - fr_last;
            fr_sum += d;
            fr_n++;
            if (d > fr_max) fr_max = d;
            if (d > 20000) fr_slow++;
        }
        fr_last = fr_now;
        if (st.screen != prev || (st.screen == SCR_PSP && s_psp_group != prev_group)) {
            static const char *names[] = { "Start", "ROM-Liste", "PSP-Spiele", "Details", "Einstellungen", "Suche" };
            if (fr_n >= 30)
                lm_fs_log("[Lumora] Bildzeit %s: Ø %.1f ms, max %.1f ms, %u von %u Bildern über 20 ms\n",
                          prev == SCR_HOME && fr_blades ? "Blades" : names[prev], fr_sum / 1000.0f / fr_n,
                          fr_max / 1000.0f, fr_slow, fr_n);
            fr_sum = fr_max = 0;
            fr_n = fr_slow = 0;
            fr_blades = s_blades;
            lm_fs_log("[Lumora] Ansicht: %s (System %s, Kategorie %d)\n",
                      st.screen == SCR_HOME && s_blades ? "Blades" : names[st.screen], s_sys[st.sys].id, s_psp_group);
            prev = st.screen;
            prev_group = s_psp_group;
        }
        lm_input_update();
        uint32_t k = lm_input_repeat();
        switch (st.screen) {
        case SCR_HOME: if (s_blades) blade_input(k); else home_input(k); break;
        case SCR_LIST: list_input(k); break;
        case SCR_PSP:  psp_input(k); break;
        case SCR_DETAIL: detail_input(k); break;
        case SCR_SETTINGS: settings_input(k); break;
        case SCR_SEARCH: search_input(k); break;
        }
        lm_theme_tick();
        lm_gfx_begin(C_NAVY_BOT);
        switch (st.screen) {
        case SCR_HOME: if (s_blades) draw_blades(); else draw_home(); break;
        case SCR_LIST: draw_list(); break;
        case SCR_PSP:  draw_psp(); break;
        case SCR_DETAIL: draw_detail(); break;
        case SCR_SETTINGS: draw_settings(); break;
        case SCR_SEARCH: draw_search(); break;
        }
        if (s_toast_t > 0) {
            lm_theme_toast(s_toast);
            s_toast_t--;
        }
        lm_gfx_end(1);
    }
    if (fr_n >= 30 && prev == SCR_HOME)
        lm_fs_log("[Lumora] Bildzeit %s: Ø %.1f ms, max %.1f ms, %u von %u Bildern über 20 ms\n",
                  fr_blades ? "Blades" : "Start", fr_sum / 1000.0f / fr_n, fr_max / 1000.0f, fr_slow, fr_n);
    save_state();
    lm_boot_note_quit();   /* beim Autostart: Beenden führt zum XMB */
    lm_gfx_shutdown();
    sceKernelExitGame();
    return 0;
}
