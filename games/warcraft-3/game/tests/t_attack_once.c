#ifdef BZ_TESTS

/* A script's "attackonce" (851985) and "attackground" (851984), issue #3070. 1.29.2, tools/parity/probes/attack-once.j and
 * attack-once-times.j: attackonce deals one blow and its order ends; at a target the unit cannot hit it is a point order
 * at its place. attackground is always a point order, and a unit without artillery walks there and stands. Ours refused
 * both, so a trap or a scripted duel that used them did nothing. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "shared/test.h"
#include "t_utils.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

static char const ao1_weapons[] =
    "ID;PWXL;N;EBB;Y3;X12\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\nC;Y1;X12;K\"sides1\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,item,ward\"\nC;Y2;X4;K\"normal\"\n"
    "C;Y2;X5;K\"normal\"\nC;Y2;X6;K11\nC;Y2;X7;K90\nC;Y2;X8;K1.35\nC;Y2;X9;K500\nC;Y2;X10;K0.5\nC;Y2;X11;K1\n"
    "C;Y2;X12;K2\nE\n";
static char const ao1_data[] =
    "ID;PWXL;N;EBB;Y4;X5\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"propWin\"\nC;Y1;X5;K\"turnRate\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K60\nC;Y2;X5;K0.6\n"
    "C;Y3;X1;K\"hgry\"\nC;Y3;X2;K\"air\"\nC;Y3;X3;K\"fly\"\n"
    "C;Y4;X1;K\"hpea\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\nC;Y4;X4;K60\nC;Y4;X5;K0.6\nE\n";

/* A Footman of player 0 at the origin, his target `gap` east of him, the order the test gives and the blows it deals. */
static cstring_t const ao1_jass =
    "globals\n"
    "  unit foot\n"
    "  unit aim\n"
    "  string heard = \"\"\n"
    "  integer blows = 0\n"
    "endglobals\n"
    /* The Footman's orders alone, as attack-once.j logged them: the paused target raises its own 851973 (#3199). */
    "function ao1_point takes nothing returns nothing\n"
    "  if GetTriggerUnit() == foot then\n"
    "    set heard = heard + \" p\" + I2S(GetIssuedOrderId())\n"
    "  endif\n"
    "endfunction\n"
    "function ao1_target takes nothing returns nothing\n"
    "  if GetTriggerUnit() == foot then\n"
    "    set heard = heard + \" t\" + I2S(GetIssuedOrderId())\n"
    "  endif\n"
    "endfunction\n"
    "function ao1_hurt takes nothing returns nothing\n"
    "  set blows = blows + 1\n"
    "endfunction\n"
    "function ao1_make takes integer owner, integer id, real gap returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  set foot = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set aim = CreateUnit(Player(owner), id, gap, 0.0, 180.0)\n"
    "  call PauseUnit(aim, true)\n"
    "  call TriggerRegisterUnitEvent(t, aim, EVENT_UNIT_DAMAGED)\n"
    "  call TriggerAddAction(t, function ao1_hurt)\n"
    "endfunction\n"
    "function ao1_is takes boolean ok, string want returns nothing\n"
    "  local string got = \"F\"\n"
    "  if ok then\n"
    "    set got = \"T\"\n"
    "  endif\n"
    "  set got = got + heard + \" \" + I2S(GetUnitCurrentOrder(foot))\n"
    "  call BJassAssert(got == want, got + \", 1.29.2 \" + want)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger p = CreateTrigger()\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(p, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(p, function ao1_point)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "  call TriggerAddAction(t, function ao1_target)\n"
    "endfunction\n"
    "function own takes nothing returns nothing\n"
    "  call ao1_make(0, 'hfoo', 90.0)\n"
    "  call ao1_is(IssueTargetOrder(foot, \"attackonce\", aim), \"T t851985 851985\")\n"
    "endfunction\n"
    "function twice takes nothing returns nothing\n"
    "  call ao1_make(0, 'hfoo', 90.0)\n"
    "  call IssueTargetOrder(foot, \"attackonce\", aim)\n"
    "  call ao1_is(IssueTargetOrder(foot, \"attackonce\", aim), \"T t851985 t851985 851985\")\n"
    "endfunction\n"
    "function flyer takes nothing returns nothing\n"
    "  call ao1_make(1, 'hgry', 300.0)\n"
    "  call ao1_is(IssueTargetOrder(foot, \"attackonce\", aim), \"T p851985 851985\")\n"
    "endfunction\n"
    "function place takes nothing returns nothing\n"
    "  call ao1_make(1, 'hfoo', 300.0)\n"
    "  call ao1_is(IssuePointOrder(foot, \"attackonce\", 300.0, 0.0), \"T p851985 851985\")\n"
    "endfunction\n"
    "function ground takes nothing returns nothing\n"
    "  call ao1_make(0, 'hfoo', 300.0)\n"
    "  call ao1_is(IssueTargetOrder(foot, \"attackground\", aim), \"T p851984 851984\")\n"
    "endfunction\n"
    /* A Peasant, whose row has a speed in the test data; without a UnitWeapons row he is as weaponless as a Sheep. */
    "function sheep takes nothing returns nothing\n"
    "  call ao1_make(1, 'hfoo', 300.0)\n"
    "  set foot = CreateUnit(Player(0), 'hpea', 0.0, 200.0, 0.0)\n"
    "  call ao1_is(IssueTargetOrder(foot, \"attackonce\", aim), \"F 0\")\n"
    "  call ao1_is(IssueTargetOrder(foot, \"attack\", aim), \"T p851983 851983\")\n"
    "endfunction\n"
    "function one_blow takes nothing returns nothing\n"
    "  call BJassAssert(blows == 1, I2S(blows) + \" blows, 1.29.2 one\")\n"
    "endfunction\n"
    "function no_blow takes nothing returns nothing\n"
    "  call BJassAssert(blows == 0, I2S(blows) + \" blows, 1.29.2 none\")\n"
    "endfunction\n"
    "function over takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitCurrentOrder(foot) == 0, I2S(GetUnitCurrentOrder(foot)) + \", 1.29.2 0\")\n"
    "endfunction\n"
    "function stays takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitCurrentOrder(foot) == 851984, I2S(GetUnitCurrentOrder(foot)) + \", 1.29.2 851984\")\n"
    "  call BJassAssert(GetUnitX(foot) > 200.0 and GetUnitX(foot) < 260.0, \"stands at \" + R2S(GetUnitX(foot)))\n"
    "endfunction\n";

