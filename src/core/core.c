/* Lumora – Anbindung eines statisch gelinkten libretro-Kerns. MIT-Lizenz.
 *
 * Auf der PSP gibt es kein dynamisches Nachladen. Jede Lumora-EBOOT enthält genau
 * einen Kern, dessen retro_*-Funktionen hier direkt aufgerufen werden. */
#include "core.h"

#include <pspgu.h>
#include <pspkernel.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../libretro/libretro.h"
#include "../platform/audio.h"
#include "../platform/fs.h"
#include "../platform/input.h"

#include <pspctrl.h>

static const LumoraSystem *s_sys;
static struct retro_system_info s_info;
static struct retro_system_av_info s_av;
static enum retro_pixel_format s_fmt = RETRO_PIXEL_FORMAT_0RGB1555;

static char s_sys_dir[FS_PATH_MAX], s_save_dir[FS_PATH_MAX];
static char s_rom_dirs[CORE_MAX_DIRS][FS_PATH_MAX];
static char s_rom_labels[CORE_MAX_DIRS][16];
static int s_rom_dir_count;
static char s_game_path[FS_PATH_MAX], s_game_stem[256];
static void *s_game_data;
static int s_loaded;

/* Frame-Textur: max. 512 × 256 bei 32 Bit. Groß genug (512 × 272 × 4), um im
 * Pause-Menü auch als Standbild-Puffer zu dienen – spart über ein halbes MB. */
static uint8_t __attribute__((aligned(64))) s_tex[512 * 272 * 4];
static const void *s_raw;       /* Bild eines gpu_only-Frames im Puffer des Kerns */
static size_t s_raw_pitch;
static CoreFrame s_frame;

static char s_osd[128];
static int s_osd_frames;

/* Auto-Frameskip: Kerne fragen vor jedem Frame den Füllstand des Tonpuffers ab
 * und lassen das Zeichnen aus, wenn der Ton sonst abreißen würde. */
static retro_audio_buffer_status_callback_t s_audio_status_cb;

/* Kern-Optionen, die von den Standardwerten der Kerne abweichen. Alles andere
 * bleibt beim Standard (GET_VARIABLE liefert dann nichts). */
static const struct { const char *key, *value; } s_options[] = {
    { "gpsp_frameskip",        "auto" },
    { "snes9x_2005_frameskip", "auto" },
    { "picodrive_frameskip",   "auto" },
    { "race_frameskip",        "auto" },
    { "pce_fast_frameskip",    "auto" },
    { "wswan_frameskip",       "auto" },
    { "handy_frameskip",       "auto" },
};

/* ---------------------------------------------------------------- Logging */

