#ifdef BZ_TESTS

/* An attack-move ends where a move to the same point ends (#1600). Measured in 1.29.2
 * (tools/parity/probes/attackmove-end.j): Footmen ordered to "attack" and to "move" 300 north and 400 east in open
 * ground stood on one spot each pair, 8 and 11 short of the point (#1601). The engine's move reached the point, its
 * attack-move stood 30 and 22 short: the attack-move snapped onto its point only once a flow field had been built
 * for it, which a straight walk never asks for. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "t_utils.h"
#include "guard_terrain.h"

#define AMA_FRAMES 30u // frames; 3 s, past the 1.5 s 1.29.2's Footman took for 400

/* The stock Footman's weapon (t_remove_attack.c) and its UnitData walk columns: the fixture archive has no UnitWeapons
 * table, and its UnitData row only movetp and propWin. */
static char const ama_weapons[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\nC;Y1;X12;K\"sides1\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,item,ward\"\nC;Y2;X4;K\"normal\"\n"
    "C;Y2;X5;K\"normal\"\nC;Y2;X6;K11\nC;Y2;X7;K90\nC;Y2;X8;K1.35\nC;Y2;X9;K500\nC;Y2;X10;K0.5\nC;Y2;X11;K1\n"
    "C;Y2;X12;K2\nE\n";
static char const ama_data[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"propWin\"\nC;Y1;X5;K\"turnRate\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K60\nC;Y2;X5;K0.6\nE\n";

/* Player 0 Footmen facing north: a1 and m1 go 300 north, a3 and m3 400 east, by "attack" and by "move". */
static cstring_t const ama_jass =
    "globals\n"
    "  unit array u\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set u[1] = CreateUnit(Player(0), 'hfoo', -1200.0, 0.0, 90.0)\n"
    "  set u[2] = CreateUnit(Player(0), 'hfoo', -800.0, 0.0, 90.0)\n"
    "  set u[3] = CreateUnit(Player(0), 'hfoo', -400.0, -600.0, 90.0)\n"
    "  set u[4] = CreateUnit(Player(0), 'hfoo', -400.0, 600.0, 90.0)\n"
    "endfunction\n"
    "function go takes nothing returns nothing\n"
    "  call IssuePointOrder(u[1], \"attack\", -1200.0, 300.0)\n"
    "  call IssuePointOrder(u[2], \"move\", -800.0, 300.0)\n"
    "  call IssuePointOrder(u[3], \"attack\", 0.0, -600.0)\n"
    "  call IssuePointOrder(u[4], \"move\", 0.0, 600.0)\n"
    "endfunction\n";

static edict_t *ama_find(float x, float y) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') &&
        fabsf(ent->s.origin2.x - x) < 1.0f && fabsf(ent->s.origin2.y - y) < 1.0f) return ent;
    return NULL;
}

static float ama_left(edict_t const *ent, float x, float y) {
    return Vector2_distance(&ent->s.origin2, &MAKE(vec2_t, x, y));
}

static void ama_run(float collision) {
    slkTestData_t *weapons = parse_slk_string(ama_weapons), *data = parse_slk_string(ama_data);
    slkTestData_t *old_weapons = G_SetSLKRows("UnitWeapons", weapons), *old_data = G_SetSLKRows("UnitData", data);
    edict_t *a1, *m1, *a3, *m3;
    reset_entities(); setup_test_world(); guard_terrain(); level.time = 1000; /* a walkable 4096 square */
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass(ama_jass));
    level.started = level.scriptsStarted = true;
    a1 = ama_find(-1200.0f, 0.0f), m1 = ama_find(-800.0f, 0.0f), a3 = ama_find(-400.0f, -600.0f);
    m3 = ama_find(-400.0f, 600.0f);
    T_NOT_NULL(a1); T_NOT_NULL(m1); T_NOT_NULL(a3); T_NOT_NULL(m3);
    if (a1 && m1 && a3 && m3) {
        a1->collision = m1->collision = a3->collision = m3->collision = collision;
        jass_callbyname(level.vm, "go", false);
        FOR_LOOP(frame, AMA_FRAMES) {
            level.time += FRAMETIME;
            globals.RunFrame();
            CM_ProcessPathJobs(65536);
        }
        T_EQ(G_GetCurrentOrderId(a1), 0u); /* both orders have ended */
        T_EQ(G_GetCurrentOrderId(a3), 0u);
        if (collision) {
            T_FEQ(ama_left(a1, -1200.0f, 300.0f), 8.4f, 0.1f);
            T_FEQ(ama_left(a3, 0.0f, -600.0f), 11.2f, 1.0f);
        }
        T_FEQ(ama_left(a1, -1200.0f, 300.0f), ama_left(m1, -800.0f, 300.0f), 1.0f);
        T_FEQ(ama_left(a3, 0.0f, -600.0f), ama_left(m3, 0.0f, 600.0f), 1.0f);
    }
    G_SetSLKRows("UnitWeapons", old_weapons); G_SetSLKRows("UnitData", old_data);
    free_slk_rows(weapons); free_slk_rows(data);
    reset_entities();
}
TEST(wc3_attackmove_arrival, an_attack_move_ends_where_a_move_ends) { ama_run(0); }

TEST(wc3_attackmove_arrival, a_footman_stops_short_on_both_orders) { ama_run(31); }
#endif
