#ifdef BZ_TESTS
/*
 * An Undead or Night Elf computer player gathers. undead.ai calls HarvestGold(town,5) behind TownHasMine(town) and
 * HarvestWood(0,WG); elf.ai calls HarvestGold(TownWithMine(),4) and HarvestWood(0,20). The natives knew only Ahar
 * workers and halls that take returned gold, so a Necropolis or a Tree of Life had no mine, Acolytes and Wisps never
 * went to their Haunted or Entangled mine and Ghouls and Wisps never took lumber: the computer played on its
 * starting gold. The fixtures give one Acolyte and one Wisp a custom ability on the stock class, as a custom map does.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
void unit_stand(edict_t *self);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void SP_monster_tree(edict_t *self);

#define BHR_PLAYER 2 // the computer player's slot, as in t_bot.c
#define BHR_GOLD 1700 // gold left in the mine under the overlay; not a stock amount, so GetGoldOwned must read it

/* Rng of Aaha and Aenc is 64 here so a worker 300 units out has to walk; A0ah and A0wh are a map's own abilities. */
static char const bhr_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"Dur1\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\n"
    "C;Y3;X1;K\"Aaha\"\nC;Y3;X2;K\"Aaha\"\nC;Y3;X3;K64\n"
    "C;Y4;X1;K\"A0ah\"\nC;Y4;X2;K\"Aaha\"\nC;Y4;X3;K64\n"
    "C;Y5;X1;K\"Abgm\"\nC;Y5;X2;K\"Abgm\"\nC;Y5;X4;K10\nC;Y5;X5;K1\nC;Y5;X6;K5\nC;Y5;X7;K200\n"
    "C;Y6;X1;K\"Aegm\"\nC;Y6;X2;K\"Aegm\"\nC;Y6;X4;K10\nC;Y6;X5;K1\n"
    "C;Y7;X1;K\"Aenc\"\nC;Y7;X2;K\"Aenc\"\nC;Y7;X3;K64\nC;Y7;X4;K5\n"
    "C;Y8;X1;K\"Awha\"\nC;Y8;X2;K\"Awha\"\nC;Y8;X3;K900\nC;Y8;X4;K5\nC;Y8;X8;K8\n"
    "C;Y9;X1;K\"A0wh\"\nC;Y9;X2;K\"Awha\"\nC;Y9;X3;K900\nC;Y9;X4;K5\nC;Y9;X8;K8\n"
    "C;Y10;X1;K\"Ahrl\"\nC;Y10;X2;K\"Ahrl\"\nC;Y10;X3;K128\nC;Y10;X4;K3\nC;Y10;X5;K20\nC;Y10;X8;K1\n"
    "E\n";

/* The 1.29.2 ability lists of Units\UnitAbilities.slk, cut to what the gathering reads. */
static UnitAbilities_t const bhr_necropolis = { .abilList = "Abgl,Arlm" };
static UnitAbilities_t const bhr_tree_of_life = { .abilList = "Aent,Aeat,Aro1,Abdl,Atol,Arlm" };
static UnitAbilities_t const bhr_town_hall = { .abilList = "Argl" };
static UnitAbilities_t const bhr_gold_mine = { .abilList = "Agld,Avul" };
static UnitAbilities_t const bhr_haunted_mine = { .abilList = "Abgl,Abgm" };
static UnitAbilities_t const bhr_entangled_mine = { .abilList = "Aenc,Aegm" };
static UnitAbilities_t const bhr_acolyte = { .abilList = "Aaha,Arst,Alam,Auns" };
static UnitAbilities_t const bhr_map_acolyte = { .abilList = "A0ah" };
static UnitAbilities_t const bhr_ghoul = { .abilList = "Acan,Ahrl,Aiun" };
static UnitAbilities_t const bhr_wisp = { .abilList = "Adtn,Aren,Awha,Ault" };
static UnitAbilities_t const bhr_map_wisp = { .abilList = "A0wh" };
static UnitAbilities_t const bhr_peasant = { .abilList = "Ahar" };
static UnitBalance_t const bhr_hall_balance = { .type = "TownHall" };

static slkTestData_t *bhr_rows, *bhr_old;

static void bhr_begin(void) {
    reset_entities();
    setup_test_world();
    bhr_rows = parse_slk_string(bhr_slk);
    bhr_old = G_SetSLKRows("AbilityData", bhr_rows);
    G_BotClearHarvest(&game.clients[BHR_PLAYER].ps);
}

static void bhr_end(void) {
    G_SetSLKRows("AbilityData", bhr_old);
    free_slk_rows(bhr_rows);
}

