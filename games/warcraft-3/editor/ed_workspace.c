/*
 * ed_workspace.c - WC3 workspace integration on top of the game-neutral editor/ platform (ed_workspace.h).
 */
#include "ed_workspace.h"
#include "ed_console.h"
#include "ed_inspector.h"
#include "ed_outliner.h"
#include "ed_tabs.h"
#include "ed_doodad.h"
#include "ed_unit.h"
#include "ed_region.h"
#include "ed_object.h"
#include "ed_import.h"
#include "ed_sound.h"
#include "ed_props.h"
#include "ed_scen.h"
#include "ed_newmap.h"
#include "ed_miniwin.h"
#include "ed_select.h"
#include "ed_viewsel.h"
#include "ed_trigrefs.h"
#include <stdio.h>
#include <string.h>


static struct {
    edpDock_t dock;
    struct nk_rect palette_bounds; /* computed by the Right Dock panel callback for Ed_Palette() */
    bool palette_drawn;
    bool initialized;
    bool restyle; /* the theme changed: Nuklear's styles take it at the next frame's start */
} edw;

edpDock_t *Ed_WorkspaceDock(void) { return &edw.dock; }
bool Ed_WorkspacePaletteActive(void) {
    return edw.dock.right_open && Edp_PanelIsActive(&edw.dock, "wc3.palette");
}
void Ed_WorkspaceShowPalette(void) { Edp_PanelActivate(&edw.dock, "wc3.palette"); }
void Ed_WorkspaceShowInspector(void) { Edp_PanelActivate(&edw.dock, "wc3.inspector"); }
void Ed_WorkspaceActivatePanel(cstring_t id) { Edp_PanelActivate(&edw.dock, id); }

static bool Ed_WsHasMap(void *user) { (void)user; return ed.doc.open; }
static bool Ed_WsHasSel(void *user) { (void)user; return ed.doc.open && ed.sel.index >= 0; }
static bool Ed_WsCanUndo(void *user) { (void)user; return Ed_CanUndo(); }
static bool Ed_WsCanRedo(void *user) { (void)user; return Ed_CanRedo(); }
static bool Ed_WsHasScript(void *user) { (void)user; return Ed_HasScript(); }
static bool Ed_WsHasProps(void *user) { (void)user; return Ed_HasProps(); }
static bool Ed_WsCanObj(void *user) { (void)user; return Ed_ObjCan(); }

/* Left Dock panel: Scene Outliner on top, reserving room for the docked Minimap below when a map is open. */
static void Ed_WsDrawLeft(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    float const mini_h = ed.doc.open ? Ed_MiniHeight() : 0.0f;
    struct nk_rect out_r = bounds;
    /* the Outliner ends where the Minimap's title starts, so no strip of the viewport shows between them */
    if (mini_h > 0.0f && bounds.h > mini_h + 120.0f) out_r.h = bounds.h - mini_h;
    Ed_OutlinerPanelDraw(panel, nk, out_r);
}

/* Right Dock panel callback: records bounds for Ed_Palette() and draws a subtle surface backdrop behind it when the
 * terrain palette is narrower than the dock column so no viewport sliver peeks between splitter and palette. */
static void Ed_WsDrawPaletteSlot(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    (void)panel;
    edw.palette_bounds = bounds, edw.palette_drawn = true;
    nk_flags const fl = NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_NO_INPUT | NK_WINDOW_BACKGROUND;
    if (nk_begin(nk, "ed_pal_slot_bg", bounds, fl)) {}
    nk_end(nk);
}