static void RETRO_CALLCONV lm_core_log(enum retro_log_level level, const char *fmt, ...)
{
    static const char *lv[] = { "DEBUG", "INFO", "WARN", "ERROR" };
    if (level == RETRO_LOG_DEBUG)
        return;
    char line[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    lm_fs_log("[%s] %s", lv[level & 3], line);
}

/* ---------------------------------------------------------------- Video */

static int lm_fmt_is16(void)
{
    return s_fmt == RETRO_PIXEL_FORMAT_RGB565 || s_fmt == RETRO_PIXEL_FORMAT_0RGB1555;
}

static int next_pow2(int v)
{
    int p = 8;
    while (p < v)
        p <<= 1;
    return p;
}

static unsigned s_skipped;   /* Bilder, deren Zeichnen der Kern ausgelassen hat (Frameskip) */

unsigned lm_core_skipped_frames(void) { return s_skipped; }

/* Einige Kerne werden so gebaut (CMakeLists.txt), dass sie ihr Bild schon im Farbformat der
 * PSP-GPU liefern, obwohl sie RGB565 melden. Dann entfällt der Rot-Blau-Tausch für jedes Pixel –
 * auf der PSP rund 1 bis 2 ms pro Bild. -1 = normaler Weg mit Umrechnung (GU_PSM_5650 ist 0). */
static int s_native_psm = -1;

static const struct { const char *name; int psm; } NATIVE_PSM[] = {
    { "PicoDrive", GU_PSM_5650 },   /* USE_BGR565 */
    { "gpSP",      GU_PSM_5551 },   /* USE_XBGR1555_FORMAT */
    { "Gambatte",  GU_PSM_5551 },   /* VIDEO_ABGR1555 */
    { "RACE",      GU_PSM_5551 },   /* ABGR1555 */
};

/* Zeitmessung für das Protokoll: Mikrosekunden in Bildübergabe und Ton, fortlaufend */
static uint32_t s_video_us, s_audio_us;

void lm_core_timing(uint32_t *video_us, uint32_t *audio_us)
{
    *video_us = s_video_us;
    *audio_us = s_audio_us;
}

static void video_refresh_impl(const void *data, unsigned width, unsigned height, size_t pitch);

static void RETRO_CALLCONV video_refresh(const void *data, unsigned width, unsigned height, size_t pitch)
{
    uint32_t t0 = sceKernelGetSystemTimeLow();
    video_refresh_impl(data, width, height, pitch);
    s_video_us += sceKernelGetSystemTimeLow() - t0;
}

static void video_refresh_impl(const void *data, unsigned width, unsigned height, size_t pitch)
{
    if (!data || width == 0 || height == 0) {
        s_skipped++;
        return;   /* Frame doppelt anzeigen */
    }
    if (width > 512) width = 512;
    if (height > 256) height = 256;
    s_frame.gpu_only = 0;

    /* PSP-Sonderweg einiger Kerne (FCEUmm): 8-Bit-Palettenbild direkt im VRAM,
     * Palette (CLUT) ist bereits in der GPU geladen. Erkennbar an pitch < width × 2. */
    if (lm_fmt_is16() && pitch < width * 2) {
        s_frame.pixels = data;
        s_frame.psm = GU_PSM_T8;
        s_frame.tex_w = 256;
        s_frame.tex_h = 256;
        s_frame.stride = (int)pitch;
        s_frame.width = (int)width;
        s_frame.height = (int)height;
        s_frame.valid = 1;
        return;
    }

    /* PSP-Sonderweg von Snes9x 2005: Das Bild liegt schon im VRAM, im PSP-eigenen
     * Format BGR 5551 und mit 512 Pixeln Zeilenbreite (siehe dessen retro_run).
     * Direkt als Textur verwenden: kein Farbtausch (sonst Blaustich) und kein
     * langsames Lesen aus dem VRAM. */
    uintptr_t phys = (uintptr_t)data & 0x1FFFFFFFu;
    if (lm_fmt_is16() && phys >= 0x04000000u && phys < 0x04200000u) {
        s_frame.pixels = data;
        s_frame.psm = GU_PSM_5551;
        s_frame.tex_w = next_pow2(width);
        s_frame.tex_h = next_pow2(height);
        s_frame.stride = 512;
        s_frame.width = (int)width;
        s_frame.height = (int)height;
        s_frame.valid = 1;
        return;
    }

    int tw = next_pow2(width), th = next_pow2(height);
    int stride = tw;

    if (s_native_psm >= 0 && s_fmt == RETRO_PIXEL_FORMAT_RGB565) {
        /* Liegt das Bild passend im Speicher (16-Byte-Grenze, Zeilenbreite ein Vielfaches von
         * 64 Pixeln wie beim Mega Drive mit 320), nimmt die GPU es direkt als Textur. Andere
         * Zeilenbreiten (GBA 240, Neo Geo Pocket 160, Master System 248) taugen nicht als Textur –
         * das Bild bliebe schwarz –, wohl aber für die Kopie des Grafikchips in den VRAM
         * (lm_gfx_upload). Solche Bilder sind „gpu_only“; ohne diese Kopie macht
         * lm_core_frame_flatten eine zeichenbare Fassung. Sonst zeilenweise kopieren. */
        s_raw = NULL;
        if (((uintptr_t)data & 15) == 0 && (pitch & 127) == 0 && pitch / 2 <= 512) {
            sceKernelDcacheWritebackRange(data, pitch * height);
            s_frame.pixels = data;
            s_frame.stride = (int)(pitch / 2);
        } else if (((uintptr_t)data & 1) == 0 && (pitch & 15) == 0 && pitch / 2 <= 512) {
            sceKernelDcacheWritebackRange(data, pitch * height);
            s_frame.pixels = data;
            s_frame.stride = (int)(pitch / 2);
            s_frame.gpu_only = 1;
            s_raw = data;
            s_raw_pitch = pitch;
        } else {
            for (unsigned y = 0; y < height; y++)
                memcpy((uint8_t *)s_tex + y * stride * 2, (const uint8_t *)data + y * pitch, width * 2);
            sceKernelDcacheWritebackRange(s_tex, stride * height * 2);
            s_frame.pixels = s_tex;
            s_frame.stride = stride;
        }
        s_frame.psm = s_native_psm;
        s_frame.tex_w = tw;
        s_frame.tex_h = th;
        s_frame.width = (int)width;
        s_frame.height = (int)height;
        s_frame.valid = 1;
        return;
    }

    switch (s_fmt) {
    case RETRO_PIXEL_FORMAT_RGB565: {
        /* libretro: RRRRRGGGGGGBBBBB → PSP 5650: BBBBBGGGGGGRRRRR */
        uint16_t *dst = (uint16_t *)s_tex;
        for (unsigned y = 0; y < height; y++) {
            const uint16_t *src = (const uint16_t *)((const uint8_t *)data + y * pitch);
            uint16_t *d = dst + y * stride;
            for (unsigned x = 0; x < width; x++) {
                uint16_t p = src[x];
                d[x] = (uint16_t)((p >> 11) | (p & 0x07E0) | (p << 11));
            }
        }
        s_frame.psm = GU_PSM_5650;
        sceKernelDcacheWritebackRange(s_tex, stride * height * 2);
        break;
    }
    case RETRO_PIXEL_FORMAT_0RGB1555: {
        uint16_t *dst = (uint16_t *)s_tex;
        for (unsigned y = 0; y < height; y++) {
            const uint16_t *src = (const uint16_t *)((const uint8_t *)data + y * pitch);
            uint16_t *d = dst + y * stride;
            for (unsigned x = 0; x < width; x++) {
                uint16_t p = src[x];
                d[x] = (uint16_t)(((p >> 10) & 0x1F) | (p & 0x03E0) | ((p & 0x1F) << 10) | 0x8000);
            }
        }
        s_frame.psm = GU_PSM_5551;
        sceKernelDcacheWritebackRange(s_tex, stride * height * 2);
        break;
    }
    case RETRO_PIXEL_FORMAT_XRGB8888:
    default: {
        uint32_t *dst = (uint32_t *)s_tex;
        for (unsigned y = 0; y < height; y++) {
            const uint32_t *src = (const uint32_t *)((const uint8_t *)data + y * pitch);
            uint32_t *d = dst + y * stride;
            for (unsigned x = 0; x < width; x++) {
                uint32_t p = src[x];
                d[x] = 0xFF000000u | ((p >> 16) & 0xFF) | (p & 0xFF00) | ((p & 0xFF) << 16);
            }
        }
        s_frame.psm = GU_PSM_8888;
        sceKernelDcacheWritebackRange(s_tex, stride * height * 4);
        break;
    }
    }

    s_frame.pixels = s_tex;
    s_frame.tex_w = tw;
    s_frame.tex_h = th;
    s_frame.stride = stride;
    s_frame.width = (int)width;
    s_frame.height = (int)height;
    s_frame.valid = 1;
}

/* ---------------------------------------------------------------- Audio */

static void RETRO_CALLCONV lm_audio_sample(int16_t left, int16_t right)
{
    int16_t s[2] = { left, right };
    lm_audio_push(s, 1);
}

static size_t RETRO_CALLCONV lm_audio_sample_batch(const int16_t *data, size_t frames)
{
    uint32_t t0 = sceKernelGetSystemTimeLow();
    size_t n = lm_audio_push(data, frames);
    s_audio_us += sceKernelGetSystemTimeLow() - t0;
    return n;
}

/* ---------------------------------------------------------------- Eingabe */

/* PSP-Taste → libretro-Joypad (Nintendo-Belegung: ✕ unten = B, ◯ rechts = A). */
static const struct { uint32_t psp; unsigned id; } s_map[] = {
    { PSP_CTRL_CROSS,    RETRO_DEVICE_ID_JOYPAD_B },
    { PSP_CTRL_CIRCLE,   RETRO_DEVICE_ID_JOYPAD_A },
    { PSP_CTRL_SQUARE,   RETRO_DEVICE_ID_JOYPAD_Y },
    { PSP_CTRL_TRIANGLE, RETRO_DEVICE_ID_JOYPAD_X },
    { PSP_CTRL_LTRIGGER, RETRO_DEVICE_ID_JOYPAD_L },
    { PSP_CTRL_RTRIGGER, RETRO_DEVICE_ID_JOYPAD_R },
    { PSP_CTRL_START,    RETRO_DEVICE_ID_JOYPAD_START },
    { PSP_CTRL_SELECT,   RETRO_DEVICE_ID_JOYPAD_SELECT },
    { PSP_CTRL_UP,       RETRO_DEVICE_ID_JOYPAD_UP },
    { PSP_CTRL_DOWN,     RETRO_DEVICE_ID_JOYPAD_DOWN },
    { PSP_CTRL_LEFT,     RETRO_DEVICE_ID_JOYPAD_LEFT },
    { PSP_CTRL_RIGHT,    RETRO_DEVICE_ID_JOYPAD_RIGHT },
};

static void RETRO_CALLCONV lm_input_poll(void) { /* Abfrage erfolgt einmal pro Frame in der Hauptschleife */ }

static int16_t RETRO_CALLCONV lm_input_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)index;
    if (port != 0 || (device & RETRO_DEVICE_MASK) != RETRO_DEVICE_JOYPAD)
        return 0;
    uint32_t held = lm_input_held();
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
        int16_t mask = 0;
        for (unsigned i = 0; i < sizeof(s_map) / sizeof(s_map[0]); i++)
            if (held & s_map[i].psp)
                mask |= (int16_t)(1 << s_map[i].id);
        return mask;
    }
    for (unsigned i = 0; i < sizeof(s_map) / sizeof(s_map[0]); i++)
        if (s_map[i].id == id)
            return (held & s_map[i].psp) ? 1 : 0;
    return 0;
}

