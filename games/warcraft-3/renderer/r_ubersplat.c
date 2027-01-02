/*
 * r_ubersplat.c - the ground textures under buildings (docs/games/warcraft-3/building-ground-textures.md).
 *
 * 1.29.2 fades the ground texture of a building in and out with the times of its UberSplatData row. The game says which
 * building has one now (skills/s_building_ground.c). The fades are the renderer's, as a ground outlives its building.
 * Fix (#3209, #2975): a ground was there and gone at once, and it was drawn after the pictures of the models' events, so
 * that a dead building's stones lay on top of its crater.
 */
#include "r_ubersplat.h"

#define GROUNDS_FADING_MAX 512 // grounds that fade at a time; with more of them, the next one goes at once
#define GROUNDS_MAX (MAX_PACKET_ENTITIES + GROUNDS_FADING_MAX) // grounds; every entity of a full snapshot could stand on one
#define GROUND_FOUND_MS 250 // ms after a place came into sight in which its ground changes at once; the snapshot can follow the fog by a frame or two

/* The ground under one building, or one that fades where a building was. */
typedef struct {
    wc3UberSplatData_t const *row; /* NULL: the data has none for this picture, so it comes and goes at once */
    texture_t const *texture; /* NULL: it is gone, the next pass drops it */
    vec3_t at;
    float size; /* half its width, in world units */
    uint32_t number; /* of its building's entity, 0 once it fades */
    uint32_t pass; /* the last one whose scene had the building */
    uint32_t whole; /* the pass in which it came into the scene, if it was whole then; 0 for one that comes in BirthTime */
    uint32_t start; /* viewDef.time at which it began to come or to fade */
    uint32_t unseen; /* viewDef.time at which the player last did not see its place; 0 if it was always in sight */
    color32_t from; /* of a fading one: its colour as it began to */
} ground_t;

/* In the order they came, which is the order they are drawn in. */
static struct {
    ground_t list[GROUNDS_MAX];
    uint32_t count, fading, pass;
    uint16_t slot[MAX_GAME_ENTITIES]; /* by entity number: 1 + the place of its ground in the list, 0 without one */
} grounds;

void R_W3ClearGroundTextures(void) { memset(&grounds, 0, sizeof(grounds)); }

static color32_t ubersplat_start(wc3UberSplatData_t const *row) {
    return R_W3SplatColor(&MAKE(wc3SplatColorValue_t, row->start_r, row->start_g, row->start_b, row->start_a));
}

static color32_t ubersplat_middle(wc3UberSplatData_t const *row) {
    return R_W3SplatColor(&MAKE(wc3SplatColorValue_t, row->middle_r, row->middle_g, row->middle_b, row->middle_a));
}

static color32_t ubersplat_end(wc3UberSplatData_t const *row) {
    return R_W3SplatColor(&MAKE(wc3SplatColorValue_t, row->end_r, row->end_g, row->end_b, row->end_a));
}

static float ubersplat_ms(float seconds) { return MAX(0.0f, seconds) * 1000.0f; }

color32_t R_W3UberSplatColor(wc3UberSplatData_t const *row, uint32_t elapsed) {
    float const birth = ubersplat_ms(row->birth_time), pause = ubersplat_ms(row->pause_time), decay = ubersplat_ms(row->decay_time);
    if (birth > 0.0f && (float)elapsed < birth)
        return R_W3LerpSplatColor(ubersplat_start(row), ubersplat_middle(row), (float)elapsed / birth);
    if ((float)elapsed < birth + pause || decay <= 0.0f) return ubersplat_middle(row);
    return R_W3LerpSplatColor(ubersplat_middle(row), ubersplat_end(row), ((float)elapsed - birth - pause) / decay);
}

/* A building's ground comes in BirthTime and stays; it goes in Decay from what it is then (input-ground-fade-3.j: one that
 * was half there took the whole Decay for the rest). */
static color32_t ground_color(ground_t const *ground) {
    float const age = (float)(tr.viewDef.time - ground->start);
    if (!ground->row) return COLOR32_WHITE;
    float const span = ubersplat_ms(ground->number ? ground->row->birth_time : ground->row->decay_time);
    float const part = span > 0.0f ? age / span : 1.0f;
    return ground->number ? R_W3LerpSplatColor(ubersplat_start(ground->row), ubersplat_middle(ground->row), part)
                          : R_W3LerpSplatColor(ground->from, ubersplat_end(ground->row), part);
}

static bool ground_in_view(ground_t const *ground) {
    box3_t const box = {
        .min = { ground->at.x - ground->size, ground->at.y - ground->size, -4096.0f },
        .max = { ground->at.x + ground->size, ground->at.y + ground->size, 4096.0f },
    };
    return (tr.viewDef.rdflags & RDF_NOFRUSTUMCULL) || Frustum_ContainsAABox(&tr.viewDef.frustum, &box);
}

/* The player has just found out what became of the building in the fog. 1.29.2 shows no change that happened there: the
 * old ground is gone and the new one whole (input-building-last-seen.txt and -2.txt, shots scouted and truth). */
static bool ground_just_found(ground_t const *ground) {
    return ground->unseen && tr.viewDef.time - ground->unseen < GROUND_FOUND_MS;
}

/* The building is gone, dead, uprooted or on another ground now. One out of the camera's sight goes at once, as 1.29.2's
 * does (input-ground-fade-2.j, s2: the camera came back as an Ancient began to uproot). */
static void ground_goes(ground_t *ground) {
    color32_t const from = ground_color(ground);
    grounds.slot[ground->number] = 0;
    ground->number = 0;
    ground->start = tr.viewDef.time;
    ground->from = from;
    if (!ground->row || grounds.fading >= GROUNDS_FADING_MAX || !ground_in_view(ground) || ground_just_found(ground))
        ground->texture = NULL;
    else
        grounds.fading++;
}

