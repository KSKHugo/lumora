/* Lumora – Einstiegspunkt einer System-EBOOT (eine pro Emulator-Kern). MIT-Lizenz.
 *
 * Wird pro Kern mit diesen Definitionen gebaut (siehe CMakeLists.txt):
 *   LUMORA_SYSTEM_ID    Ordnername unter ms0:/LUMORA/ROMS, z. B. "GBA"
 *   LUMORA_SYSTEM_NAME  Anzeigename, z. B. "Game Boy Advance"
 *   LUMORA_MODULE_NAME  Modulname für die PSP
 *
 * Aufruf mit Pfad als erstem Argument startet das Spiel direkt (für den späteren
 * Lumora-Startbildschirm); ohne Argument erscheint die ROM-Auswahl. */
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <psppower.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/core.h"
#include "platform/audio.h"
#include "platform/exec.h"
#include "platform/fs.h"
#include "platform/gfx.h"
#include "platform/input.h"
#include "ui/lang.h"
#include "ui/screens.h"
#include "ui/theme.h"

PSP_MODULE_INFO(LUMORA_MODULE_NAME, PSP_MODULE_USER, 0, 1);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(1024);
PSP_HEAP_SIZE_KB(-1024);

volatile int g_quit_requested;
int g_has_launcher;   /* vom Lumora-Startbildschirm gestartet */

#ifndef LUMORA_ROM_DIRS
#define LUMORA_ROM_DIRS LUMORA_SYSTEM_ID
#endif
static const LumoraSystem k_system = { LUMORA_SYSTEM_ID, LUMORA_SYSTEM_NAME, LUMORA_ROM_DIRS };

/* ---------------------------------------------------------------- HOME-Taste */

static int exit_callback(int a, int b, void *c)
{
    (void)a; (void)b; (void)c;
    g_quit_requested = 1;
    return 0;
}

static int callback_thread(SceSize args, void *argp)
{
    (void)args; (void)argp;
    int cb = sceKernelCreateCallback("lumora_exit", exit_callback, NULL);
    sceKernelRegisterExitCallback(cb);
    sceKernelSleepThreadCB();
    return 0;
}

static void setup_callbacks(void)
{
    int th = sceKernelCreateThread("lumora_cb", callback_thread, 0x11, 0xFA0, PSP_THREAD_ATTR_USER, NULL);
    if (th >= 0)
        sceKernelStartThread(th, 0, NULL);
}

/* ---------------------------------------------------------------- Spielschleife */

#define DISPLAY_HZ     LM_DISPLAY_HZ      /* Bildwechsel pro Sekunde des PSP-Bildschirms */
#define PACE_BELOW_FPS LM_PACE_BELOW_FPS  /* langsamere Spiele werden getaktet, schnellere folgen dem Bildschirm */

/* Wie viele Bildwechsel das nächste Bild stehen bleibt (1 oder 2), Rest wird mitgeführt.
 * 0 = Spiel mit etwa 60 Hz, folgt direkt dem Bildschirm. */
static unsigned frame_vblanks(float *acc)
{
    float fps = lm_core_fps();     /* jedes Mal abfragen: Kerne können die Rate ändern */
    if (fps <= 1.0f || fps >= PACE_BELOW_FPS)
        return 0;
    *acc += DISPLAY_HZ / fps;
    unsigned n = (unsigned)*acc;
    if (n < 1)
        n = 1;
    *acc -= (float)n;
    if (*acc < 0.0f || *acc > 1.0f)
        *acc = 0.0f;
    return n;
}

/* Pause-Menü: SELECT + START gleichzeitig (HOME gehört dem Betriebssystem). */
#define MENU_COMBO (PSP_CTRL_SELECT | PSP_CTRL_START)

/* Zeitaufteilung je Bild fürs Protokoll: wohin die Zeit zwischen zwei Bildern geht */
typedef struct {
    uint32_t wall, core, draw, video, audio, gpu, wait;
    unsigned frames;
} FrameTimes;

static void times_now(FrameTimes *t)
{
    t->wall = sceKernelGetSystemTimeLow();
    lm_core_timing(&t->video, &t->audio);
    lm_gfx_timing(&t->gpu, &t->wait);
}

static void times_log(const char *label, const FrameTimes *a, const FrameTimes *b, uint32_t core, uint32_t draw,
                      unsigned frames, uint32_t paused)
{
    if (!frames)
        return;
    float n = (float)frames * 1000.0f;
    float total = (b->wall - a->wall - paused) / n, k = core / n, d = draw / n;
    float g = (b->gpu - a->gpu) / n, w = (b->wait - a->wait) / n;
    lm_fs_log("[Zeit] %s je Bild %.2f ms: Kern %.2f (davon Bildübergabe %.2f, Ton %.2f), Zeichnen %.2f, "
              "Grafikchip %.2f, Warten %.2f, Sonstiges %.2f\n", label, total, k, (b->video - a->video) / n,
              (b->audio - a->audio) / n, d, g, w, total - k - d - g - w);
}

