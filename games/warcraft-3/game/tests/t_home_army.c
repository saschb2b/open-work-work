#ifdef BZ_TESTS

/* #3391, #2954: a computer's defence captain leads its home army. 1.29.2, recorded on Plunder Isle with ai-home-army.j
 * (docs/games/warcraft-3/player-ai-home-army.md): every unit made once the script has called StopGathering is his. He
 * takes an enemy near him, comes for one that hits any of them and goes with all of them to whoever attacks the town.
 * Ours led nobody there: each unit did what it did by itself, and a hit on a building of its own moved none of them. */

#include "test.h"
#include "t_home_army_fixture.h"

/* Workers and buildings are the town's, and so is whoever was there before StopGathering. */
TEST(wc3_home_army, whoever_is_made_joins_the_defence_captain) {
    player_t *player = hom_world(2, false);
    edict_t *old = capt_unit(CAPT_BASE, 200, CAPT_BOT);
    T_EQ(ARRAY_COUNT(hom_guards()->units), 2u);
    unit_create(CAPT_BOT, MAKEFOURCC('h','p','e','a'), &MAKE(vec2_t, CAPT_BASE, 300), 270);
    T_EQ(ARRAY_COUNT(hom_guards()->units), 2u);
    edict_t *made = hom_made(CAPT_BASE, 400);
    T_EQ(ARRAY_COUNT(hom_guards()->units), 3u);
    T_ASSERT(G_BotCaptainLeads(&level.bots[CAPT_BOT], BOT_CAPTAIN_DEFENSE, made));
    T_ASSERT(!G_BotCaptainHasUnit(&level.bots[CAPT_BOT], old));
    /* A script that makes its captains anew loses nobody: with their home the defence captain has them again. */
    G_BotCreateCaptains(player);
    T_EQ(ARRAY_COUNT(hom_guards()->units), 0u);
    G_BotSetCaptainHome(player, 3, CAPT_BASE, 0);
    T_EQ(ARRAY_COUNT(hom_guards()->units), 3u);
    /* One that never calls StopGathering has no such army. */
    level.bots[CAPT_BOT].threat.leads = false;
    hom_made(CAPT_BASE, 500);
    T_EQ(ARRAY_COUNT(hom_guards()->units), 3u);
    hom_done();
}

/* AddAssault counts the attack captain's own, then the free ones and those at home, the newest first (0xabaeb0). */
TEST(wc3_home_army, the_wave_is_taken_from_it) {
    player_t *player = hom_world(3, false);
    edict_t *first = hom_guards()->units[0];
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 2, CAPT_FOOT));
    T_EQ(ARRAY_COUNT(hom_wave()->units), 2u);
    T_EQ(ARRAY_COUNT(hom_guards()->units), 1u);
    T_EQ(hom_guards()->units[0], first);
    /* AddDefenders finds him there already and does not take one back from the wave. */
    T_ASSERT(G_BotAddDefenders(player, 1, CAPT_FOOT));
    T_ASSERT(!G_BotAddDefenders(player, 2, CAPT_FOOT));
    T_EQ(ARRAY_COUNT(hom_wave()->units), 2u);
    hom_done();
}

/* RemoveInjuries sends the wounded home, and with SetIgnoreInjured AddAssault counts them there but leaves them
 * (0xaccb70, 0xabb029). Ours took them along again at once. */
TEST(wc3_home_army, the_wounded_stay_at_home) {
    player_t *player = hom_world(3, false);
    level.bots[CAPT_BOT].flags |= BOT_IGNORE_INJURED;
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
    edict_t *hurt = hom_wave()->units[1];
    hurt->health.value = CAPT_LIFE * 0.4f;
    G_BotRemoveInjuries(player);
    T_ASSERT(G_BotCaptainLeads(&level.bots[CAPT_BOT], BOT_CAPTAIN_DEFENSE, hurt));
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
    T_EQ(ARRAY_COUNT(hom_wave()->units), 2u);
    T_ASSERT(G_BotCaptainLeads(&level.bots[CAPT_BOT], BOT_CAPTAIN_DEFENSE, hurt));
    level.bots[CAPT_BOT].flags &= ~BOT_IGNORE_INJURED;
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
    T_EQ(ARRAY_COUNT(hom_wave()->units), 3u);
    hom_done();
}

