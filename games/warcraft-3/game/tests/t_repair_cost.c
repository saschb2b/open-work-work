#ifdef BZ_TESTS
/* #3322: what a repair costs and when 1.29.2 asks for it (tools/parity/probes/repair-cost.j). Gold and lumber are paid
 * in advance, one at a time, the first of each as the work begins. Each payment, and each full second a resource goes
 * without one, wants one of everything the repair costs. The order wants the same, and answers false without an event.
 * Ours took every order, paid afterwards and named nothing after a click.
 * See docs/games/warcraft-3/building-construction/repair-orders.md. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

static char const rcost_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\n"
    "C;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"DataC1\"\nC;Y1;X8;K\"DataD1\"\nC;Y1;X9;K\"levels\"\n"
    "C;Y2;X1;K\"Ahrp\"\nC;Y2;X2;K\"Arep\"\nC;Y2;X3;K\"mechanical,friend,nonancient,ground,air,structure\"\n"
    "C;Y2;X4;K50\nC;Y2;X5;K0.35\nC;Y2;X6;K1.5\nC;Y2;X7;K0.15\nC;Y2;X8;K0.6\nC;Y2;X9;K1\nE\n";

/* The stock rows of the probe's targets: life, repair price and repair time. */
typedef struct { float life; int32_t gold, lumber, seconds; } rcostKind_t;
static rcostKind_t const rcost_farm = { 500, 80, 20, 35 };
static rcostKind_t const rcost_mill = { 900, 120, 0, 60 };
static rcostKind_t const rcost_castle = { 2500, 1065, 625, 120 };
static rcostKind_t const rcost_haven = { 1500, 400, 195, 3 };
static rcostKind_t const rcost_altar = { 900, 180, 50, 60 };
static rcostKind_t const rcost_hut = { 125, 0, 0, 3 };
static rcostKind_t const rcost_ziggurat = { 550, 150, 50, 50 };

typedef struct {
    slkTestData_t *rows, *old;
    void (*write)(pfWriteType_t, void const *);
    UnitBalance_t balance;
    gameClient_t *client;
    edict_t *player, *worker, *building;
} rcost_t;

static char rcost_text[256]; /* the last command error line written to the player */
static bool rcost_armed;     /* the layer byte of the command error was the last header byte */

static void rcost_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE && data) rcost_armed = *(int32_t const *)data == WC3_LAYER_COMMAND_ERROR;
    if (type != PF_UIFRAME || !data || !rcost_armed) return;
    uiFrame_t const *frame = data;
    if (frame->text && frame->text[0]) strlcpy(rcost_text, frame->text, sizeof(rcost_text)), rcost_armed = false;
}

static edict_t *rcost_unit(uint32_t class_id, vec2_t at, bool worker) {
    static UnitAbilities_t const repair = { .abilList = "Ahrp" }, none = { .abilList = "" };
    edict_t *unit = alloc_test_unit(class_id, at.x, at.y);
    unit->data.UnitAbilities = (UnitAbilities_t *)(worker ? &repair : &none);
    unit->s.player = 0, unit->targtype = worker ? TARG_GROUND : TARG_STRUCTURE, unit->svflags |= SVF_MONSTER;
    unit->movetype = worker ? MOVETYPE_STEP : MOVETYPE_NONE;
    unit->collision = worker ? 16.0f : 32.0f, unit->unitinfo.MoveSpeed = worker ? 270 : 0;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static void rcost_money(rcost_t *w, uint32_t gold, uint32_t lumber) {
    w->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = gold, w->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = lumber;
}

static bool rcost_left(rcost_t const *w, uint32_t gold, uint32_t lumber) {
    return w->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] == gold &&
        w->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] == lumber;
}

