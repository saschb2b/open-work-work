#ifdef BZ_TESTS

/* #3391: how a computer's defence captain gathers those at home, waits for them and turns back with them. 1.29.2, recorded on
 * Plunder Isle with ai-home-late.j and ai-gather-held.j (docs/games/warcraft-3/player-ai-home-army.md): the gathering of a
 * new unit is the captain's order to all of his group once everybody is near him. Ours gathered each unit once and by
 * itself. */

#include "test.h"
#include "t_home_army_fixture.h"
#include "../units/held_orders.h"

/* Whether everybody at home got exactly these orders since queue index `from`. */
static bool gat_all_got(uint32_t from, cstring_t want) {
    bool all = !IS_ARRAY_EMPTY(hom_guards()->units);
    FOR_EACH_ARRAY(edict_t *const, member, hom_guards()->units) all &= hom_got(*member, from, want);
    return all;
}

/* ai-home-late.j, scene 1: a fourth Footman made at the home has the other three gathered again with him, though they stand
 * there, at the next look at whole seconds. */
TEST(wc3_home_army_gather, a_new_one_has_everybody_gathered_again) {
    hom_world(3, false);
    capt_run(500);
    hom_made(CAPT_BASE, -600);
    uint32_t from = level.events.write;
    capt_run(400);
    T_ASSERT(gat_all_got(from, ""));
    capt_run(100);
    T_ASSERT(gat_all_got(from, "851988@-1200 "));
    from = level.events.write;
    capt_run(4000);
    T_ASSERT(gat_all_got(from, "851974 "));
    hom_done();
}

/* Scene 2: one made 1500 away walks on by itself, and the others stand until a look finds him near: at 972 not yet. */
TEST(wc3_home_army_gather, nobody_is_gathered_before_a_far_one_is_near) {
    hom_world(3, false);
    capt_run(500);
    hom_made(CAPT_BASE, -1500);
    uint32_t const from = level.events.write;
    capt_run(2400);
    T_ASSERT(gat_all_got(from, ""));
    capt_run(100);
    T_ASSERT(gat_all_got(from, "851988@-1200 "));
    hom_done();
}

/* ai-gather-held.j, scenes 3 and 6: a hidden one is near nobody, however close he stands, and holds the other back until
 * the look after he has been shown. */
TEST(wc3_home_army_gather, a_hidden_one_holds_the_others_back) {
    hom_begin(HOM_MADE, false);
    hom_made(CAPT_BASE - 300, 0);
    edict_t *hidden = hom_made(CAPT_BASE + 100, 0);
    capt_show(hidden, false);
    uint32_t const from = level.events.write;
    capt_run(2700);
    T_ASSERT(gat_all_got(from, ""));
    capt_show(hidden, true);
    capt_run(200);
    T_ASSERT(gat_all_got(from, "851988@-1200 "));
    hom_done();
}

/* Scenes 1 and 5: one that the script takes away is waited for no longer, but nobody is gathered for that either. The other
 * one had come near before, and only that sends them. Ours gathered him at the next whole second. */
TEST(wc3_home_army_gather, a_release_gathers_nobody) {
    hom_begin(HOM_MADE, false);
    edict_t *near = hom_made(CAPT_BASE - 300, 0), *far = hom_made(CAPT_BASE + 2000, 0);
    uint32_t const from = level.events.write;
    capt_run(2700);
    G_BotRemoveGuardPosition(far);
    T_ASSERT(!G_BotCaptainHasUnit(&level.bots[CAPT_BOT], far));
    capt_run(3000);
    T_ASSERT(hom_got(near, from, ""));
    hom_done();
}

/* Scene 2: a paused one counts as near, keeps the order and gets it as his pause ends. The other one walks without him, and
 * the end of a walk that one was sent on alone is told twice. */
TEST(wc3_home_army_gather, a_paused_one_gets_the_order_after_his_pause) {
    hom_begin(HOM_MADE, false);
    edict_t *free = hom_made(CAPT_BASE - 300, 0), *paused = hom_made(CAPT_BASE + 300, 0);
    G_PauseUnit(paused, true);
    uint32_t const from = level.events.write;
    capt_run(900);
    T_ASSERT(hom_got(free, from, "851988@-1200 "));
    capt_run(1700);
    T_ASSERT(hom_got(free, from, "851988@-1200 851974 851974 "));
    T_ASSERT(hom_got(paused, from, ""));
    G_PauseUnit(paused, false);
    G_UnpauseOrders(paused);
    capt_run(100);
    T_ASSERT(hom_got(paused, from, "851988@-1200 "));
    capt_run(1000);
    T_ASSERT(paused->s.origin2.x < CAPT_BASE + 200);
    hom_done();
}

/* A Mortar Team is with the captain wherever it is (0xad2b70): it holds nobody back, and as a new one it has everybody
 * gathered too. */
TEST(wc3_home_army_gather, artillery_keeps_nobody_waiting) {
    hom_world(2, false);
    edict_t *mortar = capt_unit(CAPT_BASE, 1500, CAPT_BOT);
    mortar->class_id = MAKEFOURCC('h','m','t','m');
    G_BotUnitReady(mortar);
    uint32_t const from = level.events.write;
    capt_run(1000);
    T_ASSERT(G_BotCaptainLeads(&level.bots[CAPT_BOT], BOT_CAPTAIN_DEFENSE, mortar));
    T_ASSERT(gat_all_got(from, "851988@-1200 "));
    hom_done();
}

