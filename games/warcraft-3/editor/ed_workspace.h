/*
 * ed_workspace.h - WC3 editor bridge to the game-neutral editor/ platform (ed_workspace.c).
 * Owns the dockable workspace (edpDock_t), panel registration, workspace presets (Terrain, Objects, Triggers, Assets),
 * theme switching, Command Registry and Command Palette (Ctrl+K) with WC3 scene search.
 */
#ifndef ed_workspace_h
#define ed_workspace_h

#include "editor/edp.h"
#include "ed_local.h"

void Ed_WorkspaceInit(void);
void Ed_WorkspaceShutdown(void);
bool Ed_WorkspaceEvent(SDL_Event const *e);
void Ed_WorkspaceBeginFrame(uint32_t msec);
void Ed_WorkspaceDrawChrome(void);
void Ed_WorkspaceDrawDocks(void);
void Ed_WorkspaceDrawOverlays(void);
void Ed_WorkspaceApplyPreset(edpWorkspace_t ws);
void Ed_WorkspaceToggleTheme(void);
void Ed_WorkspaceActivatePanel(cstring_t id);
edpDock_t *Ed_WorkspaceDock(void);
struct nk_rect Ed_WorkspaceCenterRect(void);
struct nk_rect Ed_WorkspacePaletteRect(float min_w, float pref_h);
struct nk_rect Ed_WorkspaceMinimapRect(float w, float h);
bool Ed_WorkspacePaletteActive(void);
void Ed_WorkspaceShowPalette(void);
void Ed_WorkspaceShowInspector(void);

#endif
