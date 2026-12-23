#ifdef BZ_TESTS
/*
 * Which town a gold mine belongs to (TownHasMine, TownWithMine, GetMinesOwned, GetGoldOwned, HarvestGold): the
 * nearest town, unless a finished gold drop-off of the player that is no town stands nearer the mine. #1267 gathers
 * the drop-offs and brings the towns up to date once per query instead of once per mine; these tests pin the answers
 * that must not change with it, the drop-off rule and its inverse cases included.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "../ai/bot_units.h"
#include "../skills/s_skills.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);

enum {
    BMO_HALL = MAKEFOURCC('h','t','o','w'),
    BMO_DROP = MAKEFOURCC('h','h','o','u'), // a building that takes gold and is no TownHall
    BMO_MINE = MAKEFOURCC('n','g','o','l'),
    BMO_PLAYER = 2, // player slot; the bot fixtures' usual computer player
    BMO_OTHER = 3, // player slot of a drop-off that is not the computer's
};

/* 1.29.2's UnitBalance.slk classifies the Town Hall "TownHall,Mechanical"; the drop-off building has no TownHall. */
static const char bmo_balance_slk[] =
    "ID;PWXL;N;E\nB;X7;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"type\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K400\nC;X3;K200\nC;X4;K1500\nC;X5;K180\nC;X6;K1\nC;X7;K\"TownHall,Mechanical\"\n"
    "C;X1;Y3;K\"hhou\"\nC;X2;K80\nC;X3;K20\nC;X4;K500\nC;X5;K35\nC;X6;K1\nE\n";

static UnitAbilities_t const bmo_drop_abilities = { .abilList = "Argl" };
static UnitAbilities_t const bmo_mine_abilities = { .abilList = "Agld" };

static slkTestData_t *bmo_install(slkTestData_t **old) {
    slkTestData_t *rows = parse_slk_string(bmo_balance_slk);
    reset_entities();
    setup_test_world();
    *old = G_SetSLKRows("UnitBalance", rows);
    game.clients[BMO_PLAYER].ps.number = BMO_PLAYER;
    game.clients[BMO_OTHER].ps.number = BMO_OTHER;
    return rows;
}

static void bmo_restore(slkTestData_t *rows, slkTestData_t *old) {
    G_BotStop(BMO_PLAYER);
    reset_entities();
    G_SetSLKRows("UnitBalance", old);
    free_slk_rows(rows);
}

static edict_t *bmo_unit(uint32_t class_id, float x, float y, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player; unit->data.UnitAbilities = abilities;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand; unit->targtype = TARG_GROUND;
    unit->svflags |= SVF_MONSTER;
    return unit;
}

static edict_t *bmo_mine(float x, float y, int32_t gold) {
    edict_t *mine = bmo_unit(BMO_MINE, x, y, PLAYER_NEUTRAL_PASSIVE, &bmo_mine_abilities);
    mine->resources = gold;
    return mine;
}

/* A drop-off of the computer's own nearer the mine than its town takes the mine from the town; farther, it does not;
 * another player's, however near, never does. */
TEST(wc3_bot_mine_owner, a_nearer_drop_off_of_no_town_takes_the_mine_and_only_the_owners_counts) {
    slkTestData_t *old, *rows = bmo_install(&old);
    player_t *player = &game.clients[BMO_PLAYER].ps;
    edict_t *hall = bmo_unit(BMO_HALL, 0, 0, BMO_PLAYER, &bmo_drop_abilities);
    edict_t *mine = bmo_mine(600, 0, 1500);
    edict_t *drop = bmo_unit(BMO_DROP, 900, 0, BMO_PLAYER, &bmo_drop_abilities);
    T_EQ(G_BotTown(player, 0), hall);
    T_NULL(G_BotTownMine(player, 0)); /* 600 from the town, 300 from the drop-off: the drop-off is nearer */
    T_EQ(G_BotMinesOwned(player), 0u); T_EQ(G_BotTownWithMine(player), -1);
    drop->s.origin2.x = 1300; /* 700 from the mine: the town is nearer */
    T_EQ(G_BotTownMine(player, 0), mine); T_EQ(G_BotMinesOwned(player), 1u); T_EQ(G_BotGoldOwned(player), 1500u);
    drop->s.origin2.x = 650; drop->s.player = BMO_OTHER; /* another player's, 50 from the mine */
    T_EQ(G_BotTownMine(player, 0), mine); T_EQ(G_BotTownWithMine(player), 0);
    bmo_restore(rows, old);
}

/* One drop-off list serves every mine of a query: it takes the mine it stands nearer than that mine's town and leaves
 * the other town's mine alone, so each town keeps answering for its own mine. */
