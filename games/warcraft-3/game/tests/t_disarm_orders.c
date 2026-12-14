#ifdef BZ_TESTS

/* A unit without Aatk takes the orders a player or a script aims at an enemy (#1602). Measured in 1.29.2
 * (tools/parity/probes/disarm-orders.j): IssueTargetOrder(c, "attack", d) on a Footman whose Aatk was removed answered
 * true, raised the issued POINT order event 851983 and walked c to where d stood; IssueTargetOrder(c, "smart", d)
 * answered true, raised the issued target event 851971 and followed d. The engine answered false to both: it took
 * them as attacks the unit had no weapon for. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "t_utils.h"
#include "guard_terrain.h"

bool check_jass(cstring_t func);

#define DSO_FRAMES 15u // frames; 1.5 s, past the 0.75 s 1.29.2's Footman walked toward d

/* The stock Footman's weapon (t_remove_attack.c) and its UnitData walk columns: the fixture archive has no UnitWeapons
 * table, and its UnitData row only movetp and propWin. */
static char const dso_weapons[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\nC;Y1;X12;K\"sides1\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,item,ward\"\nC;Y2;X4;K\"normal\"\n"
    "C;Y2;X5;K\"normal\"\nC;Y2;X6;K11\nC;Y2;X7;K90\nC;Y2;X8;K1.35\nC;Y2;X9;K500\nC;Y2;X10;K0.5\nC;Y2;X11;K1\n"
    "C;Y2;X12;K2\nE\n";
static char const dso_data[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"propWin\"\nC;Y1;X5;K\"turnRate\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K60\nC;Y2;X5;K0.6\nE\n";

/* c (Player 0) and its enemy d (Player 1) 400 apart, both without Aatk; log keeps c's issued-order events as
 * "<p|t><id> ". */
static cstring_t const dso_jass =
    "globals\n"
    "  unit c = null\n"
    "  unit d = null\n"
    "  string log = \"\"\n"
    "endglobals\n"
    "function point takes nothing returns nothing\n"
    "  set log = log + \"p\" + I2S(GetIssuedOrderId()) + \" \"\n"
    "endfunction\n"
    "function target takes nothing returns nothing\n"
    "  set log = log + \"t\" + I2S(GetIssuedOrderId()) + \" \"\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger tp = CreateTrigger()\n"
    "  local trigger tt = CreateTrigger()\n"
    "  set c = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  call UnitRemoveAbility(c, 'Aatk')\n"
    "  set d = CreateUnit(Player(1), 'hfoo', 400.0, 0.0, 180.0)\n"
    "  call UnitRemoveAbility(d, 'Aatk')\n"
    "  call TriggerRegisterPlayerUnitEvent(tp, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(tp, function point)\n"
    "  call TriggerRegisterPlayerUnitEvent(tt, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "  call TriggerAddAction(tt, function target)\n"
    "endfunction\n"
    "function attack takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(c, \"attack\", d), \"attack on d answers true\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(c) == 851983, \"and is c's order\")\n"
    "endfunction\n"
    "function smart takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(c, \"smart\", d), \"smart on d answers true\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(c) == 851971, \"and is c's order\")\n"
    "endfunction\n"
    "function events takes string want returns nothing\n"
    "  call BJassAssert(log == want, \"[\" + log + \"] wanted [\" + want + \"]\")\n"
    "  set log = \"\"\n"
    "endfunction\n"
    "function attacked takes nothing returns nothing\n"
    "  call events(\"p851983 \")\n"
    "endfunction\n"
    "function smarted takes nothing returns nothing\n"
    "  call events(\"t851971 \")\n"
    "endfunction\n";

static void dso_run(void) {
    FOR_LOOP(frame, DSO_FRAMES) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
}

static edict_t *dso_find(uint32_t player) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && ent->s.player == player) return ent;
    return NULL;
}

TEST(wc3_disarm_orders, a_unit_without_aatk_attack_moves_to_and_follows_an_enemy) {
    slkTestData_t *weapons = parse_slk_string(dso_weapons), *data = parse_slk_string(dso_data);
    slkTestData_t *old_weapons = G_SetSLKRows("UnitWeapons", weapons), *old_data = G_SetSLKRows("UnitData", data);
    edict_t *c, *d;
    vec2_t at;
    reset_entities(); setup_test_world(); guard_terrain(); level.time = 1000; /* a walkable 4096 square */
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman; /* an empty slot's units are no enemy */
    T_ASSERT(run_test_jass(dso_jass));
    level.started = level.scriptsStarted = true;
    c = dso_find(0), d = dso_find(1);
    T_NOT_NULL(c); T_NOT_NULL(d);
    if (c && d) {
        T_ASSERT(check_jass("attack"));
        G_RunEvents(); jass_runevents(level.vm);
        T_ASSERT(check_jass("attacked"));
        T_ASSERT(G_GetIssuedOrderPoint(c, &at) && Vector2_distance(&at, &d->s.origin2) < 1.0f); /* d's spot */
        dso_run();
        T_ASSERT(c->s.origin2.x > 200.0f); /* walked toward d */
        T_ASSERT(check_jass("smart"));
        G_RunEvents(); jass_runevents(level.vm);
        T_ASSERT(check_jass("smarted"));
        T_ASSERT(c->orders->follow_target == d);
    }
    G_SetSLKRows("UnitWeapons", old_weapons); G_SetSLKRows("UnitData", old_data);
    free_slk_rows(weapons); free_slk_rows(data);
    reset_entities();
}
#endif
