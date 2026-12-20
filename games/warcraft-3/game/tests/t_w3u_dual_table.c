#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "t_utils.h"

#define W3DT(a, b, c, d) MAKEFOURCC(a, b, c, d)

/* Minimal TFT-shaped SLK rows: TFT stores isbldg, collision, type, preventPlace, requirePlace, tilesets and nbrandom
 * in UnitBalance, and castpt, castbsw, impactZ, launchX/Y/Z in UnitWeapons. */
static char const w3dt_tft_balance[] =
    "ID;PWXL;N;E\nB;X13;Y6;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"spd\"\nC;X4;K\"isbldg\"\nC;X5;K\"collision\"\n"
    "C;X6;K\"type\"\nC;X7;K\"preventPlace\"\nC;X8;K\"requirePlace\"\nC;X9;K\"tilesets\"\nC;X10;K\"nbrandom\"\n"
    "C;X11;K\"bldtm\"\nC;X12;K\"goldcost\"\nC;X13;K\"lumbercost\"\n"
    "C;X1;Y2;K\"ugrv\"\nC;X2;K900\nC;X3;K0\nC;X4;K1\nC;X5;K144\nC;X6;K\"undead,Mechanical\"\n"
    "C;X7;K\"unbuildable\"\nC;X8;K\"blighted\"\nC;X9;K\"*\"\nC;X10;K1\nC;X11;K80\nC;X12;K215\nC;X13;K0\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K420\nC;X3;K270\nC;X4;K0\nC;X5;K31\nC;X6;K\"\"\n"
    "C;X7;K\"\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K20\nC;X12;K135\nC;X13;K0\n"
    "C;X1;Y4;K\"hhou\"\nC;X2;K500\nC;X3;K0\nC;X4;K1\nC;X5;K72\nC;X6;K\"Mechanical\"\n"
    "C;X7;K\"unbuildable\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K1\nC;X12;K0\nC;X13;K0\n"
    "C;X1;Y5;K\"hpea\"\nC;X2;K220\nC;X3;K190\nC;X4;K0\nC;X5;K16\nC;X6;K\"Peon\"\n"
    "C;X7;K\"\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K15\nC;X12;K75\nC;X13;K0\n"
    "C;X1;Y6;K\"earc\"\nC;X2;K245\nC;X3;K270\nC;X4;K0\nC;X5;K16\nC;X6;K\"\"\n"
    "C;X7;K\"\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K20\nC;X12;K130\nC;X13;K10\nE\n";

static char const w3dt_tft_data[] =
    "ID;PWXL;N;E\nB;X7;Y6;D0\n"
    "C;X1;Y1;K\"unitID\"\nC;X2;K\"movetp\"\nC;X3;K\"turnRate\"\nC;X4;K\"pathTex\"\nC;X5;K\"race\"\nC;X6;K\"targType\"\nC;X7;K\"propWin\"\n"
    "C;X1;Y2;K\"ugrv\"\nC;X2;K\"_\"\nC;X3;K0\nC;X4;K\"PathTextures\\\\12x12Simple.tga\"\nC;X5;K\"undead\"\nC;X6;K\"structure\"\nC;X7;K60\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K\"foot\"\nC;X3;K0.6\nC;X4;K\"_\"\nC;X5;K\"human\"\nC;X6;K\"ground\"\nC;X7;K60\n"
    "C;X1;Y4;K\"hhou\"\nC;X2;K\"_\"\nC;X3;K0\nC;X4;K\"_\"\nC;X5;K\"human\"\nC;X6;K\"structure\"\nC;X7;K60\n"
    "C;X1;Y5;K\"hpea\"\nC;X2;K\"foot\"\nC;X3;K0.6\nC;X4;K\"_\"\nC;X5;K\"human\"\nC;X6;K\"ground\"\nC;X7;K60\n"
    "C;X1;Y6;K\"earc\"\nC;X2;K\"foot\"\nC;X3;K0.6\nC;X4;K\"_\"\nC;X5;K\"nightelf\"\nC;X6;K\"ground\"\nC;X7;K60\nE\n";

