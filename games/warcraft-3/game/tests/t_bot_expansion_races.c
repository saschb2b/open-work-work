#ifdef BZ_TESTS
/*
 * Undead and Night Elf computer players expand. common.ai's StartExpansion calls GetNextExpansion, GetExpansionFoe,
 * GetExpansionPeon and SetExpansion(peon, hall); undead.ai passes UNDEAD_MINE (BasicExpansion(c_mines < 2,
 * UNDEAD_MINE)), then asks MeleeTownHall(1, NECROPOLIS_1) where TownHasMine(1) and not TownHasHall(1); elf.ai passes
 * TREE_LIFE and gathers there with HarvestGold(T+1, 5). The natives knew only Ahar workers and gold drop-offs: the
 * expansion was the Gold Mine hidden under the player's own Haunted or Entangled mine, there was no peon, a Haunted
 * Mine was never placed on a mine and founded no town, and nothing entangled a Night Elf expansion's mine.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "../ai/bot_enemy.h"
#include "../ai/bot_master.h"
#include "../skills/s_skills.h"
#include "games/warcraft-3/common/difficulty.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void setup_test_world(void);
void unit_stand(edict_t *self);

enum {
    BER_NECROPOLIS = MAKEFOURCC('u','n','p','l'),
    BER_HAUNTED = MAKEFOURCC('u','g','o','l'),
    BER_ACOLYTE = MAKEFOURCC('u','a','c','o'),
    BER_GHOUL = MAKEFOURCC('u','g','h','o'),
    BER_TREE = MAKEFOURCC('e','t','o','l'),
    BER_ENTANGLED = MAKEFOURCC('e','g','o','l'),
    BER_WISP = MAKEFOURCC('e','w','s','p'),
    BER_MINE = MAKEFOURCC('n','g','o','l'),
    BER_PLAYER = 2, // the computer player's slot, as in t_bot.c
    BER_CELLS = 128, // pathmap cells per side; 4096 world units, room for two towns 2048 apart
    BER_EXP_X = 2944, // world x of the expansion's mine; 2505 from the main base's, as two less than 2240 apart are one place
    BER_LOOK = 10000, // ms the choice of an expansion stands (#3392)
    BER_HOME_GOLD = 1700, // gold under the main base's overlay; not a stock amount
    BER_EXP_GOLD = 4100, // gold of the expansion's mine; not a stock amount, so GetGoldOwned must sum both
    BER_SITE_REACH = 1024, // world units; the bot's build search around a town (32 rings of 32)
};

/* 1.29.2's tables cut to what expansion reads: the TownHall class, Builds, a Haunted Mine made on a mine (UnitData
 * isBuildOn, the Gold Mine canBuildOn) and costs. The Necropolis and the Tree of Life take no returned gold. */
static const char ber_balance_slk[] =
    "ID;PWXL;N;E\nB;X7;Y9;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"type\"\n"
    "C;X1;Y2;K\"unpl\"\nC;X2;K255\nC;X4;K1500\nC;X5;K120\nC;X6;K1\nC;X7;K\"TownHall\"\n"
    "C;X1;Y3;K\"ugol\"\nC;X2;K256\nC;X4;K800\nC;X5;K30\nC;X6;K1\n"
    "C;X1;Y4;K\"etol\"\nC;X2;K340\nC;X3;K185\nC;X4;K1300\nC;X5;K110\nC;X6;K1\nC;X7;K\"TownHall,Ancient\"\n"
    "C;X1;Y5;K\"egol\"\nC;X4;K800\nC;X5;K5\nC;X6;K1\n"
    "C;X1;Y6;K\"ngol\"\nC;X4;K2000\nC;X6;K1\n"
    "C;X1;Y7;K\"uaco\"\nC;X2;K75\nC;X4;K220\n"
    "C;X1;Y8;K\"ugho\"\nC;X2;K120\nC;X4;K340\n"
    "C;X1;Y9;K\"ewsp\"\nC;X2;K60\nC;X4;K120\nE\n";
