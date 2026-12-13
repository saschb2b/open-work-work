#ifdef BZ_TESTS
/*
 * t_handicap_bonuses.c — what a player's handicap scales, as 1.29.2 measures it (tools/parity/probes/handicap.j,
 * docs/games/warcraft-3/game-difficulty.md, "Player handicap").
 *
 * The handicap takes its share of a unit type's own hit points, of a Hero's strength over its base and of each
 * upgrade's hit points, each rounded to whole hit points when it applies; items and abilities add whole. A later
 * SetPlayerHandicap moves only the type's share and keeps what upgrades gave. Each figure below is retail's.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* A Knight's 835 (on a hfoo), an Arcane Vault's 485 (on a htow) and a Paladin (HP 100, STR 22) as 1.29.2's
 * UnitBalance has them, on unit types the fixture's UnitData knows. */
static char const hb_balance[] =
    "ID;PWXL;N;E\nB;X9;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"realHP\"\nC;X4;K\"STR\"\nC;X5;K\"AGI\"\nC;X6;K\"INT\"\n"
    "C;X7;K\"STRplus\"\nC;X8;K\"Primary\"\nC;X9;K\"upgrades\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K835\nC;X3;K835\nC;X9;K\"Rhan\"\n"
    "C;X1;Y3;K\"htow\"\nC;X2;K485\nC;X3;K485\nC;X9;K\"Rhac\"\n"
    "C;X1;Y4;K\"Hpal\"\nC;X2;K100\nC;X3;K650\nC;X4;K22\nC;X5;K13\nC;X6;K17\nC;X7;K2.7\nC;X8;K\"STR\"\n"
    "E\n";