/* Messpunkte einzelner Kerne (z. B. src/core/prof_race.c); ohne Messversion leer */
__attribute__((weak)) void lm_prof_frame(uint32_t core_us) { (void)core_us; }
__attribute__((weak)) void lm_prof_end(void) {}

static void run_game(const char *path)
{
    char title[256];
    lm_fs_stem(path, title, sizeof(title));
    lm_input_wait_release();
    lm_core_osd(T(T_MENU_HINT), 180);

    /* Entwickler-Selbsttest: ms0:/LUMORA/core-quit-after (Zahl) beendet das Spiel nach N Frames. */
    int quit_after = 0;
    {
        size_t n = 0;
        char *txt = lm_fs_read_all(LUMORA_ROOT "/core-quit-after", &n);
        if (txt) {
            char tmp[16];
            size_t k = n < sizeof(tmp) - 1 ? n : sizeof(tmp) - 1;
            memcpy(tmp, txt, k);
            tmp[k] = 0;
            quit_after = atoi(tmp);
            free(txt);
            sceIoRemove(LUMORA_ROOT "/core-quit-after");
        }
    }
    int frames = 0;

    /* Leistungsprotokoll: alle 10 s (die ersten 60 s) und am Ende eine Zeile in
     * lumora.log mit Rechenzeit des Kerns, verspäteten Frames und Tonaussetzern. */
    enum { PERF_WINDOW = 600, PERF_LINES = 6 };
    unsigned perf_n = 0, perf_lines = 0, perf_total = 0;
    /* Spielbild in den Grafikspeicher kopieren und zeichnen lassen, während das nächste Bild
     * entsteht (siehe lm_gfx_set_game_mode) */
    lm_gfx_set_game_mode(1);
    uint32_t perf_sum = 0, perf_max = 0;
    unsigned late0 = lm_gfx_late_frames(), late_start = late0;
    unsigned skip0 = lm_core_skipped_frames(), skip_start = skip0;
    uint32_t under0 = lm_audio_underruns(), under_start = under0;
    uint32_t t_start = sceKernelGetSystemTimeLow();
    FrameTimes tw0, ts0, tnow;                 /* Fensteranfang, Spielanfang */
    uint32_t win_core = 0, win_draw = 0, win_paused = 0, all_core = 0, all_draw = 0, all_paused = 0;
    times_now(&tw0);
    ts0 = tw0;
    lm_fs_log("[Lumora] CPU %d MHz, Bus %d MHz\n", scePowerGetCpuClockFrequencyInt(), scePowerGetBusClockFrequencyInt());

    /* Taktung: Der PSP-Bildschirm wechselt 59,94-mal pro Sekunde das Bild. Spiele mit deutlich
     * weniger Bildern pro Sekunde (PAL, 50 Hz) zeigen manche Bilder zwei Bildwechsel lang – bei
     * 50 Hz jedes fünfte –, sonst liefen sie 20 % zu schnell und der Ton geriete aus dem Takt.
     * Spiele mit etwa 60 Hz folgen wie bisher direkt dem Bildschirm. */
    float vblank_acc = 0.0f;
    if (lm_core_fps() > 1.0f && lm_core_fps() < PACE_BELOW_FPS)
        lm_fs_log("[Lumora] Taktung: %.2f Bilder/s auf %.2f Hz Bildschirm\n", lm_core_fps(), DISPLAY_HZ);

    /* Seit dem Laden ist Zeit vergangen (Taste loslassen, Protokoll schreiben), der Tonvorrat ist
     * leer. Ohne Auffüllen begänne jedes Spiel mit Aussetzern und ausgelassenen Bildern. */
    lm_audio_clear();
    under0 = under_start = lm_audio_underruns();

    /* Spielzeit (Sekunden) der ersten Tonaussetzer; erst am Ende geschrieben, weil Schreiben auf den
     * Memory Stick selbst bremst */
    enum { DROP_TIMES = 16 };
    unsigned drop_at[DROP_TIMES], drops = 0;
    uint32_t drop_seen = under0;

    while (!g_quit_requested) {
        if (quit_after > 0 && ++frames >= quit_after) {
            lm_fs_log("[Lumora] Selbsttest: Spiel nach %d Frames beendet\n", frames);
            break;
        }
        lm_input_update();
        if ((lm_input_held() & MENU_COMBO) == MENU_COMBO && (lm_input_pressed() & MENU_COMBO)) {
            uint32_t p0 = sceKernelGetSystemTimeLow();
            FrameTimes pb, pa;
            times_now(&pb);
            uint32_t u = lm_audio_underruns();
            unsigned l = lm_gfx_late_frames();
            int quit = lm_screen_pause(title) == PAUSE_QUIT_GAME;
            lm_audio_clear();
            /* Zeit im Pause-Menü nicht als Tonaussetzer oder verspätete Frames zählen – auch nicht,
             * wenn das Spiel von dort beendet wird: Sonst stand im Protokoll je Sekunde im letzten
             * Menü rund 43-mal „Tonaussetzer“, die es im Spiel nie gab. */
            u = lm_audio_underruns() - u;
            l = lm_gfx_late_frames() - l;
            under0 += u; under_start += u; drop_seen += u;
            late0 += l; late_start += l;
            uint32_t pd = sceKernelGetSystemTimeLow() - p0;
            win_paused += pd;
            all_paused += pd;
            /* Grafikchip, Warten usw. im Pause-Menü ebenfalls nicht mitzählen */
            times_now(&pa);
            FrameTimes *starts[2] = { &tw0, &ts0 };
            for (int i = 0; i < 2; i++) {
                starts[i]->gpu += pa.gpu - pb.gpu;
                starts[i]->wait += pa.wait - pb.wait;
                starts[i]->video += pa.video - pb.video;
                starts[i]->audio += pa.audio - pb.audio;
            }
            if (quit)
                break;
            continue;
        }

        uint32_t t0 = sceKernelGetSystemTimeLow();
        lm_core_run_frame();
        uint32_t dt = sceKernelGetSystemTimeLow() - t0;
        lm_prof_frame(dt);
        perf_sum += dt;
        win_core += dt;
        all_core += dt;
        if (dt > perf_max)
            perf_max = dt;
        perf_total++;
        if (lm_audio_underruns() != drop_seen) {
            drop_seen = lm_audio_underruns();
            if (drops < DROP_TIMES)
                drop_at[drops++] = (t0 - t_start - all_paused) / 1000000u;
        }
        if (++perf_n == PERF_WINDOW && perf_lines < PERF_LINES) {
            unsigned late = lm_gfx_late_frames();
            uint32_t under = lm_audio_underruns();
            unsigned skip = lm_core_skipped_frames();
            lm_fs_log("[Perf] Kern Ø %.1f ms, max %.1f ms, zu spät %u/%u Frames, ausgelassen %u, Tonaussetzer %u\n",
                      perf_sum / 1000.0f / PERF_WINDOW, perf_max / 1000.0f, late - late0, PERF_WINDOW,
                      skip - skip0, (unsigned)(under - under0));
            times_now(&tnow);
            times_log("Fenster", &tw0, &tnow, win_core, win_draw, PERF_WINDOW, win_paused);
            tw0 = tnow;
            win_core = win_draw = win_paused = 0;
            skip0 = skip;
            late0 = late;
            under0 = under;
            perf_n = 0;
            perf_sum = perf_max = 0;
            perf_lines++;
        }
        lm_core_osd_tick();
        lm_theme_tick();

        const CoreFrame *cf = lm_core_frame();
        if (cf->valid && !lm_gfx_upload(cf->pixels, cf->psm, cf->stride, cf->width, cf->height) && cf->gpu_only)
            lm_core_frame_flatten();   /* nicht im VRAM: zeichenbare Kopie */

        uint32_t td = sceKernelGetSystemTimeLow();
        lm_gfx_begin(RGB(0, 0, 0));
        draw_game_frame(0xFFFFFFFF);
        if (lm_core_osd_text())
            lm_theme_toast(lm_core_osd_text());
        td = sceKernelGetSystemTimeLow() - td;
        win_draw += td;
        all_draw += td;
        /* Ging Zeit verloren (schwere Szene, Nachladen), fehlt sie im Tonvorrat. Dann ein paar Bilder
         * ohne Warten rechnen, bis er wieder reicht – sonst bliebe er knapp, und die Kerne ließen
         * dauerhaft Bilder aus. */
        lm_gfx_set_hurry(lm_audio_low());
        unsigned vblanks = frame_vblanks(&vblank_acc);
        if (vblanks)
            lm_gfx_end_vblanks(vblanks);
        else
            lm_gfx_end(GFX_VSYNC_ADAPTIVE);
    }

    lm_gfx_set_game_mode(0);
    float secs = (sceKernelGetSystemTimeLow() - t_start - all_paused) / 1e6f;   /* ohne Pause-Menü */
    if (perf_total > 0 && secs > 0.0f)
        lm_fs_log("[Perf] Gesamt: %u Frames in %.0f s (%.1f Bilder/s), zu spät %u, ausgelassen %u, Tonaussetzer %u\n",
                  perf_total, secs, perf_total / secs, lm_gfx_late_frames() - late_start,
                  lm_core_skipped_frames() - skip_start, (unsigned)(lm_audio_underruns() - under_start));
    if (drops) {
        char at[DROP_TIMES * 8];
        int n = 0;
        for (unsigned i = 0; i < drops; i++)
            n += snprintf(at + n, sizeof(at) - n, "%s%u", i ? ", " : "", drop_at[i]);
        lm_fs_log("[Perf] Tonaussetzer bei Sekunde %s%s\n", at, drops == DROP_TIMES ? " …" : "");
    }
    times_now(&tnow);
    times_log("Gesamt", &ts0, &tnow, all_core, all_draw, perf_total, all_paused);
    lm_prof_end();
}

