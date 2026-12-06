/*
 * test_editor_startmap.c - the map the editor starts with (games/warcraft-3/editor/ed_newmap.c's Ed_NewMapStart,
 * docs/editor/new-map.md) with test_editor.h's hand, in each edition: started without a map and with
 * ed_new_map_on_start 1, the shipped default, the editor opens New Map's map of World Editor's defaults, untitled and
 * unchanged, with no dialog up; with 0, or with a map named, it starts as before. The fixtures' [WorldEditMisc] give
 * Reign of Chaos 64 by 32 tiles of tileset L and The Frozen Throne 32 by 64 of N.
 */
#include <string.h>

#include "test_editor.h"

static struct {
    cstring_t expansion, path, codec;
    uint32_t w, h;
    uint8_t tileset;
} const ts_editions[] = {
    { "0", "Maps\\Unbezeichnet-R.w3m", "Maps\\Codec\\RoC.w3m", 65, 33, 'L' },
    { "1", "Maps\\Unbezeichnet-X.w3x", "Maps\\Codec\\TFT.w3x", 33, 65, 'N' },
};

static uint32_t ts_ed; /* the edition of the running test */

/* The first frame draws the new map; Exit then asks nothing, since it is unchanged. */
static void TS_StepNew(void) {
    if (te.stage) return;
    T_ASSERT(ed.doc.open && ed.dialog == DLG_NONE && !Ed_Dirty() && !ed.doc.count);
    T_STREQ(ed.doc.path, ts_editions[ts_ed].path);
    T_STREQ(ed.doc.disk, ""); /* Save asks for a name */
    T_ASSERT(ed.doc.w3e->width == ts_editions[ts_ed].w && ed.doc.w3e->height == ts_editions[ts_ed].h);
    T_EQ(ed.doc.w3e->tileset, ts_editions[ts_ed].tileset);
    T_ASSERT(te.renders > 0 && strstr(te.map, "Maps\\Test\\Unbezeichnet-")); /* the renderer draws the map OK wrote */
    T_STREQ(ed.status, "");
    TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
}

static void TS_StepNone(void) {
    if (te.stage) return;
    T_ASSERT(!ed.doc.open && ed.dialog == DLG_NONE);
    TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
}

static void TS_StepNamed(void) {
    if (te.stage) return;
    T_ASSERT(ed.doc.open);
    T_STREQ(ed.doc.path, ts_editions[ts_ed].codec);
    TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
}

TEST(editor, starts_with_a_new_map_of_world_editors_defaults) {
    FOR_LOOP(e, sizeof(ts_editions) / sizeof(*ts_editions)) {
        ts_ed = e;
        TE_Begin(TS_StepNew);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        Cvar_Set("ed_new_map_on_start", "1");
        TE_Run(NULL);
        T_EQ(te.stage, 1u);
        TE_Begin(TS_StepNamed); /* a map named on the command line is the one that opens */
        Cvar_Set("ed_new_map_on_start", "1");
        TE_Run(ts_editions[e].codec);
        T_EQ(te.stage, 1u);
        TE_Begin(TS_StepNone); /* the test hand starts every test with the cvar at 0 */
        TE_Run(NULL);
        T_EQ(te.stage, 1u);
    }
    Cvar_Set("fs_expansion", "0");
}
