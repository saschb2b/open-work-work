/* #2316. A timer at 1.500 s already sees the 1.470 s effect. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

static char const sc_stomp[] =
    "ID;PWXL;N;E\nB;X6;Y2;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Area1\"\nC;X6;K\"DataA1\"\n"
    "C;Y2;X1;K\"AOws\"\nC;X2;K\"AOws\"\nC;X3;K1\nC;X4;K73\nC;X5;K250\nC;X6;K30\nE\n";

TEST(wc3_stomp_clock, effect_and_backswing_keep_fractional_deadlines) {
    UnitWeapons_t weapons = { .castPoint = 0.47f, .castBackSwing = 0.8f };
    UnitAbilities_t abilities = { .abilList = "AOws" };
    uint32_t const code = MAKEFOURCC('A','O','w','s');
    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *rows = parse_slk_string(sc_stomp), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *hero = alloc_test_unit(MAKEFOURCC('O','t','c','h'), 0, 0);
    hero->data.UnitWeapons = &weapons;
    hero->data.UnitAbilities = &abilities;
    hero->svflags |= SVF_MONSTER;
    hero->health.value = hero->health.max_value = 500;
    hero->stand = unit_stand;
    unit_stand(hero);
    hero->mana.value = hero->mana.max_value = 200;
    T_ASSERT(S_CastNoTargetSpell(hero, code));
    level.time = 1400;
    G_RunTimers();
    T_EQ(hero->mana.value, 200);
    level.time = 1500;
    G_RunTimers();
    T_EQ(hero->mana.value, 127);
    T_ASSERT(S_SpellIsCasting(hero));
    FILTER_EDICTS(ent, ent->inuse && ent->think == S_SpellTargetApproachThink && ent->owner == hero)
        T_EQ(G_GetChannel(ent)->phase_end, 2270u);
    level.time = 2300;
    G_RunTimers();
    T_ASSERT(!S_SpellIsCasting(hero));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
