/* Lumora – PSP- und PS1-Spiele auf dem Memory Stick finden und ihre Metadaten lesen. MIT-Lizenz. */
#include "pspcontent.h"

#include <pspiofilemgr.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>

#define SECTOR 2048

/* ---------------------------------------------------------------- Sektor-Leser für ISO und CSO */

typedef struct {
    SceUID fd;
    PspFormat format;
    uint32_t *index;       /* CSO: Blockindex */
    uint32_t blocks;
    int align;
    uint8_t *cbuf;         /* CSO: Puffer für komprimierte Blöcke */
} Disc;

static int disc_open(Disc *d, const char *path, PspFormat f)
{
    memset(d, 0, sizeof(*d));
    d->format = f;
    d->fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (d->fd < 0)
        return -1;
    if (f != PF_CSO)
        return 0;

    uint8_t hdr[24];
    if (sceIoRead(d->fd, hdr, sizeof(hdr)) != sizeof(hdr) || memcmp(hdr, "CISO", 4) != 0)
        return -1;
    uint64_t total = 0;
    memcpy(&total, hdr + 8, 8);
    uint32_t bs = 0;
    memcpy(&bs, hdr + 16, 4);
    if (bs != SECTOR)
        return -1;
    d->blocks = (uint32_t)(total / SECTOR);
    d->align = hdr[21];
    /* Nur der Anfang des Index wird gebraucht (Metadaten liegen weit vorne), aber
     * Dateien können irgendwo liegen – daher den ganzen Index laden. */
    size_t isz = (d->blocks + 1) * sizeof(uint32_t);
    d->index = malloc(isz);
    d->cbuf = malloc(SECTOR * 2);
    if (!d->index || !d->cbuf)
        return -1;
    sceIoLseek(d->fd, 24, PSP_SEEK_SET);
    if (sceIoRead(d->fd, d->index, isz) != (int)isz)
        return -1;
    return 0;
}

static void disc_close(Disc *d)
{
    if (d->fd >= 0)
        sceIoClose(d->fd);
    free(d->index);
    free(d->cbuf);
    d->fd = -1;
}

static int disc_read_sector(Disc *d, uint32_t lba, uint8_t *out)
{
    if (d->format == PF_ISO) {
        sceIoLseek(d->fd, (SceOff)lba * SECTOR, PSP_SEEK_SET);
        return sceIoRead(d->fd, out, SECTOR) == SECTOR ? 0 : -1;
    }
    if (lba >= d->blocks)
        return -1;
    uint32_t a = d->index[lba], b = d->index[lba + 1];
    int plain = (a & 0x80000000u) != 0;
    SceOff pos = (SceOff)(a & 0x7FFFFFFFu) << d->align;
    SceOff end = (SceOff)(b & 0x7FFFFFFFu) << d->align;
    int len = (int)(end - pos);
    if (len <= 0 || len > SECTOR * 2)
        len = SECTOR * 2;
    sceIoLseek(d->fd, pos, PSP_SEEK_SET);
    if (plain)
        return sceIoRead(d->fd, out, SECTOR) == SECTOR ? 0 : -1;
    int n = sceIoRead(d->fd, d->cbuf, len);
    if (n <= 0)
        return -1;
    z_stream z;
    memset(&z, 0, sizeof(z));
    if (inflateInit2(&z, -15) != Z_OK)
        return -1;
    z.next_in = d->cbuf;
    z.avail_in = (uInt)n;
    z.next_out = out;
    z.avail_out = SECTOR;
    int rc = inflate(&z, Z_FINISH);
    inflateEnd(&z);
    return (rc == Z_STREAM_END || z.avail_out == 0) ? 0 : -1;
}

/* Liest len Bytes ab Sektor lba in einen malloc-Puffer. */
static void *disc_read_extent(Disc *d, uint32_t lba, uint32_t len)
{
    if (len == 0 || len > 2 * 1024 * 1024)
        return NULL;
    uint8_t *buf = malloc(((len + SECTOR - 1) / SECTOR) * SECTOR);
    if (!buf)
        return NULL;
    for (uint32_t off = 0; off < len; off += SECTOR) {
        if (disc_read_sector(d, lba + off / SECTOR, buf + off) != 0) {
            free(buf);
            return NULL;
        }
    }
    return buf;
}

