#ifdef BZ_TESTS
/*
 * t_player_move_orders.c - a player's walk is an order a map's triggers hear (issue #3004). In 1.29.2 a right click on
 * the ground or the minimap issues "smart" and the Move button "move", each with the click as its point for every unit
 * of the group, and GetUnitCurrentOrder reads it until the unit arrives (input-order-events.j). Ours walked the units
 * without an order: no event, and the script read 0. The Move and Patrol buttons also take a unit as their target, and
 * a click on what they do not follow is one on the ground under it (input-order-targets.txt).
 */
#include "t_utils.h"

#define PMO_UNITS 2

static void pmo_noop_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void pmo_noop_unicast(edict_t *ent) { (void)ent; }

static edict_t *pmo_setup(edict_t *units[PMO_UNITS], uint32_t count) {
    edict_t *clent = &g_edicts[0];
    reset_entities(); /* the units of the case before are selected no more */
    setup_test_world();
    G_SetFormationOn(-1, true);
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    clent->inuse = true, clent->client->connected = true, clent->client->ps.number = 0;
    memset(&clent->client->menu, 0, sizeof(clent->client->menu)); /* a click with Shift leaves the button armed */
    FOR_LOOP(i, count) {
        edict_t *ent = units[i] = alloc_test_unit(FS_SLKKey("hfoo"), i * 64.0f, 0.0f);
        ent->s.player = 0, ent->svflags |= SVF_MONSTER, ent->movetype = MOVETYPE_STEP;
        ent->stand = unit_stand, ent->think = monster_think, ent->unitinfo.MoveSpeed = 270, ent->targtype = TARG_GROUND;
        unit_stand(ent);
        gi.LinkEntity(ent);
        G_SelectEntity(clent->client, ent);
    }
    return clent;
}

/* A button of the command card, if one is named, then a client command; the drawing they send stays off the wire. */
static void pmo_play(edict_t *clent, cstring_t button, uint32_t argc, cstring_t argv[]) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    gi.Write = pmo_noop_write, gi.unicast = pmo_noop_unicast;
    if (button) G_ClientCommand(clent, 2, (cstring_t[]){ "button", button });
    G_ClientCommand(clent, argc, argv);
    gi.Write = old_write, gi.unicast = old_unicast;
}

/* The button, then a click on `target` with the ground at (200, 40) under the cursor; `queue` with Shift held. */
static void pmo_click(edict_t *clent, cstring_t button, edict_t const *target, bool queue) {
    char number[16];
    snprintf(number, sizeof(number), "%u", (unsigned)target->s.number);
    if (queue) pmo_play(clent, button, 6, (cstring_t[]){ "select", number, "queue", "at", "200", "40" });
    else pmo_play(clent, button, 5, (cstring_t[]){ "select", number, "at", "200", "40" });
}

/* Another unit, not selected, at (200, 0). */
static edict_t *pmo_other(uint32_t class_id, uint32_t player) {
    edict_t *ent = alloc_test_unit(class_id, 200.0f, 0.0f);
    ent->s.player = player, ent->svflags |= SVF_MONSTER, ent->targtype = TARG_GROUND, ent->stand = unit_stand;
    ent->health.value = ent->health.max_value = 420;
    gi.LinkEntity(ent);
    return ent;
}

/* A living tree at (200, 0). */
static edict_t *pmo_tree(void) {
    static DestructableData_t const data = { .file = "Doodads/Terrain/LordaeronTree/LordaeronTree0.mdx" };
    edict_t *tree = G_Spawn();
    tree->class_id = FS_SLKKey("LTlt"), tree->data.DestructableData = &data;
    G_AddDestructable(tree);
    tree->health.value = tree->health.max_value = 50, tree->targtype = TARG_TREE;
    tree->s.origin.x = 200.0f, tree->s.origin.y = 0.0f;
    gi.LinkEntity(tree);
    return tree;
}

/* Whether the unit was given `order` at `target` once since `first`, and follows it. */
static bool pmo_follows(uint32_t first, edict_t const *unit, cstring_t order, edict_t const *target) {
    uint32_t heard = 0;
    for (uint32_t i = first; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        heard += event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && event->edict == unit &&
            (uint32_t)event->value == G_OrderId(order) && event->source == target;
    }
    return heard == 1 && unit->orders->follow_target == target && G_ScriptCurrentOrderId(unit) == G_OrderId(order);
}

/* How many of the events since `first` tell of `order` given to the unit with (x, y) as its point. */
static uint32_t pmo_heard(uint32_t first, EVENTTYPE type, edict_t const *unit, cstring_t order, float x, float y) {
    uint32_t heard = 0;
    for (uint32_t i = first; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        heard += event->type == type && event->edict == unit && (uint32_t)event->value == G_OrderId(order) &&
            event->has_point && event->point.x == x && event->point.y == y;
    }
    return heard;
}

