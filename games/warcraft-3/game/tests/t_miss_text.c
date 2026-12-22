#ifdef BZ_TESTS
/*
 * t_miss_text.c — a missed attack shows retail's floating "miss" over the attacker.
 *
 * Retail 1.29.2's UI\MiscData.txt has "missile 'miss' text tag data" (MissTextColor=255,255,0,0 as alpha, red, green,
 * blue; MissTextLifetime=3; MissTextFadeStart=1) and UI\FrameDef\GlobalStrings.fdf has the word (MISS "miss"). The hit
 * resolver had five ways to miss and showed none of them. Covered, through the real resolver with the network writes
 * captured: Evasion, Drunken Brawler, Drunken Haze, Curse and the high-ground miss each send one TE_FLOATING_TEXT at
 * the attacker to every connected player who sees it, with the table's word, color, lifetime and fade (a Misc table
 * and a string of the test's own, then the stock values); an artillery shell that lands at the miss factor shows it
 * too; a landed hit, a data set without the keys and a player who cannot see the attacker get nothing.
 */
#include "test.h"
#include "../skills/s_skills.h"
#include "games/warcraft-3/common/terrain.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);

#define MT(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define MT_LIFE 500.0f // hit points; every unit's, above the 100 damage of the one hit a test resolves
#define MT_HIT 100 // damage; the roll of that hit, landing whole on a Large unit at armor 0
#define MT_DEF_LARGE 2u // WC3 defType index for Large; Normal and Pierce deal 1.0 to it, so a hit lands as rolled
#define MT_EDGE 4 // tiles; the map's first raised column, so x from 512 on is high ground
#define MT_LOW 192.0f // world x; a place on the low ground (tile 1)
#define MT_HIGH 832.0f // world x; a place on the high ground (tile 6)
#define MT_FONT 23 // font index; what the captured FontIndex answers
#define MT_FIELDS 10 // writes; one TE_FLOATING_TEXT message
#define MT_WORD "fixture whiff" /* the test's own MISS string, deliberately not retail's */

/* A Misc table of the test's own: no value is retail's, and every miss is certain. */
static char const mt_misc[] =
    "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"
    "MissTextColor=200,10,20,30\nMissTextVelocity=0,0.03,100\nMissTextLifetime=4\nMissTextFadeStart=2.5\n";
/* Retail 1.29.2's own block of UI\MiscData.txt. */
static char const mt_stock_misc[] =
    "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"
    "MissTextColor=255,255,0,0\nMissTextVelocity=0,0.03,100\nMissTextLifetime=3\nMissTextFadeStart=1\n";

/* Every ability a test needs at a certain miss: Evasion and Curse in DataA, Drunken Haze in DataB, Drunken Brawler
 * in DataD. AOcr is the zero row a landed hit resolves against. */
static char const mt_slk[] =
    "ID;PWXL;N;E\nB;X8;Y5;D0\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AEev\"\nC;Y2;X2;K\"AEev\"\nC;Y2;X3;K1\nC;Y2;X4;K1\n"
    "C;Y3;X1;K\"ANdb\"\nC;Y3;X2;K\"ANdb\"\nC;Y3;X3;K1\nC;Y3;X4;K0\nC;Y3;X7;K1\n"
    "C;Y4;X1;K\"ANdh\"\nC;Y4;X2;K\"ANdh\"\nC;Y4;X3;K1\nC;Y4;X5;K1\nC;Y4;X6;K0\nC;Y4;X8;K\"BNdh\"\n"
    "C;Y5;X1;K\"Acrs\"\nC;Y5;X2;K\"Acrs\"\nC;Y5;X3;K1\nC;Y5;X4;K1\nC;Y5;X8;K\"Bcrs\"\nE\n";

/* What the game wrote: the fields of the last message and who each message went to. */
static struct {
    uint32_t writes, texts;
    int32_t svc, tent, color, font, lifetime, fade;
    vec3_t origin;
    float velocity_x, velocity_y;
    char word[64];
    edict_t *viewers[MAX_CLIENTS];
} mt;

