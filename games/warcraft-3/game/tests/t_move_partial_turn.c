#ifdef BZ_TESTS
/* #1119. A near wall makes the closest explored cell a dead end. The only opening is south,
 * while the local search ends northwest of the walker, as on (4)LostTemple. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_move_partial_turn, a_complete_field_supersedes_a_partial_route_toward_a_dead_end) {
    enum { SIDE = 192 };
    static uint8_t cells[SIDE * SIDE];
    edict_t *unit = NULL;
    float north = 0, walked = 0;
    bool partial = false;
    memset(cells, 0, sizeof(cells));
    for (int y = 52; y < SIDE; y++)
        for (int x = 70; x < 79; x++)
            cells[y * SIDE + x] = CM_PATHING_UNWALKABLE;
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-3072, -3072}, .max = {3072, 3072}));
    gi.ClearWorld();
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call CreateUnit(Player(0), 'hpea', 0., 0., 180.)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) unit = ent;
    T_NOT_NULL(unit);
    if (!unit) return;
    unit->collision = 16;
    unit->unitinfo.MoveSpeed = 190;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  local group g = CreateGroup()\n"
                           "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
                           "  call BJassAssert(IssuePointOrder(FirstOfGroup(g), \"move\", -1088., 224.), \"move\")\n"
                           "endfunction\n"));
    level.started = level.scriptsStarted = true;
    for (int i = 0; i < 300 && unit->movement; i++) {
        vec2_t const from = unit->s.origin2;
        level.time += FRAMETIME;
        globals.RunFrame();
        walked += Vector2_distance(&from, &unit->s.origin2);
        if (unit->movement && unit->movement->local_route.status == CM_ROUTE_PARTIAL) partial = true;
        if (unit->s.origin2.x > -544) north = MAX(north, unit->s.origin2.y);
    }
    fprintf(stderr, "wc3_move_partial_turn: north %.1f walked %.1f\n", north, walked);
    T_ASSERT(partial);
    T_NULL(unit->movement);
    T_FEQ(unit->s.origin2.x, -1088, 16);
    T_FEQ(unit->s.origin2.y, 224, 16);
    T_FEQ(north, 0, 0.01f); /* the first step must also be toward the opening */
    T_ASSERT(walked < 4000);
    reset_entities();
    setup_test_world();
}
#endif
