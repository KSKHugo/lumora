/* Lumora – minimale mmap/mprotect/munmap für Kerne, die ausführbaren Speicher
 * anfordern (z. B. PicoDrive-DRC). Auf der PSP ist Benutzerspeicher ohnehin
 * les-, schreib- und ausführbar; es genügt ausgerichteter Heap. MIT-Lizenz. */
#include <errno.h>
#include <malloc.h>
#include <stddef.h>
#include <string.h>
#include <sys/types.h>

#define LUMORA_MAP_FAILED ((void *)-1)

void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset)
{
    (void)addr; (void)prot; (void)flags; (void)offset;
    if (fd != -1 && fd != 0) {
        errno = ENODEV;   /* Datei-Mapping wird nicht unterstützt */
        return LUMORA_MAP_FAILED;
    }
    void *p = memalign(64, length);
    if (!p) {
        errno = ENOMEM;
        return LUMORA_MAP_FAILED;
    }
    memset(p, 0, length);
    return p;
}

int munmap(void *addr, size_t length)
{
    (void)length;
    free(addr);
    return 0;
}

int mprotect(void *addr, size_t len, int prot)
{
    (void)addr; (void)len; (void)prot;
    return 0;
}