static void Ed_WsCmdPreset(void *user) { Ed_WorkspaceApplyPreset((edpWorkspace_t)(uintptr_t)user); }
static void Ed_WsCmdTheme(void *user) { (void)user, Ed_WorkspaceToggleTheme(); }
static void Ed_WsCmdDock(void *user) { Edp_DockToggle(&edw.dock, (edpSlot_t)(uintptr_t)user); }
static void Ed_WsCmdPanel(void *user) { Edp_PanelActivate(&edw.dock, (cstring_t)user); }
static void Ed_WsCmdNew(void *user) { (void)user, Ed_CmdNewMap(); }
static void Ed_WsCmdSave(void *user) { (void)user, Ed_Save(); }
static void Ed_WsCmdUndo(void *user) { (void)user, Ed_Undo(); }
static void Ed_WsCmdRedo(void *user) { (void)user, Ed_Redo(); }
static void Ed_WsCmdDel(void *user) { (void)user, Ed_SelDelete(); }
static void Ed_WsCmdSelAll(void *user) { (void)user, Ed_CmdSelectAll(); }
static void Ed_WsCmdViewSel(void *user) { (void)user, Ed_CmdViewSelection(); }
static void Ed_WsCmdViewAll(void *user) { (void)user, Ed_CmdViewEntireMap(); }
static void Ed_WsCmdTest(void *user) { (void)user, Ed_TestPlay(); }
static void Ed_WsCmdValidate(void *user) { (void)user, Ed_CmdValidate(); }
static void Ed_WsCmdObj(void *user) { (void)user, Ed_ObjOpen(); }
static void Ed_WsCmdTrig(void *user) { (void)user, Ed_CmdScriptsToggle(); }
static void Ed_WsCmdSound(void *user) { (void)user, Ed_SoundOpen(); }
static void Ed_WsCmdImport(void *user) { (void)user, Ed_ImportOpen(); }
static void Ed_WsCmdProps(void *user) { (void)user, Ed_CmdMapDescription(); }
static void Ed_WsCmdScen(void *user) { (void)user, Ed_CmdPlayers(); }
static void Ed_WsCmdTileset(void *user) { (void)user, Ed_CmdModifyTileset(); }
static void Ed_WsCmdLayer(void *user) {
    edPaletteKind_t const p = (edPaletteKind_t)(uintptr_t)user;
    edd.palette = p;
    if (p != PALETTE_TERRAIN) ed.brush.tool = -1;
    if (p != PALETTE_DOODADS) edd.object = -1;
    if (p != PALETTE_UNITS) edu.object = -1;
    Edp_PanelActivate(&edw.dock, "wc3.palette");
}

/* Command Palette provider: fuzzy-searches placed units, regions and cameras in the active map. */
static void Ed_WsPickHit(void *user, uint32_t packed) {
    (void)user;
    ed.sel = (edPick_t){ (edLayer_t)(packed >> 24), (int32_t)(packed & 0xFFFFFFu) };
    ed.brush.tool = -1, edd.object = edu.object = -1;
    Edp_PanelActivate(&edw.dock, "wc3.inspector");
    Ed_CmdViewSelection();
}