TEST(wc3_bot_mine_owner, each_mine_is_judged_against_its_own_nearest_town) {
    slkTestData_t *old, *rows = bmo_install(&old);
    player_t *player = &game.clients[BMO_PLAYER].ps;
    edict_t *hall0 = bmo_unit(BMO_HALL, 0, 0, BMO_PLAYER, &bmo_drop_abilities);
    edict_t *hall1 = bmo_unit(BMO_HALL, 3000, 0, BMO_PLAYER, &bmo_drop_abilities);
    edict_t *mine0 = bmo_mine(400, 0, 1000), *mine1 = bmo_mine(2600, 0, 2500);
    edict_t *drop = bmo_unit(BMO_DROP, 2400, 0, BMO_PLAYER, &bmo_drop_abilities); /* 200 from mine1, 2000 from mine0 */
    T_EQ(G_BotTown(player, 0), hall0); T_EQ(G_BotTown(player, 1), hall1);
    T_EQ(G_BotTownMine(player, 0), mine0); T_NULL(G_BotTownMine(player, 1));
    T_EQ(G_BotMinesOwned(player), 1u); T_EQ(G_BotGoldOwned(player), 1000u); T_EQ(G_BotTownWithMine(player), 0);
    drop->s.origin2.x = 5000; /* 2400 from mine1, 2000 past hall1 */
    T_EQ(G_BotTownMine(player, 1), mine1); T_EQ(G_BotMinesOwned(player), 2u); T_EQ(G_BotGoldOwned(player), 3500u);
    bmo_restore(rows, old);
}

/* S_GoldMinesFor lists the overlays once and must answer as S_GoldMineGoldFor does of each edict: a free mine, a mine
 * held by an overlay (not listed) and that overlay (listed for its owner only), an empty mine, and an overlay whose
 * mine was replaced: it has gold of its own and holds the new mine no more. */
static void bmo_expect_mines_for(uint32_t player, edict_t *const *expect, uint32_t count) {
    static edict_t *mines[MAX_ENTITIES];
    uint32_t found = S_GoldMinesFor(player, mines), seen = 0;
    T_EQ(found, count);
    FOR_LOOP(i, MIN(found, count)) T_EQ(mines[i], expect[i]);
    FILTER_EDICTS(ent, S_GoldMineGoldFor(player, ent) > 0) T_EQ(ent, seen < count ? expect[seen++] : NULL);
    T_EQ(seen, count);
}

TEST(wc3_bot_mine_owner, gold_mines_for_answers_as_gold_for_does_of_every_edict) {
    slkTestData_t *old, *rows = bmo_install(&old);
    edict_t *held = bmo_mine(0, 0, 1700), *open = bmo_mine(1000, 0, 900), *stale_mine = bmo_mine(2000, 0, 800);
    edict_t *overlay = bmo_unit(MAKEFOURCC('u','g','o','l'), 0, 0, BMO_PLAYER, &bmo_drop_abilities);
    edict_t *stale = bmo_unit(MAKEFOURCC('u','g','o','l'), 2000, 0, BMO_PLAYER, &bmo_drop_abilities);
    bmo_mine(3000, 0, 0); /* empty */
    mineOverlay_t *ovl = G_AddMineOverlay(overlay), *old_ovl = G_AddMineOverlay(stale);
    ovl->parent = held; ovl->parent_spawn_time = held->spawn_time;
    old_ovl->parent = stale_mine; old_ovl->parent_spawn_time = stale_mine->spawn_time + 1;
    overlay->resources = 1700, stale->resources = 600;
    bmo_expect_mines_for(BMO_PLAYER, (edict_t *[]){ open, stale_mine, overlay, stale }, 4);
    bmo_expect_mines_for(BMO_OTHER, (edict_t *[]){ open, stale_mine }, 2);
    stale->resources = 0;
    bmo_expect_mines_for(BMO_PLAYER, (edict_t *[]){ open, stale_mine, overlay }, 3);
    bmo_restore(rows, old);
}

/* #3394: common.ai counts each unit type it wants and asks for each town's mine on every pass, and every question
 * walked all edicts. One walk serves them until another unit is made. */
TEST(wc3_bot_mine_owner, a_pass_of_questions_walks_the_edicts_once) {
    slkTestData_t *old, *rows = bmo_install(&old);
    player_t *player = &game.clients[BMO_PLAYER].ps;
    bmo_unit(BMO_HALL, 0, 0, BMO_PLAYER, &bmo_drop_abilities);
    edict_t *mine = bmo_mine(600, 0, 1500);
    T_EQ(G_BotTownMine(player, 0), mine);
    uint32_t const walks = G_TestBotUnitWalks();
    FOR_LOOP(i, 20) {
        T_EQ(G_BotTownUnitCount(player, BMO_HALL, 0, true), 1);
        T_EQ(G_BotTownMine(player, 0), mine);
        T_EQ(G_BotGoldOwned(player), 1500u);
    }
    T_EQ(G_TestBotUnitWalks(), walks);
    bmo_unit(BMO_HALL, 200, 0, BMO_PLAYER, &bmo_drop_abilities);
    FOR_LOOP(i, 20) T_EQ(G_BotTownUnitCount(player, BMO_HALL, 0, true), 1); /* the new hall is a town of its own */
    T_EQ(G_BotTownUnitCount(player, BMO_HALL, 1, true), 1);
    T_EQ(G_TestBotUnitWalks(), walks + 1);
    bmo_restore(rows, old);
}
#endif
