/*
 * s_building_ground.c - what a snapshot says of the place under a building: its footprint and the ground texture it stands
 * on (docs/games/warcraft-3/building-ground-textures.md).
 */
#include "s_skills.h"
#include "../units/moving_building.h"

#define GROUND_COMES_MS 1000 // milliseconds of a building's life in which a client that first sees it lets its ground come. The BirthTime of most rows; one snapshot was too short a time, as loading the building's model took the client longer

/* The client's terrain lacks baked buildings. The movement radius missed their corners and
 * the walkable no-build rim, so publish the live footprint in the existing snapshot dimensions.
 * What a walking building left is a place the game counts no building on (#3245). */
static void building_footprint(edict_t const *building, entityState_t *state) {
    if (building->think == left_footprint_think && (building->owner->s.renderfx & RF_HIDDEN)) state->renderfx |= RF_HIDDEN;
    if ((building->svflags & SVF_DEADMONSTER) || (state->renderfx & RF_HIDDEN) || entity_is_pathing_ignored(building)) {
        state->collision = 0;
        return;
    }
    if (!building->pathtex) return;
    state->pathing_width = building->pathtex->width;
    state->pathing_height = building->pathtex->height;
}

/* The ground texture of a building in a snapshot. The renderer times how it comes and goes (r_ubersplat.c). */
typedef enum {
    GROUND_NONE, /* the one the client has goes */
    GROUND_COMES, /* a client that has none yet lets it come */
    GROUND_THERE, /* a client that has none yet shows it whole: out of the fog, or as the map starts */
} buildingGround_t;

/* 1.29.2 (tools/parity/probes/input-ground-fade.j, -2.j and -3.j): a building made during the game gets its ground
 * from its first moment on, also as a site, and loses it as it dies. An Ancient gives it up as it begins to uproot and has
 * it again as it begins to root. Fix (#3209, #2975): a site had none until it was finished, a dead building kept it over
 * its crater, and an Ancient's changed as the morph ended. */
static buildingGround_t building_ground(edict_t const *building) {
    ancientRoot_t const *root = G_GetAncientRoot(building);
    if (building->think == left_footprint_think) return GROUND_THERE;
    if (M_IsDead(building)) return GROUND_NONE;
    if (root && root->mode == ANCIENT_ROOTING) return root->approaching ? GROUND_NONE : GROUND_COMES;
    if (!G_UnitIsStructure(building) || (root && root->mode == ANCIENT_UPROOTING)) return GROUND_NONE;
    /* The map's own buildings are made before the clock starts. */
    return building->spawn_time && G_Time() - building->spawn_time < GROUND_COMES_MS ? GROUND_COMES : GROUND_THERE;
}

void S_BuildingGround(edict_t const *ent, entityState_t *state) {
    if (state->splat) {
        buildingGround_t const ground = building_ground(ent);
        state->renderfx = (state->renderfx & ~RF_UBERSPLAT_COMES) | (ground == GROUND_COMES ? RF_UBERSPLAT_COMES : 0);
        if (ground == GROUND_NONE) state->splat = 0;
    }
    if (G_UnitIsStructure(ent) || ent->think == left_footprint_think) building_footprint(ent, state);
}