static void mt_write(pfWriteType_t type, void const *value) {
    uint32_t const field = mt.writes++ % MT_FIELDS;
    int32_t const number = type == PF_BYTE || type == PF_SHORT || type == PF_LONG ? *(int32_t const *)value : 0;
    switch (field) {
        case 0: mt.svc = number; break;
        case 1: mt.tent = number; break;
        case 2: if (type == PF_POSITION) mt.origin = *(vec3_t const *)value; break;
        case 3: if (type == PF_STRING) strlcpy(mt.word, value, sizeof(mt.word)); break;
        case 4: mt.color = number; break;
        case 5: mt.font = number; break;
        case 6: mt.lifetime = number; break;
        case 7: mt.fade = number; break;
        case 8: if (type == PF_FLOAT) mt.velocity_x = *(float const *)value; break;
        default: if (type == PF_FLOAT) mt.velocity_y = *(float const *)value; break;
    }
}

static void mt_unicast(edict_t *viewer) {
    if (mt.texts < MAX_CLIENTS) mt.viewers[mt.texts] = viewer;
    mt.texts++;
}

static int mt_font(cstring_t name, uint32_t size) {
    (void)name; (void)size;
    return MT_FONT;
}

/* Players 0 and 1 are connected and at war: player 0 owns the target, player 1 the attacker. The east half of the
 * map is two cliff levels up. The Misc table stays in place for the whole test, as after a map load. */
typedef struct {
    stbIniCache_t misc;
    float chance, factor;
    slkTestData_t *rows, *old_rows;
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    int (*font)(cstring_t, uint32_t);
    struct { uint32_t number; bool connected; gameClient_t *entity_client; } players[2];
} mtFix_t;

static bool mt_begin(mtFix_t *fix, cstring_t misc) {
    static char strings[] = "StringList {\n    MISS \"" MT_WORD "\",\n}\n";
    char fdf[sizeof(strings)];
    war3mapVertex_t *vertices;
    bool loaded;

    reset_entities(); setup_test_world(); level.time = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
    memset(fix, 0, sizeof(*fix));
    FOR_LOOP(i, 2) {
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        fix->players[i].number = game.clients[i].ps.number;
        fix->players[i].connected = game.clients[i].connected;
        fix->players[i].entity_client = g_edicts[i].client;
        game.clients[i].ps.number = i;
        game.clients[i].connected = true;
        g_edicts[i].client = &game.clients[i];
    }
    vertices = (war3mapVertex_t *)world.map->vertices;
    FOR_LOOP(i, world.map->width * world.map->height)
        vertices[i].level = i % world.map->width >= MT_EDGE ? 2 : 0;
    fix->misc = game.config.misc;
    fix->chance = game.constants.missChance;
    fix->factor = game.constants.missFactor;
    game.config.misc = (stbIniCache_t){ 0 };
    loaded = Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    G_InitMissConstants();
    memcpy(fdf, strings, sizeof(fdf)); /* the parser writes into its buffer */
    loaded = UI_ParseFDF_Buffer("t_miss_text.fdf", fdf) && loaded;
    fix->rows = parse_slk_string(mt_slk);
    fix->old_rows = G_SetSLKRows("AbilityData", fix->rows);
    fix->write = gi.Write; fix->unicast = gi.unicast; fix->font = game_test_media.FontIndex;
    gi.Write = mt_write; gi.unicast = mt_unicast; game_test_media.FontIndex = mt_font;
    memset(&mt, 0, sizeof(mt));
    return loaded;
}

