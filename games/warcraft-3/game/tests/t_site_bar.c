#ifdef BZ_TESTS
/* The bar in the info panel of a Human building site: the client works it out from the two times that G_GetBuildQueue
 * sends (docs/games/warcraft-3/building-construction/status-panel-progress.md). */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define SITEBAR_BUILD_TIME 100 // seconds; the site's build time, so a second of one worker is a hundredth of the bar

/* TFT's stock Ahrp: each helper adds DataD, 0.6 of a worker. */
static char const sitebar_repair_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\n"
    "C;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\nC;X7;K\"DataC1\"\nC;X8;K\"DataD1\"\n"
    "C;X1;Y2;K\"Ahrp\"\nC;X2;K\"Arep\"\nC;X3;K\"mechanical,friend,nonancient,ground,air,structure\"\nC;X4;K50\n"
    "C;X5;K0.35\nC;X6;K1.5\nC;X7;K0.15\nC;X8;K0.6\n"
    "E\n";

/* A site with its first builder at work and a second Peasant beside it. */
typedef struct {
    UnitAbilities_t abils;
    UnitBalance_t balance;
    edict_t *builder, *helper, *building;
    construction_t *site;
    gameClient_t *client;
    slkTestData_t *rows, *old;
} siteBar_t;

static void sitebar_start(siteBar_t *fix, uint32_t time) {
    fix->rows = parse_slk_string(sitebar_repair_slk);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    reset_entities(); setup_test_world();
    level.time = time;
    fix->client = &game.clients[0];
    fix->abils = (UnitAbilities_t){ .abilList = "Ahrp" };
    fix->builder = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    fix->helper = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 32);
    fix->building = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 64, 0);
    fix->builder->data.UnitAbilities = fix->helper->data.UnitAbilities = &fix->abils;
    fix->builder->collision = fix->helper->collision = 16.0f; fix->building->collision = 32.0f;
    fix->builder->s.player = fix->helper->s.player = fix->building->s.player = fix->client->ps.number;
    fix->balance = *fix->building->data.UnitBalance;
    fix->balance.buildTime = SITEBAR_BUILD_TIME;
    fix->building->data.UnitBalance = &fix->balance;
    fix->building->health.max_value = 1000.0f; fix->building->health.value = 100.0f;
    fix->building->svflags |= SVF_MONSTER;
    fix->building->build = fix->building;
    fix->site = G_AddConstruction(fix->building);
    fix->site->type = CONSTRUCTION_HUMAN;
    fix->site->paused = true; /* its workers raise it, not the clock (g_building.c) */
    fix->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = fix->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 500;
    T_ASSERT(S_OrderRepair(fix->builder, fix->building, MAKEFOURCC('A','h','r','p')));
    T_EQ(fix->site->primary_builder, fix->builder);
}

static void sitebar_end(siteBar_t *fix) {
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* What the client draws at `now` (SCR_LayoutUpdateBuildQueue, client/cl_scrn.c). */
static float sitebar_bar(gameQueueItem_t const *item, uint32_t now) {
    if (item->flags & UI_BUILDQUEUE_ITEM_PAUSED) return item->progress;
    return now < item->endtime ? (float)(now - item->starttime) / (float)(item->endtime - item->starttime) : 1.0f;
}

/* Fix: helpers raise a site faster than the clock runs, so in a game's first half minute it can be further on than the
 * game is old. The start of the bar lies before time 0 then, and the bar was sent as one that begins now, empty. */
TEST(wc3_site_bar, shows_a_site_that_is_further_on_than_the_game_is_old) {
    siteBar_t fix;
    gameQueueItem_t queue[2];
    sitebar_start(&fix, 12000);
    G_SetConstructionProgress(fix.building, 0.30f); /* 30 s of work, 12 s after the start */
    T_EQ(G_GetBuildQueue(fix.building, queue, 2), 1);
    T_ASSERT(!(queue[0].flags & UI_BUILDQUEUE_ITEM_PAUSED));
    T_FEQ(sitebar_bar(queue, level.time), 0.30f, 0.001f);
    T_EQ(queue[0].endtime, 82000u); /* and it ends with the 70 s that are left */
    G_SetConstructionProgress(fix.building, 0.99f);
    T_EQ(G_GetBuildQueue(fix.building, queue, 2), 1);
    T_FEQ(sitebar_bar(queue, level.time), 0.99f, 0.001f);
    level.time = 500000; /* later the start is where it was */
    T_EQ(G_GetBuildQueue(fix.building, queue, 2), 1);
    T_EQ(queue[0].starttime, 401000u);
    T_EQ(queue[0].endtime, 501000u);
    sitebar_end(&fix);
}

/* The bar runs on the client between two layouts, so it needs the site's speed, and a new layout when that changes. It
 * ran at one worker's speed and fell behind the site. */
TEST(wc3_site_bar, keeps_up_with_a_site_that_has_a_helper) {
    siteBar_t fix;
    gameQueueItem_t queue[2];
    gameClient_t *saved_client;
    sitebar_start(&fix, 500000);
    fix.client->connected = true;
    G_SelectEntity(fix.client, fix.building);
    fix.client->infopanel.count = -1; /* the panel is sent */
    T_ASSERT(S_OrderRepair(fix.helper, fix.building, MAKEFOURCC('A','h','r','p')));
    T_FEQ(fix.site->speed, 1.6f, 0.001f);
    T_EQ(fix.client->infopanel.count, 0); /* and is sent again */
    T_EQ(G_GetBuildQueue(fix.building, queue, 2), 1);
    saved_client = g_edicts[0].client; g_edicts[0].client = NULL;
    FOR_LOOP(i, 10000 / FRAMETIME)
        level.time += FRAMETIME, fix.builder->currentmove->think(fix.builder), fix.helper->currentmove->think(fix.helper);
    T_FEQ(fix.site->progress, 16000.0f, 200.0f);
    T_FEQ(sitebar_bar(queue, level.time), 0.16f, 0.003f);
    fix.client->infopanel.count = -1;
    S_CancelRepair(fix.helper);
    g_edicts[0].client = saved_client;
    T_FEQ(fix.site->speed, 1.0f, 0.001f);
    T_EQ(fix.client->infopanel.count, 0);
    sitebar_end(&fix);
}
#endif