static const char ber_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y6;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"unpl\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"ugol\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y4;K\"etol\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y5;K\"egol\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y6;K\"ngol\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
static const char ber_data_slk[] =
    "ID;PWXL;N;E\nB;X4;Y4;D0\n"
    "C;X1;Y1;K\"unitID\"\nC;X2;K\"isBuildOn\"\nC;X3;K\"canBuildOn\"\nC;X4;K\"cargoSize\"\n"
    "C;X1;Y2;K\"ugol\"\nC;X2;K1\nC;X3;K0\n"
    "C;X1;Y3;K\"ngol\"\nC;X2;K0\nC;X3;K1\n"
    "C;X1;Y4;K\"ewsp\"\nC;X2;K0\nC;X3;K0\nC;X4;K1\nE\n";
static const char ber_profile_slk[] =
    "ID;PWXL;N;E\nB;X2;Y7;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Builds\"\n"
    "C;X1;Y2;K\"unpl\"\nC;X1;Y3;K\"ugol\"\nC;X1;Y4;K\"etol\"\n"
    "C;X1;Y5;K\"uaco\"\nC;X2;K\"unpl,ugol\"\n"
    "C;X1;Y6;K\"ewsp\"\nC;X2;K\"etol\"\n"
    "C;X1;Y7;K\"ugho\"\nE\n";
/* Rng of Aaha, Aenc and Aent is 64 so workers walk; Aent makes the egol of its UnitID column. */
static const char ber_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"UnitID1\"\nC;Y1;X10;K\"HeroDur1\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\n"
    "C;Y3;X1;K\"Aaha\"\nC;Y3;X2;K\"Aaha\"\nC;Y3;X3;K64\n"
    "C;Y4;X1;K\"Abgm\"\nC;Y4;X2;K\"Abgm\"\nC;Y4;X4;K10\nC;Y4;X5;K1\nC;Y4;X6;K5\nC;Y4;X7;K200\n"
    "C;Y5;X1;K\"Aegm\"\nC;Y5;X2;K\"Aegm\"\nC;Y5;X4;K10\nC;Y5;X5;K1\n"
    "C;Y6;X1;K\"Aenc\"\nC;Y6;X2;K\"Aenc\"\nC;Y6;X3;K64\nC;Y6;X4;K5\n"
    "C;Y7;X1;K\"Awha\"\nC;Y7;X2;K\"Awha\"\nC;Y7;X3;K900\nC;Y7;X4;K5\nC;Y7;X8;K8\n"
    "C;Y8;X1;K\"Ahrl\"\nC;Y8;X2;K\"Ahrl\"\nC;Y8;X3;K128\nC;Y8;X4;K3\nC;Y8;X5;K20\nC;Y8;X8;K1\n"
    "C;Y9;X1;K\"Aent\"\nC;Y9;X2;K\"Aent\"\nC;Y9;X3;K64\nC;Y9;X9;K\"egol\"\n"
    "C;Y10;X1;K\"Aro1\"\nC;Y10;X2;K\"Aro1\"\nC;Y10;X8;K1\nC;Y10;X10;K1\nE\n";

