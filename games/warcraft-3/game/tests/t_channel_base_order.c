#ifdef BZ_TESTS
/*
 * t_channel_base_order.c - a map's Channel (ANcl) answers the order its Base Order ID names: DataF, Ncl6 in the
 * map's w3a (docs/games/warcraft-3/custom-map-script-contracts.md). Custom maps order their Channel-based spells by
 * that string from scripts, AI and dummy casters: IssueImmediateOrder(hero, "berserk") on a hero whose only ability
 * is a Channel based on "berserk" casts it and fires its SPELL_EFFECT, and the target and point orders and their ById
 * natives do the same. The order table names only stock abilities' orders, so before this every such order was
 * refused. The ANcl row is 1.29.2's shape (three levels, targs "_", DataF1 "channel" and DataF2 "-"); the custom
 * abilities, their fields and the Blizzard row are the test's own.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define CB(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CB_INSTANT CB('A', '1', 'C', 'I') /* no target; base order "berserk" at level 1, "roar" at level 2 */
#define CB_UNIT CB('A', '1', 'C', 'U')    /* unit target; base order "slow" */
#define CB_POINT CB('A', '1', 'C', 'P')   /* point target; base order "blizzard", the stock order of AHbz */
#define CB_STOCK CB('A', '1', 'C', 'S')   /* sets no base order, so has ANcl's "channel" */
#define CB_BLIZZARD CB('A', 'H', 'b', 'z')
#define CB_BERSERK_ID 852100 // order id; retail's "berserk", what OrderId gives the string natives
#define CB_BLIZZARD_ID 852089 // order id; retail's "blizzard"

/* ANcl as 1.29.2 has it, and a Blizzard of the test's own. */
static char const cb_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataF1\"\nC;X10;K\"DataF2\"\nC;X11;K\"Area1\"\n"
    "C;X1;Y2;K\"ANcl\"\nC;X2;K\"ANcl\"\nC;X3;K3\nC;X4;K\"_\"\nC;X5;K500\nC;X6;K180\nC;X7;K0\nC;X8;K0\n"
    "C;X9;K\"channel\"\nC;X10;K\"-\"\n"
    "C;X1;Y3;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K800\nC;X6;K1\nC;X7;K1\nC;X11;K200\n"
    "E\n";

/* The fields World Editor writes for a Channel the way custom maps make them: Follow Through Time 0 (Ncl1), Target
 * Type (Ncl2), Options with Visible set (Ncl3), Disable Other Abilities off (Ncl5) and Base Order ID (Ncl6). */