/* ---------------------------------------------------------------- Umgebung */

static void update_aspect(void)
{
    float a = s_av.geometry.aspect_ratio;
    if (a <= 0.0f && s_av.geometry.base_height)
        a = (float)s_av.geometry.base_width / (float)s_av.geometry.base_height;
    s_frame.aspect = a > 0.0f ? a : 4.0f / 3.0f;
}

/* Tonrate für den Resampler. Spiele ab 59 Bildern/s laufen im Takt des PSP-Bildschirms (59,94 Hz),
 * nicht in ihrem eigenen: Ein Neo Geo Pocket (60,25 Hz) liefert dann 0,5 % weniger Ton pro Sekunde,
 * als die Ausgabe verbraucht. Das ist mehr, als die Ratenanpassung in audio.c (±0,5 %) ausgleicht –
 * der Puffer stand ständig kurz vor leer, der Kern ließ Bilder aus und der Ton setzte aus, obwohl
 * genug Rechenzeit blieb (PSP, Neo-Geo-Pocket-Spiel: 14 % der Bilder ausgelassen, 646 Aussetzer in 13 min).
 * Daher die Rate um das Verhältnis Bildschirm/Spiel umrechnen, wie RetroArch es tut; die Tonhöhe
 * ändert sich dabei um höchstens wenige Prozent. Weit abweichende Bildraten (z. B. 75 Hz) bleiben
 * unverändert. */
