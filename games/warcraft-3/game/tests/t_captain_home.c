#ifdef BZ_TESTS

/* #2139: where a computer's captains are at home without SetCaptainHome, which no melee script calls. 1.29.2, measured
 * on Plunder Isle with ai-captain-homeless.j and ai-captain-town.j (docs/games/warcraft-3/player-ai-captain-walk.md):
 * the attack captain stands 300 behind the hall as its Gold Mine sees it, for each race and with the mine 670 to 1088
 * away. New units walk to the defence captain's, between the two (#1008). Ours gathered the attack group there too. */

#include "test.h"
#include "t_captain_fixture.h"

#define CHM_NEAR 3.0f // distance; the measured places are whole numbers, and the captain stands on a free cell

static UnitAbilities_t const chm_mine_abilities = { .abilList = "Agld" };

static edict_t *chm_mine(float x, float y) {
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n', 'g', 'o', 'l'), x, y);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE; mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &chm_mine_abilities; mine->resources = 10000;
    return mine;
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
    if (hall) {
        edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 't', 'o', 'w'), hall->x, hall->y);
        unit->s.player = CAPT_BOT; unit->svflags |= SVF_MONSTER; unit->stand = unit_stand;
        unit->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    }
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

/* No hall, or none with a mine in reach: the Gold Mine nearest the player's start, and the start without one. */
TEST(wc3_captain_home, without_a_town_it_is_at_the_starts_mine) {
    botCaptain_t const *captain = chm_town(NULL, &MAKE(vec2_t, 1412, 1476));
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_ATTACK], 1412, 1476));
    T_STREQ(capt_answers(), "HG-");
    captain = chm_town(&MAKE(vec2_t, -1900, -1900), &MAKE(vec2_t, 1412, 1476));
    T_ASSERT(chm_at(&captain[BOT_CAPTAIN_ATTACK], 1412, 1476));
    captain = chm_town(NULL, NULL);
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

/* ResetCaptainLocs forgets the script's own home, and the captain stands at its town's from then on. */
TEST(wc3_captain_home, reset_captain_locs_gives_the_towns_home_back) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    botCaptain_t const *captain = chm_town(&MAKE(vec2_t, 0, 0), &MAKE(vec2_t, 512, 576));
    G_BotSetCaptainHome(player, 1, 1500, 0);
    T_ASSERT(chm_at(captain, 1500, 0));
    T_STREQ(capt_answers(), "-G-");
    G_BotTeleportCaptain(player, 1500, 0);
    T_STREQ(capt_answers(), "H--");
    G_BotResetCaptainLocs(player);
    T_ASSERT(chm_at(captain, -199, -224));
    T_STREQ(capt_answers(), "HG-");
}
#endif
