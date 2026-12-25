/* sv_media.h — the pools of names in the configstrings: models, pictures, sounds and fonts by number (sv_media.c). */
#ifndef SV_MEDIA_H
#define SV_MEDIA_H

#include "game.h"

#define BZ_MEDIA_LISTS 2048 // lists of names per pool, a power of two: a lookup passes two of the 4,000 sounds of a map

/* The names of each pool by what they are called, a part of struct server: lists of configstring numbers by hash. It
 * holds numbers only and compares the strings themselves. */
typedef struct {
    uint16_t first[GAME_MEDIA_KINDS][BZ_MEDIA_LISTS]; /* 0 ends a list: configstring 0 is no name of a pool */
    uint16_t next[MAX_CONFIGSTRINGS];
    uint16_t known[GAME_MEDIA_KINDS]; /* the pool's entries 1 to this one are in the lists */
} mediaIndex_t;

int SV_RegisterMedia(gameMediaRequest_t const *request);

static inline int SV_ModelIndex(cstring_t name) {
    return SV_RegisterMedia(&(gameMediaRequest_t){ .kind = GAME_MEDIA_MODEL, .name = name });
}
static inline int SV_ImageIndex(cstring_t name) {
    return SV_RegisterMedia(&(gameMediaRequest_t){ .kind = GAME_MEDIA_IMAGE, .name = name });
}
static inline int SV_SoundIndexAlias(cstring_t name, cstring_t alias) {
    return SV_RegisterMedia(&(gameMediaRequest_t){ .kind = GAME_MEDIA_SOUND, .name = name, .sound_alias = alias });
}
static inline int SV_SoundIndex(cstring_t name) { return SV_SoundIndexAlias(name, NULL); }
static inline int SV_FontIndex(cstring_t name, uint32_t size) {
    return SV_RegisterMedia(&(gameMediaRequest_t){ .kind = GAME_MEDIA_FONT, .name = name, .font_size = size });
}

#endif
