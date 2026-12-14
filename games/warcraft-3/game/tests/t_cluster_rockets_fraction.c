#ifdef BZ_TESTS
/*
 * t_cluster_rockets_fraction.c - Every Cluster Rockets wave deals DataA exactly, fractions included.
 *
 * 1.29.2 measured (tools/parity/probes/cluster-rockets.j; Tinker levels 1-3, Footmen and a Scout Tower in the area):
 * each of the four waves logged EVENT_UNIT_DAMAGED with exactly DataA on every unit, 11.25 / 18.75 / 27.50, the tower
 * included. The engine rounded each wave to whole points so the cast summed right: 11, 12, 11, 11 (#1991).
 */
#include "t_utils.h"

#define CRFR_START 1000u // milliseconds; level.time when the test orders
#define CRFR_LIFE 400.0f // hit points; the targets', well above every wave's damage
#define CRFR_WAVES 4u // waves; DataF 1.01 / DataB 0.25, rounded down
#define CRFR_FRAMES 60u // frames; 6 s, past the channel's end

static char const crfr_format[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\nC;Y1;X9;K\"DataC1\"\nC;Y1;X10;K\"DataD1\"\n"
    "C;Y1;X11;K\"DataE1\"\nC;Y1;X12;K\"DataF1\"\nC;Y1;X13;K\"Cost1\"\nC;Y1;X14;K\"BuffID1\"\nC;Y1;X15;K\"Dur1\"\n"
    "C;Y1;X16;K\"HeroDur1\"\n"
    "C;Y2;X1;K\"ANcs\"\nC;Y2;X2;K\"ANcs\"\nC;Y2;X3;K1\nC;Y2;X4;K\"air,ground,enemy,neutral,structure\"\nC;Y2;X5;K800\n"
    "C;Y2;X6;K200\nC;Y2;X7;K%s\nC;Y2;X8;K0.25\nC;Y2;X9;K6\nC;Y2;X10;K105\nC;Y2;X11;K1\nC;Y2;X12;K1.01\n"
    "C;Y2;X13;K70\nC;Y2;X14;K\"BNcs\"\nC;Y2;X15;K1.01\nC;Y2;X16;K1.01\nE\n";
static char const crfr_profile[] = "[ANcs]\nOrder=clusterrockets\n";
static UnitAbilities_t const crfr_spells = { .abilList = "ANcs" };
static UnitBalance_t crfr_balance = { .maxHealth = 400, .healthRegenType = "none" }; /* only the rockets change life */

static edict_t *crfr_unit(uint32_t player, float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.max_value = ent->health.value = CRFR_LIFE;
    ent->data.UnitBalance = &crfr_balance;
    ent->mana.value = ent->mana.max_value = 500.0f;
    ent->stand = unit_stand; ent->die = unit_die; unit_stand(ent);
    return ent;
}

/* Through the order and the scheduler, two enemies in the area: each wave takes DataA from each, unrounded. */
static void crfr_run(char const *data_a, float amount) {
    char slk[sizeof(crfr_format) + 16];
    slkTestData_t *rows, *old;
    edict_t *caster, *foes[2];
    float life[2];
    uint32_t hits[2] = {0};
    snprintf(slk, sizeof(slk), crfr_format, data_a);
    rows = parse_slk_string(slk), old = G_SetSLKRows("AbilityData", rows);
    reset_entities(); setup_test_world(); level.time = CRFR_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    T_ASSERT(G_TestPushAbilityConfig(crfr_profile));
    caster = crfr_unit(0, 0, 0), foes[0] = crfr_unit(1, 300, 0), foes[1] = crfr_unit(1, 300, 120);
    caster->data.UnitAbilities = &crfr_spells;
    T_ASSERT(unit_issueorder(caster, "clusterrockets", &foes[0]->s.origin2));
    FOR_LOOP(i, 2) life[i] = foes[i]->health.value;
    FOR_LOOP(f, CRFR_FRAMES) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        FOR_LOOP(i, 2) {
            if (foes[i]->health.value < life[i] - 0.01f) {
                hits[i]++;
                T_FEQ(life[i] - foes[i]->health.value, amount, 0.001f);
            }
            life[i] = foes[i]->health.value;
        }
    }
    FOR_LOOP(i, 2) {
        T_EQ(hits[i], CRFR_WAVES);
        T_FEQ(foes[i]->health.value, CRFR_LIFE - CRFR_WAVES * amount, 0.01f);
    }
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Stock level 1 (ANcs DataA1 11.25). */
TEST(wc3_cluster_rockets_fraction, stock_waves_deal_eleven_and_a_quarter) { crfr_run("11.25", 11.25f); }

/* Non-stock DataA, so the amount is read from the data and not a constant. */
TEST(wc3_cluster_rockets_fraction, authored_fraction_is_not_rounded) { crfr_run("7.4", 7.4f); }

#endif
