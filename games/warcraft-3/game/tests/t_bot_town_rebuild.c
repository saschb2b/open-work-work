#ifdef BZ_TESTS
/*
 * A computer player's town outlives its hall. 1.29.2's race scripts rebuild a lost hall with common.ai's
 * MeleeTownHall(town, hall): "if TownHasMine(townid) and not TownHasHall(townid) then SecondaryTown(townid, 1,
 * unitid)", which ends in SetProduce(1, hall, townid). Towns were the standing halls, so a town vanished with its hall:
 * TownHasMine was false, SetProduce found no town to build at and the computer sat on its workers and gold for the
 * rest of the game, and the ids of its other towns moved down by one.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void setup_test_world(void);
void unit_stand(edict_t *self);

enum {
    TRB_HALL = MAKEFOURCC('h','t','o','w'),
    TRB_FARM = MAKEFOURCC('h','h','o','u'),
    TRB_PEASANT = MAKEFOURCC('h','p','e','a'),
    TRB_FOOTMAN = MAKEFOURCC('h','f','o','o'),
    TRB_MINE = MAKEFOURCC('n','g','o','l'),
    TRB_PLAYER = 2, // player slot; the bot fixtures' usual computer player
    TRB_CELLS = 128, // pathmap cells per side; 4096 world units, room for two towns 2000 apart
    TRB_REACH = 1500, // world units; past the corner of the 1024-unit build search around a town
};

/* 1.29.2's UnitBalance.slk classifies the Town Hall "TownHall,Mechanical" in its type column; that makes an AI town. */
static const char trb_balance_slk[] =
    "ID;PWXL;N;E\nB;X7;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"type\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K400\nC;X3;K200\nC;X4;K1500\nC;X5;K180\nC;X6;K1\nC;X7;K\"TownHall,Mechanical\"\n"
    "C;X1;Y3;K\"hhou\"\nC;X2;K80\nC;X3;K20\nC;X4;K500\nC;X5;K35\nC;X6;K1\n"
    "C;X1;Y4;K\"hpea\"\nC;X2;K75\nC;X4;K220\nC;X5;K15\nE\n";
static const char trb_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"hhou\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
static const char trb_profile_slk[] =
    "ID;PWXL;N;E\nB;X2;Y4;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Builds\"\n"
    "C;X1;Y2;K\"htow\"\nC;X1;Y3;K\"hhou\"\n"
    "C;X1;Y4;K\"hpea\"\nC;X2;K\"htow,hhou\"\nE\n";

static UnitAbilities_t const trb_hall_abilities = { .abilList = "Argl" };
static UnitAbilities_t const trb_mine_abilities = { .abilList = "Agld" };
static UnitAbilities_t const trb_peasant_abilities = { .abilList = "Ahar" };

/* The swapped-in unit tables of one test and the ones they replaced. */
typedef struct {
    slkTestData_t *balance, *ui, *profile, *old_balance, *old_ui, *old_profile;
    player_t *player;
} trbFix_t;

static trbFix_t trb_install(void) {
    static uint8_t pathmap[TRB_CELLS * TRB_CELLS];
    trbFix_t f = { parse_slk_string(trb_balance_slk), parse_slk_string(trb_ui_slk), parse_slk_string(trb_profile_slk) };
    gameClient_t *client = &game.clients[TRB_PLAYER];
    reset_entities();
    setup_test_world();
    setup_test_pathmap(TRB_CELLS, TRB_CELLS, pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-512.0f, -512.0f}, .max = {3584.0f, 3584.0f}));
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    f.old_profile = G_SetProfileRows(f.profile);
    client->ps.number = TRB_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    f.player = &client->ps;
    G_BotClearHarvest(f.player);
    return f;
}

static void trb_restore(trbFix_t f) {
    G_BotStop(TRB_PLAYER);
    reset_entities();
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.profile);
    free_slk_rows(f.ui);
    free_slk_rows(f.balance);
}

static edict_t *trb_unit(uint32_t class_id, float x, float y, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player; unit->data.UnitAbilities = abilities;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand; unit->targtype = TARG_GROUND;
    return unit;
}

static edict_t *trb_hall(float x, float y) {
    edict_t *hall = trb_unit(TRB_HALL, x, y, TRB_PLAYER, &trb_hall_abilities);
    hall->svflags |= SVF_MONSTER;
    return hall;
}

static edict_t *trb_mine(float x, float y, int32_t gold) {
    edict_t *mine = trb_unit(TRB_MINE, x, y, PLAYER_NEUTRAL_PASSIVE, &trb_mine_abilities);
    mine->resources = gold;
    return mine;
}

