/* t_site_cancel.c - #3326: how an unfinished building and the builder inside it end together. 1.29.2 tells of the
 * building's death before its cancel, whatever cancelled it. A builder that is killed or removed inside its site cancels
 * the site first, pays the cancel's 75 % and dies then, all within the native; ours left the building standing. An
 * Ancient that is killed takes its Wisp along, the Wisp first; ours let it out alive
 * (tools/parity/probes/site-cancel.j, joins2.j). */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define SCA_WORKER MAKEFOURCC('h','p','e','a')
#define SCA_SITE MAKEFOURCC('h','b','a','r')

/* What the triggers heard, in order: d for a death, c for a cancel, then b for the builder or s for the site. */
static char const sca_script[] =
    "globals\n"
    "  string sca_log = \"\"\n"
    "endglobals\n"
    "function sca_who takes unit u returns string\n"
    "  if GetUnitTypeId(u) == 'hpea' then\n"
    "    return \"b \"\n"
    "  endif\n"
    "  return \"s \"\n"
    "endfunction\n"
    "function sca_died takes nothing returns nothing\n"
    "  set sca_log = sca_log + \"d\" + sca_who(GetTriggerUnit())\n"
    "endfunction\n"
    "function sca_cancelled takes nothing returns nothing\n"
    "  set sca_log = sca_log + \"c\" + sca_who(GetCancelledStructure())\n"
    "endfunction\n"
    "function sca_find takes integer kind returns unit\n"
    "  local group g = CreateGroup()\n"
    "  local unit u\n"
    "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
    "  loop\n"
    "    set u = FirstOfGroup(g)\n"
    "    exitwhen u == null or GetUnitTypeId(u) == kind\n"
    "    call GroupRemoveUnit(g, u)\n"
    "  endloop\n"
    "  return u\n"
    "endfunction\n"
    "function sca_check takes string heard, integer gold, integer lumber returns nothing\n"
    "  call BJassAssert(sca_log == heard, \"heard \" + sca_log + \"and not \" + heard)\n"
    "  call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) == gold, \"wrong gold\")\n"
    "  call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER) == lumber, \"wrong lumber\")\n"
    "endfunction\n"
    "function sca_kill_builder takes nothing returns nothing\n"
    "  call KillUnit(sca_find('hpea'))\n"
    "  call sca_check(\"ds cs db \", 120, 30)\n"
    "endfunction\n"
    "function sca_remove_builder takes nothing returns nothing\n"
    "  call RemoveUnit(sca_find('hpea'))\n"
    "  call sca_check(\"ds cs \", 120, 30)\n"
    "endfunction\n"
    "function sca_kill_ancient takes nothing returns nothing\n"
    "  call KillUnit(sca_find('hbar'))\n"
    "  call sca_check(\"db ds \", 0, 0)\n"
    "endfunction\n"
    "function sca_kill_burrow takes nothing returns nothing\n"
    "  call KillUnit(sca_find('hbar'))\n"
    "  call sca_check(\"ds \", 0, 0)\n"
    "endfunction\n"
    "function sca_cancel takes nothing returns nothing\n"
    "  call IssueImmediateOrderById(sca_find('hbar'), 851976)\n"
    "  call sca_check(\"ds cs \", 120, 30)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)\n"
    "  call TriggerAddAction(t, function sca_died)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL, null)\n"
    "  call TriggerAddAction(t, function sca_cancelled)\n"
    "endfunction\n";

typedef struct {
    edict_t *worker, *site;
} scaPair_t;

static edict_t *sca_unit(uint32_t class_id, float x) {
    edict_t *unit = alloc_test_unit(class_id, x, 0.0f);
    unit->s.player = 0, unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 1000.0f;
    unit->stand = unit_stand, unit->die = unit_die;
    return unit;
}

/* A builder inside its site, 160 gold and 40 lumber paid, one that the building uses up or not. Its next order is a
 * walk, which it must not start on its way out. */
static scaPair_t sca_start(bool uses_up) {
    reset_entities(); setup_test_world(); level.time = 1000;
    T_ASSERT(run_test_jass(sca_script));
    scaPair_t const pair = { sca_unit(SCA_WORKER, 0.0f), sca_unit(SCA_SITE, 64.0f) };
    game.clients[0].ps.number = 0;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_ASSERT(G_StartOrcConstruction(pair.worker, pair.site));
    construction_t *site = G_GetConstruction(pair.site);
    site->paid = true, site->payer = 0, site->gold = 160, site->lumber = 40, site->consumes_worker = uses_up;
    T_ASSERT(G_QueueUnitOrder(pair.worker, "move", UNIT_ORDER_TARGET_POINT, &MAKE(vec2_t, 400.0f, 0.0f), NULL, 0, 0.0f, 0));
    return pair;
}

static void sca_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", function, jass_rterror_message(level.vm));
    jass_rterror_clear(level.vm);
}

TEST(wc3_site_cancel, a_builder_killed_inside_takes_its_site_along) {
    FOR_LOOP(uses_up, 2) {
        scaPair_t const pair = sca_start(uses_up);
        sca_call("sca_kill_builder");
        T_ASSERT(M_IsDead(pair.worker) && M_IsDead(pair.site));
        T_NULL(G_GetConstruction(pair.site));
        T_EQ(G_UnitQueuedOrderCount(pair.worker), 0);
    }
    reset_entities();
}

TEST(wc3_site_cancel, a_builder_removed_inside_takes_its_site_along) {
    FOR_LOOP(uses_up, 2) {
        scaPair_t const pair = sca_start(uses_up);
        sca_call("sca_remove_builder");
        T_ASSERT(M_IsDead(pair.site));
        T_ASSERT(G_IsDeferredFree(pair.worker));
    }
    reset_entities();
}

TEST(wc3_site_cancel, a_killed_site_takes_the_wisp_it_uses_up_along) {
    scaPair_t const pair = sca_start(true);
    sca_call("sca_kill_ancient");
    T_ASSERT(M_IsDead(pair.worker) && M_IsDead(pair.site));
    reset_entities();
}

TEST(wc3_site_cancel, a_killed_site_lets_any_other_builder_out) {
    scaPair_t const pair = sca_start(false);
    sca_call("sca_kill_burrow");
    T_ASSERT(!M_IsDead(pair.worker) && !(pair.worker->s.renderfx & RF_HIDDEN));
    reset_entities();
}

TEST(wc3_site_cancel, a_cancel_tells_of_the_death_first_and_lets_the_builder_out) {
    FOR_LOOP(uses_up, 2) {
        scaPair_t const pair = sca_start(uses_up);
        sca_call("sca_cancel");
        T_ASSERT(!M_IsDead(pair.worker) && !(pair.worker->s.renderfx & RF_HIDDEN));
    }
    reset_entities();
}
#endif