static char const w3dt_tft_ui[] =
    "ID;PWXL;N;E\nB;X2;Y6;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"ugrv\"\nC;X2;K\"buildings\\\\undead\\\\Graveyard\\\\Graveyard\"\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
    "C;X1;Y4;K\"hhou\"\nC;X2;K\"buildings\\\\human\\\\Farm\\\\Farm\"\n"
    "C;X1;Y5;K\"hpea\"\nC;X2;K\"units\\\\human\\\\Peasant\\\\Peasant\"\n"
    "C;X1;Y6;K\"earc\"\nC;X2;K\"units\\\\nightelf\\\\Archer\\\\Archer\"\nE\n";

static char const w3dt_tft_weapons[] =
    "ID;PWXL;N;E\nB;X7;Y3;D0\n"
    "C;X1;Y1;K\"serpent\"\nC;X2;K\"castpt\"\nC;X3;K\"castbsw\"\nC;X4;K\"impactZ\"\n"
    "C;X5;K\"launchX\"\nC;X6;K\"launchY\"\nC;X7;K\"launchZ\"\n"
    "C;X1;Y2;K\"earc\"\nC;X2;K0.3\nC;X3;K0.51\nC;X4;K60\nC;X5;K11\nC;X6;K62\nC;X7;K71\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K0.5\nC;X3;K0.5\nC;X4;K60\nC;X5;K0\nC;X6;K0\nC;X7;K60\nE\n";

/* RoC-shaped SLK rows: RoC stores isbldg, preventPlace, requirePlace, tilesets, nbrandom in UnitUI, and collision,
 * type, castpt, castbsw, impactZ, launchX/Y/Z in UnitData. */
static char const w3dt_roc_balance[] =
    "ID;PWXL;N;E\nB;X3;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"spd\"\n"
    "C;X1;Y2;K\"ugrv\"\nC;X2;K900\nC;X3;K0\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K420\nC;X3;K270\n"
    "C;X1;Y4;K\"earc\"\nC;X2;K245\nC;X3;K270\nE\n";

static char const w3dt_roc_data[] =
    "ID;PWXL;N;E\nB;X11;Y4;D0\n"
    "C;X1;Y1;K\"unitID\"\nC;X2;K\"movetp\"\nC;X3;K\"collision\"\nC;X4;K\"type\"\n"
    "C;X5;K\"castpt\"\nC;X6;K\"castbsw\"\nC;X7;K\"impactZ\"\nC;X8;K\"launchX\"\nC;X9;K\"launchY\"\nC;X10;K\"launchZ\"\n"
    "C;X11;K\"race\"\n"
    "C;X1;Y2;K\"ugrv\"\nC;X2;K\"_\"\nC;X3;K144\nC;X4;K\"undead,Mechanical\"\n"
    "C;X5;K0.4\nC;X6;K0.6\nC;X7;K50\nC;X8;K5\nC;X9;K20\nC;X10;K30\nC;X11;K\"undead\"\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K\"foot\"\nC;X3;K31\nC;X4;K\"\"\n"
    "C;X5;K0.5\nC;X6;K0.5\nC;X7;K60\nC;X8;K0\nC;X9;K0\nC;X10;K60\nC;X11;K\"human\"\n"
    "C;X1;Y4;K\"earc\"\nC;X2;K\"foot\"\nC;X3;K16\nC;X4;K\"\"\n"
    "C;X5;K0.3\nC;X6;K0.51\nC;X7;K60\nC;X8;K11\nC;X9;K62\nC;X10;K71\nC;X11;K\"nightelf\"\nE\n";

static char const w3dt_roc_ui[] =
    "ID;PWXL;N;E\nB;X6;Y4;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"preventPlace\"\nC;X4;K\"requirePlace\"\n"
    "C;X5;K\"tilesets\"\nC;X6;K\"nbrandom\"\n"
    "C;X1;Y2;K\"ugrv\"\nC;X2;K1\nC;X3;K\"unbuildable\"\nC;X4;K\"blighted\"\nC;X5;K\"*\"\nC;X6;K1\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K0\nC;X3;K\"\"\nC;X4;K\"\"\nC;X5;K\"*\"\nC;X6;K0\n"
    "C;X1;Y4;K\"earc\"\nC;X2;K0\nC;X3;K\"\"\nC;X4;K\"\"\nC;X5;K\"*\"\nC;X6;K0\nE\n";

