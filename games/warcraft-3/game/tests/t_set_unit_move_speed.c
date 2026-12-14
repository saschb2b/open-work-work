#ifdef BZ_TESTS
/*
 * t_set_unit_move_speed.c — SetUnitMoveSpeed holds the speed it sets to the unit's limits, as 1.29.2 does (#900,
 * docs/games/warcraft-3/unit-stat-modifiers.md).
 *
 * Measured with tools/parity/probes/set-unit-move-speed.j on (4)LostTemple.w3m, a map saved by the Reign of Chaos
 * editor: a Footman set to 0, 50, 100 or 149 reads 150 from GetUnitMoveSpeed and walks 150 a second; one set to 450,
 * 522 or 600 reads and walks 400; 200, 270 and 400 stay. The setter stored the number as it came: a Footman set to 0
 * read 0 and walked on at its type's 270, and one set to 50 read 50. Covered through JASS on a Frozen Throne map and on
 * a Reign of Chaos one (its 25 for slowed units is not the setter's minimum), and the speed each Footman walks at.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define SM_COUNT 8 // Footmen; one per speed the script sets

/* The speeds the script sets, and what 1.29.2 read back and walked at. */
static float const sm_set[SM_COUNT] = { 0, 50, 149, 200, 270, 400, 450, 600 };
static float const sm_read[SM_COUNT] = { 150, 150, 150, 200, 270, 400, 400, 400 };

/* Runs the script on a map of w3i format `format` (18: Reign of Chaos, 25: Frozen Throne): one Footman per speed in a
 * row at y = 0, x = 100 * i, each set and read back against sm_read; then checks the speed each walks at. */
static void sm_scene(uint32_t format) {
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    uint32_t const old = info->fileFormat;
    char src[2048];
    int len;
    reset_entities(); setup_test_world();
    game.constants.minUnitSpeed = 150.0f, game.constants.maxUnitSpeed = 400.0f;
    info->fileFormat = format;
    len = snprintf(src, sizeof(src),
        "function check takes integer i, real speed, real want returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 100.0 * i, 0.0, 0.0)\n"
        "  call SetUnitMoveSpeed(u, speed)\n"
        "  call BJassAssert(GetUnitMoveSpeed(u) - want < 0.001 and want - GetUnitMoveSpeed(u) < 0.001, \"read back\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n");
    FOR_LOOP(i, SM_COUNT)
        len += snprintf(src + len, sizeof(src) - (size_t)len, "  call check(%u, %.1f, %.1f)\n", (unsigned)i, sm_set[i], sm_read[i]);
    snprintf(src + len, sizeof(src) - (size_t)len, "endfunction\n");
    T_ASSERT(run_test_jass(src));
    FOR_LOOP(i, SM_COUNT) {
        bool found = false;
        FILTER_EDICTS(unit, unit->inuse && unit->class_id == MAKEFOURCC('h','f','o','o') &&
                      fabsf(unit->s.origin2.x - 100.0f * (float)i) < 1.0f) {
            T_FEQ(S_UnitMoveSpeed(unit), sm_read[i], 0.01f);
            found = true;
        }
        T_ASSERT(found);
    }
    info->fileFormat = old;
    reset_entities(); setup_test_world();
}

/* A Frozen Throne map: 0 to 149 read and walk 150, 450 and 600 read and walk 400. */
TEST(wc3_set_unit_move_speed, the_set_speed_is_held_to_150_and_400) {
    sm_scene(25);
}

/* A Reign of Chaos map, as 1.29.2's (4)LostTemple.w3m was: the same 150. */
TEST(wc3_set_unit_move_speed, a_reign_of_chaos_map_holds_it_to_150_too) {
    sm_scene(18);
}

#endif
