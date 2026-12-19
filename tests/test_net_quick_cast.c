/* test_net_quick_cast.c — Quick Cast's client half (cl_quick_cast.c, issues #569 and #2136): a command button's
 * hotkey goes as "quickcast <entity> <x> <y> <command>", the cursor's target first, and letting the key go sends
 * "-quickcast <entity> <x> <y>", whatever cl_quick_cast says: the option reaches the game as userinfo, and the game
 * decides what to finish from it and the spell's own QuickCast (games/warcraft-3/game/tests/t_quick_cast.c,
 * t_quick_cast_per_ability.c). */
#include <SDL2/SDL.h>
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void CL_ParseLayout(sizeBuf_t *msg);
void test_client_stubs_init(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);

static uint32_t qct_entity; /* the entity the stub trace hits, 0 for none */
static vec3_t qct_ground;   /* the ground point it hits */

static bool qct_trace_entity(viewDef_t const *view, float x, float y, uint32_t *number) {
    (void)view, (void)x, (void)y;
    *number = qct_entity;
    return qct_entity != 0;
}

static bool qct_trace_location(viewDef_t const *view, float x, float y, vec3_t *point) {
    (void)view, (void)x, (void)y;
    *point = qct_ground;
    return true;
}

/* A command button over the canvas' top left whose hotkey 'S' sends `command`. */
static void qct_install(cstring_t command) {
    uint8_t buf[256];
    sizeBuf_t sb;
    uiFrame_t empty = { 0 }, frame = { .number = 1, .flags = { .type = FT_COMMANDBUTTON }, .onclick = command, .hotkey = 'S' };
    SZ_Init(&sb, buf, sizeof(buf));
    frame.size.width = frame.size.height = 0.20f;
    frame.points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MIN);
    frame.points.y[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MIN);
    MSG_WriteByte(&sb, LAYER_COMMANDBAR);
    MSG_WriteDeltaUIFrame(&sb, &empty, &frame, true);
    MSG_WriteByte(&sb, 0);
    MSG_WriteLong(&sb, 0);
    MSG_WriteShort(&sb, 0);
    sb.readcount = 0;
    CL_ParseLayout(&sb);
}

/* The one string command sent since the buffer was reset, "" for none. */
static cstring_t qct_sent(void) {
    static char command[128];
    command[0] = '\0';
    cls.netchan.message.readcount = 0;
    if (cls.netchan.message.cursize && MSG_ReadByte(&cls.netchan.message) == clc_stringcmd)
        MSG_ReadString(&cls.netchan.message, command);
    return command;
}

/* Press and let go of 'S' with the cursor at x,y; the ground point moves between the two. */
static void qct_press(uint8_t *buf, size_t size, float x, float y) {
    mouse.origin = (vec2_t){ x, y };
    SZ_Init(&cls.netchan.message, buf, size);
    T_ASSERT(SCR_LayoutKeyEvent('S', 0));
}

static void qct_release(uint8_t *buf, size_t size, int key, uint32_t mods) {
    qct_ground = (vec3_t){ 320, 60, 0 };
    SZ_Init(&cls.netchan.message, buf, size);
    CL_QuickCastRelease(key, mods);
}

TEST(client_screen, quick_cast_hotkey_always_carries_the_cursor_target) {
    uint8_t buf[256];
    test_client_stubs_init();
    re.TraceEntity = qct_trace_entity, re.TraceLocation = qct_trace_location;
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
    qct_install("button AHtb");

    /* The option off: the cursor goes anyway, since a button of the player's own may quick cast (#2136); the game
     * hears the option as userinfo (client_userinfo.*). */
    test_client_stubs_set_cvar("cl_quick_cast", "0");
    qct_entity = 42, qct_ground = (vec3_t){ 300, 40, 0 };
    qct_press(buf, sizeof(buf), 700, 500);
    T_STREQ(qct_sent(), "quickcast 42 300 40 button AHtb");
    qct_release(buf, sizeof(buf), 'S', 0);
    T_STREQ(qct_sent(), "-quickcast 42 320 60");

    /* On over the world: the unit and the ground under the cursor; the release the cursor again, Shift's word. */
    test_client_stubs_set_cvar("cl_quick_cast", "1");
    qct_ground = (vec3_t){ 300, 40, 0 };
    qct_press(buf, sizeof(buf), 700, 500);
    T_STREQ(qct_sent(), "quickcast 42 300 40 button AHtb");
    qct_release(buf, sizeof(buf), 'D', 0);
    T_STREQ(qct_sent(), "");
    qct_release(buf, sizeof(buf), 'S', KEY_MOD_SHIFT);
    T_STREQ(qct_sent(), "-quickcast 42 320 60 queue");
    qct_release(buf, sizeof(buf), 'S', 0);
    T_STREQ(qct_sent(), "");

    /* Over the ground only, then over the HUD: what the cursor does not hit is "-". */
    qct_entity = 0, qct_ground = (vec3_t){ 300, 40, 0 };
    qct_press(buf, sizeof(buf), 700, 500);
    T_STREQ(qct_sent(), "quickcast - 300 40 button AHtb");
    qct_entity = 42;
    qct_press(buf, sizeof(buf), 10, 10);
    T_STREQ(qct_sent(), "quickcast - - - button AHtb");

    test_client_stubs_set_cvar("cl_quick_cast", "0");
    re.TraceEntity = NULL, re.TraceLocation = NULL;
}

static bool qct_scenery;

static bool qct_trace_scenery(viewDef_t const *view, float x, float y, uint32_t *number) {
    (void)x, (void)y;
    qct_scenery = view->trace_scenery;
    *number = 42;
    return true;
}

/* A unit behind a tree takes the click, but not from a command that takes trees (#3088). */
TEST(client_screen, a_click_stops_at_scenery_only_for_a_command_that_takes_it) {
    uint32_t number = 0, *flags = &cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS];
    test_client_stubs_init();
    re.TraceEntity = qct_trace_scenery;
    *flags = CURSOR_INPUT_MINIMAP_POINT;
    T_ASSERT(CL_TraceClick(700, 500, &number) && number == 42 && !qct_scenery);
    *flags |= CURSOR_INPUT_SCENERY;
    T_ASSERT(CL_TraceClick(700, 500, &number) && qct_scenery);
    T_ASSERT(!cl.viewDef.trace_scenery); /* the pointer's own trace still marks the unit */
    *flags = 0;
    re.TraceEntity = NULL;
}