static void Ed_WsSearchScene(cstring_t query, edpPaletteHit_t *out, uint32_t *count, uint32_t max, void *user) {
    (void)user;
    if (!ed.doc.open || !query || !*query) return;
    edList_t const *lr = Ed_List(LAYER_REGIONS), *lc = Ed_List(LAYER_CAMERAS), *lu = Ed_List(LAYER_UNITS);
    if (lr) FOR_LOOP(i, ARRAY_COUNT(lr->recs)) {
        if (*count >= max) return;
        w3rRegion_t const *r = &((w3rFile_t const *)ed.doc.place[LAYER_REGIONS])->regions[i];
        cstring_t const nm = r->name && r->name[0] ? r->name : "Region";
        int32_t const s = Edp_FuzzyScore(query, nm);
        if (s < 0) continue;
        edpPaletteHit_t *h = &out[(*count)++];
        snprintf(h->category, sizeof(h->category), "Region"), snprintf(h->label, sizeof(h->label), "%s", nm);
        snprintf(h->detail, sizeof(h->detail), "#%u", i);
        h->score = s, h->run = Ed_WsPickHit, h->user = NULL, h->index = ((uint32_t)LAYER_REGIONS << 24) | i;
    }
    if (lc) FOR_LOOP(i, ARRAY_COUNT(lc->recs)) {
        if (*count >= max) return;
        w3cCamera_t const *c = &((w3cFile_t const *)ed.doc.place[LAYER_CAMERAS])->cameras[i];
        cstring_t const nm = c->name && c->name[0] ? c->name : "Camera";
        int32_t const s = Edp_FuzzyScore(query, nm);
        if (s < 0) continue;
        edpPaletteHit_t *h = &out[(*count)++];
        snprintf(h->category, sizeof(h->category), "Camera"), snprintf(h->label, sizeof(h->label), "%s", nm);
        snprintf(h->detail, sizeof(h->detail), "#%u", i);
        h->score = s, h->run = Ed_WsPickHit, h->user = NULL, h->index = ((uint32_t)LAYER_CAMERAS << 24) | i;
    }
    if (lu) FOR_LOOP(i, MIN(ARRAY_COUNT(lu->recs), 256u)) {
        if (*count >= max) return;
        dooUnit_t const *u = &((unitsFile_t const *)ed.doc.place[LAYER_UNITS])->units[i];
        char nm[32];
        snprintf(nm, sizeof(nm), "%.4s (P%u)", (char const *)&u->id, u->player + 1);
        int32_t const s = Edp_FuzzyScore(query, nm);
        if (s < 0) continue;
        edpPaletteHit_t *h = &out[(*count)++];
        snprintf(h->category, sizeof(h->category), "Unit"), snprintf(h->label, sizeof(h->label), "%s", nm);
        snprintf(h->detail, sizeof(h->detail), "#%u", i);
        h->score = s, h->run = Ed_WsPickHit, h->user = NULL, h->index = ((uint32_t)LAYER_UNITS << 24) | i;
    }
}