/* Player 0's Peasant `away` from a building with 400 life missing, or four fifths of a small one's. */
static void rcost_begin(rcost_t *w, rcostKind_t const *kind, float away) {
    memset(w, 0, sizeof(*w));
    reset_entities();
    setup_test_world();
    w->write = gi.Write, gi.Write = rcost_write, rcost_text[0] = '\0';
    w->player = &g_edicts[0], w->client = &game.clients[0];
    w->player->client = w->client, w->client->ps.number = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    G_SetClientConnected(w->player, true);
    w->rows = parse_slk_string(rcost_abilities), w->old = G_SetSLKRows("AbilityData", w->rows);
    T_ASSERT(G_TestPushAbilityConfig("[Ahrp]\nOrder=repair\nOrderon=repairon\nOrderoff=repairoff\n"
                                     "[Errors]\nNogold=Not enough gold.\nNolumber=Not enough lumber.\n"
                                     "RepairHPmaxed=Target is not damaged.\n"));
    w->worker = rcost_unit(MAKEFOURCC('h','p','e','a'), MAKE(vec2_t, 0, 0), true);
    w->building = rcost_unit(MAKEFOURCC('h','b','a','r'), MAKE(vec2_t, away, 0), false);
    w->balance = *w->building->data.UnitBalance;
    w->balance.goldRep = kind->gold, w->balance.lumberRep = kind->lumber;
    w->balance.reptm = w->balance.buildTime = kind->seconds;
    w->balance.healthRegenType = "none";
    w->building->data.UnitBalance = &w->balance;
    w->building->health.max_value = kind->life;
    w->building->health.value = kind->life - MIN(400.0f, kind->life * 0.8f);
}

static void rcost_end(rcost_t *w) {
    gi.Write = w->write;
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
    reset_entities();
}

static bool rcost_order(rcost_t *w) { return G_IssueUnitTargetOrder(w->worker, "repair", w->building, false, 0); }

static bool rcost_works(rcost_t const *w) { return w->worker->build == w->building; }

/* Whole game frames; the first call of a test starts the script machine they need, so one world per test runs them. */
static void rcost_frames(uint32_t count) {
    if (!level.started) {
        level.started = level.scriptsStarted = true;
        T_ASSERT(run_test_jass("function rc_pause takes unit u, boolean on returns nothing\n  call PauseUnit(u, on)\nendfunction\n"
                               "function main takes nothing returns nothing\nendfunction\n"));
    }
    FOR_LOOP(i, count) level.time += FRAMETIME, globals.RunFrame();
}

/* A map's PauseUnit, once the script machine runs. */
static void rcost_pause(edict_t *unit, bool on) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "rc_pause"));
    jass_pushlighthandle(level.vm, unit, "unit");
    jass_pushboolean(level.vm, on);
    jass_call(level.vm, 2);
}

/* Frames until the worker leaves the building, `most` at the most. */
static uint32_t rcost_until_stop(rcost_t *w, uint32_t most) {
    FOR_LOOP(i, most) {
        if (!rcost_works(w)) return i;
        rcost_frames(1);
    }
    return most;
}

static void rcost_refusal(rcostKind_t const *kind, uint32_t gold, uint32_t lumber, bool taken) {
    rcost_t w;
    rcost_begin(&w, kind, 64.0f);
    rcost_money(&w, gold, lumber);
    T_EQ(rcost_order(&w), taken);
    T_EQ(rcost_works(&w), taken);
    T_EQ(G_GetCurrentOrderId(w.worker), taken ? G_OrderId("repair") : 0);
    if (!taken) T_ASSERT(rcost_left(&w, gold, lumber));
    rcost_end(&w);
}

TEST(wc3_repair_cost, an_order_wants_one_of_everything_the_repair_costs) {
    rcost_refusal(&rcost_farm, 0, 0, false);
    rcost_refusal(&rcost_farm, 500, 0, false);
    rcost_refusal(&rcost_farm, 0, 500, false);
    rcost_refusal(&rcost_farm, 1, 1, true);
    rcost_refusal(&rcost_haven, 1, 1, true); /* 31 gold a second, and still one will do */
    rcost_refusal(&rcost_mill, 0, 1, false);
    rcost_refusal(&rcost_mill, 1, 0, true);
    rcost_refusal(&rcost_hut, 0, 0, true);
}

TEST(wc3_repair_cost, a_refused_order_leaves_the_one_before_it) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    T_ASSERT(G_IssueUnitPointOrder(w.worker, "move", &MAKE(vec2_t, -600, 0), false, 0, 0.0f));
    rcost_money(&w, 0, 0);
    T_ASSERT(!rcost_order(&w));
    T_EQ(G_GetCurrentOrderId(w.worker), G_OrderId("move"));
    rcost_end(&w);
}

