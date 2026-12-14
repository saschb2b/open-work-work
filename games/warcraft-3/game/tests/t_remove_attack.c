#ifdef BZ_TESTS

/* UnitRemoveAbility(u, 'Aatk') disarms a unit, a common custom-map idiom for units that must never fight. Measured in
 * 1.29.2 (tools/parity/probes/remove-attack.j): an armed Footman has Aatk at level 1, removing it answers true and
 * leaves level 0, a second removal and UnitAddAbility(u, 'Aatk') answer false, and the unit never attacks again,
 * acquired, retaliating or ordered. The engine listed no Aatk, so the removal answered false and changed nothing:
 * the disarmed units of tools/parity/probes/unarmed-flee.j fought each other. Still open (#1602): 1.29.2 answers true
 * to the "attack" order. How a disarmed unit runs from a hit is t_unarmed_flee.c. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "t_utils.h"

#define RAT_FRAMES 40u // frames; 4 s, several acquisition scans and Footman attack cooldowns

/* 1.29.2's Footman weapon (weapsOn 1, 12 to 13 damage every 1.35 s within 90) and its ground target type: the fixture
 * archive has no UnitWeapons table. */
static char const rat_weapons[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\nC;Y1;X12;K\"sides1\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,item,ward\"\nC;Y2;X4;K\"normal\"\n"
    "C;Y2;X5;K\"normal\"\nC;Y2;X6;K11\nC;Y2;X7;K90\nC;Y2;X8;K1.35\nC;Y2;X9;K500\nC;Y2;X10;K0.5\nC;Y2;X11;K1\n"
    "C;Y2;X12;K2\nE\n";
static char const rat_data[] =
    "ID;PWXL;N;EBB;Y2;X3\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nE\n";

/* c (Player 0) and d (Player 1) stand 100 apart, inside each other's acquisition range. */
static cstring_t const rat_jass =
    "globals\n"
    "  unit c = null\n"
    "  unit d = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set c = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set d = CreateUnit(Player(1), 'hfoo', 100.0, 0.0, 180.0)\n"
    "  call BJassAssert(GetUnitAbilityLevel(c, 'Aatk') == 1, \"an armed Footman has Aatk at level 1\")\n"
    "  call BJassAssert(UnitRemoveAbility(c, 'Aatk'), \"removing Aatk answers true\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(c, 'Aatk') == 0, \"then its level is 0\")\n"
    "  call BJassAssert(not UnitRemoveAbility(c, 'Aatk'), \"a second removal answers false\")\n"
    "  call BJassAssert(not UnitAddAbility(c, 'Aatk'), \"Aatk cannot be given back\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(c, 'Aatk') == 0, \"and stays at 0\")\n"
    "endfunction\n"
    "function order takes nothing returns nothing\n"
    "  call IssueTargetOrder(c, \"attack\", d)\n"
    "endfunction\n";

/* Whole game frames, the scheduler that runs acquisition, attacks and their damage points. */
static void rat_run(void) {
    FOR_LOOP(frame, RAT_FRAMES) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
}

static bool rat_attacking(edict_t const *ent, edict_t const *target) {
    return ent->currentmove && ent->currentmove->proc == CAbilityAttack && ent->goalentity == target;
}

static edict_t *rat_find(uint32_t player) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && ent->s.player == player) return ent;
    return NULL;
}

TEST(wc3_remove_attack, a_unit_without_aatk_never_attacks) {
    slkTestData_t *weapons = parse_slk_string(rat_weapons), *data = parse_slk_string(rat_data);
    slkTestData_t *old_weapons = G_SetSLKRows("UnitWeapons", weapons), *old_data = G_SetSLKRows("UnitData", data);
    edict_t *c, *d;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman; /* an empty slot's units are no enemy */
    T_ASSERT(run_test_jass(rat_jass));
    level.started = level.scriptsStarted = true;
    c = rat_find(0), d = rat_find(1);
    T_NOT_NULL(c); T_NOT_NULL(d);
    if (c && d) {
        T_ASSERT(unit_has_attack(d));
        T_ASSERT(!unit_has_attack(c));
        T_ASSERT(!S_AttackCanTarget(c, d));
        rat_run();
        T_ASSERT(rat_attacking(d, c)); /* the control: d, still armed, acquired c */
        T_ASSERT(!rat_attacking(c, d));
        jass_callbyname(level.vm, "order", false);
        rat_run();
        T_ASSERT(!rat_attacking(c, d));
    }
    G_SetSLKRows("UnitWeapons", old_weapons); G_SetSLKRows("UnitData", old_data);
    free_slk_rows(weapons); free_slk_rows(data);
    reset_entities();
}
#endif
