#ifdef BZ_TESTS

/* #2139: where a computer's captains are at home without SetCaptainHome, which no melee script calls. 1.29.2, measured
 * on Plunder Isle with ai-captain-homeless.j and ai-captain-town.j (docs/games/warcraft-3/player-ai-captain-walk.md):
 * the attack captain stands 300 behind the hall as its Gold Mine sees it, for each race and with the mine 670 to 1088
 * away. New units walk to the defence captain's, between the two (#1008). Ours gathered the attack group there too. */

#include "test.h"
#include "t_captain_fixture.h"
#include "../ai/bot_hit.h"

#define CHM_NEAR 3.0f // distance; the measured places are whole numbers, and the captain stands on a free cell
#define CHM_NEW (CAPT_BASE + 1400.0f) // distance; the other home of capt_camp's captain, as far as in ai-captain-new-home.j

static UnitAbilities_t const chm_mine_abilities = { .abilList = "Agld" };

static edict_t *chm_mine(float x, float y) {
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n', 'g', 'o', 'l'), x, y);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE; mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &chm_mine_abilities; mine->resources = 10000;
    return mine;
}

/* A hall of the computer's. */
static edict_t *chm_hall(float x, float y) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 't', 'o', 'w'), x, y);
    unit->s.player = CAPT_BOT; unit->svflags |= SVF_MONSTER; unit->stand = unit_stand; unit->die = unit_die;
    unit->health.value = unit->health.max_value = CAPT_LIFE;
    unit->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    return unit;
}

/* The computer at a start at (900, 900), with its hall and that hall's mine at the points given. */
static botCaptain_t const *chm_town(vec2_t const *hall, vec2_t const *mine) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    reset_entities();
    setup_test_world();
    capt_world(NULL);
    level.time = 1000;
    player->start_location = CAPT_BOT;
    ((mapInfo_t *)level.mapinfo)->players[CAPT_BOT].startingPosition = MAKE(vec2_t, 900, 900);
    if (hall) chm_hall(hall->x, hall->y);
    if (mine) chm_mine(mine->x, mine->y);
    T_ASSERT(G_BotStart(player, "test_idle.ai", BOT_MELEE));
    G_BotCreateCaptains(player);
    return level.bots[CAPT_BOT].captains;
}

static bool chm_at(botCaptain_t const *captain, float x, float y) {
    bool const there = captain->home_valid && Vector2_distance(&captain->home, &MAKE(vec2_t, x, y)) <= CHM_NEAR;
    if (!there) fprintf(stderr, "captain's home (%.0f, %.0f), wanted (%.0f, %.0f)\n",
        captain->home.x, captain->home.y, x, y);
    return there;
}

TEST(wc3_captain_home, the_attack_captain_stands_behind_the_hall) {
    static struct { vec2_t mine, attack, defense; } const towns[] = {
        { { 512, 576 }, { -199, -224 }, { 256, 288 } }, /* Plunder Isle's own town */
        { { -640, -448 }, { 245, 172 }, { -320, -224 } }, /* the hall at the other start */
        { { 512, 960 }, { -141, -264 }, { 256, 480 } }, /* a hall 384 south of its place */
    };
    FOR_LOOP(i, sizeof(towns) / sizeof(*towns)) {
        botCaptain_t const *captain = chm_town(&MAKE(vec2_t, 0, 0), &towns[i].mine);
        T_ASSERT(chm_at(&captain[BOT_CAPTAIN_ATTACK], towns[i].attack.x, towns[i].attack.y));
        T_ASSERT(chm_at(&captain[BOT_CAPTAIN_DEFENSE], towns[i].defense.x, towns[i].defense.y));
        T_STREQ(capt_answers(), "HG-");
    }
}

/* No hall: the Gold Mine by the player's start, also once it has a hall out of reach of any mine (ai-captain-homeless.j,
 * scenes 1 and 2), and the start itself without one in reach. */
TEST(wc3_captain_home, without_a_town_it_is_at_the_starts_mine) {
    botCaptain_t const *captain = chm_town(NULL, &MAKE(vec2_t, 1412, 1476));
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_ATTACK], 1412, 1476));
    T_STREQ(capt_answers(), "HG-");
    chm_hall(-1900, -1900)->spawn_time = level.time += 1000;
    G_BotCreateCaptains(&game.clients[CAPT_BOT].ps);
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_ATTACK], 1412, 1476));
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_DEFENSE], 1412, 1476));
    captain = chm_town(NULL, NULL);
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_ATTACK], 900, 900));
    captain = chm_town(NULL, &MAKE(vec2_t, -1900, -1900));
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_ATTACK], 900, 900));
}

