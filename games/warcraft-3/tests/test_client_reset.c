/*
 * test_client_reset.c - test-core's per-test reset: every test starts from the client a fresh process has, so it
 * passes alone and in TEST_ORDER=reverse / shuffle runs (docs/unit-testing-cookbook.md#order-independent-tests).
 * test_client_stubs_init() zeroes cl, cls and the re/menu tables; the client files keep state of their own outside
 * them (minimap pings, open windows, layout layers, frame history, the map transfer, the copy of the game), which
 * CL_ClearState and the disconnect clear in the game and this hook clears here. Left behind, a ping or a layout layer
 * from one test was drawn by the next through renderer imports it never set. Part of test-core only: test-server-net
 * links the stubs without these files.
 */
#include "../../client/client.h"
#include "../../client/cl_control_groups.h"
#include "../../client/cl_session.h"
#include "../../client/ui_layout.h"
#include "shared/test.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);

/* The engine half of CL_ClearState (client/cl_main.c) runs first, with the previous test's renderer table, so what
 * that test registered is released through the imports that made it; then the stubs restore a fresh process. */
static void test_client_reset(void) {
    CL_WindowClear();
    CL_ChatReset();
    CL_ClearMinimap();
    SCR_ClearLayoutResources();
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
    CL_ResetFrameHistory();
    CL_MapTransferReset();
    CL_HandoverReset();
    test_client_stubs_clear_cvars();
    test_client_stubs_init();
    /* Clearing the layers leaves decoded children behind. A later edit box could draw a freed text frame. */
    SCR_Clear(NULL);
    CL_ControlGroupsReset();
}

__attribute__((constructor)) static void register_client_reset(void) { Test_SetBeforeEach(test_client_reset); }
