/* test_net_peers.c — what the other players of a game show of their screens (client/cl_peers.c, common/peers.h): the
 * BZ_GAME_DATAGRAM_PEERS section of a server frame, each pointer's way between two samples, what is drawn for it, and
 * the reports of this client's own pointer. The game's half, who shows what to whom, is tested in
 * games/warcraft-3/game/tests/t_ally_plans.c. */
#include <unistd.h>
#include "test.h"
#include "../client/cl_peers.h"
#include "../client/ui_layout.h"
#include "../common/game_datagram.h"
#include "../common/peers.h"

#define NPT_WORLD 4000.0f // world units from the middle of the test's picture to its edge
#define NPT_X(world) (((world) / NPT_WORLD * 0.5f + 0.5f) * SCR_UICanvasWidth()) // UI units a world X is drawn at

void test_client_stubs_init(void);
void test_client_stubs_set_window_size(uint32_t width, uint32_t height);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
void test_client_stubs_clear_cvars(void);
void SCR_DrawScreenField(uint32_t msec);
extern uint32_t test_client_realtime, test_cursor_draw_calls, test_scene_entities, test_scene_decals;
extern drawCursor_t test_cursor_presented;
extern renderEntity_t test_scene_entity;
extern renderDecal_t test_scene_decal;
extern bool test_mouse_captured, test_mouse_over_ui, test_input_focused;

static struct {
    uint8_t data[4096];
    sizeBuf_t msg;
} npt;

static struct {
    uint32_t images, texts, fills;
    drawText_t text;
    rect_t image;
    color32_t image_color, fill_color;
    char name[32];
} npt_drawn;

static float npt_height(float x, float y) { (void)x, (void)y; return 0; }
static color32_t npt_team(uint32_t team) { return (color32_t){ (uint8_t)(team * 10), 100, 200, 255 }; }
static bool npt_map(vec2_t const *world, vec2_t *screen) { *screen = *world; return true; }
static bool npt_no_map(float x, float y, vec2_t *world) { (void)x, (void)y, (void)world; return false; }
static bool npt_over_map(float x, float y, vec2_t *world) { *world = (vec2_t){ x * 10, y * 10 }; return true; }
static void npt_fill(rect_t const *rect, color32_t color) { (void)rect; npt_drawn.fill_color = color; npt_drawn.fills++; }

/* The ground lies one world unit under each pixel. */
static bool npt_ground(viewDef_t const *view, float x, float y, vec3_t *point) {
    (void)view;
    *point = (vec3_t){ x, y, 0 };
    return true;
}

static bool npt_sky(viewDef_t const *view, float x, float y, vec3_t *point) {
    (void)view, (void)x, (void)y, (void)point;
    return false;
}

static void npt_image(texture_t const *texture, rect_t const *screen, rect_t const *uv, color32_t color) {
    (void)texture, (void)uv;
    npt_drawn.image = *screen, npt_drawn.image_color = color;
    npt_drawn.images++;
}

static void npt_text(drawText_t const *text) {
    npt_drawn.text = *text;
    snprintf(npt_drawn.name, sizeof(npt_drawn.name), "%s", text->text);
    npt_drawn.texts++;
}

/* A client in the game whose picture shows NPT_WORLD units to each side of 0,0. */
static void npt_init(void) {
    test_client_stubs_init();
    memset(&npt_drawn, 0, sizeof(npt_drawn));
    re.GetHeightAtPoint = npt_height, re.TeamColor = npt_team, re.WorldToMinimap = npt_map, re.TraceMinimap = npt_no_map;
    re.TraceLocation = npt_ground, re.DrawFill = npt_fill, re.DrawImage = npt_image, re.DrawText = npt_text;
    cls.state = ca_active, cls.key_dest = key_game, cl.playerstate.client_ui_state = CLIENT_UI_GAME;
    cl.viewDef.viewport = cl.viewDef.scissor = (rect_t){ 0, 0, 1, 1 };
    cl.viewDef.viewProjectionMatrix.v[0] = cl.viewDef.viewProjectionMatrix.v[5] = 1 / NPT_WORLD;
    cl.viewDef.viewProjectionMatrix.v[15] = 1;
    test_client_realtime = 5000;
    CL_ReportPointer(); /* nobody asks: the report of the test before is forgotten */
}

