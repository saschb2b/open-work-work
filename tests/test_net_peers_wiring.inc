/* Included by test_net_peers.c: what each number of a record is for, where each stops to name something, every reason
 * for which this client's pointer is not told, the calls that bring the others' pointers onto a screen, and what of them
 * a replay shows. */
#include "../client/cl_replay.h"
#include "../client/ui_layout.h"

void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);

/* A section that is refused takes the rest of its frame along: the bytes behind it are no terrain mask any more, even
 * where they make a good one, as they do in the frame that carries no section. */
TEST(net_peers, nothing_behind_a_refused_section_is_read) {
    uint8_t const cells[] = { 1, 1, MAX_PEERS }; /* RLE: MAX_PEERS + 1 cells, cell 0 is set */
    terrainMaskChunk_t const chunk = { .width = MAX_PEERS + 1, .height = 1, .row_count = 1, .payload_bytes = sizeof(cells), .cell_size = 32 };

    npt_init();
    FOR_LOOP(i, 2) {
        npt_frame(i ? BZ_GAME_DATAGRAM_TERRAIN_MASK : BZ_GAME_DATAGRAM_PEERS | BZ_GAME_DATAGRAM_TERRAIN_MASK);
        MSG_Write(&npt.msg, &chunk, sizeof(chunk)), MSG_Write(&npt.msg, cells, sizeof(cells)); /* a header with a pointer too many */
        CL_ParseServerMessage(&npt.msg);
        T_EQ(npt.msg.readcount, npt.msg.cursize);
        T_EQ(cl.terrain_mask.cells != NULL, i == 1);
    }
    SAFE_DELETE(cl.terrain_mask.cells, MemFree);
}

/* A hand goes about a screen in one of the game's frames (PEER_GLIDE_MAX): that far a pointer glides, further it jumped. */
TEST(net_peers, a_pointer_glides_as_far_as_a_hand_goes) {
    FOR_LOOP(i, 2) {
        peerPointer_t pointer = { .id = 5, .alpha = 255, .model = 1 };
        npt_init();
        cl.models[1] = NPT_MODEL;
        npt_pointers(0, 1, &pointer), npt_drawn_x(500);
        pointer.x = i ? 1600 : 1400, npt_pointers(100, 1, &pointer);
        T_FEQ(npt_drawn_x(0), NPT_X(i ? 1600 : 0), 0.0001f);
    }
}

/* Two frames that waited for each other on the way arrive together. The second one's samples take a moment too. */
TEST(net_peers, two_samples_at_once_do_not_make_a_pointer_jump) {
    peerPointer_t pointer = { .id = 5, .alpha = 255, .model = 1 };
    float x;

    npt_init();
    cl.models[1] = NPT_MODEL;
    npt_pointers(0, 1, &pointer), npt_drawn_x(500);
    pointer.x = 400, npt_pointers(0, 1, &pointer);
    pointer.x = 800, npt_pointers(0, 1, &pointer);
    x = npt_drawn_x(25);
    T_ASSERT(x > NPT_X(0) && x < NPT_X(800));
    T_FEQ(npt_drawn_x(500), NPT_X(800), 0.0001f);
}

/* 0 names no picture, whatever the client has there, and an area without a size is none. */
TEST(net_peers, an_area_needs_a_picture_and_a_size) {
    peerPointer_t const pointers[] = { { .id = 1, .alpha = 255, .area_radius = 200 }, { .id = 2, .alpha = 255, .area = 3 } };

    npt_init();
    cl.pics[0] = cl.pics[3] = NPT_TEXTURE;
    npt_pointers(0, 2, pointers);
    test_client_realtime += 1000;
    CL_AddPeers();
    T_EQ(test_scene_decals, 0);
    cl.pics[0] = cl.pics[3] = NULL;
}

