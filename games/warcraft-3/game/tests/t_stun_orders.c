#ifdef BZ_TESTS
/* #3368: the order events of a stun. 1.29.2 (tools/parity/probes/stun-events.j) gives a stunned unit order 851973. Its
 * event comes as the stun takes hold, at the unit that stuns or, for Sleep and Aerial Shackles, at (0, 0). Once the stun
 * is over the event of the unit's own order comes again, but a patrol's. An idle unit has only the first one, and a
 * second stun during the first raises nothing. Ours raised none of them. See docs/games/warcraft-3/held-orders.md. */
#include "t_bind_fixture.h"
#include "../units/script_order.h"

#define SEO_STUN 10 // server frames of 100 ms one stun of these tests lasts

/* The unit's last target or point order event. */
static gameEvent_t const *seo_last(edict_t const *unit) {
    for (uint32_t i = level.events.write; i-- > level.events.read;) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict == unit && (evt->type == EVENT_UNIT_ISSUED_TARGET_ORDER || evt->type == EVENT_UNIT_ISSUED_POINT_ORDER))
            return evt;
    }
    return NULL;
}

/* An enemy stuns the unit as a Storm Bolt does; bo_seen has the events of it. */
static edict_t *seo_stun(edict_t *unit) {
    edict_t *source = bo_unit(MAKEFOURCC('o','r','a','i'), 1, -1900.0f, -1900.0f);
    uint32_t const seen = level.events.write;
    T_NOT_NULL(S_SpellApplyStun(unit, source, 0, SEO_STUN * 0.1f));
    bo_seen[0] = '\0', bo_note(unit, seen);
    return source;
}

/* The stun of a unit that has an order: its own event, none while it lasts, and `again` at the end. */
static void seo_goes_on(edict_t *unit, cstring_t again) {
    uint32_t const order = G_GetCurrentOrderId(unit);
    seo_stun(unit);
    T_STREQ(bo_seen, "t851973 ");
    bo_run(unit, SEO_STUN - 1);
    T_STREQ(bo_seen, "");
    bo_run(unit, 3);
    T_STREQ(bo_seen, again);
    T_EQ(G_GetCurrentOrderId(unit), order);
}

TEST(wc3_stun_orders, a_stun_begins_with_an_order_at_the_unit_that_stuns) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o')), *source = seo_stun(unit);
    T_STREQ(bo_seen, "t851973 ");
    T_ASSERT(seo_last(unit) && seo_last(unit)->source == source);
    bo_run(unit, SEO_STUN + 2);
    T_STREQ(bo_seen, ""); /* it had no order that could go on */
    T_EQ(G_GetCurrentOrderId(unit), 0);
    bo_end();
}

TEST(wc3_stun_orders, a_walk_goes_on_with_its_event) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(bo_walk(unit, BO_FAR));
    bo_run(unit, 5);
    seo_goes_on(unit, "p851986 ");
    T_ASSERT(seo_last(unit) && seo_last(unit)->point.x == BO_FAR);
    bo_end();
}

TEST(wc3_stun_orders, a_fight_goes_on_with_its_event) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    edict_t *foe = bo_unit(MAKEFOURCC('h','f','o','o'), 1, 60.0f, 0.0f);
    unit->unit_state->attack1 = bo_blow, foe->think = NULL;
    T_ASSERT(G_IssueTargetOrderById(unit, G_OrderId("attack"), foe));
    bo_run(unit, 5);
    seo_goes_on(unit, "t851983 ");
    T_ASSERT(seo_last(unit) && seo_last(unit)->source == foe);
    bo_end();
}

TEST(wc3_stun_orders, a_worker_goes_on_with_its_event) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','p','e','a')), *tree;
    bo_worker(unit);
    tree = bo_tree(800.0f);
    T_ASSERT(G_IssueTargetOrderById(unit, G_OrderId("harvest"), tree));
    bo_run(unit, 5);
    seo_goes_on(unit, "t852018 ");
    bo_end();
}

