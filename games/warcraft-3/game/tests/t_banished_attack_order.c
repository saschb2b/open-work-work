#ifdef BZ_TESTS
#include "t_utils.h"
#include "guard_terrain.h"

/* A physical attack against a Banished enemy becomes an attack at its position (#1758). */
TEST(wc3_banished_attack, physical_order_is_a_point_but_magic_still_targets_the_unit) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    edict_t *a = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    edict_t *b = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 400, 0);
    a->s.player = 0;
    b->s.player = 1;
    a->svflags |= SVF_MONSTER;
    b->svflags |= SVF_MONSTER;
    a->stand = unit_stand;
    a->movetype = MOVETYPE_STEP;
    a->unitinfo.MoveSpeed = 270;
    a->data.UnitWeapons = &weapons;
    a->unit_state->attack1.type = ATK_NORMAL;
    a->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    b->targtype = TARG_GROUND;
    gi.LinkEntity(a);
    gi.LinkEntity(b);
    T_ASSERT(S_AttackCanTarget(a, b));
    T_ASSERT(unit_addtimedstatus(b, "BHbn", 1, 60.0f));
    T_ASSERT(!S_AttackCanTarget(a, b));
    uint32_t const first = level.events.write;
    T_ASSERT(G_IssueUnitTargetOrder(a, "attack", b, false, 0));
    vec2_t point;
    T_ASSERT(G_GetIssuedOrderPoint(a, &point) && Vector2_distance(&point, &b->s.origin2) < 0.01f);
    int points = 0;
    for (uint32_t i = first; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict != a) continue;
        T_ASSERT(evt->type != EVENT_UNIT_ISSUED_TARGET_ORDER);
        if (evt->type == EVENT_UNIT_ISSUED_POINT_ORDER && evt->value == 851983) points++;
    }
    T_EQ(points, 1);
    a->unit_state->attack1.type = ATK_MAGIC;
    T_ASSERT(S_AttackCanTarget(a, b));
    T_ASSERT(G_IssueUnitTargetOrder(a, "attack", b, false, 0));
    T_ASSERT(!G_GetIssuedOrderPoint(a, &point));
    reset_entities();
}
#endif
