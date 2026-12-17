/* test_hotkeys_dispatch.c — client command-card hotkey dispatch (SCR_LayoutKeyEvent, Key_Event,
 * and default config.cfg): Cancel/CmdCancelBuild Escape matching via frame->hotkey == K_ESCAPE,
 * upgrade/research/shop button dispatch without corrupting commands, and no default 'q' bind
 * shadowing command-card hotkeys (issue #2761). */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "../../../client/client.h"
#include "../../../client/keys.h"
#include "../../../client/ui_layout.h"

void CL_ParseLayout(sizeBuf_t *msg);
void test_client_stubs_init(void);

static void cch_install_button(cstring_t command, uint8_t hotkey) {
    uint8_t buf[256];
    sizeBuf_t sb;
    uiFrame_t empty = { 0 }, frame = {
        .number = 1, .flags = { .type = FT_COMMANDBUTTON }, .onclick = command, .hotkey = hotkey
    };
    SZ_Init(&sb, buf, sizeof(buf));
    frame.size.width = frame.size.height = 0.04f;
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

static cstring_t cch_sent(void) {
    static char command[128];
    command[0] = '\0';
    cls.netchan.message.readcount = 0;
    if (cls.netchan.message.cursize && MSG_ReadByte(&cls.netchan.message) == clc_stringcmd)
        MSG_ReadString(&cls.netchan.message, command);
    return command;
}

TEST(client_screen, command_card_escape_and_upgrade_hotkeys) {
    uint8_t buf[256];
    test_client_stubs_init();
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);

    /* CmdCancelBuild with hotkey=K_ESCAPE (27) answers Escape unwrapped and never matches '2' or 0. */
    cch_install_button("button CmdCancelBuild", K_ESCAPE);
    SZ_Init(&cls.netchan.message, buf, sizeof(buf));
    T_ASSERT(!SCR_LayoutKeyEvent('2', 0));
    T_ASSERT(!SCR_LayoutKeyEvent(0, 0));
    T_ASSERT(SCR_LayoutKeyEvent(K_ESCAPE, 0));
    T_STREQ(cch_sent(), "button CmdCancelBuild");

    /* Tower upgrade and research buttons dispatch via hotkey case-insensitively. */
    cch_install_button("upgrade h001", 'G');
    SZ_Init(&cls.netchan.message, buf, sizeof(buf));
    T_ASSERT(SCR_LayoutKeyEvent('g', 0));
    T_STREQ(cch_sent(), "quickcast - - - upgrade h001");

    cch_install_button("research R000", 'Z');
    SZ_Init(&cls.netchan.message, buf, sizeof(buf));
    T_ASSERT(SCR_LayoutKeyEvent('z', 0));
    T_STREQ(cch_sent(), "quickcast - - - research R000");

    /* Key_Event ignores key 0 and lets Escape reach CmdCancelBuild even when ESCAPE is bound. */
    cstring_t const old_esc = Key_GetBinding(K_ESCAPE, 0);
    char saved_esc[128] = { 0 };
    if (old_esc) strlcpy(saved_esc, old_esc, sizeof(saved_esc));
    Key_SetBinding(K_ESCAPE, 0, "cmd cancel");
    cch_install_button("button CmdCancelBuild", K_ESCAPE);
    SZ_Init(&cls.netchan.message, buf, sizeof(buf));
    Key_Event(0, 0, true, 1);
    T_STREQ(cch_sent(), "");
    Key_Event(K_ESCAPE, 0, true, 2);
    T_STREQ(cch_sent(), "button CmdCancelBuild");
    Key_SetBinding(K_ESCAPE, 0, saved_esc[0] ? saved_esc : NULL);
}

TEST(client_screen, wc3_default_config_does_not_bind_plain_q) {
    FILE *f = fopen("games/warcraft-3/share/config.cfg", "r");
    char line[256];
    bool has_plain_q = false;
    bool has_f9_quests = false;
    T_NOT_NULL(f);
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "bind q ", 7) || !strncmp(line, "bind Q ", 7)) has_plain_q = true;
        if (!strncmp(line, "bind F9 \"cmd quests\"", 20)) has_f9_quests = true;
    }
    fclose(f);
    T_ASSERT(!has_plain_q);
    T_ASSERT(has_f9_quests);
}
