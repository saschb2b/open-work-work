/*
 * test_editor_platform_unit.c - unit tests for the game-neutral editor/ platform layer:
 * themes, polymorphic undo/redo history, command registry & fuzzy Command Palette, dockable workspace geometry,
 * multi-tab document manager, virtualized list clipper and toast queue.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "editor/edp.h"
#include "test.h"

/* ------------------------------------------------------------------------------------------------ polymorphic history */

typedef struct {
    edpUndoOp_t base;
    int32_t *target;
    int32_t delta;
    bool mergeable;
} tuOp_t;

static void TU_Apply(edpUndoOp_t *op, bool forward) {
    tuOp_t *o = (tuOp_t *)op;
    *o->target += forward ? o->delta : -o->delta;
}

static void TU_Label(edpUndoOp_t const *op, char *out, size_t size) {
    tuOp_t const *o = (tuOp_t const *)op;
    snprintf(out, size, "Add %d", o->delta);
}

static bool TU_Merge(edpUndoOp_t *prev, edpUndoOp_t const *next) {
    tuOp_t *a = (tuOp_t *)prev;
    tuOp_t const *b = (tuOp_t const *)next;
    if (!a->mergeable || !b->mergeable || a->target != b->target) return false;
    a->delta += b->delta;
    return true;
}

static edpUndoVtbl_t const tu_vtbl = { .apply = TU_Apply, .label = TU_Label, .merge = TU_Merge };

static edpUndoOp_t *TU_Make(int32_t *target, int32_t delta, bool mergeable) {
    tuOp_t *o = calloc(1, sizeof(*o));
    o->base.vtbl = &tu_vtbl, o->target = target, o->delta = delta, o->mergeable = mergeable;
    return &o->base;
}

TEST(edplatform, history_undo_redo_merge_groups_and_ring_eviction) {
    edpHistory_t h;
    int32_t val = 10;
    char lbl[EDP_UNDO_LABEL];
    Edp_HistoryInit(&h, 4);
    T_ASSERT(!Edp_HistoryCanUndo(&h) && !Edp_HistoryCanRedo(&h) && !Edp_HistoryDirty(&h));
    Edp_HistoryPush(&h, TU_Make(&val, 5, false), true);
    T_EQ(val, 15);
    T_ASSERT(Edp_HistoryDirty(&h) && Edp_HistoryCanUndo(&h));
    T_STREQ(Edp_HistoryUndoLabel(&h, lbl, sizeof(lbl)), "Add 5");
    Edp_HistoryMarkSaved(&h);
    T_ASSERT(!Edp_HistoryDirty(&h));
    /* Merge consecutive mergeable edits when past save point. */
    Edp_HistoryPush(&h, TU_Make(&val, 2, true), true);
    Edp_HistoryPush(&h, TU_Make(&val, 3, true), true);
    T_EQ(val, 20);
    T_EQ(h.done, 2u);
    T_STREQ(Edp_HistoryUndoLabel(&h, lbl, sizeof(lbl)), "Add 5");
    /* Transaction group collapses multiple ops into one undo step. */
    Edp_HistoryBeginGroup(&h, "Batch");
    Edp_HistoryPush(&h, TU_Make(&val, 10, false), true);
    Edp_HistoryPush(&h, TU_Make(&val, 20, false), true);
    Edp_HistoryEndGroup(&h);
    T_EQ(val, 50);
    T_STREQ(Edp_HistoryUndoLabel(&h, lbl, sizeof(lbl)), "Batch");
    T_ASSERT(Edp_HistoryUndo(&h));
    T_EQ(val, 20);
    T_ASSERT(Edp_HistoryRedo(&h));
    T_EQ(val, 50);
    /* Ring eviction at capacity 4 drops oldest op and invalidates evicted save point. */
    Edp_HistoryPush(&h, TU_Make(&val, 1, false), true);
    Edp_HistoryPush(&h, TU_Make(&val, 1, false), true);
    Edp_HistoryPush(&h, TU_Make(&val, 1, false), true);
    T_EQ(h.count, 4u);
    T_ASSERT(Edp_HistoryDirty(&h));
    Edp_HistoryClear(&h);
    T_EQ(h.count, 0u);
}

/* ------------------------------------------------------------------------------------------------ theme & tokens */

TEST(edplatform, theme_switches_dark_light_and_custom_accent) {
    Edp_ThemeSetByName("dark");
    T_EQ(Edp_ThemeId(), EDP_THEME_DARK);
    T_ASSERT(Edp_Theme()->surface.r < 40 && Edp_Theme()->text.r > 200);
    Edp_ThemeToggle();
    T_EQ(Edp_ThemeId(), EDP_THEME_LIGHT);
    T_ASSERT(Edp_Theme()->surface.r > 220 && Edp_Theme()->text.r < 50);
    Edp_ThemeSetAccent(nk_rgba(210, 140, 20, 255));
    T_EQ(Edp_Theme()->accent.r, 210);
    Edp_ThemeSetAccent(nk_rgba(0, 0, 0, 0));
    Edp_ThemeSet(EDP_THEME_DARK);
    T_EQ(Edp_ThemeId(), EDP_THEME_DARK);
}

/* ------------------------------------------------------------------------------------------------ commands & fuzzy */

static int32_t tu_cmd_runs;
static void TU_RunCmd(void *user) { tu_cmd_runs += (int32_t)(intptr_t)user; }

