#ifdef BZ_TESTS
/* Building construction/upgrade stage animations (#2784) and construction damage fire (#2802).
 * Measured against retail Warcraft III 1.29.2:
 * - In-place building upgrades keep the source model and scrub Birth resolved with the target unit's
 *   animProps (e.g. Town Hall -> Keep plays "Birth Upgrade First", Keep -> Castle "Birth Upgrade Second",
 *   Scout Tower -> Guard/Cannon/Arcane "Birth Upgrade First Second third", Tree of Life -> Ages/Eternity
 *   "stand birth alternate work upgrade first second", and an empty target animProps scrubs source "Birth").
 * - Building damage fire (Afih/Afio/Afiu/Afin/Afir) is suppressed throughout construction (including
 *   damaged construction and legacy self-linked construction), activates on completion if damaged below 75%,
 *   remains active during damaged upgrades, and switches race families on cross-race upgrade completion. */
#include "t_utils.h"
#include "../units/upgrade_progress.h"

extern void repair_build_legacy(edict_t *ent, edict_t *building);

#define BSA_SEQ_SIZE 132 // bytes; on-disk MDX sequence record
#define BSA_MODL_SIZE 372 // bytes; on-disk MDX MODL chunk payload
#define BSA_MAX_SEQS 12 // max synthetic sequences per test model
#define BSA_BUF_SIZE (4 + 12 + 8 + BSA_MODL_SIZE + 8 + BSA_MAX_SEQS * BSA_SEQ_SIZE) // bytes; synthetic MDLX buffer

#define BSA_HTOW MAKEFOURCC('h','t','o','w')
#define BSA_HKEE MAKEFOURCC('h','k','e','e')
#define BSA_HCAS MAKEFOURCC('h','c','a','s')
#define BSA_HWTW MAKEFOURCC('h','w','t','w')
#define BSA_HGTW MAKEFOURCC('h','g','t','w')
#define BSA_HATW MAKEFOURCC('h','a','t','w')
#define BSA_ETOL MAKEFOURCC('e','t','o','l')
#define BSA_ETOA MAKEFOURCC('e','t','o','a')
#define BSA_ETOE MAKEFOURCC('e','t','o','e')
#define BSA_H001 MAKEFOURCC('h','0','0','1')
#define BSA_H002 MAKEFOURCC('h','0','0','2')
#define BSA_H003 MAKEFOURCC('h','0','0','3')
#define BSA_U001 MAKEFOURCC('u','0','0','1')
#define BSA_HPEA MAKEFOURCC('h','p','e','a')

typedef struct {
    cstring_t name;
    uint32_t start;
    uint32_t end;
    uint32_t flags;
} bsaSeqSpec_t;

static __typeof__(gi.AccessAsset) bsa_saved_access;
static uint8_t bsa_file[BSA_BUF_SIZE];
static uint32_t bsa_file_size;
static char bsa_file_path[96];

static bool bsa_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    uint32_t size;
    if (strcmp(path, bsa_file_path) || (mode != GAME_ASSET_READ && mode != GAME_ASSET_READ_HEAD))
        return bsa_saved_access(path, mode, io);
    size = mode == GAME_ASSET_READ ? bsa_file_size : MIN(io->size, bsa_file_size);
    io->bytes = gi.MemAlloc(size + 1);
    memcpy(io->bytes, bsa_file, size);
    io->size = size;
    return true;
}