/* 1.29.2's Farm at 500 gold and 500 lumber: 499 499 as the work begins, a gold every 1.875 s, a lumber after 7.5 s. */
TEST(wc3_repair_cost, the_price_is_paid_one_by_one_in_advance) {
    static struct { uint32_t frame, gold, lumber; } const paid[] = {
        { 0, 499, 499 }, { 18, 499, 499 }, { 19, 498, 499 }, { 37, 498, 499 }, { 38, 497, 499 },
        { 57, 496, 499 }, { 74, 496, 499 }, { 75, 495, 498 }, { 90, 495, 498 } };
    rcost_t w;
    uint32_t frame = 0;
    rcost_begin(&w, &rcost_farm, 64.0f);
    rcost_money(&w, 500, 500);
    T_ASSERT(rcost_order(&w));
    FOR_LOOP(i, sizeof(paid) / sizeof(*paid)) {
        rcost_frames(paid[i].frame - frame), frame = paid[i].frame;
        T_EQ(w.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], paid[i].gold);
        T_EQ(w.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], paid[i].lumber);
    }
    T_FEQ(w.building->health.value, 100.0f + 9.0f * 500.0f / 52.5f, 0.1f);
    rcost_end(&w);
}

static void rcost_stops(rcostKind_t const *kind, uint32_t gold, uint32_t lumber, uint32_t frames, uint32_t left_gold,
                        uint32_t left_lumber) {
    rcost_t w;
    rcost_begin(&w, kind, 64.0f);
    rcost_money(&w, gold, lumber);
    float const life = w.building->health.value, rate = kind->life / ((float)kind->seconds * 1.5f);
    T_ASSERT(rcost_order(&w));
    T_EQ(rcost_until_stop(&w, 100), frames);
    T_EQ(w.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], left_gold);
    T_EQ(w.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], left_lumber);
    T_FEQ(w.building->health.value - life, rate * (float)frames * 0.1f, 0.1f);
    T_EQ(G_GetCurrentOrderId(w.worker), 0);
    T_STREQ(rcost_text, ""); /* 1.29.2 says nothing as the money runs out (input-repair-cost.j, s7) */
    rcost_end(&w);
}

/* Each full second a resource goes without a payment wants one of everything. */
TEST(wc3_repair_cost, the_last_gold_and_lumber_last_a_second) { rcost_stops(&rcost_farm, 1, 1, 10, 0, 0); }

TEST(wc3_repair_cost, a_gold_left_without_a_lumber_lasts_a_second) { rcost_stops(&rcost_farm, 2, 1, 10, 1, 0); }

/* The last gold goes at 3.8 s, and the lumber, paid at the start, asks at its fourth second. */
TEST(wc3_repair_cost, the_slower_resource_asks_for_the_faster_one) { rcost_stops(&rcost_farm, 3, 3, 40, 0, 2); }

TEST(wc3_repair_cost, a_repair_for_gold_alone_lasts_a_second_on_the_last) { rcost_stops(&rcost_mill, 1, 0, 10, 0, 0); }

/* Both resources of a Castle fall due within the second, so only the payments ask: at 1.0 s the gold of the second case
 * is gone, and the work goes on to 1.5 s. */
TEST(wc3_repair_cost, a_dear_repair_stops_at_the_next_payment) { rcost_stops(&rcost_castle, 1, 1, 5, 0, 0); }

TEST(wc3_repair_cost, a_dear_repair_outlasts_the_second) { rcost_stops(&rcost_castle, 3, 3, 15, 0, 1); }

TEST(wc3_repair_cost, the_dearest_repair_stops_in_a_frame) { rcost_stops(&rcost_haven, 1, 1, 1, 0, 0); }

TEST(wc3_repair_cost, a_payment_wants_the_other_resource_too) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    rcost_money(&w, 500, 500);
    T_ASSERT(rcost_order(&w));
    rcost_frames(34);
    T_ASSERT(rcost_left(&w, 498, 499));
    rcost_money(&w, 498, 0);
    T_EQ(rcost_until_stop(&w, 100), 4); /* 3.75 s: a gold is due */
    T_ASSERT(rcost_left(&w, 498, 0));
    rcost_end(&w);
}

TEST(wc3_repair_cost, a_worker_that_arrives_without_money_does_not_begin) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 400.0f);
    rcost_money(&w, 500, 500);
    T_ASSERT(rcost_order(&w));
    rcost_frames(2);
    T_ASSERT(rcost_works(&w) && rcost_left(&w, 500, 500));
    rcost_money(&w, 0, 0);
    T_ASSERT(rcost_until_stop(&w, 100) < 100);
    T_FEQ(w.building->health.value, 100.0f, 0.01f);
    T_EQ(G_GetCurrentOrderId(w.worker), 0);
    rcost_end(&w);
}

