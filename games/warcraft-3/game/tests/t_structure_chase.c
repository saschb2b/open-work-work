#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

/* melee-reach-building.j (#1865). Bake the Town Hall core into the map as well as giving it to combat. */
static void sch_approach(float x, float y, bool wall) {
    setup_test_world();
    edict_t *a = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, x, y);
    edict_t *b = make_combat_unit(MAKEFOURCC('h','t','o','w'), 1500, 0, 0);
    UnitBalance_t row = *b->data.UnitBalance;
    pathTex_t *pt = gi.MemAlloc(sizeof(*pt) + 144 * sizeof(color32_t));
    b->s.player = a->s.player;
    b->collision = 192;
    b->targtype = TARG_STRUCTURE;
    row.collision = 176;
    b->data.UnitBalance = &row;
    a->collision = 31;
    a->facing = atan2f(-y, -x);
    a->unitinfo.MoveSpeed = 270;
    a->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90,
        .cooldown = 1, .damagePoint = 0.3f, .damageBase = 1, .targetsAllowed = WC3_TARGET_FLAG_STRUCTURE);
    pt->width = pt->height = 12;
    uint8_t cells[64 * 64] = { 0 };
    FOR_LOOP(i, 144) {
        pt->map[i] = (color32_t){ 0, 0, 255, 255 };
        cells[(26 + i / 12) * 64 + 26 + i % 12] = CM_PATHING_UNWALKABLE;
    }
    if (wall)
        cells[32 * 64 + 18] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(64, 64, cells);
    b->pathtex = pt;
    order_attack(a, b);
    T_STREQ(a->currentmove->animation, "walk");
    for (int i = 0; i < 30 && !strcmp(a->currentmove->animation, "walk"); i++) {
        level.time += FRAMETIME;
        a->currentmove->think(a);
        if (wall) {
            T_ASSERT(!a->movement->flow_direct);
            break;
        }
    }
    if (!wall) {
        T_STREQ(a->currentmove->animation, "attack");
        T_ASSERT(fabsf(a->s.origin.y - (y ? a->s.origin.x : 0)) < 16);
        T_ASSERT(a->s.origin.x > x + 120);
    }
    b->pathtex = NULL;
    b->data.UnitBalance = G_UnitBalance(b->class_id);
    gi.MemFree(pt);
}

TEST(wc3_structure_chase, approaches_on_axis) { sch_approach(-600, 0, false); }
TEST(wc3_structure_chase, approaches_on_diagonal) { sch_approach(-430, -430, false); }
TEST(wc3_structure_chase, routes_around_intervening_wall) { sch_approach(-600, 0, true); }
#endif