/* An area comes and goes with its pointer, and is weaker than the player's own, which has 180 (CL_RefreshCursorSplat). */
TEST(net_peers, an_area_is_as_strong_as_its_pointer) {
    peerPointer_t pointer = { .id = 1, .alpha = 255, .area = 3, .area_radius = 200 };
    uint8_t whole;

    npt_init();
    cl.pics[3] = NPT_TEXTURE;
    npt_pointers(0, 1, &pointer), test_client_realtime += 1000, CL_AddPeers();
    whole = test_scene_decal.color.a;
    T_ASSERT(whole > 0 && whole < 180);
    pointer.alpha = 51, npt_pointers(0, 1, &pointer), test_client_realtime += 1000, CL_AddPeers();
    T_FEQ(test_scene_decal.color.a, whole * 51 / 255.0f, 1);
    cl.pics[3] = NULL;
}

static float npt_slope(float x, float y) { return x / 2 + y; }

/* A structure to be placed stands on the ground, as still as the one under its player's own cursor, and throws no
 * shadow: it is not there yet. */
TEST(net_peers, a_structure_to_be_placed_stands_still_on_the_ground) {
    peerGhost_t const ghost = { .x = 128, .y = 64, .model = 1, .alpha = 128, .scale = 1 };
    uint32_t const still = RF_MDX_EMISSION_PAUSED | RF_MDX_ANIMATION_PAUSED | RF_NO_SHADOW;

    npt_init();
    cl.models[1] = NPT_MODEL, re.GetHeightAtPoint = npt_slope;
    npt_frame(BZ_GAME_DATAGRAM_PEERS);
    npt_section((peersHeader_t){ .ghosts = 1 }, NULL, &ghost, NULL);
    CL_ParseServerMessage(&npt.msg);
    CL_AddPeers();
    T_EQ(test_scene_entities, 1);
    T_FEQ(test_scene_entity.origin.z, 128, 0.001f);
    T_EQ(test_scene_entity.flags & still, still);
}

/* A frame's numbers are 16 bits wide and most tables shorter. The first one behind the last entry names nothing, and no
 * table is read there, which --asan would report. */
TEST(net_peers, a_number_behind_its_table_names_nothing) {
    peerPointer_t pointer = { .id = 1, .alpha = 255, .model = MAX_MODELS, .icon = MAX_IMAGES, .area = MAX_IMAGES, .area_radius = 100, .name = CS_MAX_NAMES + 1 };
    peerGhost_t const ghost = { .model = MAX_MODELS, .alpha = 255, .scale = 1 };
    peerMark_t const mark = { .entity = MAX_CLIENT_ENTITIES };
    renderEntity_t entity = { .number = MAX_CLIENT_ENTITIES };
    viewDef_t view = { .entities = &entity, .num_entities = 1 };

    npt_init();
    cl.fonts[1] = NPT_FONT;
    npt_frame(BZ_GAME_DATAGRAM_PEERS);
    npt_section((peersHeader_t){ .pointers = 1, .ghosts = 1, .marks = 1, .font = 1 }, &pointer, &ghost, &mark);
    CL_ParseServerMessage(&npt.msg);
    test_client_realtime += 1000;
    CL_AddPeers(), CL_MarkPeers(&view), CL_DrawPeers();
    T_EQ(test_scene_entities, 0); T_EQ(test_scene_decals, 0); T_EQ(view.num_marks, 0);
    T_EQ(test_cursor_draw_calls, 0); T_EQ(npt_drawn.images, 0); T_EQ(npt_drawn.texts, 0);
    cl.fonts[1] = NULL;

    /* A name there is, in a font that is none and in one the client could not load. */
    pointer.name = 1, snprintf(cl.configstrings[CS_GENERAL], ENT_NAME_SLOT_SIZE, "Jaina");
    FOR_LOOP(i, 2) {
        npt_frame(BZ_GAME_DATAGRAM_PEERS);
        npt_section((peersHeader_t){ .pointers = 1, .font = i ? 1 : MAX_FONTSTYLES }, &pointer, NULL, NULL);
        CL_ParseServerMessage(&npt.msg);
        test_client_realtime += 1000, CL_DrawPeers();
        T_EQ(npt_drawn.texts, 0);
    }
}

/* A new pointer fades in from nothing. A strength of 0 is not drawn at all: a model takes it for "no tint" and would
 * flash up whole (games/warcraft-3/renderer/r_peer_cursor.c). */