static void mt_end(mtFix_t *fix) {
    gi.Write = fix->write; gi.unicast = fix->unicast; game_test_media.FontIndex = fix->font;
    G_SetSLKRows("AbilityData", fix->old_rows); free_slk_rows(fix->rows);
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = fix->misc;
    game.constants.missChance = fix->chance;
    game.constants.missFactor = fix->factor;
    FOR_LOOP(i, 2) {
        game.clients[i].ps.number = fix->players[i].number;
        game.clients[i].connected = fix->players[i].connected;
        g_edicts[i].client = fix->players[i].entity_client;
    }
    G_FowShutdown();
    reset_entities(); setup_test_world();
}

/* A ground unit of `player` at world x with a Footman's sword, so the ground never matters unless a test arms it. */
static edict_t *mt_unit(uint32_t class_id, uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(class_id, x, 64.0f);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = MT_LIFE;
    ent->unit_state->armor_value = 0, ent->unit_state->defense_type = MT_DEF_LARGE;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f);
    ent->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    memset(ent->unit_state->ranks, 0, sizeof(ent->unit_state->ranks));
    return ent;
}

/* One hit of `attacker` on `target`, counted from a clean capture: the life it took. */
static float mt_hit(edict_t *attacker, edict_t *target) {
    memset(&mt, 0, sizeof(mt));
    target->health.value = target->health.max_value = MT_LIFE;
    S_ResolveAttackHit(attacker, target, MT_HIT);
    return MT_LIFE - target->health.value;
}

/* The one text of a miss: a whole message to each of the two players, on the attacker's place (input-gain-place.j's
 * s7, #2139: it used to hang ten units above it), in the test table's style. */
static bool mt_shows_miss_at(edict_t const *attacker) {
    return mt.texts == 2 && mt.writes == 2 * MT_FIELDS &&
           mt.viewers[0] == &g_edicts[0] && mt.viewers[1] == &g_edicts[1] &&
           mt.svc == svc_temp_entity && mt.tent == TE_FLOATING_TEXT &&
           fabsf(mt.origin.x - attacker->s.origin.x) < 0.001f && fabsf(mt.origin.y - attacker->s.origin.y) < 0.001f &&
           fabsf(mt.origin.z - attacker->s.origin.z) < 0.001f && !strcmp(mt.word, MT_WORD) &&
           (uint32_t)mt.color == 0xc81e140au && mt.font == MT_FONT && mt.lifetime == 4000 && mt.fade == 2500;
}

/* A hit that lands is silent: the baseline every other test here departs from. */
TEST(wc3_miss_text, a_landed_hit_shows_nothing) {
    mtFix_t fix;
    edict_t *attacker, *target;

    T_ASSERT(mt_begin(&fix, mt_misc));
    attacker = mt_unit(MT('h','f','o','o'), 1, MT_LOW);
    target = mt_unit(MT('h','f','o','o'), 0, MT_LOW + 64.0f);
    T_FEQ(mt_hit(attacker, target), (float)MT_HIT, 0.001f);
    T_EQ(mt.texts, 0);
    T_EQ(mt.writes, 0);
    mt_end(&fix);
}

/* The target's Evasion: the Demon Hunter dodges and the Footman who swung shows the word. */
TEST(wc3_miss_text, evasion_shows_miss_over_the_attacker) {
    mtFix_t fix;
    edict_t *attacker, *target;

    T_ASSERT(mt_begin(&fix, mt_misc));
    attacker = mt_unit(MT('h','f','o','o'), 1, MT_LOW);
    target = mt_unit(MT('h','f','o','o'), 0, MT_LOW + 64.0f);
    target->unit_state->ranks[0] = MAKE(heroability_t, .code = MT('A','E','e','v'), .level = 1);
    T_FEQ(mt_hit(attacker, target), 0.0f, 0.001f);
    T_ASSERT(mt_shows_miss_at(attacker));
    T_FEQ(mt.origin.x, MT_LOW, 0.001f); /* the attacker's place, not the target's 64 units east */
    mt_end(&fix);
}