/* The Entangled Gold Mine the Tree of Life makes is spawned from the tables, so its abilities are a table row. */
static const char ber_unit_abilities_slk[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"egol\"\nC;X2;K\"Aenc,Aegm\"\nE\n";

/* The 1.29.2 ability lists of Units\UnitAbilities.slk, cut to what gathering and entangling read. */
static UnitAbilities_t const ber_necropolis = { .abilList = "Abgl,Arlm" };
static UnitAbilities_t const ber_tree_of_life = { .abilList = "Aent,Aro1,Arlm" };
static UnitAbilities_t const ber_gold_mine = { .abilList = "Agld" };
static UnitAbilities_t const ber_haunted_mine = { .abilList = "Abgl,Abgm" };
static UnitAbilities_t const ber_entangled_mine = { .abilList = "Aenc,Aegm" };
static UnitAbilities_t const ber_acolyte = { .abilList = "Aaha" };
static UnitAbilities_t const ber_ghoul = { .abilList = "Ahrl" };
static UnitAbilities_t const ber_wisp = { .abilList = "Awha" };

/* The swapped-in tables of one test and the ones they replaced. */
typedef struct {
    slkTestData_t *rows[6], *old[6];
    player_t *player;
} berFix_t;

static void ber_noop_write(pfWriteType_t type, void const *value) { (void)type; (void)value; }
static void ber_noop_unicast(edict_t *ent) { (void)ent; }

static berFix_t ber_install(void) {
    static uint8_t pathmap[BER_CELLS * BER_CELLS];
    berFix_t f = { .rows = { parse_slk_string(ber_balance_slk), parse_slk_string(ber_ui_slk),
        parse_slk_string(ber_data_slk), parse_slk_string(ber_ability_slk), parse_slk_string(ber_profile_slk),
        parse_slk_string(ber_unit_abilities_slk) } };
    gameClient_t *client = &game.clients[BER_PLAYER];
    reset_entities();
    setup_test_world();
    setup_test_pathmap(BER_CELLS, BER_CELLS, pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-512.0f, -512.0f}, .max = {3584.0f, 3584.0f}));
    f.old[0] = G_SetSLKRows("UnitBalance", f.rows[0]);
    f.old[1] = G_SetSLKRows("UnitUI", f.rows[1]);
    f.old[2] = G_SetSLKRows("UnitData", f.rows[2]);
    f.old[3] = G_SetSLKRows("AbilityData", f.rows[3]);
    f.old[4] = G_SetProfileRows(f.rows[4]);
    f.old[5] = G_SetSLKRows("UnitAbilities", f.rows[5]);
    client->ps.number = BER_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    f.player = &client->ps;
    G_BotClearHarvest(f.player);
    return f;
}

static void ber_restore(berFix_t f) {
    G_BotStop(BER_PLAYER);
    reset_entities();
    G_SetSLKRows("UnitAbilities", f.old[5]);
    G_SetProfileRows(f.old[4]);
    G_SetSLKRows("AbilityData", f.old[3]);
    G_SetSLKRows("UnitData", f.old[2]);
    G_SetSLKRows("UnitUI", f.old[1]);
    G_SetSLKRows("UnitBalance", f.old[0]);
    FOR_LOOP(i, 6) free_slk_rows(f.rows[i]);
}

static edict_t *ber_unit(uint32_t class_id, float x, float y, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player; unit->data.UnitAbilities = abilities;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand; unit->targtype = TARG_GROUND;
    unit->collision = 16.0f; unit->unitinfo.MoveSpeed = 300.0f; unit->svflags |= SVF_MONSTER;
    return unit;
}

static edict_t *ber_mine(float x, float y, int32_t gold) {
    edict_t *mine = ber_unit(BER_MINE, x, y, PLAYER_NEUTRAL_PASSIVE, &ber_gold_mine);
    mine->resources = gold;
    return mine;
}

/* A finished Haunted or Entangled mine of the player on the Gold Mine, as Blizzard.j leaves a melee start. */
static edict_t *ber_overlay(uint32_t class_id, edict_t *parent) {
    edict_t *overlay = ber_unit(class_id, parent->s.origin2.x, parent->s.origin2.y, BER_PLAYER,
        class_id == BER_HAUNTED ? &ber_haunted_mine : &ber_entangled_mine);
    T_ASSERT(S_MineOverlayBind(overlay, parent));
    return overlay;
}

/* A rooted Tree of Life that can entangle, as after its construction. */
static edict_t *ber_tree(float x, float y) {
    edict_t *tree = ber_unit(BER_TREE, x, y, BER_PLAYER, &ber_tree_of_life);
    G_ActorAddSkill(tree, MAKEFOURCC('A','e','n','t'));
    G_ActorAddSkill(tree, MAKEFOURCC('A','r','o','1'));
    G_AddAncientRoot(tree);
    G_GetAncientRoot(tree)->ability = MAKEFOURCC('A','r','o','1');
    G_GetAncientRoot(tree)->mode = ANCIENT_ROOTED;
    tree->s.flags |= EF_BUILDING; tree->aiflags |= AI_IMMOBILE; tree->runtime.flags |= UNIT_BALANCE_BUILDING;
    return tree;
}

