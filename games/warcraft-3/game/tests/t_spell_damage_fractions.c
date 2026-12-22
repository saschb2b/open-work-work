#ifdef BZ_TESTS
/*
 * t_spell_damage_fractions.c - a spell deals its amount with the fraction it has (#3182).
 *
 * 1.29.2 (tools/parity/probes/buff-events.j and buff-splash.j, read by GetEventDamage) hit Chain Lightning's second
 * target for 76.5, 85 less a tenth, and burned 75.5 mana off a Sorceress. Most spells here cut their amount to whole
 * points on the way to the hit. Each row is a spell whose data column holds a fraction, cast the way a player's order
 * casts it: the first life its target loses is that amount.
 */
#include "t_utils.h"

#define DFR_LIFE 1000.0f // hit points; the foes', above every amount below
#define DFR_FRAMES 60u // frames; 6 s, more than the slowest first hit takes (Flame Strike's 1.33 s and a second)
#define DFR_LIST "air,ground,enemy,neutral" // the targets every row allows

typedef enum { DFR_AT_UNIT, DFR_AT_POINT, DFR_AT_NONE } dfrAim_t;

typedef struct {
    cstring_t code, buffs;
    dfrAim_t aim;
    uint32_t area, foe; /* foe: whose loss counts, 0 the one aimed at, 1 the one behind it */
    float data[6]; /* DataA to DataF, 1.29.2's but for the fraction */
    float loss;
} dfrCase_t;

static dfrCase_t const dfr_cases[] = {
    { "AHtb", "BPSE", DFR_AT_UNIT, 0, 0, { 75.5f }, 75.5f },
    { "AUdc", "", DFR_AT_UNIT, 0, 0, { 101.0f }, 50.5f }, /* the living take half */
    { "AEsh", "BEsh", DFR_AT_UNIT, 0, 0, { 10.0f, 0.5f, 0.0f, 3.0f, 75.5f }, 75.5f },
    { "ANfl", "", DFR_AT_UNIT, 125, 0, { 85.5f, 3.0f, 900.0f, 300.0f }, 85.5f },
    { "ANfd", "", DFR_AT_UNIT, 0, 0, { 0.25f, 1.0f, 500.5f }, 500.5f },
    { "AEmb", "", DFR_AT_UNIT, 0, 0, { 75.5f, 0.25f, 1.0f }, 75.5f },
    { "AOcl", "", DFR_AT_UNIT, 500, 1, { 85.0f, 4.0f, 0.1f }, 76.5f },
    { "AUfn", "Bfro", DFR_AT_UNIT, 50, 0, { 50.25f, 100.5f }, 150.75f }, /* the ring's and the aimed hit */
    { "ANpa", "BNpa,BNpm", DFR_AT_UNIT, 0, 0, { 5.5f, 0.0f, 0.0f, 0.0f, 1.0f }, 5.5f },
    { "ANdo", "BNdo,BNdi", DFR_AT_UNIT, 0, 0, { 40.5f }, 40.5f },
    { "AEer", "BEer", DFR_AT_UNIT, 0, 0, { 15.5f }, 15.5f },
    { "AOsh", "BOsh", DFR_AT_POINT, 125, 0, { 75.5f, 900.0f, 800.0f, 125.0f }, 75.5f },
    { "AHbz", "BHbd,BHbz", DFR_AT_POINT, 200, 0, { 6.0f, 30.5f, 6.0f, 0.5f, 0.0f, 150.0f }, 30.5f },
    { "ANrf", "BNrd,BNrf", DFR_AT_POINT, 200, 0, { 6.0f, 20.5f, 6.0f, 0.5f, 5.25f, 125.0f }, 25.75f }, /* and its burn */
    { "AHfs", "BHfs", DFR_AT_POINT, 200, 0, { 15.5f, 0.33f, 4.0f, 1.0f, 0.75f, 90.0f }, 15.5f },
    { "AHtc", "BHtc", DFR_AT_NONE, 400, 0, { 60.5f, 0.0f, 0.5f, 0.5f }, 60.5f },
    { "AOws", "BPSE", DFR_AT_NONE, 400, 0, { 25.5f }, 25.5f },
    { "AEfk", "", DFR_AT_NONE, 400, 0, { 75.5f, 300.0f, 0.0f, 100.0f }, 75.5f },
    { "AEsf", "AEsd", DFR_AT_NONE, 1000, 0, { 50.5f, 1.5f, 0.35f }, 50.5f },
};