static unitModification_t cb_instant_mods[] = {
    { CB('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 2 } },
    { CB('N','c','l','1'), mod_unreal, 1, 1, &(float){ 0 } },
    { CB('N','c','l','1'), mod_unreal, 2, 1, &(float){ 0 } },
    { CB('N','c','l','2'), mod_int, 1, 2, &(int32_t){ 0 } },
    { CB('N','c','l','3'), mod_int, 1, 3, &(int32_t){ 1 } },
    { CB('N','c','l','5'), mod_int, 1, 5, &(int32_t){ 0 } },
    { CB('N','c','l','6'), mod_string, 1, 6, "berserk" },
    { CB('N','c','l','6'), mod_string, 2, 6, "roar" },
};
static unitModification_t cb_unit_mods[] = {
    { CB('N','c','l','1'), mod_unreal, 1, 1, &(float){ 0 } },
    { CB('N','c','l','2'), mod_int, 1, 2, &(int32_t){ 1 } },
    { CB('N','c','l','6'), mod_string, 1, 6, "slow" },
};
static unitModification_t cb_point_mods[] = {
    { CB('N','c','l','1'), mod_unreal, 1, 1, &(float){ 0 } },
    { CB('N','c','l','2'), mod_int, 1, 2, &(int32_t){ 2 } },
    { CB('N','c','l','6'), mod_string, 1, 6, "blizzard" },
};
static unitModification_t cb_stock_mods[] = {
    { CB('N','c','l','1'), mod_unreal, 1, 1, &(float){ 0 } },
};
static unitData_t cb_custom[] = {
    { CB('A','N','c','l'), CB_INSTANT, sizeof(cb_instant_mods) / sizeof(*cb_instant_mods), cb_instant_mods },
    { CB('A','N','c','l'), CB_UNIT, sizeof(cb_unit_mods) / sizeof(*cb_unit_mods), cb_unit_mods },
    { CB('A','N','c','l'), CB_POINT, sizeof(cb_point_mods) / sizeof(*cb_point_mods), cb_point_mods },
    { CB('A','N','c','l'), CB_STOCK, sizeof(cb_stock_mods) / sizeof(*cb_stock_mods), cb_stock_mods },
};
static mapInfo_t const cb_map = { .num_userCreatedAbilities = sizeof(cb_custom) / sizeof(*cb_custom),
                                  .userCreatedAbilities = cb_custom };

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } cbWorld_t;

static cbWorld_t cb_begin(void) {
    cbWorld_t w = { parse_slk_string(cb_abilities), NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    G_SetMapAbilityOverrides(&cb_map);
    return w;
}

static void cb_end(cbWorld_t *w) {
    G_SetMapAbilityOverrides(NULL);
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* One living unit of player 0 at x, with mana to spare. */
static edict_t *cb_unit(uint32_t class_id, float x) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 500;
    unit->mana.value = unit->mana.max_value = 200;
    return unit;
}

/* A fresh world and a hero that has learned `code` at `rank`. */
static edict_t *cb_hero(uint32_t code, uint32_t rank) {
    edict_t *hero;
    reset_entities(); setup_test_world(); level.time = 1000;
    hero = cb_unit(CB('H','p','a','l'), 0);
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = rank);
    return hero;
}

/* Whether `caster` fired SPELL_EFFECT for `code` since event `from`, on `target` when one is given. */
static bool cb_effect(edict_t *caster, uint32_t code, uint32_t from, edict_t *target) {
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->type == EVENT_PLAYER_UNIT_SPELL_EFFECT && evt->edict == caster && evt->value == (int32_t)code &&
            (!target || evt->source == target)) return true;
    }
    return false;
}

/* The order a hero's Channel answers is its Base Order ID at the hero's level, by name and by id. */
TEST(wc3_spell, channel_base_order_names_the_immediate_order) {
    cbWorld_t w = cb_begin();
    edict_t *hero = cb_hero(CB_INSTANT, 1);
    uint32_t from = level.events.write;

    T_ASSERT(unit_issueimmediateorder(hero, "berserk"));
    T_ASSERT(cb_effect(hero, CB_INSTANT, from, NULL));
    T_EQ(G_GetIssuedOrderId(hero), CB_BERSERK_ID);
    /* IssueImmediateOrderById(hero, 852100), and IssueImmediateOrder through OrderId. */
    hero = cb_hero(CB_INSTANT, 1), from = level.events.write;
    T_ASSERT(G_IssueImmediateOrderById(hero, CB_BERSERK_ID));
    T_ASSERT(cb_effect(hero, CB_INSTANT, from, NULL));
    /* Channel's own order is no longer this ability's. */
    hero = cb_hero(CB_INSTANT, 1), from = level.events.write;
    T_ASSERT(!unit_issueimmediateorder(hero, "channel"));
    T_ASSERT(!cb_effect(hero, CB_INSTANT, from, NULL));
    /* The second level's Base Order ID is "roar": the hero at that level answers it and not the first level's. */
    hero = cb_hero(CB_INSTANT, 2), from = level.events.write;
    T_ASSERT(!unit_issueimmediateorder(hero, "berserk"));
    T_ASSERT(unit_issueimmediateorder(hero, "roar"));
    T_ASSERT(cb_effect(hero, CB_INSTANT, from, NULL));
    /* A Channel whose map leaves Base Order ID alone has ANcl's, "channel". */
    hero = cb_hero(CB_STOCK, 1), from = level.events.write;
    T_ASSERT(!unit_issueimmediateorder(hero, "berserk"));
    T_ASSERT(unit_issueimmediateorder(hero, "channel"));
    T_ASSERT(cb_effect(hero, CB_STOCK, from, NULL));
    cb_end(&w);
}