/* Scenes 1 and 3: an enemy 400 from the home is taken by all of them at the captain's next look, one 800 away by nobody. */
TEST(wc3_home_army, an_enemy_near_the_home_is_taken_by_all) {
    player_t *player = hom_world(4, false);
    edict_t *foe = capt_idler(CAPT_BASE + 800, 0);
    capt_run(1900);
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    uint32_t const from = level.events.write;
    capt_put(foe, CAPT_BASE + 400, 0);
    capt_run(100);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    T_ASSERT(hom_all("attack", CAPT_BASE + 400, 0));
    capt_run(2000);
    FOR_EACH_ARRAY(edict_t *const, member, hom_guards()->units) {
        T_EQ((*member)->goalentity, foe);
        T_ASSERT(hom_got(*member, from, "851983@-800 "));
    }
    hom_done();
}

/* Scene 4: one blow at one of them brings all of them, however far off he stands. */
TEST(wc3_home_army, a_hit_on_one_calls_all) {
    player_t *player = hom_world(4, false);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    S_ResolveAttackHit(foe, hom_guards()->units[2], 5);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    T_ASSERT(hom_all("attack", CAPT_BASE + HOM_FAR, 0));
    hom_done();
}

/* Scene 6: at a hit on the hall all of them walk to him in that instant. For a melee script he is the captain's enemy from
 * its next look on, without an order, and is let go three looks later: "move" home, and each one's walk ends with 851974. */
TEST(wc3_home_army, a_hit_on_a_building_sends_all_of_them) {
    player_t *player = hom_world(4, true);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0), *member = hom_guards()->units[0];
    capt_run(500);
    uint32_t from = level.events.write;
    T_Damage(hom_hall(), foe, 5);
    T_ASSERT(hom_all("AImove", CAPT_BASE + HOM_FAR, 0));
    T_ASSERT(G_BotTownThreatened(player));
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    capt_run(600);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    T_STREQ(capt_orders(member, from), "851988@300 ");
    capt_run(2900);
    T_ASSERT(G_BotTownThreatened(player));
    capt_run(100);
    T_ASSERT(!G_BotTownThreatened(player));
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    T_ASSERT(hom_all("move", CAPT_BASE, 0));
    from = level.events.write;
    capt_run(5000);
    T_STREQ(capt_orders(member, from), "851974 ");
    T_ASSERT(Vector2_distance(&member->s.origin2, &hom_guards()->home) < 200);
    hom_done();
}

/* Scene 7: while the hits go on he is not let go. One that comes to him before the captain ends its walk and attacks where he
 * stands. All the others get their "attack" in the instant the captain is within 200 of him, wherever they are (0xac9560). Ours
 * gave it to them at the next whole second once somebody fought. */
TEST(wc3_home_army, all_attack_once_their_captain_is_there) {
    player_t *player = hom_world(4, true);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0), *first = hom_guards()->units[0], *last = hom_guards()->units[1];
    capt_put(first, CAPT_BASE + 700, 0); /* never 900 from the captain, which would call it back */
    capt_put(last, CAPT_BASE - 500, 0);
    uint32_t const from = level.events.write;
    uint32_t tick = 0;
    for (; tick < 70 && Vector2_distance(&hom_guards()->at, &foe->s.origin2) > 200; tick++) {
        T_ASSERT(G_GetIssuedOrderId(last) != G_OrderId("attack"));
        if (tick % 10 == 0) T_Damage(hom_hall(), foe, 5);
        capt_run(100);
    }
    T_ASSERT(tick > 40 && tick < 70);
    T_ASSERT(hom_got(first, from, "851988@300 851974 851983@300 "));
    T_ASSERT(hom_got(last, from, "851988@300 851983@300 "));
    T_ASSERT(hom_all("attack", CAPT_BASE + HOM_FAR, 0));
    capt_run(4000);
    T_ASSERT(G_BotTownThreatened(player));
    T_ASSERT(G_BotCaptainInCombat(player, false));
    T_ASSERT(hom_got(last, from, "851988@300 851983@300 "));
    FOR_EACH_ARRAY(edict_t *const, member, hom_guards()->units) T_EQ((*member)->goalentity, foe);
    hom_done();
}