/* The frame's section with these records, from a game that counts them itself. */
static void npt_section(peersHeader_t count, peerPointer_t const *pointers, peerGhost_t const *ghosts, peerMark_t const *marks) {
    MSG_Write(&npt.msg, &count, sizeof(count));
    MSG_Write(&npt.msg, pointers, count.pointers * sizeof(*pointers));
    MSG_Write(&npt.msg, ghosts, count.ghosts * sizeof(*ghosts));
    MSG_Write(&npt.msg, marks, count.marks * sizeof(*marks));
}

static void npt_frame(uint32_t flags) {
    static int32_t number;
    SZ_Init(&npt.msg, npt.data, sizeof(npt.data));
    MSG_WriteByte(&npt.msg, svc_frame);
    MSG_WriteLong(&npt.msg, ++number), MSG_WriteLong(&npt.msg, number * 100), MSG_WriteLong(&npt.msg, -1);
    MSG_WriteShort(&npt.msg, (int)flags);
}

/* A server frame `msec` after the last with these pointers and nothing else. */
static void npt_pointers(uint32_t msec, uint8_t count, peerPointer_t const *pointers) {
    test_client_realtime += msec;
    npt_frame(BZ_GAME_DATAGRAM_PEERS);
    npt_section((peersHeader_t){ .pointers = count, .font = 1 }, pointers, NULL, NULL);
    CL_ParseServerMessage(&npt.msg);
}

/* Where the last pointer is drawn `msec` later, in UI units from the left. */
static float npt_drawn_x(uint32_t msec) {
    test_client_realtime += msec;
    CL_DrawPeers();
    return test_cursor_presented.origin.x;
}

/* Handles of the renderer's, which the client only passes on. */
static uint64_t npt_handles[3];
#define NPT_MODEL ((model_t *)&npt_handles[0])
#define NPT_TEXTURE ((texture_t *)&npt_handles[1])
#define NPT_FONT ((font_t *)&npt_handles[2])

/* The records follow the header in order and leave the terrain mask behind them where it starts; the next frame's
 * snapshot replaces this one whole, and a frame without the section leaves nothing. */
TEST(net_peers, a_frame_carries_the_whole_snapshot) {
    uint8_t mask[] = { 1, 1, 7 }; /* RLE: 8 cells, cell 0 is set */
    terrainMaskChunk_t const chunk = { .width = 8, .height = 1, .row_count = 1, .payload_bytes = sizeof(mask), .cell_size = 32 };
    peerPointer_t const pointers[] = { { .id = 1, .color = 3, .alpha = 255, .model = 1, .x = -40, .y = 60 },
                                       { .id = 2, .color = 4, .alpha = 255, .model = 1, .x = 400 } };
    peerGhost_t const ghost = { .x = 128, .y = -64, .model = 1, .color = 3, .alpha = 140, .scale = 1.5f, .angle = 2, .frame = 77 };
    peerMark_t const marks[] = { { .entity = 12, .color = 3 }, { .entity = 9, .color = 4 } };
    renderEntity_t entities[] = { { .number = 9 }, { .number = 10 }, { .number = 12 } };
    viewDef_t view = { .entities = entities, .num_entities = 3 };

    npt_init();
    cl.models[1] = NPT_MODEL;
    npt_frame(BZ_GAME_DATAGRAM_PEERS | BZ_GAME_DATAGRAM_TERRAIN_MASK);
    npt_section((peersHeader_t){ .pointers = 2, .ghosts = 1, .marks = 2 }, pointers, &ghost, marks);
    MSG_Write(&npt.msg, &chunk, sizeof(chunk)), MSG_Write(&npt.msg, mask, sizeof(mask));
    CL_ParseServerMessage(&npt.msg);
    T_EQ(npt.msg.readcount, npt.msg.cursize);
    T_ASSERT(cl.terrain_mask.cells && cl.terrain_mask.cells[0] && !cl.terrain_mask.cells[1]);

    T_FEQ(npt_drawn_x(1000), NPT_X(400), 0.0001f);
    T_EQ(test_cursor_draw_calls, 2);
    CL_AddPeers();
    T_EQ(test_scene_entities, 1);
    T_ASSERT(test_scene_entity.model == NPT_MODEL);
    T_FEQ(test_scene_entity.origin.x, 128, 0.001f); T_FEQ(test_scene_entity.origin.y, -64, 0.001f);
    T_FEQ(test_scene_entity.scale, 1.5f, 0.001f); T_FEQ(test_scene_entity.angle, 2, 0.001f);
    T_EQ(test_scene_entity.frame, 77); T_EQ(test_scene_entity.oldframe, 77); T_EQ(test_scene_entity.team, 3);
    T_ASSERT(test_scene_entity.tint_valid && test_scene_entity.tint.a == 140 && test_scene_entity.tint.r == 143);
    T_ASSERT(!test_scene_entity.number && (test_scene_entity.flags & RF_NOT_SELECTABLE));
    CL_MarkPeers(&view);
    T_EQ(view.num_marks, 2);
    T_EQ(view.marks[0].entity, 2); T_EQ(view.marks[0].color.r, 30);
    T_EQ(view.marks[1].entity, 0); T_EQ(view.marks[1].color.r, 40);

    npt_frame(0);
    CL_ParseServerMessage(&npt.msg);
    test_cursor_draw_calls = test_scene_entities = 0;
    CL_DrawPeers(), CL_AddPeers(), CL_MarkPeers(&view);
    T_EQ(test_cursor_draw_calls, 0); T_EQ(test_scene_entities, 0); T_EQ(view.num_marks, 0);
    SAFE_DELETE(cl.terrain_mask.cells, MemFree);
}