static int bsa_register_synth_model(cstring_t path, bsaSeqSpec_t const *seqs, uint32_t count) {
    uint32_t const version = 800;
    uint32_t tag, chunk_size;
    int index;

    memset(bsa_file, 0, sizeof(bsa_file));
    bsa_file_size = 0;
    memcpy(bsa_file, "MDLX", 4);
    bsa_file_size = 4;

    tag = MAKEFOURCC('V','E','R','S'); chunk_size = 4;
    memcpy(bsa_file + bsa_file_size, &tag, 4);
    memcpy(bsa_file + bsa_file_size + 4, &chunk_size, 4);
    memcpy(bsa_file + bsa_file_size + 8, &version, 4);
    bsa_file_size += 12;

    tag = MAKEFOURCC('M','O','D','L'); chunk_size = BSA_MODL_SIZE;
    memcpy(bsa_file + bsa_file_size, &tag, 4);
    memcpy(bsa_file + bsa_file_size + 4, &chunk_size, 4);
    bsa_file_size += 8 + BSA_MODL_SIZE;

    tag = MAKEFOURCC('S','E','Q','S'); chunk_size = count * BSA_SEQ_SIZE;
    memcpy(bsa_file + bsa_file_size, &tag, 4);
    memcpy(bsa_file + bsa_file_size + 4, &chunk_size, 4);
    bsa_file_size += 8;

    FOR_LOOP(i, count) {
        uint32_t const interval[2] = { seqs[i].start, seqs[i].end };
        strlcpy((char *)bsa_file + bsa_file_size, seqs[i].name, 80);
        memcpy(bsa_file + bsa_file_size + 80, interval, sizeof(interval));
        memcpy(bsa_file + bsa_file_size + 92, &seqs[i].flags, sizeof(uint32_t));
        bsa_file_size += BSA_SEQ_SIZE;
    }

    strlcpy(bsa_file_path, path, sizeof(bsa_file_path));
    bsa_saved_access = gi.AccessAsset;
    gi.AccessAsset = bsa_access_asset;
    index = G_RegisterModel(bsa_file_path);
    G_GetAnimation(index, "stand");
    gi.AccessAsset = bsa_saved_access;
    return index;
}

static char const bsa_balance_slk[] =
    "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"fmade\"\n"
    "C;X5;K\"fused\"\nC;X6;K\"bldtm\"\nC;X7;K\"HP\"\nC;X8;K\"isbldg\"\n"
    "C;Y2;X1;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K12\nC;X5;K0\nC;X6;K100\nC;X7;K1500\nC;X8;K1\n"
    "C;Y3;X1;K\"hkee\"\nC;X2;K705\nC;X3;K415\nC;X4;K12\nC;X5;K0\nC;X6;K100\nC;X7;K2000\nC;X8;K1\n"
    "C;Y4;X1;K\"hcas\"\nC;X2;K1065\nC;X3;K625\nC;X4;K12\nC;X5;K0\nC;X6;K100\nC;X7;K2500\nC;X8;K1\n"
    "C;Y5;X1;K\"hwtw\"\nC;X2;K30\nC;X3;K20\nC;X4;K0\nC;X5;K0\nC;X6;K25\nC;X7;K300\nC;X8;K1\n"
    "C;Y6;X1;K\"hgtw\"\nC;X2;K100\nC;X3;K70\nC;X4;K0\nC;X5;K0\nC;X6;K50\nC;X7;K500\nC;X8;K1\n"
    "C;Y7;X1;K\"hatw\"\nC;X2;K100\nC;X3;K70\nC;X4;K0\nC;X5;K0\nC;X6;K50\nC;X7;K500\nC;X8;K1\n"
    "C;Y8;X1;K\"etol\"\nC;X2;K340\nC;X3;K185\nC;X4;K10\nC;X5;K0\nC;X6;K100\nC;X7;K1300\nC;X8;K1\n"
    "C;Y9;X1;K\"etoa\"\nC;X2;K660\nC;X3;K365\nC;X4;K10\nC;X5;K0\nC;X6;K100\nC;X7;K1700\nC;X8;K1\n"
    "C;Y10;X1;K\"etoe\"\nC;X2;K990\nC;X3;K565\nC;X4;K10\nC;X5;K0\nC;X6;K100\nC;X7;K2000\nC;X8;K1\n"
    "C;Y11;X1;K\"h001\"\nC;X2;K30\nC;X3;K20\nC;X4;K0\nC;X5;K0\nC;X6;K40\nC;X7;K300\nC;X8;K1\n"
    "C;Y12;X1;K\"h002\"\nC;X2;K100\nC;X3;K70\nC;X4;K0\nC;X5;K0\nC;X6;K40\nC;X7;K1500\nC;X8;K1\n"
    "C;Y13;X1;K\"h003\"\nC;X2;K100\nC;X3;K70\nC;X4;K0\nC;X5;K0\nC;X6;K40\nC;X7;K1500\nC;X8;K1\n"
    "C;Y14;X1;K\"u001\"\nC;X2;K100\nC;X3;K70\nC;X4;K0\nC;X5;K0\nC;X6;K40\nC;X7;K1500\nC;X8;K1\n"
    "C;Y15;X1;K\"hpea\"\nC;X2;K75\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K15\nC;X7;K220\nC;X8;K0\nE\n";