TEST(net_peers, a_pointer_that_has_not_faded_in_yet_is_not_drawn) {
    peerPointer_t const pointer = { .id = 1, .alpha = 255, .model = 1, .icon = 3, .name = 1 };

    npt_init();
    cl.models[1] = NPT_MODEL, cl.pics[3] = NPT_TEXTURE, cl.fonts[1] = NPT_FONT;
    snprintf(cl.configstrings[CS_GENERAL], ENT_NAME_SLOT_SIZE, "Jaina");
    npt_pointers(0, 1, &pointer);
    CL_DrawPeers(), CL_DrawPeersMinimap();
    T_EQ(test_cursor_draw_calls, 0); T_EQ(npt_drawn.images, 0); T_EQ(npt_drawn.texts, 0); T_EQ(npt_drawn.fills, 0);
    test_client_realtime += 1000;
    CL_DrawPeers(), CL_DrawPeersMinimap();
    T_EQ(test_cursor_draw_calls, 1); T_EQ(npt_drawn.images, 1); T_EQ(npt_drawn.texts, 1); T_EQ(npt_drawn.fills, 4);
    cl.pics[3] = NULL, cl.fonts[1] = NULL;
}

/* The hand's own animation goes on while the game is paused, when players show each other the plan. */
TEST(net_peers, a_hand_moves_on_in_a_paused_game) {
    peerPointer_t const pointer = { .id = 1, .alpha = 255, .model = 1 };

    npt_init();
    cl.models[1] = NPT_MODEL, cl.time = 700;
    npt_pointers(0, 1, &pointer);
    FOR_LOOP(i, 2) {
        npt_drawn_x(300);
        T_EQ(test_cursor_presented.time, test_client_realtime);
    }
}

static struct { rect_t at; color32_t color; } npt_strokes[4];

static void npt_stroke(rect_t const *rect, color32_t color) {
    if (npt_drawn.fills < 4) npt_strokes[npt_drawn.fills].at = *rect, npt_strokes[npt_drawn.fills].color = color;
    npt_drawn.fills++;
}

static bool npt_off_map(vec2_t const *world, vec2_t *screen) { (void)world, (void)screen; return false; }

/* The cross on the minimap is where the pointer is drawn over the world, on its way to a new sample too, and each of its
 * two strokes lies on a dark one that is a pixel wider all around. What lies off the map has none. */
TEST(net_peers, a_cross_goes_with_its_pointer) {
    peerPointer_t pointer = { .id = 1, .color = 7, .alpha = 255, .model = 1 };
    uiCanvas_t const *canvas;

    npt_init();
    cl.models[1] = NPT_MODEL, re.DrawFill = npt_stroke;
    npt_pointers(0, 1, &pointer), test_client_realtime += 1000;
    pointer.x = 600, npt_pointers(0, 1, &pointer), test_client_realtime += 50;
    CL_DrawPeersMinimap();
    canvas = CL_Canvas();
    T_EQ(npt_drawn.fills, 4);
    FOR_LOOP(i, 2) {
        rect_t const edge = npt_strokes[i].at, stroke = npt_strokes[i + 2].at;
        float const x = canvas->scene.w / canvas->window.width, y = canvas->scene.h / canvas->window.height; /* a pixel */
        float const middle = stroke.x + stroke.w / 2; /* npt_map's minimap is the world itself */
        T_ASSERT(middle > 0 && middle < 600);
        T_FEQ(NPT_X(middle), npt_drawn_x(0), 0.0001f);
        T_FEQ(stroke.x - edge.x, x, x / 10); T_FEQ(edge.w - stroke.w, 2 * x, x / 10);
        T_FEQ(stroke.y - edge.y, y, y / 10); T_FEQ(edge.h - stroke.h, 2 * y, y / 10);
        T_EQ(npt_strokes[i].color.r, 0); T_EQ(npt_strokes[i + 2].color.r, 70);
    }
    re.WorldToMinimap = npt_off_map, npt_drawn.fills = 0;
    CL_DrawPeersMinimap();
    T_EQ(npt_drawn.fills, 0);
}

/* What takes the pointer off the world. */
enum { NPT_HUD, NPT_FOCUS, NPT_CAMERA, NPT_CONSOLE, NPT_SKY, NPT_CINEMATIC, NPT_QUESTS, NPT_DIALOG, NPT_REASONS };