/* Scene 13: he is dead. Those who fought him report it, and all of them gather with "AImove" at the captain's goal. */
TEST(wc3_home_army, a_kill_ends_the_fight) {
    player_t *player = hom_world(4, false);
    edict_t *foe = capt_idler(CAPT_BASE + 300, 0);
    capt_run(3000);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    uint32_t const from = level.events.write;
    T_Damage(foe, hom_guards()->units[0], CAPT_LASTS + 1);
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    T_ASSERT(hom_all("AImove", CAPT_BASE, 0));
    capt_run(4000);
    T_STREQ(capt_orders(hom_guards()->units[0], from), "851974 851983@-900 851988@-1200 851974 ");
    T_EQ(hom_guards()->state, BOT_CAPTAIN_IDLE);
    hom_done();
}

/* Scene 12: one made while they are out, two seconds after the first hit, walks by itself to the captain in the field, not
 * home, and gets its "attack" with the others there. */
TEST(wc3_home_army, a_new_one_goes_along) {
    hom_world(2, true);
    edict_t *foe = capt_idler(CAPT_BASE + 900, 0);
    FOR_LOOP(i, 2) {
        T_Damage(hom_hall(), foe, 5);
        capt_run(1000);
    }
    edict_t *late = hom_made(CAPT_BASE - 200, -1000);
    T_EQ(G_GetIssuedOrderId(late), G_OrderId("move"));
    T_FEQ(late->goalentity->s.origin2.x, hom_guards()->at.x, 1.0f);
    T_ASSERT(late->goalentity->s.origin2.x > CAPT_BASE + 100);
    uint32_t const from = level.events.write;
    capt_run(500);
    T_ASSERT(hom_got(late, from, ""));
    FOR_LOOP(i, 4) {
        T_Damage(hom_hall(), foe, 5);
        capt_run(1000);
    }
    T_ASSERT(hom_got(late, from, "851983@-300 "));
    hom_done();
}

/* The hall at (-1500, 0), an enemy level 2 beside it: no reason to call the wave, which rests elsewhere (scene 17). At a
 * building with less than 60 % of its life, or among enemies whose levels add up to more than 8, it comes (0xac3890). */
TEST(wc3_home_army, the_wave_comes_when_the_town_is_in_danger) {
    FOR_LOOP(pass, 3) {
        player_t *player = hom_world(5, true);
        G_BotSetCaptainHome(player, 1, CAPT_BASE, 1200);
        G_BotTeleportCaptain(player, CAPT_BASE, 1200);
        G_BotInitAssault(player);
        T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
        FOR_EACH_ARRAY(edict_t *const, member, hom_wave()->units) capt_put(*member, CAPT_BASE, 1200);
        capt_run(3000);
        edict_t *foe = capt_idler(CAPT_BASE - 300, -900);
        if (pass == 1) hom_hall()->health.value = 800;
        FOR_LOOP(i, pass == 2 ? 4 : 0) capt_idler(CAPT_BASE - 300, -1000 - 50.0f * i);
        T_Damage(hom_hall(), foe, 5);
        T_EQ(hom_wave()->state == BOT_CAPTAIN_ACTIVE, pass > 0);
        T_EQ(capt_issued(hom_wave()->units[0], "AImove", CAPT_BASE - 300, -900), pass > 0);
        hom_done();
    }
}

/* Scene 18: a wave that comes to its goal while the town of a melee script is attacked goes on to the attacker. */
TEST(wc3_home_army, the_wave_goes_on_to_the_attacker_from_its_goal) {
    player_t *player = hom_world(4, true);
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
    capt_run(2000);
    G_BotCaptainAttack(player, CAPT_BASE + 900, 0);
    edict_t *foe = capt_idler(CAPT_BASE, 1400);
    FOR_LOOP(i, 6) {
        T_Damage(hom_hall(), foe, 5);
        capt_run(1000);
    }
    T_ASSERT(capt_issued(hom_wave()->units[0], "AImove", CAPT_BASE, 1400));
    hom_done();
}

