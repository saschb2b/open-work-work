#ifdef BZ_TESTS
#include "t_utils.h"

/* Rank two has fractional splash. Keep the primary non-stock to catch fixed damage. */
static char const acid_impact_rows[] =
    "ID;PWXL;N;EBB;Y2;X11\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Rng1\"\nC;Y1;X6;K\"Area1\"\n"
    "C;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataD1\"\n"
    "C;Y1;X10;K\"DataE1\"\nC;Y1;X11;K\"BuffID1\"\n"
    "C;Y2;X1;K\"ANab\"\nC;Y2;X2;K\"ANab\"\nC;Y2;X3;K1\n"
    "C;Y2;X4;K\"air,ground,enemy,neutral,organic\"\nC;Y2;X5;K700\nC;Y2;X6;K200\n"
    "C;Y2;X7;K15\nC;Y2;X8;K15\nC;Y2;X9;K11\nC;Y2;X10;K8.5\nC;Y2;X11;K\"BNab\"\nE\n";

/* Reverse the primary and splash target types to exercise both directions of the air boundary. */
static void acid_impact_case(bool air) {
    UnitBalance_t bal = { .healthRegenType = "none", .maxHealth = 500 };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(acid_impact_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = alloc_test_unit(FS_SLKKey("Nalc"), 0, 0);
    uint32_t const gry = FS_SLKKey("hgry"), foot = FS_SLKKey("hfoo");
    edict_t *main = alloc_test_unit(air ? gry : foot, 200, 0);
    edict_t *near = alloc_test_unit(air ? gry : foot, 200, 148);
    edict_t *other = alloc_test_unit(air ? foot : gry, 200, -148);
    edict_t *units[] = { caster, main, near, other };
    FOR_LOOP(i, 4) {
        edict_t *u = units[i];
        u->s.player = i != 0;
        u->svflags |= SVF_MONSTER;
        u->targtype = u->class_id == gry ? TARG_AIR : TARG_GROUND;
        u->data.UnitBalance = &bal;
        u->health.value = u->health.max_value = 500;
    }
    uint32_t const code = FS_SLKKey("ANab");
    caster->mana.value = caster->mana.max_value = 500;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    T_ASSERT(S_CastUnitTargetSpell(caster, code, main));
    T_FEQ(main->health.value, 500, 0.001f);
    FILTER_EDICTS(ent, ent->owner == caster && ent->movetype == MOVETYPE_FLYMISSILE) {
        ent->currentmove->endfunc(ent);
        break;
    }
    T_NOT_NULL(unit_findstatus(main, FS_SLKKey("BNab")));
    T_ASSERT(!unit_findstatus(other, FS_SLKKey("BNab")));
    FOR_LOOP(sec, 16) {
        int const ticks = MIN(sec + 1, 15);
        T_FEQ(main->health.value, 500 - ticks * 11, 0.001f);
        T_FEQ(near->health.value, 500 - ticks * 8.5f, 0.001f);
        level.time += 1000;
        level.framenum++;
        G_RunEntities();
    }
    T_FEQ(other->health.value, 500, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_spell, alchemist_acid_bomb_ground_impact) { acid_impact_case(false); }
TEST(wc3_spell, alchemist_acid_bomb_air_impact) { acid_impact_case(true); }
#endif
