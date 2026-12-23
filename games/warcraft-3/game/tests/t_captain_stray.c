#ifdef BZ_TESTS

/* #3389: a computer's attack captain keeps its group together. Once a second it looks who of them is near: when one gets
 * lost the whole group comes to it, and once all are there it goes on with them. 1.29.2, read in its code and recorded
 * with ai-captain-stray.j and ai-captain-regroup.j (docs/games/warcraft-3/player-ai-captain-group.md). Ours sent every
 * member on by itself, so an army met its enemies in pieces. */

#include "test.h"
#include "t_captain_fixture.h"
#include "../ai/bot_captain.h"

#define CST_GOAL 1200.0f // distance; a goal 2400 from the home
#define CST_AWAY 1080.0f // distance; three Footmen are near up to 891 off (800, 25 each and their size) and lost past 1091
#define CST_LOST 1120.0f // distance; lost, and near again after a second's walk
#define CST_PACE 270.0f // world units a second; the Footmen's, and their captain's while all are near
#define CST_SLOW 208.4f // world units a second; his while he waits for one of three

static edict_t *cst_member(uint32_t i) { return capt_captain()->units[i]; }

/* A group sent at CST_GOAL that has been on its way for four seconds. */
static player_t *cst_march(int count, bool melee) {
    player_t *player = capt_camp(count);
    level.bots[CAPT_BOT].threat.melee = melee;
    G_BotCaptainAttack(player, CST_GOAL, 0);
    capt_run(4000);
    return player;
}

/* Whether these are the orders `unit` got since queue index `from`. */
static bool cst_got(edict_t const *unit, uint32_t from, cstring_t want) {
    bool const same = !strcmp(capt_orders(unit, from), want);
    if (!same) fprintf(stderr, "a member got [%s], wanted [%s]\n", capt_orders(unit, from), want);
    return same;
}

static bool cst_all_got(uint32_t from, cstring_t want) {
    FOR_EACH_ARRAY(edict_t *const, member, capt_captain()->units) if (!cst_got(*member, from, want)) return false;
    return true;
}

/* At rest: 1.29.2's three did nothing with one of them 1054 off and were all called with one 1204 off. Once everybody is
 * near they get the order home (ai-captain-stray.j). */
TEST(wc3_captain_stray, a_lost_one_brings_everybody_to_the_captain) {
    FOR_LOOP(i, 2) {
        capt_camp(3);
        capt_run(1000);
        capt_put(cst_member(2), CAPT_BASE + (i ? CST_LOST : CST_AWAY), 0);
        uint32_t const from = level.events.write;
        capt_run(1000);
        T_ASSERT(cst_all_got(from, i ? "851986:widget " : ""));
        capt_run(1000);
        T_ASSERT(cst_all_got(from, i ? "851986:widget 851986@-1200 " : ""));
    }
}

/* On its way the captain walks on, slower, while they come to it, and with all of them there again at its old pace. */
TEST(wc3_captain_stray, on_the_way_it_goes_slower_until_all_are_there) {
    cst_march(3, false);
    capt_put(cst_member(2), capt_captain()->at.x - CST_LOST, 0);
    uint32_t const from = level.events.write;
    capt_run(1000);
    T_ASSERT(cst_all_got(from, "851988:widget "));
    float const at = capt_captain()->at.x;
    capt_run(1000);
    T_FEQ(capt_captain()->at.x - at, CST_SLOW, 3.0f);
    FOR_LOOP(i, 80) if (G_BotCaptainMissing(capt_captain())) capt_frame();
    T_ASSERT(cst_all_got(from, "851988:widget 851988@1200 "));
    T_FEQ(capt_captain()->pace, CST_PACE, 0.1f);
}

/* One that is off the map is lost however near it stood: in the tick a script hid one of 1.29.2's four beside the captain
 * the three others were called to it (ai-captain-released.j). It gets no order itself, and once it is back the group goes
 * on. Ours called them when they had left the place 1100 behind. */
TEST(wc3_captain_stray, one_off_the_map_is_lost) {
    cst_march(3, false);
    edict_t *gone = cst_member(2);
    uint32_t const from = level.events.write;
    capt_show(gone, false);
    capt_run(2000);
    FOR_LOOP(i, 2) T_ASSERT(cst_got(cst_member(i), from, "851988:widget "));
    T_ASSERT(cst_got(gone, from, ""));
    capt_show(gone, true);
    capt_run(1000);
    FOR_LOOP(i, 2) T_ASSERT(cst_got(cst_member(i), from, "851988:widget 851988@1200 "));
    T_ASSERT(cst_got(gone, from, "")); /* still on its way there */
}

