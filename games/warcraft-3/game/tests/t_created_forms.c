#ifdef BZ_TESTS

/* Units created in the second form of an ability, and how long Naga take to submerge (#3213). Retail 1.29.2
 * (tools/parity/probes/input-created-forms.j on dry ground and input-created-water.j in deep water): a burrowed, a
 * submerged and a stone form CreateUnit made stood in its Alternate clips from birth, a submerged one was invisible to
 * enemies, and the orders back were taken, `unsubmerge` in deep water alone. Ours stood above the ground, everyone saw
 * the Naga and `unsubmerge` was refused. An ordered Naga changed its type at the end of its row's Dur (0.67 s for the
 * Myrmidon) both ways, became invisible then, and visible as soon as it was told to surface. Ours waited the cast
 * point and changed at the effect. */

#include "t_utils.h"

#define CFM_START 1000u // milliseconds; level.time when every test begins
#define CFM_ENEMY 1u // player; the one that looks at player 0's units

static char const cfm_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Dur1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataC1\"\n"
    "C;X7;K\"DataD1\"\nC;X8;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abur\"\nC;X2;K\"Abur\"\nC;X3;K1\nC;X4;K1.45\nC;X5;K\"ucry\"\nC;X6;K0\nC;X7;K0\nC;X8;K\"ucrm\"\n"
    "C;X1;Y3;K\"Asb1\"\nC;X2;K\"ANsu\"\nC;X3;K1\nC;X4;K0.67\nC;X5;K\"nmyr\"\nC;X6;K0\nC;X7;K0\nC;X8;K\"nmys\"\n"
    "C;X1;Y4;K\"Astn\"\nC;X2;K\"Astn\"\nC;X3;K1\nC;X4;K0.5\nC;X5;K\"ugar\"\nC;X6;K0.5\nC;X7;K0.5\nC;X8;K\"ugrm\"\n"
    "C;X1;Y5;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K1\nC;X4;K1.45\nC;X5;K\"edoc\"\nC;X6;K0\nC;X7;K0\nC;X8;K\"edcm\"\nE\n";
static char const cfm_unit_ui[] =
    "ID;PWXL;N;EBB;Y9;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"ucry\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"ucrm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X1;K\"nmyr\"\nC;Y4;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y5;X1;K\"nmys\"\nC;Y5;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y6;X1;K\"ugar\"\nC;Y6;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y7;X1;K\"ugrm\"\nC;Y7;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y8;X1;K\"edoc\"\nC;Y8;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y9;X1;K\"edcm\"\nC;Y9;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const cfm_unit_data[] =
    "ID;PWXL;N;EBB;Y9;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"ucry\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"ucrm\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"\"\n"
    "C;Y4;X1;K\"nmyr\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"amph\"\n"
    "C;Y5;X1;K\"nmys\"\nC;Y5;X2;K\"ground\"\nC;Y5;X3;K\"amph\"\n"
    "C;Y6;X1;K\"ugar\"\nC;Y6;X2;K\"air\"\nC;Y6;X3;K\"fly\"\n"
    "C;Y7;X1;K\"ugrm\"\nC;Y7;X2;K\"ground\"\nC;Y7;X3;K\"\"\n"
    "C;Y8;X1;K\"edoc\"\nC;Y8;X2;K\"ground\"\nC;Y8;X3;K\"foot\"\n"
    "C;Y9;X1;K\"edcm\"\nC;Y9;X2;K\"ground\"\nC;Y9;X3;K\"foot\"\nE\n";
static char const cfm_unit_balance[] =
    "ID;PWXL;N;EBB;Y9;X2\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\n"
    "C;Y2;X1;K\"ucry\"\nC;Y2;X2;K550\nC;Y3;X1;K\"ucrm\"\nC;Y3;X2;K550\n"
    "C;Y4;X1;K\"nmyr\"\nC;Y4;X2;K850\nC;Y5;X1;K\"nmys\"\nC;Y5;X2;K850\n"
    "C;Y6;X1;K\"ugar\"\nC;Y6;X2;K410\nC;Y7;X1;K\"ugrm\"\nC;Y7;X2;K410\n"
    "C;Y8;X1;K\"edoc\"\nC;Y8;X2;K430\nC;Y9;X1;K\"edcm\"\nC;Y9;X2;K960\nE\n";
