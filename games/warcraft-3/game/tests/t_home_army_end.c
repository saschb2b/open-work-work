#ifdef BZ_TESTS

/* #3391: how long a computer's defence captain keeps to an enemy, and where it goes once nobody is left to lead. 1.29.2, read
 * in its code (0xacd6d0, 0xad1d00, 0xac9560, docs/games/warcraft-3/player-ai-home-army.md) and recorded with ai-home-army.j
 * and ai-captain-combat.j. */

#include "test.h"
#include "t_home_army_fixture.h"

/* The game time at which the captain has no enemy any more. */
static uint32_t hen_ends(void) {
    FOR_LOOP(i, 200) {
        if (!G_BotCaptainInCombat(&game.clients[CAPT_BOT].ps, false)) break;
        capt_frame();
    }
    return level.time;
}

/* The captain takes him by itself at 4.5 s, and its looks at 5.1, 6.1 and 7.1 do not count. From then on he is let go at
 * the third look that finds no weapon of theirs cooling down: of one moved off at 6.0 at 10.1, and of one that slips out of a
 * swing at 8.2 at 12.1. Moved off 3 s after 1.29.2's captain had taken him he was followed and fought again (ai-home-army.j,
 * scene 14). Ours counted from the last blow on, let him go on the way and sent everybody home. */
TEST(wc3_home_army_end, one_it_took_itself_counts_from_the_fourth_look) {
    static struct { uint32_t moved, ends; } const cases[] = {
        { 6000, 10100 },
        { 8200, 12100 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        hom_world(4, false);
        edict_t *foe = capt_idler(CAPT_BASE + 300, 0);
        capt_run(cases[i].moved - HOM_REST);
        T_EQ(hom_guards()->foe, foe);
        T_ASSERT(foe->health.value < CAPT_LASTS);
        capt_put(foe, CAPT_BASE + 2600, 0);
        T_EQ(hen_ends(), cases[i].ends);
        T_ASSERT(hom_all("move", CAPT_BASE, 0));
        hom_done();
    }
}

/* Shooters do not hold him: however well they hit, the sixth look after they took him lets him go, and then they take him
 * again (ai-home-shots.j, scene 1). With one among them who fights hand to hand it goes on (scene 2). */
TEST(wc3_home_army_end, shooters_let_him_go_and_take_him_again) {
    FOR_LOOP(mixed, 2) {
        player_t *player = hom_world(3, false);
        edict_t *const *units = hom_guards()->units;
        FOR_LOOP(i, 3 - mixed) units[i]->unit_state->attack1.weapon = WPN_INSTANT, units[i]->unit_state->attack1.range = 400;
        edict_t *foe = capt_idler(CAPT_BASE + 300, 0);
        capt_run(6000);
        T_EQ(hom_guards()->foe, foe);
        uint32_t const from = level.events.write;
        capt_run(600);
        T_EQ(!*capt_orders(units[0], from), mixed);
        T_ASSERT(G_BotCaptainInCombat(player, false));
        FOR_EACH_ARRAY(edict_t *const, member, hom_guards()->units) T_EQ((*member)->goalentity, foe);
        hom_done();
    }
}

/* Near its home a captain that has lost its last one goes on with what it was at: nobody asks it to give up within 710.6. It
 * comes to where the town's attacker fell and gathers whoever is made later there (ai-home-army.j, scenes 10 to 12). Ours
 * stood still wherever it was. */
TEST(wc3_home_army_end, near_its_home_it_walks_on_alone) {
    hom_world(3, true);
    edict_t *foe = capt_idler(CAPT_BASE + 600, 0);
    T_Damage(hom_hall(), foe, 5);
    capt_run(300);
    T_Damage(foe, NULL, CAPT_LASTS);
    hom_remove_all();
    T_ASSERT(hom_guards()->at.x < CAPT_BASE + 200);
    capt_run(3000);
    T_FEQ(hom_guards()->goal.x, CAPT_BASE + 600, 0.01f);
    T_ASSERT(Vector2_distance(&hom_guards()->at, &hom_guards()->goal) < 201);
    T_EQ(hom_guards()->state, BOT_CAPTAIN_IDLE);
    hom_made(CAPT_BASE, 100);
    capt_run(1000);
    T_ASSERT(hom_all("AImove", CAPT_BASE + 600, 0));
    hom_done();
}

/* That place may lie in the field, and from there it turns home and has its goal there again: a unit made later is gathered
 * at the home (ai-captain-combat.j, scenes 15 to 17). Ours kept to that place for the rest of the game. */
TEST(wc3_home_army_end, alone_it_comes_home_from_the_field) {
    player_t *player = hom_world(0, true);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    T_Damage(hom_hall(), foe, 5);
    capt_run(500);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    T_Damage(foe, NULL, CAPT_LASTS);
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    T_FEQ(hom_guards()->goal.x, CAPT_BASE + HOM_FAR, 0.01f);
    capt_run(5000);
    T_FEQ(hom_guards()->goal.x, CAPT_BASE, 0.01f);
    T_FEQ(hom_guards()->at.x, hom_guards()->home_widget.x, 0.01f);
    hom_made(CAPT_BASE, 300);
    capt_run(1000);
    T_ASSERT(hom_all("move", CAPT_BASE, 0));
    hom_done();
}

/* Out in the field a captain that has lost its last one is home in that instant, and its goal with it (0xad1d00). The town is
 * still attacked, and its next look has him for its enemy again, as without an army (ai-home-army.j, scene 21). But alone it
 * sets out for nobody (0xacd2b0): one made then waits with it at the home. */
TEST(wc3_home_army_end, a_captain_alone_in_the_field_is_at_home) {
    player_t *player = hom_world(2, true);
    edict_t *foe = capt_idler(CAPT_BASE + 2 * HOM_FAR, 0);
    FOR_LOOP(i, 6) {
        T_Damage(hom_hall(), foe, 5);
        capt_run(1000);
    }
    T_ASSERT(hom_guards()->at.x > CAPT_BASE + 1200);
    hom_remove_all();
    T_FEQ(hom_guards()->at.x, hom_guards()->home_widget.x, 0.01f);
    T_FEQ(hom_guards()->goal.x, CAPT_BASE, 0.01f);
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    uint32_t const lost = level.time;
    FOR_LOOP(i, 30) {
        capt_run(100);
        T_ASSERT(G_BotCaptainInCombat(player, false));
        T_FEQ(hom_guards()->at.x, hom_guards()->home_widget.x, 0.01f);
    }
    T_EQ(hen_ends(), lost + 3100);
    T_ASSERT(!G_BotTownThreatened(player));
    hom_done();
}
#endif
