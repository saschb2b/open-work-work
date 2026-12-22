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
#define UFL_STEP 190.0f // map units; a creep's step from a Footman, its range 90 and 100 on (creep-flee.j)
#define UFL_SHORT 20.0f // map units; a Move ends short of its point, 1.29.2's Gnoll 11 and the fixture's Footman 15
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

/* Two armed Player 0 Footmen, each with an enemy 300 south that a script lets hit it: the one at -800 is invulnerable,
 * the one at 800 is not. The Footmen look only 60 far, so that nothing but the hit sets them going. */
static cstring_t const ufl_armed_jass =
    "globals\n"
    "  unit array s\n"
    "  unit array a\n"
    "endglobals\n"
    "function pair takes integer n, real x returns nothing\n"
    "  set s[n] = CreateUnit(Player(0), 'hfoo', x, 0.0, 270.0)\n"
    "  call SetUnitAcquireRange(s[n], 60.0)\n"
    "  set a[n] = CreateUnit(Player(1), 'hfoo', x, -300.0, 90.0)\n"
    "  call UnitRemoveAbility(a[n], 'Aatk')\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  call pair(0, -800.0)\n"
    "  call SetUnitInvulnerable(a[0], true)\n"
    "  call pair(1, 800.0)\n"
    "endfunction\n"
    "function hit takes nothing returns nothing\n"
    "  call UnitDamageTarget(a[0], s[0], 10.0, true, false, ConvertAttackType(1), ConvertDamageType(4), null)\n"
    "  call UnitDamageTarget(a[1], s[1], 10.0, true, false, ConvertAttackType(1), ConvertDamageType(4), null)\n"
    "endfunction\n";

/* Two creeps 200 apart and an armed, paused and invulnerable Player 1 Footman 300 south of the first, which it hits. */
static cstring_t const ufl_creep_jass =
    "globals\n"
    "  unit s = null\n"
    "  unit a = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set s = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 0.0, 0.0, 270.0)\n"
    "  call SetUnitAcquireRange(s, 60.0)\n"
    "  call SetUnitAcquireRange(CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 200.0, 0.0, 270.0), 60.0)\n"
    "  set a = CreateUnit(Player(1), 'hfoo', 0.0, -300.0, 90.0)\n"
    "  call SetUnitInvulnerable(a, true)\n"
    "  call PauseUnit(a, true)\n"
    "endfunction\n"
    "function hit takes nothing returns nothing\n"
    "  call UnitDamageTarget(a, s, 10.0, true, false, ConvertAttackType(1), ConvertDamageType(4), null)\n"
    "endfunction\n";

static slkTestData_t *ufl_rows[2], *ufl_old[2]; /* the scene's UnitWeapons and UnitData, and those it replaces */

static void ufl_begin(cstring_t jass) {
    ufl_rows[0] = parse_slk_string(ufl_weapons), ufl_rows[1] = parse_slk_string(ufl_data);
    ufl_old[0] = G_SetSLKRows("UnitWeapons", ufl_rows[0]), ufl_old[1] = G_SetSLKRows("UnitData", ufl_rows[1]);
    reset_entities(); setup_test_world(); guard_terrain(); level.time = 1000; /* a walkable 4096 square */
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman; /* an empty slot's units are no enemy */
    T_ASSERT(run_test_jass(jass));
    level.started = level.scriptsStarted = true;
}

static void ufl_end(void) {
    G_SetSLKRows("UnitWeapons", ufl_old[0]); G_SetSLKRows("UnitData", ufl_old[1]);
    FOR_LOOP(i, 2) free_slk_rows(ufl_rows[i]);
    reset_entities();
}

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
    edict_t *f, *m, *h, *o;
    vec2_t mpos, fpt;
    ufl_begin(ufl_jass);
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
    ufl_end();
}

/* Fix (#2139): an armed Footman runs the same way from an enemy it cannot hurt because that one is invulnerable, by a
 * script or under Divine Shield (1.29.2, hit-by-invulnerable.j). Ours went for it and struck it for nothing. */
TEST(wc3_unarmed_flee, an_armed_unit_runs_from_an_invulnerable_hitter) {
    edict_t *f, *g;
    vec2_t fpt;
    ufl_begin(ufl_armed_jass);
    f = ufl_find(0, -800.0f, 0.0f), g = ufl_find(0, 800.0f, 0.0f);
    T_NOT_NULL(f); T_NOT_NULL(g);
    if (f && g) {
        ufl_run(2);
        jass_callbyname(level.vm, "hit", false);
        T_EQ(G_GetCurrentOrderId(f), G_OrderId("attack"));
        T_ASSERT(G_GetIssuedOrderPoint(f, &fpt) && fabsf(fpt.x + 800.0f) < 1.0f && fabsf(fpt.y - UFL_RUN) < 1.0f);
        T_EQ(G_GetCurrentOrderId(g), 0u); /* a counterattack is no order */
        T_ASSERT(g->goalentity == ufl_find(1, 800.0f, -300.0f));
        ufl_run(UFL_FRAMES);
        T_ASSERT(fabsf(f->s.origin2.x + 800.0f) < UFL_TOL && fabsf(f->s.origin2.y - UFL_RUN) < UFL_TOL);
        T_ASSERT(g->s.origin2.y < -100.0f);
    }
    ufl_end();
}

/* Fix (#2139): a creep steps out of that enemy's reach, its range (90) and 100 on, under a Move order, and stands there
 * for good. Its neighbour hears nothing (1.29.2, creep-flee.j). Ours went for the enemy together. The fog is worked out:
 * the four neutral owners have no sight in it, and a creep that asked for its own stood at its enemy's feet. */
TEST(wc3_unarmed_flee, a_creep_steps_out_of_an_invulnerable_hitters_reach) {
    edict_t *creep, *mate;
    vec2_t to;
    ufl_begin(ufl_creep_jass);
    creep = ufl_find(PLAYER_NEUTRAL_AGGRESSIVE, 0.0f, 0.0f), mate = ufl_find(PLAYER_NEUTRAL_AGGRESSIVE, 200.0f, 0.0f);
    T_NOT_NULL(creep); T_NOT_NULL(mate);
    if (creep && mate) {
        G_FowInit();
        G_FowConnectPlayer(0);
        G_FowUpdate();
        ufl_run(2);
        jass_callbyname(level.vm, "hit", false);
        T_EQ(G_GetCurrentOrderId(creep), G_OrderId("move"));
        T_ASSERT(G_GetIssuedOrderPoint(creep, &to) && fabsf(to.x) < 1.0f && fabsf(to.y - UFL_STEP) < 1.0f);
        ufl_run(3 * UFL_FRAMES);
        T_EQ(G_GetCurrentOrderId(creep), 0u);
        T_ASSERT(fabsf(creep->s.origin2.x) < UFL_TOL && fabsf(creep->s.origin2.y - UFL_STEP) < UFL_SHORT);
        T_ASSERT(fabsf(mate->s.origin2.x - 200.0f) < 1.0f && fabsf(mate->s.origin2.y) < 1.0f);
        G_FowShutdown();
    }
    ufl_end();
}
#endif