static void pmo_expect(uint32_t first, edict_t const *unit, cstring_t order, float x, float y) {
    T_EQ(pmo_heard(first, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, unit, order, x, y), 1u);
    T_EQ(pmo_heard(first, EVENT_UNIT_ISSUED_POINT_ORDER, unit, order, x, y), 1u);
    T_EQ(G_ScriptCurrentOrderId(unit), G_OrderId(order));
}

TEST(wc3_player_move_orders, a_right_click_on_the_ground_issues_smart_at_the_click) {
    for (uint32_t count = 1; count <= PMO_UNITS; count++) {
        edict_t *units[PMO_UNITS], *clent = pmo_setup(units, count);
        uint32_t const first = level.events.write;
        pmo_play(clent, NULL, 3, (cstring_t[]){ "smartpoint", "400", "320" });
        FOR_LOOP(i, count) pmo_expect(first, units[i], "smart", 400, 320);
        FOR_LOOP(i, count) T_ASSERT(units[i]->goalentity && G_UnitHasActiveOrder(units[i]));
        if (count > 1) T_ASSERT(units[0]->movement->group_move_id && units[0]->goalentity != units[1]->goalentity);
    }
}

TEST(wc3_player_move_orders, the_move_button_issues_move_at_the_click) {
    for (uint32_t count = 1; count <= PMO_UNITS; count++) {
        edict_t *units[PMO_UNITS], *clent = pmo_setup(units, count);
        uint32_t const first = level.events.write;
        pmo_play(clent, "CmdMove", 3, (cstring_t[]){ "point", "400", "320" });
        FOR_LOOP(i, count) pmo_expect(first, units[i], "move", 400, 320);
    }
}

/* Each leg behind Shift is heard as it starts, as "smart" too; it was "move". */
TEST(wc3_player_move_orders, a_right_click_behind_shift_issues_smart_as_it_starts) {
    for (uint32_t count = 1; count <= PMO_UNITS; count++) {
        edict_t *units[PMO_UNITS], *clent = pmo_setup(units, count);
        pmo_play(clent, NULL, 3, (cstring_t[]){ "smartpoint", "400", "320" });
        uint32_t const first = level.events.write;
        pmo_play(clent, NULL, 4, (cstring_t[]){ "smartpoint", "-400", "320", "queue" });
        T_EQ(level.events.write, first);
        FOR_LOOP(i, count) {
            T_ASSERT(G_UnitStartNextQueuedOrder(units[i]));
            pmo_expect(first, units[i], "smart", -400, 320);
        }
        if (count > 1) T_ASSERT(units[0]->movement->group_move_id == units[1]->movement->group_move_id);
        if (count > 1) T_ASSERT(units[0]->movement->group_move_id);
    }
}

/* The order is over once the unit stands at the click. */
TEST(wc3_player_move_orders, the_order_ends_on_arrival) {
    edict_t *units[PMO_UNITS], *clent = pmo_setup(units, 1);
    pmo_play(clent, NULL, 3, (cstring_t[]){ "smartpoint", "160", "0" });
    T_EQ(G_ScriptCurrentOrderId(units[0]), G_OrderId("smart"));
    FOR_LOOP(i, 20) {
        level.time += FRAMETIME, level.framenum++;
        G_RunEntities();
    }
    T_EQ(G_ScriptCurrentOrderId(units[0]), 0u);
    T_ASSERT(Vector2_distance(&units[0]->s.origin2, &MAKE(vec2_t, 160, 0)) < 40);
}