/* ai-home-late.j, scene 4: a campaign's threat ends at the even second while they walk to him, and he is gone when they get
 * there. The first to come is called to the captain, and at his next look all of them go back to where they were. */
TEST(wc3_home_army_gather, an_army_that_finds_nobody_goes_back) {
    player_t *player = hom_world(3, false);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0), *first = hom_guards()->units[0], *last = hom_guards()->units[2];
    capt_put(first, CAPT_BASE + 150, 0);
    capt_run(200); /* he is there just after a look, and the first of them before the next one */
    uint32_t const from = level.events.write;
    T_Damage(hom_hall(), foe, 5);
    capt_run(1800);
    T_ASSERT(!G_BotTownThreatened(player));
    G_DeferScriptUnitRemoval(foe);
    capt_run(3400);
    T_ASSERT(hom_got(first, from, "851988@300 851974 851988:widget "));
    T_ASSERT(hom_got(last, from, "851988@300 "));
    capt_run(100);
    T_ASSERT(hom_got(first, from, "851988@300 851974 851988:widget 851988@-1200 "));
    T_ASSERT(hom_got(last, from, "851988@300 851988@-1200 "));
    capt_run(7000);
    FOR_EACH_ARRAY(edict_t *const, member, hom_guards()->units)
        T_ASSERT(Vector2_distance(&(*member)->s.origin2, &hom_guards()->home) < 200);
    T_EQ(hom_guards()->state, BOT_CAPTAIN_IDLE);
    hom_done();
}

/* Scene 6: the captain has him as his enemy already when he is taken off the map. All of them turn back in that instant. */
TEST(wc3_home_army_gather, an_army_turns_back_when_its_enemy_is_removed) {
    player_t *player = hom_world(3, true);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    uint32_t const from = level.events.write;
    T_Damage(hom_hall(), foe, 5);
    capt_run(3000);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    G_DeferScriptUnitRemoval(foe);
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    T_ASSERT(!G_BotTownThreatened(player));
    T_ASSERT(gat_all_got(from, "851988@300 851988@-1200 "));
    hom_done();
}

/* Scene 8: the threat is over at the even second, and at the same look a new one is near. All of them are gathered, those
 * too who are on their way to him. */
TEST(wc3_home_army_gather, a_new_one_calls_back_an_army_without_a_threat) {
    player_t *player = hom_world(3, true);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    capt_run(1500);
    uint32_t const from = level.events.write;
    T_Damage(hom_hall(), foe, 5);
    edict_t *made = hom_made(CAPT_BASE, 700);
    capt_run(400);
    T_ASSERT(G_BotTownThreatened(player));
    T_ASSERT(hom_got(hom_guards()->units[0], from, "851988@300 "));
    capt_run(100);
    T_ASSERT(!G_BotTownThreatened(player));
    T_ASSERT(hom_got(hom_guards()->units[0], from, "851988@300 851988@-1200 "));
    T_ASSERT(capt_issued(made, "AImove", CAPT_BASE, 0));
    hom_done();
}

/* ai-home-army.j, scene 10: the town's attacker is dead 700 from the home. They gather where he fell, and so does everybody
 * made after that, also once those who fought are gone (scenes 11 to 15). */
TEST(wc3_home_army_gather, an_army_stays_where_the_attacker_fell) {
    player_t *player = hom_world(2, true);
    edict_t *foe = capt_idler(CAPT_BASE + 700, 0);
    FOR_LOOP(i, 4) {
        T_Damage(hom_hall(), foe, 5);
        capt_run(1000);
    }
    T_ASSERT(G_BotCaptainInCombat(player, false));
    T_Damage(foe, hom_guards()->units[0], CAPT_LASTS + 1);
    T_ASSERT(!G_BotTownThreatened(player));
    T_ASSERT(hom_all("AImove", CAPT_BASE + 700, 0));
    T_FEQ(hom_guards()->home.x, CAPT_BASE, 0.01f);
    capt_run(2000);
    hom_remove_all();
    capt_run(1000);
    hom_made(CAPT_BASE, 300);
    uint32_t const from = level.events.write;
    capt_run(1000);
    T_ASSERT(gat_all_got(from, "851988@-500 "));
    hom_done();
}

/* The units of a script that has not called StopGathering are nobody's, and each is gathered by itself as before. */
TEST(wc3_home_army_gather, a_script_that_gathers_has_each_unit_gathered_once) {
    hom_begin(HOM_MADE, false);
    level.bots[CAPT_BOT].threat.leads = false;
    edict_t *first = hom_made(CAPT_BASE - 300, 0);
    uint32_t const from = level.events.write;
    capt_run(3000);
    T_ASSERT(IS_ARRAY_EMPTY(hom_guards()->units));
    T_ASSERT(hom_got(first, from, "851988@-1200 851974 851974 "));
    hom_made(CAPT_BASE + 300, 0);
    capt_run(3000);
    T_ASSERT(hom_got(first, from, "851988@-1200 851974 851974 "));
    hom_done();
}
#endif