static char const w3dt_roc_weapons[] =
    "ID;PWXL;N;E\nB;X2;Y4;D0\n"
    "C;X1;Y1;K\"serpent\"\nC;X2;K\"weapsOn\"\n"
    "C;X1;Y2;K\"ugrv\"\nC;X2;K0\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K1\n"
    "C;X1;Y4;K\"earc\"\nC;X2;K1\nE\n";

typedef struct {
    slkTestData_t *bal, *dat, *ui, *wpn;
} w3dtSavedSlk_t;

static w3dtSavedSlk_t w3dt_install_slk(cstring_t bal, cstring_t dat, cstring_t ui, cstring_t wpn) {
    return (w3dtSavedSlk_t){
        .bal = G_SetSLKRows("UnitBalance", parse_slk_string(bal)),
        .dat = G_SetSLKRows("UnitData", parse_slk_string(dat)),
        .ui = G_SetSLKRows("UnitUI", parse_slk_string(ui)),
        .wpn = G_SetSLKRows("UnitWeapons", parse_slk_string(wpn)),
    };
}

static void w3dt_step(uint32_t ticks) {
    FOR_LOOP(i, ticks) {
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static edict_t *w3dt_find_unit(uint32_t class_id) {
    FILTER_EDICTS(ent, ent->inuse && (ent->svflags & SVF_MONSTER) && ent->class_id == class_id)
        return ent;
    return NULL;
}

static void w3dt_restore_slk(w3dtSavedSlk_t *s) {
    G_SetMapUnitOverrides(NULL);
    free_slk_rows(G_SetSLKRows("UnitWeapons", s->wpn));
    free_slk_rows(G_SetSLKRows("UnitUI", s->ui));
    free_slk_rows(G_SetSLKRows("UnitData", s->dat));
    free_slk_rows(G_SetSLKRows("UnitBalance", s->bal));
}

/* Issue #2796: w3u ubdg=0 on a TFT building base (ugrv) must clear both UnitBalance.isBuilding and
 * UnitUI.isBuilding so the custom unit spawns as a normal movable non-structure without a static footprint. */
TEST(wc3_w3u_dual_table, tft_building_ubdg_zero_becomes_movable_non_structure) {
    int32_t is_bldg_false = 0, speed = 270;
    float turn = 0.6f;
    unitModification_t mods_mobile[] = {
        { W3DT('u','b','d','g'), mod_int,    0, 0, &is_bldg_false },
        { W3DT('u','m','v','s'), mod_int,    0, 0, &speed },
        { W3DT('u','m','v','t'), mod_string, 0, 0, "foot" },
        { W3DT('u','m','v','r'), mod_real,   0, 0, &turn },
    };
    unitModification_t mods_still[] = {
        { W3DT('u','b','d','g'), mod_int,    0, 0, &is_bldg_false },
    };
    unitData_t custom[2] = {
        { W3DT('u','g','r','v'), W3DT('u','0','0','1'), 4, mods_mobile },
        { W3DT('u','g','r','v'), W3DT('u','0','0','2'), 1, mods_still },
    };
    mapInfo_t info = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    w3dtSavedSlk_t saved;
    edict_t *u1, *u2;

    reset_entities();
    setup_test_world();
    saved = w3dt_install_slk(w3dt_tft_balance, w3dt_tft_data, w3dt_tft_ui, w3dt_tft_weapons);
    G_SetMapUnitOverrides(&info);

    T_ASSERT(G_UnitIsBuilding(W3DT('u','g','r','v')));
    T_ASSERT(!G_UnitIsBuilding(W3DT('u','0','0','1')));
    T_ASSERT(!G_UnitIsBuilding(W3DT('u','0','0','2')));
    T_ASSERT(!G_UnitBalance(W3DT('u','0','0','1'))->isBuilding);
    T_ASSERT(!G_UnitUI(W3DT('u','0','0','1'))->isBuilding);

    u1 = SP_SpawnAtLocation(W3DT('u','0','0','1'), 0, &MAKE(vec2_t, 0.0f, 0.0f));
    u2 = SP_SpawnAtLocation(W3DT('u','0','0','2'), 0, &MAKE(vec2_t, -512.0f, 0.0f));
    T_NOT_NULL(u1);
    T_NOT_NULL(u2);

    T_ASSERT(!G_UnitIsStructure(u1));
    T_ASSERT(!(u1->s.flags & EF_BUILDING));
    T_ASSERT(!(u1->aiflags & AI_IMMOBILE));
    T_ASSERT(u1->pathtex == NULL);
    T_ASSERT(!UnitMetaBoolean(u1, W3DT('u','b','d','g')));

    T_ASSERT(!G_UnitIsStructure(u2));
    T_ASSERT(!(u2->s.flags & EF_BUILDING));
    T_ASSERT((u2->aiflags & AI_IMMOBILE) != 0); /* movetp="_" keeps it stationary */

    /* Move order must be accepted and translate u1 away from its spawn point. */
    T_ASSERT(unit_issueorder(u1, "move", &MAKE(vec2_t, 320.0f, 0.0f)));
    w3dt_step(25);
    T_ASSERT(u1->s.origin2.x > 100.0f);

    /* Attack-move order must also be accepted. */
    T_ASSERT(unit_issueorder(u1, "attack", &MAKE(vec2_t, 512.0f, 0.0f)));

    /* No static building footprint was baked at (0, 0): a walker can move across it. */
    T_ASSERT(CM_PointIsPathableForRadius(&MAKE(vec2_t, 0.0f, 0.0f), 16.0f));

    /* JASS structure predicates must agree with w3u ubdg=0 for both id and live unit. */
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'u001', 256.0, 256.0, 0.0)\n"
        "  call BJassAssert(IsUnitIdType('ugrv', UNIT_TYPE_STRUCTURE), \"stock ugrv is structure\")\n"
        "  call BJassAssert(not IsUnitIdType('u001', UNIT_TYPE_STRUCTURE), \"u001 id is not structure\")\n"
        "  call BJassAssert(not IsUnitType(u, UNIT_TYPE_STRUCTURE), \"u001 unit is not structure\")\n"
        "endfunction\n"));

    w3dt_restore_slk(&saved);
}

