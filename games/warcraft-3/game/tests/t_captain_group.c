#ifdef BZ_TESTS

/* #2139: who a computer's attack captain leads. 1.29.2, measured on Plunder Isle with ai-captain-init.j and
 * ai-captain-next.j (docs/games/warcraft-3/player-ai-captain-walk.md): InitAssault forgets what the script asked for
 * and nothing else, and AddAssault counts the captain's units before it takes free ones, the newest first. Ours emptied
 * the group with every InitAssault, so a script that forms its next wave while one is out lost that one. */

#include "test.h"
#include "t_captain_fixture.h"

static botCaptain_t *cgr_captain(void) { return level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK; }

/* The orders `unit` got since queue index `from`, by id, each once and with its x for one on a widget. */
static cstring_t cgr_orders(edict_t const *unit, uint32_t from) {
    static char text[128];
    text[0] = '\0';
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        char one[32] = "";
        if (evt->edict != unit) continue;
        if (evt->type == EVENT_UNIT_ISSUED_ORDER) snprintf(one, sizeof(one), "%d ", evt->value);
        if (evt->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
            snprintf(one, sizeof(one), "%d@%d ", evt->value, (int)evt->point.x);
        if (evt->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER) snprintf(one, sizeof(one), "%d:widget ", evt->value);
        strlcat(text, one, sizeof(text));
    }
    return text;
}

TEST(wc3_captain_group, init_assault_keeps_the_group_and_its_march) {
    player_t *player = capt_camp(4);
    G_BotCaptainAttack(player, 1200, 0);
    capt_run(3000);
    G_BotInitAssault(player);
    T_EQ(G_BotCaptainGroupSize(player), 4u);
    T_ASSERT(capt_all_ordered("AImove"));
    T_ASSERT(capt_tells("--- -G- --- HG-", 30000));
}

TEST(wc3_captain_group, init_assault_does_not_end_a_retreat) {
    player_t *player = capt_camp(4);
    capt_unit(0, 0, CAPT_FOE)->health.value = 30;
    G_BotCaptainAttack(player, 0, 0);
    FOR_LOOP(i, 100) if (!G_BotCaptainRetreating(player)) capt_frame();
    T_ASSERT(G_BotCaptainRetreating(player));
    G_BotInitAssault(player);
    T_EQ(G_BotCaptainGroupSize(player), 4u);
    T_ASSERT(capt_tells("--R HGR HG-", 2000));
}

/* The group asks for four of six. A second InitAssault counts the same four again, not the two beside them, and two
 * AddAssault of one type add up. */
TEST(wc3_captain_group, add_assault_counts_the_group_before_free_units) {
    player_t *player = capt_camp(4);
    edict_t *spare[2];
    FOR_LOOP(i, 2) spare[i] = capt_unit(0, 200 * i, CAPT_BOT);
    FOR_LOOP(i, 2) {
        G_BotInitAssault(player);
        T_ASSERT(G_BotAddAssault(player, 4, CAPT_FOOT));
        T_EQ(G_BotCaptainGroupSize(player), 4u);
    }
    T_ASSERT(G_BotAddAssault(player, 1, CAPT_FOOT));
    T_EQ(G_BotCaptainGroupSize(player), 5u);
    T_EQ(cgr_captain()->units[4], spare[1]);
    T_ASSERT(!G_BotAddAssault(player, 2, CAPT_FOOT));
    T_EQ(G_BotCaptainGroupSize(player), 6u);
}

/* A dead member counts no more, and one the script released is not taken back. */
TEST(wc3_captain_group, add_assault_fills_the_place_of_a_dead_member) {
    player_t *player = capt_camp(2);
    edict_t *dead = cgr_captain()->units[0], *spare = capt_unit(0, 0, CAPT_BOT), *gone = capt_unit(0, 200, CAPT_BOT);
    G_BotRemoveGuardPosition(gone);
    T_Damage(dead, NULL, CAPT_LIFE);
    G_BotInitAssault(player);
    T_EQ(G_BotCaptainGroupSize(player), 1u);
    T_ASSERT(G_BotAddAssault(player, 2, CAPT_FOOT));
    T_EQ(G_BotCaptainGroupSize(player), 2u);
    T_ASSERT(!G_BotAddAssault(player, 1, CAPT_FOOT));
    bool led = false;
    FOR_EACH_ARRAY(edict_t *, member, cgr_captain()->units) led |= *member == spare;
    T_ASSERT(led);
}

/* A new member walks to the captain at once, and at its next look the whole group gets the order home. Without a new
 * one nobody gets an order. */
