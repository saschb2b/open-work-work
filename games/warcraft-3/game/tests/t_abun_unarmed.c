#ifdef BZ_TESTS

/* #1719: a unit given Cargo Hold (Orc Burrow), UnitAddAbility(u, 'Abun'), has no weapon while it carries nobody, as
 * an empty Burrow. Measured in 1.29.2 (tools/parity/probes/abun-disarm.j), Player 0 Footmen with Abun beside paused
 * Player 1 Footmen without Aatk: c, hit once for 10, took an Attack order (851983) and ran 291 straight away; h on
 * Hold Position with its enemy 90 away never hit it; g ordered to attack its enemy 200 away answered true, walked 113
 * towards it and stood, the enemy unhurt. The engine kept their weapons: c stood and h and g hit their enemies. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "t_utils.h"
#include "guard_terrain.h"

#define ABU_FRAMES 30u // frames; 3 s, past the 1.1 s 1.29.2's Footman ran and the 1.35 s cooldown of a swing
#define ABU_RUN 300.0f // map units; where 1.29.2's run was aimed, straight away from the hitter (t_unarmed_flee.c)
#define ABU_TOL 12.0f // map units; a straight walk keeps within this of its line

/* The stock Footman's weapon and UnitData row (t_unarmed_flee.c): the fixture archive has neither. */
static char const abu_weapons[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\nC;Y1;X12;K\"sides1\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,item,ward\"\nC;Y2;X4;K\"normal\"\n"
    "C;Y2;X5;K\"normal\"\nC;Y2;X6;K11\nC;Y2;X7;K90\nC;Y2;X8;K1.35\nC;Y2;X9;K500\nC;Y2;X10;K0.5\nC;Y2;X11;K1\n"
    "C;Y2;X12;K2\nE\n";
static char const abu_data[] =
    "ID;PWXL;N;EBB;Y2;X6\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"canFlee\"\nC;Y1;X5;K\"propWin\"\n"
    "C;Y1;X6;K\"turnRate\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K1\nC;Y2;X5;K60\nC;Y2;X6;K0.6\nE\n";

/* The stock Cargo Hold (Orc Burrow) row: the fixture archive has none, and UnitAddAbility takes only a known id. */
static char const abu_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\n"
    "C;Y2;X1;K\"Abun\"\nC;Y2;X2;K\"Abun\"\nC;Y2;X3;K\"ground,friend,vuln,invu\"\nC;Y2;X4;K200\nC;Y2;X5;K4\nE\n";

/* Each Player 0 Footman with Abun has its paused, disarmed Player 1 Footman d east: c (300, hit once), h (90, Hold
 * Position), g (200, which the test orders to attack it). */
static cstring_t const abu_jass =
    "globals\n"
    "  unit array s\n"
    "  unit array t\n"
    "endglobals\n"
    "function pair takes integer n, real x, real d returns nothing\n"
    "  set s[n] = CreateUnit(Player(0), 'hfoo', x, 0.0, 0.0)\n"
    "  call UnitAddAbility(s[n], 'Abun')\n"
    "  set t[n] = CreateUnit(Player(1), 'hfoo', x + d, 0.0, 180.0)\n"
    "  call UnitRemoveAbility(t[n], 'Aatk')\n"
    "  call PauseUnit(t[n], true)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  call pair(0, -1200.0, 300.0)\n"
    "  call pair(1, -200.0, 90.0)\n"
    "  call pair(2, 800.0, 200.0)\n"
    "endfunction\n"
    "function go takes nothing returns nothing\n"
    "  call UnitDamageTarget(t[0], s[0], 10.0, true, false, ConvertAttackType(1), ConvertDamageType(4), null)\n"
    "  call IssueImmediateOrder(s[1], \"holdposition\")\n"
    "endfunction\n";

static void abu_run(uint32_t frames) {
    FOR_LOOP(frame, frames) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
}

static edict_t *abu_find(uint32_t player, float x) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && ent->s.player == player &&
        fabsf(ent->s.origin2.x - x) < 1.0f && fabsf(ent->s.origin2.y) < 1.0f) return ent;
    return NULL;
}

TEST(wc3_abun_unarmed, a_cargo_hold_unit_flees_and_never_hits) {
    slkTestData_t *weapons = parse_slk_string(abu_weapons), *data = parse_slk_string(abu_data);
    slkTestData_t *old_weapons = G_SetSLKRows("UnitWeapons", weapons), *old_data = G_SetSLKRows("UnitData", data);
    slkTestData_t *abilities = parse_slk_string(abu_abilities), *old_abilities = G_SetSLKRows("AbilityData", abilities);
    edict_t *c, *h, *ht, *g, *gt;
    vec2_t cpt;
    reset_entities(); setup_test_world(); guard_terrain(); level.time = 1000; /* a walkable 4096 square */
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman; /* an empty slot's units are no enemy */
    T_ASSERT(run_test_jass(abu_jass));
    level.started = level.scriptsStarted = true;
    c = abu_find(0, -1200.0f), h = abu_find(0, -200.0f), ht = abu_find(1, -110.0f);
    g = abu_find(0, 800.0f), gt = abu_find(1, 1000.0f);
    T_NOT_NULL(c); T_NOT_NULL(h); T_NOT_NULL(ht); T_NOT_NULL(g); T_NOT_NULL(gt);
    if (c && h && ht && g && gt) {
        float const hlife = ht->health.value, glife = gt->health.value;
        jass_callbyname(level.vm, "go", false);
        T_ASSERT(G_IssueUnitTargetOrder(g, "attack", gt, false, 0)); /* IssueTargetOrder answered true */
        abu_run(ABU_FRAMES / 3);
        T_EQ(G_GetCurrentOrderId(c), G_OrderId("attack")); /* the run is an Attack order */
        T_ASSERT(G_GetIssuedOrderPoint(c, &cpt) && fabsf(cpt.x - (-1200.0f - ABU_RUN)) < 1.0f && fabsf(cpt.y) < 1.0f);
        abu_run(ABU_FRAMES - ABU_FRAMES / 3);
        T_ASSERT(fabsf(c->s.origin2.x - (-1200.0f - ABU_RUN)) < ABU_TOL && fabsf(c->s.origin2.y) < ABU_TOL);
        T_FEQ(ht->health.value, hlife, 0.01f); /* on Hold Position it never hit */
        T_FEQ(gt->health.value, glife, 0.01f); /* nor under an attack order */
        T_ASSERT(g->s.origin2.x > 850.0f); /* it walked towards its enemy */
        T_EQ(G_GetCurrentOrderId(g), 0u); /* and stood */
    }
    G_SetSLKRows("UnitWeapons", old_weapons); G_SetSLKRows("UnitData", old_data); G_SetSLKRows("AbilityData", old_abilities);
    free_slk_rows(weapons); free_slk_rows(data); free_slk_rows(abilities);
    reset_entities();
}
#endif