/* Where a worker was sent to build, or a point far off the map when it was sent nowhere. */
static vec2_t ber_site(edict_t const *worker) {
    return worker->goalentity ? worker->goalentity->s.origin2 : MAKE(vec2_t, -9999.0f, -9999.0f);
}

/* The unit of the player with this build order, or NULL. */
static edict_t *ber_builder(uint32_t class_id) {
    FILTER_EDICTS(ent, ent->inuse && ent->s.player == BER_PLAYER && ent->orders && ent->orders->build_project == class_id)
        return ent;
    return NULL;
}

static void ber_forget_order(edict_t *worker) { T_ASSERT(unit_issueimmediateorder(worker, "stop")); }

TEST(wc3_bot_expansion_races, undead_haunts_an_expansion_and_builds_a_necropolis_there) {
    berFix_t f = ber_install();
    bot_t *bot = level.bots + BER_PLAYER;
    edict_t *home = ber_mine(512, 1112, BER_HOME_GOLD), *mine = ber_mine(BER_EXP_X, 512, BER_EXP_GOLD);
    edict_t *ghoul, *haunted, *necro, *worker;
    vec2_t site;
    ber_unit(BER_NECROPOLIS, 512, 512, BER_PLAYER, &ber_necropolis);
    ber_overlay(BER_HAUNTED, home);
    ghoul = ber_unit(BER_GHOUL, 700, 512, BER_PLAYER, &ber_ghoul);
    FOR_LOOP(i, 3) ber_unit(BER_ACOLYTE, 600 + 32.0f * i, 600, BER_PLAYER, &ber_acolyte);

    /* The expansion is the free mine, not the Gold Mine hidden under the main base's Haunted Mine, and its peon an
     * Acolyte, not the Ghoul nearer to it, which gathers lumber only and builds nothing. */
    T_EQ(G_BotNextExpansion(f.player), 1); /* the main base's mine is site 0 */
    T_EQ(G_BotExpansionMine(f.player), mine);
    T_FEQ(G_BotExpansionPosition(f.player).x, BER_EXP_X, 0.001f);
    T_NULL(G_BotExpansionFoe(f.player));
    worker = G_BotExpansionPeon(f.player);
    T_NOT_NULL(worker); T_ASSERT(worker != ghoul && worker && worker->class_id == BER_ACOLYTE);
    /* StartExpansion(qty, UNDEAD_MINE): the Haunted Gold Mine goes on the mine itself. */
    T_ASSERT(worker && G_BotSetExpansion(f.player, worker, BER_HAUNTED));
    T_EQ(worker ? worker->orders->build_project : 0, BER_HAUNTED);
    site = worker ? ber_site(worker) : MAKE(vec2_t, 0, 0);
    T_FEQ(site.x, BER_EXP_X, 0.001f); T_FEQ(site.y, 512.0f, 0.001f);
    T_EQ(G_BotMinesOwned(f.player), 1);

    /* The Haunted Mine stands: it founds town 1, which has a mine and no hall, as MeleeTownHall(1, NECROPOLIS_1)
     * asks, and it counts in GetMinesOwned and GetGoldOwned. */
    if (worker) ber_forget_order(worker);
    haunted = ber_overlay(BER_HAUNTED, mine);
    T_EQ(G_BotExpansionMine(f.player), mine); /* the answer still stands */
    level.time += BER_LOOK + FRAMETIME;
    T_NULL(G_BotExpansionMine(f.player));
    T_EQ(G_BotNextExpansion(f.player), -1); /* no free mine is left */
    T_NULL(G_BotTown(f.player, 1)); T_EQ(G_BotTownMine(f.player, 1), haunted);
    T_EQ(G_BotMinesOwned(f.player), 2); T_EQ(G_BotGoldOwned(f.player), BER_HOME_GOLD + BER_EXP_GOLD);
    T_EQ(G_BotTownWithMine(f.player), 0);
    T_ASSERT(G_BotProduce(f.player, 1, BER_NECROPOLIS, 1));
    worker = ber_builder(BER_NECROPOLIS);
    T_NOT_NULL(worker);
    site = worker ? ber_site(worker) : MAKE(vec2_t, 0, 0);
    T_ASSERT(Vector2_distance(&site, &mine->s.origin2) < BER_SITE_REACH);

    /* The Necropolis stands there: it is town 1's hall, and HarvestGold(1, 2) sends Acolytes to the new mine. */
    if (worker) ber_forget_order(worker);
    necro = ber_unit(BER_NECROPOLIS, site.x, site.y, BER_PLAYER, &ber_necropolis);
    T_EQ(G_BotTown(f.player, 1), necro); T_EQ(G_BotTownMine(f.player, 1), haunted); T_EQ(G_BotMinesOwned(f.player), 2);
    G_BotHarvest(f.player, 1, 2, true);
    T_EQ(ARRAY_COUNT(bot->harvesters), 2);
    FOR_EACH_ARRAY(edict_t *, it, bot->harvesters) {
        T_EQ((*it)->class_id, BER_ACOLYTE);
        T_ASSERT((*it)->currentmove && (*it)->currentmove->proc == CAbilityAcolyteHarvest);
        T_EQ((*it)->goalentity, haunted);
    }
    ber_restore(f);
}