/* 1.29.2's patrol raises no event of its own on the way. */
TEST(wc3_stun_orders, a_patrol_goes_on_without_one) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(G_IssuePointOrderById(unit, G_OrderId("patrol"), &MAKE(vec2_t, BO_FAR, 0.0f)));
    bo_run(unit, 5);
    seo_goes_on(unit, "");
    bo_end();
}

TEST(wc3_stun_orders, a_second_stun_raises_nothing) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(bo_walk(unit, BO_FAR));
    seo_stun(unit);
    bo_run(unit, SEO_STUN / 2);
    seo_stun(unit);
    T_STREQ(bo_seen, "");
    bo_run(unit, SEO_STUN - 1);
    T_STREQ(bo_seen, ""); /* the second one lasts longer */
    bo_run(unit, 3);
    T_STREQ(bo_seen, "p851986 ");
    bo_end();
}

/* 1.29.2's Hurl Boulder in the middle of a longer Storm Bolt changes nothing (scene 27). Ours ended the stun with it. */
TEST(wc3_stun_orders, a_shorter_stun_leaves_a_longer_one_alone) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(bo_walk(unit, BO_FAR));
    edict_t *source = seo_stun(unit);
    bo_run(unit, 2);
    T_NOT_NULL(S_SpellApplyStun(unit, source, 0, 0.3f));
    bo_run(unit, SEO_STUN - 3);
    T_STREQ(bo_seen, "");
    T_ASSERT(unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED));
    bo_run(unit, 3);
    T_STREQ(bo_seen, "p851986 ");
    bo_end();
}

/* A click's order has had its event with the click, so it does not come once more. Not measured. */
TEST(wc3_stun_orders, an_order_given_meanwhile_is_not_told_again) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(bo_walk(unit, BO_FAR));
    seo_stun(unit);
    G_RecordPointOrder(unit, G_OrderId("move"), &MAKE(vec2_t, -BO_FAR, 0.0f));
    bo_run(unit, SEO_STUN + 3);
    T_STREQ(bo_seen, "");
    T_NULL(G_GetHeldOrder(unit));
    bo_end();
}

/* A stun that is taken off ends as one that runs out. */
TEST(wc3_stun_orders, a_stun_taken_off_ends_with_the_event) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(bo_walk(unit, BO_FAR));
    seo_stun(unit);
    bo_run(unit, 2);
    unit_removestatus(unit, unit_findstatus(unit, MAKEFOURCC('B','s','t','u')), STATUS_REMOVE_SCRIPT);
    bo_run(unit, 1);
    T_STREQ(bo_seen, "p851986 ");
    bo_end();
}

/* What a spell's stun begins with: an order at its caster, or at (0, 0). */
static void seo_spell(uint32_t code, bool at_caster) {
    edict_t *unit = bo_begin(MAKEFOURCC('h','f','o','o'));
    edict_t *caster = bo_unit(MAKEFOURCC('o','r','a','i'), 1, -300.0f, 0.0f);
    uint32_t const seen = level.events.write;
    if (!at_caster) unit->targtype = TARG_AIR; /* Aerial Shackles take no other, and Sleep takes both */
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    T_ASSERT(S_CastUnitTargetSpell(caster, code, unit));
    bo_seen[0] = '\0', bo_note(unit, seen);
    T_STREQ(bo_seen, at_caster ? "t851973 " : "p851973 ");
    gameEvent_t const *evt = seo_last(unit);
    T_ASSERT(evt && (at_caster ? evt->source == caster : evt->has_point && !evt->point.x && !evt->point.y));
    bo_end();
}

TEST(wc3_stun_orders, cyclone_begins_at_its_caster) { seo_spell(BO_CYCLONE, true); }
TEST(wc3_stun_orders, sleep_begins_at_no_unit) { seo_spell(MAKEFOURCC('A','U','s','l'), false); }
TEST(wc3_stun_orders, aerial_shackles_begin_at_no_unit) { seo_spell(MAKEFOURCC('A','m','l','s'), false); }
#endif
