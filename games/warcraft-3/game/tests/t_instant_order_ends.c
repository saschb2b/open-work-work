#ifdef BZ_TESTS

/* An instant spell's order is over when the order call returns (issue #1378). Retail 1.29.2 (hero probes
 * build/retail/heroprobe.py human, orc): GetUnitCurrentOrder read nothing right after IssueImmediateOrder for Avatar,
 * Wind Walk and Bladestorm, and still nothing 3 s later, standing, moving and attacking alike. The engine took the
 * spell's order as the unit's current order after the cast had already ended, and kept it. */

#include "test.h"
#include "../skills/s_skills.h"

#define IOE_START 1000u // milliseconds; level.time when every test orders
#define IOE_FRAMES 30u // frames; 3 s, when the probe read the order again

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Avatar rank 1 as 1.29.2 has it: 25 mana, 180 s cooldown, 15 s, +5 armor, +500 life, +20 damage. */
static char const ioe_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\n"
    "C;X1;Y2;K\"AHav\"\nC;X2;K\"AHav\"\nC;X3;K1\nC;X4;K25\nC;X5;K180\nC;X6;K15\nC;X7;K5\nC;X8;K500\nC;X9;K20\n"
    "E\n";

static void ioe_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* A Paladin with Avatar, standing or first ordered to walk east, casts it by script: no current order right after,
 * and none 3 s later. */
static void ioe_avatar(bool walking) {
    slkTestData_t *rows = parse_slk_string(ioe_abilities), *old;
    vec2_t const east = { 600.0f, 0.0f };
    edict_t *pal;

    reset_entities(); setup_test_world(); level.time = IOE_START;
    old = G_SetSLKRows("AbilityData", rows);
    pal = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    pal->svflags |= SVF_MONSTER; pal->s.player = 0; pal->targtype = TARG_GROUND;
    pal->movetype = MOVETYPE_STEP; pal->unitinfo.MoveSpeed = 270.0f;
    pal->stand = unit_stand; pal->die = unit_die; unit_stand(pal);
    pal->health.value = pal->health.max_value = 650;
    pal->mana.value = pal->mana.max_value = 100;
    pal->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','a','v'), .level = 1);
    if (walking) {
        T_ASSERT(unit_issueorder(pal, "move", &east));
        T_EQ(G_GetCurrentOrderId(pal), G_OrderId("move"));
    }
    T_ASSERT(unit_issueimmediateorder(pal, "avatar"));
    T_ASSERT(pal->mana.value < pal->mana.max_value); /* it took */
    T_EQ(G_GetCurrentOrderId(pal), 0u);
    ioe_run(IOE_FRAMES);
    T_EQ(G_GetCurrentOrderId(pal), 0u);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_instant_order_ends, a_standing_caster_has_no_order_after_avatar) { ioe_avatar(false); }
TEST(wc3_instant_order_ends, a_walking_caster_has_no_order_after_avatar) { ioe_avatar(true); }

#endif