/* Until its first trip a captain keeps to the home CreateCaptains gave it: CaptainAtGoal asks for that place whatever
 * SetCaptainHome says, and its group gathers there with AImove. After a trip the script's home counts, with "move"
 * (1.29.2, ai-captain-init.j: from -496,208 it went up to -306,-64). */
TEST(wc3_captain_home, a_new_captain_keeps_to_its_first_home) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    botCaptain_t const *captain = chm_town(&MAKE(vec2_t, 0, 0), &MAKE(vec2_t, 512, 576));
    capt_unit(-1100, 330, CAPT_BOT);
    G_BotSetCaptainHome(player, 1, -500, 250);
    G_BotTeleportCaptain(player, -500, 250);
    T_STREQ(capt_answers(), "H--");
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 1, CAPT_FOOT));
    T_ASSERT(capt_tells("H-- HG-", 3000));
    T_ASSERT(capt_all_ordered("AImove"));
    T_ASSERT(Vector2_distance(&captain->at, &MAKE(vec2_t, -306, -64)) < 40);
    G_BotCaptainAttack(player, -1900, 250);
    T_ASSERT(capt_tells("H-- --- -G- --- HG-", 12000));
    edict_t const *late = capt_unit(-1100, 330, CAPT_BOT);
    T_ASSERT(G_BotAddAssault(player, 1, CAPT_FOOT));
    capt_run(1000);
    T_EQ(G_GetCurrentOrderId(late), G_OrderId("move"));
}

/* Without a group the captain is at a new home at once (ai-captain-new-home.j, scene 1), where ours was away from it for
 * good. ResetCaptainLocs forgets that home, and the captain stands at its town's from then on. */
TEST(wc3_captain_home, reset_captain_locs_gives_the_towns_home_back) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    botCaptain_t const *captain = chm_town(&MAKE(vec2_t, 0, 0), &MAKE(vec2_t, 512, 576));
    G_BotSetCaptainHome(player, 1, 1500, 0);
    T_ASSERT(chm_at(captain, 1500, 0));
    T_STREQ(capt_answers(), "HG-");
    G_BotTeleportCaptain(player, 300, 0);
    T_STREQ(capt_answers(), "---");
    G_BotResetCaptainLocs(player);
    T_ASSERT(chm_at(captain, -199, -224));
    T_STREQ(capt_answers(), "HG-");
}

/* Both captains are at home at this hall itself. */
static bool chm_both_at(botCaptain_t const *captain, edict_t const *hall) {
    return chm_at(&captain[BOT_CAPTAIN_ATTACK], hall->s.origin2.x, hall->s.origin2.y) &&
        chm_at(&captain[BOT_CAPTAIN_DEFENSE], hall->s.origin2.x, hall->s.origin2.y);
}

/* #3395: a hall that has no mine in its reach as the AI starts, a campaign's say, is a town by itself in 1.29.2, and both
 * captains are at the hall (0xac7e90, 0xac822a). Ours held the nearest mine of the map for its own: new units walked halfway
 * there, and the attack captain stood at the start's mine. */
TEST(wc3_captain_home, a_hall_without_a_mine_is_their_home) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    botCaptain_t const *captain = chm_town(&MAKE(vec2_t, -1900, -1900), &MAKE(vec2_t, 1412, 1476));
    T_ASSERT(chm_both_at(captain, G_BotMainHall(player)));
    T_STREQ(capt_answers(), "HG-");
    captain = chm_town(&MAKE(vec2_t, -300, -300), NULL);
    T_ASSERT(chm_both_at(captain, G_BotMainHall(player)));
}

/* Once the hall by its home is gone, 1.29.2's computer is at home at the newest of its others (ai-captain-second-home.j,
 * #3392). Ours stayed at the ruins, and each new unit walked there. */
TEST(wc3_captain_home, without_its_hall_it_is_at_the_newest_other_one) {
    botCaptain_t const *captain = chm_town(&MAKE(vec2_t, 0, 0), &MAKE(vec2_t, 512, 576));
    edict_t *main = G_BotMainHall(&game.clients[CAPT_BOT].ps);
    edict_t *second = chm_hall(-1500, 600), *third = chm_hall(1500, -900), *fourth = chm_hall(-1500, -1500);
    T_Damage(fourth, NULL, CAPT_LIFE);
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_ATTACK], -199, -224)); /* that one was elsewhere */
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_DEFENSE], 256, 288));
    T_Damage(main, NULL, CAPT_LIFE);
    T_ASSERT(chm_both_at(captain, third));
    G_DeferScriptUnitRemoval(third);
    T_ASSERT(chm_both_at(captain, second));
    T_Damage(second, NULL, CAPT_LIFE);
    T_ASSERT(chm_both_at(captain, second)); /* there is none left */
}

