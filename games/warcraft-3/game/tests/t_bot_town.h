#ifndef T_BOT_TOWN_H
#define T_BOT_TOWN_H
#ifdef BZ_TESTS

/* The Human town fixture of t_bot_human_keep.c, which t_bot_expansion_site.c shares: 1.29.2's tables cut to what an
 * expansion reads, the Town Hall's 16 by 16 footprint, and a 4096-unit map with a tree line between the main base and
 * the expansion. */
#include "t_utils.h"
#include "../ai/bot_enemy.h"
#include "shared/test.h"

void unit_stand(edict_t *self);

enum {
    BHK_HALL = MAKEFOURCC('h','t','o','w'),
    BHK_PEASANT = MAKEFOURCC('h','p','e','a'),
    BHK_MINE = MAKEFOURCC('n','g','o','l'),
    BHK_PLAYER = 2, // the computer player's slot, as in t_bot.c
    BHK_CELLS = 128, // pathmap cells per side; 4096 world units
    BHK_CELL = 32, // world units per pathmap cell
    BHK_ORIGIN = -512, // world x and y of pathmap cell 0
    BHK_WALL_X = 1536, // world x of the tree line between the main base and the expansion
    BHK_WALL_TOP = 2560, // world y where the tree line ends: the way round is above it
    BHK_HOME_GOLD = 1500, // gold left in the main base's mine: under human.ai's c_gold_owned < 2000
    BHK_EXP_GOLD = 12500, // gold of the expansion's mine, a stock Gold Mine's
    BHK_SITE_REACH = 1024, // world units; the bot's build search around a mine (32 rings of 32)
};

/* 1.29.2's tables cut to what expansion reads: the Town Hall's class and cost, the Peasant's Builds and gathering. */
static const char bhk_balance_slk[] =
    "ID;PWXL;N;E\nB;X7;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"type\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K1500\nC;X5;K180\nC;X6;K1\nC;X7;K\"TownHall\"\n"
    "C;X1;Y3;K\"ngol\"\nC;X4;K2000\nC;X6;K1\n"
    "C;X1;Y4;K\"hpea\"\nC;X2;K75\nC;X4;K220\nE\n";
