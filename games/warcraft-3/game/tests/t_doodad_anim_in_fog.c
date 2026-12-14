#ifdef BZ_TESTS
/*
 * Doodads.slk's animInFog (issue #1400). In the 1.29.2 probe tools/parity/probes/doodad-show-in-fog.j a row of LObr
 * braziers (showInFog=1, animInFog=0) crosses a visible area's edge: only those on visible cells burn, those on fogged
 * and dark-masked cells stand drawn but unlit, without their flame. 429 of the 469 stock doodads have animInFog=0. We
 * burned them in every cell. Fog is per player, so the snapshot pauses the doodad for each viewer that does not see
 * its cell.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);

static Doodads_t const daf_still = { .id = MAKEFOURCC('L','O','b','r'), .showInFog = true, .animInFog = false };
static Doodads_t const daf_moving = { .id = MAKEFOURCC('Z','Z','a','f'), .showInFog = true, .animInFog = true };

static cstring_t const daf_script =
    "globals\n  fogmodifier fm = null\nendglobals\n"
    "function grow takes nothing returns nothing\n"
    "  set fm = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0.0, 0.0, 512.0, true, false)\n"
    "  call FogModifierStart(fm)\nendfunction\n"
    "function shrink takes nothing returns nothing\n  call FogModifierStop(fm)\n  call DestroyFogModifier(fm)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\nendfunction\n";

/* A map-placed doodad: Neutral Passive scenery with its Doodads.slk row. */
static edict_t *daf_doodad(Doodads_t const *row, float x, float y) {
    edict_t *ent = alloc_test_unit(row->id, x, y);
    ent->data.Doodads = row;
    ent->s.model = 1;
    ent->s.player = PLAYER_NEUTRAL_PASSIVE;
    ent->svflags |= SVF_STATIC_SCENERY;
    return ent;
}

/* Whether player 0's snapshot pauses the doodad's particles and global-sequence tracks. */
static bool daf_paused(edict_t const *ent) {
    entityState_t state = ent->s;
    uint32_t const both = EF_MDX_EMISSION_PAUSED | EF_MDX_ANIMATION_PAUSED;
    globals.CustomizeEntity(0, ent, &state);
    return (state.flags & both) == both;
}

static void daf_step(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    globals.RunFrame();
}

TEST(wc3_doodad_anim_in_fog, an_anim_in_fog_0_doodad_stops_where_its_cell_is_not_visible) {
    mapInfo_t *info;
    edict_t *still, *moving;

    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo;
    SET_FLAG(info->flags, masked_area_are_partially_visible, true);
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.number = 0;
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    T_ASSERT(run_test_jass(daf_script));
    still = daf_doodad(&daf_still, 320.0f, 0.0f);
    moving = daf_doodad(&daf_moving, 320.0f, -192.0f);
    level.started = level.scriptsStarted = true;
    globals.RunFrame();

    T_ASSERT(daf_paused(still)); /* never explored, drawn under the dark mask */
    T_ASSERT(!daf_paused(moving));
    daf_step("grow");
    T_ASSERT(!daf_paused(still));
    daf_step("shrink");
    T_ASSERT(daf_paused(still)); /* explored, now fogged */
    T_ASSERT(!daf_paused(moving));
    T_ASSERT(!(still->s.flags & EF_MDX_EMISSION_PAUSED)); /* the doodad itself runs on for viewers that see it */
    T_ASSERT(!jass_rterror_pending(level.vm));

    G_FowShutdown();
    reset_entities();
    SET_FLAG(info->flags, masked_area_are_partially_visible, false);
    level.started = level.scriptsStarted = false;
}
#endif