/* The dialog comes and goes as the game sends it. */
static void npt_dialog(bool open) {
    SZ_Init(&npt.msg, npt.data, sizeof(npt.data));
    MSG_WriteByte(&npt.msg, svc_window), MSG_WriteByte(&npt.msg, open ? UI_WINDOW_OPEN : UI_WINDOW_CLOSE), MSG_WriteLong(&npt.msg, 1);
    if (open) {
        MSG_WriteLong(&npt.msg, 1), MSG_WriteLong(&npt.msg, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE);
        MSG_WriteLong(&npt.msg, 0), MSG_WriteShort(&npt.msg, 0); /* no frames */
        MSG_WriteLong(&npt.msg, 1), MSG_WriteByte(&npt.msg, 0); /* and no text */
    }
    CL_ParseServerMessage(&npt.msg);
}

static void npt_take_off(uint32_t why, bool off) {
    static uint32_t quests; /* stands for the layer's frames, which nothing reads */
    switch (why) {
    case NPT_HUD: test_mouse_over_ui = off; break;
    case NPT_FOCUS: test_input_focused = !off; break;
    case NPT_CAMERA: test_mouse_captured = off; break;
    case NPT_CONSOLE: cls.key_dest = off ? key_console : key_game; break;
    case NPT_SKY: re.TraceLocation = off ? npt_sky : npt_ground; break;
    case NPT_CINEMATIC: cl.playerstate.client_ui_state = off ? CLIENT_UI_CINEMATIC : CLIENT_UI_GAME; break;
    case NPT_QUESTS: SCR_SetLayoutLayer(LAYER_QUESTDIALOG, off ? &quests : NULL); break;
    case NPT_DIALOG: npt_dialog(off); break;
    }
}

/* Each reason alone, and the next report tells it: a pointer that rests over the HUD is no pointer that rests. It is at
 * 0,0, the place a report without one carries too, so that the two differ in nothing else. */
TEST(net_peers, each_reason_to_be_off_the_world_is_told_at_once) {
    npt_init();
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
    FOR_LOOP(why, NPT_REASONS) {
        inputCmd_t cmd = npt_report(200);
        T_ASSERT(cmd.action == BZ_INPUT_POINTER && cmd.pointer.on);
        npt_take_off(why, true);
        cmd = npt_report(200);
        T_ASSERT(cmd.action == BZ_INPUT_POINTER && !cmd.pointer.on);
        npt_take_off(why, false);
    }
}

/* What the last game asked for is no question once the client is out of it. */
TEST(net_peers, a_client_outside_a_game_reports_nothing) {
    npt_init();
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
    T_EQ(npt_report(200).action, BZ_INPUT_POINTER);
    cls.state = ca_connected, mouse.origin.x = 50;
    T_EQ(npt_report(200).action, UINT8_MAX);
    cls.state = ca_active;
    T_EQ(npt_report(0).action, BZ_INPUT_POINTER);
}

/* What a screen drew, in order: p another player's pointer, m the HUD's minimap, x a stroke of a cross on it, c the
 * player's own cursor. */
static char npt_order[16];

static bool npt_order_cursor(drawCursor_t const *cursor) { strlcat(npt_order, cursor->peer ? "p" : "c", sizeof(npt_order)); return true; }
static void npt_order_fill(rect_t const *rect, color32_t color) { (void)rect, (void)color; strlcat(npt_order, "x", sizeof(npt_order)); }
static void npt_order_map(rect_t const *screen, cstring_t map, texture_t const *terrain) {
    (void)screen, (void)map, (void)terrain;
    strlcat(npt_order, "m", sizeof(npt_order));
}

/* Every screen draws the pointers over the world and under the HUD, and the HUD's minimap its crosses. The picture of a
 * map, which is no map of this game, has none. */
