/* #1627, #1783, #3391. A computer with SetDefendPlayer goes to a building of its ally's that is hit, however far off, with
 * the army its defence captain leads at home. Measured in 1.29.2 with tools/parity/probes/ally-defend.j, one scene a game
 * (docs/games/warcraft-3/player-ai-unit-homing.md): a hit on an ally's unit draws nobody, the ally's building calls once in
 * three seconds, and the answer ends as the one to a hit on the computer's own town does. Ours had an answer apart from the
 * captain's, which began with the order to attack the building, knew neither the pause nor an end and could be given twice. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_home_army_fixture.h"

#define BAD_NEAR 1500.0f // world units from the computer's home to the attacker; scenes 0 and 4
#define BAD_WAY 3000.0f // the same in scenes 3 and 7
#define BAD_SWING 1400 // ms between two blows of the creep, a Footman: 1.35 s in the recording, so every third one calls

static edict_t *bad_farm, *bad_foe;

/* The computer's ally has a Farm, and a creep stands `off` east of the computer's home beside it. */
static void bad_ally(float off) {
    hom_ally(true);
    level.bots[CAPT_BOT].flags |= BOT_DEFEND_PLAYER;
    bad_farm = hom_building(MAKEFOURCC('h','h','o','u'), HOM_ALLY, CAPT_BASE + off, -160);
    bad_foe = hom_creep(CAPT_BASE + off, 0);
}

/* The game goes on to `ms`, and then the creep's blow lands on the Farm. */
static void bad_hit_at(uint32_t ms) {
    capt_run(ms - level.time);
    S_ResolveAttackHit(bad_foe, bad_farm, 10);
}

/* Scenes 4 to 7: AImove to the attacker for all of them on the frame of the hit on the Farm, nothing for a hit on the ally's
 * Footman beside it. In scene 4 they got "attack" at 18.507 s where he stood by then, once their captain was there, and
 * nothing in between: it had let him go three looks after the first call, but not far enough from home yet to turn back. */
TEST(wc3_bot_ally_defend, a_hit_on_an_allied_building_sends_the_home_army) {
    hom_world(4, true);
    bad_ally(BAD_NEAR);
    edict_t *guard = capt_unit(CAPT_BASE + BAD_NEAR, 160, HOM_ALLY);
    guard->stand(guard);
    uint32_t const from = level.events.write;
    S_ResolveAttackHit(bad_foe, guard, 10);
    T_STREQ(capt_orders(hom_guards()->units[0], from), "");
    S_ResolveAttackHit(bad_foe, bad_farm, 10);
    T_ASSERT(hom_all("AImove", CAPT_BASE + BAD_NEAR, 0));
    T_ASSERT(G_BotTownThreatened(&game.clients[CAPT_BOT].ps));
    capt_put(bad_foe, CAPT_BASE + BAD_NEAR + 40, 60);
    FOR_LOOP(i, 5) {
        capt_run(BAD_SWING);
        S_ResolveAttackHit(bad_foe, bad_farm, 10);
    }
    T_ASSERT(hom_all("attack", CAPT_BASE + BAD_NEAR + 40, 60));
    FOR_EACH_ARRAY(edict_t *const, member, hom_guards()->units)
        T_ASSERT(hom_got(*member, from, "851988@300 851983@340 "));
    hom_done();
}

/* Without SetDefendPlayer the ally's building is no town of the computer's. */
TEST(wc3_bot_ally_defend, a_script_that_defends_nobody_stays_at_home) {
    hom_world(2, true);
    bad_ally(BAD_NEAR);
    level.bots[CAPT_BOT].flags &= ~BOT_DEFEND_PLAYER;
    uint32_t const from = level.events.write;
    S_ResolveAttackHit(bad_foe, bad_farm, 10);
    T_ASSERT(!G_BotTownThreatened(&game.clients[CAPT_BOT].ps));
    T_STREQ(capt_orders(hom_guards()->units[0], from), "");
    hom_done();
}

/* #1783. The attack on the Farm begins with the walk to it, and that calls nobody. The one whose blow lands counts, not
 * the one that comes behind him, though that one is the older unit. */