static edict_t *bhr_unit(uint32_t class_id, float x, float y, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player; unit->data.UnitAbilities = abilities; unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand;
    unit->collision = 16.0f; unit->unitinfo.MoveSpeed = 100.0f; unit->targtype = TARG_GROUND;
    if (abilities == &bhr_necropolis || abilities == &bhr_tree_of_life || abilities == &bhr_town_hall)
        unit->data.UnitBalance = &bhr_hall_balance;
    return unit;
}

static edict_t *bhr_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE; tree->health.value = tree->health.max_value = 100;
    return tree;
}

/* A neutral Gold Mine at x,y under the player's Haunted or Entangled mine, as Blizzard.j leaves a melee start. */
static edict_t *bhr_overlay(uint32_t class_id, float x, float y, UnitAbilities_t const *abilities) {
    edict_t *parent = bhr_unit(MAKEFOURCC('n','g','o','l'), x, y, PLAYER_NEUTRAL_PASSIVE, &bhr_gold_mine);
    edict_t *overlay = bhr_unit(class_id, x, y, BHR_PLAYER, abilities);
    parent->resources = BHR_GOLD;
    T_ASSERT(S_MineOverlayBind(overlay, parent));
    return overlay;
}

static bool bhr_reserved(edict_t *unit) {
    FOR_EACH_ARRAY(edict_t *, it, level.bots[BHR_PLAYER].harvesters)
        if (*it == unit) return true;
    return false;
}

TEST(wc3_bot_harvest_races, undead_town_owns_its_haunted_mine) {
    player_t *player = &game.clients[BHR_PLAYER].ps;
    bhr_begin();
    bhr_unit(MAKEFOURCC('u','n','p','l'), 0, 0, BHR_PLAYER, &bhr_necropolis);
    edict_t *haunted = bhr_overlay(MAKEFOURCC('u','g','o','l'), 320, 0, &bhr_haunted_mine);

    T_EQ(G_BotTownMine(player, 0), haunted); T_EQ(G_BotTownWithMine(player), 0);
    T_EQ(G_BotMinesOwned(player), 1); T_EQ(G_BotGoldOwned(player), BHR_GOLD);
    /* Another player's Haunted Mine is nobody else's mine, and neither is the Gold Mine hidden under it. */
    haunted->s.player = 1;
    T_NULL(G_BotTownMine(player, 0)); T_EQ(G_BotTownWithMine(player), -1); T_EQ(G_BotMinesOwned(player), 0);
    bhr_end();
}

/* undead.ai asks for a Haunted Mine at a town only behind TownHasMine, so a free Gold Mine at a Necropolis counts. */
TEST(wc3_bot_harvest_races, free_mine_at_necropolis_or_tree_counts_and_overlay_wins) {
    player_t *player = &game.clients[BHR_PLAYER].ps;
    bhr_begin();
    bhr_unit(MAKEFOURCC('e','t','o','l'), 0, 0, BHR_PLAYER, &bhr_tree_of_life);
    edict_t *mine = bhr_unit(MAKEFOURCC('n','g','o','l'), 200, 0, PLAYER_NEUTRAL_PASSIVE, &bhr_gold_mine);
    mine->resources = 900;
    T_EQ(G_BotTownMine(player, 0), mine); T_EQ(G_BotGoldOwned(player), 900);
    edict_t *entangled = bhr_overlay(MAKEFOURCC('e','g','o','l'), 320, 0, &bhr_entangled_mine);
    T_EQ(G_BotTownMine(player, 0), entangled); T_EQ(G_BotMinesOwned(player), 1);
    T_EQ(G_BotGoldOwned(player), BHR_GOLD);
    bhr_end();
}