/* A melee script's captain goes to meet them: it stands beside the one nearest to their middle at once. A campaign's does
 * not. */
TEST(wc3_captain_stray, a_melee_captain_comes_to_its_group) {
    FOR_LOOP(i, 2) {
        cst_march(3, i == 1);
        float const at = capt_captain()->at.x;
        FOR_LOOP(n, 2) capt_put(cst_member(1 + n), at - CST_LOST, 64.0f * n);
        capt_run(1000);
        T_FEQ(capt_captain()->at.x, i ? cst_member(1)->s.origin2.x : at + CST_PACE, 30.0f);
    }
}

/* Of twelve one that is lost comes back alone. A second one, more than a tenth of them, brings everybody. */
TEST(wc3_captain_stray, a_large_group_does_not_wait_for_one) {
    FOR_LOOP(i, 2) {
        capt_camp(12);
        capt_run(1000);
        FOR_LOOP(n, i + 1) capt_put(cst_member(4 + n), CAPT_BASE + 1330, 64.0f * n); /* near up to 1116 and lost past 1316 */
        uint32_t const from = level.events.write;
        capt_run(1000);
        FOR_LOOP(n, 12) T_ASSERT(cst_got(cst_member(n), from, i || n == 4 ? "851986:widget " : ""));
    }
}

/* In a fight nobody comes back for another. One that is away with an enemy of its own is called alone, twice if it is lost,
 * and goes for the captain's once it is near. One that is after that enemy already is left alone (ai-captain-regroup.j,
 * scene 7). */
TEST(wc3_captain_stray, in_a_fight_only_one_with_another_enemy_is_called) {
    static struct { float off; bool his; cstring_t called, back; } const cases[] = {
        { CST_AWAY, false, "851988:widget ", "851988:widget 851983@-900 " },
        { CST_LOST, false, "851988:widget 851986:widget ", "851988:widget 851986:widget 851983@-900 " },
        { CST_LOST + CST_PACE, true, "", "" }, /* it walks at him, and is still lost a second later */
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        capt_camp(3);
        edict_t *foe = capt_idler(CAPT_BASE + 300, 0), *unit = cst_member(2);
        capt_run(1000);
        T_ASSERT(capt_captain()->foe == foe && unit->goalentity == foe);
        capt_put(unit, capt_captain()->at.x, cases[i].off);
        if (!cases[i].his) order_attack(unit, capt_idler(unit->s.origin2.x + 60, cases[i].off));
        uint32_t const from = level.events.write;
        capt_run(1000);
        T_ASSERT(cst_got(unit, from, cases[i].called));
        capt_run(1000);
        T_ASSERT(cst_got(unit, from, cases[i].back));
        FOR_LOOP(n, 2) T_ASSERT(cst_got(cst_member(n), from, ""));
        T_ASSERT(capt_captain()->foe == foe);
    }
}

/* Nobody gets an order again that it is on, to a place within 200 of the old one. A script that repeats its order sent
 * everybody on each time, also those who were waiting at the captain. */
TEST(wc3_captain_stray, an_order_they_have_is_not_repeated) {
    player_t *player = cst_march(3, false);
    uint32_t from = level.events.write;
    G_BotCaptainAttack(player, CST_GOAL, 150);
    T_ASSERT(cst_all_got(from, ""));
    G_BotCaptainAttack(player, CST_GOAL, 400);
    T_ASSERT(cst_all_got(from, "851988@1200 "));
    capt_put(cst_member(2), capt_captain()->at.x - CST_LOST, 0);
    from = level.events.write;
    capt_run(1000);
    G_BotCaptainAttack(player, CST_GOAL, 400);
    T_ASSERT(cst_all_got(from, "851988:widget "));
}

/* New units that are on their way to the captain's enemy, still too far off to take him up, have that order already when he
 * finds them near. Ours sent them at him a second time (ai-captain-fight.j, scene 10). */
TEST(wc3_captain_stray, an_attack_they_are_on_is_not_repeated) {
    player_t *player = capt_camp(0);
    FOR_LOOP(i, 3) capt_unit(CAPT_BASE - 300, 64.0f * i, CAPT_BOT);
    edict_t *foe = capt_idler(CAPT_BASE + 430, 0);
    uint32_t const from = level.events.write;
    G_FowInit(); /* nobody sees him from there */
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
    capt_run(1000);
    T_ASSERT(capt_captain()->foe == foe && !G_BotCaptainMissing(capt_captain()));
    T_NULL(G_BotCaptainMemberFoe(cst_member(0)));
    T_ASSERT(cst_all_got(from, "851974 851986:widget 851983@-770 "));
}