/* A message cut off anywhere, or one that claims more records than a game may send, is refused where it starts, and
 * keeps what the client last had. */
TEST(net_peers, a_section_that_is_not_whole_is_refused) {
    peerPointer_t const pointer = { .id = 1, .alpha = 255, .model = 1 };
    peerGhost_t const ghost = { .model = 1, .alpha = 255 };
    peerMark_t const mark = { .entity = 1 };
    peersHeader_t const over[] = { { .pointers = MAX_PEERS + 1 }, { .ghosts = MAX_PEER_GHOSTS + 1 }, { .marks = MAX_PEER_MARKS + 1 } };
    uint32_t size;

    npt_init();
    cl.models[1] = NPT_MODEL;
    npt_pointers(0, 1, &pointer);
    SZ_Init(&npt.msg, npt.data, sizeof(npt.data));
    npt_section((peersHeader_t){ .pointers = 1, .ghosts = 1, .marks = 1 }, &pointer, &ghost, &mark);
    size = npt.msg.cursize;
    FOR_LOOP(n, size) {
        npt.msg.cursize = n;
        T_ASSERT(!CL_ParsePeers(&npt.msg) && npt.msg.readcount == 0);
    }
    npt.msg.cursize = size;
    T_ASSERT(CL_ParsePeers(&npt.msg) && npt.msg.readcount == size);
    memset(npt.data, 0, sizeof(npt.data));
    FOR_LOOP(i, 3) {
        SZ_Init(&npt.msg, npt.data, sizeof(npt.data));
        MSG_Write(&npt.msg, over + i, sizeof(*over));
        npt.msg.cursize = sizeof(npt.data); /* there is room for them */
        T_ASSERT(!CL_ParsePeers(&npt.msg) && npt.msg.readcount == 0);
    }
    CL_AddPeers();
    T_EQ(test_scene_entities, 1);

    /* In a frame the rest of the message, which can no longer be told apart, goes with it. */
    npt_frame(BZ_GAME_DATAGRAM_PEERS | BZ_GAME_DATAGRAM_TERRAIN_MASK);
    MSG_Write(&npt.msg, over, sizeof(*over));
    CL_ParseServerMessage(&npt.msg);
    T_EQ(npt.msg.readcount, npt.msg.cursize);
}

/* The game samples ten times a second; the pointer moves on from where it is drawn to each sample in 150 ms, and waits
 * there. */