static edict_t *trb_peasant(float x, float y) {
    edict_t *peasant = trb_unit(TRB_PEASANT, x, y, TRB_PLAYER, &trb_peasant_abilities);
    peasant->svflags |= SVF_MONSTER;
    return peasant;
}

/* How far from a point the worker was sent to build. */
static float trb_site_dist(edict_t const *worker, float x, float y) {
    return worker->goalentity ? Vector2_distance(&worker->goalentity->s.origin2, &MAKE(vec2_t, x, y)) : -1.0f;
}

/* human.ai's "need a hall or we can't resource and make more peasants": MeleeTownHall(0, TOWN_HALL). */
TEST(wc3_bot_town_rebuild, town_keeps_its_mine_and_set_produce_rebuilds_the_hall_at_its_site) {
    trbFix_t f = trb_install();
    edict_t *hall = trb_hall(1024, 1024), *mine = trb_mine(1024 + 700, 1024, 1000);
    edict_t *peasant = trb_peasant(1024, 1024 - 200);

    T_EQ(G_BotTown(f.player, 0), hall); T_EQ(G_BotTownMine(f.player, 0), mine);
    unit_die(hall, NULL);
    T_ASSERT(!G_BotUnitAlive(hall));
    T_NULL(G_BotTown(f.player, 0)); /* TownHasHall(0) */
    T_EQ(G_BotTownMine(f.player, 0), mine); /* TownHasMine(0) */
    T_EQ(G_BotTownWithMine(f.player), 0); T_EQ(G_BotMinesOwned(f.player), 1); T_EQ(G_BotGoldOwned(f.player), 1000);
    T_EQ(G_BotTownUnitCount(f.player, TRB_HALL, 0, false), 0);
    T_ASSERT(G_BotProduce(f.player, 1, TRB_HALL, 0));
    T_EQ(peasant->orders->build_project, TRB_HALL);
    T_ASSERT(trb_site_dist(peasant, 1024, 1024) >= 0 && trb_site_dist(peasant, 1024, 1024) < TRB_REACH);
    /* The Construction Site Indicator the order leaves at the site is a Town Hall to look at and no hall yet. */
    T_NOT_NULL(peasant->orders->build_preview);
    T_NULL(G_BotTown(f.player, 0)); T_NULL(G_BotTown(f.player, 1));
    /* StartUnit asks GetTownUnitCount(hall, town, false) before SetProduce: the ordered hall counts at its town. */
    T_ASSERT(G_BotTownUnitCount(f.player, TRB_HALL, 0, false) >= 1);
    T_EQ(G_BotTownUnitCount(f.player, TRB_PEASANT, 0, true), 1);
    trb_restore(f);
}

/* The build requests of the race scripts name no town (SetBuildUnit is town -1): they go to the first town's site. */
TEST(wc3_bot_town_rebuild, a_player_without_a_hall_still_builds_at_its_town) {
    trbFix_t f = trb_install();
    edict_t *hall = trb_hall(1024, 1024), *peasant = trb_peasant(1024, 1024 - 200);

    T_EQ(G_BotTown(f.player, 0), hall);
    unit_die(hall, NULL);
    T_ASSERT(G_BotProduce(f.player, 1, TRB_FARM, -1));
    T_EQ(peasant->orders->build_project, TRB_FARM);
    T_ASSERT(trb_site_dist(peasant, 1024, 1024) >= 0 && trb_site_dist(peasant, 1024, 1024) < TRB_REACH);
    trb_restore(f);
}