static void Ed_WsRegisterCommands(void) {
    static edpCmd_t const cmds[] = {
        { "ws.terrain", "Workspace", "Terrain Workspace", 0, 0, false, Ed_WsCmdPreset, NULL, NULL, (void *)EDP_WS_TERRAIN },
        { "ws.objects", "Workspace", "Object Editor Workspace", 0, 0, false, Ed_WsCmdPreset, Ed_WsCanObj, NULL, (void *)EDP_WS_OBJECTS },
        { "ws.triggers", "Workspace", "Trigger & Script Workspace", 0, 0, false, Ed_WsCmdPreset, Ed_WsHasMap, NULL, (void *)EDP_WS_TRIGGERS },
        { "ws.assets", "Workspace", "Assets & Imports Workspace", 0, 0, false, Ed_WsCmdPreset, Ed_WsHasMap, NULL, (void *)EDP_WS_ASSETS },
        { "view.theme", "Appearance", "Toggle Dark / Light Theme", 0, 0, false, Ed_WsCmdTheme },
        { "dock.left", "View", "Toggle Left Dock (Outliner)", 0, 0, false, Ed_WsCmdDock, NULL, NULL, (void *)EDP_SLOT_LEFT },
        { "dock.right", "View", "Toggle Right Dock (Tools / Inspector)", 0, 0, false, Ed_WsCmdDock, NULL, NULL, (void *)EDP_SLOT_RIGHT },
        { "dock.bottom", "View", "Toggle Console Drawer", SDLK_BACKQUOTE, KMOD_CTRL, false, Ed_WsCmdDock, NULL, NULL, (void *)EDP_SLOT_BOTTOM },
        { "panel.inspector", "View", "Focus Selection Inspector", SDLK_i, KMOD_CTRL, false, Ed_WsCmdPanel, Ed_WsHasMap, NULL, (void *)"wc3.inspector" },
        { "panel.palette", "View", "Focus Tool Palette", 0, 0, false, Ed_WsCmdPanel, Ed_WsHasMap, NULL, (void *)"wc3.palette" },
        { "panel.outliner", "View", "Focus Scene Outliner", 0, 0, false, Ed_WsCmdPanel, Ed_WsHasMap, NULL, (void *)"wc3.outliner" },
        { "file.new", "File", "New Map", 0, 0, false, Ed_WsCmdNew },
        { "file.save", "File", "Save Map", 0, 0, false, Ed_WsCmdSave, Ed_WsHasMap },
        { "file.test", "File", "Test Map", 0, 0, false, Ed_WsCmdTest, Ed_WsHasMap },
        { "file.validate", "Script", "Validate Map Script (JASS)", 0, 0, false, Ed_WsCmdValidate, Ed_WsHasScript },
        { "edit.undo", "Edit", "Undo", 0, 0, false, Ed_WsCmdUndo, Ed_WsCanUndo },
        { "edit.redo", "Edit", "Redo", 0, 0, false, Ed_WsCmdRedo, Ed_WsCanRedo },
        { "edit.delete", "Edit", "Delete Selection", 0, 0, false, Ed_WsCmdDel, Ed_WsHasSel },
        { "edit.select_all", "Edit", "Select All", 0, 0, false, Ed_WsCmdSelAll, Ed_WsHasMap },
        { "edit.focus", "View", "Focus Camera on Selection", 0, 0, false, Ed_WsCmdViewSel, Ed_WsHasSel },
        { "view.entire_map", "View", "View Entire Map", 0, 0, false, Ed_WsCmdViewAll, Ed_WsHasMap },
        { "layer.terrain", "Layer", "Terrain Palette", 0, 0, false, Ed_WsCmdLayer, Ed_WsHasMap, NULL, (void *)PALETTE_TERRAIN },
        { "layer.doodads", "Layer", "Doodad Palette", 0, 0, false, Ed_WsCmdLayer, Ed_WsHasMap, NULL, (void *)PALETTE_DOODADS },
        { "layer.units", "Layer", "Unit Palette", 0, 0, false, Ed_WsCmdLayer, Ed_WsHasMap, NULL, (void *)PALETTE_UNITS },
        { "layer.regions", "Layer", "Region Palette", 0, 0, false, Ed_WsCmdLayer, Ed_WsHasMap, NULL, (void *)PALETTE_REGIONS },
        { "layer.cameras", "Layer", "Camera Palette", 0, 0, false, Ed_WsCmdLayer, Ed_WsHasMap, NULL, (void *)PALETTE_CAMERAS },
        { "module.objects", "Module", "Open Object Editor", 0, 0, false, Ed_WsCmdObj, Ed_WsCanObj },
        { "module.triggers", "Module", "Open Trigger Editor", 0, 0, false, Ed_WsCmdTrig, Ed_WsHasMap },
        { "module.sounds", "Module", "Open Sound Editor", 0, 0, false, Ed_WsCmdSound, Ed_WsHasMap },
        { "module.imports", "Module", "Open Import Manager", 0, 0, false, Ed_WsCmdImport, Ed_WsHasMap },
        { "scenario.props", "Scenario", "Map Properties", 0, 0, false, Ed_WsCmdProps, Ed_WsHasProps },
        { "scenario.players", "Scenario", "Players & Forces", 0, 0, false, Ed_WsCmdScen, Ed_WsHasProps },
        { "adv.tileset", "Advanced", "Modify Tileset", 0, 0, false, Ed_WsCmdTileset, Ed_WsHasMap },
    };
    FOR_LOOP(i, sizeof(cmds) / sizeof(*cmds)) Edp_CmdRegister(&cmds[i]);
    Edp_PaletteRegisterProvider(&(edpPaletteProvider_t){ .name = "Scene", .search = Ed_WsSearchScene });
}

