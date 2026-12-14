#ifdef BZ_TESTS
/*
 * What SetProduce answers. 1.29.2's common.ai ends StartUnit with "give the AI a chance to make the units (it may not
 * be able to right now but that doesn't stop us from trying other units after this as long as we have enough money to
 * make this AND the needed, unbuilt ones)" and "return SetProduce(afford_qty,unitid,town)", and OneBuildLoop leaves
 * the pass on false: "if not StartUnit(qty,id,build_town[index]) then return". StartUnit's own false is "we're
 * waiting on gold/wood; pause build orders". The native answered false whenever nothing started at that instant (the
 * Altar unfinished, the hall's queue full, another worker's footprint pending), so every later entry of the build
 * order was skipped for the pass.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void setup_test_world(void);
void unit_stand(edict_t *self);

enum {
    SPR_HALL = MAKEFOURCC('h','t','o','w'),
    SPR_ALTAR = MAKEFOURCC('h','a','l','t'),
    SPR_FARM = MAKEFOURCC('h','h','o','u'),
    SPR_PEASANT = MAKEFOURCC('h','p','e','a'),
    SPR_HERO = MAKEFOURCC('H','p','a','l'),
    SPR_PLAYER = 2, // player slot; the bot fixtures' usual computer player
    SPR_CELLS = 128, // pathmap cells per side; 4096 world units, room for the build search around the hall
};

static const char spr_balance_slk[] =
    "ID;PWXL;N;E\nB;X8;Y6;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"type\"\nC;X8;K\"fused\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K400\nC;X3;K200\nC;X4;K1500\nC;X5;K180\nC;X6;K1\nC;X7;K\"TownHall,Mechanical\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\n"
    "C;X1;Y4;K\"hhou\"\nC;X2;K80\nC;X3;K20\nC;X4;K500\nC;X5;K35\nC;X6;K1\n"
    "C;X1;Y5;K\"hpea\"\nC;X2;K75\nC;X4;K220\nC;X5;K15\nC;X8;K1\n"
    "C;X1;Y6;K\"Hpal\"\nC;X2;K425\nC;X3;K100\nC;X4;K650\nC;X5;K55\nC;X8;K5\nE\n";
static const char spr_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y6;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y4;K\"hhou\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y5;K\"hpea\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y6;K\"Hpal\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
/* HumanUnitFunc.txt's shape: the hall trains Peasants, the Altar the Paladin, the Peasant builds all three. */
static const char spr_profile_slk[] =
    "ID;PWXL;N;E\nB;X4;Y6;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Trains\"\nC;X3;K\"Builds\"\nC;X4;K\"Revive\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K\"hpea\"\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K\"Hpal\"\nC;X4;K\"1\"\n"
    "C;X1;Y4;K\"hhou\"\n"
    "C;X1;Y5;K\"hpea\"\nC;X3;K\"htow,halt,hhou\"\n"
    "C;X1;Y6;K\"Hpal\"\nE\n";

static UnitAbilities_t const spr_peasant_abilities = { .abilList = "Ahar" };

/* The swapped-in unit tables of one test and the ones they replaced. */
typedef struct {
    slkTestData_t *balance, *ui, *profile, *old_balance, *old_ui, *old_profile;
    player_t *player;
} sprFix_t;

static sprFix_t spr_install(void) {
    static uint8_t pathmap[SPR_CELLS * SPR_CELLS];
    sprFix_t f = { parse_slk_string(spr_balance_slk), parse_slk_string(spr_ui_slk), parse_slk_string(spr_profile_slk) };
    gameClient_t *client = &game.clients[SPR_PLAYER];
    reset_entities();
    setup_test_world();
    setup_test_pathmap(SPR_CELLS, SPR_CELLS, pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-512.0f, -512.0f}, .max = {3584.0f, 3584.0f}));
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    f.old_profile = G_SetProfileRows(f.profile);
    client->ps.number = SPR_PLAYER;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_HERO_TOKENS] = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    f.player = &client->ps;
    return f;
}

