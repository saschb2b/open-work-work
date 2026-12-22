#ifdef BZ_TESTS
/*
 * t_group_attack_spread.c — GroupPointOrder's attack spreads the group over the move's grid round the point, as 1.29.2
 * does (docs/games/warcraft-3/crowd-melee.md#the-front).
 *
 * Measured in 1.29.2 on Lost Temple's open lane (tools/parity/probes/group-attack-spread.j): 12 Footmen in a 3 x 4
 * block given one GroupPointOrder "attack" 1800 east stood GAS_SPREAD from the point on average 10 s later, as the same
 * block given "move" did. Open Work Work issued the attack unit by unit to the bare point, so the block ended packed
 * round it, and two such blocks met on a front as narrow as they had started.
 */

#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define GAS_COLLISION 31.0f // world units; the Footman's collision in 1.29.2's UnitBalance.slk
#define GAS_SPEED 270.0f // world units/s; the Footman's speed
#define GAS_SPREAD 224.0f // world units; 1.29.2's mean distance of the 12 Footmen from the point, attack as move
#define GAS_TOLERANCE 0.15f // fraction; group-order-spread.md's bound on the spread
#define GAS_TICKS 120 // ticks of 100 ms; the probe's 10 s and 2 more: ample for the 1800-unit walk at 270/s
#define GAS_CELLS 128 // pathmap cells per side; 4096 world units, room for the walk

static uint8_t gas_cells[GAS_CELLS * GAS_CELLS];

/* An empty flat world with a 3 x 4 block of Footmen at (-800, 0), rows along x, in one group, given one
 * GroupPointOrder by the script's function `order` (attack, move, aimove) to (1000, 0); returns the units' mean distance
 * from the point once they stood. */
static float gas_spread(cstring_t order) {
    vec2_t const point = { 1000.0f, 0.0f };
    edict_t *units[12];
    uint32_t n = 0;
    float sum = 0;
    reset_entities();
    setup_test_world();
    memset(gas_cells, 0, sizeof(gas_cells));
    CM_SetupTestPathmap(GAS_CELLS, GAS_CELLS, gas_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-GAS_CELLS * 16.0f, -GAS_CELLS * 16.0f},
                                          .max = {GAS_CELLS * 16.0f, GAS_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  group gasGroup = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  set gasGroup = CreateGroup()\n"
        "  loop\n"
        "    exitwhen i > 11\n"
        "    call GroupAddUnit(gasGroup, CreateUnit(Player(0), 'hfoo', -800.0 + (i / 4 - 1) * 72.0, (i - i / 4 * 4 - 1.5) * 72.0, 0.0))\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"
        "function attack takes nothing returns nothing\n"
        "  call BJassAssert(GroupPointOrder(gasGroup, \"attack\", 1000.0, 0.0), \"group order taken\")\n"
        "endfunction\n"
        "function move takes nothing returns nothing\n"
        "  call BJassAssert(GroupPointOrder(gasGroup, \"move\", 1000.0, 0.0), \"group order taken\")\n"
        "endfunction\n"
        "function aimove takes nothing returns nothing\n"
        "  call BJassAssert(not GroupPointOrderById(gasGroup, 851988, 1000.0, 0.0), \"obeyed, but answered false\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(FirstOfGroup(gasGroup)) == 851988, \"current order\")\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o') || n >= 12) continue;
        ent->collision = GAS_COLLISION, ent->unitinfo.MoveSpeed = GAS_SPEED;
        units[n++] = ent;
    }
    T_EQ(n, 12u);
    jass_callbyname(level.vm, order, false);
    FOR_LOOP(tick, GAS_TICKS) {
        level.started = level.scriptsStarted = true;
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    FOR_LOOP(i, n) sum += Vector2_distance(&units[i]->s.origin2, &point);
    return n ? sum / n : 0;
}

TEST(wc3_group_attack_spread, an_attack_moved_group_stands_in_the_moves_grid) {
    float const spread = gas_spread("attack");
    fprintf(stderr, "wc3_group_attack_spread: attack %.0f from the point (1.29.2 %.0f)\n", spread, GAS_SPREAD);
    T_FEQ(spread, GAS_SPREAD, GAS_SPREAD * GAS_TOLERANCE);
}

TEST(wc3_group_attack_spread, a_moved_group_stands_in_the_same_grid) {
    T_FEQ(gas_spread("move"), GAS_SPREAD, GAS_SPREAD * GAS_TOLERANCE);
}

/* "AImove", how a computer's captain sends its group, went unit by unit to the bare point. 1.29.2's keeps the move's grid
 * and pace (tools/parity/probes/aimove-group.j, #2139). */
TEST(wc3_group_attack_spread, a_group_on_aimove_stands_in_the_same_grid) {
    T_FEQ(gas_spread("aimove"), GAS_SPREAD, GAS_SPREAD * GAS_TOLERANCE);
}
#endif
