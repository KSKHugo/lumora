/* Lumora – andere PSP-Programme starten. MIT-Lizenz.
 * Mit CFW über sctrlKernelLoadExecVSHWithApitype (Homebrew-Runlevel 0x141, wie ARK-5s
 * arkMenu), sonst – etwa in PPSSPP – über sceKernelLoadExec. */
#include "exec.h"

#include <psploadexec.h>
#include <psploadexec_kernel.h>
#include <string.h>
#include <systemctrl.h>

#define RUNLEVEL_HOMEBREW    0x141
#define RUNLEVEL_HOMEBREW_GO 0x152

int lm_cfw_available(void)
{
    static int cached = -1;
    if (cached < 0)
        cached = sctrlHENGetVersion() > 0;
    return cached;
}

int lm_exec_homebrew(const char *pbp, const char *args, unsigned len)
{
    if (lm_cfw_available()) {
        struct SceKernelLoadExecVSHParam p;
        memset(&p, 0, sizeof(p));
        p.size = sizeof(p);
        p.args = len;
        p.argp = (void *)args;
        p.key = "game";
        return sctrlKernelLoadExecVSHWithApitype(strncmp(pbp, "ef0", 3) == 0 ? RUNLEVEL_HOMEBREW_GO : RUNLEVEL_HOMEBREW, pbp, &p);
    }
    SceKernelLoadExecParam p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    p.args = len;
    p.argp = (void *)args;
    return sceKernelLoadExec(pbp, &p);
}

void lm_boot_note_quit(void)
{
    if (lm_fs_exists(BOOT_TXT))
        lm_fs_write_all(LUMORA_ROOT "/boot-skip", "1\n", 2);
}

void lm_boot_note_return(void)
{
    if (lm_fs_exists(BOOT_TXT))
        lm_fs_write_all(LUMORA_ROOT "/boot-return", "1\n", 2);
}