static const char bhk_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"ngol\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
static const char bhk_profile_slk[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Builds\"\n"
    "C;X1;Y2;K\"htow\"\n"
    "C;X1;Y3;K\"hpea\"\nC;X2;K\"htow\"\nE\n";
/* Ahar's stock data: 10 gold a trip (DataC), so the Peasant gathers gold. */
static const char bhk_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\n"
    "C;Y3;X1;K\"Ahar\"\nC;Y3;X2;K\"Ahar\"\nC;Y3;X3;K116\nC;Y3;X4;K1\nC;Y3;X5;K10\nC;Y3;X6;K10\nE\n";

/* The Town Hall takes gold back (Argl), so the search keeps it WC3_GOLD_MINE_MIN_DISTANCE from the mine. */
static const char bhk_unit_abilities_slk[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K\"Argl\"\nE\n";

/* The Town Hall's 16 by 16 cell footprint (HumanUnitFunc's pathTex PathTextures\\16x16SimpleSolid.tga), so a site where
 * it does not fit is refused as in a game; the texture is served by bhk_access. */
static const char bhk_unit_data_slk[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"unitID\"\nC;X2;K\"pathTex\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K\"bhk-townhall.tga\"\nE\n";

#pragma pack(push, 1)
/* An uncompressed 8-bit greyscale TGA header (image type 3), what LoadTGA reads for a pathing texture. */
typedef struct {
    uint8_t id_length, colormap_type, image_type;
    uint16_t colormap_index, colormap_length;
    uint8_t colormap_size;
    uint16_t x_origin, y_origin, width, height;
    uint8_t pixel_size, attributes;
} bhkTga_t;
#pragma pack(pop)

static UnitAbilities_t const bhk_gold_mine = { .abilList = "Agld" };
static UnitAbilities_t const bhk_peasant = { .abilList = "Ahar" };
static UnitAbilities_t const bhk_town_hall = { .abilList = "Argl" };

/* The swapped-in tables of one test, the ones they replaced, and the asset reader it replaced. */
typedef struct {
    slkTestData_t *rows[6], *old[6];
    player_t *player;
    __typeof__(gi.AccessAsset) old_access;
} bhkFix_t;

/* Serves the Town Hall's footprint, every cell solid. */
static inline bool bhk_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    bhkTga_t const header = { .image_type = 3, .width = 16, .height = 16, .pixel_size = 8 };
    uint8_t *data;
    if (mode != GAME_ASSET_READ || !io || !path || strcmp(path, "bhk-townhall.tga") ||
        !(data = malloc(sizeof(header) + 16 * 16))) return false;
    memcpy(data, &header, sizeof(header));
    memset(data + sizeof(header), 0xff, 16 * 16);
    io->bytes = data;
    io->size = (uint32_t)(sizeof(header) + 16 * 16);
    return true;
}

/* A pathmap with a tree line at BHK_WALL_X from the map's bottom to BHK_WALL_TOP, and walkable ground elsewhere. */
static inline bhkFix_t bhk_install(void) {
    static uint8_t pathmap[BHK_CELLS * BHK_CELLS];
    bhkFix_t f = { .rows = { parse_slk_string(bhk_balance_slk), parse_slk_string(bhk_ui_slk),
        parse_slk_string(bhk_ability_slk), parse_slk_string(bhk_profile_slk), parse_slk_string(bhk_unit_abilities_slk),
        parse_slk_string(bhk_unit_data_slk) }, .old_access = gi.AccessAsset };
    gameClient_t *client = &game.clients[BHK_PLAYER];
    memset(pathmap, 0, sizeof(pathmap));
    for (int32_t y = 0; y < (BHK_WALL_TOP - BHK_ORIGIN) / BHK_CELL; y++)
        FOR_LOOP(x, 2) pathmap[(BHK_WALL_X - BHK_ORIGIN) / BHK_CELL + x + y * BHK_CELLS] = CM_PATHING_UNWALKABLE;
    reset_entities();
    setup_test_world();
    setup_test_pathmap(BHK_CELLS, BHK_CELLS, pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {BHK_ORIGIN, BHK_ORIGIN},
        .max = {BHK_ORIGIN + BHK_CELLS * BHK_CELL, BHK_ORIGIN + BHK_CELLS * BHK_CELL}));
    f.old[0] = G_SetSLKRows("UnitBalance", f.rows[0]);
    f.old[1] = G_SetSLKRows("UnitUI", f.rows[1]);
    f.old[2] = G_SetSLKRows("AbilityData", f.rows[2]);
    f.old[3] = G_SetProfileRows(f.rows[3]);
    f.old[4] = G_SetSLKRows("UnitAbilities", f.rows[4]);
    f.old[5] = G_SetSLKRows("UnitData", f.rows[5]);
    gi.AccessAsset = bhk_access;
    client->ps.number = BHK_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 7000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 2900;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 54;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 49;
    f.player = &client->ps;
    return f;
}

static inline void bhk_restore(bhkFix_t f) {
    G_BotStop(BHK_PLAYER);
    reset_entities();
    gi.AccessAsset = f.old_access;
    G_SetSLKRows("UnitData", f.old[5]);
    G_SetSLKRows("UnitAbilities", f.old[4]);
    G_SetProfileRows(f.old[3]);
    G_SetSLKRows("AbilityData", f.old[2]);
    G_SetSLKRows("UnitUI", f.old[1]);
    G_SetSLKRows("UnitBalance", f.old[0]);
    FOR_LOOP(i, 6) free_slk_rows(f.rows[i]);
}

static inline edict_t *bhk_unit(uint32_t class_id, float x, float y, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player; unit->data.UnitAbilities = abilities;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand; unit->targtype = TARG_GROUND;
    unit->collision = 16.0f; unit->unitinfo.MoveSpeed = 190.0f; unit->svflags |= SVF_MONSTER;
    return unit;
}

static inline edict_t *bhk_mine(float x, float y, int32_t gold) {
    edict_t *mine = bhk_unit(BHK_MINE, x, y, PLAYER_NEUTRAL_PASSIVE, &bhk_gold_mine);
    mine->resources = gold;
    T_ASSERT(S_UnitAbilityEvent(mine, A_UNIT_INIT));
    return mine;
}

/* The main base west of the tree line, the expansion east of it; the way round is past the line's top end. */
static inline edict_t *bhk_base(bhkFix_t f, edict_t **mine) {
    edict_t *hall = bhk_unit(BHK_HALL, 512, 512, BHK_PLAYER, &bhk_town_hall), *worker;
    hall->s.flags |= EF_BUILDING; hall->aiflags |= AI_IMMOBILE; hall->runtime.flags |= UNIT_BALANCE_BUILDING;
    bhk_mine(512, 1112, BHK_HOME_GOLD);
    *mine = bhk_mine(2560, 512, BHK_EXP_GOLD);
    T_ASSERT(S_UnitTypeReturnsGold(BHK_HALL));
    worker = bhk_unit(BHK_PEASANT, 640, 512, BHK_PLAYER, &bhk_peasant);
    T_EQ(G_BotNextExpansion(f.player), 1); /* the main base's mine is site 0 */
    T_EQ(G_BotExpansionMine(f.player), *mine);
    T_NULL(G_BotExpansionFoe(f.player));
    T_EQ(G_BotExpansionPeon(f.player), worker);
    T_ASSERT(!CM_LineIsWalkableForRadius(&worker->s.origin2, &(*mine)->s.origin2, worker->collision));
    return worker;
}

#endif
#endif
