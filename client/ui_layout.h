/*
 * ui_layout.h — Server-authored layout system header.
 *
 * This header provides only what the layout draw system needs:
 * layout frames (uiFrame_t const *), renderer, player state, and constants.
 * It does NOT include FDF types (FRAMEDEF, uiFrameDef_s, etc.).
 */
#ifndef ui_layout_h
#define ui_layout_h

#include "common/shared.h"
#include "client/client.h"
#include "client/menu.h"
#include "client/model_matrix.h"

/* Layout frame draw function pointer */
typedef void (*layoutDrawFunc_t)(uiFrame_t const *frame, rect_t const *screen);

/* One mouse event for the authored layout; mods are the KEY_MOD_* bits held with it, which a command button's order
 * turns into words (CL_OrderModifierWords). */
typedef struct {
    menuMouseEvent_t event;
    int x, y;
    int32_t param;
    uint32_t mods;
} layoutMouseEvent_t;

/* Layout system functions (implemented in cl_unit_layout.c) */
void SCR_SetLayoutLayer(uint32_t layer, handle_t data);
void SCR_ClearLayoutLayer(uint32_t layer);
void SCR_ReleaseLayoutCameraEvents(uint32_t layer);
void SCR_ReleaseWindowCameraEvents(uintptr_t window_namespace);
void SCR_SetLayoutRoot(rect_t const *root);
rect_t SCR_LayoutSceneRect(void);
float SCR_UICanvasWidth(void);
vec2_t SCR_ScreenToUI(int x, int y);
bool SCR_LayoutFrameHasClickCommand(uiFrame_t const *frame);
void SCR_LayoutSendFrameCommand(uiFrame_t const *frame);
void SCR_LayoutSetPointer(handle_t layout, uint32_t number, bool down);
void SCR_LayoutPrepare(handle_t layout, rect_t const *root);
void SCR_WindowPrepare(handle_t layout, rect_t const *root);
void SCR_WindowSetCameraNamespace(uintptr_t window_namespace);
bool SCR_WindowLayoutIsCurrent(handle_t layout);
void SCR_LayoutDrawOverlay(handle_t layout);
bool SCR_LayoutHitTest(int x, int y);
bool SCR_LayoutFrameRowsVisible(uiFrame_t const *frame);
void SCR_LayoutPlaceFrame(uiFrame_t const *frame, rect_t const *rect);
void SCR_LayoutDrawFrame(uiFrame_t const *frame);
/* X in UI canvas units; returns nearest editable text byte offset. */
uint32_t SCR_LayoutEditCaretAt(uiFrame_t const *edit_frame, cstring_t value, float x);
bool SCR_LayoutModalActive(void);
void SCR_LayoutClampSelectionRect(rect_t *rect);
void SCR_DrawWorldMask(void);
void SCR_DrawLayout(void);
void SCR_DrawLoadingLayout(void);
bool SCR_LayoutMouseEvent(layoutMouseEvent_t const *event);
void SCR_RefreshLayoutHover(void);
bool SCR_LayoutScrollTextAreaAt(handle_t layout, vec2_t const *point, int wheel_y);
float SCR_LayoutTextAreaMaxScroll(uiFrame_t const *frame);
bool SCR_LayoutKeyEvent(int key, uint32_t mods);
/* Quick Cast (cl_quick_cast.c): a command button hotkey's prefix with the cursor's target, and its key's release. */
cstring_t CL_QuickCastPrefix(int key);
void CL_QuickCastRelease(int key, uint32_t mods);
bool CL_TraceClick(float x, float y, uint32_t *number); /* what a click there takes, the armed command heeded */
cstring_t CL_OrderModifierWords(uint32_t mods);
cstring_t CL_TooltipText(cstring_t text, bool details);
cstring_t CL_OptionText(cstring_t text);
rect_t CL_BriefTooltipRect(rect_t const *source, vec2_t size, vec2_t canvas);

/* Gamepad presentation reuses server-authored command frames and modal hit targets. */
keyCode_t CL_GamepadSlotKey(int slot, bool *sony);
void SCR_GamepadPressSlot(int slot);
void SCR_GamepadBeginUIFrame(void);
void SCR_ShowLocalNotification(cstring_t text);
void SCR_GamepadRadialOpen(void);
void SCR_GamepadRadialSetAxis(float x, float y);
void SCR_GamepadRadialNextPage(void);
void SCR_GamepadRadialRelease(void);
bool SCR_GamepadRadialSecondaryClick(void);
void SCR_GamepadRadialCancel(void);
bool SCR_GamepadRadialActive(void);
bool SCR_GamepadNavigate(int direction, vec2_t from, vec2_t *to);
void SCR_GamepadSelectionCircle(vec2_t center, float radius, bool visible);
uint32_t SCR_GamepadFocusedSubgroup(uint32_t *entities, uint32_t capacity);
bool SCR_GamepadStatusPanelCursor(vec2_t *position);
bool SCR_GamepadStatusPanelMove(int direction, vec2_t *position);
bool SCR_GamepadBuildQueueCursor(vec2_t *position);
bool SCR_GamepadBuildQueueMove(int direction, vec2_t *position);


#endif /* ui_layout_h */