static char const bsa_data_slk[] =
    "C;Y1;X1;K\"unitID\"\nC;X2;K\"race\"\n"
    "C;Y2;X1;K\"htow\"\nC;X2;K\"human\"\n"
    "C;Y3;X1;K\"hkee\"\nC;X2;K\"human\"\n"
    "C;Y4;X1;K\"hcas\"\nC;X2;K\"human\"\n"
    "C;Y5;X1;K\"hwtw\"\nC;X2;K\"human\"\n"
    "C;Y6;X1;K\"hgtw\"\nC;X2;K\"human\"\n"
    "C;Y7;X1;K\"hatw\"\nC;X2;K\"human\"\n"
    "C;Y8;X1;K\"etol\"\nC;X2;K\"nightelf\"\n"
    "C;Y9;X1;K\"etoa\"\nC;X2;K\"nightelf\"\n"
    "C;Y10;X1;K\"etoe\"\nC;X2;K\"nightelf\"\n"
    "C;Y11;X1;K\"h001\"\nC;X2;K\"human\"\n"
    "C;Y12;X1;K\"h002\"\nC;X2;K\"human\"\n"
    "C;Y13;X1;K\"h003\"\nC;X2;K\"human\"\n"
    "C;Y14;X1;K\"u001\"\nC;X2;K\"undead\"\n"
    "C;Y15;X1;K\"hpea\"\nC;X2;K\"human\"\nE\n";

static char const bsa_ui_slk[] =
    "C;Y1;X1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;Y2;X1;K\"htow\"\nC;X2;K\"Units\\Test\\BsaTownHall\"\n"
    "C;Y3;X1;K\"hkee\"\nC;X2;K\"Units\\Test\\BsaTownHall\"\n"
    "C;Y4;X1;K\"hcas\"\nC;X2;K\"Units\\Test\\BsaTownHall\"\n"
    "C;Y5;X1;K\"hwtw\"\nC;X2;K\"Units\\Test\\BsaTower\"\n"
    "C;Y6;X1;K\"hgtw\"\nC;X2;K\"Units\\Test\\BsaTower\"\n"
    "C;Y7;X1;K\"hatw\"\nC;X2;K\"Units\\Test\\BsaTower\"\n"
    "C;Y8;X1;K\"etol\"\nC;X2;K\"Units\\Test\\BsaTree\"\n"
    "C;Y9;X1;K\"etoa\"\nC;X2;K\"Units\\Test\\BsaTree\"\n"
    "C;Y10;X1;K\"etoe\"\nC;X2;K\"Units\\Test\\BsaTree\"\n"
    "C;Y11;X1;K\"h001\"\nC;X2;K\"Units\\Test\\BsaTower\"\n"
    "C;Y12;X1;K\"h002\"\nC;X2;K\"Units\\Test\\BsaBarracks\"\n"
    "C;Y13;X1;K\"h003\"\nC;X2;K\"Units\\Test\\BsaBarracks\"\n"
    "C;Y14;X1;K\"u001\"\nC;X2;K\"Units\\Test\\BsaTownHall\"\n"
    "C;Y15;X1;K\"hpea\"\nC;X2;K\"Units\\Test\\BsaBarracks\"\nE\n";

