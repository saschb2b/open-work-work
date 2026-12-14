#ifdef BZ_TESTS
/*
 * Doodads.slk's showInFog (issue #1316). A 1.29.2 probe (tools/parity/probes/doodad-show-in-fog.j, rows of doodads
 * on an empty map with the dark-mask flag) drew the 38 showInFog=0 doodads (Tree Tag's YOlb Lightning Bolt and YOtf
 * fire, YObb banners, birds, fish) only while their own cell was visible: once fogged, and on never-explored ground
 * under the dark mask, they were gone, while showInFog=1 doodads (LOh1 banners, LObr braziers) stayed drawn there.
 * We drew both kinds as scenery that shows once explored.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);

static Doodads_t const dsf_hidden = { .id = MAKEFOURCC('Y','O','b','b'), .showInFog = false };
static Doodads_t const dsf_shown = { .id = MAKEFOURCC('L','O','h','1'), .showInFog = true };

static cstring_t const dsf_script =
    "globals\n  fogmodifier fm = null\nendglobals\n"
    "function grow takes nothing returns nothing\n"
    "  set fm = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0.0, 0.0, 512.0, true, false)\n"
    "  call FogModifierStart(fm)\nendfunction\n"
    "function shrink takes nothing returns nothing\n  call FogModifierStop(fm)\n  call DestroyFogModifier(fm)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\nendfunction\n";

/* A map-placed doodad: Neutral Passive scenery with its Doodads.slk row. */
static edict_t *dsf_doodad(Doodads_t const *row, float x, float y) {
    edict_t *ent = alloc_test_unit(row->id, x, y);
    ent->data.Doodads = row;
    ent->s.model = 1;
    ent->s.player = PLAYER_NEUTRAL_PASSIVE;
    ent->svflags |= SVF_STATIC_SCENERY;
    return ent;
}

static void dsf_step(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    globals.RunFrame();
}

TEST(wc3_doodad_show_in_fog, a_show_in_fog_0_doodad_draws_only_while_its_cell_is_visible) {
    mapInfo_t *info;
    edict_t *near_hidden, *near_shown, *far_hidden, *far_shown;

    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo;
    SET_FLAG(info->flags, masked_area_are_partially_visible, true); /* the probe map's flag, as every melee map's */
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    T_ASSERT(run_test_jass(dsf_script));
    near_hidden = dsf_doodad(&dsf_hidden, 320.0f, 0.0f);
    near_shown = dsf_doodad(&dsf_shown, 320.0f, -192.0f);
    far_hidden = dsf_doodad(&dsf_hidden, 800.0f, 0.0f);
    far_shown = dsf_doodad(&dsf_shown, 800.0f, -192.0f);
    level.started = level.scriptsStarted = true;
    globals.RunFrame();

    /* Never explored, under the dark mask. */
    T_ASSERT(!globals.CanSeeEntity(0, near_hidden));
    T_ASSERT(globals.CanSeeEntity(0, near_shown));
    T_ASSERT(!globals.CanSeeEntity(0, far_hidden));
    T_ASSERT(globals.CanSeeEntity(0, far_shown));

    dsf_step("grow");
    T_ASSERT(globals.CanSeeEntity(0, near_hidden));
    T_ASSERT(globals.CanSeeEntity(0, near_shown));
    T_ASSERT(!globals.CanSeeEntity(0, far_hidden));

    /* Explored, now fogged. */
    dsf_step("shrink");
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, near_hidden));
    T_ASSERT(!globals.CanSeeEntity(0, near_hidden));
    T_ASSERT(globals.CanSeeEntity(0, near_shown));
    T_ASSERT(!globals.CanSeeEntity(0, far_hidden));
    T_ASSERT(globals.CanSeeEntity(0, far_shown));
    T_ASSERT(!jass_rterror_pending(level.vm));

    G_FowShutdown();
    reset_entities();
    SET_FLAG(info->flags, masked_area_are_partially_visible, false);
    level.started = level.scriptsStarted = false;
}
#endif
