/* A Reforged model that stands for a classic one: the game counts in the classic file's times, and the renderer finds
 * the same animation in the other (games/warcraft-3/renderer/r_reforged.c). Linked into test_renderer_model. */
#include "test.h"
#include "games/warcraft-3/renderer/r_reforged.h"
#include "renderer/r_game.h"
#include "common/stb_slk.h"
#include <stdlib.h>

static handle_t trr_alloc(long size) { return calloc(1, (size_t)size); }
static void trr_free(handle_t mem) { free(mem); }
static refImport_t trr_saved;
#define TRR_BEGIN() (trr_saved = ri, ri.MemAlloc = trr_alloc, ri.MemFree = trr_free)
#define TRR_END() (ri = trr_saved)

static mdxSequence_t trr_own[] = {
    { .name = "Stand 1", .interval = { 0, 1800 } },
    { .name = "Stand 2", .interval = { 1800, 9800 } },
    { .name = "Walk 1", .interval = { 10000, 10500 } },
    { .name = "Walk Lumber 1", .interval = { 11000, 11500 } },
    { .name = "Attack 1", .interval = { 12000, 13500 }, .flags = 1 },
    { .name = "Attack 2", .interval = { 14000, 15000 }, .flags = 1 },
    { .name = "Death 1", .interval = { 16000, 18000 }, .flags = 1 },
};
static mdxSequence_t const trr_classic[] = {
    { .name = "Walk", .interval = { 1000, 2000 } },
    { .name = "Stand - 2", .interval = { 3000, 5000 } },
    { .name = "Attack - 2", .interval = { 6000, 7500 }, .flags = 1 },
    { .name = "Death", .interval = { 8000, 9000 }, .flags = 1 },
    { .name = "Portrait", .interval = { 10000, 11000 } },
};

static void trr_model(mdxModel_t *model) {
    uint8_t file[4 + 8 + sizeof(trr_classic)] = "MDLXSEQS";
    uint32_t const bytes = sizeof(trr_classic);
    memcpy(file + 8, &bytes, 4), memcpy(file + 12, trr_classic, bytes);
    *model = (mdxModel_t){ .version = MDX_VERSION_REFORGED, .sequences = trr_own, .num_sequences = 7 };
    R_RetimeModel(model, file, sizeof(file) - 1); /* cut short */
    T_EQ(model->num_retimes, 0u);
    R_RetimeModel(model, file, sizeof(file));
    T_EQ(model->num_retimes, 5u);
}

TEST(reforged_times, an_animation_is_found_under_its_other_name_and_time) {
    TRR_BEGIN();
    mdxModel_t model;
    trr_model(&model);
    T_EQ(R_RetimeFrame(&model, 6000, 0), 14000u); /* Attack - 2 is Attack 2, stretched so that the blow lands in time */
    T_EQ(R_RetimeFrame(&model, 7499, 0), 14999u);
    T_EQ(R_RetimeFrame(&model, 8999, 0), 17999u); /* the last of Death, where the body lies */
    T_EQ(R_RetimeFrame(&model, 10500, 0), R_RetimeFrame(&model, 10500, 0) % 1800); /* no Portrait: the first animation */
    T_EQ(R_RetimeFrame(&model, 99999, 0), 0u); /* in no animation */
    ri.MemFree(model.retimes);
    TRR_END();
}

TEST(reforged_times, a_loop_keeps_its_own_pace) {
    TRR_BEGIN();
    mdxModel_t model;
    trr_model(&model);
    T_EQ(R_RetimeFrame(&model, 1100, 0), 10100u); /* two steps of 500 ms in the classic 1000 */
    T_EQ(R_RetimeFrame(&model, 1600, 0), 10100u);
    T_EQ(R_RetimeFrame(&model, 4000, 0), 900u); /* Stand - 2 takes Stand 1, for Stand 2 would run at four times its pace */
    ri.MemFree(model.retimes);
    TRR_END();
}

