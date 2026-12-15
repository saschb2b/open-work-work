#ifdef BZ_TESTS
/* #2732. Over a canopy, 1.29.2 issued Smart at the ground under the cursor to a non-gatherer
 * and flashed green arrows there. The trunk can be hundreds of units behind that point. */
#include "t_utils.h"

static int canopy_stage, canopy_marks;
static vec3_t canopy_point;
static edict_t *canopy_recipient;

/* Find a point confirmation among the HUD messages rebuilding the selection. */
static void canopy_write(pfWriteType_t type, void const *data) {
    if (canopy_stage == 2 && type == PF_POSITION) {
        canopy_point = *(vec3_t const *)data;
        canopy_stage = 3;
    } else if (canopy_stage == 1 && type == PF_BYTE && *(uint8_t const *)data == TE_MOVE_CONFIRMATION)
        canopy_stage = 2;
    else
        canopy_stage = type == PF_BYTE && *(uint8_t const *)data == svc_temp_entity;
}

static void canopy_send(edict_t *ent) {
    if (canopy_stage == 3)
        canopy_marks++, canopy_recipient = ent;
    canopy_stage = 0;
}

/* Exercise both the client's traced click and the entity-only console command. */
static void canopy_click(bool traced) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    edict_t *clent = &g_edicts[0], *units[2];
    char number[16];
    cstring_t argv[] = { "smart", number, "334", "-887" };
    vec2_t const want = traced ? MAKE(vec2_t, 334, -887) : MAKE(vec2_t, 256, -1088);
    reset_entities();
    setup_test_world();
    level.time = 1000;
    G_SetClientConnected(clent, true);
    clent->client->ps.number = 0;
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), 256, -1088);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
    snprintf(number, sizeof(number), "%d", (int)(tree - g_edicts));
    FOR_LOOP(i, 2) {
        edict_t *u = units[i] = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -400, -544 + (int)i * 96);
        u->s.player = 0;
        u->svflags |= SVF_MONSTER;
        u->movetype = MOVETYPE_STEP;
        u->stand = unit_stand;
        u->unitinfo.MoveSpeed = 300;
        u->targtype = TARG_GROUND;
        unit_stand(u);
        gi.LinkEntity(u);
        G_SelectEntity(clent->client, u);
    }
    canopy_stage = canopy_marks = 0;
    canopy_recipient = NULL;
    canopy_point = MAKE(vec3_t, 0);
    gi.Write = canopy_write;
    gi.unicast = canopy_send;
    G_ClientCommand(clent, traced ? 4 : 2, argv);
    gi.Write = write;
    gi.unicast = send;
    FOR_LOOP(i, 2) {
        vec2_t point = { 0 };
        T_EQ(G_ScriptCurrentOrderId(units[i]), G_OrderId("smart"));
        T_ASSERT(G_GetIssuedOrderPoint(units[i], &point));
        T_FEQ(point.x, want.x, 0.01f);
        T_FEQ(point.y, want.y, 0.01f);
    }
    T_EQ(canopy_marks, 1);
    T_ASSERT(canopy_recipient == clent);
    T_FEQ(canopy_point.x, want.x, 0.01f);
    T_FEQ(canopy_point.y, want.y, 0.01f);
    reset_entities();
}

TEST(wc3_smart_canopy, group_walks_to_and_confirms_the_cursor_once) { canopy_click(true); }
TEST(wc3_smart_canopy, entity_only_command_uses_the_tree_position) { canopy_click(false); }
#endif
