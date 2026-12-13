#ifdef BZ_TESTS
/* #952. Both save panels clone this list and fill the adjacent edit box on a click. */
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

TEST(wc3_file_chooser, sends_the_list_border_and_waits_for_a_pick) {
    SaveReplayPanel_t panel;
    MapListBox_t art;
    frameDef_t list;
    uiFrame_t wire;
    uint8_t data[512];
    char text[128];

    UI_ResetHud();
    T_ASSERT(SaveReplayPanel_Load(&panel));
    uiFileList_t chooser = {
        .list = &list, .art = &art, .slot = panel.ReplayListFrame, .edit = panel.SaveReplayFileEditBox,
        .text = panel.SaveReplayFileEditBoxText, .name = "SaveReplayFileList",
    };
    T_ASSERT(UI_MakeFileList(&chooser));
    list.Text = "LastReplay\tLastReplay";
    UI_ResetFrameWriteList();
    T_ASSERT(UI_BuildFrameForWrite(chooser.edit, &wire, data, sizeof(data), text, sizeof(text)));
    uiEditBox_t const *edit = wire.buffer.data;
    T_ASSERT(edit->background.Background && edit->background.EdgeFile);
    T_ASSERT(UI_BuildFrameForWrite(&list, &wire, data, sizeof(data), text, sizeof(text)));
    uiListBox_t const *rows = wire.buffer.data;
    T_ASSERT(rows->background.Background && rows->background.EdgeFile);
    T_FEQ(rows->background.CornerSize, 0.032f, 0.0001f);
    T_EQ(rows->editTarget, 1);
    T_EQ(rows->selectedIndex, -1);
    /* Load Game writes the same list with its edit hidden. */
    UI_ResetFrameWriteList();
    T_ASSERT(UI_BuildFrameForWrite(&list, &wire, data, sizeof(data), text, sizeof(text)));
    T_EQ(rows->editTarget, 0);
    T_EQ(rows->selectedIndex, 0);
    UI_ResetFrameWriteList();
    UI_ResetHud();
}
#endif
