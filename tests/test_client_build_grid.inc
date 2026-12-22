/* A two-column cursor straddles the east edge of a rectangular footprint. The occupied
 * column misses the object's smaller collision circle. Touching the east edge is legal. */
void CM_SetupTestWorldBounds(box2_t const *bounds);

TEST(client_cursor, footprint_marks_only_overlapping_cells) {
    entityState_t cursor = { .pathing_width = 2, .pathing_height = 2,
        .pathing_preview = EntityPathingPreviewPack(0, CM_PATHING_UNWALKABLE, 0) };
    entityState_t *old_cursor = cl.cursorEntity, old = cl.ents[1].current;
    uint32_t count = cl.num_active, first = cl.active_entities[0];
    int saved = view_state.num_splat_rects;
    CM_SetupTestWorldBounds(&(box2_t){ .min = {-256, -256}, .max = {256, 256} });
    CM_SetupPathMap(16, 16, NULL);
    cl.cursorEntity = &cursor;
    cl.num_active = 1;
    cl.active_entities[0] = 1;
    cl.ents[1].current = (entityState_t){ .number = 1, .pathing_width = 8, .pathing_height = 4, .collision = 48 };
    FOR_LOOP(i, 3) {
        view_state.num_splat_rects = 0;
        if (i == 1) cursor.pathing_preview = EntityPathingPreviewPack(1, CM_PATHING_UNWALKABLE, 0);
        if (i == 2) {
            cursor.pathing_preview = EntityPathingPreviewPack(0, CM_PATHING_UNWALKABLE, 0);
            cl.ents[1].current.flags |= EF_NOT_SELECTABLE;
        }
        CL_AddBuildingPlacementGrid(&(vec3_t){128, 32, 0}, NULL);
        T_EQ(view_state.num_splat_rects, 4);
        FOR_LOOP(j, 4) {
            color32_t c = view_state.splat_rects[j].color;
            bool blocked = !i && j < 2;
            T_EQ(c.r, blocked ? 255 : 0);
            T_EQ(c.g, blocked ? 0 : 255);
        }
    }
    cl.ents[1].current = old;
    cl.active_entities[0] = first;
    cl.num_active = count;
    cl.cursorEntity = old_cursor;
    view_state.num_splat_rects = saved;
    CM_SetupPathMap(0, 0, NULL);
    CM_SetupTestWorldBounds(NULL);
}

static uint32_t cl_place_hit; /* the entity CL_PlaceTraceEntity finds under the pointer, 0 for none */
static bool CL_PlaceTraceEntity(viewDef_t const *view, float x, float y, uint32_t *number) {
    (void)view; (void)x; (void)y;
    *number = cl_place_hit;
    return cl_place_hit != 0;
}
/* The ground under screen point (x, y) is (x, y). */
static bool CL_PlaceTraceLocation(viewDef_t const *view, float x, float y, vec3_t *point) {
    (void)view;
    *point = (vec3_t){ x, y, 0 };
    return true;
}

typedef struct {
    refExport_t re;
    entityState_t *cursor, first, second;
    player_t ps;
    uint32_t num_active, active[2], hover, rects, entities;
    vec2_t mouse, world_pointer;
    int state, dest;
    bool waits;
} clPlaceSaved_t;

/* A game in play over open ground, with two entities in view and `cursor` held. */
static clPlaceSaved_t CL_PlaceSetup(entityState_t *cursor) {
    clPlaceSaved_t const saved = {
        re, cl.cursorEntity, cl.ents[1].current, cl.ents[2].current, cl.playerstate, cl.num_active,
        { cl.active_entities[0], cl.active_entities[1] }, cl.hover_entity, view_state.num_splat_rects,
        view_state.num_entities, mouse.origin, cl.pointer.world, cls.state, cls.key_dest, cl.pointer.waits,
    };
    CM_SetupTestWorldBounds(&(box2_t){ .min = { -256, -256 }, .max = { 256, 256 } });
    CM_SetupPathMap(16, 16, NULL);
    re.TraceEntity = CL_PlaceTraceEntity; re.TraceLocation = CL_PlaceTraceLocation;
    cls.state = ca_active; cls.key_dest = key_game; cl.playerstate.client_ui_state = CLIENT_UI_GAME;
    cl.cursorEntity = cursor; cl.pointer.waits = false;
    cl.num_active = 2; cl.active_entities[0] = 1; cl.active_entities[1] = 2;
    cl.ents[1].current = cl.ents[2].current = (entityState_t){ 0 };
    view_state.num_splat_rects = view_state.num_entities = 0;
    cl_place_hit = 0;
    return saved;
}
static void CL_PlaceRestore(clPlaceSaved_t const *saved) {
    re = saved->re; cl.cursorEntity = saved->cursor;
    cl.ents[1].current = saved->first; cl.ents[2].current = saved->second; cl.playerstate = saved->ps;
    cl.num_active = saved->num_active; cl.active_entities[0] = saved->active[0]; cl.active_entities[1] = saved->active[1];
    cl.hover_entity = saved->hover; view_state.num_splat_rects = saved->rects; view_state.num_entities = saved->entities;
    mouse.origin = saved->mouse; cl.pointer.world = saved->world_pointer;
    cls.state = saved->state; cls.key_dest = saved->dest; cl.pointer.waits = saved->waits;
    CM_SetupPathMap(0, 0, NULL);
    CM_SetupTestWorldBounds(NULL);
}
static uint32_t CL_PlaceRedSquares(void) {
    uint32_t red = 0;
    FOR_LOOP(i, view_state.num_splat_rects) red += view_state.splat_rects[i].color.r != 0;
    return red;
}

