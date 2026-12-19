#ifdef BZ_TESTS
/*
 * t_unit_facing.c — the drawn facing GetUnitFacing reports trails the gameplay facing by the UnitData orientInterp
 * curve, and a spawn or a placement sets both at once (#1493, m_facing.c).
 *
 * Warcraft III.exe 1.29.2 turns the mover's visual facing (mover + 0xc8, what GetUnitFacing reads at 0x497650) toward
 * its facing once per 0.03 s update: the speed gains accel an update up to vmax, eased within slow of the goal, from the
 * table at 0x1162c00 by orientInterp (docs/games/warcraft-3/unit-facing.md). The engine snapped both at once.
 * Covered: two units of orientInterp 3 and 0 after SetUnitFacing, through G_RunFrame, against the curve worked by hand;
 * CreateUnit, RestoreUnit and BlzSetUnitFacingEx leave nothing to trail; a save in the middle of a turn goes on with it.
 */
#include "test.h"
#include "t_utils.h"

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define UFC_FRAMES 40 // ticks; the bound of the settle loop, above the 21 the orientInterp 3 turn of 90 degrees takes

/* Footman u (orientInterp 3) and Rifleman v (orientInterp 0, the stock default), both looking east, created by a
 * script whose main then runs the test's lines. Non-stock levels so the test cannot pass on one hardcoded curve. */
typedef struct { slkTestData_t *rows, *old; edict_t *unit, *other; bool ok; } ufcFix_t;

static void ufc_setup(ufcFix_t *fix, cstring_t main) {
    static char const units[] =
        "ID;PWXL;N;EBB;Y3;X4\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"movetp\"\nC;Y1;X3;K\"turnRate\"\nC;Y1;X4;K\"orientInterp\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"foot\"\nC;Y2;X3;K0.6\nC;Y2;X4;K3\n"
        "C;Y3;X1;K\"hrif\"\nC;Y3;X2;K\"foot\"\nC;Y3;X3;K0.6\nC;Y3;X4;K0\nE\n";
    char src[2048];
    reset_entities(); setup_test_world(); level.time = 0; level.started = true;
    fix->rows = parse_slk_string(units); fix->old = G_SetSLKRows("UnitData", fix->rows);
    snprintf(src, sizeof(src),
        "globals\n"
        "  unit u = null\n"
        "  unit v = null\n"
        "endglobals\n"
        "function near takes real a, real b returns boolean\n"
        "  return a - b < 0.001 and b - a < 0.001\n"
        "endfunction\n"
        "function ufc_first takes nothing returns nothing\n"
        "  call BJassAssert(near(GetUnitFacing(u), 1.7189), \"GetUnitFacing reads the drawn facing\")\n"
        "endfunction\n"
        "function ufc_east takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitFacing(u) == 0.0, \"east is 0\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set v = CreateUnit(Player(0), 'hrif', 300.0, 300.0, 0.0)\n"
        "%s"
        "endfunction\n", main);
    fix->ok = run_test_jass(src);
    fix->unit = fix->other = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) fix->unit = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','r','i','f')) fix->other = ent;
}

static void ufc_done(ufcFix_t *fix) {
    G_SetSLKRows("UnitData", fix->old); free_slk_rows(fix->rows);
    level.started = false; reset_entities(); setup_test_world();
}

/* One server tick through the real scheduler; from game time 0 the ticks hold 3, 3 and 4 movement updates. */
static void ufc_frame(void) { level.time += FRAMETIME; G_RunFrame(); }

/* SetUnitFacing turns the gameplay facing; the drawn one follows by the profile's curve. orientInterp 3 (accel 0.005,
 * vmax 0.1, slow 1.2): k updates turn 0.0025 k (k + 1), 0.03 rad after 3 and 0.275 rad after 10. orientInterp 0
 * (accel 0.07, vmax 0.2): 0.07 + 0.14 + 0.2 = 0.41 rad after 3. Both end exactly on 90 degrees. */
