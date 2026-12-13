/*
 * ed_camps.h - the open map's creep camps (ed_camps.c, docs/editor/creep-camps.md): its placed Neutral
 * Hostile units grouped as the game groups them for the minimap's camp markers (g_minimap_markers.c), each camp with
 * the sum of its creeps' levels, the highest level of the items they drop and the minimap's difficulty colour for that
 * sum. The Outliner lists a camp as a row over its creeps; the viewport labels it on the map.
 */
#ifndef ed_camps_h
#define ed_camps_h

#include "ed_local.h"

#define ED_LAYER_CAMP LAYER_COUNT // an Outliner row's edPick_t layer for a camp: its index is the camp's

/* A camp: its creeps (indices of war3mapUnits.doo's units) at members[first] on, in the file's order; the sum of
 * their levels; the highest level of an item they drop (-1: none, or only items of any level); its tier, 0 weak to 2
 * tough, against UI\MiscData.txt's thresholds; the centre of its creeps. */
typedef struct {
    uint32_t first, count;
    int32_t level, drops;
    uint32_t tier;
    float pos[2];
} edCamp_t;

/* The camps of the open map, numbered by their first creep in the file's order. Built anew at every call: an edit
 * or an undo changes them. */
typedef struct {
    ARRAY(edCamp_t, camps);
    uint32_t *members; /* the creeps camp by camp */
    int32_t *of;       /* each unit's camp; -1 for a unit that is no creep */
    uint32_t room;     /* units the arrays hold */
} edCamps_t;

void Ed_LoadCamps(void);
edCamps_t const *Ed_Camps(void);
void Ed_CampLabel(edCamp_t const *c, char out[ED_MAX_STRING]);
struct nk_color Ed_CampColor(edCamp_t const *c);
void Ed_DrawCamps(struct nk_command_buffer *out);

#endif
