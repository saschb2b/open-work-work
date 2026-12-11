/*
 * edp_dock.h - dockable workspace split-tree, panel registry, resizable splitters and workspace presets for the
 * game-neutral editor platform (editor/). Replaces fixed-pixel floating panels and full-screen covering windows with
 * collapsible Left/Right/Bottom docks and a Center tabbed host (3D Viewport + docked sub-editor modules).
 */
#ifndef edp_dock_h
#define edp_dock_h

#include <SDL2/SDL.h>
#include "editor/edp_nk.h"
#include "common/shared.h"

#define EDP_MAX_PANELS 32        // maximum registered panels across all dock slots
#define EDP_PANEL_ID_MAX 48      // bytes; stable panel identifier ("wc3.inspector", "wc3.outliner")
#define EDP_PANEL_TITLE_MAX 96   // bytes; localized panel tab title
#define EDP_LEFT_DEFAULT 220.0f  // pixels; initial Left dock width (fits Outliner + 180px Minimap cleanly)
#define EDP_RIGHT_DEFAULT 220.0f // pixels; initial Right dock width (fits Palette + Inspector with generous viewport)
#define EDP_BOTTOM_DEFAULT 180.0f // pixels; initial Bottom drawer height
#define EDP_DOCK_MIN_W 180.0f    // pixels; minimum width of a side dock when open
#define EDP_DOCK_MAX_W 480.0f    // pixels; maximum width of a side dock
#define EDP_DOCK_MIN_H 110.0f    // pixels; minimum height of the bottom drawer when open
#define EDP_DOCK_MAX_H 380.0f    // pixels; maximum height of the bottom drawer
#define EDP_CENTER_MIN_W 260.0f  // pixels; guaranteed minimum width for the center viewport/tab host
#define EDP_CENTER_MIN_H 180.0f  // pixels; guaranteed minimum height for the center viewport/tab host

typedef enum {
    EDP_SLOT_LEFT,
    EDP_SLOT_RIGHT,
    EDP_SLOT_BOTTOM,
    EDP_SLOT_CENTER,
    EDP_SLOT_COUNT
} edpSlot_t;

typedef enum {
    EDP_WS_TERRAIN,
    EDP_WS_OBJECTS,
    EDP_WS_TRIGGERS,
    EDP_WS_ASSETS,
    EDP_WS_COUNT
} edpWorkspace_t;

typedef struct edpPanel_s edpPanel_t;

struct edpPanel_s {
    char id[EDP_PANEL_ID_MAX];
    char title[EDP_PANEL_TITLE_MAX];
    edpSlot_t slot;
    int32_t order;
    bool open;       /* currently available in its slot's tab bar */
    bool closable;   /* center sub-editors can be closed; primary viewport cannot */
    bool (*visible)(void *user); /* optional predicate (e.g. only when a document is open) */
    void (*draw)(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds);
    bool (*shortcut)(edpPanel_t *panel, SDL_Event const *e); /* optional panel-local shortcut handler */
    void *user;
};

/* Computed pixel rectangles for every workspace region on the current frame. */
typedef struct {
    struct nk_rect menu;
    struct nk_rect doc_tabs;
    struct nk_rect toolbar;
    struct nk_rect left;
    struct nk_rect right;
    struct nk_rect bottom;
    struct nk_rect center;
    struct nk_rect status;
    struct nk_rect split_left;
    struct nk_rect split_right;
    struct nk_rect split_bottom;
} edpLayoutRects_t;

typedef struct {
    edpWorkspace_t preset;
    float left_w, right_w, bottom_h;
    bool left_open, right_open, bottom_open;
    bool show_doc_tabs;
    char active[EDP_SLOT_COUNT][EDP_PANEL_ID_MAX];
    edpPanel_t panels[EDP_MAX_PANELS];
    uint32_t num_panels;
    edpLayoutRects_t rects;
    int32_t drag_split; /* 0: none, 1: left, 2: right, 3: bottom */
} edpDock_t;

void Edp_DockInit(edpDock_t *d);
void Edp_DockShutdown(edpDock_t *d);
bool Edp_PanelRegister(edpDock_t *d, edpPanel_t const *panel);
edpPanel_t *Edp_PanelFind(edpDock_t *d, cstring_t id);
void Edp_PanelActivate(edpDock_t *d, cstring_t id);
void Edp_PanelClose(edpDock_t *d, cstring_t id);
bool Edp_PanelIsActive(edpDock_t const *d, cstring_t id);
void Edp_DockSetOpen(edpDock_t *d, edpSlot_t slot, bool open);
void Edp_DockToggle(edpDock_t *d, edpSlot_t slot);
void Edp_DockApplyPreset(edpDock_t *d, edpWorkspace_t ws);
cstring_t Edp_WorkspaceName(edpWorkspace_t ws);
void Edp_DockCompute(edpDock_t *d, float win_w, float win_h);
void Edp_DockHandleSplitters(edpDock_t *d, struct nk_context *nk, float win_w, float win_h);
void Edp_DockDrawSlot(edpDock_t *d, struct nk_context *nk, edpSlot_t slot, bool modal_lock);
void Edp_DockDrawSplitters(edpDock_t const *d, struct nk_context *nk);
bool Edp_DockCenterIsViewport(edpDock_t const *d, cstring_t viewport_id);

#endif