/* #2954. 1.29.2 looks at what of the town stands near the unit hit, whoever's that is: a creep that hit an ally's Footman
 * beside the computer's Farm drew all of its Footmen (ally-defend.j, scene 4 with its own Farm). Without its Farm there
 * nobody came. */
TEST(wc3_home_army, a_hit_on_an_ally_beside_its_own_building_counts) {
    FOR_LOOP(own, 2) {
        player_t *player = hom_world(2, true);
        hom_ally(true);
        hom_building(MAKEFOURCC('h','h','o','u'), own ? CAPT_BOT : HOM_ALLY, CAPT_BASE + 1400, 0);
        edict_t *friend = capt_unit(CAPT_BASE + 1300, 100, HOM_ALLY);
        T_Damage(friend, hom_creep(CAPT_BASE + 1400, 300), 5);
        T_EQ(hom_all("AImove", CAPT_BASE + 1400, 300), own);
        T_EQ(G_BotTownThreatened(player), own);
        hom_done();
    }
}

/* A guard post that is empty takes the next new unit of its type but a Hero, which goes there with "attack" (0xac17c0), and
 * that one is the town's: a hit on it brings the army. */
TEST(wc3_home_army, a_new_unit_fills_an_empty_guard_post) {
    player_t *player = hom_world(2, false);
    G_BotAddGuardPost(player, CAPT_FOOT, CAPT_BASE + 1200, 0);
    edict_t *guard = hom_made(CAPT_BASE, 100), *next = hom_made(CAPT_BASE, 200);
    T_EQ(level.bots[CAPT_BOT].guards[0].unit, guard);
    T_ASSERT(capt_issued(guard, "attack", CAPT_BASE + 1200, 0));
    T_ASSERT(!G_BotCaptainHasUnit(&level.bots[CAPT_BOT], guard));
    T_ASSERT(G_BotCaptainLeads(&level.bots[CAPT_BOT], BOT_CAPTAIN_DEFENSE, next));
    capt_run(1000);
    capt_put(guard, CAPT_BASE + 1200, 0);
    edict_t *foe = capt_idler(CAPT_BASE + 1500, 0);
    T_Damage(guard, foe, 5);
    T_ASSERT(hom_all("AImove", CAPT_BASE + 1500, 0));
    hom_done();
}

/* 1.29.2's IgnoredUnits counts whom no captain and no post has, in practice those the script released (0xabca60), and
 * common.ai adds the answer to the number it wants. Ours counted all but those, and a campaign's computer trained them
 * over again. */
TEST(wc3_home_army, only_released_units_are_ignored) {
    player_t *player = hom_world(3, false);
    T_EQ(G_BotIgnoredUnits(player, CAPT_FOOT), 0u);
    G_BotRemoveGuardPosition(hom_guards()->units[1]);
    T_EQ(G_BotIgnoredUnits(player, CAPT_FOOT), 1u);
    T_EQ(G_BotIgnoredUnits(player, MAKEFOURCC('h','r','i','f')), 0u);
    hom_done();
}

/* A save in the middle of a walk to the town's attacker goes on as the game did. */
TEST(wc3_home_army, survives_a_save) {
    PATHSTR file;
    strlcpy(file, Test_TempPath("home-army.bin"), sizeof(file));
    player_t *player = hom_world(2, true);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    uint32_t const number = (uint32_t)(foe - g_edicts);
    T_Damage(hom_hall(), foe, 5);
    uint32_t const late = hom_guards()->late;
    T_ASSERT(late > level.time);
    capt_run(1000);
    T_ASSERT(WriteGame(file));
    G_BotCreateCaptains(player);
    T_EQ(hom_guards()->late, 0u);
    T_ASSERT(ReadGame(file));
    remove(file);
    T_EQ(hom_guards()->late, late);
    T_EQ(ARRAY_COUNT(hom_guards()->units), 2u);
    T_EQ(hom_guards()->foe, g_edicts + number);
    T_EQ(hom_guards()->state, BOT_CAPTAIN_ACTIVE);
    T_ASSERT(hom_guards()->called);
    T_FEQ(hom_guards()->call.x, CAPT_BASE + HOM_FAR, 0.01f);
    T_FEQ(hom_guards()->goal.x, CAPT_BASE, 0.01f);
    hom_done();
}
#endif
