/* world/ground_images.h - the images and ubersplats a map's script lays on the ground (world/g_ground_images.c,
 * docs/games/warcraft-3/script-images.md). */
#ifndef WORLD_GROUND_IMAGES_H
#define WORLD_GROUND_IMAGES_H

#include "common/ground_image.h"
#include "server/game.h"
#include <stdio.h>

/* A picture of a script: CreateImage's, or CreateUbersplat's as a square one. The list in level_locals is in the order
 * they were made; a script's handle finds its own by `id`, and one whose handles are gone stays. What a script sets for
 * one player alone splits the picture into parts of the same id, so a player always has one of them. */
typedef struct scriptImage_s {
    uint32_t id;      /* rises with each one made, never 0 */
    uint32_t players; /* a bit for each player number this is the picture of */
    uint32_t shown;   /* those who have it shown (ShowImage); who is in all three sees it */
    uint32_t always;  /* those who have it drawn (SetImageRenderAlways) */
    uint32_t sent;    /* those whose machines have it as in `told`; nobody after a load */
    groundImage_t told;
    bool gone;        /* destroyed or over: the next frame tells the machines that have it and drops it */
    bool paused;      /* an ubersplat made to stay (forcePaused) */
    uint32_t ends;    /* game time in ms at which an ubersplat is over, 0 for never */
    uint32_t pause, decay; /* ms, of an ubersplat's row */
    vec2_t pos, origin, size; /* world units; its south-western corner is at pos less origin */
    float height;     /* world units, of a flat one */
    int32_t type;     /* the script's, of which 1 to 4 draw */
    uint32_t flags;   /* GROUND_IMAGE_FLAT, _SURFACE, _WATER_ALPHA and _ADDITIVE */
    color32_t color;
    uint32_t image;   /* CS_IMAGES number of `file`, 0 for none; a load gives it a new one */
    char file[128];   /* the picture's archive path */
} scriptImage_t;

/* CreateUbersplat's arguments; the picture, the size and the times are those of the row in UberSplatData.slk. */
typedef struct {
    vec2_t at;    /* world units: its middle */
    uint32_t row; /* rawcode */
    color32_t color;
    bool paused;  /* it stays until it is finished */
    bool grown;   /* it comes without its birth */
} scriptUbersplat_t;

/* A new one for the players in the mask, NULL without memory. The pointers here are good until the next one is made. */
scriptImage_t *G_AddScriptImage(uint32_t players, cstring_t file);
scriptImage_t *G_AddScriptUbersplat(uint32_t players, scriptUbersplat_t const *splat);
/* The parts of picture `id` one after another, `last` being the one before (NULL at first), NULL behind the last one and
 * for a picture that is gone. With `players`, those parts alone that only they have: what others share is split first. */
scriptImage_t *G_NextScriptImage(uint32_t id, uint32_t players, scriptImage_t const *last);
/* An ubersplat's decay, or its pause, begins now. */
void G_FinishScriptUbersplat(scriptImage_t *image);
void G_ResetScriptUbersplat(scriptImage_t *image);

/* Once a frame, behind the scripts: ends the ubersplats whose time is over and tells the machines what changed. */
void G_RunScriptImages(void);
/* A machine of this player has none of them: the next frame tells it all its player sees. */
void G_ResendScriptImages(uint32_t player);
/* All that ent's player sees, for a replay's STATE record. */
void G_SendScriptImages(edict_t *ent);
void G_ClearScriptImages(void);
bool G_WriteScriptImages(FILE *f);
bool G_ReadScriptImages(FILE *f);

#endif