static edict_t *dfr_unit(uint32_t player, float x) {
    static UnitBalance_t const still = { .maxHealth = 1000, .maxMana = 100, .healthRegenType = "none" };
    static UnitWeapons_t const unarmed = { .attacksEnabled = 0 };
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(), ent->svflags |= SVF_MONSTER, ent->s.player = player, ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = DFR_LIFE, ent->mana.value = ent->mana.max_value = 100.0f;
    ent->data.UnitBalance = &still, ent->data.UnitWeapons = &unarmed;
    ent->stand = unit_stand, ent->die = unit_die;
    unit_stand(ent);
    return ent;
}

/* The one row of AbilityData the case needs: castable from 800 for nothing, with 9 s of buff. */
static slkTestData_t *dfr_row(dfrCase_t const *c) {
    static cstring_t const names[] = { "alias", "code", "levels", "targs1", "Rng1", "Area1", "Dur1", "HeroDur1", "BuffID1",
                                       "DataA1", "DataB1", "DataC1", "DataD1", "DataE1", "DataF1" };
    char text[1024];
    size_t n = (size_t)snprintf(text, sizeof(text), "ID;PWXL;N;E\nB;X15;Y2;D0\n");
    FOR_LOOP(i, sizeof(names) / sizeof(*names))
        n += (size_t)snprintf(text + n, sizeof(text) - n, "C;Y1;X%u;K\"%s\"\n", (unsigned)i + 1, names[i]);
    n += (size_t)snprintf(text + n, sizeof(text) - n, "C;Y2;X1;K\"%s\"\nC;X2;K\"%s\"\nC;X3;K1\nC;X4;K\"%s\"\nC;X5;K800\n"
                          "C;X6;K%u\nC;X7;K9\nC;X8;K9\nC;X9;K\"%s\"\n", c->code, c->code, DFR_LIST, (unsigned)c->area, c->buffs);
    FOR_LOOP(i, 6) n += (size_t)snprintf(text + n, sizeof(text) - n, "C;X%u;K%g\n", (unsigned)i + 10, c->data[i]);
    snprintf(text + n, sizeof(text) - n, "E\n");
    return parse_slk_string(text);
}

/* Casts it at the nearer of two foes and returns what the counted one loses first. */
static float dfr_first_loss(dfrCase_t const *c) {
    UnitAbilities_t const spells = { .abilList = c->code };
    uint32_t const code = FS_SLKKey(c->code);
    char profile[64];
    slkTestData_t *rows, *old;
    edict_t *caster, *foes[2];
    vec2_t spot;
    bool cast;
    reset_entities(), setup_test_world(), level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    rows = dfr_row(c), old = G_SetSLKRows("AbilityData", rows);
    snprintf(profile, sizeof(profile), "[%s]\nMissilespeed=1000\n", c->code);
    T_ASSERT(G_TestPushAbilityConfig(profile));
    caster = dfr_unit(0, 0), foes[0] = dfr_unit(1, 250), foes[1] = dfr_unit(1, 350);
    caster->data.UnitAbilities = &spells;
    spot = foes[0]->s.origin2;
    cast = c->aim == DFR_AT_UNIT ? S_CastUnitTargetSpell(caster, code, foes[0]) :
        c->aim == DFR_AT_POINT ? S_CastPointTargetSpell(caster, code, &spot) : S_CastNoTargetSpell(caster, code);
    if (!cast) T_STREQ(c->code, "is cast");
    for (uint32_t i = 0; i < DFR_FRAMES && foes[c->foe]->health.value >= DFR_LIFE; i++)
        level.time += FRAMETIME, level.framenum++, G_RunTimers(), G_RunEntities();
    float const loss = DFR_LIFE - foes[c->foe]->health.value;
    caster->data.UnitAbilities = NULL;
    G_TestPopAbilityConfig();
    reset_entities(), setup_test_world();
    G_SetSLKRows("AbilityData", old), free_slk_rows(rows);
    return loss;
}

TEST(wc3_spell_damage_fractions, a_spell_deals_the_fraction_of_its_amount) {
    FOR_LOOP(i, sizeof(dfr_cases) / sizeof(*dfr_cases)) {
        char got[32], want[32];
        snprintf(got, sizeof(got), "%s %.2f", dfr_cases[i].code, dfr_first_loss(dfr_cases + i));
        snprintf(want, sizeof(want), "%s %.2f", dfr_cases[i].code, dfr_cases[i].loss);
        T_STREQ(got, want);
    }
}
#endif