TEST(net_peers, a_pointer_glides_from_sample_to_sample) {
    peerPointer_t pointer = { .id = 5, .alpha = 255, .model = 1 };

    npt_init();
    cl.models[1] = NPT_MODEL;
    npt_pointers(0, 1, &pointer);
    T_FEQ(npt_drawn_x(50), NPT_X(0), 0.0001f);
    T_ASSERT(test_cursor_presented.tint.a > 0 && test_cursor_presented.tint.a < 255); /* a new one fades in */
    pointer.x = 1000;
    npt_pointers(50, 1, &pointer);
    T_FEQ(npt_drawn_x(0), NPT_X(0), 0.0001f);
    T_FEQ(npt_drawn_x(75), NPT_X(500), 0.0001f);
    T_FEQ(npt_drawn_x(75), NPT_X(1000), 0.0001f);
    T_EQ(test_cursor_presented.tint.a, 255);
    T_FEQ(npt_drawn_x(500), NPT_X(1000), 0.0001f); /* no further than it was seen */

    /* A sample that comes while it is under way: on from there, not from the sample before. */
    pointer.x = 2000, npt_pointers(100, 1, &pointer); /* a long gap before it does not slow it down */
    npt_drawn_x(0);
    pointer.x = 1000, npt_pointers(75, 1, &pointer);
    T_FEQ(npt_drawn_x(0), NPT_X(1500), 0.0001f);
    T_FEQ(npt_drawn_x(150), NPT_X(1000), 0.0001f);
}

/* A network brings the frames unevenly, up to a few tens of milliseconds early or late. A pointer that moves evenly on its
 * player's screen moves on evenly here: it does not wait at a sample for a late frame and then hurry to the next one. */
TEST(net_peers, a_pointer_keeps_its_pace_when_frames_come_unevenly) {
    static uint8_t const gaps[] = { 100, 130, 70, 100, 140, 60, 120, 80, 100, 100 }; /* ms from each frame to the next */
    peerPointer_t pointer = { .id = 5, .alpha = 255, .model = 1 };
    float const pace = NPT_X(10) - NPT_X(0); /* its own, in 10 ms: 100 world units in a frame of the game */
    float slowest = pace, fastest = pace, last = 0;

    npt_init();
    cl.models[1] = NPT_MODEL;
    npt_pointers(0, 1, &pointer);
    FOR_LOOP(i, sizeof(gaps)) {
        pointer.x += 100, npt_pointers(0, 1, &pointer);
        FOR_LOOP(step, gaps[i] / 10u) {
            float const x = npt_drawn_x(10);
            if (i) slowest = MIN(slowest, x - last), fastest = MAX(fastest, x - last);
            last = x;
        }
    }
    T_ASSERT(slowest > pace * 0.5f);
    T_ASSERT(fastest < pace * 1.5f);
}

/* One that went further than a hand moves in a frame, to the minimap or with the camera, is there at once. Each keeps
 * its own way, whatever its place in the list. */
TEST(net_peers, a_pointer_that_jumped_does_not_sweep_the_map) {
    peerPointer_t pointers[] = { { .id = 5, .alpha = 255, .model = 1, .x = -1000 }, { .id = 6, .alpha = 255, .model = 1 } };

    npt_init();
    cl.models[1] = NPT_MODEL;
    npt_pointers(0, 2, pointers);
    npt_drawn_x(500);
    pointers[0] = (peerPointer_t){ .id = 6, .alpha = 255, .model = 1, .x = 1000 }; /* now first, and glides */
    pointers[1] = (peerPointer_t){ .id = 5, .alpha = 255, .model = 1, .x = 2000 }; /* 3000 units away */
    npt_pointers(100, 2, pointers);
    T_FEQ(npt_drawn_x(0), NPT_X(2000), 0.0001f);
    npt_pointers(0, 1, pointers);
    T_FEQ(npt_drawn_x(0), NPT_X(0), 0.0001f);
}

/* The hand, the command it is about to give and the name, all as strong as the pointer; the name white on a dark edge,
 * as a brown or a dark blue one was hard to read on grass. What the pointer has none of is left out, and a pointer that
 * is not in the picture draws nothing. */