TEST(wc3_repair_cost, a_free_repair_runs_to_its_end_without_money) {
    rcost_t w;
    rcost_begin(&w, &rcost_hut, 64.0f);
    T_ASSERT(rcost_order(&w));
    T_ASSERT(rcost_until_stop(&w, 100) < 100);
    T_FEQ(w.building->health.value, rcost_hut.life, 0.01f);
    T_ASSERT(rcost_left(&w, 0, 0));
    rcost_end(&w);
}

/* #3274: the worker sees that its target is whole only as it looks at the purse, with a payment and each full second
 * after one. 1.29.2 worked on a Farm 15 short until 1.89 s, its second gold, and on a Ziggurat 15 short until 2.01 s,
 * the lumber's second second, with a third of a point still missing (work-spell-events.j). */
static void rcost_mends(rcostKind_t const *kind, uint32_t frames) {
    rcost_t w;
    rcost_begin(&w, kind, 64.0f);
    rcost_money(&w, 500, 500);
    w.building->health.value = kind->life - 15.0f;
    T_ASSERT(rcost_order(&w));
    T_EQ(rcost_until_stop(&w, 100), frames);
    T_FEQ(w.building->health.value, kind->life, 0.01f);
    rcost_end(&w);
}

TEST(wc3_repair_cost, a_mended_farm_ends_the_work_at_its_next_gold) { rcost_mends(&rcost_farm, 19); }

TEST(wc3_repair_cost, a_ziggurat_ends_it_with_less_than_a_point_missing) { rcost_mends(&rcost_ziggurat, 20); }

/* A script heals the Farm at 0.3 s (worker-ends.j): the Peasant works on to the full second and pays nothing for it. */
TEST(wc3_repair_cost, a_healed_target_keeps_its_worker_until_it_looks) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    rcost_money(&w, 500, 500);
    T_ASSERT(rcost_order(&w));
    rcost_frames(3);
    G_SetHealth(w.building, rcost_farm.life);
    rcost_frames(6);
    T_ASSERT(rcost_works(&w));
    T_EQ(G_GetCurrentOrderId(w.worker), G_OrderId("repair"));
    T_EQ(rcost_until_stop(&w, 100), 1);
    T_ASSERT(rcost_left(&w, 499, 499));
    T_EQ(G_GetCurrentOrderId(w.worker), 0);
    rcost_end(&w);
}

TEST(wc3_repair_cost, auto_repair_picks_nothing_it_cannot_pay) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    w.worker->runtime.acquisition_range = 600.0f;
    T_ASSERT(S_SetRepairAutocast(w.worker, true));
    rcost_frames(30);
    T_ASSERT(!rcost_works(&w));
    T_EQ(G_GetCurrentOrderId(w.worker), 0);
    rcost_money(&w, 500, 500);
    rcost_frames(30);
    T_ASSERT(rcost_works(&w));
    rcost_end(&w);
}

/* 1.29.2 takes the right-click, walks up and stands (input-repair-cost.j, s5). */
TEST(wc3_repair_cost, a_right_click_without_money_walks_up) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 400.0f);
    T_ASSERT(G_IssueUnitTargetOrder(w.worker, "smart", w.building, false, 0));
    T_ASSERT(!rcost_works(&w));
    rcost_frames(40);
    T_ASSERT(w.worker->s.origin2.x > 200.0f);
    T_FEQ(w.building->health.value, 100.0f, 0.01f);
    rcost_end(&w);
}

static void rcost_click(rcostKind_t const *kind, uint32_t gold, uint32_t lumber, bool whole, cstring_t said) {
    rcost_t w;
    rcost_begin(&w, kind, 64.0f);
    rcost_money(&w, gold, lumber);
    if (whole) w.building->health.value = w.building->health.max_value;
    G_SelectEntity(w.client, w.worker);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "Ahrp" });
    T_ASSERT(w.client->menu.on_entity_selected != NULL);
    rcost_text[0] = '\0';
    if (w.client->menu.on_entity_selected) /* false keeps the cursor */
        T_EQ(w.client->menu.on_entity_selected(w.player, w.building), !*said);
    T_STREQ(rcost_text, said);
    T_EQ(rcost_works(&w), !*said);
    rcost_end(&w);
}