/* Move follows any unit, an enemy's and a building too; Patrol a friendly unit that can walk. */
TEST(wc3_player_move_orders, move_and_patrol_clicked_on_a_unit_follow_it) {
    static struct { cstring_t button, order; uint32_t class_id, player; bool follows; } const cases[] = {
        { "CmdMove", "move", MAKEFOURCC('h','f','o','o'), 0, true },
        { "CmdMove", "move", MAKEFOURCC('h','f','o','o'), 1, true },
        { "CmdMove", "move", MAKEFOURCC('h','h','o','u'), 0, true },
        { "CmdPatrol", "patrol", MAKEFOURCC('h','f','o','o'), 0, true },
        { "CmdPatrol", "patrol", MAKEFOURCC('h','f','o','o'), 1, false },
        { "CmdPatrol", "patrol", MAKEFOURCC('h','h','o','u'), 0, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        edict_t *units[PMO_UNITS], *clent = pmo_setup(units, PMO_UNITS), *other = pmo_other(cases[i].class_id, cases[i].player);
        uint32_t const first = level.events.write;
        pmo_click(clent, cases[i].button, other, false);
        FOR_LOOP(j, PMO_UNITS) {
            T_EQ(pmo_follows(first, units[j], cases[i].order, other), cases[i].follows);
            T_EQ(pmo_heard(first, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, units[j], cases[i].order, 200, 40), !cases[i].follows);
        }
        T_NULL(clent->client->menu.on_entity_selected); /* the click was taken: the button is done */
    }
}

/* No target for the button: the click is the ground's under it. A unit does not follow itself, but in a group the
 * others follow it and it stays. */
TEST(wc3_player_move_orders, a_click_on_a_tree_or_on_the_unit_itself_is_one_on_the_ground) {
    static struct { cstring_t button, order; } const buttons[] = {
        { "CmdMove", "move" }, { "CmdPatrol", "patrol" }, { "CmdAttack", "attack" },
    };
    FOR_LOOP(i, sizeof(buttons) / sizeof(*buttons)) FOR_LOOP(itself, 2) {
        edict_t *units[PMO_UNITS], *clent = pmo_setup(units, 1), *tree = pmo_tree();
        uint32_t const first = level.events.write;
        if (i == 2 && !itself) continue; /* an attack at a tree is not settled here */
        pmo_click(clent, buttons[i].button, itself ? units[0] : tree, false);
        T_EQ(pmo_heard(first, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, units[0], buttons[i].order, 200, 40), 1u);
        T_NULL(clent->client->menu.on_entity_selected);
    }
    edict_t *units[PMO_UNITS], *clent = pmo_setup(units, PMO_UNITS);
    pmo_play(clent, NULL, 3, (cstring_t[]){ "smartpoint", "400", "320" });
    uint32_t const first = level.events.write;
    pmo_click(clent, "CmdMove", units[1], false);
    T_ASSERT(pmo_follows(first, units[0], "move", units[1]));
    T_ASSERT(!G_UnitHasActiveOrder(units[1]));
    T_EQ(G_ScriptCurrentOrderId(units[1]), 0u);
}

/* A right click into the trees behind Shift names the tree; a unit that gathers no wood walks to the click. */
TEST(wc3_player_move_orders, a_right_click_on_a_tree_behind_shift_walks_to_the_click) {
    edict_t *units[PMO_UNITS], *clent = pmo_setup(units, 1), *tree = pmo_tree();
    char number[16];
    snprintf(number, sizeof(number), "%u", (unsigned)tree->s.number);
    pmo_play(clent, NULL, 3, (cstring_t[]){ "smartpoint", "-200", "40" });
    uint32_t const first = level.events.write;
    pmo_play(clent, NULL, 5, (cstring_t[]){ "smart", number, "200", "40", "queue" });
    T_EQ(level.events.write, first);
    T_ASSERT(G_UnitStartNextQueuedOrder(units[0]));
    pmo_expect(first, units[0], "smart", 200, 40);
}

/* A building goes nowhere, so a Move at one is over on arrival; at a unit it goes on. */
TEST(wc3_player_move_orders, a_move_at_a_building_ends_on_arrival) {
    FOR_LOOP(building, 2) {
        edict_t *units[PMO_UNITS], *clent = pmo_setup(units, 1);
        edict_t *other = pmo_other(building ? MAKEFOURCC('h','h','o','u') : MAKEFOURCC('h','f','o','o'), 0);
        pmo_click(clent, "CmdMove", other, false);
        FOR_LOOP(i, 30) {
            level.time += FRAMETIME, level.framenum++;
            G_RunEntities();
        }
        T_EQ(G_ScriptCurrentOrderId(units[0]), building ? 0u : G_OrderId("move"));
    }
}

/* Shift keeps a Patrol behind the walk that runs, at the click or at a unit. */
TEST(wc3_player_move_orders, patrol_behind_shift_waits_for_the_walk) {
    FOR_LOOP(at_unit, 2) {
        edict_t *units[PMO_UNITS], *clent = pmo_setup(units, 1), *other = pmo_other(FS_SLKKey("hfoo"), 0);
        pmo_play(clent, NULL, 3, (cstring_t[]){ "smartpoint", "400", "320" });
        uint32_t const first = level.events.write;
        if (at_unit) pmo_click(clent, "CmdPatrol", other, true);
        else pmo_play(clent, "CmdPatrol", 4, (cstring_t[]){ "point", "200", "40", "queue" });
        T_EQ(level.events.write, first);
        T_EQ(G_ScriptCurrentOrderId(units[0]), G_OrderId("smart"));
        T_ASSERT(G_UnitStartNextQueuedOrder(units[0]));
        if (at_unit) T_ASSERT(pmo_follows(first, units[0], "patrol", other));
        else T_EQ(pmo_heard(first, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, units[0], "patrol", 200, 40), 1u);
    }
}
#endif
