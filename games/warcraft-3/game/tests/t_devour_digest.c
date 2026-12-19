#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* #1753: 1.29.2 digests a swallowed unit by the caster's Devour Cargo (Advc) DataB, per second. With Advc Dev2 set
 * to 2 a Kodo drained a Ghoul 340, 336, 332, ...; with Adev Dev1 set to 2 the drain stayed 5 (devour-digest.j).
 * Adev's DataB here is 9 so a drain read from Devour's own row shows. A00x is a custom Advc alias. */
static char const ddg_slk[] =
    "ID;PWXL;N;EBB;Y4;X8\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
    "C;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\nC;Y1;X6;K\"Rng1\"\n"
    "C;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\n"
    "C;Y2;X1;K\"Adev\"\nC;Y2;X2;K\"Adev\"\nC;Y2;X3;K\"ground,nonhero,enemy,organic\"\n"
    "C;Y2;X4;K\"0\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"100\"\nC;Y2;X7;K\"5\"\nC;Y2;X8;K\"9\"\n"
    "C;Y3;X1;K\"Advc\"\nC;Y3;X2;K\"Advc\"\nC;Y3;X7;K\"1\"\nC;Y3;X8;K\"3\"\n"
    "C;Y4;X1;K\"A00x\"\nC;Y4;X2;K\"Advc\"\nC;Y4;X7;K\"1\"\nC;Y4;X8;K\"4\"\nE\n";

static UnitAbilities_t ddg_cargo = { .abilList = "Adev,Advc" };
static UnitAbilities_t ddg_alias = { .abilList = "Adev,A00x" };
static UnitAbilities_t ddg_bare = { .abilList = "Adev" };
/* The 1.29.2 Footman nets 4.75/s, its uhpr 0.25 against the drain 5; the Ghoul, regenerating only on Blight, 5. */
static UnitBalance_t ddg_regen = { .maxHealth = 100, .healthRegen = 0.5f, .healthRegenType = "always" };

/* A caster with the given abilities swallows a 100-life Footman; returns the digestion thinker. */
static edict_t *ddg_swallow(UnitAbilities_t *abils, edict_t **victim_out) {
    edict_t *caster, *victim, *thinker = NULL;
    abilityitem_t item = S_AbilityItem(MAKEFOURCC('A','d','e','v'));
    spellTarget_t target;
    abilityCall_t call;
    reset_entities();
    setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = alloc_test_unit(MAKEFOURCC('o','k','o','d'), 100, 100);
    victim = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 140, 100);
    caster->targtype = victim->targtype = TARG_GROUND;
    caster->svflags |= SVF_MONSTER;
    victim->svflags |= SVF_MONSTER;
    caster->data.UnitAbilities = abils;
    caster->s.player = 0;
    victim->s.player = 1;
    caster->health.max_value = caster->health.value = 500;
    victim->health.max_value = victim->health.value = 100;
    caster->stand = victim->stand = unit_stand;
    caster->die = victim->die = unit_die;
    memset(level.alliances, 0, sizeof(level.alliances));
    target = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = victim);
    call = MAKE(abilityCall_t, .item = &item, .target = &target);
    T_ASSERT(S_AbilityMessage(caster, A_EXECUTE, &call));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (ent->inuse && ent->owner == caster && ent->think == devour_think) thinker = ent;
    }
    T_NOT_NULL(thinker);
    *victim_out = victim;
    return thinker;
}

/* Swallows and runs one digestion tick; returns the victim's life. */
static float ddg_one_tick(UnitAbilities_t *abils) {
    edict_t *victim, *thinker = ddg_swallow(abils, &victim);
    if (thinker) {
        level.time = thinker->freetime;
        G_RunEntity(thinker);
    }
    return victim->health.value;
}

TEST(wc3_devour_digest, drain_is_the_casters_devour_cargo_datab) {
    slkTestData_t *rows = parse_slk_string(ddg_slk), *old = G_SetSLKRows("AbilityData", rows);
    T_FEQ(ddg_one_tick(&ddg_cargo), 97.0f, 0.001f);
    T_FEQ(ddg_one_tick(&ddg_alias), 96.0f, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* 1.29.2 refuses every "devour" of a Paladin given Adev alone (spell-order-targets.j, #3065); it swallowed and did not
 * digest here. */
TEST(wc3_devour_digest, caster_without_devour_cargo_swallows_nothing) {
    slkTestData_t *rows = parse_slk_string(ddg_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *victim, *thinker = ddg_swallow(&ddg_cargo, &victim), *caster = thinker ? thinker->owner : NULL;
    abilityitem_t const item = S_AbilityItem(MAKEFOURCC('A','d','e','v'));
    edict_t *next = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 60, 100);
    spellTarget_t const target = { .type = SPELL_TARGET_UNIT, .entity = next };
    T_NOT_NULL(caster);
    next->targtype = TARG_GROUND, next->svflags |= SVF_MONSTER, next->s.player = 1;
    next->health.max_value = next->health.value = 100;
    S_DevourUnitExit(caster);
    T_ASSERT(S_AbilityMessage(caster, A_VALIDATE, &MAKE(abilityCall_t, .item = &item, .target = &target)));
    caster->data.UnitAbilities = &ddg_bare;
    T_ASSERT(!S_AbilityMessage(caster, A_VALIDATE, &MAKE(abilityCall_t, .item = &item, .target = &target)));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* 1.29.2 drains at the swallow, then each second: two ticks within 2 s of the order (Ghoul 340 to 330 by then). */
TEST(wc3_devour_digest, first_drain_lands_at_the_swallow) {
    slkTestData_t *rows = parse_slk_string(ddg_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *victim, *thinker = ddg_swallow(&ddg_cargo, &victim);
    if (thinker) G_RunEntity(thinker);
    T_FEQ(victim->health.value, 97.0f, 0.001f);
    if (thinker) {
        level.time += 1000 - FRAMETIME;
        G_RunEntity(thinker);
    }
    T_FEQ(victim->health.value, 97.0f, 0.001f);
    if (thinker) {
        level.time += FRAMETIME;
        G_RunEntity(thinker);
    }
    T_FEQ(victim->health.value, 94.0f, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_devour_digest, swallowed_unit_keeps_regenerating) {
    slkTestData_t *rows = parse_slk_string(ddg_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *victim, *thinker = ddg_swallow(&ddg_cargo, &victim);
    victim->data.UnitBalance = &ddg_regen;
    if (thinker) {
        level.time = thinker->freetime;
        G_RunEntity(thinker);
        FOR_LOOP(i, 1000 / FRAMETIME) G_RunEntity(victim);
    }
    T_FEQ(victim->health.value, 97.5f, 0.01f);
    T_ASSERT(victim->aiflags & AI_DEVOURED);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
