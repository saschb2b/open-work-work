/* A file row fills the box. A directory can only request a new list, on a second click. */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void test_client_stubs_init(void);
void Test_WindowChooser(uint32_t id, cstring_t rows, cstring_t fetch);
cstring_t Test_WindowChooserClick(float y);

TEST(net, window_folders_double_click_fetches_without_enabling_delete) {
    test_client_stubs_init();
    CL_WindowClear();
    Test_WindowChooser(73, "Folder\tFolder/\nFile\tFile", "browse");
    T_STREQ(Test_WindowChooserClick(0.245f), "");
    T_ASSERT(!SCR_LayoutFrameHasClickCommand(SCR_Frame(3)));
    T_ASSERT(!SCR_LayoutFrameHasClickCommand(SCR_Frame(2)));
    T_STREQ(Test_WindowChooserClick(0.245f), "browse \"Folder/\"");
    T_STREQ(Test_WindowChooserClick(0.245f), "");
    Test_WindowChooser(73, "Up\t../\nFile\tFile", "browse");
    T_STREQ(Test_WindowChooserClick(0.245f), "");
    T_STREQ(Test_WindowChooserClick(0.295f), "");
    T_STREQ(Test_WindowChooserClick(0.295f), "");
    T_STREQ(Test_WindowChooserClick(0.12f), "delete \"File\"");
    T_STREQ(Test_WindowChooserClick(0.245f), "");
    T_STREQ(Test_WindowChooserClick(0.245f), "browse \"../\"");
    CL_WindowClear();
}
