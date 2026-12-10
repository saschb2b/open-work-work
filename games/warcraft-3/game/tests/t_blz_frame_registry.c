#ifdef BZ_TESTS
/* Reforged 1.31+ BlzLoadTOCFile and server-side framehandle registry:
 * origin frames, FDF-backed BlzCreateFrame, BlzCreateFrameByType, hierarchy,
 * geometry/property getters and setters, and BlzDestroyFrame. */
#include "test.h"
#include "../g_local.h"

bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

static __typeof__(gi.AccessAsset) frame_toc_old_access;

static bool frame_toc_test_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    static char const toc_bytes[] =
        "UI\\Custom\\TestPanel.fdf\n";
    static char const fdf_bytes[] =
        "Frame \"BACKDROP\" \"TestPanel\" {\n"
        "    Width 0.25,\n"
        "    Height 0.12,\n"
        "}\n";
    cstring_t data = NULL;
    if (!path) return false;
    if (!strcasecmp(path, "UI\\Custom\\Test.toc")) data = toc_bytes;
    else if (!strcasecmp(path, "UI\\Custom\\TestPanel.fdf")) data = fdf_bytes;
    if (!data) return frame_toc_old_access ? frame_toc_old_access(path, mode, io) : false;
    if (mode == GAME_ASSET_PROBE) return true;
    if (mode != GAME_ASSET_READ || !io) return false;
    {
        size_t const len = strlen(data);
        char *buf = gi.MemAlloc((long)(len + 1));
        memcpy(buf, data, len + 1);
        io->bytes = buf;
        io->size = (uint32_t)len;
        return true;
    }
}

TEST(wc3_blz_frame_registry, toc_loading_and_frame_hierarchy_properties) {
    frame_toc_old_access = gi.AccessAsset;

    reset_entities();
    setup_test_world();
    gi.AccessAsset = frame_toc_test_access;

    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local framehandle root = BlzGetOriginFrame(ORIGIN_FRAME_GAME_UI, 0)\n"
        "  local framehandle panel = null\n"
        "  local framehandle label = null\n"
        "  local framehandle tip = null\n"
        "  call BJassAssert(root != null, \"ORIGIN_FRAME_GAME_UI non-null\")\n"
        "  call BJassAssert(root == BlzGetOriginFrame(ORIGIN_FRAME_GAME_UI, 0), \"origin frame singleton\")\n"
        "  call BJassAssert(BlzFrameGetParent(root) == null, \"origin frame has no parent\")\n"
        "  call BJassAssert(not BlzLoadTOCFile(\"UI\\\\Missing.toc\"), \"missing TOC fails\")\n"
        "  call BJassAssert(BlzLoadTOCFile(\"UI\\\\Custom\\\\Test.toc\"), \"valid TOC loads FDF\")\n"
        "  set panel = BlzCreateFrame(\"TestPanel\", root, 0, 1)\n"
        "  call BJassAssert(panel != null, \"BlzCreateFrame succeeds\")\n"
        "  call BJassAssert(BlzGetFrameByName(\"TestPanel\", 1) == panel, \"BlzGetFrameByName matches context\")\n"
        "  call BJassAssert(BlzGetFrameByName(\"TestPanel\", 2) == null, \"different context returns null\")\n"
        "  call BJassAssert(BlzFrameGetParent(panel) == root, \"panel parent is root\")\n"
        "  call BJassAssert(BlzFrameGetName(panel) == \"TestPanel\", \"frame name\")\n"
        "  call BJassAssert(BlzFrameGetWidth(panel) > 0.24 and BlzFrameGetWidth(panel) < 0.26, \"width seeded from FDF\")\n"
        "  call BJassAssert(BlzFrameGetHeight(panel) > 0.11 and BlzFrameGetHeight(panel) < 0.13, \"height seeded from FDF\")\n"
        "  set label = BlzCreateFrameByType(\"TEXT\", \"StatusLabel\", panel, \"\", 1)\n"
        "  call BJassAssert(label != null and BlzFrameGetParent(label) == panel, \"child created under panel\")\n"
        "  call BJassAssert(BlzFrameGetChildrenCount(panel) == 1, \"panel child count 1\")\n"
        "  call BJassAssert(BlzFrameGetChild(panel, 0) == label, \"panel child 0 is label\")\n"
        "  call BlzFrameSetSize(label, 0.15, 0.04)\n"
        "  call BJassAssert(BlzFrameGetWidth(label) > 0.14 and BlzFrameGetHeight(label) > 0.03, \"SetSize updates width/height\")\n"
        "  call BlzFrameSetTextSizeLimit(label, 10)\n"
        "  call BJassAssert(BlzFrameGetTextSizeLimit(label) == 10, \"TextSizeLimit round-trips\")\n"
        "  call BlzFrameSetText(label, \"Hello\")\n"
        "  call BlzFrameAddText(label, \" World!\")\n"
        "  call BJassAssert(BlzFrameGetText(label) == \"Hello Worl\", \"AddText respects TextSizeLimit\")\n"
        "  call BlzFrameSetVisible(label, false)\n"
        "  call BJassAssert(not BlzFrameIsVisible(label), \"SetVisible false\")\n"
        "  call BlzFrameSetEnable(label, false)\n"
        "  call BJassAssert(not BlzFrameGetEnable(label), \"SetEnable false\")\n"
        "  call BlzFrameSetAlpha(label, 128)\n"
        "  call BJassAssert(BlzFrameGetAlpha(label) == 128, \"SetAlpha 128\")\n"
        "  call BlzFrameSetMinMaxValue(label, 0.0, 50.0)\n"
        "  call BlzFrameSetValue(label, 75.0)\n"
        "  call BJassAssert(BlzFrameGetValue(label) == 50.0, \"SetValue clamps to max\")\n"
        "  call BlzFrameSetAbsPoint(label, FRAMEPOINT_CENTER, 0.4, 0.3)\n"
        "  call BlzFrameSetPoint(label, FRAMEPOINT_TOPLEFT, panel, FRAMEPOINT_TOPLEFT, 0.01, -0.01)\n"
        "  call BlzFrameClearAllPoints(label)\n"
        "  call BlzFrameSetAllPoints(label, panel)\n"
        "  set tip = BlzCreateSimpleFrame(\"TipFrame\", panel, 1)\n"
        "  call BlzFrameSetTooltip(label, tip)\n"
        "  call BlzFrameSetTexture(panel, \"UI\\\\Widgets\\\\EscMenu\\\\Human\\\\blank-background.blp\", 0, true)\n"
        "  call BlzFrameSetTextColor(label, BlzConvertColor(255, 255, 200, 0))\n"
        "  call BlzFrameSetVertexColor(panel, BlzConvertColor(255, 255, 255, 255))\n"
        "  call BlzFrameSetScale(label, 1.2)\n"
        "  call BlzFrameSetLevel(label, 3)\n"
        "  call BlzDestroyFrame(panel)\n"
        "  call BJassAssert(BlzGetFrameByName(\"TestPanel\", 1) == null, \"destroyed panel cleared\")\n"
        "  call BJassAssert(BlzGetFrameByName(\"StatusLabel\", 1) == null, \"destroyed child cleared\")\n"
        "endfunction\n"));

    gi.AccessAsset = frame_toc_old_access;
}
#endif