TEST(wc3_repair_cost, a_click_names_the_resource_that_is_missing) {
    rcost_click(&rcost_farm, 0, 0, false, "Not enough gold.");
    rcost_click(&rcost_farm, 0, 500, false, "Not enough gold.");
    rcost_click(&rcost_farm, 500, 0, false, "Not enough lumber.");
    rcost_click(&rcost_farm, 0, 0, true, "Target is not damaged.");
    rcost_click(&rcost_farm, 1, 1, false, "");
}

/* A paused Farm of Player 0's, its foundation just laid. */
static construction_t *rcost_site(rcost_t *w) {
    construction_t *site = G_AddConstruction(w->building);
    site->type = CONSTRUCTION_HUMAN, site->paused = true;
    w->building->health.value = 50.0f;
    return site;
}

TEST(wc3_repair_cost, building_on_alone_is_free) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_frames(30);
    T_ASSERT(rcost_works(&w) && site->primary_builder == w.worker);
    T_FEQ(site->progress, 3000.0f, 1.0f);
    T_ASSERT(rcost_left(&w, 0, 0));
    rcost_end(&w);
}

/* Another Peasant beside the first, ordered to the same building. */
static edict_t *rcost_join(rcost_t *w, float x, float y) {
    edict_t *worker = rcost_unit(MAKEFOURCC('h','p','e','a'), MAKE(vec2_t, x, y), true);
    T_ASSERT(G_IssueUnitTargetOrder(worker, "repair", w->building, false, 0));
    return worker;
}

typedef struct { uint32_t frame, gold, lumber; } rcostPaid_t;

static void rcost_rhythm(rcost_t *w, rcostPaid_t const *paid, uint32_t count) {
    uint32_t frame = 0;
    FOR_LOOP(i, count) {
        rcost_frames(paid[i].frame - frame), frame = paid[i].frame;
        T_EQ(w->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], paid[i].gold);
        T_EQ(w->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], paid[i].lumber);
    }
}

/* Each of two workers at a finished Farm pays by itself: 498 498 at once, and two gold every 1.875 s. */
TEST(wc3_repair_cost, two_workers_at_a_finished_building_pay_each) {
    static rcostPaid_t const paid[] = { { 0, 498, 498 }, { 18, 498, 498 }, { 19, 496, 498 }, { 38, 494, 498 } };
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    rcost_money(&w, 500, 500);
    T_ASSERT(rcost_order(&w));
    rcost_join(&w, 0, 48);
    rcost_rhythm(&w, paid, sizeof(paid) / sizeof(*paid));
    rcost_end(&w);
}

/* 1.29.2's helper pays DataC of the price by the site's progress, 1.6 times the clock: a gold every 1.823 s. */
TEST(wc3_repair_cost, a_helper_pays_by_the_speed_of_the_building) {
    static rcostPaid_t const paid[] = {
        { 0, 499, 499 }, { 18, 499, 499 }, { 19, 498, 499 }, { 37, 497, 499 }, { 72, 496, 499 }, { 73, 495, 498 } };
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    rcost_join(&w, 0, 48);
    rcost_rhythm(&w, paid, sizeof(paid) / sizeof(*paid));
    rcost_end(&w);
}

/* Two pay by one meter: twice DataC at 2.2 times the clock, a gold every 0.663 s and a lumber every 2.65 s. */
TEST(wc3_repair_cost, two_helpers_pay_by_one_meter) {
    static rcostPaid_t const paid[] = { { 0, 498, 498 }, { 6, 498, 498 }, { 7, 497, 498 }, { 13, 497, 498 },
        { 14, 496, 498 }, { 20, 495, 498 }, { 26, 495, 498 }, { 27, 494, 497 }, { 34, 493, 497 } };
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    rcost_join(&w, 0, 48);
    rcost_join(&w, 0, -48);
    rcost_rhythm(&w, paid, sizeof(paid) / sizeof(*paid));
    rcost_end(&w);
}

/* 1.29.2's Altar of Kings (leave-altar): a gold due within the second stays for its time when a helper comes, a lumber
 * further off is paid at once. The gold paid at 0 s comes round after the 1.389 s it had alone, then every 0.265 s. */