/* The target's Drunken Brawler shares Evasion's roll. */
TEST(wc3_miss_text, drunken_brawler_shows_miss_over_the_attacker) {
    mtFix_t fix;
    edict_t *attacker, *target;

    T_ASSERT(mt_begin(&fix, mt_misc));
    attacker = mt_unit(MT('h','f','o','o'), 1, MT_LOW);
    target = mt_unit(MT('h','f','o','o'), 0, MT_LOW + 64.0f);
    target->unit_state->ranks[0] = MAKE(heroability_t, .code = MT('A','N','d','b'), .level = 1);
    T_FEQ(mt_hit(attacker, target), 0.0f, 0.001f);
    T_ASSERT(mt_shows_miss_at(attacker));
    mt_end(&fix);
}

/* Drunken Haze on the attacker. */
TEST(wc3_miss_text, drunken_haze_shows_miss_over_the_attacker) {
    mtFix_t fix;
    edict_t *attacker, *target;

    T_ASSERT(mt_begin(&fix, mt_misc));
    attacker = mt_unit(MT('h','f','o','o'), 1, MT_LOW);
    target = mt_unit(MT('h','f','o','o'), 0, MT_LOW + 64.0f);
    T_NOT_NULL(S_SpellApplyTimedTargetStatus(attacker, MT('A','N','d','h'), 1, "BNdh", 5.0f));
    T_FEQ(mt_hit(attacker, target), 0.0f, 0.001f);
    T_ASSERT(mt_shows_miss_at(attacker));
    mt_end(&fix);
}

/* Curse on the attacker. */
TEST(wc3_miss_text, curse_shows_miss_over_the_attacker) {
    mtFix_t fix;
    edict_t *attacker, *target;

    T_ASSERT(mt_begin(&fix, mt_misc));
    attacker = mt_unit(MT('h','f','o','o'), 1, MT_LOW);
    target = mt_unit(MT('h','f','o','o'), 0, MT_LOW + 64.0f);
    T_NOT_NULL(S_SpellApplyTimedTargetStatus(attacker, MT('A','c','r','s'), 1, "Bcrs", 5.0f));
    T_FEQ(S_CurseMissChance(attacker), 1.0f, 0.001f);
    T_FEQ(mt_hit(attacker, target), 0.0f, 0.001f);
    T_ASSERT(mt_shows_miss_at(attacker));
    mt_end(&fix);
}

/* An Archer shooting up the cliff misses and shows it; the same Archer on level ground hits and shows nothing. */
TEST(wc3_miss_text, the_high_ground_miss_shows_miss_over_the_attacker) {
    mtFix_t fix;
    edict_t *attacker;

    T_ASSERT(mt_begin(&fix, mt_misc));
    attacker = mt_unit(MT('e','a','r','c'), 1, MT_LOW);
    attacker->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_PIERCE, .weapon = WPN_MISSILE, .range = 500.0f);
    T_FEQ(mt_hit(attacker, mt_unit(MT('h','f','o','o'), 0, MT_HIGH)), 0.0f, 0.001f);
    T_ASSERT(mt_shows_miss_at(attacker));
    T_FEQ(mt_hit(attacker, mt_unit(MT('h','f','o','o'), 0, MT_LOW + 128.0f)), (float)MT_HIT, 0.001f);
    T_EQ(mt.texts, 0);
    mt_end(&fix);
}

/* A Mortar Team's shell that misses uphill lands at the factor and still says so. */
TEST(wc3_miss_text, an_area_weapon_that_lands_at_the_factor_shows_miss) {
    mtFix_t fix;
    edict_t *mortar, *target;

    T_ASSERT(mt_begin(&fix, mt_misc));
    mortar = mt_unit(MT('h','m','t','m'), 1, MT_LOW);
    mortar->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_CHAOS, .weapon = WPN_ARTILLERY, .range = 1150.0f,
                                       .targetsAllowed = WC3_TARGET_FLAG_GROUND, .areaFull = 25.0f);
    target = mt_unit(MT('h','f','o','o'), 0, MT_HIGH);
    target->unit_state->defense_type = 7; /* "none", which Chaos damage reaches unscaled */
    memset(&mt, 0, sizeof(mt));
    S_ResolveArtilleryHit(mortar, target, MT_HIT);
    T_FEQ(target->health.value, MT_LIFE - MT_HIT * 0.5f, 0.001f);
    T_ASSERT(mt_shows_miss_at(mortar));
    mt_end(&fix);
}

