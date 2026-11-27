/* Lumora – Dateisystem-Helfer für den Memory Stick. MIT-Lizenz. */
#ifndef LUMORA_FS_H
#define LUMORA_FS_H

#include <stddef.h>

#define LUMORA_ROOT "ms0:/LUMORA"
#define FS_PATH_MAX 512

typedef struct {
    char name[256];       /* Dateiname mit Endung */
    unsigned long size;
} FsEntry;

void fs_mkdirs(const char *path);
int fs_exists(const char *path);
/* Liest eine ganze Datei in einen mit malloc angelegten Puffer. */
void *fs_read_all(const char *path, size_t *out_size);
int fs_read_into(const char *path, void *buf, size_t size);
int fs_write_all(const char *path, const void *buf, size_t size);
/* Listet Dateien, deren Endung in exts ("gba|agb|bin") vorkommt. Sortiert. */
int fs_list(const char *dir, const char *exts, FsEntry *out, int max);
/* "ms0:/a/b/Spiel.gba" → "Spiel" */
void fs_stem(const char *path, char *out, size_t out_size);
void fs_log(const char *fmt, ...);

#endif