/* ---------------------------------------------------------------- main */

static int contains(const char *buf, size_t n, const char *needle)
{
    size_t k = strlen(needle);
    for (size_t i = 0; i + k <= n; i++)
        if (memcmp(buf + i, needle, k) == 0)
            return 1;
    return 0;
}

int main(int argc, char *argv[])
{
    setup_callbacks();
    scePowerSetClockFrequency(333, 333, 166);

    lm_fs_mkdirs(LUMORA_ROOT);
    lm_gfx_init();
    lm_theme_init();
    lm_lang_init();
    lm_input_init();
    lm_audio_init();
    lm_core_init(&k_system);

    char path[FS_PATH_MAX];
    char autostart[FS_PATH_MAX] = "";
    int direct = argc > 1 && argv[1] && (strncmp(argv[1], "ms0:", 4) == 0 || strncmp(argv[1], "ef0:", 4) == 0);
    const char *return_pbp = argc > 2 && argv[2] && argv[2][0] ? argv[2] : NULL;
    g_has_launcher = return_pbp != NULL;

    /* Entwickler-Hilfe: ms0:/LUMORA/autostart.txt mit einem ROM-Pfad startet das Spiel direkt. */
    if (!direct) {
        size_t n = 0;
        char *txt = lm_fs_read_all(LUMORA_ROOT "/autostart.txt", &n);
        if (txt) {
            size_t len = 0;   /* Puffer ist nicht nullterminiert */
            while (len < n && txt[len] != '\r' && txt[len] != '\n')
                len++;
            if (len > 0 && len < sizeof(autostart)) {
                memcpy(autostart, txt, len);
                autostart[len] = 0;
                direct = 1;
                /* Zweite Zeile "selftest": Pause-Menü, Speichern und Laden automatisch durchspielen. */
                if (contains(txt + len, n - len, "selftest")) {
                    static const InputStep script[] = {
                        { 150, 154, PSP_CTRL_SELECT | PSP_CTRL_START },  /* Menü öffnen */
                        { 190, 191, PSP_CTRL_DOWN },                      /* → Speichern */
                        { 220, 221, PSP_CTRL_CROSS },                     /* speichern */
                        { 520, 521, PSP_CTRL_DOWN },                      /* → Laden */
                        { 550, 551, PSP_CTRL_CROSS },                     /* laden, zurück ins Spiel */
                    };
                    lm_input_set_script(script, sizeof(script) / sizeof(script[0]));
                    lm_fs_log("[Lumora] Selbsttest aktiv\n");
                }
            }
            free(txt);
        }
    }
    const char *direct_path = autostart[0] ? autostart : (argc > 1 ? argv[1] : NULL);

    while (!g_quit_requested) {
        if (direct) {
            snprintf(path, sizeof(path), "%s", direct_path);
        } else if (!lm_screen_browser(k_system.name, path, sizeof(path))) {
            break;
        }

        if (lm_core_load(path) == 0) {
            run_game(path);
            lm_core_unload();
        } else {
            lm_screen_message(T(T_GAME_START_FAILED), T(T_DETAILS_IN_LOG));
        }
        if (direct)
            break;
    }

    lm_core_deinit();
    lm_audio_shutdown();

    /* Zurück zum Lumora-Startbildschirm (nicht bei HOME → Beenden) */
    if (return_pbp && !g_quit_requested) {
        lm_gfx_begin(C_NAVY_BOT);
        lm_theme_background(C_NAVY_TOP, C_NAVY_BOT);
        lm_text_draw(FONT_BOLD, SCR_W / 2.0f, 140, 0.8f, C_TEXT, ALIGN_CENTER, T(T_RETURNING));
        lm_gfx_end(1);
        lm_exec_homebrew(return_pbp, return_pbp, (unsigned)strlen(return_pbp) + 1);
    }
    lm_boot_note_quit();   /* HOME → Beenden: beim Autostart im XMB bleiben */
    lm_theme_shutdown();
    lm_gfx_shutdown();
    sceKernelExitGame();
    return 0;
}
