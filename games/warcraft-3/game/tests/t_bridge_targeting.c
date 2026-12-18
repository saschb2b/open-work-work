#ifdef BZ_TESTS
/* #2797. Walkable bridges and elevated surfaces: confirmation support height, Attack-Move / Rally /
 * Item-Drop click fallback onto bridge deck points, rally/item ground conformance, and walkable doodads. */
#include "t_utils.h"
#include "../skills/s_skills.h"

static int brt_stage, brt_event, brt_count;
static vec3_t brt_point;
static edict_t *brt_recipient;

static void brt_write(pfWriteType_t type, void const *data) {
    if (brt_stage == 2 && type == PF_POSITION) {
        brt_point = *(vec3_t const *)data;
        brt_stage = 3;
    } else if (brt_stage == 1 && type == PF_BYTE) {
        int32_t const evt = *(int32_t const *)data;
        if (evt == TE_MOVE_CONFIRMATION || evt == TE_ATTACK_CONFIRMATION) {
            brt_event = evt;
            brt_stage = 2;
        } else {
            brt_stage = 0;
        }
    } else {
        brt_stage = type == PF_BYTE && *(int32_t const *)data == svc_temp_entity;
    }
}

static void brt_send(edict_t *ent) {
    if (brt_stage == 3) brt_count++, brt_recipient = ent;
    brt_stage = 0;
}

static void brt_reset_capture(void) {
    brt_stage = brt_event = brt_count = 0;
    brt_point = MAKE(vec3_t, 0);
    brt_recipient = NULL;
}

static edict_t *brt_spawn_bridge(float x, float y, float z, bool walkable, TARGTYPE targtype) {
    static DestructableData_t const bridge_row = {
        .file = "Doodads\\Terrain\\CityBridgeLarge0\\CityBridgeLarge0",
        .walkable = true,
        .maxHealth = 2500.0f,
    };
    static DestructableData_t const wall_row = {
        .file = "Doodads\\Terrain\\CityWall\\CityWall",
        .walkable = false,
        .maxHealth = 500.0f,
    };
    static struct { uint16_t width, height; color32_t map[16]; } bridge_pathtex = { .width = 4, .height = 4 };
    edict_t *ent = alloc_test_unit(MAKEFOURCC('Y','T','1','6'), x, y);
    ent->s.origin = MAKE(vec3_t, x, y, z);
    ent->data.DestructableData = walkable ? &bridge_row : &wall_row;
    SP_monster_tree(ent);
    destructable_t *dstr = G_AddDestructable(ent);
    dstr->alive_pathtex = (pathTex_t *)&bridge_pathtex;
    dstr->placement_solid = true;
    dstr->pathing_active = true;
    dstr->item_table = (uint32_t)-1;
    ent->pathtex = dstr->alive_pathtex;
    ent->targtype = targtype;
    ent->health.value = ent->health.max_value = walkable ? 2500.0f : 500.0f;
    if (walkable) G_RegisterGroundSurface(ent);
    gi.LinkEntity(ent);
    return ent;
}

static edict_t *brt_spawn_footman(float x, float y) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    u->s.player = 0;
    u->svflags |= SVF_MONSTER;
    u->movetype = MOVETYPE_STEP;
    u->stand = unit_stand;
    u->unitinfo.MoveSpeed = 270.0f;
    u->targtype = TARG_GROUND;
    unit_stand(u);
    gi.LinkEntity(u);
    return u;
}

/* Confirmation temp entity carries the walkable support surface Z instead of hardcoded 0. */
TEST(wc3_bridge_targeting, confirmation_sends_walkable_bridge_support_height) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    edict_t *clent = &g_edicts[0];
    vec2_t const pt = { 64.0f, 32.0f };

    reset_entities();
    setup_test_world();
    level.time = 1000;
    G_SetClientConnected(clent, true);
    clent->client->ps.number = 0;
    brt_spawn_bridge(64.0f, 32.0f, 180.0f, true, TARG_BRIDGE);

    brt_reset_capture();
    gi.Write = brt_write;
    gi.unicast = brt_send;
    G_SendPointConfirmation(clent, &pt, true);
    gi.Write = write;
    gi.unicast = send;

    T_EQ(brt_count, 1);
    T_EQ(brt_event, TE_ATTACK_CONFIRMATION);
    T_FEQ(brt_point.x, 64.0f, 0.01f);
    T_FEQ(brt_point.y, 32.0f, 0.01f);
    T_FEQ(brt_point.z, 180.0f, 0.01f);
    reset_entities();
}

