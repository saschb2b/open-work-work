#ifdef BZ_TESTS

/* Who Lightning Shield's damage comes from and whose row it reads. tools/parity/probes/lightning-shield-sleep.j in
 * 1.29.2: GetEventDamageSource named the Footman carrying a Wand of Lightning Shield's shield, not the Paladin who
 * used the wand. The engine credited the caster, and read Alsh's Area1 and DataA1 whatever alias was cast (the
 * wand's AIls, a creep's ACls), so a map changing AIls alone changed nothing. */

#include "t_utils.h"

#define LSS_AREA 150.0f // map units; the fixture's AIls Area1, with no Alsh row, so only AIls's row can answer
#define LSS_TICK 15.0f  // hit points; half of the fixture's DataA1 (30), dealt as the buff lands

static edict_t *lss_killer;

static void lss_die(edict_t *self, edict_t *attacker) { (void)self; lss_killer = attacker; }

static edict_t *lss_unit(float x, float y, uint32_t player) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->collision = 16.0f; ent->stand = unit_stand; ent->die = unit_die;
    ent->health.value = ent->health.max_value = 1000.0f;
    unit_stand(ent); gi.LinkEntity(ent);
    return ent;
}

TEST(wc3_lightning_shield_source, carrier_deals_the_cast_alias_damage) {
    char const slk[] =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Dur1\"\n"
        "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AIls\"\nC;Y2;X2;K\"Alsh\"\nC;Y2;X3;K\"ground,friend,enemy,neutral\"\nC;Y2;X4;K\"20\"\n"
        "C;Y2;X5;K\"30\"\nC;Y2;X6;K\"150\"\nC;Y2;X7;K\"Blsh\"\nE\n";
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = lss_unit(2000, 0, 0), *carrier = lss_unit(0, 0, 0);
    edict_t *near = lss_unit(LSS_AREA, 0, 1), *weak = lss_unit(0, -100, 1);
    abilityitem_t item = S_AbilityItem(FS_SLKKey("AIls"));
    spellTarget_t st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = carrier);
    weak->health.value = 10.0f; weak->die = lss_die; lss_killer = NULL;
    S_AbilityMessage(caster, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &st));
    T_ASSERT(S_UnitHasStatus(carrier, MAKEFOURCC('B','l','s','h')));
    T_FEQ(1000.0f - near->health.value, LSS_TICK, 0.001f); /* AIls's Area1 and DataA1, with no Alsh row at all */
    T_ASSERT(lss_killer == carrier);                        /* the shielded unit, not the caster */
    T_FEQ(caster->health.value, 1000.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
