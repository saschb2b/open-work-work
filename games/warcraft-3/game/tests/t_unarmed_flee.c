#ifdef BZ_TESTS

/* A unit with nothing to answer a hit with runs from the enemy that hit it (#1580). Measured in 1.29.2
 * (tools/parity/probes/flee-distance.j, flee-cases.j): a Footman without Aatk, hit once by an enemy 100 to 700 away,
 * took an Attack order (851983) to the point 300 straight away from it, ran there at its full speed and stood (291 on,
 * where every 300 move of a Footman ended); one walking under a move order kept its move, one on Hold Position stood,
 * and one hit by its own player's unit stood. The engine stood every one of them. The run ends on its point, as every
 * attack-move does (t_attackmove_arrival.c, #1600). */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "t_utils.h"
#include "guard_terrain.h"

#define UFL_FRAMES 30u // frames; 3 s, past the 1.1 s 1.29.2's Footman ran
#define UFL_RUN 300.0f // map units; where 1.29.2's run was aimed, straight away from the hitter (flee-distance.j)
#define UFL_TOL 12.0f // map units; a straight walk keeps within this of its line

/* The stock Footman's weapon (t_remove_attack.c) and UnitData row, canFlee and its turn included: the fixture archive
 * has no UnitWeapons table, and its UnitData row only movetp and propWin. */
static char const ufl_weapons[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\nC;Y1;X12;K\"sides1\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,item,ward\"\nC;Y2;X4;K\"normal\"\n"
    "C;Y2;X5;K\"normal\"\nC;Y2;X6;K11\nC;Y2;X7;K90\nC;Y2;X8;K1.35\nC;Y2;X9;K500\nC;Y2;X10;K0.5\nC;Y2;X11;K1\n"
    "C;Y2;X12;K2\nE\n";
static char const ufl_data[] =
    "ID;PWXL;N;EBB;Y2;X6\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"canFlee\"\nC;Y1;X5;K\"propWin\"\n"
    "C;Y1;X6;K\"turnRate\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K1\nC;Y2;X5;K60\nC;Y2;X6;K0.6\nE\n";

/* Player 0 Footmen without Aatk, each with its hitter 300 south: f idle, m walking 800 east, h on Hold Position,
 * o hit by a Player 0 unit. The hitters are Player 1's but o's, all disarmed too. */
static cstring_t const ufl_jass =
    "globals\n"
    "  unit array s\n"
    "  unit array a\n"
    "endglobals\n"
    "function pair takes integer n, real x, integer p returns nothing\n"
    "  set s[n] = CreateUnit(Player(0), 'hfoo', x, 0.0, 270.0)\n"
    "  call UnitRemoveAbility(s[n], 'Aatk')\n"
    "  set a[n] = CreateUnit(Player(p), 'hfoo', x, -300.0, 90.0)\n"
    "  call UnitRemoveAbility(a[n], 'Aatk')\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  call pair(0, 300.0, 1)\n"
    "  call pair(1, -1000.0, 1)\n"
    "  call pair(2, 1000.0, 1)\n"
    "  call pair(3, 650.0, 0)\n"
    "endfunction\n"
    "function go takes nothing returns nothing\n"
    "  call IssuePointOrder(s[1], \"move\", -200.0, 0.0)\n"
    "  call IssueImmediateOrder(s[2], \"holdposition\")\n"
    "endfunction\n"
    "function hit takes nothing returns nothing\n"
    "  local integer n = 0\n"
    "  loop\n"
    "    exitwhen n > 3\n"
    "    call UnitDamageTarget(a[n], s[n], 10.0, true, false, ConvertAttackType(1), ConvertDamageType(4), null)\n"
    "    set n = n + 1\n"
    "  endloop\n"
    "endfunction\n";

static void ufl_run(uint32_t frames) {
    FOR_LOOP(frame, frames) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
}

static edict_t *ufl_find(uint32_t player, float x, float y) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && ent->s.player == player &&
        fabsf(ent->s.origin2.x - x) < 1.0f && fabsf(ent->s.origin2.y - y) < 1.0f) return ent;
    return NULL;
}

TEST(wc3_unarmed_flee, a_unit_that_cannot_fight_back_runs_from_its_hitter) {
    slkTestData_t *weapons = parse_slk_string(ufl_weapons), *data = parse_slk_string(ufl_data);
    slkTestData_t *old_weapons = G_SetSLKRows("UnitWeapons", weapons), *old_data = G_SetSLKRows("UnitData", data);
    edict_t *f, *m, *h, *o;
    vec2_t mpos, fpt;
    reset_entities(); setup_test_world(); guard_terrain(); level.time = 1000; /* a walkable 4096 square */
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman; /* an empty slot's units are no enemy */
    T_ASSERT(run_test_jass(ufl_jass));
    level.started = level.scriptsStarted = true;
    f = ufl_find(0, 300.0f, 0.0f), m = ufl_find(0, -1000.0f, 0.0f), h = ufl_find(0, 1000.0f, 0.0f);
    o = ufl_find(0, 650.0f, 0.0f);
    T_NOT_NULL(f); T_NOT_NULL(m); T_NOT_NULL(h); T_NOT_NULL(o);
    if (f && m && h && o) {
        jass_callbyname(level.vm, "go", false);
        ufl_run(2);
        mpos = m->s.origin2;
        jass_callbyname(level.vm, "hit", false);
        ufl_run(UFL_FRAMES / 3);
        T_EQ(G_GetCurrentOrderId(f), G_OrderId("attack")); /* the run is an Attack order */
        T_ASSERT(G_GetIssuedOrderPoint(f, &fpt) && fabsf(fpt.x - 300.0f) < 1.0f && fabsf(fpt.y - UFL_RUN) < 1.0f);
        ufl_run(UFL_FRAMES - UFL_FRAMES / 3);
        T_EQ(G_GetCurrentOrderId(f), 0u); /* ended where it ran to */
        T_ASSERT(fabsf(f->s.origin2.x - 300.0f) < UFL_TOL && fabsf(f->s.origin2.y - UFL_RUN) < UFL_TOL);
        T_ASSERT(m->s.origin2.x > mpos.x + 500.0f && fabsf(m->s.origin2.y) < UFL_TOL); /* kept its move east */
        T_ASSERT(fabsf(h->s.origin2.x - 1000.0f) < 1.0f && fabsf(h->s.origin2.y) < 1.0f);
        T_ASSERT(fabsf(o->s.origin2.x - 650.0f) < 1.0f && fabsf(o->s.origin2.y) < 1.0f);
    }
    G_SetSLKRows("UnitWeapons", old_weapons); G_SetSLKRows("UnitData", old_data);
    free_slk_rows(weapons); free_slk_rows(data);
    reset_entities();
}
#endif
