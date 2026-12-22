#ifdef BZ_TESTS
/*
 * t_cold_arrow_orders.c - Cold Arrows' orders, which no ability profile names.
 *
 * 1.29.2's Cold Arrows sections (AHca in HumanAbilityFunc.txt, ACcw and ANfa in NeutralAbilityFunc.txt) give art and
 * missiles but no Order, Orderon, Orderoff or Unorder. Retail binds the orders to the ability class, whose AbilityData
 * code is AHca for all three: "coldarrowstarg" (852243) fires one arrow at a target, "coldarrows" (852244) turns the
 * autocast on and "uncoldarrows" (852245) turns it off. Before, all three were refused, by string and by id, while
 * the buttons worked (issue #510); the toggle orders (#480) and the arrows' target orders (#494) came only from the
 * profile.
 *
 * The AbilityData rows are the test's: the three rawcodes share code AHca, each with a mana cost of its own.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define CW(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CW_MANA 500 // mana points; more than every arrow's cost twice, so a refused shot is never a lack of mana

static char const cw_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X1;Y2;K\"AHca\"\nC;X2;K\"AHca\"\nC;X3;K1\nC;X4;K9\nC;X5;K0.5\nC;X6;K\"enemy,ground,organic\"\n"
    "C;X1;Y3;K\"ACcw\"\nC;X2;K\"AHca\"\nC;X3;K1\nC;X4;K7\nC;X5;K0.5\nC;X6;K\"enemy,ground,organic\"\n"
    "C;X1;Y4;K\"ANfa\"\nC;X2;K\"AHca\"\nC;X3;K1\nC;X4;K5\nC;X5;K0.5\nC;X6;K\"enemy,ground,organic\"\n"
    "E\n";

/* 1.29.2's sections name no order; a profile line of each keeps them present. */
static char const cw_profile[] =
    "[AHca]\nArt=ReplaceableTextures\\CommandButtons\\BTNColdArrowsOn.blp\n"
    "[ACcw]\nArt=ReplaceableTextures\\CommandButtons\\BTNColdArrowsOn.blp\n"
    "[ANfa]\nArt=ReplaceableTextures\\CommandButtons\\BTNColdArrowsOn.blp\n";

typedef struct {
    uint32_t code;
    float cost;
} coldCase_t;

static coldCase_t const cw_cases[] = {
    { CW('A','H','c','a'), 9 },
    { CW('A','C','c','w'), 7 },
    { CW('A','N','f','a'), 5 },
};

typedef struct { slkTestData_t *rows, *old; edict_t *archer, *enemy; } coldWorld_t;

