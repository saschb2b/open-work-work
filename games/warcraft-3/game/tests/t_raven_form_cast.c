#ifdef BZ_TESTS

/* Storm Crow Form as a cast: its cost, its research, and when the type changes (issues #1689, #1718, #1670).
 * Retail 1.29.2 (the discovery sweep's unit-morphs.j and unit-mana-regen.j, GetUnitTypeId read every 0.1 s):
 * - ravenform, a takeoff, turned the Druid of the Talon at once and took Cost1 50 mana (200 to 152 at 1.1 s);
 * - unravenform, a landing, turned it back after 1.7 s reads (DataD 1 + Dur 0.6) and took 50 again (170 to 122);
 * - a Druid whose owner lacked Redt stayed a Druid of the Talon with its mana.
 * The engine took no mana, turned both ways at once, and its unresearched Druid was gone afterwards. */

#include "t_utils.h"

#define RFC_START 1000u // milliseconds; level.time when every test orders
#define RFC_FRAMES 25u // frames; 2.5 s, past the 1.6 s landing
#define RFC_MANA 200.0f // mana; the probe's Druid at half of its 400

static char const rfc_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"checkDep\"\nC;X5;K\"Cost1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"DataD1\"\nC;X11;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Arav\"\nC;X2;K\"Arav\"\nC;X3;K1\nC;X4;K1\nC;X5;K50\nC;X6;K0.6\nC;X7;K\"edot\"\nC;X8;K5\nC;X9;K1\n"
    "C;X10;K1\nC;X11;K\"edtm\"\nE\n";
static char const rfc_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"edot\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"edtm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const rfc_unit_data[] =
    "ID;PWXL;N;EBB;Y3;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"edot\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"edtm\"\nC;Y3;X2;K\"air\"\nC;Y3;X3;K\"fly\"\nE\n";
static char const rfc_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X5\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"realM\"\n"
    "C;Y1;X4;K\"regenMana\"\nC;Y1;X5;K\"upgrades\"\n"
    "C;Y2;X1;K\"edot\"\nC;Y2;X2;K380\nC;Y2;X3;K400\nC;Y2;X4;K0\nC;Y2;X5;K\"Redt\"\n"
    "C;Y3;X1;K\"edtm\"\nC;Y3;X2;K380\nC;Y3;X3;K400\nC;Y3;X4;K0\nC;Y3;X5;K\"Redt\"\nE\n";
static char const rfc_unit_abilities[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"edot\"\nC;X2;K\"Arav\"\nC;X1;Y3;K\"edtm\"\nC;X2;K\"Arav\"\nE\n";
static char const rfc_upgrades[] =
    "ID;PWXL;N;E\nB;X3;Y2;D0\nC;X1;Y1;K\"upgradeid\"\nC;X2;K\"class\"\nC;X3;K\"maxlevel\"\n"
    "C;X1;Y2;K\"Redt\"\nC;X2;K\"caster\"\nC;X3;K2\nE\n";
static char const rfc_profile[] = "[Arav]\nOrder=ravenform\nUnorder=unravenform\n";
#define RFC_TABLES 6 // the SLK tables Storm Crow Form reads, each with its fixture text
static char const *const rfc_tables[RFC_TABLES] = {
    "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities", "UpgradeData"
};

typedef struct { slkTestData_t *rows[RFC_TABLES], *old[RFC_TABLES]; } rfcFix_t;

/* Player 0's Druid of the Talon at RFC_MANA, its owner having Redt `redt` (Storm Crow Form needs 1). */
static edict_t *rfc_begin(rfcFix_t *fix, int32_t redt) {
    char const *const texts[RFC_TABLES] = {
        rfc_abilities, rfc_unit_ui, rfc_unit_data, rfc_unit_balance, rfc_unit_abilities, rfc_upgrades
    };
    gameClient_t *const owner = &game.clients[0];
    edict_t *unit;

    reset_entities(); setup_test_world(); level.time = RFC_START;
    FOR_LOOP(i, RFC_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(rfc_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(rfc_profile));
    owner->ps.number = 0;
    memset(owner->tech, 0, sizeof(owner->tech));
    G_SetPlayerTechMaxAllowed(owner, MAKEFOURCC('R','e','d','t'), 2);
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','e','d','t'), redt);
    unit = alloc_test_unit(MAKEFOURCC('e','d','o','t'), 0, 0);
    unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    SP_SpawnUnit(unit);
    unit_stand(unit);
    unit->mana.value = RFC_MANA;
    return unit;
}

static void rfc_end(rfcFix_t *fix) {
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','e','d','t'), 0);
    G_SetPlayerTechMaxAllowed(&game.clients[0], MAKEFOURCC('R','e','d','t'), -1);
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, RFC_TABLES) G_SetSLKRows(rfc_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* The frame after `order` at which `unit` first is `to` and stays it to RFC_FRAMES; RFC_FRAMES + 1 if never. */
static uint32_t rfc_change_frame(edict_t *unit, cstring_t order, uint32_t to) {
    uint32_t const from = unit->class_id;
    uint32_t frame = RFC_FRAMES + 1;
    T_ASSERT(unit_issueimmediateorder(unit, order));
    if (unit->class_id == to) frame = 0;
    for (uint32_t i = 1; i <= RFC_FRAMES; i++) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        if (frame <= RFC_FRAMES) T_EQ(unit->class_id, to);
        else if (unit->class_id == to) frame = i;
        else T_EQ(unit->class_id, from);
    }
    return frame;
}

#include "t_crow_autocast.inc"

TEST(wc3_raven_form_cast, takes_off_at_once_lands_after_its_delay_and_costs_both_ways) {
    rfcFix_t fix;
    edict_t *druid = rfc_begin(&fix, 1);
    T_EQ(rfc_change_frame(druid, "ravenform", MAKEFOURCC('e','d','t','m')), 0u);
    T_FEQ(druid->mana.value, RFC_MANA - 50.0f, 0.01f);
    T_EQ(rfc_change_frame(druid, "unravenform", MAKEFOURCC('e','d','o','t')), 16u);
    T_FEQ(druid->mana.value, RFC_MANA - 100.0f, 0.01f);
    rfc_end(&fix);
}

TEST(wc3_raven_form_cast, druid_without_redt_is_refused_and_stays) {
    rfcFix_t fix;
    edict_t *druid = rfc_begin(&fix, 0);
    T_ASSERT(!unit_issueimmediateorder(druid, "ravenform"));
    FOR_LOOP(i, RFC_FRAMES) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_ASSERT(druid->inuse);
    T_EQ(druid->class_id, MAKEFOURCC('e','d','o','t'));
    T_FEQ(druid->mana.value, RFC_MANA, 0.01f);
    rfc_end(&fix);
}

#endif