TEST(net_peers, a_pointer_draws_its_hand_its_command_and_its_name) {
    peerPointer_t pointer = { .id = 1, .color = 7, .alpha = 200, .interaction = 2, .model = 1, .icon = 3, .name = ENT_NAMES_PER_CS + 2 };

    npt_init();
    cl.models[1] = NPT_MODEL, cl.pics[3] = NPT_TEXTURE, cl.fonts[1] = NPT_FONT;
    snprintf(cl.configstrings[CS_GENERAL + 1] + ENT_NAME_SLOT_SIZE, ENT_NAME_SLOT_SIZE, "Jaina");
    npt_pointers(0, 1, &pointer);
    npt_drawn_x(1000);
    T_ASSERT(test_cursor_presented.peer && test_cursor_presented.game && test_cursor_presented.model == NPT_MODEL);
    T_EQ(test_cursor_presented.interaction, 2);
    T_EQ(test_cursor_presented.tint.r, 70); T_EQ(test_cursor_presented.tint.a, 200);
    T_EQ(npt_drawn.images, 1); T_EQ(npt_drawn.image_color.a, 200); T_EQ(npt_drawn.image_color.r, 255);
    T_ASSERT(npt_drawn.image.x > test_cursor_presented.origin.x && npt_drawn.image.y > test_cursor_presented.origin.y);
    T_STREQ(npt_drawn.name, "Jaina");
    T_EQ(npt_drawn.text.color.r, 255); T_EQ(npt_drawn.text.color.a, 200);
    T_ASSERT(npt_drawn.text.shadowOffset.x > 0 && npt_drawn.text.shadowColor.a);

    /* A structure stands for the hand; the name stays. */
    pointer.model = pointer.icon = 0;
    npt_pointers(1000, 1, &pointer);
    test_cursor_draw_calls = npt_drawn.images = npt_drawn.texts = 0;
    CL_DrawPeers();
    T_EQ(test_cursor_draw_calls, 0); T_EQ(npt_drawn.images, 0); T_EQ(npt_drawn.texts, 1);

    pointer.model = 1, pointer.x = (int16_t)NPT_WORLD + 500;
    npt_pointers(1000, 1, &pointer);
    test_client_realtime += 1000, npt_drawn.texts = 0;
    CL_DrawPeers();
    T_EQ(test_cursor_draw_calls, 0); T_EQ(npt_drawn.texts, 0);

    /* The minimap shows it wherever it is: a cross in the player's colour over a dark one. */
    CL_DrawPeersMinimap();
    T_EQ(npt_drawn.fills, 4); T_EQ(npt_drawn.fill_color.r, 70);
    cl.pics[3] = NULL, cl.fonts[1] = NULL;
}

static uint32_t npt_covered; /* the pointers drawn when the picture's last black band was */
static void npt_cover(rect_t const *rect, color32_t color) { (void)rect, (void)color; npt_covered = test_cursor_draw_calls; }
static void npt_no_frame(void) {}

/* The console has see-through places, which SCR_DrawWorldMask makes black. A pointer on the ground behind them came
 * after that and showed inside the console. */
TEST(net_peers, the_console_covers_the_pointers_behind_it) {
    static uint32_t const no_frames = 0;
    peerPointer_t const pointer = { .id = 1, .alpha = 255, .model = 1 };

    npt_init();
    test_client_stubs_set_window_size(1280, 720);
    test_client_stubs_set_cvar("r_hud", "0");
    cl.models[1] = NPT_MODEL, cl.viewDef.rdflags = RDF_FILL_SCISSOR;
    SCR_SetLayoutLayer(LAYER_CONSOLE, (handle_t)&no_frames);
    re.BeginFrame = re.EndFrame = npt_no_frame, re.DrawFill = npt_cover;
    npt_pointers(0, 1, &pointer);
    test_client_realtime += 1000, npt_covered = 0;
    SCR_DrawScreenField(0);
    T_EQ(npt_covered, 1);
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
    test_client_stubs_clear_cvars();
}

