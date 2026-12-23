#ifdef BZ_TESTS
/*
 * t_toggle_orders.c - a toggle's on and off orders.
 *
 * A toggle answers the orders its ability profile names: Orderon, else Order, turns it on; Orderoff, else Unorder,
 * turns it off, by string and by id, as retail does. IssueImmediateOrder(u, "immolation") lights a Demon Hunter's
 * Immolation and "unimmolation" puts it out; "defend"/"undefend", "magicdefense"/"magicundefense" and the arrows'
 * autocast orders ("flamingarrows", "blackarrowon", "incineratearrowon", "poisonarrows") go the same way. An on order
 * while the toggle is on, and an off order while it is off, is refused without an event: 1.29.2 answered false for all
 * 15 toggles asked (#3323, toggle-orders-twice.j); ours accepted and issued each but Defend's "undefend" (#3199).
 * Before issue #480 the order table rows of these 13 toggles named no ability and S_UnitAbilityForOrder skipped toggles,
 * so every one of these orders was refused while the buttons worked.
 *
 * Each accepted order publishes EVENT_PLAYER_UNIT_ISSUED_ORDER and EVENT_UNIT_ISSUED_ORDER with its id, and so does
 * the command card: a toggle button's click issues the on or off order, and a right-click on an autocast arrow issues
 * its on or off order. The order is the unit's current one inside its events and over after them (#3323).
 *
 * The profile lines are 1.29.2's (HumanAbilityFunc.txt, NightElfAbilityFunc.txt, NeutralAbilityFunc.txt), Incinerate
 * Arrow's Orderoff typo included; the AbilityData rows and the map's copy of Defend are the test's.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define TO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define TO_COPY TO('A', '0', 'D', 'F') /* the map's Defend */

static char const to_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y8;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Area1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\n"
    "C;X1;Y2;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\nC;X4;K0\nC;X6;K0.5\n"
    "C;X1;Y3;K\"Amdf\"\nC;X2;K\"Amdf\"\nC;X3;K1\nC;X4;K0\n"
    "C;X1;Y4;K\"AEim\"\nC;X2;K\"AEim\"\nC;X3;K1\nC;X4;K35\nC;X5;K160\nC;X6;K10\nC;X7;K7\n"
    "C;X1;Y5;K\"AHfa\"\nC;X2;K\"AHfa\"\nC;X3;K1\nC;X4;K8\nC;X6;K10\n"
    "C;X1;Y6;K\"ANba\"\nC;X2;K\"ANba\"\nC;X3;K1\nC;X4;K8\nC;X6;K10\n"
    "C;X1;Y7;K\"ANia\"\nC;X2;K\"ANia\"\nC;X3;K1\nC;X4;K8\nC;X6;K10\n"
    "C;X1;Y8;K\"AEpa\"\nC;X2;K\"AEpa\"\nC;X3;K1\nC;X4;K8\nC;X6;K10\n"
    "E\n";

static char const to_profile[] =
    "[Adef]\nOrder=defend\nUnorder=undefend\n"
    "[Amdf]\nOrder=magicdefense\nUnorder=magicundefense\n"
    "[AEim]\nOrder=immolation\nUnorder=unimmolation\n"
    "[AHfa]\nOrder=flamingarrows\nUnorder=unflamingarrows\n"
    "[ANba]\nOrderon=blackarrowon\nOrderoff=blackarrowoff\nOrder=blackarrow\n"
    "[ANia]\norder=incineratearrow\norderon=incineratearrowon\norderoff=incineratearrowon\n"
    "[AEpa]\nOrder=poisonarrowstarg\nOrderon=poisonarrows\nOrderoff=unpoisonarrows\n";

static unitData_t to_custom[] = {
    { TO('A','d','e','f'), TO_COPY, 0, NULL },
};
static mapInfo_t const to_map = { .num_userCreatedAbilities = 1, .userCreatedAbilities = to_custom };

typedef struct { slkTestData_t *rows, *old; } toWorld_t;

static toWorld_t to_begin(void) {
    toWorld_t w = { parse_slk_string(to_abilities), NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(to_profile));
    G_SetMapAbilityOverrides(&to_map);
    return w;
}