/* Animal War Training (+150, rhpx) and Imbued Masonry (+10% of the type's own, rhpo) as 1.29.2's UpgradeData. */
static char const hb_upgrades[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"effect1\"\nC;X4;K\"base1\"\nC;X5;K\"mod1\"\nC;X6;K\"used\"\n"
    "C;X1;Y2;K\"Rhan\"\nC;X2;K1\nC;X3;K\"rhpx\"\nC;X4;K150\nC;X6;K1\n"
    "C;X1;Y3;K\"Rhac\"\nC;X2;K3\nC;X3;K\"rhpo\"\nC;X4;K0.1\nC;X5;K0.1\nC;X6;K1\n"
    "E\n";

static slkTestData_t *hb_rows[2], *hb_old[2];
static bool hb_loaded;
static float hb_per_str;

/* Player 0 at `handicap` with no research, the rows above, and 25 hit points per strength (Misc's
 * StrHitPointBonus). */
static void hb_setup(float handicap) {
    hb_rows[0] = parse_slk_string(hb_balance), hb_rows[1] = parse_slk_string(hb_upgrades);
    hb_old[0] = G_SetSLKRows("UnitBalance", hb_rows[0]), hb_old[1] = G_SetSLKRows("UpgradeData", hb_rows[1]);
    reset_entities();
    setup_test_world();
    hb_loaded = game.constants.combatConstantsLoaded, hb_per_str = game.constants.strHitPointBonus;
    game.constants.combatConstantsLoaded = true;
    game.constants.strHitPointBonus = 25.0f;
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    game.clients[0].jass.handicap = handicap;
}

static void hb_teardown(void) {
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    game.clients[0].jass.handicap = 1.0f;
    game.constants.combatConstantsLoaded = hb_loaded, game.constants.strHitPointBonus = hb_per_str;
    G_SetSLKRows("UnitBalance", hb_old[0]), G_SetSLKRows("UpgradeData", hb_old[1]);
    free_slk_rows(hb_rows[0]), free_slk_rows(hb_rows[1]);
}

static edict_t *hb_spawn(uint32_t class_id) {
    edict_t *unit = alloc_test_unit(class_id, 0, 0);
    unit->s.player = 0;
    SP_SpawnUnit(unit);
    return unit;
}

/* At 75% a Knight's 626.25 is 626 and a Paladin's 487.5 is 488: the type's share is rounded, to the nearest. */
TEST(wc3_handicap_bonuses, the_type_share_rounds_to_whole_hit_points) {
    hb_setup(0.75f);
    T_EQ(hb_spawn(MAKEFOURCC('h','f','o','o'))->health.max_value, 626.0f);
    T_EQ(hb_spawn(MAKEFOURCC('h','t','o','w'))->health.max_value, 364.0f);
    T_EQ(hb_spawn(MAKEFOURCC('H','p','a','l'))->health.max_value, 488.0f);
    game.clients[0].jass.handicap = 0.5f;
    T_EQ(hb_spawn(MAKEFOURCC('h','f','o','o'))->health.max_value, 418.0f);
    T_EQ(hb_spawn(MAKEFOURCC('h','t','o','w'))->health.max_value, 243.0f);
    hb_teardown();
}

/* An upgrade's hit points take the handicap too: Animal War Training gives a Knight 75 at 50% and 113 at 75%, Imbued
 * Masonry an Arcane Vault 24 (of 48.5 * 0.5) and 36. */
TEST(wc3_handicap_bonuses, an_upgrade_share_takes_the_handicap) {
    hb_setup(0.5f);
    edict_t *knight = hb_spawn(MAKEFOURCC('h','f','o','o')), *vault = hb_spawn(MAKEFOURCC('h','t','o','w'));
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','h','a','n'), 1);
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','h','a','c'), 1);
    T_EQ(knight->health.max_value, 493.0f);
    T_EQ(vault->health.max_value, 267.0f);
    game.clients[0].jass.handicap = 0.75f;
    T_EQ(hb_spawn(MAKEFOURCC('h','f','o','o'))->health.max_value, 739.0f); /* a later unit takes it when it enters */
    T_EQ(hb_spawn(MAKEFOURCC('h','t','o','w'))->health.max_value, 400.0f);
    game.clients[0].jass.handicap = 1.0f;
    T_EQ(hb_spawn(MAKEFOURCC('h','t','o','w'))->health.max_value, 534.0f); /* 485 + 48.5, rounded */
    hb_teardown();
}

/* A Hero's strength over its base is a share of its own: ten more strength at 75% give the Paladin 188 (of 187.5)
 * on its 488, where the whole 900 * 0.75 would be 675. An item's hit points stay whole. */
TEST(wc3_handicap_bonuses, a_heroes_strength_share_rounds_on_its_own) {
    hb_setup(0.75f);
    edict_t *paladin = hb_spawn(MAKEFOURCC('H','p','a','l'));
    G_HeroSetBaseAttribute(paladin, 0, 32, true);
    T_EQ(paladin->health.max_value, 676.0f);
    paladin->unit_state->temporary_health_bonus += 150.0f; /* a Periapt of Vitality */
    G_RecomputeHeroStats(paladin);
    T_EQ(paladin->health.max_value, 826.0f);
    hb_teardown();
}

/* A player at 100% with the upgrades, the stronger Paladin and a Periapt, set to 50%: the Knight keeps Animal War
 * Training's whole 150 (985 to 568), the Vault its 49 (534 to 292), the Paladin its Periapt (1050 to 600). */
TEST(wc3_handicap_bonuses, a_later_handicap_moves_only_the_type_share) {
    hb_setup(1.0f);
    edict_t *knight = hb_spawn(MAKEFOURCC('h','f','o','o')), *vault = hb_spawn(MAKEFOURCC('h','t','o','w'));
    edict_t *paladin = hb_spawn(MAKEFOURCC('H','p','a','l'));
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','h','a','n'), 1);
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','h','a','c'), 1);
    G_HeroSetBaseAttribute(paladin, 0, 32, true);
    paladin->unit_state->temporary_health_bonus += 150.0f;
    G_RecomputeHeroStats(paladin);
    T_EQ(knight->health.max_value, 985.0f);
    T_EQ(vault->health.max_value, 534.0f);
    T_EQ(paladin->health.max_value, 1050.0f);
    G_SetPlayerHandicap(&game.clients[0], 0.5f);
    T_EQ(knight->health.max_value, 568.0f);
    T_EQ(vault->health.max_value, 292.0f);
    T_EQ(paladin->health.max_value, 600.0f);
    hb_teardown();
}
#endif
