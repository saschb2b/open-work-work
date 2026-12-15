#ifdef BZ_TESTS

/* A morphed unit takes the order back (issue #1671). Retail 1.29.2 (tools/parity/probes/unit-morphs.j): 14 s after
 * `bearform` and `stoneform`, IssueImmediateOrder(u, "unbearform") and IssueImmediateOrder(u, "unstoneform") returned
 * true, and the Druid of the Claw and the Gargoyle took their own form again. The engine refused both orders. */

#include "t_utils.h"

#define MBK_START 1000u // milliseconds; level.time when every test orders
#define MBK_WAIT 140u // frames; 14 s, when the probe gave the order back

/* Bear Form and Stone Form as 1.29.2's AbilityData.slk has them: cost, cooldown, Dur, normal and morphed form. */
static char const mbk_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K1\nC;X4;K25\nC;X5;K0\nC;X6;K1.45\nC;X7;K0\nC;X8;K\"edoc\"\nC;X9;K\"edcm\"\n"
    "C;X1;Y3;K\"Astn\"\nC;X2;K\"Astn\"\nC;X3;K1\nC;X4;K0\nC;X5;K30\nC;X6;K0.5\nC;X7;K0.5\nC;X8;K\"ugar\"\n"
    "C;X9;K\"ugrm\"\nE\n";
static char const mbk_unit_ui[] =
    "ID;PWXL;N;EBB;Y5;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"edoc\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"edcm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X1;K\"ugar\"\nC;Y4;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y5;X1;K\"ugrm\"\nC;Y5;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const mbk_unit_data[] =
    "ID;PWXL;N;EBB;Y5;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"edoc\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"edcm\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\n"
    "C;Y4;X1;K\"ugar\"\nC;Y4;X2;K\"air\"\nC;Y4;X3;K\"fly\"\n"
    "C;Y5;X1;K\"ugrm\"\nC;Y5;X2;K\"ground\"\nC;Y5;X3;K\"\"\nE\n";
static char const mbk_unit_balance[] =
    "ID;PWXL;N;EBB;Y5;X3\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"realM\"\n"
    "C;Y2;X1;K\"edoc\"\nC;Y2;X2;K430\nC;Y2;X3;K200\n"
    "C;Y3;X1;K\"edcm\"\nC;Y3;X2;K810\nC;Y3;X3;K200\n"
    "C;Y4;X1;K\"ugar\"\nC;Y4;X2;K410\n"
    "C;Y5;X1;K\"ugrm\"\nC;Y5;X2;K410\nE\n";
/* Each form lists its morph, as 1.29.2's UnitAbilities.slk does (edoc "Abrf,Arej,...", edcm "Abrf,Ara2,...", ugar
 * "Astn", ugrm "Astn,ACmi"). */
static char const mbk_unit_abilities[] =
    "ID;PWXL;N;E\nB;X2;Y5;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"edoc\"\nC;X2;K\"Abrf\"\nC;X1;Y3;K\"edcm\"\nC;X2;K\"Abrf\"\n"
    "C;X1;Y4;K\"ugar\"\nC;X2;K\"Astn\"\nC;X1;Y5;K\"ugrm\"\nC;X2;K\"Astn\"\nE\n";
static char const mbk_profile[] =
    "[Abrf]\nOrder=bearform\nUnorder=unbearform\n[Astn]\nOrder=stoneform\nUnorder=unstoneform\n";
static char const *const mbk_tables[5] = { "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities" };

typedef struct { slkTestData_t *rows[5], *old[5]; } mbkFix_t;

static void mbk_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* A unit of `normal` ordered into `form` by `order`, then 14 s later back by `back`. */
static void mbk_morph_back(uint32_t normal, uint32_t form, cstring_t order, cstring_t back) {
    char const *const texts[5] = { mbk_abilities, mbk_unit_ui, mbk_unit_data, mbk_unit_balance, mbk_unit_abilities };
    mbkFix_t fix;
    edict_t *unit;

    reset_entities(); setup_test_world(); level.time = MBK_START;
    FOR_LOOP(i, 5) fix.rows[i] = parse_slk_string(texts[i]), fix.old[i] = G_SetSLKRows(mbk_tables[i], fix.rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(mbk_profile));
    unit = alloc_test_unit(normal, 0, 0);
    unit->spawn_time = G_Time(); unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 300.0f; unit_stand(unit);
    unit->health.value = unit->health.max_value = 400;
    unit->mana.value = unit->mana.max_value = 200;

    T_ASSERT(unit_issueimmediateorder(unit, order));
    mbk_run(MBK_WAIT);
    T_EQ(unit->class_id, form);
    T_ASSERT(unit_issueimmediateorder(unit, back));
    mbk_run(20);
    T_EQ(unit->class_id, normal);

    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, 5) G_SetSLKRows(mbk_tables[i], fix.old[i]), free_slk_rows(fix.rows[i]);
}

#include "creep_morph_orders.inc"

TEST(wc3_morph_back, bear_form_takes_unbearform) {
    mbk_morph_back(MAKEFOURCC('e','d','o','c'), MAKEFOURCC('e','d','c','m'), "bearform", "unbearform");
}

TEST(wc3_morph_back, stone_form_takes_unstoneform) {
    mbk_morph_back(MAKEFOURCC('u','g','a','r'), MAKEFOURCC('u','g','r','m'), "stoneform", "unstoneform");
}

#endif