/* A fresh world: player 0's ranged archer with `code` learned and mana to spare, and player 1's footman in range. */
static coldWorld_t cw_begin(uint32_t code) {
    static UnitAbilities_t none = { .abilList = "" };
    coldWorld_t w = { parse_slk_string(cw_abilities), NULL, NULL, NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(cw_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.archer = alloc_test_unit(CW('h','r','i','f'), 0, 0);
    w.enemy = alloc_test_unit(CW('h','f','o','o'), 100, 0);
    FOR_LOOP(i, 2) {
        edict_t *unit = i ? w.enemy : w.archer;
        unit->svflags |= SVF_MONSTER, unit->die = unit_die, unit->targtype = TARG_GROUND;
        unit->health.value = unit->health.max_value = 1000;
        unit->unit_state->armor_value = 0;
        unit->s.player = i;
    }
    w.archer->data.UnitAbilities = &none;
    w.archer->unit_state->attack1.weapon = WPN_MISSILE;
    w.archer->unit_state->attack1.type = ATK_NORMAL;
    w.archer->unit_state->attack1.targetsAllowed = G_TargetFlagForType(TARG_GROUND);
    w.archer->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    w.archer->mana.value = w.archer->mana.max_value = CW_MANA;
    return w;
}

static void cw_end(coldWorld_t *w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* How many `type` events `unit` published since event `from`. */
static uint32_t cw_events(edict_t *unit, EVENTTYPE type, uint32_t from) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++)
        n += G_QueuedEvent(i)->type == type && G_QueuedEvent(i)->edict == unit;
    return n;
}

static bool cw_immediate(edict_t *unit, cstring_t order, bool by_id) {
    return by_id ? G_IssueImmediateOrderById(unit, G_OrderId(order)) : unit_issueimmediateorder(unit, order);
}

/* Issues `order` and checks it is accepted as one immediate issued order with its id and leaves the autocast `on`. */
static void cw_expect_toggle(coldWorld_t *w, uint32_t code, cstring_t order, bool by_id, bool on) {
    uint32_t const from = level.events.write;
    T_ASSERT(G_OrderId(order));
    T_ASSERT(cw_immediate(w->archer, order, by_id));
    T_EQ(G_UnitAutocastIsOn(w->archer, code), on);
    T_EQ(cw_events(w->archer, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 1);
    T_EQ(cw_events(w->archer, EVENT_UNIT_ISSUED_ORDER, from), 1);
    T_EQ(G_GetIssuedOrderId(w->archer), G_OrderId(order));
}

/* `order` changes nothing and is refused without an event, as 1.29.2 answered (#3323, toggle-orders-twice.j). */
static void cw_refuse_toggle(coldWorld_t *w, uint32_t code, cstring_t order, bool by_id, bool on) {
    uint32_t const from = level.events.write;
    T_ASSERT(!cw_immediate(w->archer, order, by_id));
    T_EQ(G_UnitAutocastIsOn(w->archer, code), on);
    T_EQ(cw_events(w->archer, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 0);
}

/* On, on while on, off, off while off, for each rawcode. */
static void cw_toggle(bool by_id) {
    FOR_LOOP(i, sizeof(cw_cases) / sizeof(*cw_cases)) {
        coldWorld_t w = cw_begin(cw_cases[i].code);
        T_ASSERT(!G_UnitAutocastIsOn(w.archer, cw_cases[i].code));
        cw_expect_toggle(&w, cw_cases[i].code, "coldarrows", by_id, true);
        cw_refuse_toggle(&w, cw_cases[i].code, "coldarrows", by_id, true);
        cw_expect_toggle(&w, cw_cases[i].code, "uncoldarrows", by_id, false);
        cw_refuse_toggle(&w, cw_cases[i].code, "uncoldarrows", by_id, false);
        T_FEQ(w.archer->mana.value, CW_MANA, 0.001f);
        cw_end(&w);
    }
}

/* One shot of the archer's weapon through the launch and the hit. */
static void cw_shoot(coldWorld_t *w) {
    uint32_t code = 0, rank = 0;
    S_BlackArrowPrepareAttack(w->archer, w->enemy, &code, &rank);
    S_ResolveAttackHitWithArrow(w->archer, w->enemy, 10, code, rank);
}

/* The order was accepted as one issued target order at the enemy, the archer attacks it, and its first shot alone
 * carries the arrow: the cost is spent once. The autocast stays off. */
static void cw_expect_one_shot(coldWorld_t *w, coldCase_t const *c, uint32_t from) {
    T_EQ(cw_events(w->archer, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from), 1);
    T_EQ(cw_events(w->archer, EVENT_UNIT_ISSUED_TARGET_ORDER, from), 1);
    T_EQ(G_GetIssuedOrderId(w->archer), G_OrderId("coldarrowstarg"));
    T_ASSERT(G_GetIssuedOrderTarget(w->archer) == w->enemy);
    T_ASSERT(w->archer->goalentity == w->enemy);
    T_ASSERT(!G_UnitAutocastIsOn(w->archer, c->code));
    cw_shoot(w);
    T_FEQ(w->archer->mana.value, CW_MANA - c->cost, 0.001f);
    cw_shoot(w);
    T_FEQ(w->archer->mana.value, CW_MANA - c->cost, 0.001f);
}

static void cw_target(bool by_id) {
    FOR_LOOP(i, sizeof(cw_cases) / sizeof(*cw_cases)) {
        coldWorld_t w = cw_begin(cw_cases[i].code);
        uint32_t const from = level.events.write;
        T_ASSERT(by_id ? G_IssueTargetOrderById(w.archer, G_OrderId("coldarrowstarg"), w.enemy)
                       : unit_issuetargetorder(w.archer, "coldarrowstarg", w.enemy));
        cw_expect_one_shot(&w, cw_cases + i, from);
        cw_end(&w);
    }
}

/* The issue's probe: IssueImmediateOrder(u, "coldarrows") and "uncoldarrows", by string. */
TEST(wc3_spell, cold_arrows_toggle_orders_by_string) { cw_toggle(false); }

/* The same orders by id (852244, 852245). */
TEST(wc3_spell, cold_arrows_toggle_orders_by_id) { cw_toggle(true); }

/* IssueTargetOrder(u, "coldarrowstarg", t) fires one cold arrow at t. */
TEST(wc3_spell, cold_arrows_target_order_by_string) { cw_target(false); }

/* The same order by id (852243). */
TEST(wc3_spell, cold_arrows_target_order_by_id) { cw_target(true); }

/* A unit without Cold Arrows refuses its orders and publishes nothing; one with Cold Arrows refuses another arrow's. */
TEST(wc3_spell, cold_arrows_orders_need_cold_arrows) {
    coldWorld_t w = cw_begin(CW('A','H','f','a'));
    uint32_t from = level.events.write;
    T_ASSERT(!unit_issueimmediateorder(w.archer, "coldarrows"));
    T_ASSERT(!unit_issueimmediateorder(w.archer, "uncoldarrows"));
    T_ASSERT(!unit_issuetargetorder(w.archer, "coldarrowstarg", w.enemy));
    T_EQ(cw_events(w.archer, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 0);
    T_EQ(cw_events(w.archer, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from), 0);
    cw_end(&w);
    w = cw_begin(CW('A','H','c','a')), from = level.events.write;
    T_ASSERT(!unit_issuetargetorder(w.archer, "blackarrow", w.enemy));
    T_ASSERT(!unit_issueimmediateorder(w.archer, "flamingarrows"));
    T_EQ(cw_events(w.archer, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from), 0);
    T_EQ(cw_events(w.archer, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 0);
    cw_end(&w);
}

/* Player 0's client with the archer selected and focused, the way the command card is reached. */
static edict_t *cw_player(coldWorld_t *w) {
    edict_t *player = &g_edicts[0];
    player->inuse = true, player->client = game.clients;
    player->client->connected = true, player->client->ps.number = 0;
    G_SelectEntity(player->client, w->archer);
    T_ASSERT(G_FocusSelectedUnit(player->client, w->archer));
    return player;
}

/* Clicking Cold Arrows and choosing the enemy fires one arrow and issues "coldarrowstarg"; right-clicking it issues
 * "coldarrows", again "uncoldarrows". The clicks issued no order before. */
TEST(wc3_spell, cold_arrows_clicks_issue_their_orders) {
    FOR_LOOP(i, sizeof(cw_cases) / sizeof(*cw_cases)) {
        coldCase_t const *c = cw_cases + i;
        coldWorld_t w = cw_begin(c->code);
        edict_t *player = cw_player(&w);
        char number[16];
        uint32_t from = level.events.write;
        G_ClientCommand(player, 2, (cstring_t[]){ "autocast", GetClassName(c->code) });
        T_ASSERT(G_UnitAutocastIsOn(w.archer, c->code));
        T_EQ(G_GetIssuedOrderId(w.archer), G_OrderId("coldarrows"));
        G_ClientCommand(player, 2, (cstring_t[]){ "autocast", GetClassName(c->code) });
        T_ASSERT(!G_UnitAutocastIsOn(w.archer, c->code));
        T_EQ(G_GetIssuedOrderId(w.archer), G_OrderId("uncoldarrows"));
        T_EQ(cw_events(w.archer, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 2);
        snprintf(number, sizeof(number), "%u", (unsigned)w.enemy->s.number);
        G_SelectEntity(player->client, w.enemy);
        T_ASSERT(G_FocusSelectedUnit(player->client, w.archer));
        G_ClientCommand(player, 2, (cstring_t[]){ "button", GetClassName(c->code) });
        T_NOT_NULL(player->client->menu.on_entity_selected);
        from = level.events.write;
        G_ClientCommand(player, 2, (cstring_t[]){ "focus", number });
        T_NULL(player->client->menu.on_entity_selected);
        cw_expect_one_shot(&w, c, from);
        cw_end(&w);
    }
}
#endif