/* A Reforged altar stands for 10 s where the classic one takes 1.7, and ran at six times its pace. */
TEST(reforged_times, a_longer_loop_spans_several_classic_ones) {
    TRR_BEGIN();
    mdxSequence_t own = { .name = "Stand Work 1", .interval = { 5000, 8000 } };
    mdxSequence_t const classic = { .name = "Stand Work", .interval = { 1000, 2000 } };
    uint8_t file[4 + 8 + sizeof(classic)] = "MDLXSEQS";
    uint32_t const bytes = sizeof(classic);
    memcpy(file + 8, &bytes, 4), memcpy(file + 12, &classic, bytes);
    mdxModel_t mdx = { .version = MDX_VERSION_REFORGED, .sequences = &own, .num_sequences = 1 };
    R_RetimeModel(&mdx, file, sizeof(file));
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    uint32_t old = 1000;
    for (uint32_t at = 400; at <= 6000; at += 400) { /* a snapshot every 400 ms; each is drawn twice */
        uint32_t const now = 1000 + at % 1000;
        FOR_LOOP(i, 2) {
            renderEntity_t ent = { .model = &model, .number = 77, .frame = now, .oldframe = old };
            R_RetimeEntities(&(viewDef_t){ .entities = &ent, .num_entities = 1 });
            T_EQ(ent.frame, 5000 + at % 3000);
            T_EQ(ent.oldframe, 5000 + (at - 400) % 3000);
        }
        old = now;
    }
    ri.MemFree(mdx.retimes);
    TRR_END();
}

/* Muradin's classic file says "Alternate Stand", and a guard tower is no cannon tower. */
TEST(reforged_times, words_count_in_any_order_and_a_lacking_one_most) {
    TRR_BEGIN();
    mdxSequence_t own[] = { { .name = "Stand 1", .interval = { 0, 1000 } }, { .name = "Stand Alternate 1", .interval = { 1000, 2000 } },
        { .name = "Stand Upgrade Second", .interval = { 2000, 3000 } }, { .name = "Stand Upgrade First Ready Attack", .interval = { 3000, 4000 } } };
    mdxSequence_t const classic[] = { { .name = "Alternate Stand - 1", .interval = { 0, 1000 } }, { .name = "Stand Upgrade First", .interval = { 1000, 2000 } } };
    uint8_t file[4 + 8 + sizeof(classic)] = "MDLXSEQS";
    uint32_t const bytes = sizeof(classic);
    memcpy(file + 8, &bytes, 4), memcpy(file + 12, classic, bytes);
    mdxModel_t model = { .version = MDX_VERSION_REFORGED, .sequences = own, .num_sequences = 4 };
    R_RetimeModel(&model, file, sizeof(file));
    T_EQ(R_RetimeFrame(&model, 0, 0), 1000u);
    T_EQ(R_RetimeFrame(&model, 1000, 0), 3000u);
    ri.MemFree(model.retimes);
    TRR_END();
}

/* A paused scene is drawn from the same entities again. */
TEST(reforged_times, an_entity_is_translated_once) {
    TRR_BEGIN();
    mdxModel_t mdx;
    trr_model(&mdx);
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    renderEntity_t ent = { .model = &model, .frame = 1200, .oldframe = 1100 };
    viewDef_t view = { .entities = &ent, .num_entities = 1 };
    FOR_LOOP(i, 2) {
        R_AdvanceFrameClocks(&view);
        T_EQ(ent.frame, 10200u);
        T_EQ(ent.oldframe, 10100u);
    }
    ri.MemFree(mdx.retimes);
    TRR_END();
}

TEST(reforged_times, a_worker_carries_lumber_in_the_same_step) {
    TRR_BEGIN();
    mdxModel_t model = { .version = MDX_VERSION_REFORGED, .sequences = trr_own, .num_sequences = 7 };
    T_EQ(R_ReforgedCarryFrame(&model, trr_own + 2, 10200, "Lumber"), 11200u);
    T_EQ(R_ReforgedCarryFrame(&model, trr_own + 2, 10200, "Gold"), 10200u); /* it has none: as it was */
    TRR_END();
}

TEST(reforged_times, off_asks_for_no_stand_in) {
    TRR_BEGIN();
    PATHSTR name;
    T_ASSERT(!R_ReforgedModelName("Units\\Human\\Footman\\Footman.mdx", name, sizeof(name)));
    TRR_END();
}

extern uint32_t test_reforged_groups; /* test_renderer_model.c */

