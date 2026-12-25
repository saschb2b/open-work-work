/*
 * sv_media.c — The pools of names: every model, picture, sound and font a game may show or play is a configstring, and
 * the game and its clients name it by number.
 *
 * A game names all that its map can bring while the map loads (gameMediaRequest_t.later), some thousand names, and asks
 * for the number of many of them again and again while it runs. A lookup compared every name of the pool, 256 bytes each;
 * now it goes by hash.
 */
#include "server.h"

#include <ctype.h>

/* Where each kind's names are. */
static struct {
    uint32_t start, size;
    cstring_t what;
} const media_pools[GAME_MEDIA_KINDS] = {
    [GAME_MEDIA_MODEL] = { CS_MODELS, MAX_MODELS, "model" },
    [GAME_MEDIA_IMAGE] = { CS_IMAGES, MAX_IMAGES, "picture" },
    [GAME_MEDIA_SOUND] = { CS_SOUNDS, MAX_SOUNDS, "sound" },
    [GAME_MEDIA_FONT] = { CS_FONTS, MAX_FONTSTYLES, "font" },
};

/* The list a name belongs in: FNV-1a without regard to case, since scripts and tables spell one file in several ways. */
static uint16_t *SV_MediaList(gameMediaKind_t kind, cstring_t name) {
    uint32_t hash = 2166136261u;
    for (; *name; name++) hash = (hash ^ (uint32_t)tolower((unsigned char)*name)) * 16777619u;
    return &sv.media.first[kind][(hash ^ hash >> 16) & (BZ_MEDIA_LISTS - 1)];
}

/* Puts the pool's entries behind the last known one into the lists. A pool without its first entry is empty: a test
 * may have cleared it. */
static void SV_IndexMedia(gameMediaKind_t kind) {
    uint32_t const start = media_pools[kind].start;
    if (!*sv.configstrings[start + 1]) {
        sv.media.known[kind] = 0;
        memset(sv.media.first[kind], 0, sizeof(sv.media.first[kind]));
    }
    for (uint32_t i; (i = sv.media.known[kind] + 1u) < media_pools[kind].size && *sv.configstrings[start + i];) {
        uint16_t *list = SV_MediaList(kind, sv.configstrings[start + i]);
        sv.media.next[start + i] = *list, *list = (uint16_t)(start + i);
        sv.media.known[kind] = (uint16_t)i;
    }
}

/* A model's file in the archives: they hold the .mdx of the .mdl that scripts and tables name, and of a bare name. */
static void SV_ModelFile(string_t name, size_t size) {
    string_t base = name, ext;
    for (string_t at = name; *at; at++) if (*at == '\\' || *at == '/') base = at + 1;
    ext = strrchr(base, '.');
    if (!ext) ext = name + strlen(name);
    else if (strcasecmp(ext, ".mdl") && strcasecmp(ext, ".mdx")) return;
    if (ext + sizeof(".mdx") <= name + size) memcpy(ext, ".mdx", sizeof(".mdx"));
}

/* The number of a file in its pool, which it joins when it is new; 0 for no name or a full pool. A sound also goes by an
 * alias, which no client is told: one file may be a variant of several sounds, each with its own policy. */
int SV_RegisterMedia(gameMediaRequest_t const *request) {
    gameMediaKind_t const kind = request->kind;
    uint32_t const start = media_pools[kind].start;
    cstring_t const alias = kind == GAME_MEDIA_SOUND && request->sound_alias ? request->sound_alias : "";
    PATHSTR name; /* as the pool holds it: a name too long for it never matched its cut one and took an entry each time */
    if (!request->name || !*request->name) return 0;
    if (kind == GAME_MEDIA_FONT) snprintf(name, sizeof(name), "%s,%u", request->name, (unsigned)request->font_size);
    else strlcpy(name, request->name, sizeof(name));
    if (kind == GAME_MEDIA_MODEL) SV_ModelFile(name, sizeof(name));
    if (strlen(alias) >= sizeof(sv.sound_aliases[0])) {
        fprintf(stderr, "SV_RegisterMedia: alias too long: %s\n", alias);
        return 0;
    }
    SV_IndexMedia(kind);
    for (uint32_t i = *SV_MediaList(kind, name); i; i = sv.media.next[i]) {
        if (strcasecmp(sv.configstrings[i], name)) continue;
        if (kind == GAME_MEDIA_SOUND && strcmp(sv.sound_aliases[i - start], alias)) continue;
        /* What was only named so far is needed at the start after all. */
        if (!request->later && sv.state == ss_loading) sv.later[i] = false;
        return (int)(i - start);
    }
    uint32_t const added = sv.media.known[kind] + 1u;
    if (added >= media_pools[kind].size) {
        fprintf(stderr, "SV_RegisterMedia: no room for the %s %s\n", media_pools[kind].what, name);
        return 0;
    }
    if (kind == GAME_MEDIA_SOUND) strlcpy(sv.sound_aliases[added], alias, sizeof(sv.sound_aliases[added]));
    sv.later[start + added] = request->later;
    SV_SetConfigString(start + added, name, (uint32_t)strlen(name) + 1);
    SV_IndexMedia(kind);
    return (int)added;
}