static float s_logged_rate;
static void set_audio_rate(void)
{
    double rate = s_av.timing.sample_rate, fps = s_av.timing.fps;
    if (fps >= LM_PACE_BELOW_FPS && fps <= LM_DISPLAY_HZ * 1.05) {
        double r = rate * LM_DISPLAY_HZ / fps;
        if (r != rate && s_logged_rate != (float)r)
            lm_fs_log("[Lumora] Tonrate %.0f Hz an Bildschirmtakt angepasst: %.1f Hz\n", rate, r);
        s_logged_rate = (float)r;
        rate = r;
    }
    lm_audio_set_input_rate(rate);
}

static bool RETRO_CALLCONV environment(unsigned cmd, void *data)
{
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *(bool *)data = true;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        enum retro_pixel_format f = *(const enum retro_pixel_format *)data;
        if (f == RETRO_PIXEL_FORMAT_RGB565 || f == RETRO_PIXEL_FORMAT_XRGB8888 || f == RETRO_PIXEL_FORMAT_0RGB1555) {
            s_fmt = f;
            return true;
        }
        return false;
    }
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *(const char **)data = s_sys_dir;
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = s_save_dir;
        return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback *)data)->log = lm_core_log;
        return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        return true;
    case RETRO_ENVIRONMENT_GET_LANGUAGE:
        *(unsigned *)data = RETRO_LANGUAGE_GERMAN;
        return true;
    case RETRO_ENVIRONMENT_GET_USERNAME:
        *(const char **)data = "Lumora";
        return true;
    case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:
        *(int *)data = 3;
        return true;
    case RETRO_ENVIRONMENT_GET_FASTFORWARDING:
        *(bool *)data = false;
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v = data;
        v->value = NULL;
        if (!v->key)
            return false;
        for (unsigned i = 0; i < sizeof(s_options) / sizeof(s_options[0]); i++)
            if (strcmp(v->key, s_options[i].key) == 0) {
                v->value = s_options[i].value;
                return true;
            }
        return false;
    }
    case RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS_CALLBACK: {
        const struct retro_audio_buffer_status_callback *cb = data;
        s_audio_status_cb = cb ? cb->callback : NULL;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_MINIMUM_AUDIO_LATENCY:
        return true;   /* Puffer ist fest (~70 ms) */
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *(bool *)data = false;
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
    case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
    case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS:
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
    case RETRO_ENVIRONMENT_SET_ROTATION:
        return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        s_av.geometry = *(const struct retro_game_geometry *)data;
        update_aspect();
        return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        s_av = *(const struct retro_system_av_info *)data;
        update_aspect();
        set_audio_rate();
        return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE: {
        const struct retro_message *m = data;
        lm_core_osd(m->msg, (int)m->frames);
        return true;
    }
    default:
        return false;
    }
}

