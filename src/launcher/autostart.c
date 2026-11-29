/* Lumora – Autostart beim Einschalten der PSP. MIT-Lizenz.
 *
 * Einschalten: Zeile "vsh, <Lumora-Ordner>/LUMOBOOT.PRX, on" in <Gerät>:/SEPLUGINS/PLUGINS.TXT
 * (ARK-5 lädt sie beim Start des XMB) und Pfad der Lumora-EBOOT nach ms0:/LUMORA/boot.txt.
 * Ausschalten: Zeile entfernen, boot.txt löschen. Andere Einträge bleiben unverändert. */
#include "autostart.h"

#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "../platform/exec.h"
#include "../platform/fs.h"

#define PLUGIN_NAME "LUMOBOOT.PRX"

static void plugins_path(const char *self_pbp, char *out, size_t n)
{
    /* Gerät der Lumora-EBOOT (ms0: oder ef0: auf der PSP Go) */
    const char *dev = strncmp(self_pbp, "ef0", 3) == 0 ? "ef0:" : "ms0:";
    snprintf(out, n, "%s/SEPLUGINS/PLUGINS.TXT", dev);
}

static int line_is_ours(const char *line, size_t len)
{
    for (size_t i = 0; i + sizeof(PLUGIN_NAME) - 1 <= len; i++)
        if (strncasecmp(line + i, PLUGIN_NAME, sizeof(PLUGIN_NAME) - 1) == 0)
            return 1;
    return 0;
}

static int line_is_on(const char *line, size_t len)
{
    /* letztes Feld nach dem letzten Komma: "on" oder "1" */
    const char *c = NULL;
    for (size_t i = 0; i < len; i++)
        if (line[i] == ',') c = line + i;
    if (!c)
        return 0;
    c++;
    while (c < line + len && (*c == ' ' || *c == '\t')) c++;
    return (line + len - c >= 2 && strncasecmp(c, "on", 2) == 0) || (c < line + len && *c == '1');
}

int lm_autostart_supported(const char *base_dir)
{
    char prx[FS_PATH_MAX];
    snprintf(prx, sizeof(prx), "%s/" PLUGIN_NAME, base_dir);
    return lm_cfw_available() && lm_fs_exists(prx);
}

int lm_autostart_enabled(const char *self_pbp)
{
    char path[64];
    plugins_path(self_pbp, path, sizeof(path));
    size_t n = 0;
    char *buf = lm_fs_read_all(path, &n);
    if (!buf)
        return 0;
    int on = 0;
    for (char *p = buf, *end = buf + n; p < end;) {
        char *nl = memchr(p, '\n', (size_t)(end - p));
        size_t len = nl ? (size_t)(nl - p) : (size_t)(end - p);
        while (len && (p[len - 1] == '\r' || p[len - 1] == ' ')) len--;
        if (line_is_ours(p, len) && line_is_on(p, len))
            on = 1;
        p = nl ? nl + 1 : end;
    }
    free(buf);
    return on && lm_fs_exists(BOOT_TXT);
}

int lm_autostart_set(int on, const char *self_pbp, const char *base_dir)
{
    char path[64];
    plugins_path(self_pbp, path, sizeof(path));
    size_t n = 0;
    char *buf = lm_fs_read_all(path, &n);

    /* Bestehende Datei ohne unsere Zeilen übernehmen, Zeilenende-Stil beibehalten. */
    size_t cap = n + FS_PATH_MAX + 64;
    char *out = malloc(cap);
    if (!out) {
        free(buf);
        return -1;
    }
    size_t k = 0;
    const char *eol = "\n";
    if (buf) {
        if (memchr(buf, '\r', n))
            eol = "\r\n";
        for (char *p = buf, *end = buf + n; p < end;) {
            char *nl = memchr(p, '\n', (size_t)(end - p));
            size_t len = nl ? (size_t)(nl - p + 1) : (size_t)(end - p);
            if (!line_is_ours(p, len)) {
                memcpy(out + k, p, len);
                k += len;
                if (!nl) { memcpy(out + k, eol, strlen(eol)); k += strlen(eol); }
            }
            p += len;
        }
        free(buf);
    }
    if (on)
        k += (size_t)snprintf(out + k, cap - k, "vsh, %s/" PLUGIN_NAME ", on%s", base_dir, eol);

    char dir[64];
    snprintf(dir, sizeof(dir), "%.4s/SEPLUGINS", path);
    lm_fs_mkdirs(dir);
    int rc = lm_fs_write_all(path, out, k);
    free(out);
    if (rc != 0)
        return -1;

    if (on) {
        char line[FS_PATH_MAX + 2];
        int len = snprintf(line, sizeof(line), "%s\n", self_pbp);
        rc = lm_fs_write_all(BOOT_TXT, line, (size_t)len);
    } else {
        sceIoRemove(BOOT_TXT);
        sceIoRemove(LUMORA_ROOT "/boot-skip");
        sceIoRemove(LUMORA_ROOT "/boot-return");
    }
    lm_fs_log("[Lumora] Autostart %s (%s)\n", on ? "eingeschaltet" : "ausgeschaltet", path);
    return rc;
}