static char const cfm_unit_abilities[] =
    "ID;PWXL;N;E\nB;X2;Y9;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"ucry\"\nC;X2;K\"Abur\"\nC;X1;Y3;K\"ucrm\"\nC;X2;K\"Abur\"\n"
    "C;X1;Y4;K\"nmyr\"\nC;X2;K\"Asb1\"\nC;X1;Y5;K\"nmys\"\nC;X2;K\"Asb1\"\n"
    "C;X1;Y6;K\"ugar\"\nC;X2;K\"Astn\"\nC;X1;Y7;K\"ugrm\"\nC;X2;K\"Astn\"\n"
    "C;X1;Y8;K\"edoc\"\nC;X2;K\"Abrf\"\nC;X1;Y9;K\"edcm\"\nC;X2;K\"Abrf\"\nE\n";
/* The stock cast points, which a unit morph skips. */
static char const cfm_unit_weapons[] =
    "ID;PWXL;N;EBB;Y3;X3\nC;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"castpt\"\nC;Y1;X3;K\"castbsw\"\n"
    "C;Y2;X1;K\"nmyr\"\nC;Y2;X2;K0.55\nC;Y2;X3;K0.51\n"
    "C;Y3;X1;K\"nmys\"\nC;Y3;X2;K0.56\nC;Y3;X3;K0.51\nE\n";
static char const cfm_profile[] = "[Abur]\nOrder=burrow\nUnorder=unburrow\n[Asb1]\nOrder=submerge\nUnorder=unsubmerge\n"
    "[Astn]\nOrder=stoneform\nUnorder=unstoneform\n[Abrf]\nOrder=bearform\nUnorder=unbearform\n";
#define CFM_TABLES 6 // the SLK tables a morph reads, each with its fixture text
static char const *const cfm_tables[CFM_TABLES] = {
    "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities", "UnitWeapons"
};
static uint8_t cfm_land[1] = { CM_PATHING_UNSWIMMABLE }, cfm_deep[1] = { CM_PATHING_UNWALKABLE };

typedef struct { slkTestData_t *rows[CFM_TABLES], *old[CFM_TABLES]; cstring_t (*cvar)(cstring_t, cstring_t); } cfmFix_t;

/* Burrow is The Frozen Throne's, unlocked by Rubu. */
static cstring_t cfm_cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "fs_expansion") ? "1" : fallback; }