TEST(net_peers, a_screen_draws_the_pointers_and_the_minimaps_crosses) {
    peerPointer_t const pointer = { .id = 1, .alpha = 255, .model = 1 };
    uiFrame_t const empty = { 0 };

    npt_init(), test_client_stubs_clear_cvars();
    test_client_stubs_set_cvar("r_cursor", "1"), test_client_stubs_set_cvar("scr_showfps", "0");
    re.BeginFrame = re.EndFrame = npt_no_frame, re.DrawMinimap = npt_order_map;
    re.DrawCursor = npt_order_cursor, re.DrawFill = npt_order_fill;
    cl.models[1] = NPT_MODEL, scr_initialized = true;
    npt_pointers(0, 1, &pointer), test_client_realtime += 1000;
    FOR_LOOP(i, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(i);
    FOR_LOOP(i, 2) {
        uiFrame_t frame = { .number = 1, .flags.type = FT_MINIMAP, .size = { .width = 0.15f, .height = 0.15f } };
        frame.flagsvalue |= i ? UIFLAG_MINIMAP_PREVIEW : 0;
        SZ_Init(&npt.msg, npt.data, sizeof(npt.data));
        MSG_WriteByte(&npt.msg, svc_layout), MSG_WriteByte(&npt.msg, LAYER_CONSOLE);
        MSG_WriteDeltaUIFrame(&npt.msg, &empty, &frame, true), MSG_WriteByte(&npt.msg, 0);
        MSG_WriteLong(&npt.msg, 0), MSG_WriteShort(&npt.msg, 0);
        CL_ParseServerMessage(&npt.msg);
        *npt_order = '\0', SCR_UpdateScreen(16);
        T_STREQ(npt_order, i ? "pmc" : "pmxxxxc");
    }
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
    SAFE_DELETE(cl.layout[LAYER_CONSOLE], MemFree);
    scr_initialized = false, test_client_stubs_clear_cvars();
}

/* A replay has all that its own player was shown. Who watches it sees what the own boxes are on for, as in a game, where
 * the server has left out the rest and the client shows what it is sent. The three pointers: one that only points, one
 * that aims a spell and one with a structure in hand, which stands for it. */
TEST(net_peers, a_replay_keeps_to_the_boxes_of_who_watches_it) {
    static cstring_t const boxes[] = { "cl_ally_cursors", "cl_ally_orders", "cl_ally_selections" };
    peerPointer_t const pointers[] = { { .id = 1, .alpha = 255, .model = 1 }, { .id = 3, .alpha = 255 },
                                       { .id = 2, .alpha = 255, .model = 1, .icon = 3, .area = 3, .area_radius = 200 } };
    peerGhost_t const ghost = { .model = 1, .alpha = 140, .scale = 1 };
    peerMark_t const mark = { .entity = 9 };
    renderEntity_t entity = { .number = 9 };

    npt_init(), test_client_stubs_clear_cvars();
    cl.models[1] = NPT_MODEL, cl.pics[3] = NPT_TEXTURE;
    FOR_LOOP(replay, 2) FOR_LOOP(on, 1 << 3) {
        viewDef_t view = { .entities = &entity, .num_entities = 1 };
        uint32_t const cursors = !replay || on & 1, orders = !replay || on & 2, selections = !replay || on & 4;
        FOR_LOOP(i, 3) test_client_stubs_set_cvar(boxes[i], on & 1 << i ? "1" : "0");
        cl_replay.active = replay;
        npt_frame(BZ_GAME_DATAGRAM_PEERS);
        npt_section((peersHeader_t){ .pointers = 3, .ghosts = 1, .marks = 1 }, pointers, &ghost, &mark);
        CL_ParseServerMessage(&npt.msg);
        test_client_realtime += 1000;
        test_cursor_draw_calls = test_scene_decals = test_scene_entities = npt_drawn.images = npt_drawn.fills = 0;
        CL_DrawPeers(), CL_DrawPeersMinimap(), CL_AddPeers(), CL_MarkPeers(&view);
        T_EQ(test_cursor_draw_calls, cursors ? 2 : orders);
        T_EQ(npt_drawn.fills, 4 * (cursors ? 3 : 2 * orders)); /* the strokes of a cross for each pointer on the minimap */
        T_EQ(npt_drawn.images, orders); T_EQ(test_scene_decals, orders); T_EQ(test_scene_entities, orders);
        T_EQ(view.num_marks, selections);
    }
    cl_replay.active = false, cl.pics[3] = NULL;
    test_client_stubs_clear_cvars();
}
