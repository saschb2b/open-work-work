#ifdef BZ_TESTS

/* When a unit morph changes the unit's type (issue #1670). Retail 1.29.2 (the discovery sweep's unit-morphs.j,
 * GetUnitTypeId read every 0.1 s after IssueImmediateOrder): Bear Form both ways and Burrow both ways after 1.5 s, their
 * Dur 1.45; stoneform, a landing, after 1.1 s, its Landing Delay Time (DataD 0.5) and Dur (0.5); unstoneform, a takeoff,
 * at the first read. The engine changed the type at the order for all of them. */

#include "t_utils.h"

#define MTI_START 1000u // milliseconds; level.time when every test orders
#define MTI_FRAMES 25u // frames; 2.5 s, past every morph

/* The three morphs as 1.29.2's AbilityData.slk has them: cost, cooldown, Dur, normal form, Altitude Adjustment
 * Duration (DataC), Landing Delay Time (DataD) and morphed form. */
static char const mti_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K1\nC;X4;K25\nC;X5;K0\nC;X6;K1.45\nC;X7;K\"edoc\"\nC;X8;K0\nC;X9;K0\n"
    "C;X10;K\"edcm\"\n"
    "C;X1;Y3;K\"Abur\"\nC;X2;K\"Abur\"\nC;X3;K1\nC;X4;K0\nC;X5;K0\nC;X6;K1.45\nC;X7;K\"ucry\"\nC;X8;K0\nC;X9;K0\n"
    "C;X10;K\"ucrm\"\n"
    "C;X1;Y4;K\"Astn\"\nC;X2;K\"Astn\"\nC;X3;K1\nC;X4;K0\nC;X5;K30\nC;X6;K0.5\nC;X7;K\"ugar\"\nC;X8;K0.5\nC;X9;K0.5\n"
    "C;X10;K\"ugrm\"\nE\n";
static char const mti_unit_ui[] =
    "ID;PWXL;N;EBB;Y7;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"edoc\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"edcm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X1;K\"ucry\"\nC;Y4;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y5;X1;K\"ucrm\"\nC;Y5;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y6;X1;K\"ugar\"\nC;Y6;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y7;X1;K\"ugrm\"\nC;Y7;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const mti_unit_data[] =
    "ID;PWXL;N;EBB;Y7;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"edoc\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"edcm\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\n"
    "C;Y4;X1;K\"ucry\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\n"
    "C;Y5;X1;K\"ucrm\"\nC;Y5;X2;K\"ground\"\nC;Y5;X3;K\"\"\n"
    "C;Y6;X1;K\"ugar\"\nC;Y6;X2;K\"air\"\nC;Y6;X3;K\"fly\"\n"
    "C;Y7;X1;K\"ugrm\"\nC;Y7;X2;K\"ground\"\nC;Y7;X3;K\"\"\nE\n";
static char const mti_unit_balance[] =
    "ID;PWXL;N;EBB;Y7;X3\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"realM\"\n"
    "C;Y2;X1;K\"edoc\"\nC;Y2;X2;K430\nC;Y2;X3;K200\n"
    "C;Y3;X1;K\"edcm\"\nC;Y3;X2;K810\nC;Y3;X3;K200\n"
    "C;Y4;X1;K\"ucry\"\nC;Y4;X2;K550\n"
    "C;Y5;X1;K\"ucrm\"\nC;Y5;X2;K550\n"
    "C;Y6;X1;K\"ugar\"\nC;Y6;X2;K410\n"
    "C;Y7;X1;K\"ugrm\"\nC;Y7;X2;K410\nE\n";
static char const mti_unit_abilities[] =
    "ID;PWXL;N;E\nB;X2;Y7;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"edoc\"\nC;X2;K\"Abrf\"\nC;X1;Y3;K\"edcm\"\nC;X2;K\"Abrf\"\n"
    "C;X1;Y4;K\"ucry\"\nC;X2;K\"Abur\"\nC;X1;Y5;K\"ucrm\"\nC;X2;K\"Abur\"\n"
    "C;X1;Y6;K\"ugar\"\nC;X2;K\"Astn\"\nC;X1;Y7;K\"ugrm\"\nC;X2;K\"Astn\"\nE\n";
/* 1.29.2's cast points and backswings: the Stone Form Gargoyle's 0.5 s castpt did not delay unstoneform's effect. */
static char const mti_unit_weapons[] =
    "ID;PWXL;N;EBB;Y7;X3\nC;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"castpt\"\nC;Y1;X3;K\"castbsw\"\n"
    "C;Y2;X1;K\"edoc\"\nC;Y2;X2;K0.5\nC;Y2;X3;K1.17\n"
    "C;Y3;X1;K\"edcm\"\nC;Y3;X2;K0.3\nC;Y3;X3;K0.51\n"
    "C;Y4;X1;K\"ucry\"\nC;Y4;X2;K0\nC;Y4;X3;K0.51\n"
    "C;Y5;X1;K\"ucrm\"\nC;Y5;X2;K0\nC;Y5;X3;K0.51\n"
    "C;Y6;X1;K\"ugar\"\nC;Y6;X2;K0\nC;Y6;X3;K0.51\n"
    "C;Y7;X1;K\"ugrm\"\nC;Y7;X2;K0.5\nC;Y7;X3;K0.51\nE\n";
