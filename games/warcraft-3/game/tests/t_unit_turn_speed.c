#ifdef BZ_TESTS
/*
 * t_unit_turn_speed.c — SetUnitTurnSpeed, GetUnitTurnSpeed and GetUnitDefaultTurnSpeed, and GetUnitDefaultMoveSpeed.
 *
 * Retail (Warcraft III.exe 1.29.2) creates a unit with its UnitData turnRate as the mover's turn speed, the field
 * SetUnitTurnSpeed writes (modulo 2 pi, floored at 0.001) and GetUnitTurnSpeed reads; GetUnitDefaultTurnSpeed returns
 * the type's turnRate (group-attack-chase-gaps.md, "Turn speed"). The natives wrote unitinfo.TurnSpeed, which the
 * turning code did not read and spawn never set, so a cinematic's SetUnitTurnSpeed changed nothing and both getters
 * returned 0. GetUnitDefaultMoveSpeed returned the unit's current base speed instead of the type's spd.
 * Covered: half a circle takes the ticks the script's turn speed says, the getters return the set value and the
 * type's turnRate, the floor, a set speed survives a save, and the move speed's Default getter.
 */
#include "test.h"
#include "t_utils.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define TS_LIMIT 64 // ticks; the bound of the turn loop, above the 10 the slowest case takes

/* Two Footmen, u (unit) and v (other), of a row with a turnRate of 0.6, retail's Footman value (the fixture's
 * UnitData has no turnRate column), created by a script whose main then runs the test's lines. */
typedef struct { slkTestData_t *rows, *old; edict_t *unit, *other; bool ok; } turnFix_t;

static void ts_setup(turnFix_t *fix, cstring_t main) {
    static char const units[] =
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"movetp\"\nC;Y1;X3;K\"propWin\"\nC;Y1;X4;K\"turnRate\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"foot\"\nC;Y2;X3;K60\nC;Y2;X4;K0.6\nE\n";
    char src[2048];
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->rows = parse_slk_string(units); fix->old = G_SetSLKRows("UnitData", fix->rows);
    snprintf(src, sizeof(src),
        "globals\n"
        "  unit u = null\n"
        "  unit v = null\n"
        "endglobals\n"
        "function near takes real a, real b returns boolean\n"
        "  return a - b < 0.0001 and b - a < 0.0001\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set v = CreateUnit(Player(0), 'hfoo', 300.0, 300.0, 0.0)\n"
        "%s"
        "endfunction\n", main);
    fix->ok = run_test_jass(src);
    fix->unit = fix->other = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) {
        if (!fix->unit) fix->unit = ent;
        else fix->other = ent;
    }
}

