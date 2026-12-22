#ifdef BZ_TESTS
/*
 * A player's right-click on a tree with a unit that cannot gather (#1973). In 1.29.2 a Footman or a Hero takes a Smart
 * order and walks up to the tree: its current order is smart for about 2.2 s, then none, about 96 short of the tree's
 * centre (tools/parity/probes/input-smart.j, stages 11 and 26). Here the right-click did nothing: Smart on a tree is
 * refused for a unit that does not harvest, as it is for a script's IssueTargetOrder in 1.29.2 too
 * (tools/parity/probes/smart-tree.j), and nothing fell back.
 */
#include "t_utils.h"

#define STW_TREE_X 256.0f // world units; the tree, 640 east of the Footman as in the probe's stage
#define STW_FOOT_X -384.0f // world units; the Footman, 384 west of the screen centre
#define STW_FRAMES 60 // 100 ms frames to run the walk, 6 s; 1.29.2's took 2.2 s

static void stw_noop_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void stw_noop_unicast(edict_t *ent) { (void)ent; }

/* A unit of player 0 that walks and stops. */
static edict_t *stw_unit(uint32_t class_id, float x, float y) {
    edict_t *ent = alloc_test_unit(class_id, x, y);
    ent->s.player = 0, ent->svflags |= SVF_MONSTER, ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand, ent->die = unit_die, ent->unitinfo.MoveSpeed = 270.0f, ent->targtype = TARG_GROUND;
    ent->collision = 16.0f;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* Dispatches one client command line, as the server hands it to the game. */
static void stw_command(edict_t *clent, cstring_t text) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    char buffer[128], *tok;
    cstring_t argv[8];
    uint32_t argc = 0;
    strlcpy(buffer, text, sizeof(buffer));
    for (tok = strtok(buffer, " "); tok && argc < 8; tok = strtok(NULL, " ")) argv[argc++] = tok;
    gi.Write = stw_noop_write, gi.unicast = stw_noop_unicast;
    G_ClientCommand(clent, argc, argv);
    gi.Write = old_write, gi.unicast = old_unicast;
}

/* The Footman right-clicks the tree: it takes Smart and walks toward the tree, then stops short of it, its order none. */
TEST(wc3_smart_tree_walk, a_footman_right_clicking_a_tree_walks_up_to_it) {
    edict_t *clent = &g_edicts[0], *foot, *tree;
    char line[64];

    reset_entities(); setup_test_world(); level.time = 1000;
    clent->inuse = true, clent->client->connected = true, clent->client->ps.number = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), STW_TREE_X, 0.0f);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    tree->targtype = TARG_TREE, tree->health.value = tree->health.max_value = 100;
    foot = stw_unit(MAKEFOURCC('h','f','o','o'), STW_FOOT_X, 0.0f);
    G_SelectEntity(clent->client, foot);
    T_ASSERT(G_FocusSelectedUnit(clent->client, foot));

    snprintf(line, sizeof(line), "smart %d %d 0", (int)(tree - g_edicts), (int)STW_TREE_X);
    stw_command(clent, line);
    T_EQ(G_ScriptCurrentOrderId(foot), G_OrderId("smart"));
    T_NOT_NULL(foot->goalentity);
    FOR_LOOP(i, STW_FRAMES) {
        level.time += FRAMETIME;
        if (foot->currentmove && foot->currentmove->think) foot->currentmove->think(foot);
    }
    /* The fixture bakes no tree footprint, so the walk ends at the tree's point; where the game's ends is input-smart.j's. */
    T_EQ(G_ScriptCurrentOrderId(foot), 0);
    T_ASSERT(foot->s.origin2.x > STW_FOOT_X + 400.0f && foot->s.origin2.x <= STW_TREE_X);
    reset_entities();
}

/* #3101: a Footman has no bag. 1.29.2 still raises `smart` with the item it right-clicks, and the Footman then stands
 * where it is without an order, a walk it was on included (input-behind-tree.j, s12 and s21). Ours raised nothing and
 * walked on. A script's order is refused and raises nothing in both (joins2.j). */
TEST(wc3_smart_tree_walk, a_footman_right_clicking_an_item_stands_and_tells_of_it) {
    static UnitAbilities_t const no_bag = { .abilList = "" }; /* the fixture's Footman has Aihn, an inventory */
    edict_t *clent = &g_edicts[0], *foot, *item;
    char line[64];
    uint32_t mark, told = 0;

    reset_entities(); setup_test_world(); level.time = 1000;
    clent->inuse = true, clent->client->connected = true, clent->client->ps.number = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    item = alloc_test_unit(MAKEFOURCC('r','a','t','f'), STW_TREE_X, 0.0f);
    item->targtype = TARG_ITEM;
    G_AddItem(item)->in_world = true, G_GetItem(item)->inventory_slot = -1;
    foot = stw_unit(MAKEFOURCC('h','f','o','o'), STW_FOOT_X, 0.0f);
    foot->data.UnitAbilities = &no_bag;
    G_SelectEntity(clent->client, foot);
    T_ASSERT(G_FocusSelectedUnit(clent->client, foot));
    T_ASSERT(unit_issueorder(foot, "move", &MAKE(vec2_t, STW_FOOT_X, 500.0f)));
    T_ASSERT(!unit_issuetargetorder(foot, "smart", item));
    T_EQ(G_ScriptCurrentOrderId(foot), G_OrderId("move"));

    mark = level.events.write;
    snprintf(line, sizeof(line), "smart %d %d 0", (int)(item - g_edicts), (int)STW_TREE_X);
    stw_command(clent, line);
    T_EQ(G_ScriptCurrentOrderId(foot), 0);
    T_ASSERT(!move_is_active_order_walk(foot));
    for (uint32_t n = mark; n < level.events.write; n++)
        if (G_QueuedEvent(n)->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && G_QueuedEvent(n)->edict == foot) told++;
    T_EQ(told, 1);
    reset_entities();
}
#endif