/* 1.29.2 keeps the squares over the builder's own units green, for they step aside, and reddens those over another
 * player's (issue #2769, tools/parity/probes/input-place.txt). */
TEST(client_cursor, own_units_leave_the_squares_green) {
    entityState_t cursor = { .model = 1, .player = 3, .pathing_width = 4, .pathing_height = 4,
        .pathing_preview = EntityPathingPreviewPack(0, CM_PATHING_UNWALKABLE, 0) };
    clPlaceSaved_t const saved = CL_PlaceSetup(&cursor);
    cl.ents[1].current = (entityState_t){ .number = 1, .player = 3, .collision = 31, .flags = EF_UNIT };
    CL_AddBuildingPlacementGrid(&(vec3_t){ 0, 0, 0 }, NULL);
    T_EQ(view_state.num_splat_rects, 16);
    T_EQ(CL_PlaceRedSquares(), 0);
    cl.ents[1].current.player = 4;
    view_state.num_splat_rects = 0;
    CL_AddBuildingPlacementGrid(&(vec3_t){ 0, 0, 0 }, NULL);
    T_EQ(CL_PlaceRedSquares(), 4);
    CL_PlaceRestore(&saved);
}

/* A structure built on another one (no pathing predicates: the Haunted Gold Mine) stands on the mine the pointer is
 * over with every square green, as in 1.29.2, else on the ground there with every square red. */
TEST(client_cursor, a_structure_built_on_a_mine_goes_on_the_mine_under_the_pointer) {
    entityState_t cursor = { .model = 1, .pathing_width = 4, .pathing_height = 4,
        .pathing_preview = EntityPathingPreviewPack(9, 0, 0) };
    clPlaceSaved_t const saved = CL_PlaceSetup(&cursor);
    vec3_t point;
    cl.ents[1].current = (entityState_t){ .number = 1, .origin = { 64, -64, 0 }, .flags = EF_BUILDING | EF_RESOURCE_SOURCE };
    cl.ents[2].current = (entityState_t){ .number = 2, .origin = { -128, 0, 0 }, .flags = EF_BUILDING };
    mouse.origin = (vec2_t){ 130, 70 }; /* on the mine's top, whose ground point is well behind it */

    cl_place_hit = 1;
    CL_AddBuilding();
    T_EQ(view_state.num_entities, 1);
    T_FEQ(view_state.entities[0].origin.x, 64, 0.01f); T_FEQ(view_state.entities[0].origin.y, -64, 0.01f);
    T_EQ(view_state.num_splat_rects, 16);
    T_EQ(CL_PlaceRedSquares(), 0);
    T_ASSERT(CL_PlacementPoint(130, 70, &point)); /* and a click there builds on it */
    T_FEQ(point.x, 64, 0.01f); T_FEQ(point.y, -64, 0.01f);
    /* 1.29.2 holds the ghost still, without the mine's flying spirits. */
    T_ASSERT(view_state.entities[0].flags & RF_MDX_EMISSION_PAUSED);
    T_ASSERT(view_state.entities[0].flags & RF_MDX_ANIMATION_PAUSED);

    FOR_LOOP(i, 2) { /* over nothing, then over a Town Hall */
        cl_place_hit = i ? 2 : 0;
        view_state.num_entities = view_state.num_splat_rects = 0;
        CL_AddBuilding();
        T_FEQ(view_state.entities[0].origin.x, 128, 0.01f); T_FEQ(view_state.entities[0].origin.y, 64, 0.01f);
        T_EQ(CL_PlaceRedSquares(), 16);
        T_ASSERT(CL_PlacementPoint(130, 70, &point));
        T_FEQ(point.x, 130, 0.01f);
    }
    CL_PlaceRestore(&saved);
}

