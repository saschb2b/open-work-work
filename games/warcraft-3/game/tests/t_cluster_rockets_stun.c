#ifdef BZ_TESTS
/*
 * t_cluster_rockets_stun.c - A Cluster Rockets volley stuns a unit once, for Dur from the first rocket that hits it.
 *
 * 1.29.2 measured (tools/parity/probes/hero-effects-neutral2.j, round Cluster Rockets; Tinker, level 1, Dur and HeroDur
 * 1.01, DataB 0.25): the Footman's first rocket landed at 1.27 s and its stun ended by the 2.40 poll, 1.01 s later,
 * though rockets kept landing until 2.02. The engine restarted the stun with every rocket: it ran from 1.6 to 3.4,
 * the last rocket plus Dur (#1832).
 */
#include "t_utils.h"

#define CLRS_START 1000u // milliseconds; level.time when the test orders
#define CLRS_DUR 1.3f // fixture Dur1; seconds of stun, not stock 1.01, so the stun's length is read from the data
#define CLRS_WAVES 4u // waves; DataF 1.0 / DataB 0.25
#define CLRS_FRAMES 60u // frames; 6 s, past the channel's end

static char const clrs_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\nC;Y1;X9;K\"DataC1\"\nC;Y1;X10;K\"DataD1\"\n"
    "C;Y1;X11;K\"DataE1\"\nC;Y1;X12;K\"DataF1\"\nC;Y1;X13;K\"Cost1\"\nC;Y1;X14;K\"BuffID1\"\nC;Y1;X15;K\"Dur1\"\n"
    "C;Y1;X16;K\"HeroDur1\"\n"
    "C;Y2;X1;K\"ANcs\"\nC;Y2;X2;K\"ANcs\"\nC;Y2;X3;K1\nC;Y2;X4;K\"air,ground,enemy,neutral,structure\"\nC;Y2;X5;K800\n"
    "C;Y2;X6;K200\nC;Y2;X7;K10\nC;Y2;X8;K0.25\nC;Y2;X9;K6\nC;Y2;X10;K105\nC;Y2;X11;K1\nC;Y2;X12;K1.0\n"
    "C;Y2;X13;K70\nC;Y2;X14;K\"BNcs\"\nC;Y2;X15;K1.3\nC;Y2;X16;K1.3\nE\n";
static char const clrs_profile[] = "[ANcs]\nOrder=clusterrockets\n";
static UnitAbilities_t const clrs_spells = { .abilList = "ANcs" };
static UnitBalance_t clrs_balance = { .maxHealth = 400, .healthRegenType = "none" }; /* only the rockets change life */

static edict_t *clrs_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.max_value = ent->health.value = 400.0f;
    ent->data.UnitBalance = &clrs_balance;
    ent->mana.value = ent->mana.max_value = 500.0f;
    ent->stand = unit_stand; ent->die = unit_die; unit_stand(ent);
    return ent;
}

/* Through the order and the scheduler: the stun starts with the first rocket and ends Dur later, though more rockets
 * land meanwhile; every rocket still deals its damage. */
TEST(wc3_cluster_rockets_stun, one_stun_from_the_first_rocket) {
    slkTestData_t *rows = parse_slk_string(clrs_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster, *foe;
    uint32_t first = 0, last = 0, stun_on = 0, stun_off = 0, hits = 0;
    float life;
    reset_entities(); setup_test_world(); level.time = CLRS_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    T_ASSERT(G_TestPushAbilityConfig(clrs_profile));
    caster = clrs_unit(0, 0), foe = clrs_unit(1, 300);
    caster->data.UnitAbilities = &clrs_spells;
    T_ASSERT(unit_issueorder(caster, "clusterrockets", &foe->s.origin2));
    life = foe->health.value;
    FOR_LOOP(f, CLRS_FRAMES) {
        bool stunned;
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        if (foe->health.value < life - 0.5f) {
            if (!hits++) first = level.time;
            last = level.time;
        }
        life = foe->health.value;
        stunned = unit_hasstatusstate(foe, WC3_STATUS_STATE_STUNNED);
        if (stunned) T_ASSERT(unit_findstatus(foe, MAKEFOURCC('B','N','c','s'))->source == caster); /* who closes it (#3368) */
        if (stunned && !stun_on) stun_on = level.time;
        if (!stunned && stun_on && !stun_off) stun_off = level.time;
    }
    T_EQ(hits, CLRS_WAVES);
    T_ASSERT(last > first);
    T_EQ(stun_on, first);
    /* Dur from the first rocket, on the first frame at or after it; the last rocket would end it later */
    T_ASSERT(stun_off >= first + (uint32_t)(CLRS_DUR * 1000.0f) && stun_off < first + (uint32_t)(CLRS_DUR * 1000.0f) + FRAMETIME);
    T_ASSERT(stun_off < last + (uint32_t)(CLRS_DUR * 1000.0f));
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