TEST(wc3_bot_harvest_races, undead_acolytes_mine_and_free_ghouls_chop) {
    player_t *player = &game.clients[BHR_PLAYER].ps;
    bot_t *bot = level.bots + BHR_PLAYER;
    edict_t *aco[3], *ghoul, *soldier, *haunted, *tree;
    bhr_begin();
    bhr_unit(MAKEFOURCC('u','n','p','l'), 0, 0, BHR_PLAYER, &bhr_necropolis);
    haunted = bhr_overlay(MAKEFOURCC('u','g','o','l'), 320, 0, &bhr_haunted_mine);
    tree = bhr_tree(0, 320);
    FOR_LOOP(i, 3) aco[i] = bhr_unit(MAKEFOURCC('u','a','c','o'), 32 + 16.0f * i, 0, BHR_PLAYER, i ? &bhr_acolyte : &bhr_map_acolyte);
    soldier = bhr_unit(MAKEFOURCC('u','g','h','o'), 0, 32, BHR_PLAYER, &bhr_ghoul);
    ghoul = bhr_unit(MAKEFOURCC('u','g','h','o'), 0, 64, BHR_PLAYER, &bhr_ghoul);
    /* SetAssaultGroup(AG,AG,GHOUL) and HarvestWood(0,WG) with the others: a Ghoul of the attack wave is not a wood Ghoul
     * while there are enough, however near the town it stands. */
    G_BotInitAssault(player);
    bot->captains[BOT_CAPTAIN_ATTACK].units = gi.MemAlloc(sizeof(edict_t *));
    ARRAY_COUNT(bot->captains[BOT_CAPTAIN_ATTACK].units) = 1; bot->captains[BOT_CAPTAIN_ATTACK].units[0] = soldier;

    G_BotHarvest(player, 0, 5, true);
    T_EQ(ARRAY_COUNT(bot->harvesters), 3);
    FOR_LOOP(i, 3) {
        T_ASSERT(aco[i]->currentmove && aco[i]->currentmove->proc == CAbilityAcolyteHarvest);
        T_EQ(aco[i]->goalentity, haunted);
    }
    T_NULL(ghoul->currentmove); T_NULL(soldier->currentmove);
    G_BotHarvest(player, 0, 1, false);
    T_EQ(ARRAY_COUNT(bot->harvesters), 4); T_ASSERT(bhr_reserved(ghoul)); T_ASSERT(!bhr_reserved(soldier));
    T_ASSERT(ghoul->currentmove && ghoul->currentmove->proc == CAbilityHarvest); T_EQ(ghoul->goalentity, tree);
    T_NULL(soldier->currentmove);

    /* The next pass of the script's loop counts the same workers at their work and gives them no new order. */
    umove_t const *walk = aco[0]->currentmove;
    G_BotClearHarvest(player);
    G_BotHarvest(player, 0, 5, true); G_BotHarvest(player, 0, 1, false);
    T_EQ(ARRAY_COUNT(bot->harvesters), 4); T_EQ(aco[0]->currentmove, walk); T_EQ(ghoul->goalentity, tree);
    FOR_LOOP(i, 3) T_ASSERT(bhr_reserved(aco[i]));
    T_EQ(G_BotCaptainGroupSize(player), 1u);

    /* A pass for more than are free takes the wave's too, out of its captain's group (1.29.2, ai-captain-wood.j). */
    G_BotClearHarvest(player);
    G_BotHarvest(player, 0, 5, true); G_BotHarvest(player, 0, 2, false);
    T_EQ(ARRAY_COUNT(bot->harvesters), 5); T_ASSERT(bhr_reserved(soldier)); T_EQ(G_BotCaptainGroupSize(player), 0u);
    T_ASSERT(soldier->currentmove && soldier->currentmove->proc == CAbilityHarvest);

    /* The Acolytes arrive, take their ring slots and the mine pays the player from the Gold Mine under it. */
    FOR_LOOP(i, 3) {
        for (int tick = 0; tick < 400 && aco[i]->currentmove && !S_AcolyteHarvestIsActive(aco[i]); tick++) {
            level.time += FRAMETIME;
            aco[i]->currentmove->think(aco[i]);
        }
        T_ASSERT(S_AcolyteHarvestIsActive(aco[i]));
    }
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = 0; level.time += 10000;
    blight_mine_think(haunted);
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_GOLD], 10); T_EQ(G_BotGoldOwned(player), BHR_GOLD - 10);
    bhr_end();
}

TEST(wc3_bot_harvest_races, night_elf_wisps_enter_the_mine_and_take_lumber) {
    player_t *player = &game.clients[BHR_PLAYER].ps;
    bot_t *bot = level.bots + BHR_PLAYER;
    edict_t *wisp[5], *entangled, *tree[2];
    uint32_t in_mine = 0, on_tree = 0;
    bhr_begin();
    bhr_unit(MAKEFOURCC('e','t','o','l'), 0, 0, BHR_PLAYER, &bhr_tree_of_life);
    entangled = bhr_overlay(MAKEFOURCC('e','g','o','l'), 320, 0, &bhr_entangled_mine);
    tree[0] = bhr_tree(0, 320); tree[1] = bhr_tree(64, 320);
    /* Made from the last to the first: a pass takes the newest Wisp first (#1295), so wisp[0..3] go to the mine. */
    for (int32_t i = 4; i >= 0; i--)
        wisp[i] = bhr_unit(MAKEFOURCC('e','w','s','p'), 32 + 16.0f * i, 0, BHR_PLAYER, i ? &bhr_wisp : &bhr_map_wisp);

    T_EQ(G_BotTownWithMine(player), 0);
    /* elf.ai's loop: HarvestGold(T,4), HarvestWood(0,1), HarvestGold(T,1), HarvestWood(0,2). */
    G_BotHarvest(player, 0, 4, true); G_BotHarvest(player, 0, 1, false);
    G_BotHarvest(player, 0, 1, true); G_BotHarvest(player, 0, 2, false);
    T_EQ(ARRAY_COUNT(bot->harvesters), 5);
    FOR_LOOP(i, 5) {
        T_NOT_NULL(wisp[i]->currentmove);
        if (wisp[i]->orders->resource_goal == entangled) in_mine++;
        else if (wisp[i]->currentmove && wisp[i]->currentmove->proc == CAbilityWispHarvest) on_tree++;
    }
    T_EQ(in_mine, 4); T_EQ(on_tree, 1);
    T_ASSERT(wisp[4]->goalentity == tree[0] || wisp[4]->goalentity == tree[1]);

    /* The four board; in the mine, and on the way to it, they stay counted and the fifth keeps its tree. */
    FOR_LOOP(i, 4) {
        for (int tick = 0; tick < 400 && wisp[i]->currentmove && !S_CargoTransportForUnit(wisp[i]); tick++)
            wisp[i]->currentmove->think(wisp[i]);
        T_EQ(S_CargoTransportForUnit(wisp[i]), entangled);
    }
    G_BotClearHarvest(player);
    G_BotHarvest(player, 0, 4, true); G_BotHarvest(player, 0, 1, false);
    G_BotHarvest(player, 0, 1, true); G_BotHarvest(player, 0, 2, false);
    T_EQ(ARRAY_COUNT(bot->harvesters), 5);
    FOR_LOOP(i, 4) T_EQ(S_CargoTransportForUnit(wisp[i]), entangled);
    T_ASSERT(wisp[4]->currentmove && wisp[4]->currentmove->proc == CAbilityWispHarvest);
    bhr_end();
}