static void to_end(toWorld_t *w) {
    G_SetMapAbilityOverrides(NULL);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* A fresh world and a living unit of player 0 whose ability list is `list`, with mana to spare. */
static edict_t *to_caster(cstring_t list) {
    static UnitAbilities_t abilities;
    edict_t *unit;
    abilities = MAKE(UnitAbilities_t, .abilList = (char *)list);
    reset_entities(); setup_test_world(); level.time = 1000;
    unit = alloc_test_unit(TO('h','f','o','o'), 0, 0);
    unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = 0;
    unit->health.value = unit->health.max_value = 500;
    unit->mana.value = unit->mana.max_value = 500;
    unit->data.UnitAbilities = &abilities;
    unit->stand = unit_stand; /* a toggle's order stops the unit as a real one (#1521), which stands it */
    G_InitUnitState(unit);
    return unit;
}

/* What a player sees of each toggle: its status, or its autocast for the arrows. */
static bool to_status(edict_t *unit, uint32_t code) { return G_UnitStatusLevel(unit, code) != 0; }
static bool to_immolating(edict_t *unit, uint32_t code) { (void)code; return unit_findstatus(unit, TO('B','E','i','m')); }
static bool to_autocast(edict_t *unit, uint32_t code) { return G_UnitAutocastIsOn(unit, code); }

typedef struct {
    uint32_t code;
    cstring_t on, off;
    bool (*is_on)(edict_t *, uint32_t);
    bool cast; /* its on order is an instant cast, which runs the order's events itself (#1381) */
} toggleCase_t;

static toggleCase_t const to_cases[] = {
    { TO('A','d','e','f'), "defend", "undefend", to_status },
    { TO('A','m','d','f'), "magicdefense", "magicundefense", to_status },
    { TO('A','E','i','m'), "immolation", "unimmolation", to_immolating, true },
    { TO('A','H','f','a'), "flamingarrows", "unflamingarrows", to_autocast },
    { TO('A','N','b','a'), "blackarrowon", "blackarrowoff", to_autocast },
    { TO('A','N','i','a'), "incineratearrowon", "incineratearrowoff", to_autocast },
    { TO('A','E','p','a'), "poisonarrows", "unpoisonarrows", to_autocast },
};

/* How many `type` events `unit` published since event `from`. */
static uint32_t to_events(edict_t *unit, EVENTTYPE type, uint32_t from) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++)
        n += G_QueuedEvent(i)->type == type && G_QueuedEvent(i)->edict == unit;
    return n;
}

static bool to_issue(edict_t *unit, cstring_t order, bool by_id) {
    return by_id ? G_IssueImmediateOrderById(unit, G_OrderId(order)) : unit_issueimmediateorder(unit, order);
}

/* Issues `order` and checks it is accepted, leaves the toggle `on`, and publishes one issued order with its id, which
 * the unit has until the event has run. */
static void to_expect(edict_t *unit, toggleCase_t const *c, cstring_t order, bool by_id, bool on) {
    uint32_t const from = level.events.write;
    T_ASSERT(G_OrderId(order));
    T_ASSERT(to_issue(unit, order, by_id));
    T_EQ(c->is_on(unit, c->code), on);
    T_EQ(to_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 1);
    T_EQ(to_events(unit, EVENT_UNIT_ISSUED_ORDER, from), 1);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId(order));
    T_EQ(G_GetCurrentOrderId(unit), c->cast && on ? 0 : G_OrderId(order));
    G_RunEvents();
    T_EQ(G_GetCurrentOrderId(unit), 0);
}

/* Issues `order` and checks it is refused without an event, the toggle staying as it was, `on`, and the issued order
 * unchanged. */
static void to_refused(edict_t *unit, toggleCase_t const *c, cstring_t order, bool by_id, bool on) {
    uint32_t const from = level.events.write, issued = G_GetIssuedOrderId(unit);
    T_ASSERT(!to_issue(unit, order, by_id));
    T_EQ(c->is_on(unit, c->code), on);
    T_EQ(to_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 0);
    T_EQ(G_GetIssuedOrderId(unit), issued);
}

/* Off while off first, then on, on while on, off, off while off: by string and by id, for every toggle. */
static void to_cycle(bool by_id) {
    toWorld_t w = to_begin();
    char list[8]; /* the unit keeps it; GetClassName's own buffer changes with the next rawcode anyone names */
    FOR_LOOP(i, sizeof(to_cases) / sizeof(*to_cases)) {
        toggleCase_t const *c = to_cases + i;
        S_SpellCodeString(c->code, list);
        edict_t *unit = to_caster(list);
        T_ASSERT(!c->is_on(unit, c->code));
        to_refused(unit, c, c->off, by_id, false);
        to_expect(unit, c, c->on, by_id, true);
        to_refused(unit, c, c->on, by_id, true);
        to_expect(unit, c, c->off, by_id, false);
        to_refused(unit, c, c->off, by_id, false);
    }
    to_end(&w);
}