/* ISO 9660: Eintrag "name" in einem Verzeichnis (lba, size) suchen. */
static int iso_find(Disc *d, uint32_t dir_lba, uint32_t dir_size, const char *name, uint32_t *lba, uint32_t *size)
{
    uint8_t sec[SECTOR];
    size_t nlen = strlen(name);
    for (uint32_t off = 0; off < dir_size; off += SECTOR) {
        if (disc_read_sector(d, dir_lba + off / SECTOR, sec) != 0)
            return -1;
        for (int p = 0; p < SECTOR;) {
            uint8_t rl = sec[p];
            if (rl == 0)
                break;   /* Rest des Sektors ist leer */
            uint8_t fl = sec[p + 32];
            const char *fn = (const char *)&sec[p + 33];
            if (fl >= nlen && strncasecmp(fn, name, nlen) == 0 && (fl == nlen || fn[nlen] == ';')) {
                memcpy(lba, &sec[p + 2], 4);
                memcpy(size, &sec[p + 10], 4);
                return 0;
            }
            p += rl;
        }
    }
    return -1;
}

static int iso_locate(Disc *d, const char *file, uint32_t *lba, uint32_t *size)
{
    uint8_t pvd[SECTOR];
    if (disc_read_sector(d, 16, pvd) != 0 || memcmp(pvd + 1, "CD001", 5) != 0)
        return -1;
    uint32_t root_lba, root_size, dir_lba, dir_size;
    memcpy(&root_lba, pvd + 156 + 2, 4);
    memcpy(&root_size, pvd + 156 + 10, 4);
    if (iso_find(d, root_lba, root_size, "PSP_GAME", &dir_lba, &dir_size) != 0)
        return -1;
    return iso_find(d, dir_lba, dir_size, file, lba, size);
}

/* ---------------------------------------------------------------- PBP */

static int pbp_section(SceUID fd, int which, uint32_t *off, uint32_t *len)
{
    uint8_t hdr[40];
    sceIoLseek(fd, 0, PSP_SEEK_SET);
    if (sceIoRead(fd, hdr, 40) != 40 || memcmp(hdr, "\0PBP", 4) != 0)
        return -1;
    uint32_t o[8];
    memcpy(o, hdr + 8, sizeof(o));
    *off = o[which];
    *len = o[which + 1] - o[which];
    return 0;
}

static void *pbp_read(const char *path, int which, size_t *len)
{
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0)
        return NULL;
    uint32_t off, n;
    void *buf = NULL;
    if (pbp_section(fd, which, &off, &n) == 0 && n > 0 && n < 2 * 1024 * 1024) {
        buf = malloc(n);
        sceIoLseek(fd, off, PSP_SEEK_SET);
        if (buf && sceIoRead(fd, buf, n) != (int)n) {
            free(buf);
            buf = NULL;
        }
        if (len)
            *len = n;
    }
    sceIoClose(fd);
    return buf;
}

/* ---------------------------------------------------------------- PARAM.SFO */

static void sfo_get(const uint8_t *sfo, size_t len, const char *key, char *out, size_t out_size)
{
    out[0] = 0;
    if (len < 20 || memcmp(sfo, "\0PSF", 4) != 0)
        return;
    uint32_t key_tab, data_tab, count;
    memcpy(&key_tab, sfo + 8, 4);
    memcpy(&data_tab, sfo + 12, 4);
    memcpy(&count, sfo + 16, 4);
    for (uint32_t i = 0; i < count && 20 + (i + 1) * 16 <= len; i++) {
        const uint8_t *e = sfo + 20 + i * 16;
        uint16_t koff;
        uint32_t dlen, doff;
        memcpy(&koff, e, 2);
        memcpy(&dlen, e + 4, 4);
        memcpy(&doff, e + 12, 4);
        if (key_tab + koff >= len || data_tab + doff + dlen > len)
            continue;
        if (strcmp((const char *)sfo + key_tab + koff, key) == 0) {
            size_t n = dlen < out_size - 1 ? dlen : out_size - 1;
            memcpy(out, sfo + data_tab + doff, n);
            out[n] = 0;
            return;
        }
    }
}

static void fill_from_sfo(PspGame *g, const uint8_t *sfo, size_t len)
{
    sfo_get(sfo, len, "TITLE", g->title, sizeof(g->title));
    sfo_get(sfo, len, "DISC_ID", g->disc_id, sizeof(g->disc_id));
    sfo_get(sfo, len, "CATEGORY", g->category, sizeof(g->category));
}

/* ---------------------------------------------------------------- Suche */

static int ends_with(const char *s, const char *ext)
{
    size_t a = strlen(s), b = strlen(ext);
    return a >= b && strcasecmp(s + a - b, ext) == 0;
}

static void title_from_filename(PspGame *g)
{
    const char *slash = strrchr(g->path, '/');
    snprintf(g->title, sizeof(g->title), "%s", slash ? slash + 1 : g->path);
    char *dot = strrchr(g->title, '.');
    if (dot)
        *dot = 0;
}