/* The area of the command goes along under the pointer; a structure whose model the client does not have is left out. */
TEST(net_peers, areas_follow_their_pointer) {
    peerPointer_t pointer = { .id = 1, .color = 2, .alpha = 255, .area = 3, .area_radius = 200 };
    peerGhost_t const ghost = { .model = 9, .alpha = 255, .scale = 1 };

    npt_init();
    cl.pics[3] = NPT_TEXTURE;
    npt_pointers(0, 1, &pointer);
    test_client_realtime += 1000;
    pointer.x = 600;
    npt_pointers(0, 1, &pointer);
    test_client_realtime += 75; /* half the way */
    CL_AddPeers();
    T_EQ(test_scene_decals, 1);
    T_FEQ(test_scene_decal.origin.x, 300, 0.01f); T_FEQ(test_scene_decal.radius, 200, 0.01f);
    T_ASSERT(test_scene_decal.texture == NPT_TEXTURE && test_scene_decal.color.r == 20 && test_scene_decal.color.a > 0);
    T_ASSERT(test_scene_decal.recolor); /* the picture has its race's colour: multiplied, a yellow human's area was green */

    pointer.area = 0;
    npt_frame(BZ_GAME_DATAGRAM_PEERS);
    npt_section((peersHeader_t){ .pointers = 1, .ghosts = 1 }, &pointer, &ghost, NULL);
    CL_ParseServerMessage(&npt.msg);
    CL_AddPeers();
    T_EQ(test_scene_decals, 1); T_EQ(test_scene_entities, 0);
    cl.pics[3] = NULL;
}

/* A mark goes to the entity's place in the view, to its own model where one carries another; the second player's mark
 * on it lies one ring outside the first. What is not in the view has none. */
TEST(net_peers, marks_find_their_entity_in_the_view) {
    peerMark_t const marks[] = { { .entity = 9, .color = 1 }, { .entity = 700, .color = 1 }, { .entity = 9, .color = 2 },
                                 { .entity = UINT16_MAX, .color = 2 }, { .entity = 12, .color = 2 } };
    renderEntity_t entities[] = { { .number = 0 }, { .number = 12 }, { .number = 9 }, { .number = 9 } };
    viewDef_t view = { .entities = entities, .num_entities = 4 };

    npt_init();
    npt_frame(BZ_GAME_DATAGRAM_PEERS);
    npt_section((peersHeader_t){ .marks = 5 }, NULL, NULL, marks);
    CL_ParseServerMessage(&npt.msg);
    CL_MarkPeers(&view);
    T_EQ(view.num_marks, 3);
    T_EQ(view.marks[0].entity, 2); T_EQ(view.marks[0].ring, 0); T_EQ(view.marks[0].color.r, 10);
    T_EQ(view.marks[1].entity, 2); T_EQ(view.marks[1].ring, 1); T_EQ(view.marks[1].color.r, 20);
    T_EQ(view.marks[2].entity, 1); T_EQ(view.marks[2].ring, 0);
}

/* The report sent since the last call, or one with action 255 when none went out. */
static inputCmd_t npt_report(uint32_t msec) {
    inputCmd_t cmd = { .action = UINT8_MAX };
    test_client_realtime += msec;
    SZ_Init(&cls.netchan.message, npt.data, sizeof(npt.data));
    CL_ReportPointer();
    if (!cls.netchan.message.cursize) return cmd;
    T_EQ(MSG_ReadByte(&cls.netchan.message), clc_input);
    T_ASSERT(MSG_ReadInput(&cls.netchan.message, &cmd));
    T_EQ(cls.netchan.message.readcount, cls.netchan.message.cursize);
    return cmd;
}

/* A client nobody watches says nothing. Asked, it answers at once, then once a frame of the game while the pointer
 * moves and once a second while it rests, for the report that got lost. */
TEST(net_peers, the_pointer_is_reported_only_while_the_game_asks) {
    inputCmd_t cmd;
    uint32_t sent = 0;

    npt_init();
    mouse.origin = (vec2_t){ 320, 240 };
    T_EQ(npt_report(0).action, UINT8_MAX);
    T_EQ(npt_report(5000).action, UINT8_MAX);
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
    cmd = npt_report(16);
    T_EQ(cmd.action, BZ_INPUT_POINTER);
    T_ASSERT(cmd.pointer.on && cmd.pointer.x == 320 && cmd.pointer.y == 240);
    FOR_LOOP(i, 100) sent += npt_report(16).action == BZ_INPUT_POINTER; /* 1.6 s at rest */
    T_EQ(sent, 1);
    sent = 0;
    FOR_LOOP(i, 100) mouse.origin.x++, sent += npt_report(16).action == BZ_INPUT_POINTER; /* and moving */
    T_ASSERT(sent >= 14 && sent <= 16);

    /* Not asked any more, then again: at once, however short the while. */
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = 0;
    T_EQ(npt_report(16).action, UINT8_MAX);
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
    T_EQ(npt_report(16).action, BZ_INPUT_POINTER);
}