static slkTestData_t *ao1_rows[2], *ao1_old[2];

static bool ao1_call(cstring_t fn) {
    jass_callbyname(level.vm, fn, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) {
        fprintf(stderr, "attack once, %s: %s\n", fn, jass_rterror_message(level.vm));
        jass_rterror_clear(level.vm);
        return false;
    }
    return true;
}

static void ao1_begin(void) {
    ao1_old[0] = G_SetSLKRows("UnitWeapons", ao1_rows[0] = parse_slk_string(ao1_weapons));
    ao1_old[1] = G_SetSLKRows("UnitData", ao1_rows[1] = parse_slk_string(ao1_data));
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = i ? kPlayerTypeComputer : kPlayerTypeHuman;
    level.time = 5000;
    T_ASSERT(run_test_jass(ao1_jass));
    level.started = level.scriptsStarted = true;
}

static void ao1_run(float seconds) {
    for (float t = 0; t < seconds; t += FRAMETIME / 1000.0f) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        G_RunEvents();
        jass_runevents(level.vm);
    }
}

static void ao1_end(void) {
    reset_entities();
    G_SetSLKRows("UnitWeapons", ao1_old[0]);
    G_SetSLKRows("UnitData", ao1_old[1]);
    FOR_LOOP(i, 2) free_slk_rows(ao1_rows[i]);
}

TEST(wc3_attack_once, one_blow_and_the_order_is_over) {
    ao1_begin();
    T_ASSERT(ao1_call("own"));
    ao1_run(5.0f);
    T_ASSERT(ao1_call("one_blow"));
    T_ASSERT(ao1_call("over"));
    ao1_end();
}

TEST(wc3_attack_once, a_second_order_is_issued_again) {
    ao1_begin();
    T_ASSERT(ao1_call("twice"));
    ao1_run(5.0f);
    T_ASSERT(ao1_call("one_blow"));
    ao1_end();
}

TEST(wc3_attack_once, what_it_cannot_hit_is_a_place_to_walk_to) {
    ao1_begin();
    T_ASSERT(ao1_call("flyer"));
    ao1_run(4.0f);
    T_ASSERT(ao1_call("no_blow"));
    T_ASSERT(ao1_call("over"));
    ao1_end();
}

TEST(wc3_attack_once, a_unit_without_a_weapon_refuses_it) {
    ao1_begin();
    T_ASSERT(ao1_call("sheep"));
    ao1_end();
}

TEST(wc3_attack_once, at_a_point_it_is_an_attack_move) {
    ao1_begin();
    T_ASSERT(ao1_call("place"));
    ao1_end();
}

TEST(wc3_attack_once, attack_ground_without_artillery_stands_there) {
    ao1_begin();
    T_ASSERT(ao1_call("ground"));
    ao1_run(5.0f);
    T_ASSERT(ao1_call("no_blow"));
    T_ASSERT(ao1_call("stays"));
    ao1_end();
}

#endif
