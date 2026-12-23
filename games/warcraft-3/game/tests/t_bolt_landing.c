#ifdef BZ_TESTS
/*
 * t_bolt_landing.c - Healing Wave heals and Mana Burn burns when its bolt gets there, not as it is cast (#3185).
 * Measured on 1.29.2 with tools/parity/probes/input-lightning-spells.j, in seconds after the EFFECT event: Healing
 * Wave's bolts at 0, 0.25 and 0.5 and its heals at 0.25, 0.5 and 0.75; Mana Burn's bolt at 0, its burn at DataB
 * (0.25). Ours did all of it at 0. See docs/games/warcraft-3/lightning.md#when-the-bolt-lands.
 */
#include "t_utils.h"
#include "../g_save.h"

bool G_TestPushAbilityConfig(cstring_t text);
void G_TestPopAbilityConfig(void);

/* Values no stock row has: the heal 100 losing a fifth a jump, three jumps; the burn 40 after 0.3 s. */
static char const bland_abilities[] =
    "ID;PWXL;N;EBB;Y3;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"Rng1\"\nC;Y1;X9;K\"Cost1\"\n"
    "C;Y2;X1;K\"AOhw\"\nC;Y2;X2;K\"AOhw\"\nC;Y2;X3;K\"ground,friend,self,vuln,invu,organic\"\n"
    "C;Y2;X4;K100\nC;Y2;X5;K3\nC;Y2;X6;K0.2\nC;Y2;X7;K300\nC;Y2;X8;K900\nC;Y2;X9;K0\n"
    "C;Y3;X1;K\"AEmb\"\nC;Y3;X2;K\"AEmb\"\nC;Y3;X3;K\"ground,enemy\"\n"
    "C;Y3;X4;K40\nC;Y3;X5;K0.3\nC;Y3;X6;K1\nC;Y3;X8;K900\nC;Y3;X9;K0\nE\n";
static char const bland_config[] = "[AOhw]\nLightningEffect=HWPB,HWSB\n[AEmb]\nLightningEffect=MBUR\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *caster, *units[3];
    UnitBalance_t balance[3]; /* the units' rows without regeneration, so only a heal or a burn moves them */
} blandFix_t;

/* A caster of player 0 at the origin and three units of `player` at 300, 360 and 420, at 200 of 500 life. */
static void bland_begin(blandFix_t *fix, uint32_t player) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.lightning_effects, 0, sizeof(level.lightning_effects));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(bland_abilities), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(bland_config));
    fix->caster = alloc_test_unit(MAKEFOURCC('O','s','h','d'), 0, 0);
    fix->caster->s.player = 0, fix->caster->svflags |= SVF_MONSTER, fix->caster->targtype = TARG_GROUND;
    fix->caster->health.value = fix->caster->health.max_value = 500;
    FOR_LOOP(i, 3) {
        edict_t *const unit = fix->units[i] = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 300.0f + 60.0f * i, 0);
        unit->s.player = player, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND;
        unit->health.max_value = 500, unit->health.value = 200;
        unit->mana.value = unit->mana.max_value = 200;
        unit->stand = unit_stand;
        if (unit->data.UnitBalance) fix->balance[i] = *unit->data.UnitBalance;
        fix->balance[i].healthRegen = fix->balance[i].manaRegen = 0;
        unit->data.UnitBalance = &fix->balance[i];
    }
}

static void bland_end(blandFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows);
    memset(level.lightning_effects, 0, sizeof(level.lightning_effects));
    reset_entities(); setup_test_world();
}

static bool bland_cast(blandFix_t *fix, cstring_t code) {
    fix->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey(code), .level = 1);
    return S_CastUnitTargetSpell(fix->caster, FS_SLKKey(code), fix->units[0]);
}

static uint32_t bland_bolts(void) {
    uint32_t count = 0;
    FOR_LOOP(i, MAX_LIGHTNING_EFFECTS) count += level.lightning_effects[i].inuse;
    return count;
}

static void bland_at(uint32_t time) {
    level.time = time;
    G_RunEntities();
}

