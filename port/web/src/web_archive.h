#ifndef OWW_WEB_ARCHIVE_H
#define OWW_WEB_ARCHIVE_H

#include <stdio.h>
#include <string.h>

/* One read window per immutable OPFS archive, protected by the owning archive's lock. */
typedef struct {
    size_t pos, start, used;
    unsigned char data[65536];
} webArchive_t;

/* Each WasmFS read can wait for an asynchronous Blob.slice on a different worker.
 * Fetch adjacent compressed sectors together, keeping large reads direct. */
static size_t Web_ReadArchive(webArchive_t *cache, FILE *fp, void *out, size_t size) {
    size_t pos = cache->pos;
    if (size > sizeof(cache->data)) {
        if (fseek(fp, (long)pos, SEEK_SET)) return 0;
        size = fread(out, 1, size, fp);
    } else {
        if (pos < cache->start || pos - cache->start > cache->used || size > cache->used - (pos - cache->start)) {
            if (fseek(fp, (long)pos, SEEK_SET)) return 0;
            cache->start = pos;
            cache->used = fread(cache->data, 1, sizeof(cache->data), fp);
            if (size > cache->used) size = cache->used;
        }
        memcpy(out, cache->data + (pos - cache->start), size);
    }
    cache->pos += size;
    return size;
}

#endif