/* A computer whose AI began without a hall is at home at its start's mine, and CreateCaptains finds it at its hall. Ours kept
 * to the mine, 771 from a Town Hall on Plunder Isle, and nothing moved when that one fell. */
TEST(wc3_captain_home, create_captains_finds_the_computer_at_its_hall) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    botCaptain_t const *captain = chm_town(NULL, &MAKE(vec2_t, 512, 576));
    edict_t *main = chm_hall(0, 0), *second = chm_hall(-1500, 600);
    G_BotCreateCaptains(player);
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_DEFENSE], 256, 288));
    T_Damage(main, NULL, CAPT_LIFE);
    T_ASSERT(chm_both_at(captain, second));
}

/* Whether everybody in the attack captain's group got this order last. */
static bool chm_all_issued(cstring_t order, float x, float y) {
    FOR_EACH_ARRAY(edict_t *const, member, capt_captain()->units) if (!capt_issued(*member, order, x, y)) return false;
    return !IS_ARRAY_EMPTY(capt_captain()->units);
}

/* 1.29.2's captain stays with its group where it is when its script gives it another home 1400 away, or its hall falls: it
 * is at its goal and not at home, each of them is called to it once, and they go with its next way home
 * (ai-captain-new-home.j, scene 2). */
TEST(wc3_captain_home, a_group_at_rest_stays_where_it_is) {
    player_t *player = capt_camp(3);
    capt_run(1000);
    G_BotSetCaptainHome(player, 3, CHM_NEW, 0);
    T_STREQ(capt_answers(), "-G-");
    uint32_t const from = level.events.write;
    T_ASSERT(capt_tells("-G-", 1000));
    FOR_EACH_ARRAY(edict_t *const, member, capt_captain()->units) T_STREQ(capt_orders(*member, from), "851974 851986:widget ");
    uint32_t const later = level.events.write;
    T_ASSERT(capt_tells("-G-", 3000));
    T_EQ(level.events.write, later);
    G_BotCaptainGoHome(player);
    T_ASSERT(chm_all_issued("move", CHM_NEW, 0));
    T_ASSERT(capt_tells("--- HG-", 8000));
}

/* One on its way goes on to its goal and stays there when that is near the new home (scene 3). */
TEST(wc3_captain_home, a_group_on_its_way_goes_on) {
    player_t *player = capt_camp(3);
    G_BotCaptainAttack(player, CHM_NEW + 400, 0);
    capt_run(1000);
    G_BotSetCaptainHome(player, 3, CHM_NEW, 0);
    T_ASSERT(capt_tells("--- H-- HG-", 12000));
    T_ASSERT(chm_all_issued("AImove", CHM_NEW + 400, 0));
}

/* A fight goes on for three, and for two that do not flee. When their enemy is gone they go back to where they stood
 * (scenes 4 and 6). */
TEST(wc3_captain_home, a_new_home_ends_no_fight) {
    FOR_LOOP(flees, 2) {
        player_t *player = capt_camp(flees ? 3 : 2);
        if (!flees) level.bots[CAPT_BOT].flags &= ~BOT_GROUPS_FLEE;
        edict_t *foe = capt_idler(CAPT_BASE - 200, 0);
        capt_run(2000);
        T_EQ(capt_captain()->foe, foe);
        G_BotSetCaptainHome(player, 3, CHM_NEW, 0);
        T_ASSERT(capt_tells("-G-", 1000));
        T_EQ(capt_captain()->foe, foe);
        G_DeferScriptUnitRemoval(foe);
        T_ASSERT(chm_all_issued("AImove", CAPT_BASE, 0));
        T_ASSERT(capt_tells("-G-", 2000));
    }
}

/* Two that flee run to the new home from their fight, and so does a group that is outweighed there, but not one that was in an
 * earlier fight (scene 5). */
TEST(wc3_captain_home, too_small_a_group_runs_to_its_new_home) {
    player_t *player = capt_camp(2);
    capt_idler(CAPT_BASE - 200, 0);
    capt_run(2000);
    T_NOT_NULL(capt_captain()->foe);
    G_BotSetCaptainHome(player, 3, CHM_NEW, 0);
    T_NULL(capt_captain()->foe);
    T_ASSERT(chm_all_issued("move", CHM_NEW, 0));
    T_ASSERT(capt_tells("--R HGR HG-", 8000));
    player = capt_camp(3);
    capt_captain()->weak = true;
    capt_run(1000);
    G_BotSetCaptainHome(player, 3, CHM_NEW, 0);
    T_STREQ(capt_answers(), "-G-");
}
#endif
