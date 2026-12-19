#ifdef BZ_TESTS
/*
 * t_gather_click.c - a click with Gather armed is the target order harvest (issue #3100). 1.29.2 tells a map's order
 * triggers of it, tree and all (input-behind-tree.j). Ours started the walk and told nobody.
 */
#include "t_utils.h"

static void gcl_noop_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void gcl_noop_unicast(edict_t *ent) { (void)ent; }

/* A client command, with the drawing it sends off the wire. */
static void gcl_play(uint32_t argc, cstring_t argv[]) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    gi.Write = gcl_noop_write, gi.unicast = gcl_noop_unicast;
    G_ClientCommand(&g_edicts[0], argc, argv);
    gi.Write = old_write, gi.unicast = old_unicast;
}

static UnitAbilities_t const gcl_gathers[] = { { .abilList = "Ahar" }, { .abilList = "Ahrl" }, { .abilList = "Awha" } };

/* The three abilities' range, what they bring and how often, as 1.29.2 has them. */
static char const gcl_slk[] = "ID;PWXL;N;EBB;Y4;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"Dur1\"\n"
    "C;Y2;X1;K\"Ahar\"\nC;Y2;X2;K\"Ahar\"\nC;Y2;X3;K116\nC;Y2;X4;K1\nC;Y2;X5;K10\nC;Y2;X6;K1\n"
    "C;Y3;X1;K\"Ahrl\"\nC;Y3;X2;K\"Ahrl\"\nC;Y3;X3;K128\nC;Y3;X4;K2\nC;Y3;X5;K20\nC;Y3;X6;K1.35\n"
    "C;Y4;X1;K\"Awha\"\nC;Y4;X2;K\"Awha\"\nC;Y4;X3;K900\nC;Y4;X4;K5\nC;Y4;X6;K8\nE\n";

/* One selected worker of player 0 at (0, 0) and a living tree at (200, 0). */
static edict_t *gcl_setup(UnitAbilities_t const *abilities, edict_t **tree) {
    static DestructableData_t const data = { .file = "Doodads/Terrain/LordaeronTree/LordaeronTree0.mdx" };
    edict_t *clent = &g_edicts[0], *worker;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    clent->inuse = true, clent->client->connected = true, clent->client->ps.number = 0;
    memset(&clent->client->menu, 0, sizeof(clent->client->menu));
    worker = alloc_test_unit(FS_SLKKey("hpea"), 0.0f, 0.0f);
    worker->s.player = 0, worker->svflags |= SVF_MONSTER, worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand, worker->think = monster_think, worker->unitinfo.MoveSpeed = 190;
    worker->data.UnitAbilities = abilities;
    unit_stand(worker);
    gi.LinkEntity(worker);
    G_SelectEntity(clent->client, worker);
    *tree = G_Spawn();
    (*tree)->class_id = FS_SLKKey("LTlt"), (*tree)->data.DestructableData = &data;
    G_AddDestructable(*tree);
    (*tree)->health.value = (*tree)->health.max_value = 50, (*tree)->targtype = TARG_TREE;
    (*tree)->s.origin.x = 200.0f, (*tree)->s.origin.y = 0.0f;
    gi.LinkEntity(*tree);
    return worker;
}

static uint32_t gcl_heard(uint32_t first, EVENTTYPE type, edict_t const *unit, edict_t const *tree) {
    uint32_t heard = 0;
    for (uint32_t i = first; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        heard += event->type == type && event->edict == unit && event->source == tree &&
            (uint32_t)event->value == G_OrderId("harvest");
    }
    return heard;
}

TEST(wc3_gather_click, every_gather_button_issues_harvest_on_the_tree) {
    slkTestData_t *rows = parse_slk_string(gcl_slk), *old = G_SetSLKRows("AbilityData", rows);
    FOR_LOOP(i, 3) {
        char number[16];
        edict_t *tree, *worker = gcl_setup(&gcl_gathers[i], &tree);
        uint32_t const first = level.events.write;
        snprintf(number, sizeof(number), "%u", (unsigned)tree->s.number);
        gcl_play(2, (cstring_t[]){ "button", gcl_gathers[i].abilList });
        gcl_play(5, (cstring_t[]){ "select", number, "at", "200", "0" });
        T_EQ(gcl_heard(first, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, worker, tree), 1u);
        T_EQ(gcl_heard(first, EVENT_UNIT_ISSUED_TARGET_ORDER, worker, tree), 1u);
        T_EQ(G_ScriptCurrentOrderId(worker), G_OrderId("harvest"));
        T_ASSERT(worker->goalentity == tree);
        T_NULL(g_edicts[0].client->menu.on_entity_selected);
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* On a unit it stays armed: 1.29.2 answers "Must target resources.". */
TEST(wc3_gather_click, a_unit_is_no_resource) {
    char number[16];
    edict_t *tree, *worker = gcl_setup(&gcl_gathers[0], &tree);
    uint32_t const first = level.events.write;
    snprintf(number, sizeof(number), "%u", (unsigned)worker->s.number);
    gcl_play(2, (cstring_t[]){ "button", "Ahar" });
    gcl_play(5, (cstring_t[]){ "select", number, "at", "0", "0" });
    T_NOT_NULL(g_edicts[0].client->menu.on_entity_selected);
    T_EQ(level.events.write, first);
    T_EQ(G_ScriptCurrentOrderId(worker), 0u);
}

/* Behind Shift it waits for the walk before it, and is heard as it starts. */
TEST(wc3_gather_click, behind_shift_it_waits) {
    char number[16];
    edict_t *tree, *worker = gcl_setup(&gcl_gathers[0], &tree);
    snprintf(number, sizeof(number), "%u", (unsigned)tree->s.number);
    gcl_play(3, (cstring_t[]){ "smartpoint", "-400", "0" });
    uint32_t const first = level.events.write;
    gcl_play(2, (cstring_t[]){ "button", "Ahar" });
    gcl_play(6, (cstring_t[]){ "select", number, "queue", "at", "200", "0" });
    T_EQ(gcl_heard(first, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, worker, tree), 0u);
    T_EQ(G_UnitQueuedOrderCount(worker), 1u);
    T_EQ(G_ScriptCurrentOrderId(worker), G_OrderId("smart"));
}
#endif