static char const mti_profile[] = "[Abrf]\nOrder=bearform\nUnorder=unbearform\n[Abur]\nOrder=burrow\nUnorder=unburrow\n"
    "[Astn]\nOrder=stoneform\nUnorder=unstoneform\n";
#define MTI_TABLES 6 // the SLK tables a morph reads, each with its fixture text
static char const *const mti_tables[MTI_TABLES] = {
    "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities", "UnitWeapons"
};

/* Burrow is The Frozen Throne's, unlocked by Rubu. */
static cstring_t mti_cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "fs_expansion") ? "1" : fallback; }

/* The frame after the order at which a unit of `from`, ordered `order`, first is `to` and stays it to MTI_FRAMES;
 * MTI_FRAMES + 1 if never. */
static uint32_t mti_change_frame(uint32_t from, uint32_t to, cstring_t order) {
    char const *const texts[MTI_TABLES] = {
        mti_abilities, mti_unit_ui, mti_unit_data, mti_unit_balance, mti_unit_abilities, mti_unit_weapons
    };
    cstring_t (*const cvar)(cstring_t, cstring_t) = gi.CvarString;
    gameClient_t *const owner = &game.clients[0];
    slkTestData_t *rows[MTI_TABLES], *old[MTI_TABLES];
    uint32_t frame = MTI_FRAMES + 1;
    edict_t *unit;

    reset_entities(); setup_test_world(); level.time = MTI_START;
    FOR_LOOP(i, MTI_TABLES) rows[i] = parse_slk_string(texts[i]), old[i] = G_SetSLKRows(mti_tables[i], rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(mti_profile));
    owner->ps.number = 0;
    gi.CvarString = mti_cvar;
    G_SetPlayerTechMaxAllowed(owner, MAKEFOURCC('R','u','b','u'), 1);
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','u','b','u'), 1);
    unit = alloc_test_unit(from, 0, 0);
    G_BindEntityData(unit); /* the fixture's rows, castpt included, not the test unit's stand-in weapons */
    unit->spawn_time = G_Time(); unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 300.0f; unit_stand(unit);
    unit->mana.value = unit->mana.max_value = 200;
    T_ASSERT(unit_issueimmediateorder(unit, order));
    if (unit->class_id == to) frame = 0;
    for (uint32_t i = 1; i <= MTI_FRAMES; i++) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        if (frame <= MTI_FRAMES) T_EQ(unit->class_id, to); /* and the new form from then on */
        else if (unit->class_id == to) frame = i;
        else T_EQ(unit->class_id, from); /* the old form until then */
    }
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','u','b','u'), 0);
    G_SetPlayerTechMaxAllowed(owner, MAKEFOURCC('R','u','b','u'), -1);
    gi.CvarString = cvar;
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, MTI_TABLES) G_SetSLKRows(mti_tables[i], old[i]), free_slk_rows(rows[i]);
    return frame;
}

TEST(wc3_morph_time, bear_form_changes_type_after_its_dur) {
    T_EQ(mti_change_frame(MAKEFOURCC('e','d','o','c'), MAKEFOURCC('e','d','c','m'), "bearform"), 15u);
    T_EQ(mti_change_frame(MAKEFOURCC('e','d','c','m'), MAKEFOURCC('e','d','o','c'), "unbearform"), 15u);
}

TEST(wc3_morph_time, burrow_changes_type_after_its_dur) {
    T_EQ(mti_change_frame(MAKEFOURCC('u','c','r','y'), MAKEFOURCC('u','c','r','m'), "burrow"), 15u);
    T_EQ(mti_change_frame(MAKEFOURCC('u','c','r','m'), MAKEFOURCC('u','c','r','y'), "unburrow"), 15u);
}

/* A landing waits its Landing Delay Time and Dur, 1.0 s (retail's 0.1 s reads saw it at 1.1 s); a takeoff is at once. */
TEST(wc3_morph_time, stone_form_lands_then_changes_and_takes_off_at_once) {
    T_EQ(mti_change_frame(MAKEFOURCC('u','g','a','r'), MAKEFOURCC('u','g','r','m'), "stoneform"), 10u);
    T_EQ(mti_change_frame(MAKEFOURCC('u','g','r','m'), MAKEFOURCC('u','g','a','r'), "unstoneform"), 0u);
}

#endif