/* What brings a group at rest together is the captain's last order: "AImove" after a fight there, "move" once it has come
 * home from a trip. Ours always took "move" (ai-captain-combat.j, scene 19). */
TEST(wc3_captain_stray, at_rest_they_get_the_captains_last_order) {
    player_t *player = capt_camp(3);
    edict_t *foe = capt_idler(CAPT_BASE + 300, 0);
    FOR_LOOP(i, 2) {
        capt_run(3000);
        if (!i) T_Damage(foe, NULL, CAPT_LASTS);
        else G_BotCaptainReturn(&level.bots[CAPT_BOT], BOT_CAPTAIN_RETURNING);
        capt_run(3000);
        T_ASSERT(capt_captain()->state == BOT_CAPTAIN_IDLE && !capt_captain()->foe);
        capt_put(cst_member(2), capt_captain()->at.x + CST_LOST, 0);
        uint32_t const from = level.events.write;
        capt_run(2000);
        T_ASSERT(cst_all_got(from, i ? "851986:widget 851986@-1200 " : "851988:widget 851988@-1200 "));
    }
    T_ASSERT(G_BotCaptainIsHome(player));
}

/* One that is walled in holds the others only until the captain, which walks on by itself, meets somebody: then everybody
 * attacks. 1.29.2 gives no member up (ai-captain-regroup.j, scenes 3 and 4). */
TEST(wc3_captain_stray, one_that_cannot_come_does_not_keep_them_from_the_fight) {
    static box2_t const ring[] = {
        { .min = { -1376, 832 }, .max = { -1024, 864 } },
        { .min = { -1376, 1152 }, .max = { -1024, 1184 } },
        { .min = { -1376, 832 }, .max = { -1344, 1184 } },
        { .min = { -1056, 832 }, .max = { -1024, 1184 } },
    };
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(i, sizeof(ring) / sizeof(*ring)) capt_wall(cells, ring[i]);
    FOR_LOOP(i, 2) {
        player_t *player = capt_camp(3);
        capt_world(cells);
        capt_put(cst_member(2), CAPT_BASE, 1000);
        level.bots[CAPT_BOT].threat.melee = i == 1;
        edict_t *foe = capt_idler(CST_GOAL, 0);
        uint32_t const from = level.events.write;
        G_BotCaptainAttack(player, CST_GOAL, 0);
        capt_run(14000);
        FOR_LOOP(n, 2) {
            T_ASSERT(cst_got(cst_member(n), from, "851988@1200 851988:widget 851983@1200 "));
            T_EQ(cst_member(n)->goalentity, foe);
        }
        T_ASSERT(cst_got(cst_member(2), from, "851988@1200 851974 851988:widget 851983@1200 ")); /* its walk had ended */
    }
}

/* Nobody waits for a dead one, and its death gives nobody an order: those who came to the captain stand there until it turns
 * home (ai-captain-regroup.j, scene 9). That script never called SetGroupsFlee, with which two would run home. */
TEST(wc3_captain_stray, the_death_of_a_lost_one_ends_the_wait) {
    player_t *player = cst_march(3, false);
    level.bots[CAPT_BOT].flags &= ~BOT_GROUPS_FLEE;
    G_BotCaptainAttack(player, 600, 0);
    capt_put(cst_member(2), capt_captain()->at.x - CST_LOST, 0);
    capt_run(1000);
    T_EQ(G_BotCaptainMissing(capt_captain()), 1u);
    uint32_t const from = level.events.write;
    T_Damage(cst_member(2), NULL, CAPT_LIFE);
    T_EQ(G_BotCaptainGroupSize(player), 2u);
    T_EQ(G_BotCaptainMissing(capt_captain()), 0u);
    capt_run(500);
    T_FEQ(capt_captain()->pace, CST_PACE, 0.1f);
    T_ASSERT(cst_all_got(from, ""));
    FOR_LOOP(i, 50) if (capt_captain()->state == BOT_CAPTAIN_ACTIVE) capt_frame();
    T_ASSERT(cst_all_got(from, "851986@-1200 "));
}

/* The dead leave their group in that instant. A Hero that is revived belongs to nobody (ai-captain-regroup.j, scene 10).
 * Ours came back into the group, and its captain called it over the whole map. */
