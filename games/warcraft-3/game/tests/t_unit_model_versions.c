#ifdef BZ_TESTS
/* A unit type's model versions (#2991, docs/games/warcraft-3/unit-model-versions.md): UnitUI.slk's fileVerFlags names the
 * editions with a model of their own. 1.29.2 loads NAME_V1 for a 2 in The Frozen Throne and NAME_V0 for a 1 in Reign
 * of Chaos, and NAME where that file is missing. Each place that names a unit's model has to ask the same way. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

#define UMV_MODELS 16 // distinct models one test registers at most
#define UMV_PRIEST MAKEFOURCC('h','m','p','r')
#define UMV_GRUNT MAKEFOURCC('o','g','r','u')

/* Both editions' files are there for all but the Footman: hmpr and hfoo have flag 2, ogru 1, hbar both, opeo none. */
static char const umv_rows[] =
    "ID;PWXL;N;E\nB;X4;Y6;D0\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\nC;X3;K\"fileVerFlags\"\nC;X4;K\"modelScale\"\n"
    "C;X1;Y2;K\"hmpr\"\nC;X2;K\"Units\\Test\\Priest\"\nC;X3;K2\nC;X4;K1\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K\"Units\\Test\\Footman\"\nC;X3;K2\nC;X4;K1\n"
    "C;X1;Y4;K\"ogru\"\nC;X2;K\"Units\\Test\\Grunt.mdl\"\nC;X3;K1\nC;X4;K1\n"
    "C;X1;Y5;K\"hbar\"\nC;X2;K\"Units\\Test\\Barracks\"\nC;X3;K3\nC;X4;K1\n"
    "C;X1;Y6;K\"opeo\"\nC;X2;K\"Units\\Test\\Peon\"\nC;X3;K0\nC;X4;K1\nE\n";
static cstring_t const umv_files[] = {
    "Units\\Test\\Priest_V1.mdx",
    "Units\\Test\\Priest_V0.mdx",
    "Units\\Test\\Grunt_V0.mdx",
    "Units\\Test\\Grunt_V1.mdx",
    "Units\\Test\\Barracks_V1.mdx",
    "Units\\Test\\Barracks_V0.mdx",
    "Units\\Test\\Peon_V1.mdx",
    "Units\\Test\\Peon_V0.mdx",
};

static struct {
    char paths[UMV_MODELS][MAX_PATHLEN];
    cstring_t edition;
    slkTestData_t *rows, *old;
    struct game_import gi;
    gameTestMedia_t media;
} umv;

static cstring_t umv_cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "fs_expansion") ? umv.edition : fallback; }

static bool umv_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode != GAME_ASSET_PROBE) return umv.gi.AccessAsset(path, mode, io);
    FOR_LOOP(i, sizeof(umv_files) / sizeof(*umv_files)) if (!strcmp(path, umv_files[i])) return true;
    return false;
}

static int umv_model(cstring_t path) {
    FOR_LOOP(i, UMV_MODELS) {
        if (!umv.paths[i][0]) strlcpy(umv.paths[i], path, MAX_PATHLEN);
        if (!strcmp(umv.paths[i], path)) return (int)i + 1;
    }
    return 0;
}

static cstring_t umv_path(uint32_t index) { return index && index <= UMV_MODELS ? umv.paths[index - 1] : ""; }

static void umv_begin(cstring_t edition) {
    reset_entities();
    setup_test_world();
    memset(umv.paths, 0, sizeof(umv.paths));
    umv.edition = edition, umv.gi = gi, umv.media = game_test_media;
    gi.CvarString = umv_cvar, gi.AccessAsset = umv_asset, game_test_media.ModelIndex = umv_model;
    umv.rows = parse_slk_string(umv_rows), umv.old = G_SetSLKRows("UnitUI", umv.rows);
}

static void umv_end(void) {
    reset_entities();
    G_SetSLKRows("UnitUI", umv.old), free_slk_rows(umv.rows);
    gi = umv.gi, game_test_media = umv.media;
}

static cstring_t umv_spawned(uint32_t type) {
    edict_t *unit = alloc_test_unit(type, 0, 0);
    unit->svflags |= SVF_MONSTER;
    SP_SpawnUnit(unit);
    return umv_path(unit->s.model);
}

TEST(wc3_unit_model_versions, a_unit_shows_its_editions_model_where_the_data_has_one) {
    umv_begin("1");
    T_STREQ(umv_spawned(UMV_PRIEST), "Units\\Test\\Priest_V1.mdx");
    T_STREQ(umv_spawned(MAKEFOURCC('h','f','o','o')), "Units\\Test\\Footman.mdx"); /* no such file */
    T_STREQ(umv_spawned(UMV_GRUNT), "Units\\Test\\Grunt.mdl");                     /* Reign of Chaos's only */
    T_STREQ(umv_spawned(MAKEFOURCC('h','b','a','r')), "Units\\Test\\Barracks_V1.mdx");
    T_STREQ(umv_spawned(MAKEFOURCC('o','p','e','o')), "Units\\Test\\Peon.mdx");
    umv_end();
    umv_begin("0");
    T_STREQ(umv_spawned(UMV_PRIEST), "Units\\Test\\Priest.mdx");
    T_STREQ(umv_spawned(UMV_GRUNT), "Units\\Test\\Grunt_V0.mdx");
    T_STREQ(umv_spawned(MAKEFOURCC('h','b','a','r')), "Units\\Test\\Barracks_V0.mdx");
    T_STREQ(umv_spawned(MAKEFOURCC('o','p','e','o')), "Units\\Test\\Peon.mdx");
    umv_end();
}

