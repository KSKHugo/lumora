/* Lumora – Dateisystem-Helfer für den Memory Stick. MIT-Lizenz. */
#include "fs.h"

#include <ctype.h>
#include <pspiofilemgr.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

void lm_fs_mkdirs(const char *path)
{
    char tmp[FS_PATH_MAX];
    snprintf(tmp, sizeof(tmp), "%s", path);
    /* "ms0:/" überspringen */
    char *p = strchr(tmp, '/');
    if (!p)
        return;
    for (p = p + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            sceIoMkdir(tmp, 0777);
            *p = '/';
        }
    }
    sceIoMkdir(tmp, 0777);
}

int lm_fs_exists(const char *path)
{
    SceIoStat st;
    return sceIoGetstat(path, &st) >= 0;
}

void *lm_fs_read_all(const char *path, size_t *out_size)
{
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0)
        return NULL;
    SceOff size = sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoLseek(fd, 0, PSP_SEEK_SET);
    void *buf = size > 0 ? malloc((size_t)size) : NULL;
    if (buf && sceIoRead(fd, buf, (SceSize)size) != size) {
        free(buf);
        buf = NULL;
    }
    sceIoClose(fd);
    if (buf && out_size)
        *out_size = (size_t)size;
    return buf;
}

int lm_fs_read_into(const char *path, void *buf, size_t size)
{
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0)
        return -1;
    int n = sceIoRead(fd, buf, size);
    sceIoClose(fd);
    return n;
}

int lm_fs_write_all(const char *path, const void *buf, size_t size)
{
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0)
        return -1;
    int n = sceIoWrite(fd, buf, size);
    sceIoClose(fd);
    return n == (int)size ? 0 : -1;
}

static int ext_allowed(const char *name, const char *exts)
{
    const char *dot = strrchr(name, '.');
    if (!dot || !exts || !*exts)
        return 0;
    dot++;
    size_t len = strlen(dot);
    const char *p = exts;
    while (*p) {
        const char *bar = strchr(p, '|');
        size_t n = bar ? (size_t)(bar - p) : strlen(p);
        if (n == len && strncasecmp(p, dot, n) == 0)
            return 1;
        if (!bar)
            break;
        p = bar + 1;
    }
    return 0;
}

static int cmp_entry(const void *a, const void *b)
{
    return strcasecmp(((const FsEntry *)a)->name, ((const FsEntry *)b)->name);
}

int lm_fs_list(const char *dir, const char *exts, FsEntry *out, int max)
{
    SceUID d = sceIoDopen(dir);
    if (d < 0)
        return 0;
    int count = 0;
    SceIoDirent ent;
    memset(&ent, 0, sizeof(ent));
    while (count < max && sceIoDread(d, &ent) > 0) {
        if (FIO_S_ISREG(ent.d_stat.st_mode) && ent.d_name[0] != '.' && ext_allowed(ent.d_name, exts)) {
            snprintf(out[count].name, sizeof(out[count].name), "%s", ent.d_name);
            out[count].size = (unsigned long)ent.d_stat.st_size;
            out[count].tag = 0;
            count++;
        }
        memset(&ent, 0, sizeof(ent));
    }
    sceIoDclose(d);
    qsort(out, count, sizeof(FsEntry), cmp_entry);
    return count;
}

void lm_fs_sort(FsEntry *entries, int count)
{
    qsort(entries, count, sizeof(FsEntry), cmp_entry);
}

void lm_fs_stem(const char *path, char *out, size_t out_size)
{
    const char *slash = strrchr(path, '/');
    const char *name = slash ? slash + 1 : path;
    snprintf(out, out_size, "%s", name);
    char *dot = strrchr(out, '.');
    if (dot && dot != out)
        *dot = 0;
}

void lm_fs_log(const char *fmt, ...)
{
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    if (n > (int)sizeof(line) - 1)
        n = sizeof(line) - 1;
    SceUID fd = sceIoOpen(LUMORA_ROOT "/lumora.log", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_APPEND, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, line, n);
        sceIoClose(fd);
    }
}
