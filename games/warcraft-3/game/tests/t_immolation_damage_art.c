#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* Issue #607: Immolation burns the units it damages. 1.29.2's BEim and BIcf name the burn as
 * Specialart=ImmolationDamage.mdl at Specialattach=head, shown once on each unit a pulse damages; nothing spawned it.
 * The fixture's sections name TestUI\Models\anim_oneshot.mdx at head. */
#define ID_BURN_ART "TestUI\\Models\\anim_oneshot.mdx" // fixture Specialart of BEim and BIcf

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Toggled (AEim), permanent (ANpi) and item (AIcf) Immolation; non-stock damage 10 and Area 160 for all three. */
static char const burn_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
    "C;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\nC;Y1;X9;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AEim\"\nC;Y2;X2;K\"AEim\"\nC;Y2;X3;K1\nC;Y2;X4;K\"ground,enemy,neutral,organic\"\n"
    "C;Y2;X5;K0\nC;Y2;X6;K160\nC;Y2;X7;K10\nC;Y2;X8;K0\nC;Y2;X9;K\"BEim\"\n"
    "C;Y3;X1;K\"ANpi\"\nC;Y3;X2;K\"ANpi\"\nC;Y3;X3;K1\nC;Y3;X4;K\"ground,enemy,neutral,organic\"\n"
    "C;Y3;X6;K160\nC;Y3;X7;K10\nC;Y3;X9;K\"BEim\"\n"
    "C;Y4;X1;K\"AIcf\"\nC;Y4;X2;K\"ANpi\"\nC;Y4;X3;K1\nC;Y4;X4;K\"ground,enemy,neutral\"\n"
    "C;Y4;X6;K160\nC;Y4;X7;K10\nC;Y4;X9;K\"BIcf\"\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
    UnitAbilities_t abilities;
    edict_t *caster, *near, *far, *ally;
    int model;
} burnFix_t;

static edict_t *burn_unit(float x, int player) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->svflags |= SVF_MONSTER;
    unit->s.player = player;
    unit->targtype = TARG_GROUND;
    unit->spawn_time = level.time;
    unit->health.value = unit->health.max_value = 100;
    return unit;
}

static void burn_setup(burnFix_t *fix, cstring_t ability) {
    memset(fix, 0, sizeof(*fix));
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->rows = parse_slk_string(burn_slk);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->caster = burn_unit(0, 0);
    fix->caster->mana.value = fix->caster->mana.max_value = 100;
    fix->abilities = (UnitAbilities_t){ .abilList = ability };
    fix->caster->data.UnitAbilities = &fix->abilities;
    fix->near = burn_unit(100, 1);
    fix->far = burn_unit(400, 1);
    fix->ally = burn_unit(-100, 0);
    fix->model = G_RegisterModel(ID_BURN_ART);
}

static void burn_done(burnFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

/* Burns on this unit: one-shot effects of the buff's Specialart following it at its head. */
static uint32_t burn_count(burnFix_t const *fix, edict_t *unit) {
    uint32_t count = 0;
    FILTER_EDICTS(effect, effect->goalentity == unit && effect->s.model == fix->model) {
        T_ASSERT(effect->s.flags & EF_NAMED_ATTACHMENT);
        T_EQ(effect->s.name, G_NameConfigstring("Head"));
        count++;
    }
    return count;
}

/* One pulse: one burn on each damaged unit, none on the caster, an ally or a unit outside Area. */
static void burn_check_pulse(burnFix_t *fix) {
    T_FEQ(fix->near->health.value, 90.0f, 0.001f);
    T_EQ(burn_count(fix, fix->near), 1u);
    T_FEQ(fix->far->health.value, 100.0f, 0.001f);
    T_EQ(burn_count(fix, fix->far), 0u);
    T_EQ(burn_count(fix, fix->ally), 0u);
    T_EQ(burn_count(fix, fix->caster), 0u);
}

TEST(wc3_immolation_art, toggled_pulse_burns_each_unit_it_damages) {
    burnFix_t fix;
    burn_setup(&fix, "AEim");
    T_ASSERT(G_IssueImmediateOrderById(fix.caster, G_StringOrderId("immolation")));
    T_NOT_NULL(unit_findstatus(fix.caster, MAKEFOURCC('B','E','i','m')));
    level.time += 1000; S_RunAbilityUpdates(fix.caster);
    burn_check_pulse(&fix);
    burn_done(&fix);
}

TEST(wc3_immolation_art, permanent_pulse_burns_each_unit_it_damages) {
    burnFix_t fix;
    burn_setup(&fix, "ANpi");
    S_RunAbilityUpdates(fix.caster);
    T_NOT_NULL(unit_findstatus(fix.caster, MAKEFOURCC('B','E','i','m')));
    level.time += 1000; S_RunAbilityUpdates(fix.caster);
    burn_check_pulse(&fix);
    burn_done(&fix);
}

TEST(wc3_immolation_art, item_pulse_burns_each_unit_it_damages) {
    burnFix_t fix;
    burn_setup(&fix, "AIcf");
    S_RunAbilityUpdates(fix.caster);
    T_NOT_NULL(unit_findstatus(fix.caster, MAKEFOURCC('B','I','c','f')));
    level.time += 1000; S_RunAbilityUpdates(fix.caster);
    burn_check_pulse(&fix);
    burn_done(&fix);
}

#endif