/* A building under the cursor, its site while the worker walks and a speaker's portrait name the model by type. */
TEST(wc3_unit_model_versions, cursor_site_and_speaker_show_the_same_model) {
    entityState_t cursor = { 0 };
    umv_begin("1");
    FillUnitData(&cursor, MAKEFOURCC('h','b','a','r'), "stand");
    T_STREQ(umv_path(cursor.model), "Units\\Test\\Barracks_V1.mdx");
    static UnitProfile_t const profile = { .builds = "hbar" };
    edict_t *worker = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 0, 0);
    worker->data.UnitProfile = &profile;
    edict_t *site = G_CreateBuildPreview(worker, MAKEFOURCC('h','b','a','r'), &MAKE(vec2_t, 64, 64));
    T_NOT_NULL(site);
    if (site) T_STREQ(umv_path(site->s.model), "Units\\Test\\Barracks_V1.mdx");
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call SetCinematicScene('hmpr', GetPlayerColor(Player(0)), \"Priest\", \"line\", 5.0, 5.0)\n"
                           "endfunction\n"));
    player_t const *ps = &G_GetPlayerEntityByNumber(0)->client->ps;
    T_STREQ(umv_path(ps->stats[UI_PLAYERSTAT_CINEMATIC_PORTRAIT_MODEL]), "Units\\Test\\Priest_V1.mdx");
    umv_end();
}

/* A save holds types, not models: loading names them again, for a morphed unit its form's and its own. */
TEST(wc3_unit_model_versions, a_loaded_game_shows_the_same_models) {
    cstring_t const filename = Test_TempPath("wc3-save-model-versions.bin");
    umv_begin("1");
    edict_t *priest = alloc_test_unit(UMV_PRIEST, 0, 0), *morphed = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 64, 0);
    priest->s.flags |= EF_UNIT, morphed->s.flags |= EF_UNIT;
    G_AddPolymorph(morphed)->form_type = UMV_PRIEST;
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    T_STREQ(umv_path(priest->s.model), "Units\\Test\\Priest_V1.mdx");
    T_STREQ(umv_path(morphed->s.model), "Units\\Test\\Priest_V1.mdx");
    T_STREQ(umv_path(G_GetPolymorph(morphed)->original_model), "Units\\Test\\Peon.mdx");
    remove(filename);
    umv_end();
}

/* Polymorph's and Hex's form. */
TEST(wc3_unit_model_versions, a_morph_form_shows_its_versioned_model) {
    static char const abilities[] =
        "ID;PWXL;N;EBB;Y2;X13\nC;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\n"
        "C;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\nC;Y1;X9;K\"DataC1\"\n"
        "C;Y1;X10;K\"DataD1\"\nC;Y1;X11;K\"DataE1\"\nC;Y1;X12;K\"BuffID1\"\n"
        "C;Y2;X1;K\"Aply\"\nC;Y2;X2;K\"Aply\"\nC;Y2;X3;K\"air,ground,enemy\"\nC;Y2;X4;K500\nC;Y2;X5;K60\nC;Y2;X6;K60\n"
        "C;Y2;X7;K5\nC;Y2;X8;K\"hmpr\"\nC;Y2;X9;K\"hmpr\"\nC;Y2;X10;K\"hmpr\"\nC;Y2;X11;K\"hmpr\"\nC;Y2;X12;K\"Bply\"\nE\n";
    static UnitAbilities_t const spells = { .abilList = "Aply" };
    static UnitData_t const ground = { .moveTypeName = "foot" };
    static UnitBalance_t const footman = { .level = 2 };
    umv_begin("1");
    slkTestData_t *rows = parse_slk_string(abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = alloc_test_unit(MAKEFOURCC('h','s','o','r'), 0, 0);
    edict_t *target = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 0);
    caster->data.UnitAbilities = &spells, caster->s.player = 0, caster->svflags |= SVF_MONSTER;
    target->data.UnitData = &ground, target->data.UnitBalance = &footman;
    target->s.player = 1, target->svflags |= SVF_MONSTER, target->targtype = TARG_GROUND;
    T_ASSERT(S_CastUnitTargetSpell(caster, MAKEFOURCC('A','p','l','y'), target));
    T_STREQ(umv_path(target->s.model), "Units\\Test\\Priest_V1.mdx");
    G_SetSLKRows("AbilityData", old), free_slk_rows(rows);
    umv_end();
}
#endif
