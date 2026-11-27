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

/* Pause-Menü: SELECT + START gleichzeitig (HOME gehört dem Betriebssystem). */
#define MENU_COMBO (PSP_CTRL_SELECT | PSP_CTRL_START)

static void run_game(const char *path)
{
    char title[256];
    lm_fs_stem(path, title, sizeof(title));
    lm_input_wait_release();
    lm_core_osd("SELECT + START: Menü", 180);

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

    while (!g_quit_requested) {
        if (quit_after > 0 && ++frames >= quit_after) {
            lm_fs_log("[Lumora] Selbsttest: Spiel nach %d Frames beendet\n", frames);
            break;
        }
        lm_input_update();
        if ((lm_input_held() & MENU_COMBO) == MENU_COMBO && (lm_input_pressed() & MENU_COMBO)) {
            if (lm_screen_pause(title) == PAUSE_QUIT_GAME)
                break;
            lm_audio_clear();
            continue;
        }

        lm_core_run_frame();
        lm_core_osd_tick();
        lm_theme_tick();

        lm_gfx_begin(RGB(0, 0, 0));
        draw_game_frame(0xFFFFFFFF);
        if (lm_core_osd_text())
            lm_theme_toast(lm_core_osd_text());
        lm_gfx_end(1);
    }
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
            lm_screen_message("Spiel konnte nicht gestartet werden", "Details stehen in ms0:/LUMORA/lumora.log");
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
        lm_text_draw(FONT_BOLD, SCR_W / 2.0f, 140, 0.8f, C_TEXT, ALIGN_CENTER, "Zurück zu Lumora …");
        lm_gfx_end(1);
        lm_exec_homebrew(return_pbp, return_pbp, (unsigned)strlen(return_pbp) + 1);
    }
    lm_theme_shutdown();
    lm_gfx_shutdown();
    sceKernelExitGame();
    return 0;
}