/* The game asks nobody who opted out of being seen. A host that was changed to ask all the same gets nothing either:
 * the option holds on the player's own machine. */
TEST(net_peers, a_player_who_shares_nothing_reports_nothing) {
    npt_init();
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
    test_client_stubs_set_cvar("cl_share_plans", "0");
    T_EQ(npt_report(5000).action, UINT8_MAX);
    test_client_stubs_set_cvar("cl_share_plans", "1");
    T_EQ(npt_report(16).action, BZ_INPUT_POINTER);
    test_client_stubs_set_cvar("cl_share_plans", "0"); /* changed in the game */
    mouse.origin.x = 500;
    T_EQ(npt_report(5000).action, UINT8_MAX);
    test_client_stubs_clear_cvars();
}

static uint32_t npt_traces;
static bool npt_count_ground(viewDef_t const *view, float x, float y, vec3_t *point) {
    npt_traces++;
    return npt_ground(view, x, y, point);
}

/* The ground under the pointer is found by a trace through the terrain: ten a second, one for each report it may be
 * worth, not one for each picture. */
TEST(net_peers, the_ground_is_looked_for_ten_times_a_second) {
    npt_init();
    re.TraceLocation = npt_count_ground, npt_traces = 0;
    FOR_LOOP(i, 100) npt_report(10); /* a second in which nobody asks */
    T_EQ(npt_traces, 0);
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
    FOR_LOOP(i, 100) npt_report(10); /* and one at rest */
    T_EQ(npt_traces, 10);
}

/* Whether the pointer was reported to be nowhere. */
static bool npt_off(uint32_t msec) {
    inputCmd_t const cmd = npt_report(msec);
    return cmd.action == BZ_INPUT_POINTER && !cmd.pointer.on;
}

/* Where the pointer has no place in the world it is off, and says so once: a rest of it would be a lie. */
TEST(net_peers, a_pointer_off_the_world_is_reported_off) {
    npt_init();
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
    mouse.origin = (vec2_t){ 100, 50 };
    T_ASSERT(npt_report(200).pointer.on);
    test_mouse_over_ui = true;
    T_ASSERT(npt_off(200));
    T_EQ(npt_report(200).action, UINT8_MAX);
    re.TraceMinimap = npt_over_map; /* the HUD's minimap is the world in small */
    inputCmd_t const map = npt_report(200);
    T_ASSERT(map.pointer.on && map.pointer.x == 1000 && map.pointer.y == 500);
    re.TraceMinimap = npt_no_map, test_mouse_over_ui = false;
    T_ASSERT(npt_report(200).pointer.on);
    test_input_focused = false;
    T_ASSERT(npt_off(200));
    test_input_focused = true, test_mouse_captured = true; /* it turns the camera */
    T_EQ(npt_report(200).action, UINT8_MAX);
    test_mouse_captured = false, cls.key_dest = key_message; /* a chat line is about what it points at */
    T_ASSERT(npt_report(200).pointer.on);
    cls.key_dest = key_console;
    T_ASSERT(npt_off(200));
    cls.key_dest = key_game, re.TraceLocation = npt_sky;
    T_EQ(npt_report(200).action, UINT8_MAX);
    re.TraceLocation = npt_ground;
    T_ASSERT(npt_report(200).pointer.on);
    cl.playerstate.client_ui_state = CLIENT_UI_CINEMATIC;
    T_ASSERT(npt_off(200));
}

/* A held structure is where it would be put, and the map's corners are world units a report can hold. */
TEST(net_peers, a_held_structure_is_reported_where_it_would_stand) {
    static entityState_t held;
    npt_init();
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
    cl.cursorEntity = &held, test_mouse_over_ui = true; /* taken with a click on its button: it waits over the world */
    mouse.origin = (vec2_t){ 400, 300 };
    inputCmd_t const cmd = npt_report(200);
    T_ASSERT(cmd.pointer.on && cmd.pointer.x == 400 && cmd.pointer.y == 300);
    mouse.origin = (vec2_t){ 90000, -90000 };
    inputCmd_t const far = npt_report(200);
    T_ASSERT(far.pointer.x == INT16_MAX && far.pointer.y == INT16_MIN);
    cl.cursorEntity = NULL;
}

