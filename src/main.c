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
#include <pspkernel.h>
#include <psppower.h>
#include <stdio.h>
#include <string.h>

#include "core/core.h"
#include "platform/audio.h"
#include "platform/fs.h"
#include "platform/gfx.h"
#include "platform/input.h"
#include "ui/screens.h"
#include "ui/theme.h"

PSP_MODULE_INFO(LUMORA_MODULE_NAME, PSP_MODULE_USER, 0, 1);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(1024);
PSP_HEAP_SIZE_KB(-2048);

volatile int g_quit_requested;

static const LumoraSystem k_system = { LUMORA_SYSTEM_ID, LUMORA_SYSTEM_NAME };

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
    fs_stem(path, title, sizeof(title));
    input_wait_release();
    core_osd("SELECT + START: Menü", 180);

    while (!g_quit_requested) {
        input_update();
        if ((input_held() & MENU_COMBO) == MENU_COMBO && (input_pressed() & MENU_COMBO)) {
            if (screen_pause(title) == PAUSE_QUIT_GAME)
                break;
            audio_clear();
            continue;
        }

        core_run_frame();
        core_osd_tick();
        theme_tick();

        gfx_begin(RGB(0, 0, 0));
        draw_game_frame(0xFFFFFFFF);
        if (core_osd_text())
            theme_toast(core_osd_text());
        gfx_end(1);
    }
}

/* ---------------------------------------------------------------- main */

int main(int argc, char *argv[])
{
    setup_callbacks();
    scePowerSetClockFrequency(333, 333, 166);

    fs_mkdirs(LUMORA_ROOT);
    gfx_init();
    theme_init();
    input_init();
    audio_init();
    core_init(&k_system);

    char path[FS_PATH_MAX];
    int direct = argc > 1 && argv[1] && strncmp(argv[1], "ms0:", 4) == 0;

    while (!g_quit_requested) {
        if (direct) {
            snprintf(path, sizeof(path), "%s", argv[1]);
        } else if (!screen_browser(k_system.name, path, sizeof(path))) {
            break;
        }

        if (core_load(path) == 0) {
            run_game(path);
            core_unload();
        } else {
            screen_message("Spiel konnte nicht gestartet werden", "Details stehen in ms0:/LUMORA/lumora.log");
        }
        if (direct)
            break;
    }

    core_deinit();
    audio_shutdown();
    theme_shutdown();
    gfx_shutdown();
    sceKernelExitGame();
    return 0;
}
