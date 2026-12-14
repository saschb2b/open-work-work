/* test_net_subgroup_order.c — Ctrl adds "subgroup" to a command button's order, after Shift's "queue", only while the
 * player has Subgroup order modifier key on (cl_subgroup_order), as 1.29.2's Ctrl narrows an order to the Tab subgroup
 * (docs/games/warcraft-3/selection-rules.md#subgroup-orders). */
#include <SDL2/SDL.h>
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void CL_ParseLayout(sizeBuf_t *msg);
void test_client_stubs_init(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);

/* A command button over the canvas' top left whose click and hotkey 'S' send `command`. */
static void sgo_install(cstring_t command, bool queueable) {
    uint8_t buf[256];
    sizeBuf_t sb;
    uiFrame_t empty = { 0 }, frame = { .number = 1, .flags = { .type = FT_COMMANDBUTTON }, .onclick = command, .hotkey = 'S' };

    SZ_Init(&sb, buf, sizeof(buf));
    if (queueable) frame.flagsvalue |= UIFLAG_ORDER_QUEUEABLE;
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

/* The command sent; a hotkey's goes wrapped as "quickcast <entity> <x> <y> " (the cursor, #2136), so its words after
 * that are compared. */
static void sgo_expect(cstring_t expected, bool hotkey) {
    char command[128];
    cstring_t inner = command;
    cls.netchan.message.readcount = 0;
    T_EQ(MSG_ReadByte(&cls.netchan.message), clc_stringcmd);
    MSG_ReadString(&cls.netchan.message, command);
    T_EQ(!strncmp(command, "quickcast ", 10), hotkey);
    FOR_LOOP(word, hotkey ? 4 : 0) inner = strchr(inner, ' ') ? strchr(inner, ' ') + 1 : "";
    T_STREQ(inner, expected);
}

/* One row: the option, the held modifiers, whether the button queues, and what its click and hotkey send. */
static struct {
    cstring_t option;
    uint32_t mods;
    bool queueable;
    cstring_t sent;
} const sgo_rows[] = {
    { "0", KEY_MOD_CTRL, true, "button CmdStop" },
    { "1", 0, true, "button CmdStop" },
    { "1", KEY_MOD_CTRL, true, "button CmdStop subgroup" },
    { "1", KEY_MOD_CTRL | KEY_MOD_SHIFT, true, "button CmdStop queue subgroup" },
    { "1", KEY_MOD_CTRL | KEY_MOD_SHIFT, false, "button CmdStop subgroup" },
    { "0", KEY_MOD_CTRL | KEY_MOD_SHIFT, true, "button CmdStop queue" },
};

TEST(client_screen, ctrl_adds_subgroup_to_command_button_orders_when_the_option_is_on) {
    uint8_t message_buf[256];

    test_client_stubs_init();
    FOR_LOOP(i, sizeof(sgo_rows) / sizeof(*sgo_rows)) {
        test_client_stubs_set_cvar("cl_subgroup_order", sgo_rows[i].option);
        FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
        sgo_install("button CmdStop", sgo_rows[i].queueable);
        SZ_Init(&cls.netchan.message, message_buf, sizeof(message_buf));
        (void)SCR_LayoutMouseEvent(&(layoutMouseEvent_t){ MENU_MOUSE_DOWN, 10, 10, SDL_BUTTON_LEFT, sgo_rows[i].mods });
        (void)SCR_LayoutMouseEvent(&(layoutMouseEvent_t){ MENU_MOUSE_UP, 10, 10, SDL_BUTTON_LEFT, sgo_rows[i].mods });
        sgo_expect(sgo_rows[i].sent, false);
        SZ_Init(&cls.netchan.message, message_buf, sizeof(message_buf));
        T_ASSERT(SCR_LayoutKeyEvent('S', sgo_rows[i].mods));
        sgo_expect(sgo_rows[i].sent, true);
    }
    test_client_stubs_set_cvar("cl_subgroup_order", "0");
}