static char const bsa_profile_slk[] =
    "C;Y1;X1;K\"id\"\nC;X2;K\"Upgrade\"\nC;X3;K\"Animprops\"\n"
    "C;Y2;X1;K\"htow\"\nC;X2;K\"hkee,u001\"\nC;X3;K\"\"\n"
    "C;Y3;X1;K\"hkee\"\nC;X2;K\"hcas\"\nC;X3;K\"upgrade,first\"\n"
    "C;Y4;X1;K\"hcas\"\nC;X2;K\"\"\nC;X3;K\"upgrade,second\"\n"
    "C;Y5;X1;K\"hwtw\"\nC;X2;K\"hgtw,hatw\"\nC;X3;K\"\"\n"
    "C;Y6;X1;K\"hgtw\"\nC;X2;K\"\"\nC;X3;K\"upgrade,first\"\n"
    "C;Y7;X1;K\"hatw\"\nC;X2;K\"\"\nC;X3;K\"upgrade,third\"\n"
    "C;Y8;X1;K\"etol\"\nC;X2;K\"etoa\"\nC;X3;K\"\"\n"
    "C;Y9;X1;K\"etoa\"\nC;X2;K\"etoe\"\nC;X3;K\"Upgrade,First\"\n"
    "C;Y10;X1;K\"etoe\"\nC;X2;K\"\"\nC;X3;K\"Upgrade,Second\"\n"
    "C;Y11;X1;K\"h001\"\nC;X2;K\"h002,h003\"\nC;X3;K\"\"\n"
    "C;Y12;X1;K\"h002\"\nC;X2;K\"\"\nC;X3;K\"\"\n"
    "C;Y13;X1;K\"h003\"\nC;X2;K\"\"\nC;X3;K\"upgrade,first\"\n"
    "C;Y14;X1;K\"u001\"\nC;X2;K\"\"\nC;X3;K\"upgrade,first\"\n"
    "C;Y15;X1;K\"hpea\"\nC;X2;K\"\"\nC;X3;K\"\"\nE\n";

typedef struct {
    slkTestData_t *bal_rows, *data_rows, *ui_rows, *prof_rows;
    slkTestData_t *old_bal, *old_data, *old_ui, *old_prof;
    int hall_model;
    int tower_model;
    int tree_model;
    int barracks_model;
} bsaFixture_t;

static bsaFixture_t bsa_setup(void) {
    static bsaSeqSpec_t const hall_seqs[] = {
        { "Birth", 0, 60000, 1 },
        { "Stand", 61667, 62000, 0 },
        { "Birth Upgrade First", 100000, 160000, 1 },
        { "Stand Upgrade First", 161333, 161500, 0 },
        { "Birth Upgrade Second", 165333, 225333, 1 },
        { "Stand Upgrade Second", 227000, 227333, 0 },
    };
    static bsaSeqSpec_t const tower_seqs[] = {
        { "Birth", 0, 60000, 1 },
        { "Stand Ready Attack", 63333, 66667, 0 },
        { "Birth Upgrade First Second third", 83333, 143333, 1 },
        { "Stand Upgrade First Ready Attack", 146667, 150000, 0 },
        { "Stand Upgrade Third Attack Ready", 300000, 303333, 0 },
    };
    static bsaSeqSpec_t const tree_seqs[] = {
        { "Stand Upgrade First Second", 333, 2333, 0 },
        { "stand birth alternate work upgrade first second", 9000, 12333, 0 },
        { "Birth Alternate", 66667, 126667, 1 },
    };
    static bsaSeqSpec_t const barracks_seqs[] = {
        { "Birth", 0, 60000, 1 },
        { "Stand", 61667, 66667, 0 },
    };
    bsaFixture_t f = {0};

    reset_entities();
    setup_test_world();
    f.bal_rows = parse_slk_string(bsa_balance_slk);
    f.data_rows = parse_slk_string(bsa_data_slk);
    f.ui_rows = parse_slk_string(bsa_ui_slk);
    f.prof_rows = parse_slk_string(bsa_profile_slk);
    f.old_bal = G_SetSLKRows("UnitBalance", f.bal_rows);
    f.old_data = G_SetSLKRows("UnitData", f.data_rows);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui_rows);
    f.old_prof = G_SetProfileRows(f.prof_rows);
    f.hall_model = bsa_register_synth_model("Units\\Test\\BsaTownHall.mdx", hall_seqs, 6);
    f.tower_model = bsa_register_synth_model("Units\\Test\\BsaTower.mdx", tower_seqs, 5);
    f.tree_model = bsa_register_synth_model("Units\\Test\\BsaTree.mdx", tree_seqs, 3);
    f.barracks_model = bsa_register_synth_model("Units\\Test\\BsaBarracks.mdx", barracks_seqs, 2);

    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 50000;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 50000;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return f;
}

