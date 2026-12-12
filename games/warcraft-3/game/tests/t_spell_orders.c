#ifdef BZ_TESTS
/*
 * t_spell_orders.c - a spell's order, both ways.
 *
 * A stock spell answers the order its ability profile names (Order= in the *AbilityFunc.txt files), by string and by
 * id, as retail does. IssueImmediateOrder(berserker, "berserk") on a Troll Berserker with its stock Berserk (Absk)
 * casts it; before, the order table's "berserk" row named no ability and Absk's registry row no order, so the order
 * was refused while the command-card button cast it (issue #462). Unit-target ("slow") and point-target
 * ("cloudoffog") spells went the same way. The order is the stock profile's: a map that edits a copy's order string
 * (aord) does not change the order it answers, which is why maps base such spells on Channel.
 *
 * A command-card click issues that order: it publishes EVENT_PLAYER_UNIT_ISSUED_ORDER (or the target or point
 * variant) with the spell's order id, target and point, so GetIssuedOrderId and "a unit is issued an order" triggers
 * see the cast before it starts. The click cast by rawcode and published none (issue #463).
 *
 * The AbilityData rows and the profile lines are 1.29.2's; the map's copy of Berserk and its Channel are the test's.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define PO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define PO_BERSERK PO('A', 'b', 's', 'k')
#define PO_SLOW PO('A', 's', 'l', 'o')
#define PO_CREEP_SLOW PO('A', 'C', 's', 'w') /* the creep alias: code Aslo, its own profile section */
#define PO_CLOUD PO('A', 'c', 'l', 'f')
#define PO_COPY PO('A', '0', 'B', 'K') /* the map's Berserk, its order string edited to "roar" */
#define PO_CHANNEL PO('A', '1', 'C', 'R') /* the map's Channel, Base Order ID "roar" */
#define PO_BERSERK_ID 852100 // order id; retail's "berserk"

static char const po_abilities[] =
    "ID;PWXL;N;E\nB;X13;Y7;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"Cool1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"Area1\"\nC;X12;K\"Cost1\"\n"
    "C;X13;K\"DataF1\"\n"
    "C;X1;Y6;K\"ANcl\"\nC;X2;K\"ANcl\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K500\nC;X8;K0\nC;X9;K0\nC;X13;K\"channel\"\n"
    "C;X1;Y2;K\"Absk\"\nC;X2;K\"Absk\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K\"-\"\nC;X6;K12\nC;X7;K30\nC;X8;K0.5\n"
    "C;X9;K0.5\nC;X10;K\"Bbsk\"\nC;X11;K\"-\"\nC;X12;K0\n"
    "C;X1;Y3;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X5;K700\nC;X6;K60\nC;X7;K1\n"
    "C;X10;K\"Bslo\"\nC;X11;K\"-\"\nC;X12;K50\n"
    "C;X1;Y4;K\"ACsw\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X5;K600\nC;X6;K20\nC;X7;K8\n"
    "C;X10;K\"Bslo\"\nC;X11;K\"-\"\nC;X12;K50\n"
    "C;X1;Y5;K\"Aclf\"\nC;X2;K\"Aclf\"\nC;X3;K1\nC;X4;K\"vuln,invu,structure\"\nC;X5;K1000\nC;X6;K30\n"
    "C;X7;K20\nC;X10;K\"Bclf\"\nC;X11;K300\nC;X12;K100\n"
    "E\n";

/* The profile lines 1.29.2's OrcAbilityFunc.txt, HumanAbilityFunc.txt and NeutralAbilityFunc.txt give them. */
static char const po_profile[] =
    "[Absk]\nOrder=berserk\n"
    "[Aslo]\nOrder=slow\nOrderon=slowon\nOrderoff=slowoff\n"
    "[ACsw]\norder=slow\nOrderon=slowon\nOrderoff=slowoff\n"
    "[Aclf]\nOrder=cloudoffog\n";

static unitModification_t po_copy_mods[] = {
    { PO('a','o','r','d'), mod_string, 0, 0, "roar" },
};
/* A no-target Channel on "roar", as World Editor writes it: Follow Through Time, Target Type, Options (Visible),
 * Disable Other Abilities and Base Order ID. */
static unitModification_t po_channel_mods[] = {
    { PO('N','c','l','1'), mod_unreal, 1, 1, &(float){ 0 } },
    { PO('N','c','l','2'), mod_int, 1, 2, &(int32_t){ 0 } },
    { PO('N','c','l','3'), mod_int, 1, 3, &(int32_t){ 1 } },
    { PO('N','c','l','5'), mod_int, 1, 5, &(int32_t){ 0 } },
    { PO('N','c','l','6'), mod_string, 1, 6, "roar" },
};
static unitData_t po_custom[] = {
    { PO_BERSERK, PO_COPY, sizeof(po_copy_mods) / sizeof(*po_copy_mods), po_copy_mods },
    { PO('A','N','c','l'), PO_CHANNEL, sizeof(po_channel_mods) / sizeof(*po_channel_mods), po_channel_mods },
};
static mapInfo_t const po_map = { .num_userCreatedAbilities = sizeof(po_custom) / sizeof(*po_custom),
                                  .userCreatedAbilities = po_custom };