/* Issue #2796: w3u ubdg=1 on a normal unit (hfoo) turns it into a structure, which walks on with the unit's speed. */
TEST(wc3_w3u_dual_table, tft_unit_ubdg_one_becomes_structure) {
    int32_t is_bldg_true = 1;
    unitModification_t mods[] = {
        { W3DT('u','b','d','g'), mod_int, 0, 0, &is_bldg_true },
    };
    unitData_t custom[1] = {
        { W3DT('h','f','o','o'), W3DT('h','0','0','1'), 1, mods },
    };
    mapInfo_t info = { .num_userCreatedUnits = 1, .userCreatedUnits = custom };
    w3dtSavedSlk_t saved;
    edict_t *h1;

    reset_entities();
    setup_test_world();
    saved = w3dt_install_slk(w3dt_tft_balance, w3dt_tft_data, w3dt_tft_ui, w3dt_tft_weapons);
    G_SetMapUnitOverrides(&info);

    T_ASSERT(!G_UnitIsBuilding(W3DT('h','f','o','o')));
    T_ASSERT(G_UnitIsBuilding(W3DT('h','0','0','1')));
    T_ASSERT(G_UnitBalance(W3DT('h','0','0','1'))->isBuilding);
    T_ASSERT(G_UnitUI(W3DT('h','0','0','1'))->isBuilding);

    h1 = SP_SpawnAtLocation(W3DT('h','0','0','1'), 0, &MAKE(vec2_t, 0.0f, 0.0f));
    T_NOT_NULL(h1);
    T_ASSERT(G_UnitIsStructure(h1));
    T_ASSERT((h1->s.flags & EF_BUILDING) != 0);
    T_ASSERT(UnitMetaBoolean(h1, W3DT('u','b','d','g')));
    /* Fix (#3245): it keeps hfoo's speed, and 1.29.2's walks (moving-building.j). This asserted a refused move. */
    T_ASSERT(!(h1->aiflags & AI_IMMOBILE));
    T_ASSERT(unit_issueorder(h1, "move", &MAKE(vec2_t, 256.0f, 0.0f)));

    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'h001', 256.0, 256.0, 0.0)\n"
        "  call BJassAssert(not IsUnitIdType('hfoo', UNIT_TYPE_STRUCTURE), \"stock hfoo is not structure\")\n"
        "  call BJassAssert(IsUnitIdType('h001', UNIT_TYPE_STRUCTURE), \"h001 id is structure\")\n"
        "  call BJassAssert(IsUnitType(u, UNIT_TYPE_STRUCTURE), \"h001 unit is structure\")\n"
        "endfunction\n"));

    w3dt_restore_slk(&saved);
}