void Ed_WorkspaceInit(void) {
    memset(&edw, 0, sizeof(edw));
    Edp_ThemeSetByName(ed.ei.CvarString("ed_theme", "dark"));
    Edp_ThemeApply(ed.nk);
    Edp_CmdInit();
    Edp_ToastInit();
    Edp_DockInit(&edw.dock);
    Ed_ConsoleInit();
    Ed_OutlinerInit();
    Ed_InspectorInit();
    Ed_TabsInit();
    Edp_PanelRegister(&edw.dock, &(edpPanel_t){
        .id = "wc3.outliner", .title = "Outliner", .slot = EDP_SLOT_LEFT, .order = 0, .open = true,
        .visible = Ed_WsHasMap, .draw = Ed_WsDrawLeft,
    });
    Edp_PanelRegister(&edw.dock, &(edpPanel_t){
        .id = "wc3.palette", .title = "Palette", .slot = EDP_SLOT_RIGHT, .order = 0, .open = true,
        .visible = Ed_WsHasMap, .draw = Ed_WsDrawPaletteSlot,
    });
    Edp_PanelRegister(&edw.dock, &(edpPanel_t){
        .id = "wc3.inspector", .title = "Inspector", .slot = EDP_SLOT_RIGHT, .order = 1, .open = true,
        .visible = Ed_WsHasMap, .draw = Ed_InspectorPanelDraw,
    });
    Edp_PanelRegister(&edw.dock, &(edpPanel_t){
        .id = "wc3.console", .title = "Console", .slot = EDP_SLOT_BOTTOM, .order = 0, .open = true,
        .draw = Ed_ConsolePanelDraw,
    });
    Ed_TrigRefsRegister(&edw.dock);
    Ed_WsRegisterCommands();
    edw.initialized = true;
}

void Ed_WorkspaceShutdown(void) {
    Ed_TabsShutdown();
    Edp_DockShutdown(&edw.dock);
    Edp_CmdShutdown();
    memset(&edw, 0, sizeof(edw));
}

/* Nuklear's style tables take the theme at the next frame's start (Ed_WorkspaceBeginFrame), not here: a click on the
 * top bar's toggle runs inside the bar's pushed window styles, whose pops put the old theme's background back, which
 * left every docked panel dark in the light theme. */
void Ed_WorkspaceToggleTheme(void) {
    Edp_ThemeToggle();
    edw.restyle = true;
    char cmd[64];
    snprintf(cmd, sizeof(cmd), "set ed_theme %s\n", Edp_Theme()->name);
    ed.ei.InsertText(cmd);
    Edp_Toast(EDP_TOAST_INFO, Edp_ThemeId() == EDP_THEME_DARK ? "Switched to Dark theme" : "Switched to Light theme");
}

void Ed_WorkspaceApplyPreset(edpWorkspace_t ws) {
    Edp_DockApplyPreset(&edw.dock, ws);
    if (ws == EDP_WS_TERRAIN) {
        if (Ed_ScriptShown()) Ed_CmdCloseModule();
        edoe.open = false;
        Edp_PanelActivate(&edw.dock, "wc3.palette");
    } else if (ws == EDP_WS_OBJECTS && Ed_ObjCan()) {
        if (Ed_ScriptShown()) Ed_CmdCloseModule();
        Ed_ObjOpen();
    } else if (ws == EDP_WS_TRIGGERS && ed.doc.open) {
        edoe.open = false;
        if (!Ed_ScriptShown()) Ed_CmdScriptsToggle();
    } else if (ws == EDP_WS_ASSETS && ed.doc.open) {
        if (Ed_ScriptShown()) Ed_CmdCloseModule();
        edoe.open = false;
        Ed_ImportOpen();
    }
}

bool Ed_WorkspaceEvent(SDL_Event const *e) {
    if (!edw.initialized) return false;
    if (Edp_PaletteIsOpen()) return Edp_PaletteEvent(e) || e->type == SDL_KEYDOWN;
    if (ed.dialog != DLG_NONE) return false;
    return Edp_CmdDispatch(e, Ed_ScriptTyping());
}