typedef struct { slkTestData_t *rows, *old; } poWorld_t;

static poWorld_t po_begin(void) {
    poWorld_t w = { parse_slk_string(po_abilities), NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(po_profile));
    G_SetMapAbilityOverrides(&po_map);
    return w;
}

static void po_end(poWorld_t *w) {
    G_SetMapAbilityOverrides(NULL);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* A fresh world and a living unit of player 0 whose ability list is `abilities`, with mana to spare. */
static edict_t *po_caster(UnitAbilities_t const *abilities) {
    edict_t *unit;
    reset_entities(); setup_test_world(); level.time = 1000;
    unit = alloc_test_unit(PO('o','t','b','k'), 0, 0);
    unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 500;
    unit->mana.value = unit->mana.max_value = 500;
    unit->data.UnitAbilities = (UnitAbilities_t *)abilities;
    return unit;
}

/* A hostile creep at x. */
static edict_t *po_foe(float x) {
    edict_t *foe = alloc_test_unit(PO('n','f','r','l'), x, 0);
    foe->svflags |= SVF_MONSTER, foe->targtype = TARG_GROUND, foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    foe->health.value = foe->health.max_value = 500;
    return foe;
}

/* Whether `caster` fired SPELL_EFFECT for `code` since event `from`. */
static bool po_effect(edict_t *caster, uint32_t code, uint32_t from) {
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->type == EVENT_PLAYER_UNIT_SPELL_EFFECT && evt->edict == caster && evt->value == (int32_t)code)
            return true;
    }
    return false;
}

/* The issue's probe: a Troll Berserker's stock Berserk answers "berserk" by string and by id. */
TEST(wc3_spell, profile_order_casts_stock_berserk) {
    static UnitAbilities_t const berserker = { .abilList = "Absk" };
    poWorld_t w = po_begin();
    edict_t *unit = po_caster(&berserker);
    uint32_t from = level.events.write;

    T_ASSERT(unit_issueimmediateorder(unit, "berserk"));
    T_ASSERT(po_effect(unit, PO_BERSERK, from));
    T_NOT_NULL(unit_findstatus(unit, PO('B','b','s','k')));
    T_EQ(G_GetIssuedOrderId(unit), PO_BERSERK_ID);

    unit = po_caster(&berserker), from = level.events.write;
    T_ASSERT(G_IssueImmediateOrderById(unit, PO_BERSERK_ID));
    T_ASSERT(po_effect(unit, PO_BERSERK, from));
    /* Another order is not Berserk's. */
    unit = po_caster(&berserker), from = level.events.write;
    T_ASSERT(!unit_issueimmediateorder(unit, "roar"));
    T_ASSERT(!po_effect(unit, PO_BERSERK, from));
    po_end(&w);
}

/* A map's copy of Berserk answers the stock order, whatever order string the map gives it. */
TEST(wc3_spell, profile_order_ignores_a_maps_order_string) {
    static UnitAbilities_t const copy = { .abilList = "A0BK" };
    poWorld_t w = po_begin();
    edict_t *unit = po_caster(&copy);
    uint32_t from = level.events.write;

    T_STREQ(FindConfigValue("A0BK", "Order"), "roar");
    T_ASSERT(!unit_issueimmediateorder(unit, "roar"));
    T_ASSERT(!po_effect(unit, PO_COPY, from));
    T_ASSERT(unit_issueimmediateorder(unit, "berserk"));
    T_ASSERT(po_effect(unit, PO_COPY, from));
    po_end(&w);
}

/* Unit-target and point-target stock spells whose order table rows name no ability: Slow, the creep alias of Slow
 * (its own profile section), and Cloud. */
TEST(wc3_spell, profile_order_casts_target_and_point_spells) {
    static UnitAbilities_t const sorceress = { .abilList = "Aslo" };
    static UnitAbilities_t const creep = { .abilList = "ACsw" };
    static UnitAbilities_t const engineer = { .abilList = "Aclf" };
    poWorld_t w = po_begin();
    vec2_t const spot = { 300, 0 };
    edict_t *unit = po_caster(&sorceress), *foe = po_foe(100);
    uint32_t from = level.events.write;

    T_ASSERT(unit_issuetargetorder(unit, "slow", foe));
    T_ASSERT(po_effect(unit, PO_SLOW, from));
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("slow"));

    unit = po_caster(&creep), foe = po_foe(100), from = level.events.write;
    T_ASSERT(G_IssueTargetOrderById(unit, G_OrderId("slow"), foe));
    T_ASSERT(po_effect(unit, PO_CREEP_SLOW, from));

    unit = po_caster(&engineer), from = level.events.write;
    T_ASSERT(unit_issueorder(unit, "cloudoffog", &spot));
    T_ASSERT(po_effect(unit, PO_CLOUD, from));
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("cloudoffog"));
    po_end(&w);
}