/* ---------------------------------------------------------------- API */

void lm_core_init(const LumoraSystem *sys)
{
    s_sys = sys;
    snprintf(s_sys_dir, sizeof(s_sys_dir), LUMORA_ROOT "/BIOS");
    snprintf(s_save_dir, sizeof(s_save_dir), LUMORA_ROOT "/SAVES/%s", sys->id);
    lm_fs_mkdirs(s_sys_dir);
    lm_fs_mkdirs(s_save_dir);
    const char *p = sys->rom_dirs && *sys->rom_dirs ? sys->rom_dirs : sys->id;
    s_rom_dir_count = 0;
    while (*p && s_rom_dir_count < CORE_MAX_DIRS) {
        size_t n = strcspn(p, ",");
        if (n > 0 && n < sizeof(s_rom_labels[0])) {
            memcpy(s_rom_labels[s_rom_dir_count], p, n);
            s_rom_labels[s_rom_dir_count][n] = 0;
            snprintf(s_rom_dirs[s_rom_dir_count], FS_PATH_MAX, LUMORA_ROOT "/ROMS/%s", s_rom_labels[s_rom_dir_count]);
            lm_fs_mkdirs(s_rom_dirs[s_rom_dir_count]);
            s_rom_dir_count++;
        }
        p += n;
        if (*p == ',')
            p++;
    }

    retro_set_environment(environment);
    retro_set_video_refresh(video_refresh);
    retro_set_audio_sample(lm_audio_sample);
    retro_set_audio_sample_batch(lm_audio_sample_batch);
    retro_set_input_poll(lm_input_poll);
    retro_set_input_state(lm_input_state);
    retro_init();
    retro_get_system_info(&s_info);
    lm_fs_log("[Lumora] Kern %s %s, System %s\n", s_info.library_name, s_info.library_version, sys->name);
    s_native_psm = -1;
    for (unsigned i = 0; s_info.library_name && i < sizeof(NATIVE_PSM) / sizeof(NATIVE_PSM[0]); i++)
        if (strcmp(s_info.library_name, NATIVE_PSM[i].name) == 0)
            s_native_psm = NATIVE_PSM[i].psm;
}

void lm_core_deinit(void)
{
    lm_core_unload();
    retro_deinit();
}

const char *lm_core_name(void) { return s_info.library_name; }
const char *lm_core_extensions(void) { return s_info.valid_extensions; }
int lm_core_rom_dir_count(void) { return s_rom_dir_count; }
const char *lm_core_rom_dir(int i) { return s_rom_dirs[i]; }
const char *lm_core_rom_dir_label(int i) { return s_rom_labels[i]; }
const CoreFrame *lm_core_frame(void) { return &s_frame; }

void lm_core_frame_flatten(void)
{
    if (!s_frame.valid || !s_frame.gpu_only || !s_raw)
        return;
    int stride = s_frame.tex_w;
    for (int y = 0; y < s_frame.height; y++)
        memcpy(s_tex + y * stride * 2, (const uint8_t *)s_raw + y * s_raw_pitch, s_frame.width * 2);
    sceKernelDcacheWritebackRange(s_tex, stride * s_frame.height * 2);
    s_frame.pixels = s_tex;
    s_frame.stride = stride;
    s_frame.gpu_only = 0;
}