TEST(wc3_bot_ally_defend, the_army_waits_for_a_hit_and_goes_to_the_one_who_struck) {
    hom_world(2, true);
    hom_ally(true);
    level.bots[CAPT_BOT].flags |= BOT_DEFEND_PLAYER;
    bad_farm = hom_building(MAKEFOURCC('h','h','o','u'), HOM_ALLY, CAPT_BASE + BAD_WAY, -160);
    edict_t *chaser = capt_unit(CAPT_BASE + BAD_WAY - 700, 0, PLAYER_NEUTRAL_AGGRESSIVE);
    chaser->unit_state->attack1.targetsAllowed |= WC3_TARGET_FLAG_STRUCTURE;
    bad_foe = hom_creep(CAPT_BASE + BAD_WAY, 0);
    uint32_t const from = level.events.write;
    order_attack(chaser, bad_farm);
    capt_run(1000);
    T_EQ(chaser->goalentity, bad_farm);
    T_ASSERT(!G_BotTownThreatened(&game.clients[CAPT_BOT].ps));
    T_STREQ(capt_orders(hom_guards()->units[0], from), "");
    S_ResolveAttackHit(bad_foe, bad_farm, 10);
    T_ASSERT(hom_all("AImove", CAPT_BASE + BAD_WAY, 0));
    hom_done();
}

/* Scene 0, he is 1500 away: a hit at 2.015 s while the new ones are still on their way home changes no order. The captain
 * takes him at his look at 3.0 s, and each of them gets "attack" as it comes near the captain: one at 3.007, three at 4.007. */
TEST(wc3_bot_ally_defend, those_on_their_way_home_attack_as_they_come_near_the_captain) {
    player_t *player = hom_begin(1000, true);
    bad_ally(BAD_NEAR);
    edict_t *near = hom_made(CAPT_BASE, 1200), *far = hom_made(CAPT_BASE, 1450);
    uint32_t const from = level.events.write;
    bad_hit_at(2000);
    T_ASSERT(G_BotTownThreatened(player));
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    capt_run(900);
    T_ASSERT(hom_got(near, from, ""));
    capt_run(100);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    T_ASSERT(hom_got(near, from, "851983@300 "));
    T_ASSERT(hom_got(far, from, ""));
    capt_run(1000);
    T_ASSERT(hom_got(far, from, "851983@300 "));
    hom_done();
}

/* Scene 3, he is 3000 away. The answer to a hit at 3.546 s ends with the even second at 4, before the captain has taken him,
 * and they are gathered at 5.007. The Farm calls again at 6.937, no sooner than 3 s after the first time: all of them go to
 * him. The captain lets him go three looks after he took him at 7, "move" home at 10.000, and since one of them is lost by
 * then all are called to him at 10.007 and sent home once he has met them. */
TEST(wc3_bot_ally_defend, an_alarm_far_off_ends_before_they_are_there) {
    player_t *player = hom_begin(1000, true);
    bad_ally(BAD_WAY);
    edict_t *first = hom_made(CAPT_BASE + 1900, 0), *second = hom_made(CAPT_BASE + 1900, 40);
    uint32_t from = level.events.write;
    bad_hit_at(3500);
    T_ASSERT(G_BotTownThreatened(player));
    bad_hit_at(4000);
    T_ASSERT(!G_BotTownThreatened(player));
    T_ASSERT(hom_got(second, from, ""));
    bad_hit_at(5500);
    T_ASSERT(hom_got(second, from, "851988@-1200 "));
    bad_hit_at(6400);
    T_ASSERT(hom_got(second, from, "851988@-1200 "));
    bad_hit_at(6900);
    T_ASSERT(hom_got(second, from, "851988@-1200 851988@1800 "));
    capt_run(3000);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    from = level.events.write;
    capt_run(100);
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    T_ASSERT(!G_BotTownThreatened(player));
    T_ASSERT(hom_got(first, from, "851986@-1200 851986:widget "));
    T_ASSERT(hom_got(second, from, "851986@-1200 851986:widget "));
    capt_run(1000);
    T_ASSERT(hom_got(first, from, "851986@-1200 851986:widget 851986@-1200 "));
    hom_done();
}
#endif
