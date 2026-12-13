#ifdef BZ_TESTS
/*
 * t_combat_text.c — each floating combat and resource text rises at its own UI\MiscData.txt "<name>TextVelocity".
 *
 * Measured in retail 1.29.2 (Wine, a 1600x900 window recorded at 30 frames a second): a Blademaster's critical strike
 * text (CriticalStrikeTextVelocity=0,0.04,100) and a JASS text tag at SetTextTagVelocity(t, 0, 0.04) both rose 35
 * pixels a second, a bounty's gold text (BountyTextVelocity=0,0.03,100) 26: the second value is the share of the
 * viewport's height the text crosses in a second. The writer sent Warsmash's 60 pixels a second for every text
 * (issue #591). A Mountain King's Bash (AHbh, 25 bonus damage) showed no text at all though the data has BashText*
 * keys, so a bash sends none.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);

#define CFT_FIELDS 10 // writes; one TE_FLOATING_TEXT message
#define CFT_LIFE 500.0f // hit points; every unit's, above the one hit a test resolves
#define CFT_HIT 100 // damage; the already mitigated amount of that hit
#define CFT_BASH 25 // damage; the fixture's AHbh DataC1, retail's level 1 bonus

/* A Misc table of the test's own: the velocities are no retail value, so a hard-coded rise cannot pass. */
static char const cft_misc[] =
    "[Misc]\nCriticalStrikeTextColor=255,255,0,0\nCriticalStrikeTextVelocity=0.01,0.07,100\n"
    "CriticalStrikeTextLifetime=5\nCriticalStrikeTextFadeStart=2\nGoldTextVelocity=0,0.02,100\n"
    "BashTextColor=255,0,0,255\nBashTextVelocity=0,0.04,100\nBashTextLifetime=5\nBashTextFadeStart=2\n";
/* Retail 1.29.2's own critical strike and miss blocks. */
static char const cft_stock_misc[] =
    "[Misc]\nMissTextColor=255,255,0,0\nMissTextVelocity=0,0.03,100\nMissTextLifetime=3\nMissTextFadeStart=1\n"
    "CriticalStrikeTextColor=255,255,0,0\nCriticalStrikeTextVelocity=0,0.04,100\n"
    "CriticalStrikeTextLifetime=5\nCriticalStrikeTextFadeStart=2\n";
/* Everything but the velocity. */
static char const cft_no_velocity_misc[] =
    "[Misc]\nCriticalStrikeTextColor=255,255,0,0\nCriticalStrikeTextLifetime=5\nCriticalStrikeTextFadeStart=2\n";
/* A certain Bash: DataA1 is the chance, DataC1 the bonus damage. */
static char const cft_slk[] =
    "ID;PWXL;N;E\nB;X6;Y2;D0\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y2;X1;K\"AHbh\"\nC;Y2;X2;K\"AHbh\"\nC;Y2;X3;K1\nC;Y2;X4;K100\nC;Y2;X5;K0\nC;Y2;X6;K25\nE\n";

/* What the game wrote: how many texts and the velocity of the last. */
static struct {
    uint32_t writes, texts;
    float vel[2];
} cft;

static void cft_write(pfWriteType_t type, void const *value) {
    uint32_t const field = cft.writes++ % CFT_FIELDS;
    if (field >= 8 && type == PF_FLOAT) cft.vel[field - 8] = *(float const *)value;
}
static void cft_unicast(edict_t *viewer) { (void)viewer; cft.texts++; }
static int cft_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

/* Players 0 and 1 are connected and at war, with the test's Misc table and a certain Bash, as after a map load. */
typedef struct {
    stbIniCache_t misc;
    slkTestData_t *rows, *old_rows;
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    int (*font)(cstring_t, uint32_t);
    gameClient_t clients[2];
    gameClient_t *entity_client[2];
} cftFix_t;

static bool cft_begin(cftFix_t *fix, cstring_t misc) {
    bool loaded;
    reset_entities(); setup_test_world(); level.time = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
    memset(fix, 0, sizeof(*fix));
    FOR_LOOP(i, 2) {
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        fix->clients[i] = game.clients[i]; fix->entity_client[i] = g_edicts[i].client;
        game.clients[i].ps.number = i; game.clients[i].connected = true; g_edicts[i].client = &game.clients[i];
    }
    fix->misc = game.config.misc;
    game.config.misc = (stbIniCache_t){ 0 };
    loaded = Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    fix->rows = parse_slk_string(cft_slk);
    fix->old_rows = G_SetSLKRows("AbilityData", fix->rows);
    fix->write = gi.Write; fix->unicast = gi.unicast; fix->font = game_test_media.FontIndex;
    gi.Write = cft_write; gi.unicast = cft_unicast; game_test_media.FontIndex = cft_font;
    memset(&cft, 0, sizeof(cft));
    return loaded;
}