/* A unit-target Channel in a unit's own ability list and a point-target one a script gave a dummy caster
 * (UnitAddAbility) answer their target and point orders; a stock ability the unit has keeps its order. */
TEST(wc3_spell, channel_base_order_names_target_and_point_orders) {
    static UnitAbilities_t const slower = { .abilList = "A1CU" };
    cbWorld_t w = cb_begin();
    vec2_t const spot = { 300, 0 };
    edict_t *caster, *foe;
    uint32_t from;

    reset_entities(); setup_test_world(); level.time = 1000;
    caster = cb_unit(CB('h','f','o','o'), 0), foe = cb_unit(CB('h','f','o','o'), 100);
    caster->data.UnitAbilities = &slower, foe->s.player = 1, from = level.events.write;
    T_ASSERT(unit_issuetargetorder(caster, "slow", foe));
    T_ASSERT(cb_effect(caster, CB_UNIT, from, foe));

    reset_entities(); setup_test_world(); level.time = 1000;
    caster = cb_unit(CB('h','f','o','o'), 0);
    T_ASSERT(G_ActorAddSkill(caster, CB_POINT));
    from = level.events.write;
    T_ASSERT(unit_issueorder(caster, "blizzard", &spot));
    T_ASSERT(cb_effect(caster, CB_POINT, from, NULL));
    reset_entities(); setup_test_world(); level.time = 1000;
    caster = cb_unit(CB('h','f','o','o'), 0);
    T_ASSERT(G_ActorAddSkill(caster, CB_POINT));
    from = level.events.write;
    T_ASSERT(G_IssuePointOrderById(caster, CB_BLIZZARD_ID, &spot));
    T_ASSERT(cb_effect(caster, CB_POINT, from, NULL));

    /* A hero with Blizzard as well casts the one learned last, whichever is the stock spell (#3128,
     * shared-orders-list.j: AHtb and ANsb on "thunderbolt"). This expected Blizzard for either sequence before. */
    uint32_t const learned[][2] = { { CB_BLIZZARD, CB_POINT }, { CB_POINT, CB_BLIZZARD } };
    FOR_LOOP(i, sizeof(learned) / sizeof(*learned)) {
        caster = cb_hero(learned[i][0], 1), from = level.events.write;
        caster->unit_state->ranks[1] = MAKE(heroability_t, .code = learned[i][1], .level = 1);
        T_ASSERT(unit_issueorder(caster, "blizzard", &spot));
        T_ASSERT(cb_effect(caster, learned[i][1], from, NULL));
        T_ASSERT(!cb_effect(caster, learned[i][0], from, NULL));
    }
    cb_end(&w);
}

/* The player's own click goes by the button's rawcode, not by an order string, so it cast the Channel before this
 * too; kept so the two ways stay one cast. */
TEST(wc3_spell, channel_base_order_button_casts_the_same_channel) {
    cbWorld_t w = cb_begin();
    edict_t *hero = cb_hero(CB_INSTANT, 1), *player = &g_edicts[0];
    cstring_t button[] = { "button", "A1CI" };
    uint32_t const from = level.events.write;

    player->client->ps.number = 0;
    G_SelectEntity(player->client, hero);
    G_ClientCommand(player, 2, button);
    T_ASSERT(cb_effect(hero, CB_INSTANT, from, NULL));
    cb_end(&w);
}
#endif