/* The issue's probe, by string. */
TEST(wc3_spell, toggle_order_turns_on_and_off_by_string) { to_cycle(false); }

/* The same orders by id (IssueImmediateOrderById(u, 852177) is "immolation"). */
TEST(wc3_spell, toggle_order_turns_on_and_off_by_id) { to_cycle(true); }

/* A unit without the toggle refuses its orders; a map's copy of Defend answers the stock orders; Immolation without
 * the mana for it stays off and refuses. */
TEST(wc3_spell, toggle_order_needs_the_toggle_and_its_cost) {
    toWorld_t w = to_begin();
    edict_t *unit = to_caster("AHfa");
    uint32_t from = level.events.write;

    T_ASSERT(!unit_issueimmediateorder(unit, "defend"));
    T_ASSERT(!unit_issueimmediateorder(unit, "immolation"));
    T_EQ(to_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 0);

    unit = to_caster("A0DF");
    T_ASSERT(unit_issueimmediateorder(unit, "defend"));
    T_ASSERT(G_UnitStatusLevel(unit, TO_COPY));
    T_ASSERT(unit_issueimmediateorder(unit, "undefend"));
    T_ASSERT(!G_UnitStatusLevel(unit, TO_COPY));

    unit = to_caster("AEim"), from = level.events.write;
    unit->mana.value = 10;
    T_ASSERT(!unit_issueimmediateorder(unit, "immolation"));
    T_NULL(unit_findstatus(unit, TO('B','E','i','m')));
    T_EQ(to_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 0);
    to_end(&w);
}

/* Player 0's client with `unit` selected, the way the command card is reached. */
static edict_t *to_player(edict_t *unit) {
    edict_t *player = &g_edicts[0];
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    player->inuse = true, player->client = game.clients;
    player->client->connected = true, player->client->ps.number = 0;
    G_SelectEntity(player->client, unit);
    return player;
}

/* Clicking Defend issues "defend", clicking it again "undefend"; clicking Immolation without its mana issues nothing. */
TEST(wc3_spell, toggle_button_click_issues_the_on_and_off_orders) {
    toWorld_t w = to_begin();
    edict_t *unit = to_caster("Adef"), *player = to_player(unit);
    uint32_t from = level.events.write;

    G_ClientCommand(player, 2, (cstring_t[]){ "button", "Adef" });
    T_ASSERT(G_UnitStatusLevel(unit, TO('A','d','e','f')));
    T_EQ(to_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 1);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("defend"));
    from = level.events.write;
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "Adef" });
    T_ASSERT(!G_UnitStatusLevel(unit, TO('A','d','e','f')));
    T_EQ(to_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 1);
    T_EQ(to_events(unit, EVENT_UNIT_ISSUED_ORDER, from), 1);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("undefend"));

    unit = to_caster("AEim"), player = to_player(unit), from = level.events.write;
    unit->mana.value = 10;
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "AEim" });
    T_NULL(unit_findstatus(unit, TO('B','E','i','m')));
    T_EQ(to_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 0);
    T_EQ(G_GetIssuedOrderId(unit), 0);
    to_end(&w);
}

/* Right-clicking Searing Arrows issues "flamingarrows", again "unflamingarrows"; Black Arrow's are its Orderon and
 * Orderoff. */
TEST(wc3_spell, toggle_autocast_click_issues_the_on_and_off_orders) {
    toWorld_t w = to_begin();
    edict_t *unit = to_caster("AHfa"), *player = to_player(unit);
    uint32_t from = level.events.write;

    G_ClientCommand(player, 2, (cstring_t[]){ "autocast", "AHfa" });
    T_ASSERT(G_UnitAutocastIsOn(unit, TO('A','H','f','a')));
    T_EQ(to_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 1);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("flamingarrows"));
    G_ClientCommand(player, 2, (cstring_t[]){ "autocast", "AHfa" });
    T_ASSERT(!G_UnitAutocastIsOn(unit, TO('A','H','f','a')));
    T_EQ(to_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from), 2);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("unflamingarrows"));

    unit = to_caster("ANba"), player = to_player(unit), from = level.events.write;
    G_ClientCommand(player, 2, (cstring_t[]){ "autocast", "ANba" });
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("blackarrowon"));
    G_ClientCommand(player, 2, (cstring_t[]){ "autocast", "ANba" });
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("blackarrowoff"));
    T_EQ(to_events(unit, EVENT_UNIT_ISSUED_ORDER, from), 2);
    to_end(&w);
}
#endif
