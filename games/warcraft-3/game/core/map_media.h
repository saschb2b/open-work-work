#ifndef MAP_MEDIA_H
#define MAP_MEDIA_H

#include "../g_local.h"

/* Names all that a map can bring for the clients before its first unit stands (core/map_media.c). */
void G_NameMapMedia(void);

/* Its parts that other tables answer. */
void G_NameSounds(void);                 /* audio/g_sound.c: every variant of the sounds the game plays by itself */
int G_UnitDeathSound(UnitUI_t const *ui); /* units/g_monster.c: its row's, or the file beside the type's model */
uint32_t M_LoadUberSplat(cstring_t uber_splat); /* units/g_monster.c: the ground under a building, UberSplatData's id */
void G_VisitProfiles(stbIniVisit_t visit, void *context); /* core/g_metadata.c: each line of the ability, unit, item and
                                                           * upgrade tables */

/* G_RegisterModel (core/g_model.c) and G_SoundLabelIndex (audio/g_sound.c) for doodads and destructables: every player
 * knows them from the map, so the clients load them before the game begins. */
int G_RegisterSceneryModel(cstring_t filename);
int G_ScenerySoundIndex(cstring_t alias);

/* A picture or a sound file that comes with a unit: a client loads it when it first needs it, as the unit's model. */
static inline int G_LaterImage(cstring_t name) {
    return GI_MediaIndex(&gi, &(gameMediaRequest_t){ .kind = GAME_MEDIA_IMAGE, .name = name, .later = true });
}
static inline int G_LaterSound(cstring_t name) {
    return GI_MediaIndex(&gi, &(gameMediaRequest_t){ .kind = GAME_MEDIA_SOUND, .name = name, .later = true });
}

#endif
