#ifdef BZ_TESTS
/*
 * t_arrow_target_orders.c - the arrows' one-shot target orders.
 *
 * An arrow's command-card click attacks one target with the arrow once, without touching its autocast. Its order is
 * the arrow's target order: Black Arrow's "blackarrow", Incinerate Arrow's "incineratearrow" and Poison Arrows'
 * "poisonarrowstarg" (their profile Order), Searing Arrows' "flamingarrowstarg" (which its profile does not name: its
 * Order is the autocast's "flamingarrows"). IssueTargetOrder(u, "blackarrow", t) and the same order by id perform
 * that attack and publish the issued-target-order events; before, all of them were refused (issue #494). Clicking
 * Incinerate Arrow did nothing, since its click flipped a toggle that has no cast.
 *
 * The profile lines are 1.29.2's (NightElfAbilityFunc.txt, NeutralAbilityFunc.txt, CommonAbilityFunc.txt); the
 * AbilityData rows are the test's, each arrow with a mana cost of its own so a shot shows which arrow it fired.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define AO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AO_MANA 500 // mana points; more than every arrow's cost twice, so a refused shot is never a lack of mana

static char const ao_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X1;Y2;K\"ANba\"\nC;X2;K\"ANba\"\nC;X3;K1\nC;X4;K13\nC;X5;K15\nC;X6;K\"enemy,ground,organic\"\n"
    "C;X1;Y3;K\"AHfa\"\nC;X2;K\"AHfa\"\nC;X3;K1\nC;X4;K7\nC;X5;K20\nC;X6;K\"enemy,ground,organic\"\n"
    "C;X1;Y4;K\"ANia\"\nC;X2;K\"ANia\"\nC;X3;K1\nC;X4;K11\nC;X5;K4\nC;X6;K\"enemy,ground,organic\"\n"
    "C;X1;Y5;K\"AEpa\"\nC;X2;K\"AEpa\"\nC;X3;K1\nC;X4;K5\nC;X5;K9\nC;X6;K\"enemy,ground,organic\"\n"
    "E\n";

static char const ao_profile[] =
    "[AHfa]\nOrder=flamingarrows\nUnorder=unflamingarrows\n"
    "[ANba]\nOrderon=blackarrowon\nOrderoff=blackarrowoff\nOrder=blackarrow\n"
    "[ANia]\norder=incineratearrow\norderon=incineratearrowon\norderoff=incineratearrowon\n"
    "[AEpa]\nOrder=poisonarrowstarg\nOrderon=poisonarrows\nOrderoff=unpoisonarrows\n";

typedef struct {
    uint32_t code;
    cstring_t order;
    float cost;
} arrowCase_t;

static arrowCase_t const ao_cases[] = {
    { AO('A','N','b','a'), "blackarrow", 13 },
    { AO('A','H','f','a'), "flamingarrowstarg", 7 },
    { AO('A','N','i','a'), "incineratearrow", 11 },
    { AO('A','E','p','a'), "poisonarrowstarg", 5 },
};

typedef struct { slkTestData_t *rows, *old; edict_t *archer, *enemy; } arrowWorld_t;

/* A fresh world: player 0's ranged archer with `code` learned and mana to spare, and player 1's footman in range. */
static arrowWorld_t ao_begin(uint32_t code) {
    static UnitAbilities_t none = { .abilList = "" };
    arrowWorld_t w = { parse_slk_string(ao_abilities), NULL, NULL, NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(ao_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.archer = alloc_test_unit(AO('h','r','i','f'), 0, 0);
    w.enemy = alloc_test_unit(AO('h','f','o','o'), 100, 0);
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
    w.archer->mana.value = w.archer->mana.max_value = AO_MANA;
    return w;
}

static void ao_end(arrowWorld_t *w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* How many `type` events `unit` published since event `from`. */
static uint32_t ao_events(edict_t *unit, EVENTTYPE type, uint32_t from) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++)
        n += G_QueuedEvent(i)->type == type && G_QueuedEvent(i)->edict == unit;
    return n;
}

/* One shot of the archer's weapon through the launch (Black Arrow commits there) and the hit (the others). */
static void ao_shoot(arrowWorld_t *w) {
    uint32_t code = 0, rank = 0;
    S_BlackArrowPrepareAttack(w->archer, w->enemy, &code, &rank);
    S_ResolveAttackHitWithArrow(w->archer, w->enemy, 10, code, rank);
}

/* The order was accepted as one issued target order at the enemy, the archer attacks it, and its first shot alone
 * carries the arrow: the arrow's cost is spent once. Its autocast stays off. */
static void ao_expect_one_shot(arrowWorld_t *w, arrowCase_t const *c, uint32_t from) {
    T_EQ(ao_events(w->archer, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from), 1);
    T_EQ(ao_events(w->archer, EVENT_UNIT_ISSUED_TARGET_ORDER, from), 1);
    T_EQ(G_GetIssuedOrderId(w->archer), G_OrderId(c->order));
    T_ASSERT(G_GetIssuedOrderTarget(w->archer) == w->enemy);
    T_ASSERT(w->archer->goalentity == w->enemy);
    T_ASSERT(!G_UnitAutocastIsOn(w->archer, c->code));
    ao_shoot(w);
    T_FEQ(w->archer->mana.value, AO_MANA - c->cost, 0.001f);
    ao_shoot(w);
    T_FEQ(w->archer->mana.value, AO_MANA - c->cost, 0.001f);
    T_ASSERT(!G_UnitAutocastIsOn(w->archer, c->code));
}

static void ao_by_order(bool by_id) {
    FOR_LOOP(i, sizeof(ao_cases) / sizeof(*ao_cases)) {
        arrowCase_t const *c = ao_cases + i;
        arrowWorld_t w = ao_begin(c->code);
        uint32_t const from = level.events.write;
        T_ASSERT(G_OrderId(c->order));
        T_ASSERT(by_id ? G_IssueTargetOrderById(w.archer, G_OrderId(c->order), w.enemy)
                       : unit_issuetargetorder(w.archer, c->order, w.enemy));
        ao_expect_one_shot(&w, c, from);
        ao_end(&w);
    }
}

/* The issue's probe: IssueTargetOrder(u, "blackarrow", t) and the other arrows' orders, by string. */
TEST(wc3_spell, arrow_target_order_fires_one_arrow_by_string) { ao_by_order(false); }

/* The same orders by id (852577 is "blackarrow"). */
TEST(wc3_spell, arrow_target_order_fires_one_arrow_by_id) { ao_by_order(true); }

/* An arrow whose autocast is on keeps it on through its target order; a unit without the arrow, or with another
 * arrow, refuses the order and publishes nothing. */
TEST(wc3_spell, arrow_target_order_keeps_autocast_and_needs_its_arrow) {
    FOR_LOOP(i, sizeof(ao_cases) / sizeof(*ao_cases)) {
        arrowCase_t const *c = ao_cases + i, *other = ao_cases + (i + 1) % (sizeof(ao_cases) / sizeof(*ao_cases));
        arrowWorld_t w = ao_begin(c->code);
        uint32_t from;
        T_ASSERT(G_SetUnitAutocast(w.archer, c->code, true));
        T_ASSERT(unit_issuetargetorder(w.archer, c->order, w.enemy));
        T_ASSERT(G_UnitAutocastIsOn(w.archer, c->code));
        from = level.events.write;
        T_ASSERT(!unit_issuetargetorder(w.archer, other->order, w.enemy));
        T_EQ(ao_events(w.archer, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from), 0);
        ao_end(&w);
    }
}

/* 1.29.2 (tools/parity/probes/order-names.j, #3098): a Footman given Poison, Searing or Cold Arrows took their orders and
 * his next blow alone dealt the bonus, at an enemy and at a unit of his own. Ours asked for a missile and refused. */
TEST(wc3_spell, an_arrow_ordered_in_melee_rides_on_one_blow) {
    static arrowCase_t const melee[] = {
        { AO('A','H','f','a'), "flamingarrowstarg", 20 },
        { AO('A','E','p','a'), "poisonarrowstarg", 9 },
    };
    FOR_LOOP(i, 4) {
        arrowCase_t const *c = melee + i / 2;
        arrowWorld_t w = ao_begin(c->code);
        w.archer->unit_state->attack1.weapon = WPN_NORMAL;
        if (i % 2) w.enemy->s.player = 0;
        T_ASSERT(unit_issuetargetorder(w.archer, c->order, w.enemy));
        ao_shoot(&w);
        T_FEQ(w.enemy->health.value, 1000.0f - 10.0f - c->cost, 0.01f); /* `cost` holds the bonus here */
        ao_shoot(&w);
        T_FEQ(w.enemy->health.value, 1000.0f - 20.0f - c->cost, 0.01f);
        ao_end(&w);
    }
}

/* Clicking an arrow opens target mode and choosing the enemy fires one arrow at it and issues the arrow's target
 * order. Incinerate Arrow's click did nothing before, and Poison Arrows' click flipped a status. */
TEST(wc3_spell, arrow_button_click_fires_one_arrow_and_issues_its_order) {
    FOR_LOOP(i, sizeof(ao_cases) / sizeof(*ao_cases)) {
        arrowCase_t const *c = ao_cases + i;
        arrowWorld_t w = ao_begin(c->code);
        edict_t *player = &g_edicts[0];
        gameClient_t *client = &game.clients[0];
        char number[16];
        uint32_t from;
        player->inuse = true, player->client = client;
        client->connected = true, client->ps.number = 0;
        G_SelectEntity(client, w.archer);
        G_SelectEntity(client, w.enemy);
        T_ASSERT(G_FocusSelectedUnit(client, w.archer));
        snprintf(number, sizeof(number), "%u", (unsigned)w.enemy->s.number);
        G_ClientCommand(player, 2, (cstring_t[]){ "button", GetClassName(c->code) });
        T_NOT_NULL(client->menu.on_entity_selected);
        from = level.events.write;
        G_ClientCommand(player, 2, (cstring_t[]){ "focus", number });
        T_NULL(client->menu.on_entity_selected);
        ao_expect_one_shot(&w, c, from);
        ao_end(&w);
    }
}
#endif
