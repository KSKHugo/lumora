/* Lumora – Dateisystem-Helfer für den Memory Stick. MIT-Lizenz. */
#ifndef LUMORA_FS_H
#define LUMORA_FS_H

#include <stddef.h>

#define LUMORA_ROOT "ms0:/LUMORA"
#define FS_PATH_MAX 512

typedef struct {
    char name[256];       /* Dateiname mit Endung */
    unsigned long size;
    int tag;              /* frei verwendbar, z. B. Index des ROM-Ordners */
} FsEntry;

void lm_fs_mkdirs(const char *path);
int lm_fs_exists(const char *path);
/* Liest eine ganze Datei in einen mit malloc angelegten Puffer. */
void *lm_fs_read_all(const char *path, size_t *out_size);
int lm_fs_read_into(const char *path, void *buf, size_t size);
int lm_fs_write_all(const char *path, const void *buf, size_t size);
/* Listet Dateien, deren Endung in exts ("gba|agb|bin") vorkommt. Sortiert. tag = 0. */
int lm_fs_list(const char *dir, const char *exts, FsEntry *out, int max);
/* "ms0:/a/b/Spiel.gba" → "Spiel" */
void lm_fs_sort(FsEntry *entries, int count);
void lm_fs_stem(const char *path, char *out, size_t out_size);
void lm_fs_log(const char *fmt, ...);

#endif