/* Retail 1.29.2 accepts IssueBuildOrderById and constructs a ubdg=0 unit when a builder lists it in Builds (ubui),
 * firing construction with IsUnitType(u, UNIT_TYPE_STRUCTURE) == false. */
TEST(wc3_w3u_dual_table, builder_ubui_can_build_ubdg_zero_custom_unit) {
    int32_t is_bldg_false = 0, speed = 270;
    float turn = 0.6f;
    unitModification_t mods_unit[] = {
        { W3DT('u','b','d','g'), mod_int,    0, 0, &is_bldg_false },
        { W3DT('u','m','v','s'), mod_int,    0, 0, &speed },
        { W3DT('u','m','v','t'), mod_string, 0, 0, "foot" },
        { W3DT('u','m','v','r'), mod_real,   0, 0, &turn },
    };
    unitModification_t mods_builder[] = {
        { W3DT('u','b','u','i'), mod_string, 0, 0, "u004,hhou" },
    };
    unitData_t custom[2] = {
        { W3DT('h','h','o','u'), W3DT('u','0','0','4'), 4, mods_unit },
        { W3DT('h','p','e','a'), W3DT('h','0','0','2'), 1, mods_builder },
    };
    mapInfo_t info = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    w3dtSavedSlk_t saved;
    gameClient_t *client;
    edict_t *builder, *built = NULL;
    vec2_t site = { 128.0f, 0.0f }, snapped = { 0 };
    char reason[128];

    reset_entities();
    setup_test_world();
    saved = w3dt_install_slk(w3dt_tft_balance, w3dt_tft_data, w3dt_tft_ui, w3dt_tft_weapons);
    G_SetMapUnitOverrides(&info);

    client = G_GetPlayerClientByNumber(0);
    T_NOT_NULL(client);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 500;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;

    builder = SP_SpawnAtLocation(W3DT('h','0','0','2'), 0, &MAKE(vec2_t, 64.0f, 0.0f));
    T_NOT_NULL(builder);

    T_ASSERT(!G_UnitIsBuilding(W3DT('u','0','0','4')));
    T_EQ(G_GetBuildCommandState(client, builder, W3DT('u','0','0','4'), reason, sizeof(reason)),
         BUILD_COMMAND_AVAILABLE);
    T_EQ(G_EvaluateBuildPlacement(builder, W3DT('u','0','0','4'), &site, &snapped), PLACE_OK);
    T_EQ(G_GetBuildCommandState(client, builder, W3DT('h','f','o','o'), reason, sizeof(reason)),
         BUILD_COMMAND_ABSENT);
    T_EQ(G_EvaluateBuildPlacement(builder, W3DT('h','f','o','o'), &site, &snapped),
         PLACE_INVALID_BUILDING);

    T_ASSERT(G_IssuePointOrderById(builder, W3DT('u','0','0','4'), &site));
    FOR_LOOP(tick, 40) {
        w3dt_step(1);
        if (!built) built = w3dt_find_unit(W3DT('u','0','0','4'));
    }
    T_NOT_NULL(built);
    if (built) {
        T_ASSERT(!G_UnitIsStructure(built));
        T_ASSERT(!(built->aiflags & AI_IMMOBILE));
    }

    w3dt_restore_slk(&saved);
}

/* Audit of all 13 RoC/TFT dual-table w3u fields: overrides (including 0/false/"") must update both tables in both
 * TFT and RoC SLK layouts so an un-updated sibling column can never shadow the map's edit. */