TEST(edplatform, command_registry_keybinding_dispatch_and_fuzzy_score) {
    tu_cmd_runs = 0;
    Edp_CmdInit();
    T_ASSERT(Edp_CmdRegister(&(edpCmd_t){
        .id = "test.action", .category = "Test", .label = "Build Navigation Mesh",
        .key = SDLK_b, .mods = KMOD_CTRL, .run = TU_RunCmd, .user = (void *)3,
    }));
    T_ASSERT(Edp_CmdRun("test.action"));
    T_EQ(tu_cmd_runs, 3);
    T_ASSERT(Edp_CmdBind("test.action", SDLK_m, KMOD_CTRL | KMOD_SHIFT));
    SDL_Event e = { .key = { .type = SDL_KEYDOWN, .keysym = { .sym = SDLK_m, .mod = KMOD_LCTRL | KMOD_RSHIFT } } };
    T_ASSERT(Edp_CmdDispatch(&e, false));
    T_EQ(tu_cmd_runs, 6);
    /* Fuzzy scoring rewards word boundaries & rejects non-subsequences. */
    int32_t const s_word = Edp_FuzzyScore("bnm", "Build Navigation Mesh");
    int32_t const s_miss = Edp_FuzzyScore("xyz", "Build Navigation Mesh");
    T_ASSERT(s_word > 0 && s_miss < 0);
    Edp_CmdShutdown();
}

/* ------------------------------------------------------------------------------------------------ dock & layout */

static void TU_DummyDraw(edpPanel_t *p, struct nk_context *nk, struct nk_rect r) { (void)p, (void)nk, (void)r; }

TEST(edplatform, dock_layout_clamps_sides_and_switches_presets) {
    edpDock_t d;
    Edp_DockInit(&d);
    Edp_PanelRegister(&d, &(edpPanel_t){ .id = "p.left", .title = "Left", .slot = EDP_SLOT_LEFT, .open = true, .draw = TU_DummyDraw });
    Edp_PanelRegister(&d, &(edpPanel_t){ .id = "p.right", .title = "Right", .slot = EDP_SLOT_RIGHT, .open = true, .draw = TU_DummyDraw });
    Edp_PanelRegister(&d, &(edpPanel_t){ .id = "p.bot", .title = "Bottom", .slot = EDP_SLOT_BOTTOM, .open = true, .draw = TU_DummyDraw });
    Edp_DockCompute(&d, 1280.0f, 720.0f);
    T_ASSERT(d.rects.left.w >= EDP_DOCK_MIN_W && d.rects.right.w >= EDP_DOCK_MIN_W);
    T_ASSERT(d.rects.center.x >= d.rects.left.x + d.rects.left.w);
    T_ASSERT(d.rects.center.x + d.rects.center.w <= d.rects.right.x);
    /* Narrow window shrinks side docks proportionally while preserving center minimum width. */
    Edp_DockCompute(&d, 480.0f, 360.0f);
    T_ASSERT(d.rects.center.w >= EDP_CENTER_MIN_W - 0.5f);
    /* Workspace presets adjust open docks. */
    Edp_DockApplyPreset(&d, EDP_WS_TRIGGERS);
    T_ASSERT(!d.left_open && !d.right_open && d.bottom_open);
    Edp_DockApplyPreset(&d, EDP_WS_TERRAIN);
    T_ASSERT(d.left_open && d.right_open && !d.bottom_open);
    Edp_DockShutdown(&d);
}

/* ------------------------------------------------------------------------------------------------ docs, clipper, toasts */

static uint32_t tu_act_last, tu_deact_last;
static void TU_OnAct(uint32_t id, void *u) { (void)u, tu_act_last = id; }
static void TU_OnDeact(uint32_t id, void *u) { (void)u, tu_deact_last = id; }

TEST(edplatform, docs_tabs_clipper_and_toasts) {
    tu_act_last = tu_deact_last = 0;
    edpDocMgr_t m;
    Edp_DocsInit(&m, &(edpDocCallbacks_t){ .on_activate = TU_OnAct, .on_deactivate = TU_OnDeact });
    uint32_t const a = Edp_DocsAdd(&m, "MapA.w3x", "Maps\\MapA.w3x", NULL, true);
    uint32_t const b = Edp_DocsAdd(&m, "MapB.w3x", "Maps\\MapB.w3x", NULL, true);
    T_EQ(m.count, 2u);
    T_EQ(tu_deact_last, a);
    T_EQ(tu_act_last, b);
    T_EQ(Edp_DocsFindPath(&m, "maps\\mapa.w3x"), 0);
    Edp_DocsUpdate(&m, b, NULL, NULL, true);
    T_ASSERT(Edp_DocsActive(&m)->dirty);
    T_ASSERT(Edp_DocsRemove(&m, b));
    T_EQ(Edp_DocsActive(&m)->id, a);
    Edp_DocsShutdown(&m);
    /* Virtualized list clipper stays within [0, total]. */
    edpListClip_t const clip = Edp_ListClipCompute(5000, 22.0f, 1100.0f, 220.0f);
    T_ASSERT(clip.first > 40 && clip.last < 80 && clip.last > clip.first);
    /* Toasts cap and expire on tick. */
    Edp_ToastInit();
    FOR_LOOP(i, EDP_MAX_TOASTS + 2) Edp_Toast(EDP_TOAST_INFO, "Notice");
    T_EQ(Edp_ToastCount(), (uint32_t)EDP_MAX_TOASTS);
    Edp_ToastTick(EDP_TOAST_MS + 10);
    T_EQ(Edp_ToastCount(), 0u);
}