TEST(wc3_repair_cost, a_new_helper_pays_only_what_is_not_due_soon) {
    static rcostPaid_t const last[] = { { 0, 499, 497 }, { 5, 499, 497 }, { 6, 498, 497 }, { 9, 497, 497 },
        { 10, 497, 496 }, { 12, 496, 496 } };
    rcost_t w;
    rcost_begin(&w, &rcost_altar, 64.0f);
    rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    rcost_join(&w, 0, 48);
    T_ASSERT(rcost_left(&w, 499, 499));
    rcost_frames(5);
    rcost_join(&w, 0, -48);
    T_ASSERT(rcost_left(&w, 499, 498));
    rcost_frames(3);
    rcost_join(&w, 64, 90);
    rcost_rhythm(&w, last, sizeof(last) / sizeof(*last));
    rcost_end(&w);
}

/* The same as one leaves: the lumber 2 s off is paid at once, the gold 0.06 s off at its time. */
TEST(wc3_repair_cost, the_others_pay_on_when_a_helper_leaves) {
    static rcostPaid_t const left[] = { { 0, 498, 497 }, { 1, 497, 497 }, { 18, 497, 497 }, { 19, 496, 497 } };
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    rcost_join(&w, 0, 48);
    edict_t *second = rcost_join(&w, 0, -48);
    rcost_frames(6);
    T_ASSERT(rcost_left(&w, 498, 498));
    T_ASSERT(unit_issueimmediateorder(second, "stop"));
    rcost_rhythm(&w, left, sizeof(left) / sizeof(*left));
    rcost_end(&w);
}

/* When the first builder leaves, a helper takes over a full second after he began and pays no more. Until then nobody
 * pays. The other one begins anew with a gold and a lumber, by the 1.0 the building goes up with then: a gold every
 * 2.917 s (repair-takeover.j, #3355). Ours took over at once and went on at 1.6. */
TEST(wc3_repair_cost, a_new_first_builder_starts_the_payments_over) {
    static rcostPaid_t const after[] = { { 4, 498, 498 }, { 5, 497, 497 }, { 34, 497, 497 }, { 35, 496, 497 } };
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    edict_t *first = rcost_join(&w, 0, 48);
    rcost_frames(3);
    rcost_join(&w, 0, -48);
    rcost_frames(2);
    T_ASSERT(unit_issueimmediateorder(w.worker, "stop"));
    rcost_rhythm(&w, after, sizeof(after) / sizeof(*after));
    T_ASSERT(site->primary_builder == first);
    rcost_end(&w);
}

/* #3355: each helper of a building site looks every full second of his own work whether it has its first builder, and the
 * first to find none is it from then on. Without one the building stands still. */
TEST(wc3_repair_cost, a_helper_takes_over_at_his_next_full_second) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    rcost_frames(3);
    edict_t *helper = rcost_join(&w, 0, 48); /* at 0.3 s, so he looks at 1.3 s and at 2.3 s */
    rcost_frames(11);
    T_FEQ(site->progress, 300.0f + 1100.0f * 1.6f, 1.0f);
    T_ASSERT(unit_issueimmediateorder(w.worker, "stop"));
    float const progress = site->progress, life = w.building->health.value;
    rcost_frames(8);
    T_FEQ(site->progress, progress, 0.01f);
    T_FEQ(w.building->health.value, life, 0.01f);
    T_NULL(site->primary_builder);
    T_ASSERT(helper->build == w.building);
    rcost_frames(1);
    T_ASSERT(site->primary_builder == helper && G_GetBuildwork(helper)->primary);
    rcost_frames(10);
    T_FEQ(site->progress, progress + 1000.0f, 1.0f);
    rcost_end(&w);
}

/* RemoveUnit takes the first builder away at once, also for a helper who looks in the same frame (repair-leader.j). */
TEST(wc3_repair_cost, a_removed_first_builder_is_missed_in_the_same_frame) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    edict_t *helper = rcost_join(&w, 0, 48);
    rcost_frames(9);
    level.time += FRAMETIME;
    G_DeferScriptUnitRemoval(w.worker);
    globals.RunFrame();
    T_ASSERT(site->primary_builder == helper && G_GetBuildwork(helper)->primary);
    rcost_end(&w);
}