/* The natives through the script VM, with the guard both racial scripts put in front of HarvestGold. */
TEST(wc3_bot_harvest_races, harvest_natives_run_for_undead_through_the_bot_vm) {
    player_t *player = &game.clients[BHR_PLAYER].ps;
    bot_t *bot = level.bots + BHR_PLAYER;
    edict_t *aco[3], *ghoul, *haunted, *tree;
    bhr_begin();
    bhr_unit(MAKEFOURCC('u','n','p','l'), 0, 0, BHR_PLAYER, &bhr_necropolis);
    haunted = bhr_overlay(MAKEFOURCC('u','g','o','l'), 320, 0, &bhr_haunted_mine);
    tree = bhr_tree(0, 320);
    FOR_LOOP(i, 3) aco[i] = bhr_unit(MAKEFOURCC('u','a','c','o'), 32 + 16.0f * i, 0, BHR_PLAYER, &bhr_acolyte);
    ghoul = bhr_unit(MAKEFOURCC('u','g','h','o'), 0, 64, BHR_PLAYER, &bhr_ghoul);

    T_ASSERT(G_BotStart(player, "test_harvest_races.ai", BOT_CAMPAIGN));
    G_BotRunFrame();
    T_NOT_NULL(bot->vm); T_ASSERT(!jass_rterror_pending(bot->vm));
    T_EQ(ARRAY_COUNT(bot->harvesters), 4);
    FOR_LOOP(i, 3) T_EQ(aco[i]->goalentity, haunted);
    T_EQ(ghoul->goalentity, tree);
    bhr_end();
}

/* What Human and Orc computers did before stays: Ahar workers on the free mine their hall owns, and on trees. */
TEST(wc3_bot_harvest_races, human_peasants_gather_as_before) {
    player_t *player = &game.clients[BHR_PLAYER].ps;
    bot_t *bot = level.bots + BHR_PLAYER;
    bhr_begin();
    bhr_unit(MAKEFOURCC('h','t','o','w'), 0, 0, BHR_PLAYER, &bhr_town_hall);
    /* second is made first: a pass takes the newest Peasant first (#1295). */
    edict_t *second = bhr_unit(MAKEFOURCC('h','p','e','a'), 64, 0, BHR_PLAYER, &bhr_peasant);
    edict_t *first = bhr_unit(MAKEFOURCC('h','p','e','a'), 32, 0, BHR_PLAYER, &bhr_peasant);
    edict_t *mine = bhr_unit(MAKEFOURCC('n','g','o','l'), 320, 0, PLAYER_NEUTRAL_PASSIVE, &bhr_gold_mine);
    edict_t *tree = bhr_tree(0, 320);
    mine->resources = 1000;

    T_EQ(G_BotTownMine(player, 0), mine); T_EQ(G_BotMinesOwned(player), 1); T_EQ(G_BotGoldOwned(player), 1000);
    G_BotHarvest(player, 0, 1, true); G_BotHarvest(player, 0, 5, false);
    T_EQ(ARRAY_COUNT(bot->harvesters), 2);
    T_EQ(first->goalentity, mine); T_EQ(first->currentmove->proc, CAbilityGoldMine);
    T_EQ(second->goalentity, tree); T_EQ(second->currentmove->proc, CAbilityHarvest);
    bhr_end();
}
#endif