/* Retail 1.29.2: Attack (A) + left-click on a walkable bridge issues Attack-Move at the deck point
 * with a red confirmation marker, instead of rejecting the bridge entity and staying stuck in target mode. */
TEST(wc3_bridge_targeting, attack_select_on_walkable_bridge_falls_back_to_attack_move_point) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    edict_t *clent = &g_edicts[0];
    char bridge_num[16];
    cstring_t attack_btn[] = { "button", "CmdAttack" };
    cstring_t cmd[] = { "select", bridge_num, "at", "12", "-140" };

    reset_entities();
    setup_test_world();
    level.time = 1000;
    G_SetClientConnected(clent, true);
    clent->client->ps.number = 0;
    edict_t *bridge = brt_spawn_bridge(32.0f, 0.0f, 0.0f, true, TARG_BRIDGE);
    edict_t *foot = brt_spawn_footman(-320.0f, -240.0f);
    G_SelectEntity(clent->client, foot);
    snprintf(bridge_num, sizeof(bridge_num), "%u", (unsigned)bridge->s.number);

    gi.Write = brt_write;
    gi.unicast = brt_send;
    G_ClientCommand(clent, 2, attack_btn);
    T_NOT_NULL(clent->client->menu.on_entity_selected);
    T_NOT_NULL(clent->client->menu.on_location_selected);

    brt_reset_capture();
    G_ClientCommand(clent, 5, cmd);
    gi.Write = write;
    gi.unicast = send;

    vec2_t issued = { 0 };
    T_EQ(G_ScriptCurrentOrderId(foot), G_OrderId("attack"));
    T_ASSERT(G_GetIssuedOrderPoint(foot, &issued));
    T_FEQ(issued.x, 12.0f, 0.01f);
    T_FEQ(issued.y, -140.0f, 0.01f);
    T_EQ(brt_count, 1);
    T_EQ(brt_event, TE_ATTACK_CONFIRMATION);
    T_FEQ(brt_point.x, 12.0f, 0.01f);
    T_FEQ(brt_point.y, -140.0f, 0.01f);
    T_NULL(clent->client->menu.on_entity_selected);
    reset_entities();
}

/* Negative control: a non-walkable wall destructable rejected by Attack does not fall back to Attack-Move. */
TEST(wc3_bridge_targeting, attack_select_on_nonwalkable_wall_does_not_fall_back) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    edict_t *clent = &g_edicts[0];
    char wall_num[16];
    cstring_t attack_btn[] = { "button", "CmdAttack" };
    cstring_t cmd[] = { "select", wall_num, "at", "12", "-140" };

    reset_entities();
    setup_test_world();
    level.time = 1000;
    G_SetClientConnected(clent, true);
    clent->client->ps.number = 0;
    edict_t *wall = brt_spawn_bridge(32.0f, 0.0f, 0.0f, false, TARG_WALL);
    edict_t *foot = brt_spawn_footman(-320.0f, -240.0f);
    G_SelectEntity(clent->client, foot);
    snprintf(wall_num, sizeof(wall_num), "%u", (unsigned)wall->s.number);

    gi.Write = brt_write;
    gi.unicast = brt_send;
    G_ClientCommand(clent, 2, attack_btn);
    brt_reset_capture();
    G_ClientCommand(clent, 5, cmd);
    gi.Write = write;
    gi.unicast = send;

    T_EQ(brt_count, 0);
    T_EQ(G_ScriptCurrentOrderId(foot), 0u);
    T_NOT_NULL(clent->client->menu.on_entity_selected);
    reset_entities();
}

/* Retail 1.29.2: Rally (both right-click Smart and Y + left-click) onto a walkable bridge sets a
 * point rally at the clicked deck coordinates with green confirmation and EF_GROUND_CONFORM flag. */
