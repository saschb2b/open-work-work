#ifdef BZ_TESTS
/* Hovering the upper bar's Quests, Menu, Allies and Chat/Log buttons shows GlobalStrings.fdf's UPPER_BUTTON_*_TIP
 * over UPPER_BUTTON_*_UBER in 1.29.2 ("Quest Dialog (F9)" / "This dialog displays all of the current quests..."),
 * and maps rename them through war3mapSkin.txt (Pudge Wars: "Map Info (F9)"). The HUD sent the buttons without a
 * tooltip, so hovering them showed nothing. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define UPPER_TIP_SIZE 256 // bytes; a tip line and its one-sentence uber line

static char upper_tips[4][UPPER_TIP_SIZE];
static uint32_t upper_tip_count;

/* The console layer's simple buttons are the four upper-bar buttons, written in authored order. */
static void upper_tip_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;

    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_SIMPLEBUTTON || upper_tip_count == 4) return;
    snprintf(upper_tips[upper_tip_count++], UPPER_TIP_SIZE, "%s", frame->tooltip ? frame->tooltip : "");
}

static void upper_tip_unicast(edict_t *ent) { (void)ent; }

static void upper_tip_capture(edict_t *ent, uint32_t humans) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;

    FOR_LOOP(i, MAX_PLAYERS) {
        info->players[i].used = i < 4;
        info->players[i].playerType = i < humans ? kPlayerTypeHuman : kPlayerTypeComputer;
    }
    memset(upper_tips, 0, sizeof(upper_tips));
    upper_tip_count = 0;
    gi.Write = upper_tip_write;
    gi.unicast = upper_tip_unicast;
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteConsoleBackdrop(ent->client, 0, 12);
    UI_WriteEnd(ent);
    gi.Write = old_write;
    gi.unicast = old_unicast;
}

TEST(wc3_upper_button_tooltips, upper_buttons_read_upper_button_strings) {
    static char fdf[] = "StringList {\n"
                        " UPPER_BUTTON_QUEST_TIP \"Map Info (F9)\",\n UPPER_BUTTON_QUEST_UBER \"Fun facts.\",\n"
                        " UPPER_BUTTON_MENU_TIP \"Options (F10)\",\n UPPER_BUTTON_MENU_UBER \"Settings.\",\n"
                        " UPPER_BUTTON_ALLY_TIP \"Teams (F11)\",\n UPPER_BUTTON_ALLY_UBER \"Friends.\",\n"
                        " UPPER_BUTTON_CHAT_TIP \"Talk (F12)\",\n UPPER_BUTTON_CHAT_UBER \"Words.\",\n"
                        " UPPER_BUTTON_LOG_TIP \"History (F12)\",\n UPPER_BUTTON_LOG_UBER \"Old words.\",\n"
                        "}\n";
    edict_t *player;

    setup_test_world();
    UI_ResetHud();
    T_ASSERT(UI_ParseFDF_Buffer("UpperButtonTooltips.fdf", fdf));
    UI_LoadHudConsole();
    T_NOT_NULL(hud.upper.UpperButtonBarFrame);
    player = &g_edicts[0];
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n  call CreateQuest()\nendfunction\n"));

    upper_tip_capture(player, 2);
    T_EQ(upper_tip_count, 4);
    T_STREQ(upper_tips[0], "Map Info (F9)\nFun facts.");
    T_STREQ(upper_tips[1], "Options (F10)\nSettings.");
    T_STREQ(upper_tips[2], "Teams (F11)\nFriends.");
    T_STREQ(upper_tips[3], "Talk (F12)\nWords.");

    /* Alone, F12 opens the message log, so the button reads KEY_LOG and its tooltip is the log's. */
    upper_tip_capture(player, 1);
    T_EQ(upper_tip_count, 4);
    T_STREQ(upper_tips[3], "History (F12)\nOld words.");
}
#endif