static void spr_restore(sprFix_t f) {
    G_BotStop(SPR_PLAYER);
    reset_entities();
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.profile);
    free_slk_rows(f.ui);
    free_slk_rows(f.balance);
}

static edict_t *spr_unit(uint32_t class_id, float x, float y) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = SPR_PLAYER; unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand; unit->targtype = TARG_GROUND;
    if (class_id == SPR_PEASANT) unit->data.UnitAbilities = &spr_peasant_abilities;
    return unit;
}

static int32_t spr_count(uint32_t class_id) {
    int32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id) count++;
    return count;
}

/* Starts the script and runs its first pass; a script that hit MissingAIAction has a pending runtime error. */
static bool spr_script(sprFix_t const *f, cstring_t script) {
    if (!G_BotStart(f->player, script, BOT_MELEE)) return false;
    G_BotRunFrame();
    return level.bots[SPR_PLAYER].vm && !jass_rterror_pending(level.bots[SPR_PLAYER].vm);
}

/* human.ai's opening: SetBuildUnit(1, hero_id), then Peasants, Footmen and Farms, while the Altar is being built. */
TEST(wc3_ai_setproduce, a_hero_waiting_for_its_altar_is_accepted_and_the_pass_goes_on) {
    sprFix_t f = spr_install();
    edict_t *hall = spr_unit(SPR_HALL, 1024, 1024), *altar = spr_unit(SPR_ALTAR, 1024, 1536);

    G_AddConstruction(altar);
    T_ASSERT(spr_script(&f, "test_set_produce_waiting.ai"));
    T_NULL(altar->build);
    T_EQ(spr_count(SPR_HERO), 0);
    T_EQ(G_ProductionQueueCount(hall), 1);
    if (hall->build) T_EQ(hall->build->class_id, SPR_PEASANT);
    /* Nothing was charged for what only waits: one Peasant's 75 gold left the 5000. */
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - 75);
    spr_restore(f);
}

/* Building placement is one footprint at a time: the Farm asked for behind the Altar waits and is no refusal. */
TEST(wc3_ai_setproduce, a_building_behind_a_pending_footprint_is_accepted_and_queues_nothing) {
    sprFix_t f = spr_install();
    edict_t *hall = spr_unit(SPR_HALL, 1024, 1024);
    edict_t *first = spr_unit(SPR_PEASANT, 1024, 1024 - 200), *second = spr_unit(SPR_PEASANT, 1024 + 64, 1024 - 200);
    uint32_t projects[2];

    T_ASSERT(spr_script(&f, "test_set_produce_builders.ai"));
    projects[0] = first->orders ? first->orders->build_project : 0;
    projects[1] = second->orders ? second->orders->build_project : 0;
    T_ASSERT((projects[0] == SPR_ALTAR && !projects[1]) || (projects[1] == SPR_ALTAR && !projects[0]));
    T_EQ(G_ProductionQueueCount(hall), 1);
    /* One Peasant and the one Altar order were paid for (a building is charged at its order, #1704); no Farm was
     * ordered at all. */
    T_EQ(f.player->stats[PLAYERSTATE_RESOURCE_GOLD], 5000 - 75 - G_UnitBalance(SPR_ALTAR)->goldCost);
    T_EQ(spr_count(SPR_FARM), 0);
    spr_restore(f);
}

/* The engine's own callers still learn whether anything started: a guard post spends a replacement only on a unit
 * that entered a queue, so G_BotProduce keeps answering that and only the native answers "accepted". */
TEST(wc3_ai_setproduce, the_engine_entry_point_still_reports_what_started) {
    sprFix_t f = spr_install();
    edict_t *hall = spr_unit(SPR_HALL, 1024, 1024), *altar = spr_unit(SPR_ALTAR, 1024, 1536);

    G_AddConstruction(altar);
    T_ASSERT(spr_script(&f, "test_idle.ai"));
    T_ASSERT(!G_BotProduce(f.player, 1, SPR_HERO, -1));
    T_ASSERT(G_BotProduce(f.player, 1, SPR_PEASANT, -1));
    T_EQ(G_ProductionQueueCount(hall), 1);
    spr_restore(f);
}

#endif