void *lm_core_borrow_frame_buffer(void)
{
    s_frame.valid = 0;   /* Inhalt wird überschrieben; nächster retro_run liefert neu */
    return s_tex;
}

int lm_core_load(const char *path)
{
    struct retro_game_info gi;
    memset(&gi, 0, sizeof(gi));
    gi.path = path;

    if (!s_info.need_fullpath) {
        size_t size = 0;
        s_game_data = lm_fs_read_all(path, &size);
        if (!s_game_data) {
            lm_fs_log("[Lumora] Datei nicht lesbar: %s\n", path);
            return -1;
        }
        gi.data = s_game_data;
        gi.size = size;
    }

    s_frame.valid = 0;
    if (!retro_load_game(&gi)) {
        lm_fs_log("[Lumora] Kern konnte Spiel nicht laden: %s\n", path);
        free(s_game_data);
        s_game_data = NULL;
        return -1;
    }

    snprintf(s_game_path, sizeof(s_game_path), "%s", path);
    lm_fs_stem(path, s_game_stem, sizeof(s_game_stem));
    retro_get_system_av_info(&s_av);
    update_aspect();
    set_audio_rate();

    /* Batteriespeicher (SRAM) laden */
    size_t sram = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    void *ptr = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    if (sram && ptr) {
        char p[FS_PATH_MAX];
        snprintf(p, sizeof(p), "%s/%s.srm", s_save_dir, s_game_stem);
        lm_fs_read_into(p, ptr, sram);
    }
    s_loaded = 1;
    lm_fs_log("[Lumora] Gestartet: %s (%.0f Hz Ton, %.2f fps)\n", path, s_av.timing.sample_rate, s_av.timing.fps);
    return 0;
}

int lm_core_sram_save(void)
{
    if (!s_loaded)
        return -1;
    size_t sram = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    void *ptr = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    if (!sram || !ptr)
        return 0;
    char p[FS_PATH_MAX];
    snprintf(p, sizeof(p), "%s/%s.srm", s_save_dir, s_game_stem);
    return lm_fs_write_all(p, ptr, sram);
}

void lm_core_unload(void)
{
    if (!s_loaded)
        return;
    lm_core_sram_save();
    retro_unload_game();
    free(s_game_data);
    s_game_data = NULL;
    s_loaded = 0;
    s_frame.valid = 0;
}

void lm_core_run_frame(void)
{
    if (s_audio_status_cb)
        s_audio_status_cb(true, lm_audio_fill_percent(), lm_audio_underrun_likely() != 0);
    retro_run();
}

void lm_core_reset(void)
{
    retro_reset();
}

static void state_path(int slot, char *out, size_t n)
{
    snprintf(out, n, "%s/%s.st%d", s_save_dir, s_game_stem, slot);
}

int lm_core_state_save(int slot)
{
    size_t size = retro_serialize_size();
    if (!size)
        return -1;
    void *buf = malloc(size);
    if (!buf)
        return -1;
    int rc = -1;
    if (retro_serialize(buf, size)) {
        char p[FS_PATH_MAX];
        state_path(slot, p, sizeof(p));
        rc = lm_fs_write_all(p, buf, size);
    }
    free(buf);
    return rc;
}

int lm_core_state_load(int slot)
{
    char p[FS_PATH_MAX];
    state_path(slot, p, sizeof(p));
    size_t size = 0;
    void *buf = lm_fs_read_all(p, &size);
    if (!buf)
        return -1;
    int rc = retro_unserialize(buf, size) ? 0 : -1;
    free(buf);
    lm_audio_clear();
    return rc;
}

int lm_core_state_exists(int slot)
{
    char p[FS_PATH_MAX];
    state_path(slot, p, sizeof(p));
    return lm_fs_exists(p);
}

const char *lm_core_osd_text(void) { return s_osd_frames > 0 ? s_osd : NULL; }

void lm_core_osd(const char *text, int frames)
{
    snprintf(s_osd, sizeof(s_osd), "%s", text ? text : "");
    s_osd_frames = frames > 0 ? frames : 120;
}

void lm_core_osd_tick(void)
{
    if (s_osd_frames > 0)
        s_osd_frames--;
}

float lm_core_fps(void)
{
    return (float)s_av.timing.fps;
}