/* undead.ai's undead_mine(town): SecondaryTown(town, 1, UNDEAD_MINE) behind TownHasMine(town), at a town whose
 * Necropolis came first. The Haunted Mine goes on that town's free mine; a town already haunted asks for none. */
TEST(wc3_bot_expansion_races, set_produce_puts_a_haunted_mine_on_the_towns_free_mine) {
    berFix_t f = ber_install();
    edict_t *home = ber_mine(512, 1112, BER_HOME_GOLD), *mine = ber_mine(2560, 512, BER_EXP_GOLD), *aco, *worker;
    vec2_t site;
    ber_unit(BER_NECROPOLIS, 512, 512, BER_PLAYER, &ber_necropolis);
    ber_overlay(BER_HAUNTED, home);
    ber_unit(BER_NECROPOLIS, 2560, 900, BER_PLAYER, &ber_necropolis);
    aco = ber_unit(BER_ACOLYTE, 600, 600, BER_PLAYER, &ber_acolyte);

    T_EQ(G_BotTownMine(f.player, 1), mine);
    T_ASSERT(!G_BotProduce(f.player, 1, BER_HAUNTED, 0));
    T_EQ(aco->orders->build_project, 0);
    T_ASSERT(G_BotProduce(f.player, 1, BER_HAUNTED, 1));
    worker = ber_builder(BER_HAUNTED);
    T_EQ(worker, aco);
    site = ber_site(aco);
    T_FEQ(site.x, 2560.0f, 0.001f); T_FEQ(site.y, 512.0f, 0.001f);
    ber_restore(f);
}

/* An enemy can tear down a Haunted Gold Mine and leave the Necropolis beside it. Hard's and Master's script (#2139) rebuilt halls only: a
 * Master with 9150 gold under its main base's mine and eight Acolytes brought in nothing from minute 24 of a game to its end. */
