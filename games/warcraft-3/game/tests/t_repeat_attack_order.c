#ifdef BZ_TESTS
/* 1.29.2 ignores a second attack on the unit this one already attacks: the order is accepted and no
 * ISSUED_TARGET_ORDER fires (#1302, probe repeat-order-events.j), whether by "attack" or by "smart" on a hostile unit.
 * A second smart on a friendly unit (a follow) fires again, as every repeated point and immediate order does. */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static edict_t *rao_unit(float x, uint32_t owner) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ((mapInfo_t *)level.mapinfo)->players[owner].playerType = kPlayerTypeHuman;
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->unitinfo.MoveSpeed = 300;
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = 30;
    ent->unit_state->attack1.cooldown = 1;
    ent->unit_state->attack1.damageBase = 10;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE;
    ent->targtype = TARG_GROUND;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* The target-order events the order queued since the last call, then empties the queue. */
static uint32_t rao_events(void) {
    uint32_t count = 0;
    for (uint32_t i = level.events.read; i < level.events.write; i++)
        count += G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER;
    level.events.read = level.events.write;
    return count;
}

TEST(wc3_repeat_attack_order, a_second_attack_on_the_same_unit_fires_no_event) {
    reset_entities();
    setup_test_world();
    edict_t *unit = rao_unit(0, 0), *foe = rao_unit(400, 1), *other = rao_unit(-400, 1), *friend = rao_unit(200, 0);
    rao_events();
    T_ASSERT(G_IssueUnitTargetOrder(unit, "attack", foe, false, 0));
    T_EQ(rao_events(), 1u);
    T_ASSERT(G_IssueUnitTargetOrder(unit, "attack", foe, false, 0));
    T_EQ(rao_events(), 0u);
    T_ASSERT(G_IssueUnitTargetOrder(unit, "smart", foe, false, 0));
    T_EQ(rao_events(), 0u);
    T_EQ(G_GetIssuedOrderTarget(unit), foe);
    T_ASSERT(G_IssueUnitTargetOrder(unit, "attack", other, false, 0)); /* another unit is a new order */
    T_EQ(rao_events(), 1u);
    T_ASSERT(G_IssueUnitTargetOrder(unit, "smart", friend, false, 0));
    T_EQ(rao_events(), 1u);
    T_ASSERT(G_IssueUnitTargetOrder(unit, "smart", friend, false, 0)); /* a follow repeats with its event */
    T_EQ(rao_events(), 1u);
    T_ASSERT(G_IssueUnitTargetOrder(unit, "smart", foe, false, 0));
    T_EQ(rao_events(), 1u);
    T_ASSERT(G_IssueUnitTargetOrder(unit, "attack", foe, false, 0));
    T_EQ(rao_events(), 0u);
}
#endif