static uint32_t trr_units(cstring_t filename, slkField_t const *schema, void **dest, uint32_t stride) {
    T_STREQ(filename, "Units\\UnitUI.slk");
    return Stb_SlkLoadBuffer("ID;PWXL;N;E\nB;X3;Y5;D0\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"sortUI\"\nC;X3;K\"file\"\n"
        "C;X1;Y2;K\"Othr\"\nC;X3;K\"units\\orc\\Thrall\\Thrall\"\nC;X1;Y3;K\"hfoo\"\nC;X3;K\"units\\human\\Footman\\Footman\"\n"
        "C;X1;Y4;K\"Ntin\"\nC;X2;K\"_\"\nC;X1;Y5;K\"ngir\"\nC;X3;K\"units\\creeps\\HeroTinkerRobot\\HeroTinkerRobot\"\nE\n",
        schema, dest, stride);
}

/* Each model follows the setting of its group. A hero is one by the unit table, not by its path. */
TEST(reforged_groups, a_model_follows_its_own_setting) {
    static struct { cstring_t name; reforgedGroup_t group; } const models[] = {
        { "Units\\Orc\\Thrall\\Thrall.mdx", REFORGED_HEROES }, { "units/orc/thrall/Thrall_Portrait.mdx", REFORGED_HEROES },
        { "Units\\Orc\\Thrall\\Thrall_V1.mdx", REFORGED_HEROES }, { "Units\\Orc\\Thrall\\ThrallWolf.mdx", REFORGED_UNITS },
        { "Units\\Human\\Footman\\Footman.mdx", REFORGED_UNITS },
        { "units\\creeps\\HeroTinkerRobot\\HeroTinkerRobot.mdx", REFORGED_UNITS },
        { "Buildings\\Orc\\GreatHall\\GreatHall.mdx", REFORGED_BUILDINGS },
        { "Abilities\\Spells\\Human\\Heal\\HealTarget.mdx", REFORGED_EFFECTS },
        { "Objects\\InventoryItems\\Shield\\Shield.mdx", REFORGED_EFFECTS },
        { "Doodads\\Terrain\\Tree\\Tree0.mdx", REFORGED_ENVIRONMENT }, { "Unitsmith\\Anvil.mdx", REFORGED_ENVIRONMENT },
    };
    PATHSTR name;
    TRR_BEGIN();
    ri.LoadSlk = trr_units;
    R_LoadHeroNames();
    FOR_LOOP(i, sizeof(models) / sizeof(*models)) {
        T_EQ(R_ReforgedGroupOf(models[i].name), models[i].group);
        test_reforged_groups = REFORGED_ANY | 1u << models[i].group;
        T_ASSERT(R_ReforgedModelName(models[i].name, name, sizeof(name)));
        T_STREQ(name + strlen(BZ_REFORGED_PREFIX), models[i].name);
        test_reforged_groups ^= 1u << models[i].group;
        T_ASSERT(!R_ReforgedModelName(models[i].name, name, sizeof(name)));
    }
    test_reforged_groups = 0;
    R_FreeHeroNames();
    TRR_END();
}

/* A prefix says which of the two files is meant, whatever the settings are: the page of pairs shows both at once. */
TEST(reforged_groups, a_prefix_outranks_the_settings) {
    uint32_t const groups = test_reforged_groups;
    PATHSTR name;
    FOR_LOOP(on, 2) {
        test_reforged_groups = on ? UINT32_MAX : 0;
        T_ASSERT(R_ReforgedModelName(BZ_CLASSIC_PREFIX "Units\\Human\\Footman\\Footman.mdx", name, sizeof(name)));
        T_STREQ(name, "Units\\Human\\Footman\\Footman.mdx");
        T_ASSERT(!R_ReforgedModelName(BZ_REFORGED_PREFIX "Units\\Human\\Footman\\Footman.mdx", name, sizeof(name)));
        T_ASSERT(R_GameAssetCandidate(BZ_CLASSIC_PREFIX "ReplaceableTextures\\CommandButtons\\BTNFootman.blp", name, sizeof(name)));
        T_STREQ(name, "ReplaceableTextures\\CommandButtons\\BTNFootman.blp");
    }
    test_reforged_groups = groups;
}