/* human.ai gathers at TownWithMine() and guards town 1 with GuardSecondary(1, ...): a town's id is its own for good. */
TEST(wc3_bot_town_rebuild, losing_a_hall_leaves_the_other_towns_ids_alone) {
    trbFix_t f = trb_install();
    edict_t *hall0 = trb_hall(512, 512), *hall1 = trb_hall(2560, 512);
    edict_t *mine0 = trb_mine(512, 512 + 700, 1000), *mine1 = trb_mine(2560, 512 + 700, 2000);
    edict_t *footman = trb_unit(TRB_FOOTMAN, 600, 600, TRB_PLAYER, NULL);
    footman->svflags |= SVF_MONSTER;

    T_EQ(G_BotTown(f.player, 0), hall0); T_EQ(G_BotTown(f.player, 1), hall1);
    unit_die(hall0, NULL);
    T_NULL(G_BotTown(f.player, 0)); T_EQ(G_BotTown(f.player, 1), hall1); T_NULL(G_BotTown(f.player, 2));
    T_EQ(G_BotTownMine(f.player, 0), mine0); T_EQ(G_BotTownMine(f.player, 1), mine1);
    T_EQ(G_BotTownWithMine(f.player), 0); T_EQ(G_BotMinesOwned(f.player), 2); T_EQ(G_BotGoldOwned(f.player), 3000);
    /* The units at the lost hall's site stay that town's, and do not become the next town's. */
    T_EQ(G_BotTownUnitCount(f.player, TRB_FOOTMAN, 0, true), 1);
    T_EQ(G_BotTownUnitCount(f.player, TRB_FOOTMAN, 1, true), 0);
    /* The mine of a town without a hall runs dry like any other: TownWithMine moves on. */
    mine0->resources = 0;
    T_NULL(G_BotTownMine(f.player, 0)); T_EQ(G_BotTownWithMine(f.player), 1); T_EQ(G_BotMinesOwned(f.player), 1);
    trb_restore(f);
}

/* The hall the script had rebuilt is the town's hall again; a hall at a place of its own is a new town. */
TEST(wc3_bot_town_rebuild, a_hall_rebuilt_at_the_site_takes_the_town_over) {
    trbFix_t f = trb_install();
    edict_t *hall0 = trb_hall(512, 512), *hall1 = trb_hall(2560, 512), *rebuilt, *site, *far;

    T_EQ(G_BotTown(f.player, 0), hall0); T_EQ(G_BotTown(f.player, 1), hall1);
    unit_die(hall0, NULL);
    T_NULL(G_BotTown(f.player, 0));
    /* An unfinished hall is no hall yet, as before. */
    site = trb_hall(512 + 160, 512);
    G_AddConstruction(site);
    T_NULL(G_BotTown(f.player, 0));
    G_FreeEdict(site);
    rebuilt = trb_hall(512 + 160, 512 - 96);
    T_EQ(G_BotTown(f.player, 0), rebuilt); T_EQ(G_BotTown(f.player, 1), hall1); T_NULL(G_BotTown(f.player, 2));
    far = trb_hall(2560, 2560);
    T_EQ(G_BotTown(f.player, 2), far); T_EQ(G_BotTown(f.player, 0), rebuilt); T_EQ(G_BotTown(f.player, 1), hall1);
    trb_restore(f);
}

/* undead.ai's harvest_gold asks only TownHasMine before HarvestGold(town, 5), hall or none. */
TEST(wc3_bot_town_rebuild, workers_gather_at_a_town_without_a_hall) {
    trbFix_t f = trb_install();
    edict_t *hall = trb_hall(1024, 1024), *mine = trb_mine(1024 + 700, 1024, 1000);
    edict_t *peasant = trb_peasant(1024, 1024 - 200);

    T_EQ(G_BotTown(f.player, 0), hall);
    unit_die(hall, NULL);
    G_BotHarvest(f.player, 0, 1, true);
    T_EQ(peasant->goalentity, mine);
    T_ASSERT(peasant->currentmove && peasant->currentmove->proc == CAbilityGoldMine);
    trb_restore(f);
}

/* The same through the natives, as common.ai's MeleeTownHall asks: the hall falls while the script sleeps. */
TEST(wc3_bot_town_rebuild, script_rebuilds_the_hall_through_the_natives) {
    trbFix_t f = trb_install();
    edict_t *hall = trb_hall(1024, 1024), *peasant = trb_peasant(1024, 1024 - 200);
    trb_mine(1024 + 700, 1024, 1000);

    T_ASSERT(G_BotStart(f.player, "test_town_rebuild.ai", BOT_MELEE));
    G_BotRunFrame();
    T_NOT_NULL(level.bots[TRB_PLAYER].vm);
    if (level.bots[TRB_PLAYER].vm) T_ASSERT(!jass_rterror_pending(level.bots[TRB_PLAYER].vm));
    T_EQ(peasant->orders->build_project, 0);
    unit_die(hall, NULL);
    level.time += 5000;
    G_BotRunFrame();
    T_NOT_NULL(level.bots[TRB_PLAYER].vm);
    if (level.bots[TRB_PLAYER].vm) T_ASSERT(!jass_rterror_pending(level.bots[TRB_PLAYER].vm));
    T_EQ(peasant->orders->build_project, TRB_HALL);
    T_ASSERT(trb_site_dist(peasant, 1024, 1024) >= 0 && trb_site_dist(peasant, 1024, 1024) < TRB_REACH);
    trb_restore(f);
}

#endif