static void add_disc(PspGame *g, const char *path, PspFormat f, unsigned long size)
{
    memset(g, 0, sizeof(*g));
    snprintf(g->path, sizeof(g->path), "%s", path);
    g->format = f;
    g->size = size;
    g->group = PG_PSP;
    if (f != PF_ZSO) {
        Disc d;
        uint32_t lba, len;
        if (disc_open(&d, path, f) == 0 && iso_locate(&d, "PARAM.SFO", &lba, &len) == 0) {
            uint8_t *sfo = disc_read_extent(&d, lba, len);
            if (sfo) {
                fill_from_sfo(g, sfo, len);
                free(sfo);
            }
        }
        disc_close(&d);
    }
    if (!g->title[0])
        title_from_filename(g);
}

static int scan_iso_dir(const char *dir, PspGame *out, int count, int max, int depth)
{
    SceUID dd = sceIoDopen(dir);
    if (dd < 0)
        return count;
    SceIoDirent e;
    memset(&e, 0, sizeof(e));
    while (count < max && sceIoDread(dd, &e) > 0) {
        char path[256];
        if (e.d_name[0] == '.') {
            memset(&e, 0, sizeof(e));
            continue;
        }
        snprintf(path, sizeof(path), "%s/%s", dir, e.d_name);
        if (FIO_S_ISDIR(e.d_stat.st_mode)) {
            if (depth == 0)
                count = scan_iso_dir(path, out, count, max, 1);   /* ARK-Kategorien */
        } else if (ends_with(e.d_name, ".iso")) {
            add_disc(&out[count++], path, PF_ISO, (unsigned long)e.d_stat.st_size);
        } else if (ends_with(e.d_name, ".cso")) {
            add_disc(&out[count++], path, PF_CSO, (unsigned long)e.d_stat.st_size);
        } else if (ends_with(e.d_name, ".zso")) {
            add_disc(&out[count++], path, PF_ZSO, (unsigned long)e.d_stat.st_size);
        }
        memset(&e, 0, sizeof(e));
    }
    sceIoDclose(dd);
    return count;
}

static int scan_game_dir(const char *dir, PspGame *out, int count, int max)
{
    SceUID dd = sceIoDopen(dir);
    if (dd < 0)
        return count;
    SceIoDirent e;
    memset(&e, 0, sizeof(e));
    while (count < max && sceIoDread(dd, &e) > 0) {
        if (e.d_name[0] == '.' || !FIO_S_ISDIR(e.d_stat.st_mode) || strncasecmp(e.d_name, "LUMORA", 6) == 0) {
            memset(&e, 0, sizeof(e));
            continue;
        }
        PspGame *g = &out[count];
        memset(g, 0, sizeof(*g));
        snprintf(g->path, sizeof(g->path), "%s/%s/EBOOT.PBP", dir, e.d_name);
        SceIoStat st;
        if (sceIoGetstat(g->path, &st) >= 0) {
            size_t len = 0;
            uint8_t *sfo = pbp_read(g->path, 0, &len);
            if (sfo) {
                fill_from_sfo(g, sfo, len);
                free(sfo);
            }
            if (!g->title[0])
                snprintf(g->title, sizeof(g->title), "%s", e.d_name);
            g->format = PF_PBP;
            g->size = (unsigned long)st.st_size;
            g->group = strcmp(g->category, "ME") == 0 ? PG_PS1
                     : (strcmp(g->category, "EG") == 0 || strcmp(g->category, "UG") == 0) ? PG_PSP
                     : PG_HOMEBREW;
            count++;
        }
        memset(&e, 0, sizeof(e));
    }
    sceIoDclose(dd);
    return count;
}

static int cmp_game(const void *a, const void *b)
{
    return strcasecmp(((const PspGame *)a)->title, ((const PspGame *)b)->title);
}

int pc_scan(PspGame *out, int max)
{
    int n = scan_iso_dir("ms0:/ISO", out, 0, max, 0);
    n = scan_game_dir("ms0:/PSP/GAME", out, n, max);
    qsort(out, n, sizeof(PspGame), cmp_game);
    return n;
}

void *pc_load_png(const PspGame *g, int which, size_t *len)
{
    if (g->format == PF_PBP)
        return pbp_read(g->path, which ? 4 : 1, len);   /* 1 = ICON0, 4 = PIC1 */
    if (g->format == PF_ZSO)
        return NULL;
    Disc d;
    void *buf = NULL;
    uint32_t lba, n;
    if (disc_open(&d, g->path, g->format) == 0 && iso_locate(&d, which ? "PIC1.PNG" : "ICON0.PNG", &lba, &n) == 0) {
        buf = disc_read_extent(&d, lba, n);
        if (buf && len)
            *len = n;
    }
    disc_close(&d);
    return buf;
}

const char *pc_format_name(PspFormat f)
{
    switch (f) {
    case PF_ISO: return "ISO";
    case PF_CSO: return "CSO";
    case PF_ZSO: return "ZSO";
    default:     return "PBP";
    }
}