/* The speed is counted as a helper comes or leaves, not as a first builder begins: that is 1.0 whoever helps. */
TEST(wc3_repair_cost, the_speed_is_counted_as_helpers_come_and_go) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    T_FEQ(site->speed, 1.0f, 0.001f);
    edict_t *first = rcost_join(&w, 0, 48);
    rcost_frames(1);
    edict_t *second = rcost_join(&w, 0, -48);
    rcost_frames(1);
    rcost_join(&w, 64, 90);
    T_FEQ(site->speed, 2.8f, 0.001f);
    T_ASSERT(unit_issueimmediateorder(w.worker, "stop"));
    T_FEQ(site->speed, 0.0f, 0.001f);
    rcost_frames(8);
    T_ASSERT(site->primary_builder == first);
    T_FEQ(site->speed, 1.0f, 0.001f);
    rcost_frames(15); /* the two left over look again and find him */
    T_FEQ(site->speed, 1.0f, 0.001f);
    T_ASSERT(unit_issueimmediateorder(second, "stop"));
    T_FEQ(site->speed, 1.6f, 0.001f);
    T_ASSERT(rcost_order(&w)); /* the old first builder helps now */
    T_FEQ(site->speed, 2.2f, 0.001f);
    T_ASSERT(site->primary_builder == first && !G_GetBuildwork(w.worker)->primary);
    rcost_end(&w);
}

/* Two who began in the same moment look in the same moment, and both begin anew: the second one helps the first and pays
 * one gold and one lumber (repair-takeover.j, `tower` and `hall`). */
TEST(wc3_repair_cost, two_who_look_at_once_both_begin_anew) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    edict_t *first = rcost_join(&w, 0, 48), *second = rcost_join(&w, 0, -48);
    rcost_frames(5);
    T_ASSERT(unit_issueimmediateorder(w.worker, "stop"));
    rcost_frames(4);
    T_ASSERT(rcost_left(&w, 498, 498) && !site->primary_builder);
    rcost_frames(1);
    T_ASSERT(site->primary_builder == first && second->build == w.building);
    T_FEQ(site->speed, 1.6f, 0.001f);
    T_ASSERT(rcost_left(&w, 497, 497));
    rcost_end(&w);
}

/* A pause takes the first builder off the building: a helper takes over, and the other one helps him after it, for a gold
 * and a lumber (repair-takeover-more.j). Ours kept his place, and the building went on by the helper alone. */
TEST(wc3_repair_cost, a_paused_first_builder_comes_back_as_a_helper) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    edict_t *helper = rcost_join(&w, 0, 48);
    rcost_frames(2);
    rcost_pause(w.worker, true);
    float const progress = site->progress;
    rcost_frames(7);
    T_FEQ(site->progress, progress, 0.01f);
    rcost_frames(1);
    T_ASSERT(site->primary_builder == helper);
    T_ASSERT(rcost_left(&w, 499, 499));
    rcost_pause(w.worker, false);
    rcost_frames(1);
    T_ASSERT(rcost_works(&w) && !G_GetBuildwork(w.worker)->primary);
    T_FEQ(site->speed, 1.6f, 0.001f);
    T_ASSERT(rcost_left(&w, 498, 498));
    rcost_end(&w);
}

/* The one who builds alone goes on for nothing after his pause, and one who mends pays anew (work-held-events.j). */
TEST(wc3_repair_cost, a_paused_worker_begins_anew) {
    FOR_LOOP(mends, 2) {
        rcost_t w;
        rcost_begin(&w, &rcost_farm, 64.0f);
        construction_t *site = mends ? NULL : rcost_site(&w);
        rcost_money(&w, 500, 500);
        T_ASSERT(rcost_order(&w));
        rcost_frames(5);
        rcost_pause(w.worker, true);
        float const life = w.building->health.value;
        rcost_frames(20);
        T_FEQ(w.building->health.value, life, 0.01f);
        T_ASSERT(mends ? rcost_left(&w, 499, 499) : rcost_left(&w, 500, 500) && !site->primary_builder);
        rcost_pause(w.worker, false);
        rcost_frames(2);
        T_ASSERT(w.building->health.value > life && rcost_works(&w));
        T_ASSERT(mends ? rcost_left(&w, 498, 498) : rcost_left(&w, 500, 500) && site->primary_builder == w.worker);
        rcost_end(&w);
    }
}