/* What `peers` prints, and how many sections and reports it counts. */
static char const *npt_printed(unsigned *frames, unsigned *reports) {
    static char text[2048];
    FILE *file = tmpfile();
    int const saved = dup(fileno(stderr));
    fflush(stderr);
    dup2(fileno(file), fileno(stderr));
    CL_Peers_f();
    fflush(stderr);
    dup2(saved, fileno(stderr)), close(saved);
    rewind(file);
    text[fread(text, 1, sizeof(text) - 1, file)] = '\0';
    fclose(file);
    T_EQ(sscanf(text, "PEERS frames=%u reports=%u", frames, reports), 2);
    return text;
}

/* A scripted run asks a client with `peers` what it was sent (tools/lan_ally_plans.py): every section and report counts,
 * also the ones between two questions, and each record of the newest is a line with the names behind its numbers. */
TEST(net_peers, peers_prints_what_the_client_was_sent) {
    peerPointer_t const pointers[] = {
        { .id = 5, .color = 3, .alpha = 200, .interaction = 1, .model = 1, .icon = 3, .name = ENT_NAMES_PER_CS + 2, .area = 4,
          .area_radius = 250, .x = 1000, .y = -500 },
        { .id = 6, .color = 4, .alpha = 255 } };
    peerGhost_t const ghost = { .x = 128, .y = -64, .model = 2, .color = 3, .alpha = 128, .scale = 1 };
    peerMark_t const mark = { .entity = 12, .color = 4 };
    unsigned frames, reports, more_frames, more_reports;
    char line[256];
    char const *text;

    npt_init();
    snprintf(cl.configstrings[CS_MODELS + 1], sizeof(PATHSTR), "Hand.mdx"), snprintf(cl.configstrings[CS_MODELS + 2], sizeof(PATHSTR), "Farm.mdx");
    snprintf(cl.configstrings[CS_IMAGES + 3], sizeof(PATHSTR), "Attack.blp"), snprintf(cl.configstrings[CS_IMAGES + 4], sizeof(PATHSTR), "Area.blp");
    snprintf(cl.configstrings[CS_GENERAL + 1] + ENT_NAME_SLOT_SIZE, ENT_NAME_SLOT_SIZE, "Jaina");
    text = npt_printed(&frames, &reports);
    T_NOT_NULL(strstr(text, " pointers=0 ghosts=0 marks=0\n"));
    npt_pointers(100, 1, pointers);
    npt_frame(BZ_GAME_DATAGRAM_PEERS);
    npt_section((peersHeader_t){ .pointers = 2, .ghosts = 1, .marks = 1 }, pointers, &ghost, &mark);
    CL_ParseServerMessage(&npt.msg);
    cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT, mouse.origin = (vec2_t){ 320, 240 };
    npt_report(1000);

    text = npt_printed(&more_frames, &more_reports);
    T_EQ(more_frames, frames + 2); T_EQ(more_reports, reports + 1);
    T_NOT_NULL(strstr(text, " own=1,320,240 pointers=2 ghosts=1 marks=1\n"));
    snprintf(line, sizeof(line), "\nPEER id=5 color=3 alpha=200 use=1 at=1000,-500 drawn=1000,-500,200 px=%.0f,%.0f model=Hand.mdx "
             "icon=Attack.blp area=Area.blp radius=250 name=Jaina\n", 0.625 * re.GetWindowSize().width, 0.5625 * re.GetWindowSize().height);
    T_NOT_NULL(strstr(text, line));
    T_NOT_NULL(strstr(text, "\nPEER id=6 color=4 alpha=255 use=0 at=0,0 "));
    T_NOT_NULL(strstr(text, " model=- icon=- area=- radius=0 name=\n"));
    T_NOT_NULL(strstr(text, "\nPEER_GHOST color=3 alpha=128 at=128,-64 model=Farm.mdx\n"));
    T_NOT_NULL(strstr(text, "\nPEER_MARK color=4 entity=12\n"));

    npt_frame(0); /* the ally shows nothing any more: no section, so none is counted */
    CL_ParseServerMessage(&npt.msg);
    text = npt_printed(&frames, &reports);
    T_EQ(frames, more_frames);
    T_NOT_NULL(strstr(text, " pointers=0 ghosts=0 marks=0\n"));
}

#include "test_net_peers_wiring.inc"