TEST(wc3_unit_facing, get_unit_facing_trails_set_unit_facing_by_orient_interp) {
    ufcFix_t fix;
    ufc_setup(&fix,
        "  call SetUnitFacing(u, 90.0)\n"
        "  call SetUnitFacing(v, 90.0)\n"
        "  call BJassAssert(near(GetUnitFacing(u), 0.0), \"the drawn facing has not turned before a tick\")\n");
    T_ASSERT(fix.ok && fix.unit && fix.other);
    if (fix.unit && fix.other) {
        ufc_frame();
        T_FEQ(fix.unit->s.angle, 0.03f, 0.0001f);
        T_FEQ(fix.other->s.angle, 0.41f, 0.0001f);
        T_FEQ(fix.unit->facing, (float)M_PI / 2, 0.0001f);
        jass_callbyname(level.vm, "ufc_first", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        ufc_frame(); ufc_frame();
        T_FEQ(fix.unit->s.angle, 0.275f, 0.0001f);
        FOR_LOOP(i, UFC_FRAMES) ufc_frame();
        T_FEQ(fix.unit->s.angle, (float)M_PI / 2, 0.00001f);
        T_FEQ(fix.other->s.angle, (float)M_PI / 2, 0.00001f);
        T_EQ(fix.unit->turnvel, 0.0f);
    }
    ufc_done(&fix);
}

/* A unit created, restored from a game cache at a new spot, or turned by BlzSetUnitFacingEx shows its facing at once:
 * nothing is left for the drawn facing to swing through. */
TEST(wc3_unit_facing, spawn_and_placement_set_both_angles) {
    ufcFix_t fix;
    ufc_setup(&fix,
        "  local gamecache c = InitGameCache(\"oww-test-unit-facing-memory-only.w3v\")\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 135.0)\n"
        "  call BJassAssert(near(GetUnitFacing(u), 135.0), \"a new unit shows its facing\")\n"
        "  call FlushStoredMission(c, \"m\")\n"
        "  call BJassAssert(StoreUnit(c, \"m\", \"k\", u), \"StoreUnit failed\")\n"
        "  call RemoveUnit(u)\n"
        "  set u = RestoreUnit(c, \"m\", \"k\", Player(0), 512.0, -256.0, 200.0)\n"
        "  call BJassAssert(near(GetUnitFacing(u), 200.0), \"a restored unit shows its facing\")\n"
        "  call BlzSetUnitFacingEx(v, 270.0)\n"
        "  call BJassAssert(near(GetUnitFacing(v), 270.0), \"BlzSetUnitFacingEx turns the drawn facing too\")\n");
    T_ASSERT(fix.ok && fix.unit && fix.other);
    if (fix.unit && fix.other) {
        T_FEQ(remainderf(fix.unit->facing - DEG2RAD(200.0f), 2.0f * (float)M_PI), 0.0f, 0.0001f);
        ufc_frame();
        T_FEQ(remainderf(fix.unit->s.angle - DEG2RAD(200.0f), 2.0f * (float)M_PI), 0.0f, 0.0001f);
        T_FEQ(remainderf(fix.other->s.angle - DEG2RAD(270.0f), 2.0f * (float)M_PI), 0.0f, 0.0001f);
        T_EQ(fix.unit->turnvel, 0.0f);
        T_EQ(fix.other->turnvel, 0.0f);
    }
    ufc_done(&fix);
}

/* A drawn facing a float's rounding below east is 0 degrees (remove-move.j); adding the full turn read 360. */
TEST(wc3_unit_facing, a_hair_below_east_reads_0) {
    ufcFix_t fix;
    ufc_setup(&fix, "");
    T_ASSERT(fix.ok && fix.unit);
    if (fix.unit) {
        fix.unit->s.angle = -1e-7f;
        jass_callbyname(level.vm, "ufc_east", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
    }
    ufc_done(&fix);
}

/* A save taken one tick into the orientInterp 3 turn keeps both angles and the turn speed (save 227): the next tick
 * turns updates 4 to 6, to 0.0025 * 6 * 7 = 0.105 rad, as an unsaved game does. */
TEST(wc3_unit_facing, a_save_mid_turn_keeps_the_turn) {
    cstring_t filename = Test_TempPath("wc3-unit-facing-save.bin");
    ufcFix_t fix;
    ufc_setup(&fix, "  call SetUnitFacing(u, 90.0)\n");
    T_ASSERT(fix.ok && fix.unit);
    if (fix.unit) {
        uint32_t const index = (uint32_t)(fix.unit - g_edicts);
        ufc_frame();
        T_ASSERT(WriteGame(filename));
        g_edicts[index].facing = g_edicts[index].s.angle = g_edicts[index].turnvel = 0;
        T_ASSERT(ReadGame(filename));
        T_FEQ(g_edicts[index].facing, (float)M_PI / 2, 0.0001f);
        T_FEQ(g_edicts[index].s.angle, 0.03f, 0.0001f);
        T_FEQ(g_edicts[index].turnvel, 0.015f, 0.0001f);
        ufc_frame();
        T_FEQ(g_edicts[index].s.angle, 0.105f, 0.0001f);
        remove(filename);
    }
    ufc_done(&fix);
}

#endif