static void ts_done(turnFix_t *fix) {
    G_SetSLKRows("UnitData", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* Simulation ticks until the unit, looking west, faces a goal due east; 0 when it never does. The turn begins at game
 * time 0 and each tick turns the 30 ms movement updates that fall in it (t_turn_rate.c). */
static uint32_t ts_half_circle(edict_t *ent) {
    ent->s.angle = (float)M_PI;
    ent->goalentity = alloc_test_unit(MAKEFOURCC('h','p','e','a'), ent->s.origin2.x + 200.0f, ent->s.origin2.y);
    level.time = 0;
    FOR_LOOP(i, TS_LIMIT) {
        level.time += FRAMETIME;
        unit_facegoal(ent);
        if (acosf(cosf(ent->s.angle)) <= 0.001f) return i + 1;
    }
    return 0;
}

/* Spawn takes the type's turnRate: half a circle at 0.6 is 6 updates, 0.18 s, 2 ticks; a script's 0.2 is 16 updates,
 * 0.48 s, 5 ticks. */
TEST(wc3_unit_turn_speed, script_turn_speed_is_the_speed_the_unit_turns_at) {
    turnFix_t fix;
    ts_setup(&fix,
        "  call BJassAssert(near(GetUnitDefaultTurnSpeed(u), 0.6), \"the default is the type's turnRate\")\n"
        "  call BJassAssert(near(GetUnitTurnSpeed(u), 0.6), \"a new unit turns at its type's turnRate\")\n"
        "  call SetUnitTurnSpeed(v, 0.2)\n"
        "  call BJassAssert(near(GetUnitTurnSpeed(v), 0.2), \"the getter returns what the setter stored\")\n"
        "  call BJassAssert(near(GetUnitDefaultTurnSpeed(v), 0.6), \"the setter leaves the default alone\")\n");
    T_ASSERT(fix.ok && fix.unit && fix.other);
    if (fix.unit && fix.other) {
        T_EQ(ts_half_circle(fix.unit), 2u);
        T_EQ(ts_half_circle(fix.other), 5u);
    }
    ts_done(&fix);
}

/* A script value equal to the type's turns exactly as an untouched unit; the setter floors at 0.001 and wraps at
 * 2 pi as retail's does (0x8009d0, 0x803990). */
TEST(wc3_unit_turn_speed, setter_keeps_retails_bounds) {
    turnFix_t fix;
    ts_setup(&fix,
        "  call SetUnitTurnSpeed(u, 0.0)\n"
        "  call BJassAssert(near(GetUnitTurnSpeed(u), 0.001), \"0 is floored at 0.001\")\n"
        "  call SetUnitTurnSpeed(u, 7.0)\n"
        "  call BJassAssert(near(GetUnitTurnSpeed(u), 7.0 - 6.2831853), \"7 wraps by 2 pi\")\n"
        "  call SetUnitTurnSpeed(u, GetUnitDefaultTurnSpeed(u))\n");
    T_ASSERT(fix.ok && fix.unit);
    if (fix.unit) T_EQ(ts_half_circle(fix.unit), 2u);
    ts_done(&fix);
}

/* The turn speed is per-unit state in the saved edict: a loaded unit still turns at the script's 0.2. */
TEST(wc3_unit_turn_speed, script_turn_speed_round_trips) {
    cstring_t filename = Test_TempPath("wc3-unit-turn-speed-save.bin");
    turnFix_t fix;
    ts_setup(&fix, "  call SetUnitTurnSpeed(u, 0.2)\n");
    T_ASSERT(fix.ok && fix.unit);
    if (fix.unit) {
        uint32_t const index = (uint32_t)(fix.unit - g_edicts);
        T_ASSERT(WriteGame(filename));
        g_edicts[index].unitinfo.TurnSpeed = 0.6f;
        T_ASSERT(ReadGame(filename));
        T_FEQ(g_edicts[index].unitinfo.TurnSpeed, 0.2f, 0.0001f);
        T_EQ(ts_half_circle(g_edicts + index), 5u);
        remove(filename);
    }
    ts_done(&fix);
}

/* SetUnitMoveSpeed moves the unit at the set speed and GetUnitMoveSpeed returns it; GetUnitDefaultMoveSpeed returns
 * the type's UnitBalance spd (270, the fixture's Footman), not the set speed. */
TEST(wc3_unit_turn_speed, default_move_speed_is_the_types_speed) {
    turnFix_t fix;
    ts_setup(&fix,
        "  call SetUnitMoveSpeed(u, 200.0)\n"
        "  call BJassAssert(near(GetUnitMoveSpeed(u), 200.0), \"the getter returns the set speed\")\n"
        "  call BJassAssert(near(GetUnitDefaultMoveSpeed(u), 270.0), \"the default is the type's spd\")\n");
    T_ASSERT(fix.ok && fix.unit);
    T_FEQ(G_UnitBalance(MAKEFOURCC('h','f','o','o'))->speed, 270.0f, 0.001f);
    if (fix.unit) T_FEQ(unit_movedistance(fix.unit), 200.0f * 10.0f / FRAMETIME, 0.001f);
    ts_done(&fix);
}

#endif