static void bsa_teardown(bsaFixture_t *f) {
    G_SetProfileRows(f->old_prof);
    G_SetSLKRows("UnitUI", f->old_ui);
    G_SetSLKRows("UnitData", f->old_data);
    G_SetSLKRows("UnitBalance", f->old_bal);
    free_slk_rows(f->prof_rows);
    free_slk_rows(f->ui_rows);
    free_slk_rows(f->data_rows);
    free_slk_rows(f->bal_rows);
    reset_entities();
    setup_test_world();
}

static edict_t *bsa_spawn(uint32_t class_id, float x, float y) {
    edict_t *u = SP_SpawnAtLocation(class_id, 0, &(vec2_t){ x, y });
    return u;
}

TEST(wc3_building_stage, town_hall_and_keep_upgrades_scrub_target_birth_upgrade_sequence) {
    bsaFixture_t f = bsa_setup();
    edict_t *hall = bsa_spawn(BSA_HTOW, 0.0f, 0.0f);
    T_NOT_NULL(hall);
    if (!hall) { bsa_teardown(&f); return; }

    /* Town Hall -> Keep must resolve "Birth Upgrade First" (100000..160000), not ground-up "Birth" (0..60000). */
    T_ASSERT(G_StartBuildingUpgrade(hall, BSA_HKEE));
    T_NOT_NULL(hall->animation);
    if (hall->animation) T_STREQ(hall->animation->name, "Birth Upgrade First");
    T_EQ(hall->s.frame, 100000u);

    G_SetBuildingUpgradeProgress(hall, 50);
    T_NOT_NULL(hall->animation);
    if (hall->animation) T_STREQ(hall->animation->name, "Birth Upgrade First");
    T_EQ(hall->s.frame, 130000u);

    G_SetBuildingUpgradeProgress(hall, 90);
    T_EQ(hall->s.frame, 154000u);

    /* Cancel returns to source Stand and releases AI_HOLD_FRAME. */
    T_ASSERT(G_CancelBuildingUpgrade(hall));
    T_ASSERT(!(hall->aiflags & AI_HOLD_FRAME));
    T_NOT_NULL(hall->animation);
    if (hall->animation) T_STREQ(hall->animation->name, "Stand");

    /* Complete Keep, then upgrade Keep -> Castle: must select "Birth Upgrade Second" (165333..225333). */
    T_ASSERT(G_StartBuildingUpgrade(hall, BSA_HKEE));
    T_ASSERT(G_CompleteBuildingUpgrade(hall));
    T_EQ(hall->class_id, BSA_HKEE);

    /* Even if building->animation happened to sit on a different Birth sequence, upgrade switches to Castle's. */
    hall->animation = G_GetAnimation(hall->s.model, "Birth");
    T_ASSERT(G_StartBuildingUpgrade(hall, BSA_HCAS));
    T_NOT_NULL(hall->animation);
    if (hall->animation) T_STREQ(hall->animation->name, "Birth Upgrade Second");
    T_EQ(hall->s.frame, 165333u);
    G_SetBuildingUpgradeProgress(hall, 50);
    T_EQ(hall->s.frame, 195333u);

    bsa_teardown(&f);
}