TEST(wc3_bolt_landing, healing_wave_heals_each_unit_as_its_bolt_lands) {
    blandFix_t fix;
    bland_begin(&fix, 0);
    T_ASSERT(bland_cast(&fix, "AOhw"));
    T_EQ(bland_bolts(), 1);
    T_FEQ(fix.units[0]->health.value, 200, 0.01f);
    bland_at(1249);
    T_EQ(bland_bolts(), 1);
    T_FEQ(fix.units[0]->health.value, 200, 0.01f);
    bland_at(1250);
    T_FEQ(fix.units[0]->health.value, 300, 0.01f);
    T_EQ(bland_bolts(), 2); /* the next bolt leaves as the first heals */
    T_FEQ(fix.units[1]->health.value, 200, 0.01f);
    bland_at(1500);
    T_FEQ(fix.units[1]->health.value, 280, 0.01f);
    T_EQ(bland_bolts(), 3);
    T_FEQ(fix.units[2]->health.value, 200, 0.01f);
    bland_at(1750);
    T_FEQ(fix.units[2]->health.value, 264, 0.01f);
    T_EQ(bland_bolts(), 3);
    bland_at(2000);
    T_FEQ(fix.units[0]->health.value, 300, 0.01f);
    bland_end(&fix);
}

/* What becomes of a wave whose first target dies or is removed as its bolt flies, or whose caster is (bolt-cut.j): it
 * goes on from a dead one, ends with a removed one, and heals that one alone when the caster is gone. */
TEST(wc3_bolt_landing, a_wave_goes_on_from_the_dead_and_ends_with_the_removed) {
    enum { DIES, TARGET_GOES, CASTER_GOES, WAYS };
    static float const life[WAYS][3] = { { 0, 280, 264 }, { 200, 200, 200 }, { 300, 200, 200 } };
    FOR_LOOP(way, WAYS) {
        blandFix_t fix;
        bland_begin(&fix, 0);
        T_ASSERT(bland_cast(&fix, "AOhw"));
        bland_at(1100);
        if (way == DIES) fix.units[0]->health.value = 0, fix.units[0]->svflags |= SVF_DEADMONSTER;
        if (way == TARGET_GOES) G_DeferFreeEdict(fix.units[0]);
        if (way == CASTER_GOES) G_FreeEdict(fix.caster);
        for (uint32_t time = 1250; time <= 2000; time += 250) bland_at(time);
        FOR_LOOP(i, 3) T_FEQ(fix.units[i]->health.value, life[way][i], 0.01f);
        T_EQ(bland_bolts(), way == DIES ? 3 : 1);
        bland_end(&fix);
    }
}

/* The wave goes to whom misses most life, not to the nearest or to the one with the least (chain-reach.j). */
TEST(wc3_bolt_landing, healing_wave_goes_to_whom_misses_most) {
    blandFix_t fix;
    bland_begin(&fix, 0);
    fix.units[1]->health.max_value = 250;                                            /* 200 of 250, 60 away */
    fix.units[2]->health.max_value = 1000, fix.units[2]->health.value = 500;         /* 500 of 1000, 120 away */
    T_ASSERT(bland_cast(&fix, "AOhw"));
    bland_at(1250);
    bland_at(1500);
    T_FEQ(fix.units[1]->health.value, 200, 0.01f);
    T_FEQ(fix.units[2]->health.value, 580, 0.01f);
    bland_at(1750);
    T_FEQ(fix.units[1]->health.value, 250, 0.01f);
    bland_end(&fix);
}

TEST(wc3_bolt_landing, mana_burn_burns_after_its_bolt_delay) {
    blandFix_t fix;
    bland_begin(&fix, 1);
    T_ASSERT(bland_cast(&fix, "AEmb"));
    T_EQ(bland_bolts(), 1);
    bland_at(1299);
    T_FEQ(fix.units[0]->mana.value, 200, 0.01f);
    T_FEQ(fix.units[0]->health.value, 200, 0.01f);
    bland_at(1300);
    T_FEQ(fix.units[0]->mana.value, 160, 0.01f);
    T_FEQ(fix.units[0]->health.value, 160, 0.01f);
    bland_at(1600);
    T_FEQ(fix.units[0]->mana.value, 160, 0.01f);
    bland_end(&fix);
}

/* A save between the cast and the landing keeps the bolts that are on their way (save version 311). */
TEST(wc3_bolt_landing, a_save_keeps_the_bolts_on_their_way) {
    cstring_t const path = Test_TempPath("wc3-bolt-landing.sav");
    blandFix_t fix;
    bland_begin(&fix, 0);
    T_ASSERT(bland_cast(&fix, "AOhw"));
    bland_at(1100);
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    remove(path);
    FOR_LOOP(i, 3) fix.units[i]->data.UnitBalance = &fix.balance[i];
    bland_at(1250);
    T_FEQ(fix.units[0]->health.value, 300, 0.01f);
    bland_at(1500);
    T_FEQ(fix.units[1]->health.value, 280, 0.01f);
    bland_end(&fix);
}
#endif
