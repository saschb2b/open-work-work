#ifdef BZ_TESTS

/* An order given during a morph waits for its end (issue #1474). Retail 1.29.2 (build/retail/morph.j): Demon Hunters,
 * Tinkers, Alchemists and Druids of the Claw ordered to morph, then given a `move` 0.2 s in: IssuePointOrder returned
 * true, the current order stayed the morph's, and the move was issued (EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER) only at
 * the morph's end, on the frame of its ENDCAST. The engine carried the move out at once. */

#include "t_utils.h"

#define MOW_START 1000u // milliseconds; level.time when every test orders
#define MOW_WAIT 2u // frames; 0.2 s, when the probe gave the move
#define MOW_AWAY 600.0f // world units; how far east the move goes

/* Metamorphosis (the Demon Hunter keeps its cast pose) and Bear Form (a unit's ability) as 1.29.2's rows. */
static char const mow_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AEme\"\nC;X2;K\"AEme\"\nC;X3;K1\nC;X4;K150\nC;X5;K180\nC;X6;K1.5\nC;X7;K60\nC;X8;K\"Edem\"\n"
    "C;X9;K\"Edmm\"\n"
    "C;X1;Y3;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K1\nC;X4;K25\nC;X5;K0\nC;X6;K1.45\nC;X7;K0\nC;X8;K\"edoc\"\nC;X9;K\"edcm\"\n"
    "E\n";
static char const mow_unit_ui[] =
    "ID;PWXL;N;EBB;Y5;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"Edmm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X1;K\"edoc\"\nC;Y4;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y5;X1;K\"edcm\"\nC;Y5;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const mow_unit_data[] =
    "ID;PWXL;N;EBB;Y5;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"Edmm\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\n"
    "C;Y4;X1;K\"edoc\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\n"
    "C;Y5;X1;K\"edcm\"\nC;Y5;X2;K\"ground\"\nC;Y5;X3;K\"foot\"\nE\n";
static char const mow_unit_balance[] =
    "ID;PWXL;N;EBB;Y5;X3\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"spd\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K700\nC;Y2;X3;K320\n"
    "C;Y3;X1;K\"Edmm\"\nC;Y3;X2;K700\nC;Y3;X3;K320\n"
    "C;Y4;X1;K\"edoc\"\nC;Y4;X2;K700\nC;Y4;X3;K270\n"
    "C;Y5;X1;K\"edcm\"\nC;Y5;X2;K700\nC;Y5;X3;K270\nE\n";
static char const mow_profile[] = "[AEme]\nOrder=metamorphosis\n[Abrf]\nOrder=bearform\nUnorder=unbearform\n";
static UnitAbilities_t const mow_bear = { .abilList = "Abrf" };
static char const *const mow_tables[4] = { "AbilityData", "UnitUI", "UnitData", "UnitBalance" };

typedef struct { slkTestData_t *rows[4], *old[4]; } mowFix_t;

static void mow_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* How many of `type` the unit fired since queue index `from`. */
static uint32_t mow_count(edict_t const *unit, uint32_t from, EVENTTYPE type) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        n += evt->edict == unit && evt->type == type;
    }
    return n;
}

/* A morph ordered by script from standing, a move east 0.2 s in: taken, but issued and carried out only on the frame
 * the morph's hold ends with its ENDCAST, `hold` seconds after the morph's order. */
static void mow_morph_then(uint32_t unit_id, uint32_t code, cstring_t order, float hold, cstring_t next) {
    char const *const texts[4] = { mow_abilities, mow_unit_ui, mow_unit_data, mow_unit_balance };
    uint32_t const frames = (uint32_t)ceilf(hold * 1000.0f / FRAMETIME - 0.001f);
    vec2_t const at = { MOW_AWAY, 0 };
    mowFix_t fix;
    edict_t *unit;
    uint32_t from;

    reset_entities(); setup_test_world(); level.time = MOW_START;
    FOR_LOOP(i, 4) fix.rows[i] = parse_slk_string(texts[i]), fix.old[i] = G_SetSLKRows(mow_tables[i], fix.rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(mow_profile));
    unit = alloc_test_unit(unit_id, 0, 0);
    unit->spawn_time = G_Time(); unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 300.0f; unit_stand(unit);
    unit->health.value = unit->health.max_value = 700;
    unit->mana.value = unit->mana.max_value = 500;
    if (code == MAKEFOURCC('A','b','r','f')) unit->data.UnitAbilities = &mow_bear;
    else unit->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);

    T_ASSERT(unit_issueimmediateorder(unit, order));
    mow_run(MOW_WAIT);
    from = level.events.write;
    if (strcmp(next, "smart")) T_ASSERT(unit_issueorder(unit, next, &at)); /* taken */
    else {
        G_SelectEntity(g_edicts[0].client, unit); /* the player's right click on the ground */
        T_ASSERT(S_MoveSmartClick(&g_edicts[0], &at));
    }
    T_EQ(mow_count(unit, from, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER), 0u);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId(order));
    mow_run(frames - MOW_WAIT - 1);
    T_EQ(mow_count(unit, from, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER), 0u); /* not before the morph's end */
    T_EQ(mow_count(unit, from, EVENT_PLAYER_UNIT_SPELL_ENDCAST), 0u);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId(order));
    T_ASSERT(!G_UnitIsMoving(unit)); /* nor carried out */
    mow_run(1);
    T_EQ(mow_count(unit, from, EVENT_PLAYER_UNIT_SPELL_ENDCAST), 1u);
    T_EQ(mow_count(unit, from, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER), 1u); /* on the ENDCAST's frame */
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId(next));
    T_ASSERT(G_UnitIsMoving(unit)); /* and carried out */
    mow_run(5);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId(next));

    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, 4) G_SetSLKRows(mow_tables[i], fix.old[i]), free_slk_rows(fix.rows[i]);
}

TEST(wc3_morph_order_wait, a_move_during_metamorphosis_waits_for_its_end) {
    mow_morph_then(MAKEFOURCC('E','d','e','m'), MAKEFOURCC('A','E','m','e'), "metamorphosis", 1.5f, "move");
}

TEST(wc3_morph_order_wait, a_move_during_bear_form_waits_for_its_end) {
    mow_morph_then(MAKEFOURCC('e','d','o','c'), MAKEFOURCC('A','b','r','f'), "bearform", 1.45f, "move");
}

/* The player's click walked the unit off at once (#3004). */
TEST(wc3_morph_order_wait, a_right_click_during_metamorphosis_waits_for_its_end) {
    mow_morph_then(MAKEFOURCC('E','d','e','m'), MAKEFOURCC('A','E','m','e'), "metamorphosis", 1.5f, "smart");
}

TEST(wc3_morph_order_wait, a_patrol_during_metamorphosis_waits_for_its_end) {
    mow_morph_then(MAKEFOURCC('E','d','e','m'), MAKEFOURCC('A','E','m','e'), "metamorphosis", 1.5f, "patrol");
}

TEST(wc3_morph_order_wait, an_attack_move_during_bear_form_waits_for_its_end) {
    mow_morph_then(MAKEFOURCC('e','d','o','c'), MAKEFOURCC('A','b','r','f'), "bearform", 1.45f, "attack");
}

#endif