TEST(wc3_captain_stray, a_revived_hero_is_no_member) {
    static UnitBalance_t const paladin = { .speed = 270, .strength = 22, .level = 5 };
    player_t *player = capt_camp(2);
    edict_t *hero = capt_unit(CAPT_BASE, 64, CAPT_BOT);
    hero->class_id = MAKEFOURCC('H', 'p', 'a', 'l');
    hero->data.UnitBalance = &paladin;
    T_ASSERT(G_BotAddAssault(player, 1, hero->class_id));
    T_EQ(ARRAY_COUNT(capt_captain()->units), 3u);
    T_Damage(hero, NULL, CAPT_LIFE);
    T_EQ(ARRAY_COUNT(capt_captain()->units), 2u);
    T_ASSERT(G_ReviveHero(hero, CST_GOAL, 0));
    uint32_t const from = level.events.write;
    capt_run(2000);
    T_EQ(G_BotCaptainGroupSize(player), 2u);
    T_ASSERT(cst_all_got(from, "") && cst_got(hero, from, ""));
}

/* The run home lasts until half of them are near the captain, which is there long before. Ours ended with its arrival. */
TEST(wc3_captain_stray, a_retreat_lasts_until_half_of_them_are_back) {
    player_t *player = capt_camp(4);
    edict_t *foe = capt_idler(CST_GOAL, 0);
    G_BotCaptainAttack(player, CST_GOAL, 0);
    capt_run(10000);
    T_ASSERT(capt_captain()->foe == foe);
    T_Damage(foe, NULL, CAPT_LASTS);
    FOR_LOOP(i, 4) cst_member(i)->unitinfo.MoveSpeed = 100;
    T_ASSERT(capt_tells("--R HGR", 5000));
    FOR_LOOP(i, 2) {
        capt_put(cst_member(i), CAPT_BASE, 64.0f * i);
        capt_run(1000);
        T_STREQ(capt_answers(), i ? "HG-" : "HGR");
    }
}

/* Artillery counts as near wherever it is: a Mortar Team that joins gets 851974 alone, and nobody waits for it
 * (ai-captain-regroup.j, scene 8). */
TEST(wc3_captain_stray, nobody_waits_for_artillery) {
    player_t *player = capt_camp(2);
    edict_t *mortar = capt_unit(CAPT_BASE, 64, CAPT_BOT);
    uint32_t from = level.events.write;
    mortar->class_id = MAKEFOURCC('h', 'm', 't', 'm');
    T_ASSERT(G_BotAddAssault(player, 1, mortar->class_id));
    T_ASSERT(cst_got(mortar, from, "851974 "));
    G_BotCaptainAttack(player, CST_GOAL, 0);
    capt_run(3000);
    capt_put(mortar, capt_captain()->at.x - 1500, 0);
    from = level.events.write;
    capt_run(2000);
    T_ASSERT(cst_all_got(from, ""));
    T_FEQ(capt_captain()->pace, CST_PACE, 0.1f);
}

/* Units that it has only just got come to the captain before they go out with it, also when the script sends it off in the
 * same tick (ai-captain-regroup.j, scene 6). */
TEST(wc3_captain_stray, new_units_come_to_it_first) {
    player_t *player = capt_camp(0);
    FOR_LOOP(i, 3) capt_unit(CAPT_BASE + 100, 64.0f * i, CAPT_BOT);
    uint32_t const from = level.events.write;
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
    G_BotCaptainAttack(player, CST_GOAL, 0);
    T_ASSERT(cst_all_got(from, "851974 851986:widget "));
    capt_run(1000);
    T_ASSERT(cst_all_got(from, "851974 851986:widget 851988@1200 "));
}

/* On the run home from a fight everybody runs for himself, at his own speed. A summoned unit gets no order for it. */
TEST(wc3_captain_stray, on_the_run_home_each_goes_for_himself) {
    player_t *player = capt_camp(4);
    edict_t *foe = capt_idler(0, 0), *summoned = cst_member(3);
    T_ASSERT(unit_addtimedstatus(summoned, "BTLF", 1, 60.0f));
    G_BotCaptainAttack(player, CST_GOAL, 0);
    capt_run(5500);
    T_ASSERT(capt_captain()->foe == foe);
    uint32_t const from = level.events.write;
    T_Damage(foe, NULL, CAPT_LASTS);
    T_ASSERT(G_BotCaptainRetreating(player));
    T_ASSERT(cst_got(summoned, from, "851974 851983@0 "));
    FOR_LOOP(i, 3) T_ASSERT(cst_got(cst_member(i), from, "851974 851983@0 851986@-1200 "));
    FOR_LOOP(i, 3) T_EQ(cst_member(i)->movement->group_move_id, 0u);
}
#endif