/* Player 0's client with `unit` selected, the way the command card is reached. */
static edict_t *po_player(edict_t *unit) {
    edict_t *player = &g_edicts[0];
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    player->inuse = true, player->client = game.clients;
    player->client->connected = true, player->client->ps.number = 0;
    unit->s.player = 0;
    G_SelectEntity(player->client, unit);
    return player;
}

/* The first `type` event `unit` published since event `from`, level.events.write when none. */
static uint32_t po_first(edict_t *unit, EVENTTYPE type, uint32_t from) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->type == type && G_QueuedEvent(i)->edict == unit) return i;
    return level.events.write;
}

/* How many `type` events `unit` published since event `from`, with `source` when one is given. */
static uint32_t po_events(edict_t *unit, EVENTTYPE type, uint32_t from, edict_t *source) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        n += evt->type == type && evt->edict == unit && (!source || evt->source == source);
    }
    return n;
}

/* The issue's probe: clicking Berserk issues "berserk" before the cast, and a map's Channel issues its Base Order ID
 * ("roar"), not ANcl's "channel". */
TEST(wc3_spell, button_click_issues_the_no_target_order) {
    static UnitAbilities_t const berserker = { .abilList = "Absk,A1CR" };
    poWorld_t w = po_begin();
    edict_t *unit = po_caster(&berserker), *player = po_player(unit);
    uint32_t from = level.events.write;

    G_ClientCommand(player, 2, (cstring_t[]){ "button", "Absk" });
    T_ASSERT(po_effect(unit, PO_BERSERK, from));
    T_EQ(po_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from, NULL), 1);
    T_EQ(po_events(unit, EVENT_UNIT_ISSUED_ORDER, from, NULL), 1);
    T_EQ(G_GetIssuedOrderId(unit), PO_BERSERK_ID);
    /* Issued before the cast, so a trigger on the order sees it first. */
    T_ASSERT(po_first(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from) < po_first(unit, EVENT_PLAYER_UNIT_SPELL_EFFECT, from));

    from = level.events.write;
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "A1CR" });
    T_ASSERT(po_effect(unit, PO_CHANNEL, from));
    T_EQ(po_events(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, from, NULL), 1);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("roar"));
    po_end(&w);
}

/* Clicking Slow and then the creep issues "slow" on it; clicking Cloud and then the ground issues "cloudoffog" there. A
 * click the spell refuses (out of mana) issues nothing. */
TEST(wc3_spell, button_click_issues_the_target_and_point_orders) {
    static UnitAbilities_t const sorceress = { .abilList = "Aslo" };
    static UnitAbilities_t const engineer = { .abilList = "Aclf" };
    poWorld_t w = po_begin();
    edict_t *unit = po_caster(&sorceress), *foe = po_foe(100), *player = po_player(unit);
    char number[16];
    vec2_t spot;
    uint32_t from = level.events.write;

    snprintf(number, sizeof(number), "%d", foe->s.number);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "Aslo" });
    G_ClientCommand(player, 2, (cstring_t[]){ "select", number });
    T_ASSERT(po_effect(unit, PO_SLOW, from));
    T_EQ(po_events(unit, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from, foe), 1);
    T_EQ(po_events(unit, EVENT_UNIT_ISSUED_TARGET_ORDER, from, foe), 1);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("slow"));
    T_EQ(G_GetIssuedOrderTarget(unit), foe);

    unit = po_caster(&engineer), player = po_player(unit), from = level.events.write;
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "Aclf" });
    G_ClientCommand(player, 3, (cstring_t[]){ "point", "300", "40" });
    T_ASSERT(po_effect(unit, PO_CLOUD, from));
    T_EQ(po_events(unit, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, from, NULL), 1);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("cloudoffog"));
    T_ASSERT(G_GetIssuedOrderPoint(unit, &spot));
    T_FEQ(spot.x, 300, 0.01f);
    T_FEQ(spot.y, 40, 0.01f);

    unit = po_caster(&engineer), player = po_player(unit), from = level.events.write;
    unit->mana.value = 0;
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "Aclf" });
    G_ClientCommand(player, 3, (cstring_t[]){ "point", "300", "40" });
    T_ASSERT(!po_effect(unit, PO_CLOUD, from));
    T_EQ(po_events(unit, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, from, NULL), 0);
    T_EQ(G_GetIssuedOrderId(unit), 0);
    po_end(&w);
}
#endif