/* Retail's own block: opaque red, three seconds, fading after the first, rising MissTextVelocity's 0.03 of the
 * viewport's height a second. */
TEST(wc3_miss_text, the_stock_values_are_red_for_three_seconds) {
    mtFix_t fix;
    edict_t *attacker, *target;

    T_ASSERT(mt_begin(&fix, mt_stock_misc));
    attacker = mt_unit(MT('h','f','o','o'), 1, MT_LOW);
    target = mt_unit(MT('h','f','o','o'), 0, MT_LOW + 64.0f);
    target->unit_state->ranks[0] = MAKE(heroability_t, .code = MT('A','E','e','v'), .level = 1);
    T_FEQ(mt_hit(attacker, target), 0.0f, 0.001f);
    T_EQ(mt.texts, 2);
    T_EQ((uint32_t)mt.color, 0xff0000ffu);
    T_EQ(mt.lifetime, 3000);
    T_EQ(mt.fade, 1000);
    T_STREQ(mt.word, MT_WORD);
    T_FEQ(mt.velocity_x, 0.0f, 0.001f);
    T_FEQ(mt.velocity_y, 0.03f, 0.0001f);
    mt_end(&fix);
}

/* A data set without the text keys still misses, silently: no stock color or lifetime stands in. */
TEST(wc3_miss_text, absent_keys_show_nothing) {
    mtFix_t fix;
    edict_t *attacker, *target;

    T_ASSERT(mt_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\nMissTextColor=255,255,0,0\n"));
    attacker = mt_unit(MT('h','f','o','o'), 1, MT_LOW);
    target = mt_unit(MT('h','f','o','o'), 0, MT_LOW + 64.0f);
    target->unit_state->ranks[0] = MAKE(heroability_t, .code = MT('A','E','e','v'), .level = 1);
    T_FEQ(mt_hit(attacker, target), 0.0f, 0.001f);
    T_EQ(mt.texts, 0);
    T_EQ(mt.writes, 0);
    mt_end(&fix);
}

/* Only a player who sees the attacker sees its miss: with the fog up, player 0's lone Footman stands far from
 * the fight, so the text goes to player 1 alone; a disconnected player gets none either. */
TEST(wc3_miss_text, only_players_who_see_the_attacker_get_it) {
    mtFix_t fix;
    edict_t *attacker, *target;

    T_ASSERT(mt_begin(&fix, mt_misc));
    attacker = mt_unit(MT('h','f','o','o'), 1, MT_LOW);
    target = mt_unit(MT('h','f','o','o'), 1, MT_LOW + 64.0f); /* player 1's own, so player 0 has no eyes here */
    target->unit_state->ranks[0] = MAKE(heroability_t, .code = MT('A','E','e','v'), .level = 1);
    G_FowInit(); G_FowConnectPlayer(0); G_FowConnectPlayer(1); G_FowUpdate();
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, attacker));
    T_ASSERT(G_FowPlayerCanSeeEntity(1, attacker));
    T_FEQ(mt_hit(attacker, target), 0.0f, 0.001f);
    T_EQ(mt.texts, 1);
    T_EQ(mt.writes, MT_FIELDS);
    T_ASSERT(mt.viewers[0] == &g_edicts[1]);

    game.clients[1].connected = false;
    T_FEQ(mt_hit(attacker, target), 0.0f, 0.001f);
    T_EQ(mt.texts, 0);
    T_EQ(mt.writes, 0);
    mt_end(&fix);
}
#endif