/* Player 0's new unit of `type` on land or in deep water, as CreateUnit leaves it; player 1 is its enemy. */
static edict_t *cfm_begin(cfmFix_t *fix, uint32_t type, uint8_t *ground) {
    char const *const texts[CFM_TABLES] = {
        cfm_abilities, cfm_unit_ui, cfm_unit_data, cfm_unit_balance, cfm_unit_abilities, cfm_unit_weapons
    };
    gameClient_t *const owner = &game.clients[0];
    edict_t *unit;

    reset_entities(); setup_test_world(); level.time = CFM_START;
    CM_SetupTestPathmap(1, 1, ground);
    FOR_LOOP(i, CFM_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(cfm_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(cfm_profile));
    owner->ps.number = 0;
    fix->cvar = gi.CvarString, gi.CvarString = cfm_cvar;
    G_SetPlayerTechMaxAllowed(owner, MAKEFOURCC('R','u','b','u'), 1);
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','u','b','u'), 1);
    unit = alloc_test_unit(type, 0.5f, 0.5f);
    unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    SP_SpawnUnit(unit);
    unit_stand(unit);
    return unit;
}

static void cfm_end(cfmFix_t *fix) {
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','u','b','u'), 0);
    G_SetPlayerTechMaxAllowed(&game.clients[0], MAKEFOURCC('R','u','b','u'), -1);
    gi.CvarString = fix->cvar;
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, CFM_TABLES) G_SetSLKRows(cfm_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

static void cfm_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

TEST(wc3_created_forms, a_second_form_stands_in_its_alternate_clips_from_birth) {
    /* Deep water, where the Naga swim too: what the tags are, the order back and the tags and the type it leaves. */
    static struct { uint32_t type; cstring_t tags, back, after; uint32_t first; } const rows[] = {
        { MAKEFOURCC('u','c','r','m'), "alternate", "unburrow", "", MAKEFOURCC('u','c','r','y') },
        { MAKEFOURCC('n','m','y','s'), "alternate,swim", "unsubmerge", "swim", MAKEFOURCC('n','m','y','r') },
        { MAKEFOURCC('u','g','r','m'), "alternate", "unstoneform", "", MAKEFOURCC('u','g','a','r') },
        { MAKEFOURCC('e','d','c','m'), "alternate", "unbearform", "", MAKEFOURCC('e','d','o','c') }, /* #3221 */
        { MAKEFOURCC('e','d','o','c'), "", NULL, "", 0 },
        { MAKEFOURCC('u','c','r','y'), "", NULL, "", 0 },
        { MAKEFOURCC('n','m','y','r'), "swim", NULL, "", 0 },
        { MAKEFOURCC('u','g','a','r'), "", NULL, "", 0 },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        cfmFix_t fix;
        edict_t *const unit = cfm_begin(&fix, rows[i].type, cfm_deep);
        T_STREQ(unit->animation_props, rows[i].tags);
        if (rows[i].back) {
            T_ASSERT(unit_issueimmediateorder(unit, rows[i].back));
            cfm_run(20); /* 2 s, past every morph */
            T_EQ(unit->class_id, rows[i].first);
            T_STREQ(unit->animation_props, rows[i].after);
        }
        cfm_end(&fix);
    }
}

TEST(wc3_created_forms, a_created_submerged_naga_is_invisible_and_surfaces_in_deep_water_alone) {
    cfmFix_t fix;
    edict_t *naga = cfm_begin(&fix, MAKEFOURCC('n','m','y','s'), cfm_land);
    T_ASSERT(S_UnitIsInvisibleToPlayer(naga, CFM_ENEMY));
    T_ASSERT(!S_UnitIsInvisibleToPlayer(naga, 0)); /* its owner sees it */
    T_ASSERT(!unit_issueimmediateorder(naga, "unsubmerge"));
    T_ASSERT(S_UnitIsInvisibleToPlayer(naga, CFM_ENEMY));
    cfm_end(&fix);
}

TEST(wc3_created_forms, naga_change_their_type_after_dur_and_show_as_they_surface) {
    cfmFix_t fix;
    edict_t *naga = cfm_begin(&fix, MAKEFOURCC('n','m','y','r'), cfm_deep);
    T_ASSERT(unit_issueimmediateorder(naga, "submerge"));
    cfm_run(6);
    T_EQ(naga->class_id, MAKEFOURCC('n','m','y','r'));
    T_ASSERT(!S_UnitIsInvisibleToPlayer(naga, CFM_ENEMY)); /* not while it dives */
    cfm_run(1);
    T_EQ(naga->class_id, MAKEFOURCC('n','m','y','s'));
    T_ASSERT(S_UnitIsInvisibleToPlayer(naga, CFM_ENEMY));
    T_EQ(G_GetCurrentOrderId(naga), 0u);
    cfm_run(10);
    T_ASSERT(unit_issueimmediateorder(naga, "unsubmerge"));
    T_ASSERT(!S_UnitIsInvisibleToPlayer(naga, CFM_ENEMY)); /* from the order on */
    cfm_run(6);
    T_EQ(naga->class_id, MAKEFOURCC('n','m','y','s'));
    cfm_run(1);
    T_EQ(naga->class_id, MAKEFOURCC('n','m','y','r'));
    T_ASSERT(!S_UnitIsInvisibleToPlayer(naga, CFM_ENEMY));
    cfm_end(&fix);
}

#endif