/* A building of the scene that has a ground. A ground that is new to the scene comes in BirthTime when the game says so or
 * when it takes the place of another one, and is whole otherwise: out of the fog, or as the map starts. */
static void ground_meets(renderEntity_t const *entity) {
    uint16_t *slot = grounds.slot + entity->number;
    ground_t *ground = *slot ? grounds.list + *slot - 1 : NULL;
    bool comes = entity->flags & RF_UBERSPLAT_COMES;
    if (ground && (ground->texture != entity->splat || ground->size != entity->splatsize)) {
        comes = !ground_just_found(ground);
        ground_goes(ground);
        ground = NULL;
    }
    if (!ground) {
        if (grounds.count == GROUNDS_MAX) return;
        ground = grounds.list + grounds.count++;
        *slot = (uint16_t)grounds.count;
        *ground = MAKE(ground_t, .row = R_W3UberSplatOf(entity->splat, entity->splatsize), .texture = entity->splat,
                       .size = entity->splatsize, .number = entity->number, .start = tr.viewDef.time,
                       .whole = comes ? 0 : grounds.pass);
        if (!comes && ground->row) ground->start -= (uint32_t)ubersplat_ms(ground->row->birth_time);
    }
    ground->at = entity->origin;
    ground->pass = grounds.pass;
    if (!R_PointSeen(ground->at.x, ground->at.y)) ground->unseen = MAX(1, tr.viewDef.time);
}

/* What a player remembers of a building that is gone is another entity (the game's units/last_seen.c). It comes into the
 * scene as the building leaves it and stands on the same ground, which goes on lying there. */
static bool ground_is_taken_over(ground_t *ground) {
    FOR_LOOP(i, grounds.count) {
        ground_t *heir = grounds.list + i;
        if (!heir->number || heir->whole != grounds.pass || heir->texture != ground->texture || heir->size != ground->size ||
            Vector3_distance(&heir->at, &ground->at) > 1.0f) continue;
        grounds.slot[ground->number] = 0;
        grounds.slot[heir->number] = (uint16_t)(ground - grounds.list + 1);
        ground->number = heir->number, ground->pass = grounds.pass;
        heir->number = 0, heir->texture = NULL;
        return true;
    }
    return false;
}

static bool ground_is_over(ground_t const *ground) {
    if (!ground->texture) return true;
    return !ground->number && (float)(tr.viewDef.time - ground->start) >= ubersplat_ms(ground->row->decay_time);
}

/* A script's ubersplats and its images of the lowest type (#3164). 1.29.2 mixes them with the buildings' grounds by age.
 * Here they lie over all of those, as a building's ground is the renderer's own and has no place in the game's order. */
static void ground_images(void) {
    FOR_LOOP(i, tr.viewDef.num_ground_images) {
        renderGroundImage_t const *image = tr.viewDef.ground_images + i;
        if (!R_GroundImageShows(image, GROUND_IMAGE_TERRAIN)) continue;
        vec2_t const half = { image->size.x / 2, image->size.y / 2 };
        vec3_t middle = { image->origin.x + half.x, image->origin.y + half.y, 0 };
        middle.z = R_GetHeightAtPoint(middle.x, middle.y);
        R_SetSplatLighting(&middle, MAX(half.x, half.y));
        R_DrawGroundImage(image, R_SPLAT_SHADER(&tr.shader_default));
    }
}

/* Ground textures take the shadows of the ground (R_ShadeGround) and lie under the Classic shadows and the pictures of the
 * models' events. Drawn per entity after the batched shadows (34a556f2), each one covered the part of its own building's
 * shadow and of every unit shadow lying on it: a building's shadow then started at the edge of its ground texture. */
void R_W3DrawGroundTextures(void) {
    uint32_t kept = 0;
    if (tr.render_phase != RENDER_PHASE_SOLID || !R_CvarEnabled("r_entities", "1")) return;
    grounds.pass++;
    FOR_LOOP(i, tr.viewDef.num_entities) {
        renderEntity_t const *entity = tr.viewDef.entities + i;
        if (entity->splat && !(entity->flags & RF_HIDDEN) && entity->number && entity->number < MAX_GAME_ENTITIES)
            ground_meets(entity);
    }
    FOR_LOOP(i, grounds.count) {
        ground_t *ground = grounds.list + i;
        if (ground->number && ground->pass != grounds.pass && !ground_is_taken_over(ground)) ground_goes(ground);
    }
    if (!grounds.count && !tr.viewDef.num_ground_images) return;
    defaultState_t const state = tr.shader_default.state; /* the events' pictures come next, in the ground's own light */
    R_ShadeGround(true);
    grounds.fading = 0;
    FOR_LOOP(i, grounds.count) {
        ground_t *ground = grounds.list + kept;
        if (ground_is_over(grounds.list + i)) continue;
        *ground = grounds.list[i];
        kept++;
        if (ground->number) grounds.slot[ground->number] = (uint16_t)kept;
        else grounds.fading++;
        if (!ground_in_view(ground)) continue;
        R_SetSplatLighting(&ground->at, ground->size);
        texture_t const *picture = R_ReforgedGroup(REFORGED_ENVIRONMENT) ? R_ArtOf(ground->texture) : ground->texture;
        R_RenderSplat((vec2_t const *)&ground->at, ground->size, picture, R_SPLAT_SHADER(&tr.shader_default), ground_color(ground));
    }
    grounds.count = kept;
    ground_images();
    tr.shader_default.state = state;
}
