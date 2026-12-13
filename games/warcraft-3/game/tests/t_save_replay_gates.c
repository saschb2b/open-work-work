#ifdef BZ_TESTS
/* The Save Replay panel's greyed buttons (issue #843): 1.29.2 greyed Save until the name box held a name and Delete
 * until a replay was picked, picked none at first, and saved on Enter in the box. The panel tells the client which
 * buttons its box and list gate and which one Enter clicks (uiEditBox_t.enables and .enterTarget,
 * uiListBox_t.enables); the client keeps them current (tests/test_net_window_gates.c). Frame numbers are given as
 * frames are written, so each target must go out before the box and the list that name it. */
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

static uiEditBox_t srg_edit;
static uiListBox_t srg_list;
static uiGlueTextButton_t srg_buttons[8];
static uint32_t srg_edits, srg_lists, srg_numbers[8], srg_count;

/* The panel's name box and its replay list, as they went out. */
static void srg_capture(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIWINDOWFRAME || !frame->buffer.data) return;
    if (frame->flags.type == FT_EDITBOX && frame->buffer.size == sizeof(srg_edit))
        memcpy(&srg_edit, frame->buffer.data, sizeof(srg_edit)), srg_edits++;
    if (frame->flags.type == FT_LISTBOX && frame->buffer.size == sizeof(srg_list))
        memcpy(&srg_list, frame->buffer.data, sizeof(srg_list)), srg_lists++;
    if (frame->flags.type == FT_GLUETEXTBUTTON && frame->buffer.size == sizeof(*srg_buttons) && srg_count < 8)
        memcpy(&srg_buttons[srg_count], frame->buffer.data, sizeof(*srg_buttons)), srg_numbers[srg_count++] = frame->number;
}
static void srg_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_save_replay_gates, save_waits_for_a_name_delete_for_a_pick_and_enter_saves) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    setup_test_world();
    game.clients[0].connected = true;
    g_edicts[0].client = game.clients;
    gi.Write = srg_capture, gi.unicast = srg_unicast;
    T_ASSERT(UI_ShowSaveReplay(&g_edicts[0], "")); /* loads the panel */
    color32_t const own = hud.replay_panel.SaveReplaySaveButtonText->Font.DisabledColor;
    /* A colour no template has, so the test cannot pass on a constant: retail's is 0.5 0.5 0.5 (StandardTemplates.fdf). */
    hud.replay_panel.SaveReplaySaveButtonText->Font.DisabledColor = MAKE(color32_t, 11, 22, 33, 255);
    srg_edits = srg_lists = srg_count = 0;
    T_ASSERT(UI_ShowSaveReplay(&g_edicts[0], ""));
    gi.Write = old_write, gi.unicast = old_unicast;
    T_EQ(srg_edits, 1u);
    T_EQ(srg_lists, 1u);
    uint32_t const save = UI_GetWrittenFrameNumber(hud.replay_panel.SaveReplaySaveButton);
    uint32_t const del = UI_GetWrittenFrameNumber(hud.replay_panel.SaveReplayDeleteButton);
    T_ASSERT(save && del);
    T_EQ(srg_edit.enables, save);
    T_EQ(srg_edit.enterTarget, save);
    T_EQ(srg_list.enables, del);
    T_EQ(srg_list.selectedIndex, -1);
    T_EQ(srg_list.editTarget, UI_GetWrittenFrameNumber(hud.replay_panel.SaveReplayFileEditBox));
    /* Greyed by its gate, Save's text takes its FontDisabledColor, as when the game disables a button. */
    uint32_t saves = 0;
    FOR_LOOP(i, srg_count) if (srg_numbers[i] == save) {
        saves++;
        T_EQ(srg_buttons[i].disabledText.r, 11);
        T_EQ(srg_buttons[i].disabledText.b, 33);
    }
    T_EQ(saves, 1u);
    hud.replay_panel.SaveReplaySaveButtonText->Font.DisabledColor = own;
}
#endif
