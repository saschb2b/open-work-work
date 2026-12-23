#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

/* Issue #756: abilities that are not cast never sounded. Measured in 1.29.2 (tools/oww.py retail --audio --video, probe
 * pw3, docs/games/warcraft-3/ability-effect-sounds.md#where-they-play): a Zeppelin loading a Footman and unloading it
 * plays its Cargo Hold's Effectsound (LoadUnload) each time; an Acolyte that takes its place at a Haunted Gold Mine
 * plays Gather's (AcolyteMining) once, and the mine sounds Abgm's Effectsoundlooped (MineDomeLoop) while it is mined
 * and not while it stands alone. */
#define CMS_LOAD 81 // sound index the capture gives the stock label LoadUnload
#define CMS_MINE 82 // sound index the capture gives the stock label AcolyteMining
#define CMS_DOME 83 // sound index the capture gives the stock label MineDomeLoop

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void blight_mine_think(edict_t *mine);

/* A Cargo Hold of 4 reaching 120 beyond the units' collision; the mine rows as in t_goldmine_retail.c. */
static char const cms_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X7;K\"DataC1\"\nC;X8;K\"DataD1\"\n"
    "C;X1;Y2;K\"Acar\"\nC;X2;K\"Acar\"\nC;X3;K\"ground,player\"\nC;X4;K120\nC;X5;K4\nC;X6;K0\nC;X7;K0\nC;X8;K0\n"
    "C;X1;Y3;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K\"\"\nC;X4;K0\nC;X5;K12500\nC;X6;K1\nC;X7;K1\nC;X8;K0\n"
    "C;X1;Y4;K\"Abgm\"\nC;X2;K\"Abgm\"\nC;X3;K\"\"\nC;X4;K0\nC;X5;K10\nC;X6;K1\nC;X7;K5\nC;X8;K200\n"
    "C;X1;Y5;K\"Aaha\"\nC;X2;K\"Aaha\"\nC;X3;K\"\"\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nE\n";
static char const cms_buff_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsound\"\nC;Y1;X3;K\"Effectsoundlooped\"\n"
    "C;Y2;X1;K\"Acar\"\nC;Y2;X2;K\"LoadUnload\"\nC;Y2;X3;K\"\"\n"
    "C;Y3;X1;K\"Aaha\"\nC;Y3;X2;K\"AcolyteMining\"\nC;Y3;X3;K\"\"\n"
    "C;Y4;X1;K\"Abgm\"\nC;Y4;X2;K\"\"\nC;Y4;X3;K\"MineDomeLoop\"\nE\n";
static char const cms_sound_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"LoadUnload\"\nC;Y2;X2;K\"load.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K\"127\"\n"
    "C;Y3;X1;K\"AcolyteMining\"\nC;Y3;X2;K\"mine.wav\"\nC;Y3;X3;K\"TestUI\\Sounds\\\"\nC;Y3;X4;K\"127\"\n"
    "C;Y4;X1;K\"MineDomeLoop\"\nC;Y4;X2;K\"dome.wav\"\nC;Y4;X3;K\"TestUI\\Sounds\\\"\nC;Y4;X4;K\"60\"\nE\n";

static cstring_t const cms_tables[3] = { "AbilityData", "AbilityBuffData", "AbilitySounds" };

typedef struct {
    slkTestData_t *rows[3], *old[3];
    gameTestMedia_t media;
} cmsFix_t;

static struct { uint32_t plays[3]; vec3_t at[3]; } cms;

static int cms_sound_index(cstring_t path, cstring_t alias) {
    (void)path;
    if (!alias) return 0;
    return !strncmp(alias, "LoadUnload", 10) ? CMS_LOAD : !strncmp(alias, "AcolyteMining", 13) ? CMS_MINE :
           !strncmp(alias, "MineDomeLoop", 12) ? CMS_DOME : 0;
}
static void cms_emit(vec3_t const *origin, edict_t *ent, int channel, int sound, float volume, float attenuation, float timeofs, soundPolicy_t const *policy) {
    (void)ent; (void)channel; (void)volume; (void)attenuation; (void)timeofs; (void)policy;
    if (sound < CMS_LOAD || sound > CMS_DOME) return;
    cms.plays[sound - CMS_LOAD]++, cms.at[sound - CMS_LOAD] = origin ? *origin : (vec3_t){ 0 };
}

static void cms_setup(cmsFix_t *fix) {
    char const *const text[3] = { cms_ability_slk, cms_buff_slk, cms_sound_slk };
    reset_entities(); setup_test_world(); level.time = 0;
    FOR_LOOP(i, 3) fix->rows[i] = parse_slk_string(text[i]), fix->old[i] = G_SetSLKRows(cms_tables[i], fix->rows[i]);
    fix->media = game_test_media;
    game_test_media.SoundIndexAlias = cms_sound_index; game_test_media.SoundPolicy = cms_emit;
    memset(&cms, 0, sizeof(cms));
}

