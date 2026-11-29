/* Lumora Boot – kleines XMB-Plugin, das Lumora nach dem Einschalten der PSP startet. MIT-Lizenz.
 *
 * Lumora trägt es in den Einstellungen selbst in ms0:/SEPLUGINS/PLUGINS.TXT ein
 * ("vsh, <Lumora-Ordner>/LUMOBOOT.PRX, on") und schreibt den Pfad seiner EBOOT nach
 * ms0:/LUMORA/boot.txt. Bei jedem Start des XMB entscheidet das Plugin:
 *   - L gehalten              → nichts tun (Autostart einmal überspringen)
 *   - ms0:/LUMORA/boot-skip   → Lumora wurde beendet: XMB bleibt, Marke wird gelöscht
 *   - ms0:/LUMORA/boot-return → ein aus Lumora gestartetes PSP-Spiel wurde beendet: Lumora starten
 *   - sonst nur kurz nach dem Einschalten (Systemzeit < BOOT_WINDOW) Lumora starten.
 * Jede Entscheidung steht in ms0:/LUMORA/boot.log. */
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <psploadexec_kernel.h>
#include <string.h>
#include <systemctrl.h>

PSP_MODULE_INFO("LumoraBoot", PSP_MODULE_USER, 1, 0);

#define ROOT        "ms0:/LUMORA"
#define BOOT_WINDOW 120   /* Sekunden nach dem Einschalten */

static int exists(const char *p)
{
    SceIoStat st;
    return sceIoGetstat(p, &st) >= 0;
}

static void put(char *dst, int *n, int max, const char *s)
{
    while (*s && *n < max - 1)
        dst[(*n)++] = *s++;
    dst[*n] = 0;
}

static void put_num(char *dst, int *n, int max, unsigned v)
{
    char tmp[12];
    int k = 0;
    do { tmp[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
    while (k > 0 && *n < max - 1)
        dst[(*n)++] = tmp[--k];
    dst[*n] = 0;
}

static void log_line(unsigned secs, const char *what)
{
    char line[160];
    int n = 0;
    put(line, &n, sizeof(line), "[Boot] ");
    put_num(line, &n, sizeof(line), secs);
    put(line, &n, sizeof(line), " s nach dem Einschalten: ");
    put(line, &n, sizeof(line), what);
    put(line, &n, sizeof(line), "\n");
    SceUID fd = sceIoOpen(ROOT "/boot.log", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, line, n);
        sceIoClose(fd);
    }
}

static int boot_thread(SceSize args, void *argp)
{
    (void)args; (void)argp;
    /* Dem XMB Zeit zum Hochfahren geben und dabei auf L achten. */
    sceCtrlSetSamplingCycle(0);
    int skip_key = 0;
    for (int i = 0; i < 30; i++) {
        SceCtrlData pad;
        if (sceCtrlPeekBufferPositive(&pad, 1) > 0 && (pad.Buttons & PSP_CTRL_LTRIGGER))
            skip_key = 1;
        sceKernelDelayThread(50 * 1000);
    }
    unsigned secs = (unsigned)(sceKernelGetSystemTimeWide() / 1000000);

    char pbp[256];
    int len = -1;
    SceUID fd = sceIoOpen(ROOT "/boot.txt", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        len = sceIoRead(fd, pbp, sizeof(pbp) - 1);
        sceIoClose(fd);
    }
    if (len <= 0) {
        log_line(secs, "kein boot.txt, nichts zu tun");
        return sceKernelExitDeleteThread(0);
    }
    pbp[len] = 0;
    for (int i = 0; i < len; i++)
        if (pbp[i] == '\r' || pbp[i] == '\n') { pbp[i] = 0; break; }

    if (skip_key) {
        log_line(secs, "L gehalten, Autostart übersprungen");
        return sceKernelExitDeleteThread(0);
    }
    if (exists(ROOT "/boot-skip")) {
        sceIoRemove(ROOT "/boot-skip");
        sceIoRemove(ROOT "/boot-return");
        log_line(secs, "Lumora wurde beendet, XMB bleibt");
        return sceKernelExitDeleteThread(0);
    }
    int ret = exists(ROOT "/boot-return");
    if (ret)
        sceIoRemove(ROOT "/boot-return");
    if (!ret && secs > BOOT_WINDOW) {
        log_line(secs, "nicht direkt nach dem Einschalten, XMB bleibt");
        return sceKernelExitDeleteThread(0);
    }
    if (!exists(pbp)) {
        log_line(secs, "Lumora-EBOOT fehlt");
        return sceKernelExitDeleteThread(0);
    }
    log_line(secs, ret ? "zurück zu Lumora nach dem Spiel" : "starte Lumora");

    struct SceKernelLoadExecVSHParam p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    p.args = strlen(pbp) + 1;
    p.argp = pbp;
    p.key = "game";
    sctrlKernelLoadExecVSHWithApitype(strncmp(pbp, "ef0", 3) == 0 ? 0x152 : 0x141, pbp, &p);
    return sceKernelExitDeleteThread(0);
}

int module_start(SceSize args, void *argp)
{
    (void)args; (void)argp;
    SceUID th = sceKernelCreateThread("lumora_boot", boot_thread, 0x30, 0x1000, 0, NULL);
    if (th >= 0)
        sceKernelStartThread(th, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp)
{
    (void)args; (void)argp;
    return 0;
}