TEST(wc3_building_stage, scout_tower_and_tree_of_life_upgrades_use_target_animprops) {
    bsaFixture_t f = bsa_setup();
    edict_t *tower = bsa_spawn(BSA_HWTW, -256.0f, 0.0f);
    edict_t *tree = bsa_spawn(BSA_ETOL, 256.0f, 0.0f);
    T_NOT_NULL(tower);
    T_NOT_NULL(tree);
    if (!tower || !tree) { bsa_teardown(&f); return; }

    /* Scout Tower -> Arcane Tower ("upgrade,third") uses "Birth Upgrade First Second third" (83333..143333). */
    T_ASSERT(G_StartBuildingUpgrade(tower, BSA_HATW));
    T_NOT_NULL(tower->animation);
    if (tower->animation) T_STREQ(tower->animation->name, "Birth Upgrade First Second third");
    G_SetBuildingUpgradeProgress(tower, 50);
    T_EQ(tower->s.frame, 113333u);

    /* Tree of Life -> Tree of Ages ("Upgrade,First") uses "stand birth alternate work upgrade first second"
     * (9000..12333), keeping the live tree visible instead of replaying "Birth Alternate" (66667..126667). */
    T_ASSERT(G_StartBuildingUpgrade(tree, BSA_ETOA));
    T_NOT_NULL(tree->animation);
    if (tree->animation) T_STREQ(tree->animation->name, "stand birth alternate work upgrade first second");
    T_EQ(tree->s.frame, 9000u);
    G_SetBuildingUpgradeProgress(tree, 50);
    if (tree->animation) T_STREQ(tree->animation->name, "stand birth alternate work upgrade first second");
    T_EQ(tree->s.frame, 10666u);

    /* Tree of Ages -> Tree of Eternity ("Upgrade,Second") also keeps that upgrade sequence. */
    T_ASSERT(G_CompleteBuildingUpgrade(tree));
    T_ASSERT(G_StartBuildingUpgrade(tree, BSA_ETOE));
    if (tree->animation) T_STREQ(tree->animation->name, "stand birth alternate work upgrade first second");

    bsa_teardown(&f);
}

TEST(wc3_building_stage, cross_model_upgrade_keeps_source_model_until_completion_and_respects_target_animprops) {
    bsaFixture_t f = bsa_setup();
    edict_t *t_plain = bsa_spawn(BSA_H001, -256.0f, 0.0f);
    edict_t *t_tagged = bsa_spawn(BSA_H001, 256.0f, 0.0f);
    T_NOT_NULL(t_plain);
    T_NOT_NULL(t_tagged);
    if (!t_plain || !t_tagged) { bsa_teardown(&f); return; }

    /* Retail 1.29.2 keeps the source model during upgrade and resolves Birth with the target's animProps:
     * empty target animProps scrubs source "Birth"; "upgrade,first" scrubs source "Birth Upgrade First Second third". */
    T_ASSERT(G_StartBuildingUpgrade(t_plain, BSA_H002));
    T_EQ(t_plain->s.model, f.tower_model);
    if (t_plain->animation) T_STREQ(t_plain->animation->name, "Birth");
    G_SetBuildingUpgradeProgress(t_plain, 50);
    T_EQ(t_plain->s.frame, 30000u);
    T_ASSERT(G_CompleteBuildingUpgrade(t_plain));
    T_EQ(t_plain->s.model, f.barracks_model);

    T_ASSERT(G_StartBuildingUpgrade(t_tagged, BSA_H003));
    T_EQ(t_tagged->s.model, f.tower_model);
    if (t_tagged->animation) T_STREQ(t_tagged->animation->name, "Birth Upgrade First Second third");
    G_SetBuildingUpgradeProgress(t_tagged, 50);
    T_EQ(t_tagged->s.frame, 113333u);

    bsa_teardown(&f);
}

