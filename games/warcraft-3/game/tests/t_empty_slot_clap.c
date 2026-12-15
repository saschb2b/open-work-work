#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

/* #1659, Thunder Clap against two units scripted into an unlisted player slot. */
TEST(wc3_empty_slot_clap, hits_and_slows_both_defense_types) {
    static char const slk[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Area1\"\nC;X4;K\"DataA1\"\nC;X5;K\"BuffID1\"\n"
        "C;X6;K\"Dur1\"\nC;X7;K\"HeroDur1\"\nC;X8;K\"DataC1\"\nC;X9;K\"targs1\"\n"
        "C;Y2;X1;K\"AHtc\"\nC;X2;K\"AHtc\"\nC;X3;K300\nC;X4;K65\nC;X5;K\"BHtc\"\n"
        "C;X6;K5\nC;X7;K3\nC;X8;K0.5\nC;X9;K\"ground,enemy\"\nE\n";
    static UnitAbilities_t const spells = { .abilList = "AHtc" };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeNone;
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = alloc_test_unit(FS_SLKKey("Hmkg"), 0, 0);
    caster->data.UnitAbilities = &spells;
    caster->s.player = 0;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey("AHtc"), .level = 1);
    caster->health.value = caster->health.max_value = 500;
    caster->svflags |= SVF_MONSTER;
    caster->targtype = TARG_GROUND;
    caster->mana.value = caster->mana.max_value = 500;
    edict_t *foes[2];
    FOR_LOOP(i, 2) {
        edict_t *u = foes[i] = alloc_test_unit(FS_SLKKey(i ? "Hamg" : "hfoo"), i ? 200 : -200, 0);
        u->s.player = 1;
        u->svflags |= SVF_MONSTER;
        u->targtype = TARG_GROUND;
        u->unit_state->defense_type = i ? 5 : 2;
        u->health.value = u->health.max_value = 500;
    }
    T_ASSERT(S_CastNoTargetSpell(caster, FS_SLKKey("AHtc")));
    T_FEQ(foes[0]->health.value, 435, .001f);
    T_FEQ(foes[1]->health.value, 454.5f, .001f);
    FOR_LOOP(i, 2) T_NOT_NULL(unit_findstatus(foes[i], FS_SLKKey("BHtc")));
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
