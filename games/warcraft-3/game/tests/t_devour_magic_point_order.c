#ifdef BZ_TESTS
/*
 * t_devour_magic_point_order.c - a script's Devour Magic point order (#1700).
 *
 * 1.29.2 takes IssuePointOrder(destroyer, "devourmagic", x, y) at an enemy Footman's point 250 away and casts
 * (tools/parity/probes/unit-dispel.j, rows devour). It was refused here while the order name was bound to no ability:
 * Devour Magic's profile names no Order. f9ae1224b (#1741) bound it to Advm in the order table for the unit form;
 * this holds the point form, which takes the same order through G_IssuePointOrderById.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define DMP_GAP 250.0f // world units; the probe's Footman, inside Rng1 so the order casts without walking

/* Devour Magic with a non-stock Rng1 and Area1; stock-shaped targs and no Order in its profile. */
static char const dmp_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataE1\"\n"
    "C;X1;Y2;K\"Advm\"\nC;X2;K\"Advm\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln,tree\"\nC;X5;K0\nC;X6;K400\n"
    "C;X7;K175\nC;X8;K91\n"
    "E\n";

static char const dmp_profile[] = "[Advm]\nButtonpos=0,2\n";

/* "devourmagic" at a point inside Rng1 is taken and becomes the Destroyer's order. */
TEST(wc3_devour_magic_point_order, devourmagic_at_a_point_is_taken) {
    static UnitAbilities_t const skills = { .abilList = "Advm" };
    static UnitData_t const data = { .castPoint = 0.5f }; /* a cast point: a cast over at once ends its order inside the call (#3065) */
    slkTestData_t *rows = parse_slk_string(dmp_abilities), *old = G_SetSLKRows("AbilityData", rows);
    vec2_t const point = { DMP_GAP, 0 };
    edict_t *caster;
    T_ASSERT(G_TestPushAbilityConfig(dmp_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    caster = alloc_test_unit(MAKEFOURCC('u','b','s','p'), 0, 0);
    caster->s.player = 0; caster->svflags |= SVF_MONSTER; caster->targtype = TARG_AIR;
    caster->stand = unit_stand; caster->think = monster_think; caster->movetype = MOVETYPE_STEP;
    caster->data.UnitAbilities = &skills;
    caster->data.UnitData = &data;
    caster->mana.value = caster->mana.max_value = 500;
    gi.LinkEntity(caster); caster->stand(caster);
    T_EQ(G_OrderId("devourmagic"), 852536u);
    T_ASSERT(G_IssuePointOrderById(caster, G_OrderId("devourmagic"), &point));
    T_EQ(G_GetCurrentOrderId(caster), 852536u);
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