void Ed_WorkspaceBeginFrame(uint32_t msec) {
    if (edw.restyle) Edp_ThemeApply(ed.nk), ed.nk->style.button.rounding = EDP_RADIUS_SM, edw.restyle = false;
    Edp_ToastTick(msec);
    Edp_DockCompute(&edw.dock, (float)ed.window.width, (float)ed.window.height);
    if (ed.dialog == DLG_NONE && !Edp_PaletteIsOpen())
        Edp_DockHandleSplitters(&edw.dock, ed.nk, (float)ed.window.width, (float)ed.window.height);
    edw.palette_drawn = false;
}

void Ed_WorkspaceDrawChrome(void) {
    bool const lock = ed.dialog != DLG_NONE || Edp_PaletteIsOpen();
    Ed_TabsDrawBar(ed.nk, edw.dock.rects.doc_tabs, lock);
}

void Ed_WorkspaceDrawDocks(void) {
    bool const lock = ed.dialog != DLG_NONE || Edp_PaletteIsOpen();
    Edp_DockDrawSlot(&edw.dock, ed.nk, EDP_SLOT_LEFT, lock);
    Edp_DockDrawSlot(&edw.dock, ed.nk, EDP_SLOT_RIGHT, lock);
    Edp_DockDrawSlot(&edw.dock, ed.nk, EDP_SLOT_BOTTOM, lock);
    Edp_DockDrawSplitters(&edw.dock, ed.nk);
}

void Ed_WorkspaceDrawOverlays(void) {
    if (ed.dialog == DLG_NONE) Edp_ToastDraw(ed.nk, (float)ed.window.width, (float)ed.window.height);
    Edp_PaletteDraw(ed.nk, (float)ed.window.width, (float)ed.window.height);
}

struct nk_rect Ed_WorkspaceCenterRect(void) {
    float const y = edw.dock.rects.center.y > 0.0f ? edw.dock.rects.center.y : EDP_BAR_H + EDP_TABBAR_H + EDP_TOOLBAR_H;
    float const h = edw.dock.rects.center.h > 0.0f ? edw.dock.rects.center.h : MAX(0.0f, (float)ed.window.height - y - EDP_STATUS_H);
    return nk_rect(0.0f, y, (float)ed.window.width, h);
}

struct nk_rect Ed_WorkspacePaletteRect(float min_w, float pref_h) {
    if (edw.palette_drawn && edw.palette_bounds.w > 0 && edw.palette_bounds.h > 0) {
        /* the palette is the dock's panel, as Unity's and Unreal's are: the whole column and height, so no strip of
         * the viewport shows beside or below it; only a palette wider than the column reaches out to its left */
        float const w = MAX(min_w, edw.palette_bounds.w);
        return nk_rect(edw.palette_bounds.x + edw.palette_bounds.w - w, edw.palette_bounds.y, w, edw.palette_bounds.h);
    }
    float const y = edw.dock.rects.center.y;
    return nk_rect((float)ed.window.width - min_w, y, min_w, pref_h);
}

struct nk_rect Ed_WorkspaceMinimapRect(float w, float h) {
    if (edw.dock.left_open && edw.dock.rects.left.w > 0) {
        float const top = edw.dock.rects.left.y + EDP_TABBAR_H;
        float const avail_h = MAX(0.0f, edw.dock.rects.left.y + edw.dock.rects.left.h - top);
        float const mh = MIN(h, avail_h);
        /* the dock's whole width, so no sliver of the viewport shows beside it; the picture centres itself */
        return nk_rect(edw.dock.rects.left.x, edw.dock.rects.left.y + edw.dock.rects.left.h - mh, edw.dock.rects.left.w, mh);
    }
    return nk_rect(0, (float)ed.window.height - EDP_STATUS_H - h, w, h);
}