TEST(wc3_captain_group, add_assault_calls_the_new_ones_to_the_captain) {
    player_t *player = capt_camp(1);
    capt_run(3000);
    edict_t *old = cgr_captain()->units[0], *far = capt_unit(600, 0, CAPT_BOT), *near = capt_unit(-300, 0, CAPT_BOT);
    uint32_t from = level.events.write;
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 2, CAPT_FOOT));
    T_STREQ(cgr_orders(near, from), "851974 851986:widget ");
    T_STREQ(cgr_orders(old, from), "");
    T_STREQ(cgr_orders(far, from), "");
    capt_run(1000);
    T_STREQ(cgr_orders(near, from), "851974 851986:widget 851986@-1200 ");
    T_STREQ(cgr_orders(old, from), "851986@-1200 ");
    capt_run(5000);
    T_ASSERT(Vector2_distance(&near->s.origin2, &MAKE(vec2_t, CAPT_BASE, 0)) < 200);
    from = level.events.write;
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 2, CAPT_FOOT));
    capt_run(1000);
    T_STREQ(cgr_orders(near, from), "");
    T_STREQ(cgr_orders(old, from), "");
}

/* A captain rests up to 500 from its home. With a new member it goes along to within 200, and only then (1.29.2,
 * ai-captain-goal.j: from -989,319 to -695,266 of a home at -500,250). */
TEST(wc3_captain_group, it_goes_up_to_its_home_with_a_new_member) {
    player_t *player = capt_camp(1);
    vec2_t const home = { CAPT_BASE, 0 };
    capt_run(1000);
    G_BotTeleportCaptain(player, CAPT_BASE + 490, 0);
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 1, CAPT_FOOT));
    capt_run(3000);
    T_ASSERT(Vector2_distance(&cgr_captain()->at, &home) > 450);
    capt_unit(CAPT_BASE + 900, 0, CAPT_BOT);
    T_ASSERT(G_BotAddAssault(player, 1, CAPT_FOOT));
    capt_run(3000);
    float const left = Vector2_distance(&cgr_captain()->at, &home);
    T_ASSERT(left > 180 && left <= 200);
    T_STREQ(capt_answers(), "HG-");
}

/* One that joins a captain on its way gets the goal, and the others keep their order. */
TEST(wc3_captain_group, a_new_member_follows_a_captain_that_is_out) {
    player_t *player = capt_camp(2);
    G_BotCaptainAttack(player, 1200, 0);
    capt_run(3000);
    edict_t *late = capt_unit(CAPT_BASE, 0, CAPT_BOT);
    uint32_t from = level.events.write;
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
    capt_run(1000);
    T_STREQ(cgr_orders(late, from), "851974 851986:widget 851988@1200 ");
    T_STREQ(cgr_orders(cgr_captain()->units[0], from), "");
    T_EQ(G_GetCurrentOrderId(late), G_OrderId("AImove"));
}

/* One the script has hidden joins too, but only stops, and none of the captain's orders moves it (1.29.2,
 * ai-assault-released.j). */
TEST(wc3_captain_group, a_hidden_member_stays_where_it_is) {
    player_t *player = capt_camp(1);
    edict_t *hidden = capt_unit(0, 0, CAPT_BOT);
    T_ASSERT(unit_issueorder(hidden, "move", &MAKE(vec2_t, 600, 0)));
    G_SetUnitFlag(hidden, UNIT_FLAG_SCRIPT_HIDDEN, true);
    capt_run(500);
    uint32_t const from = level.events.write;
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 2, CAPT_FOOT));
    vec2_t const at = hidden->s.origin2;
    T_ASSERT(at.x > 50);
    capt_run(1000);
    G_BotCaptainAttack(player, 1200, 0);
    capt_run(3000);
    G_BotCaptainGoHome(player);
    capt_run(1000);
    T_STREQ(cgr_orders(hidden, from), "851974 ");
    T_ASSERT(Vector2_distance(&hidden->s.origin2, &at) < 1);
    T_EQ(G_BotCaptainGroupSize(player), 2u);
}

/* CaptainIsFull: false before the first InitAssault, true after it alone, false once an AddAssault got too few, and
 * losses change nothing about it. */
TEST(wc3_captain_group, full_means_every_request_since_init_assault_was_met) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    reset_entities();
    setup_test_world();
    T_ASSERT(G_BotStart(player, "test_idle.ai", BOT_CAMPAIGN));
    G_BotCreateCaptains(player);
    T_ASSERT(!G_BotCaptainIsFull(player));
    G_BotInitAssault(player);
    T_ASSERT(G_BotCaptainIsFull(player));
    FOR_LOOP(i, 3) capt_unit(100.0f * i, 0, CAPT_BOT);
    T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
    T_ASSERT(G_BotCaptainIsFull(player));
    FOR_LOOP(i, 2) T_Damage(cgr_captain()->units[i], NULL, CAPT_LIFE);
    T_EQ(G_BotCaptainGroupSize(player), 1u);
    T_ASSERT(G_BotCaptainIsFull(player));
    G_BotInitAssault(player);
    T_ASSERT(!G_BotAddAssault(player, 3, CAPT_FOOT));
    T_ASSERT(!G_BotCaptainIsFull(player));
    T_ASSERT(!G_BotAddAssault(player, 1, CAPT_FOOT));
    G_BotInitAssault(player);
    T_ASSERT(G_BotCaptainIsFull(player));
}
#endif
