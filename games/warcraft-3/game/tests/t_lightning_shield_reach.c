#ifdef BZ_TESTS
/*
 * Whom Lightning Shield hurts and how often (issue #1546). tools/parity/probes/lightning-shield.j in 1.29.2: a Wand
 * of Lightning Shield (Area1 160, DataA1 20) on a Footman hurt Footmen 174 and 190 from it but not one 204 away
 * (Area1 plus the victim's collision, 31), took 10 every 0.5 s, and left a sleeping Gnoll Assassin 100 away
 * untouched. The engine hurt only units within Area1 of the carrier's centre, took DataA1 once a second, and woke
 * the sleeping creeps with it, so Lost Temple's whole centre camp fell on the caster.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "t_utils.h"

#define LSA_LIFE 400.0f // hit points; every unit's, far above the damage dealt
#define LSA_BODY 31.0f // world units; the Footman's UnitBalance collision in 1.29.2, every victim's
#define LSA_TOL 1.0f // hit points; the fixture's hfoo regenerates 0.5 a second, far below a 15 point half

/* Non-stock Area1 120 and DataA1 30, so neither the stock 160 nor 20 can pass. */
static char const lsa_slk[] =
    "ID;PWXL;N;EBB;Y2;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Dur1\"\n"
    "C;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"BuffID1\"\n"
    "C;Y2;X1;K\"Alsh\"\nC;Y2;X2;K\"Alsh\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"20\"\n"
    "C;Y2;X5;K\"120\"\nC;Y2;X6;K\"30\"\nC;Y2;X7;K\"Blsh,Blsa\"\nE\n";

static edict_t *lsa_unit(uint32_t player, float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->s.player = player, ent->svflags |= SVF_MONSTER, ent->collision = LSA_BODY, ent->stand = unit_stand;
    ent->health.value = ent->health.max_value = LSA_LIFE;
    unit_stand(ent);
    return ent;
}

/* The caster puts the shield on the carrier through the cast processor, as a Wand's use does. */
static void lsa_cast(edict_t *caster, edict_t *carrier) {
    abilityitem_t item = S_AbilityItem(FS_SLKKey("Alsh"));
    spellTarget_t target = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = carrier);
    S_AbilityMessage(caster, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &target));
}

static float lsa_lost(edict_t const *ent) { return LSA_LIFE - ent->health.value; }

TEST(wc3_lightning_shield_reach, hurts_units_whose_body_reaches_into_the_area_but_no_sleeper) {
    slkTestData_t *rows = parse_slk_string(lsa_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster, *carrier, *edge, *out, *sleeper;
    reset_entities(); setup_test_world(); level.time = 1000;
    caster = lsa_unit(0, 512, 0), carrier = lsa_unit(0, 512, 512);
    edge = lsa_unit(0, 512 + 145, 512); /* 145 <= 120 + 31: its body reaches into the area */
    out = lsa_unit(0, 512 - 160, 512); /* 160 > 151 */
    sleeper = lsa_unit(PLAYER_NEUTRAL_AGGRESSIVE, 512, 512 + 100);
    ((sleep_t *)G_AddSleep(sleeper))->can_sleep = true;
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].ps.stats[WC3_PLAYERSTATE_NO_CREEP_SLEEP] = 0;
    G_SetTimeOfDay(game.constants.duskTimeGameHours);
    G_UpdateTimeOfDay();
    ai_stand(sleeper);
    T_ASSERT(G_UnitIsSleeping(sleeper));
    lsa_cast(caster, carrier);
    T_NOT_NULL(unit_findstatus(carrier, MAKEFOURCC('B','l','s','h')));
    T_ASSERT(lsa_lost(edge) > 0.0f);
    T_FEQ(lsa_lost(out), 0.0f, 0.001f);
    T_FEQ(lsa_lost(sleeper), 0.0f, 0.001f);
    T_ASSERT(G_UnitIsSleeping(sleeper));
    T_FEQ(lsa_lost(carrier), 0.0f, 0.001f);
    G_SetTimeOfDay(12.0f);
    G_UpdateTimeOfDay();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows); reset_entities();
}

TEST(wc3_lightning_shield_reach, deals_half_its_damage_per_second_every_half_second) {
    slkTestData_t *rows = parse_slk_string(lsa_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster, *carrier, *near;
    float first;
    reset_entities(); setup_test_world(); level.time = 1000;
    caster = lsa_unit(0, 512, 0), carrier = lsa_unit(0, 512, 512), near = lsa_unit(0, 512 + 64, 512);
    lsa_cast(caster, carrier);
    first = lsa_lost(near);
    T_FEQ(first, 15.0f, 0.001f); /* DataA1 30 a second, in halves */
    /* The entity scheduler runs the shield's thinker, one 100 ms frame at a time. */
    while (G_Time() < 1400) level.time += FRAMETIME, G_RunEntities();
    T_FEQ(lsa_lost(near), first, LSA_TOL);
    while (G_Time() < 1500) level.time += FRAMETIME, G_RunEntities();
    T_FEQ(lsa_lost(near), 2.0f * first, LSA_TOL);
    while (G_Time() < 2000) level.time += FRAMETIME, G_RunEntities();
    T_FEQ(lsa_lost(near), 3.0f * first, LSA_TOL);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows); reset_entities();
}
#endif
