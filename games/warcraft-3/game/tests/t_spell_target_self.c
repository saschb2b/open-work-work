#ifdef BZ_TESTS

/* A spell with no target names its caster as GetSpellTargetUnit on all five spell events (#1657). 1.29.2 measured
 * with the hero-effect probes: four Mountain Kings casting Thunder Clap from a script read the casting Mountain King
 * at CHANNEL, CAST, EFFECT, FINISH and ENDCAST; ours read null, since only a no-target Channel named its caster. */

#include "test.h"
#include "../skills/s_skills.h"

#define STS_CLAP MAKEFOURCC('A', 'H', 't', 'c')
#define STS_X 512.0f // world x; the caster's place, well inside the test world
#define STS_Y 512.0f // world y; the caster's place

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Thunder Clap as 1.29.2's AbilityData has its targets, cost, area and damage (level 1). */
static char const sts_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Area1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"HeroDur1\"\nC;X9;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AHtc\"\nC;X2;K\"AHtc\"\nC;X3;K\"ground,enemy,neutral\"\nC;X4;K90\nC;X5;K250\nC;X6;K60\n"
    "C;X7;K5\nC;X8;K3\nC;X9;K\"BHtc\"\n"
    "E\n";

static UnitAbilities_t const sts_spells = { .abilList = "AHtc" };

TEST(wc3_spell_target_self, a_no_target_spell_names_its_caster) {
    slkTestData_t *rows, *old;
    edict_t *caster;
    uint32_t from, seen = 0;

    reset_entities(); setup_test_world();
    rows = parse_slk_string(sts_abilities);
    old = G_SetSLKRows("AbilityData", rows);
    caster = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), STS_X, STS_Y);
    caster->svflags |= SVF_MONSTER; caster->stand = unit_stand;
    caster->health.value = caster->health.max_value = 1000.0f;
    caster->mana.value = caster->mana.max_value = 1000.0f;
    caster->data.UnitAbilities = &sts_spells;
    unit_stand(caster);
    from = level.events.write;
    T_ASSERT(S_CastNoTargetSpell(caster, STS_CLAP));
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        bool spell = (evt->type >= EVENT_PLAYER_UNIT_SPELL_CHANNEL && evt->type <= EVENT_PLAYER_UNIT_SPELL_ENDCAST) ||
                     (evt->type >= EVENT_UNIT_SPELL_CHANNEL && evt->type <= EVENT_UNIT_SPELL_ENDCAST);
        if (evt->edict != caster || !spell) continue;
        T_EQ(evt->source, caster);
        seen++;
    }
    T_EQ(seen, 10u); /* five events, each in its player and its unit form */
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}

#endif