TEST(wc3_bot_expansion_races, hard_and_master_haunt_a_mine_again) {
    berFix_t f = ber_install();
    edict_t *home = ber_mine(512, 1112, BER_HOME_GOLD), *aco;
    uint32_t const race = f.player->race;
    vec2_t site;
    ber_mine(2560, 512, BER_EXP_GOLD);
    ber_unit(BER_NECROPOLIS, 512, 512, BER_PLAYER, &ber_necropolis);
    ber_overlay(BER_HAUNTED, home);
    ber_unit(BER_NECROPOLIS, 2560, 900, BER_PLAYER, &ber_necropolis);
    aco = ber_unit(BER_ACOLYTE, 600, 600, BER_PLAYER, &ber_acolyte);
    f.player->race = kPlayerRaceUndead;
    game.clients[BER_PLAYER].jass.ai_difficulty = WC3_AI_DIFFICULTY_MASTER;
    T_ASSERT(G_BotStart(f.player, G_BotMeleeScript(f.player, "undead.ai"), BOT_MELEE));
    FOR_LOOP(i, 3000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_BotRunFrame();
    }
    T_EQ(ber_builder(BER_HAUNTED), aco);
    site = ber_site(aco);
    T_FEQ(site.x, 2560.0f, 0.001f); T_FEQ(site.y, 512.0f, 0.001f);
    f.player->race = race;
    ber_restore(f);
}

TEST(wc3_bot_expansion_races, night_elf_plants_a_tree_by_an_expansion_and_entangles_it) {
    berFix_t f = ber_install();
    bot_t *bot = level.bots + BER_PLAYER;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    edict_t *home = ber_mine(512, 1112, BER_HOME_GOLD), *mine = ber_mine(BER_EXP_X, 512, BER_EXP_GOLD);
    edict_t *tree, *entangled = NULL, *worker;
    vec2_t site;
    gi.Write = ber_noop_write; gi.unicast = ber_noop_unicast;
    ber_tree(512, 512);
    ber_overlay(BER_ENTANGLED, home);
    FOR_LOOP(i, 3) ber_unit(BER_WISP, 600 + 32.0f * i, 600, BER_PLAYER, &ber_wisp);

    T_EQ(G_BotNextExpansion(f.player), 1);
    T_EQ(G_BotExpansionMine(f.player), mine);
    worker = G_BotExpansionPeon(f.player);
    T_ASSERT(worker && worker->class_id == BER_WISP);
    /* StartExpansion(qty, TREE_LIFE): the tree goes beside the mine, where it can entangle it. */
    T_ASSERT(worker && G_BotSetExpansion(f.player, worker, BER_TREE));
    T_EQ(worker ? worker->orders->build_project : 0, BER_TREE);
    site = worker ? ber_site(worker) : MAKE(vec2_t, 0, 0);
    T_ASSERT(Vector2_distance(&site, &mine->s.origin2) < 64.0f + 64.0f);

    /* The Tree of Life stands: town 1 with a free mine. elf.ai's HarvestGold(T+1, 5) has it entangle the mine. */
    if (worker) ber_forget_order(worker);
    tree = ber_tree(site.x, site.y);
    T_EQ(G_BotTown(f.player, 1), tree); T_EQ(G_BotTownMine(f.player, 1), mine);
    G_BotHarvest(f.player, 1, 2, true);
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == BER_ENTANGLED && ent->s.player == BER_PLAYER &&
                       Vector2_distance(&ent->s.origin2, &mine->s.origin2) < 1.0f) entangled = ent;
    T_NOT_NULL(entangled);
    if (entangled && G_GetConstruction(entangled)) G_CompleteConstruction(entangled);
    T_EQ(G_BotTownMine(f.player, 1), entangled);
    T_EQ(G_BotMinesOwned(f.player), 2); T_EQ(G_BotGoldOwned(f.player), BER_HOME_GOLD + BER_EXP_GOLD);

    /* The Wisps go into the new Entangled Gold Mine. */
    G_BotClearHarvest(f.player);
    G_BotHarvest(f.player, 1, 2, true);
    T_EQ(ARRAY_COUNT(bot->harvesters), 2);
    FOR_EACH_ARRAY(edict_t *, it, bot->harvesters) {
        T_EQ((*it)->class_id, BER_WISP);
        T_EQ((*it)->orders->resource_goal, entangled);
    }
    gi.Write = old_write; gi.unicast = old_unicast;
    ber_restore(f);
}
#endif
