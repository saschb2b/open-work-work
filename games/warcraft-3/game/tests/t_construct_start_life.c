#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

/* #1762: 1.29.2 runs EVENT_PLAYER_UNIT_CONSTRUCT_START's triggers while the new structure still has its full life:
 * GetWidgetLife read 500 of a Farm's 500, 600 of a Moon Well's and a Burrow's 600 (tools/parity/probes/construct-
 * life.j). A 0 s timer started in that trigger already read the construction's start life, 50 and 60, so the start
 * life comes right after the triggers, in the same frame. The engine lowered it first and the triggers read 10%. */

void build_build(edict_t *ent);

static cstring_t const csl_script =
    "globals\n  real seen = -1.0\n  real full = -2.0\nendglobals\n"
    "function OnStart takes nothing returns nothing\n"
    "  set seen = GetWidgetLife(GetConstructingStructure())\n"
    "  set full = GetUnitState(GetConstructingStructure(), UNIT_STATE_MAX_LIFE)\n"
    "endfunction\n"
    "function check_life takes nothing returns nothing\n"
    "  call BJassAssert(seen == full and full > 0.0, \"life at CONSTRUCT_START \" + R2S(seen) + \" of \" + R2S(full))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)\n"
    "  call TriggerAddAction(t, function OnStart)\n"
    "endfunction\n";

TEST(wc3_construct_start_life, construct_start_triggers_read_the_full_life) {
    static UnitProfile_t profile = { .builds = "hbar" };
    gameClient_t *client = &game.clients[0];
    uint32_t const barracks = MAKEFOURCC('h', 'b', 'a', 'r');
    vec2_t point = { 64.0f, 64.0f };
    edict_t *worker, *site;

    setup_test_world();
    worker = alloc_test_unit(MAKEFOURCC('h', 'p', 'e', 'a'), -128.0f, -128.0f);
    worker->data.UnitProfile = &profile;
    worker->s.player = client->ps.number;
    worker->svflags |= SVF_MONSTER;
    worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand;
    worker->think = monster_think;
    worker->collision = 16.0f;
    gi.LinkEntity(worker);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    T_ASSERT(run_test_jass(csl_script));
    T_ASSERT(G_IssueBuildOrder(worker, barracks, &point));
    worker->s.origin2 = worker->goalentity->s.origin2;
    build_build(worker);
    site = worker->build;
    T_NOT_NULL(site);
    T_ASSERT(site->health.value < site->health.max_value * 0.5f); /* construction starts low, after the triggers */
    G_RunEventsNow();
    jass_callbyname(level.vm, "check_life", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_construct_start_life: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