static void w3dt_check_all_dual_table_fields(cstring_t bal, cstring_t dat, cstring_t ui, cstring_t wpn) {
    int32_t zero_i = 0, one_i = 1, nbr_two = 2;
    float zero_f = 0.0f, col_16 = 16.0f, cpt_1 = 1.25f, cbs_1 = 0.75f, imz_90 = 90.0f;
    float lpx_12 = 12.0f, lpy_300 = 300.0f, lpz_88 = 88.0f;
    unitModification_t mods_clear[] = {
        { W3DT('u','b','d','g'), mod_int,    0, 0, &zero_i },
        { W3DT('u','c','o','l'), mod_unreal, 0, 0, &zero_f },
        { W3DT('u','t','y','p'), mod_string, 0, 0, "" },
        { W3DT('u','p','a','p'), mod_string, 0, 0, "" },
        { W3DT('u','p','a','r'), mod_string, 0, 0, "" },
        { W3DT('u','t','i','l'), mod_string, 0, 0, "" },
        { W3DT('u','n','b','r'), mod_int,    0, 0, &zero_i },
    };
    unitModification_t mods_weapon_clear[] = {
        { W3DT('u','c','p','t'), mod_unreal, 0, 0, &zero_f },
        { W3DT('u','c','b','s'), mod_unreal, 0, 0, &zero_f },
        { W3DT('u','i','m','z'), mod_unreal, 0, 0, &zero_f },
        { W3DT('u','l','p','x'), mod_unreal, 0, 0, &zero_f },
        { W3DT('u','l','p','y'), mod_unreal, 0, 0, &zero_f },
        { W3DT('u','l','p','z'), mod_unreal, 0, 0, &zero_f },
    };
    unitModification_t mods_set[] = {
        { W3DT('u','b','d','g'), mod_int,    0, 0, &one_i },
        { W3DT('u','c','o','l'), mod_unreal, 0, 0, &col_16 },
        { W3DT('u','t','y','p'), mod_string, 0, 0, "ancient,townhall" },
        { W3DT('u','p','a','p'), mod_string, 0, 0, "unwalkable" },
        { W3DT('u','p','a','r'), mod_string, 0, 0, "blighted" },
        { W3DT('u','t','i','l'), mod_string, 0, 0, "L" },
        { W3DT('u','n','b','r'), mod_int,    0, 0, &nbr_two },
        { W3DT('u','c','p','t'), mod_unreal, 0, 0, &cpt_1 },
        { W3DT('u','c','b','s'), mod_unreal, 0, 0, &cbs_1 },
        { W3DT('u','i','m','z'), mod_unreal, 0, 0, &imz_90 },
        { W3DT('u','l','p','x'), mod_unreal, 0, 0, &lpx_12 },
        { W3DT('u','l','p','y'), mod_unreal, 0, 0, &lpy_300 },
        { W3DT('u','l','p','z'), mod_unreal, 0, 0, &lpz_88 },
    };
    unitData_t custom[3] = {
        { W3DT('u','g','r','v'), W3DT('u','0','C','0'), 7, mods_clear },
        { W3DT('e','a','r','c'), W3DT('e','0','C','0'), 6, mods_weapon_clear },
        { W3DT('e','a','r','c'), W3DT('e','0','S','0'), 13, mods_set },
    };
    mapInfo_t info = { .num_userCreatedUnits = 3, .userCreatedUnits = custom };
    w3dtSavedSlk_t saved;
    uint32_t const uc = W3DT('u','0','C','0'), ec = W3DT('e','0','C','0'), es = W3DT('e','0','S','0');

    reset_entities();
    setup_test_world();
    saved = w3dt_install_slk(bal, dat, ui, wpn);
    G_SetMapUnitOverrides(&info);

    /* Cleared building/balance/data/ui fields must never fall back to stale sibling columns. */
    T_ASSERT(G_UnitIsBuilding(W3DT('u','g','r','v')));
    T_ASSERT(!G_UnitIsBuilding(uc));
    T_FEQ(G_UnitCollision(uc), 0.0f, 0.001f);
    T_ASSERT(!G_UnitRowsHaveClassification(G_UnitBalance(uc), G_UnitData(uc), "mechanical"));
    T_ASSERT(!G_UnitRowsHaveClassification(G_UnitBalance(uc), G_UnitData(uc), "undead"));
    T_STREQ(G_UnitBalance(uc)->preventPlace, "");
    T_STREQ(G_UnitUI(uc)->preventPlace, "");
    T_STREQ(G_UnitBalance(uc)->requirePlace, "");
    T_STREQ(G_UnitUI(uc)->requirePlace, "");
    T_STREQ(G_UnitBalance(uc)->tilesets, "");
    T_STREQ(G_UnitUI(uc)->tilesets, "");
    T_EQ(G_UnitBalance(uc)->nbrandom, 0);
    T_EQ(G_UnitUI(uc)->nbrandom, 0);

    /* Cleared weapon/data fields must read 0.0 in both rows and through accessors. */
    T_FEQ(G_UnitWeapons(ec)->castPoint, 0.0f, 0.001f);
    T_FEQ(G_UnitData(ec)->castPoint, 0.0f, 0.001f);
    T_FEQ(G_UnitWeapons(ec)->castBackSwing, 0.0f, 0.001f);
    T_FEQ(G_UnitData(ec)->castBackSwing, 0.0f, 0.001f);
    T_FEQ(G_UnitImpactZ(ec), 0.0f, 0.001f);
    T_FEQ(G_UnitAttack1LaunchX(ec), 0.0f, 0.001f);
    T_FEQ(G_UnitAttack1LaunchY(ec), 0.0f, 0.001f);
    T_FEQ(G_UnitAttack1LaunchZ(ec), 0.0f, 0.001f);

    /* Non-zero overrides must win over stock TFT/RoC columns in both rows and through accessors. */
    T_ASSERT(G_UnitIsBuilding(es));
    T_FEQ(G_UnitCollision(es), 16.0f, 0.001f);
    T_ASSERT(G_UnitRowsHaveClassification(G_UnitBalance(es), G_UnitData(es), "ancient"));
    T_ASSERT(G_UnitRowsHaveClassification(G_UnitBalance(es), G_UnitData(es), "townhall"));
    T_STREQ(G_UnitBalance(es)->preventPlace, "unwalkable");
    T_STREQ(G_UnitUI(es)->preventPlace, "unwalkable");
    T_STREQ(G_UnitBalance(es)->requirePlace, "blighted");
    T_STREQ(G_UnitUI(es)->requirePlace, "blighted");
    T_STREQ(G_UnitBalance(es)->tilesets, "L");
    T_STREQ(G_UnitUI(es)->tilesets, "L");
    T_EQ(G_UnitBalance(es)->nbrandom, 2);
    T_EQ(G_UnitUI(es)->nbrandom, 2);
    T_FEQ(G_UnitWeapons(es)->castPoint, 1.25f, 0.001f);
    T_FEQ(G_UnitData(es)->castPoint, 1.25f, 0.001f);
    T_FEQ(G_UnitWeapons(es)->castBackSwing, 0.75f, 0.001f);
    T_FEQ(G_UnitData(es)->castBackSwing, 0.75f, 0.001f);
    T_FEQ(G_UnitImpactZ(es), 90.0f, 0.001f);
    T_FEQ(G_UnitAttack1LaunchX(es), 12.0f, 0.001f);
    T_FEQ(G_UnitAttack1LaunchY(es), 300.0f, 0.001f);
    T_FEQ(G_UnitAttack1LaunchZ(es), 88.0f, 0.001f);

    w3dt_restore_slk(&saved);
}

TEST(wc3_w3u_dual_table, all_dual_table_fields_override_tft_layout) {
    w3dt_check_all_dual_table_fields(w3dt_tft_balance, w3dt_tft_data, w3dt_tft_ui, w3dt_tft_weapons);
}

TEST(wc3_w3u_dual_table, all_dual_table_fields_override_roc_layout) {
    w3dt_check_all_dual_table_fields(w3dt_roc_balance, w3dt_roc_data, w3dt_roc_ui, w3dt_roc_weapons);
}
#endif
