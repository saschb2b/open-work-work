#ifdef BZ_TESTS

/* Starfall hits spell-immune units (#1815). 1.29.2, hero-effects-nelf.j round "Starfall": a magic-immune Footman
 * (`hfoo` + `ACmi`) took 28 to 30 stars of 50 as the plain Footman beside it did, and an Archmage 35 a star (70%).
 * The engine dealt the stars as ordinary spell damage, which magic immunity turns away. */

#include "test.h"
#include "t_utils.h"
#include "t_channel_clock.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define SFIM_CODE MAKEFOURCC('A', 'E', 's', 'f')
#define SFIM_DEF_HERO 5u // defType index of Hero armor (small/medium/large/fort/normal/hero/divine/none)

/* AEsf level 1 as 1.29.2's row has it: 50 a wave, a wave every 1.5 s. */
static char const sfim_slk[] =
    "ID;PWXL;N;EBB;Y2;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\n"
    "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\n"
    "C;Y2;X1;K\"AEsf\"\nC;Y2;X2;K\"AEsf\"\nC;Y2;X3;K1\n"
    "C;Y2;X4;K\"air,ground,enemy,structure\"\nC;Y2;X5;K45\nC;Y2;X6;K45\n"
    "C;Y2;X7;K1000\nC;Y2;X8;K50\nC;Y2;X9;K1.5\nC;Y2;X10;K0.35\nE\n";

static UnitAbilities_t const sfim_priestess = { .abilList = "AEsf" };
static UnitAbilities_t const sfim_immune = { .abilList = "ACmi" };

static edict_t *sfim_unit(uint32_t class_id, uint32_t player, float x) {
    edict_t *u = alloc_test_unit(class_id, x, 0);
    u->s.player = player; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 2000;
    u->mana.value = u->mana.max_value = 500;
    return u;
}

TEST(wc3_starfall_spell_immune, stars_fall_on_magic_immune_units) {
    slkTestData_t *rows = parse_slk_string(sfim_slk), *old;
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *potm = sfim_unit(MAKEFOURCC('E', 'm', 'o', 'o'), 0, 0);
    edict_t *foot = sfim_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 200);
    edict_t *immune = sfim_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 260);
    edict_t *mage = sfim_unit(MAKEFOURCC('H', 'a', 'm', 'g'), 1, 320);
    potm->data.UnitAbilities = &sfim_priestess;
    potm->unit_state->ranks[0] = MAKE(heroability_t, .code = SFIM_CODE, .level = 1);
    immune->data.UnitAbilities = &sfim_immune;
    mage->unit_state->defense_type = SFIM_DEF_HERO;
    T_ASSERT(S_UnitSpellImmune(immune));
    G_SeedRandom(846);
    T_ASSERT(S_CastNoTargetSpell(potm, SFIM_CODE));
    T_FEQ(immune->health.value, 2000, .001f);
    channel_test_ticks(25); /* Each target has taken one star on this seed. */
    T_FEQ(foot->health.value, 2000.0f - 50.0f, 0.01f);
    T_FEQ(immune->health.value, 2000.0f - 50.0f, 0.01f);
    T_FEQ(mage->health.value, 2000.0f - 35.0f, 0.01f);
    S_SpellCancelChannel(potm);
    G_RunEntities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
