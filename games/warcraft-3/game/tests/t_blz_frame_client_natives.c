#ifdef BZ_TESTS
/* Reforged 1.31+ frame, local-client dimension, and input event natives exercised
 * by Direct Strike 6.5.13f so map UI setup scripts run without aborting or
 * dividing by zero on BlzGetLocalClientWidth / BlzGetLocalClientHeight. */
#include "test.h"
#include "../g_local.h"

bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_blz_frame_client, frame_client_and_input_natives_do_not_abort) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local integer w = BlzGetLocalClientWidth()\n"
        "  local integer h = BlzGetLocalClientHeight()\n"
        "  local framehandle f = BlzGetOriginFrame(ORIGIN_FRAME_GAME_UI, 0)\n"
        "  call BJassAssert(w > 0 and h > 0, \"client dimensions must be positive\")\n"
        "  call BlzEnableUIAutoPosition(false)\n"
        "  call BJassAssert(BlzFrameGetParent(f) == null, \"frame parent null\")\n"
        "  call BlzFrameSetModel(f, \"UI\\\\Glues\\\\MainMenu\\\\MainMenu3d\\\\MainMenu3d.mdx\", 0)\n"
        "  call BlzFrameSetSpriteAnimate(f, 0, 0)\n"
        "  call BJassAssert(BlzGetTriggerFrameEvent() == null, \"frame event null\")\n"
        "  call BJassAssert(BlzGetTriggerPlayerKey() == null, \"key null\")\n"
        "  call BJassAssert(not BlzGetTriggerPlayerIsKeyDown(), \"key not down\")\n"
        "  call BJassAssert(BlzGetTriggerPlayerMetaKey() == 0, \"meta key 0\")\n"
        "  call BJassAssert(BlzGetTriggerPlayerMouseButton() == null, \"mouse button null\")\n"
        "endfunction\n"));
}
#endif