static void cms_done(cmsFix_t *fix) {
    game_test_media = fix->media;
    FOR_LOOP(i, 3) G_SetSLKRows(cms_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

static edict_t *cms_unit(uint32_t code, float x, UnitAbilities_t const *abilities) {
    edict_t *ent = alloc_test_unit(code, x, 0);
    ent->data.UnitAbilities = (UnitAbilities_t *)abilities, ent->s.player = 0, ent->targtype = TARG_GROUND;
    ent->stand = unit_stand, ent->collision = 16.0f, ent->unitinfo.MoveSpeed = 100.0f;
    unit_stand(ent);
    return ent;
}

TEST(wc3_cargo_mine_sound, a_transport_sounds_each_load_and_unload_at_itself) {
    static UnitAbilities_t const hold = { .abilList = "Acar" };
    cmsFix_t fix;
    edict_t *zeppelin, *footman;
    cms_setup(&fix);
    zeppelin = cms_unit(MAKEFOURCC('n','z','e','p'), 300.0f, &hold);
    footman = cms_unit(MAKEFOURCC('h','f','o','o'), 340.0f, NULL);
    T_ASSERT(S_CargoTryLoad(zeppelin, footman));
    T_EQ(cms.plays[0], 1);
    T_FEQ(cms.at[0].x, 300.0f, 0.01f);
    T_ASSERT(S_CargoUnloadAt(zeppelin, 0));
    T_EQ(cms.plays[0], 2);
    T_FEQ(cms.at[0].x, 300.0f, 0.01f);
    cms_done(&fix);
}

TEST(wc3_cargo_mine_sound, an_acolyte_sounds_its_start_and_the_mine_its_dome_while_mined) {
    static UnitAbilities_t const gld = { .abilList = "Agld" }, bgm = { .abilList = "Abgm" }, aha = { .abilList = "Aaha" };
    cmsFix_t fix;
    edict_t *parent, *mine, *acolyte;
    cms_setup(&fix);
    parent = cms_unit(MAKEFOURCC('n','g','o','l'), 0, &gld);
    mine = cms_unit(MAKEFOURCC('u','g','o','l'), 0, &bgm);
    parent->resources = 5000, parent->health.value = parent->health.max_value = 9600.0f;
    mine->health.value = mine->health.max_value = 1000.0f;
    T_ASSERT(S_MineOverlayBind(mine, parent));
    blight_mine_think(mine);
    T_EQ(mine->s.sound, 0); /* a mine nobody works is silent in 1.29.2 */
    acolyte = cms_unit(MAKEFOURCC('u','a','c','o'), 0, &aha);
    T_ASSERT(S_AcolyteHarvestOrder(acolyte, mine));
    acolyte->currentmove->think(acolyte);
    T_ASSERT(S_AcolyteHarvestIsActive(acolyte));
    T_EQ(cms.plays[1], 1);
    T_FEQ(cms.at[1].x, acolyte->s.origin2.x, 0.01f);
    T_FEQ(cms.at[1].y, acolyte->s.origin2.y, 0.01f);
    acolyte->currentmove->think(acolyte); /* working on does not start it again */
    T_EQ(cms.plays[1], 1);
    blight_mine_think(mine);
    T_EQ(mine->s.sound, CMS_DOME);
    unit_issueimmediateorder(acolyte, "stop");
    T_ASSERT(!S_AcolyteHarvestIsActive(acolyte));
    blight_mine_think(mine);
    T_EQ(mine->s.sound, 0);
    cms_done(&fix);
}

/* A Haunted Gold Mine being built sounds its construction loop from the same slot (G_SetConstructionLoopSound); the
 * think that minds the dome must neither take nor clear a loop it does not own. */
#define CMS_BUILD 7 // sound index standing for the mine's construction loop
TEST(wc3_cargo_mine_sound, a_mine_under_construction_keeps_its_construction_loop) {
    static UnitAbilities_t const gld = { .abilList = "Agld" }, bgm = { .abilList = "Abgm" };
    cmsFix_t fix;
    edict_t *parent, *mine;
    cms_setup(&fix);
    parent = cms_unit(MAKEFOURCC('n','g','o','l'), 0, &gld);
    mine = cms_unit(MAKEFOURCC('u','g','o','l'), 0, &bgm);
    parent->resources = 5000, parent->health.value = parent->health.max_value = 9600.0f;
    mine->health.value = mine->health.max_value = 1000.0f;
    T_ASSERT(S_MineOverlayBind(mine, parent));
    G_AddConstruction(mine);
    mine->s.sound = CMS_BUILD;
    blight_mine_think(mine);
    T_EQ(mine->s.sound, CMS_BUILD);
    cms_done(&fix);
}

/* The mine that runs dry sends its Acolytes away in the think that took its last gold: its dome loop ends with them. */
TEST(wc3_cargo_mine_sound, a_depleted_mine_stops_its_dome) {
    static UnitAbilities_t const gld = { .abilList = "Agld" }, bgm = { .abilList = "Abgm" }, aha = { .abilList = "Aaha" };
    cmsFix_t fix;
    edict_t *parent, *mine, *acolyte;
    cms_setup(&fix);
    parent = cms_unit(MAKEFOURCC('n','g','o','l'), 0, &gld);
    mine = cms_unit(MAKEFOURCC('u','g','o','l'), 0, &bgm);
    parent->resources = 10, parent->health.value = parent->health.max_value = 9600.0f;
    mine->health.value = mine->health.max_value = 1000.0f;
    T_ASSERT(S_MineOverlayBind(mine, parent));
    acolyte = cms_unit(MAKEFOURCC('u','a','c','o'), 0, &aha);
    T_ASSERT(S_AcolyteHarvestOrder(acolyte, mine));
    acolyte->currentmove->think(acolyte);
    blight_mine_think(mine);
    T_EQ(mine->s.sound, CMS_DOME);
    level.time = 5000; /* one Acolyte of five: 10 gold every 5 s */
    blight_mine_think(mine);
    T_ASSERT(!M_IsDead(mine) && !S_AcolyteHarvestIsActive(acolyte));
    T_EQ(mine->s.sound, 0);
    cms_done(&fix);
}
#endif
