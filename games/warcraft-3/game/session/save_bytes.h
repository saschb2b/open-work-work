#ifndef WC3_SESSION_SAVE_BYTES_H
#define WC3_SESSION_SAVE_BYTES_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* What a save file consists of (session/save_bytes.c): records as they lie in memory, the long ones without their zeros,
 * and a footer that proves the file whole. The header at its start is written raw, so that a save of any version tells
 * its version (session/g_save.c). */

#define SAVE_PACK_MIN 64 // bytes; a shorter record is written as it is, for a run's head would cost what it saves

typedef struct { uint32_t checksum, commit; } saveFooter_t; /* the last bytes of a save */

bool SavePacked(FILE *f, void const *data, size_t size);
bool LoadPacked(FILE *f, void *data, size_t size);

/* A record is read with the size it was written with: that alone says how it lies in the file. */
static inline bool SaveBytes(FILE *f, void const *data, size_t size) {
    return size < SAVE_PACK_MIN ? fwrite(data, 1, size, f) == size : SavePacked(f, data, size);
}

static inline bool LoadBytes(FILE *f, void *data, size_t size) {
    return size < SAVE_PACK_MIN ? fread(data, 1, size, f) == size : LoadPacked(f, data, size);
}

bool WriteFooter(FILE *f);     /* f is open for reading too */
bool ReadFooter(FILE *f);      /* false for a file that is cut off or changed; else f stands at its start */
bool ReadPayloadEnd(FILE *f);  /* nothing is left in f but the footer, which ReadFooter has checked */

#endif