static void cft_end(cftFix_t *fix) {
    gi.Write = fix->write; gi.unicast = fix->unicast; game_test_media.FontIndex = fix->font;
    G_SetSLKRows("AbilityData", fix->old_rows); free_slk_rows(fix->rows);
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = fix->misc;
    FOR_LOOP(i, 2) game.clients[i] = fix->clients[i], g_edicts[i].client = fix->entity_client[i];
    G_FowShutdown();
    reset_entities(); setup_test_world();
}

static edict_t *cft_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 64.0f);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = CFT_LIFE;
    ent->unit_state->armor_value = 0;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f);
    ent->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    memset(ent->unit_state->ranks, 0, sizeof(ent->unit_state->ranks));
    return ent;
}

/* The critical strike text carries the table's own velocity, both components, to each of the two players. */
TEST(wc3_combat_text, critical_strike_rises_at_its_own_velocity) {
    cftFix_t fix;
    T_ASSERT(cft_begin(&fix, cft_misc));
    G_CombatFloatingText(cft_unit(1, 192.0f), "CriticalStrike", "123!");
    T_EQ(cft.texts, 2);
    T_FEQ(cft.vel[0], 0.01f, 0.0001f);
    T_FEQ(cft.vel[1], 0.07f, 0.0001f);
    cft_end(&fix);
}

/* Retail's own blocks: the critical strike text rises faster than the miss text, as measured. */
TEST(wc3_combat_text, stock_critical_strike_rises_faster_than_miss) {
    cftFix_t fix;
    edict_t *unit;
    T_ASSERT(cft_begin(&fix, cft_stock_misc));
    unit = cft_unit(1, 192.0f);
    G_CombatFloatingText(unit, "CriticalStrike", "123!");
    T_FEQ(cft.vel[1], 0.04f, 0.0001f);
    G_AttackMissEvent(unit);
    T_EQ(cft.texts, 4);
    T_FEQ(cft.vel[0], 0.0f, 0.0001f);
    T_FEQ(cft.vel[1], 0.03f, 0.0001f);
    cft_end(&fix);
}

/* A data set without the velocity shows no combat text, as one without the color does: no stock rise stands in. */
TEST(wc3_combat_text, a_text_without_its_velocity_shows_nothing) {
    cftFix_t fix;
    T_ASSERT(cft_begin(&fix, cft_no_velocity_misc));
    G_CombatFloatingText(cft_unit(1, 192.0f), "CriticalStrike", "123!");
    T_EQ(cft.texts, 0);
    T_EQ(cft.writes, 0);
    cft_end(&fix);
}

/* The gold text reads GoldTextVelocity; without it, the stock 0.03 its other fallbacks already stand for. */
TEST(wc3_combat_text, gold_text_rises_at_gold_velocity) {
    cftFix_t fix;
    T_ASSERT(cft_begin(&fix, cft_misc));
    G_ResourceGainEvent(cft_unit(0, 192.0f), 0, PLAYERSTATE_RESOURCE_GOLD, 10);
    T_EQ(cft.texts, 1);
    T_FEQ(cft.vel[1], 0.02f, 0.0001f);
    cft_end(&fix);
    T_ASSERT(cft_begin(&fix, cft_stock_misc));
    G_ResourceGainEvent(cft_unit(0, 192.0f), 0, PLAYERSTATE_RESOURCE_GOLD, 10);
    T_EQ(cft.texts, 1);
    T_FEQ(cft.vel[1], 0.03f, 0.0001f);
    cft_end(&fix);
}

/* A bash lands its bonus damage and shows no text, as in retail, whatever the BashText* keys say. */
TEST(wc3_combat_text, bash_shows_no_text) {
    cftFix_t fix;
    edict_t *attacker, *target;
    T_ASSERT(cft_begin(&fix, cft_misc));
    attacker = cft_unit(1, 192.0f);
    target = cft_unit(0, 256.0f);
    attacker->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','b','h'), .level = 1);
    S_ResolveAttackHit(attacker, target, CFT_HIT);
    T_FEQ(CFT_LIFE - target->health.value, (float)(CFT_HIT + CFT_BASH), 0.001f);
    T_EQ(cft.texts, 0);
    cft_end(&fix);
}

#endif
