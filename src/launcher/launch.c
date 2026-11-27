/* Lumora – Spiele starten. MIT-Lizenz.
 *
 * Werte wie in ARK-5s arkMenu (PSP-Arkfive/Launcher-Menus, GPL-3.0 – nur die
 * dokumentierten Konstanten der SystemControl-API werden hier verwendet):
 *   Homebrew 0x141, ISO 0x123 (PSP Go/ef0: 0x125), PS1 (POPS) 0x144,
 *   ISO-Treiber-Index 3, PSN-Treiber-Index 0. */
#include "launch.h"

#include <psploadexec.h>
#include <psploadexec_kernel.h>
#include <pspumd.h>
#include <stdio.h>
#include <string.h>
#include <systemctrl.h>
#include <systemctrl_se.h>

#include "../platform/exec.h"
#include "../platform/fs.h"

#define RUNLEVEL_HOMEBREW    0x141
#define RUNLEVEL_HOMEBREW_GO 0x152
#define RUNLEVEL_ISO         0x123
#define RUNLEVEL_ISO_GO      0x125
#define RUNLEVEL_POPS        0x144
#define RUNLEVEL_POPS_GO     0x155
#define DRIVER_PSN           0
#define DRIVER_ISO           3
#define UMD_EBOOT_BIN        "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN"

static int is_ef0(const char *path) { return strncmp(path, "ef0", 3) == 0; }

int lm_launch_core(const char *core_pbp, const char *rom, const char *return_pbp)
{
    /* Argumente als NUL-getrennte Liste: argv[0] = Programm, argv[1] = ROM, argv[2] = Rücksprung */
    static char args[1024];
    size_t a = strlen(core_pbp) + 1, b = strlen(rom) + 1, c = strlen(return_pbp) + 1;
    if (a + b + c > sizeof(args))
        return -1;
    memcpy(args, core_pbp, a);
    memcpy(args + a, rom, b);
    memcpy(args + a + b, return_pbp, c);
    lm_fs_log("[Lumora] Starte Kern %s mit %s\n", core_pbp, rom);
    return lm_exec_homebrew(core_pbp, args, (unsigned)(a + b + c));
}

int lm_launch_psp(const PspGame *g)
{
    if (!lm_cfw_available())
        return -2;
    lm_fs_log("[Lumora] Starte PSP-Inhalt %s (%s)\n", g->path, g->category);

    struct SceKernelLoadExecVSHParam p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    int go = is_ef0(g->path);

    if (g->format != PF_PBP) {   /* ISO / CSO / ZSO über den Inferno-Treiber */
        p.key = "umdemu";
        p.argp = (void *)UMD_EBOOT_BIN;
        p.args = strlen(UMD_EBOOT_BIN) + 1;
        sctrlSESetDiscType(PSP_UMD_TYPE_GAME);
        sctrlSESetBootConfFileIndex(DRIVER_ISO);
        sctrlSESetUmdFile((char *)g->path);
        return sctrlKernelLoadExecVSHWithApitype(go ? RUNLEVEL_ISO_GO : RUNLEVEL_ISO, g->path, &p);
    }
    if (g->group == PG_PS1) {
        p.key = "pops";
        p.argp = (void *)g->path;
        p.args = strlen(g->path) + 1;
        return sctrlKernelLoadExecVSHWithApitype(go ? RUNLEVEL_POPS_GO : RUNLEVEL_POPS, g->path, &p);
    }
    if (strcmp(g->category, "EG") == 0) {   /* PSN-Spiel */
        p.key = "umdemu";
        p.argp = (void *)UMD_EBOOT_BIN;
        p.args = strlen(UMD_EBOOT_BIN) + 1;
        sctrlSESetBootConfFileIndex(DRIVER_PSN);
        sctrlSESetUmdFile("");
        return sctrlKernelLoadExecVSHWithApitype(go ? RUNLEVEL_ISO_GO : RUNLEVEL_ISO, g->path, &p);
    }
    p.key = "game";   /* Homebrew */
    p.argp = (void *)g->path;
    p.args = strlen(g->path) + 1;
    return sctrlKernelLoadExecVSHWithApitype(go ? RUNLEVEL_HOMEBREW_GO : RUNLEVEL_HOMEBREW, g->path, &p);
}