/* 1.29.2: a structure taken with a click on its button waits where the pointer left the world. Once the pointer has been
 * back there, the HUD shows the pointer and no structure. */
TEST(client_cursor, a_structure_taken_from_the_hud_waits_in_the_world) {
    entityState_t cursor = { .model = 1, .pathing_width = 4, .pathing_height = 4,
        .pathing_preview = EntityPathingPreviewPack(0, CM_PATHING_UNWALKABLE, 0) };
    clPlaceSaved_t const saved = CL_PlaceSetup(&cursor);
    vec2_t at = { 0 };
    mouse.origin = (vec2_t){ 200, 200 }; cl.pointer.world = (vec2_t){ 64, 64 };
    cl.pointer.waits = true;
    T_ASSERT(CL_PlacementPointer(&at));
    T_FEQ(at.x, 64, 0.01f);
    CL_AddBuilding();
    T_FEQ(view_state.entities[0].origin.x, 64, 0.01f);
    cl.pointer.waits = false;
    T_ASSERT(CL_PlacementPointer(&at));
    T_FEQ(at.x, 200, 0.01f);
    cl.cursorEntity = NULL;
    T_ASSERT(!CL_PlacementPointer(&at)); /* nothing held: the pointer draws itself */
    CL_PlaceRestore(&saved);
}

void CL_ParseLayout(sizeBuf_t *msg);
static bool CL_PlaceTraceMinimap(float x, float y, vec2_t *point) { (void)x; (void)y; *point = (vec2_t){ 300, 400 }; return true; }

/* A click on the minimap with a structure in hand moves the view, and the pointer is a pointer there (1.29.2:
 * docs/games/warcraft-3/minimap-clicks.md). The others were shown the structure at the place the minimap stands for. */
TEST(client_cursor, a_held_structure_is_not_reported_from_the_minimap) {
    entityState_t cursor = { .model = 1 };
    clPlaceSaved_t const saved = CL_PlaceSetup(&cursor);
    sizeBuf_t const message = cls.netchan.message;
    uiFrame_t const empty = { 0 }, console = { .number = 1, .flags.type = FT_TEXTURE, .size = { UI_BASE_WIDTH, UI_BASE_HEIGHT } };
    uint8_t packet[256];
    sizeBuf_t msg;

    SZ_Init(&msg, packet, sizeof(packet));
    MSG_WriteByte(&msg, LAYER_CONSOLE), MSG_WriteDeltaUIFrame(&msg, &empty, &console, true), MSG_WriteByte(&msg, 0);
    MSG_WriteLong(&msg, 0), MSG_WriteShort(&msg, 0);
    CL_ParseLayout(&msg);
    re.TraceMinimap = CL_PlaceTraceMinimap, cl.playerstate.uiflags = 0;
    /* The canvas outlives a test: on the 16:9 one of wc3_multiboard_layout.* the console no longer lay under the pointer. */
    re.GetWindowSize = v_test_window, re.SetUIScene = NULL;
    CL_CanvasInit();
    mouse.origin = (vec2_t){ 10, 20 }, cl.pointer.world = (vec2_t){ 64, 32 };
    FOR_LOOP(i, 3) {
        inputCmd_t cmd = { 0 };
        cl.cursorEntity = i ? &cursor : NULL, cl.pointer.waits = i == 2;
        cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = 0;
        CL_ReportPointer(); /* nobody watches: the last report is forgotten */
        cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
        SZ_Init(&cls.netchan.message, packet, sizeof(packet));
        CL_ReportPointer();
        T_EQ(MSG_ReadByte(&cls.netchan.message), clc_input);
        T_ASSERT(MSG_ReadInput(&cls.netchan.message, &cmd));
        T_EQ(cmd.pointer.on, i != 1);
        if (!i) T_EQ(cmd.pointer.x, 300); /* an empty hand points at the map */
        if (i == 2) T_EQ(cmd.pointer.x, 64); /* taken from its button, it still waits in the world */
    }
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
    SAFE_DELETE(cl.layout[LAYER_CONSOLE], MemFree); /* a later test that puts the layers back would cover the world with it */
    cls.netchan.message = message;
    CL_PlaceRestore(&saved);
}
