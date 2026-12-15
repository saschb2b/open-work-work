#ifdef BZ_TESTS

/* Death and Decay hurts everything standing in it (#1803). 1.29.2, hero-effects-undead.j round "Death And Decay"
 * (Lich level 6, level 1 at his own feet, 2000-life units of 0 armor): 80 a tick (4%) to a Footman, a magic-immune
 * Footman and a Scout Tower, 56 (70%) to an Archmage, and 25.9 to the Lich himself (4% of 925 x 0.7). The engine
 * spared the Lich and the tower and gave the hero the full 4%. */

#include "test.h"
#include "t_utils.h"
#include "t_channel_clock.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* AUdd as 1.29.2's row has it: DataA 0.04, Building Reduction 1. */
static char const dde_slk[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\n"
    "C;Y1;X6;K\"Rng1\"\nC;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataA1\"\nC;Y1;X10;K\"DataB1\"\n"
    "C;Y1;X11;K\"Area1\"\nC;Y1;X12;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AUdd\"\nC;Y2;X2;K\"AUdd\"\nC;Y2;X3;K\"air,ground,structure,ward\"\nC;Y2;X4;K0\nC;Y2;X5;K0\n"
    "C;Y2;X6;K1000\nC;Y2;X7;K35\nC;Y2;X8;K35\nC;Y2;X9;K0.04\nC;Y2;X10;K1\nC;Y2;X11;K300\nC;Y2;X12;K\"BUdd\"\nE\n";

#define DDE_DEF_HERO 5u // defType index of Hero armor (small/medium/large/fort/normal/hero/divine/none)

static UnitAbilities_t const dde_abilities = { .abilList = "AUdd" };

static edict_t *dde_unit(uint32_t class_id, uint32_t player, float x, float life) {
    edict_t *u = alloc_test_unit(class_id, x, 0);
    u->s.player = player; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = life;
    u->mana.value = u->mana.max_value = 1000;
    u->stand = unit_stand; u->movetype = MOVETYPE_NONE; unit_stand(u);
    return u;
}

TEST(wc3_death_and_decay_everyone, hurts_the_caster_structures_and_heroes_at_seventy_percent) {
    slkTestData_t *rows = parse_slk_string(dde_slk), *old;
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *lich = dde_unit(MAKEFOURCC('U', 'l', 'i', 'c'), 0, 0, 925.0f), *thinker = NULL;
    edict_t *foot = dde_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 100, 2000.0f);
    edict_t *mage = dde_unit(MAKEFOURCC('H', 'a', 'm', 'g'), 1, -100, 2000.0f);
    edict_t *tower = dde_unit(MAKEFOURCC('h', 'w', 't', 'w'), 1, 0, 2000.0f);
    vec2_t const feet = { 0, 0 };
    tower->s.origin2.y = tower->s.origin.y = 150.0f;
    tower->targtype = TARG_STRUCTURE; tower->s.flags |= EF_BUILDING;
    lich->unit_state->defense_type = mage->unit_state->defense_type = DDE_DEF_HERO;
    lich->data.UnitAbilities = &dde_abilities;
    lich->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A', 'U', 'd', 'd'), .level = 1);
    G_SeedRandom(846);
    T_ASSERT(S_CastPointTargetSpell(lich, MAKEFOURCC('A', 'U', 'd', 'd'), &feet));
    FILTER_EDICTS(ent, ent->think == death_and_decay_think && ent->owner == lich) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    T_FEQ(foot->health.value, 2000, .001f);
    channel_test_ticks(10);
    T_FEQ(foot->health.value, 2000.0f - 80.0f, 0.5f);
    T_FEQ(tower->health.value, 2000.0f - 80.0f, 0.5f);
    T_FEQ(mage->health.value, 2000.0f - 56.0f, 0.5f);
    T_FEQ(lich->health.value, 925.0f - 25.9f, 0.5f);
    S_SpellCancelChannel(lich);
    if (thinker) death_and_decay_think(thinker);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