TEST(wc3_building_stage, construction_suppresses_damage_fire_and_damaged_completion_enables_it) {
    bsaFixture_t f = bsa_setup();
    edict_t *worker = bsa_spawn(BSA_HPEA, -128.0f, 0.0f);
    edict_t *site = bsa_spawn(BSA_HTOW, 0.0f, 0.0f);
    edict_t *legacy = bsa_spawn(BSA_HTOW, 384.0f, 0.0f);
    T_NOT_NULL(worker);
    T_NOT_NULL(site);
    T_NOT_NULL(legacy);
    if (!worker || !site || !legacy) { bsa_teardown(&f); return; }

    /* Pre-existing damage fire must clear when construction starts (even if HP ratio stays at 10%). */
    G_SetHealth(site, site->health.max_value * 0.10f);
    T_NE(site->s.effect, 0u);
    T_ASSERT(G_StartHumanConstruction(worker, site));
    T_EQ(site->s.effect, 0u);

    /* Damage while constructing still suppresses fire (retail 1.29.2). */
    G_SetConstructionProgress(site, 0.50f);
    G_ConstructionDamaged(site, 500.0f);
    G_SetHealth(site, 200.0f);
    T_EQ(site->s.effect, 0u);

    /* Finishing construction while damaged (< 75% HP) preserves damage and enables fire immediately. */
    G_CompleteConstruction(site);
    T_FEQ(site->health.value, 200.0f, 0.01f);
    T_NE(site->s.effect, 0u);

    /* Legacy self-linked construction (repair_build_legacy without construction_t) also suppresses fire
     * from 0 HP up to completion, and clears any pre-existing fire when entered. */
    G_SetHealth(legacy, legacy->health.max_value * 0.20f);
    T_NE(legacy->s.effect, 0u);
    repair_build_legacy(worker, legacy);
    T_EQ(legacy->s.effect, 0u);
    G_SetHealth(legacy, legacy->health.max_value * 0.15f);
    T_EQ(legacy->s.effect, 0u);
    G_AddHealth(legacy, legacy->health.max_value * 0.35f);
    T_EQ(legacy->s.effect, 0u);
    G_CompleteConstruction(legacy);
    T_EQ(legacy->s.effect, 0u); /* undamaged completion heals to full */

    bsa_teardown(&f);
}

TEST(wc3_building_stage, upgrading_building_retains_fire_and_cross_race_upgrade_switches_fire_family) {
    bsaFixture_t f = bsa_setup();
    edict_t *hall = bsa_spawn(BSA_HTOW, 0.0f, 0.0f);
    uint32_t human_fire, undead_fire;
    T_NOT_NULL(hall);
    if (!hall) { bsa_teardown(&f); return; }

    /* Full-HP upgrade has no damage fire. */
    T_ASSERT(G_StartBuildingUpgrade(hall, BSA_U001));
    T_EQ(hall->s.effect, 0u);

    /* Damaging during upgrade activates fire (retail 1.29.2). */
    G_SetHealth(hall, hall->health.max_value * 0.20f);
    human_fire = hall->s.effect;
    T_NE(human_fire, 0u);

    /* Completing a cross-race upgrade (Human -> Undead) at the same 20% health ratio switches fire model family. */
    T_ASSERT(G_CompleteBuildingUpgrade(hall));
    undead_fire = hall->s.effect;
    T_NE(undead_fire, 0u);
    T_NE(undead_fire, human_fire);

    bsa_teardown(&f);
}
#endif