TEST(wc3_bridge_targeting, rally_clicks_on_walkable_bridge_use_clicked_point_and_conform_flag) {
    static UnitProfile_t const barracks_profile = { .trains = "hfoo" };
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    edict_t *clent = &g_edicts[0];
    char bridge_num[16];

    reset_entities();
    setup_test_world();
    level.time = 1000;
    G_SetClientConnected(clent, true);
    clent->client->ps.number = 0;
    edict_t *bridge = brt_spawn_bridge(32.0f, 0.0f, 0.0f, true, TARG_BRIDGE);
    edict_t *barracks = alloc_test_unit(MAKEFOURCC('h','b','a','r'), -640.0f, 260.0f);
    barracks->s.player = 0;
    barracks->svflags |= SVF_MONSTER;
    barracks->data.UnitProfile = &barracks_profile;
    gi.LinkEntity(barracks);
    G_SelectEntity(clent->client, barracks);
    snprintf(bridge_num, sizeof(bridge_num), "%u", (unsigned)bridge->s.number);

    /* 1. Smart right-click on bridge sets a point rally at (0, -140), not a destructable rally on bridge. */
    cstring_t smart_cmd[] = { "smart", bridge_num, "0", "-140" };
    brt_reset_capture();
    gi.Write = brt_write;
    gi.unicast = brt_send;
    G_ClientCommand(clent, 4, smart_cmd);

    vec2_t pt = { 0 };
    edict_t *tgt = NULL;
    T_EQ(G_ResolveRallyTarget(barracks, &pt, &tgt), RALLY_TARGET_POINT);
    T_NULL(tgt);
    T_FEQ(pt.x, 0.0f, 0.01f);
    T_FEQ(pt.y, -140.0f, 0.01f);
    T_EQ(brt_count, 1);
    T_EQ(brt_event, TE_MOVE_CONFIRMATION);

    /* 2. Explicit Rally (Y) + click on bridge sets a point rally at (0, -280) and lifts the flag via EF_GROUND_CONFORM. */
    cstring_t rally_btn[] = { "button", "CmdRally" };
    cstring_t rally_cmd[] = { "select", bridge_num, "at", "0", "-280" };
    G_ClientCommand(clent, 2, rally_btn);
    brt_reset_capture();
    G_ClientCommand(clent, 5, rally_cmd);
    gi.Write = write;
    gi.unicast = send;

    T_EQ(G_ResolveRallyTarget(barracks, &pt, &tgt), RALLY_TARGET_POINT);
    T_NULL(tgt);
    T_FEQ(pt.x, 0.0f, 0.01f);
    T_FEQ(pt.y, -280.0f, 0.01f);
    T_EQ(brt_count, 1);
    T_EQ(brt_event, TE_MOVE_CONFIRMATION);
    T_NOT_NULL(clent->client->rally_indicator);
    T_ASSERT(clent->client->rally_indicator->s.flags & EF_GROUND_CONFORM);
    reset_entities();
}

/* Walkable doodads publish EF_GROUND_SURFACE | EF_NOT_SELECTABLE so bridges/ramps authored in
 * Doodads.slk also participate in ray picking and ground conformance; non-walkable doodads do not. */
TEST(wc3_bridge_targeting, walkable_doodad_and_spawned_item_ground_flags) {
    cstring_t const slk =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\n"
        "C;Y1;X2;K\"file\"\n"
        "C;Y1;X3;K\"walkable\"\n"
        "C;Y2;X1;K\"D00W\"\n"
        "C;Y2;X2;K\"Doodads\\Terrain\\Bridge.mdl\"\n"
        "C;Y2;X3;K1\n"
        "C;Y3;X1;K\"D00P\"\n"
        "C;Y3;X2;K\"Doodads\\Props\\Rock.mdl\"\n"
        "C;Y3;X3;K0\n"
        "E\n";
    static ItemData_t const item_row = {
        .id = MAKEFOURCC('r','d','e','1'),
        .file = "Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx",
        .scale = 1.0f,
    };

    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(slk);
    slkTestData_t *saved_rows = G_SetSLKRows("Doodads", rows);

    edict_t *floor = G_Spawn();
    floor->class_id = MAKEFOURCC('D','0','0','W');
    SP_CallSpawn(floor);
    T_ASSERT(floor->s.flags & EF_GROUND_SURFACE);
    T_ASSERT(floor->s.flags & EF_NOT_SELECTABLE);

    edict_t *rock = G_Spawn();
    rock->class_id = MAKEFOURCC('D','0','0','P');
    SP_CallSpawn(rock);
    T_ASSERT(!(rock->s.flags & EF_GROUND_SURFACE));

    edict_t *item = alloc_test_unit(item_row.id, 0.0f, 0.0f);
    item->data.ItemData = &item_row;
    SP_SpawnItem(item);
    T_ASSERT(item->s.flags & EF_GROUND_CONFORM);

    G_SetSLKRows("Doodads", saved_rows);
    free_slk_rows(rows);
    reset_entities();
}
#endif