TEST(wc3_repair_cost, a_save_keeps_a_sites_speed_and_its_helpers_next_look) {
    cstring_t const path = Test_TempPath("repair-site.bin");
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    rcost_frames(3);
    edict_t *helper = rcost_join(&w, 0, 48);
    rcost_frames(3);
    uint32_t const look = G_GetBuildwork(helper)->look;
    T_ASSERT(WriteGame(path));
    T_ASSERT(unit_issueimmediateorder(helper, "stop"));
    T_ASSERT(!G_GetBuildwork(helper)->look);
    T_ASSERT(ReadGame(path));
    remove(path);
    site = G_GetConstruction(w.building);
    T_ASSERT(site && site->primary_builder == w.worker);
    if (site) T_FEQ(site->speed, 1.6f, 0.001f);
    T_EQ(G_GetBuildwork(helper)->look, look);
    rcost_end(&w);
}

/* A building that dies or is finished charges nobody for the helpers who leave it. */
TEST(wc3_repair_cost, the_end_of_the_building_costs_nothing) {
    FOR_LOOP(dies, 2) {
        rcost_t w;
        rcost_begin(&w, &rcost_farm, 64.0f);
        rcost_site(&w);
        T_ASSERT(rcost_order(&w));
        rcost_money(&w, 500, 500);
        edict_t *second = rcost_join(&w, 0, 48), *third = rcost_join(&w, 0, -48);
        if (dies) unit_die(w.building, NULL);
        else G_CompleteConstruction(w.building);
        S_CancelRepair(second), S_CancelRepair(third);
        T_ASSERT(rcost_left(&w, 498, 498));
        rcost_end(&w);
    }
}

/* A helper worked on a building site: the finished building lets it go at once, as in 1.29.2 (#3274, case "help"). */
TEST(wc3_repair_cost, a_finished_building_lets_its_helpers_go_at_once) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 500, 500);
    edict_t *second = rcost_join(&w, 0, 48);
    rcost_frames(3);
    G_CompleteConstruction(w.building);
    rcost_frames(1);
    T_ASSERT(!rcost_works(&w) && !second->build);
    rcost_end(&w);
}

TEST(wc3_repair_cost, a_save_keeps_the_time_to_the_next_payment) {
    cstring_t const path = Test_TempPath("repair-cost.bin");
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    rcost_money(&w, 500, 500);
    T_ASSERT(rcost_order(&w));
    rcost_frames(18);
    T_ASSERT(WriteGame(path));
    rcost_frames(9);
    T_ASSERT(rcost_left(&w, 498, 499));
    T_ASSERT(ReadGame(path));
    remove(path);
    T_ASSERT(rcost_left(&w, 499, 499) && G_GetBuildwork(w.worker));
    T_FEQ(G_GetBuildwork(w.worker)->gold_wait, 0.075f, 0.001f);
    T_FEQ(G_GetBuildwork(w.worker)->lumber_wait, 5.7f, 0.001f);
    rcost_end(&w);
}

TEST(wc3_repair_cost, the_helpers_stop_together) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    T_ASSERT(rcost_order(&w));
    rcost_money(&w, 3, 3);
    edict_t *second = rcost_join(&w, 0, 48), *third = rcost_join(&w, 0, -48);
    T_ASSERT(rcost_left(&w, 1, 1));
    rcost_frames(9); /* the last gold went at 0.7 s */
    T_ASSERT(rcost_left(&w, 0, 1) && second->build == w.building && third->build == w.building);
    rcost_frames(1); /* the lumber's first second is over; the last one goes as the first of the two leaves */
    T_ASSERT(rcost_left(&w, 0, 0) && !second->build && !third->build);
    T_ASSERT(rcost_works(&w) && site->primary_builder == w.worker);
    rcost_end(&w);
}

TEST(wc3_repair_cost, a_helper_at_a_building_site_pays_in_advance_too) {
    rcost_t w;
    rcost_begin(&w, &rcost_farm, 64.0f);
    construction_t *site = rcost_site(&w);
    edict_t *builder = w.worker;
    T_ASSERT(rcost_order(&w));
    w.worker = rcost_unit(MAKEFOURCC('h','p','e','a'), MAKE(vec2_t, 0, 48), true);
    T_ASSERT(!rcost_order(&w));
    rcost_money(&w, 1, 1);
    T_ASSERT(rcost_order(&w));
    T_ASSERT(rcost_left(&w, 0, 0));
    T_ASSERT(!G_GetBuildwork(w.worker)->primary);
    T_EQ(rcost_until_stop(&w, 100), 10);
    T_ASSERT(site->primary_builder == builder && builder->build == w.building);
    rcost_end(&w);
}
#endif
