/* #2169. The stock Afsh radii overlap. At 270 the Priest and Rifleman
 * occupy different rings because their collision sizes differ. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

static char const sr_data[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Area1\"\nC;X5;K\"DataA1\"\n"
    "C;X6;K\"DataB1\"\nC;X7;K\"DataC1\"\nC;X8;K\"DataD1\"\nC;X9;K\"DataE1\"\n"
    "C;Y2;X1;K\"Afsh\"\nC;X2;K\"Afsh\"\nC;X3;K1\nC;X4;K100\nC;X5;K275\n"
    "C;X6;K250\nC;X7;K25\nC;X8;K18\nC;X9;K12\nE\n";

static edict_t *sr_target(float x, uint32_t defense, float collision) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    u->s.player = 1;
    u->health.value = u->health.max_value = 500;
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->collision = collision;
    u->unit_state->defense_type = defense;
    u->unit_state->armor_value = 0;
    return u;
}

TEST(wc3_shard_rings, shards_hit_beyond_the_shell_and_skip_heavy) {
    UnitAbilities_t abilities = { .abilList = "Afsh" };
    artillery_t profile = { .attack_type = ATK_SIEGE, .area_full = 30, .area_targets = WC3_TARGET_FLAG_GROUND };
    vec2_t point = { 0, 0 };
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    slkTestData_t *rows = parse_slk_string(sr_data), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mortar = alloc_test_unit(MAKEFOURCC('h','m','t','m'), -450, 0);
    mortar->s.player = 0;
    mortar->data.UnitAbilities = &abilities;
    edict_t *heavy = sr_target(0, 2, 16);
    edict_t *full = sr_target(100, 1, 16);
    edict_t *small = sr_target(270, 1, 32);
    edict_t *medium = sr_target(270, 7, 16);
    edict_t *out = sr_target(300, 7, 16);
    float const rifle = game.constants.damageBonus[ATK_SIEGE][1];
    float const priest = game.constants.damageBonus[ATK_SIEGE][7];
    game.constants.damageBonus[ATK_SIEGE][1] = 0.5f;
    game.constants.damageBonus[ATK_SIEGE][7] = 1.5f;
    S_ResolveArtilleryPointHit(mortar, heavy, &point, 60, &profile);
    T_FEQ(heavy->health.value, 440, 0.001f);
    T_FEQ(full->health.value, 487.5f, 0.001f);
    T_FEQ(small->health.value, 494, 0.001f);
    T_FEQ(medium->health.value, 473, 0.001f);
    T_FEQ(out->health.value, 500, 0.001f);
    game.constants.damageBonus[ATK_SIEGE][1] = rifle;
    game.constants.damageBonus[ATK_SIEGE][7] = priest;
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
