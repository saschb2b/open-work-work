/*
 * cl_launcher.h - the launcher every start shows (docs/first-run-setup.md), in two halves: the page with Play, the
 * edition, updates, news and settings (cl_launcher.c), and the Warcraft III install chooser together with the look
 * both draw with (cl_setup.c). Engine code: it names no game rule.
 */
#ifndef cl_launcher_h
#define cl_launcher_h

#include <SDL2/SDL.h>

#include "client/client.h"
#include "client/cl_update.h"
#include "common/wc3data.h"

/* The window's measures and fonts, set from the window each frame by CL_SetupLayout. Sizes are FDF units (screen
 * height 0.6), as in the game's own menus. */
typedef struct {
    font_t *big, *title, *heading, *body, *small;
    uint32_t font_height; /* window height the fonts were made for */
    float px;             /* FDF units per window pixel */
    float k;              /* text-scene units per FDF unit */
    float wf, ox;         /* window width in FDF units; left edge of the centred 0.8-wide canvas */
    bool have_controller; /* a controller is connected or was used: the footer names its buttons */
} launcherLook_t;

/* The glue panels CL_SetupPanel draws (DialogWar3.fdf, ListBoxWar3.fdf, StandardTemplates.fdf). */
enum { PANEL_DIALOG, PANEL_BOX, PANEL_BUTTON, PANEL_BUTTON_OFF, PANEL_BUTTON_DOWN, NUM_PANELS };
/* CL_SetupButton's state: SB_ON enabled, SB_FOCUS keyboard/controller focus, SB_HOVER mouse-over, SB_DOWN chosen
 * (an edition), SB_BIG the large label of Play. */
enum { SB_ON = 1 << 0, SB_FOCUS = 1 << 1, SB_HOVER = 1 << 2, SB_DOWN = 1 << 3, SB_BIG = 1 << 4 };

/* What the install chooser has to say to the launcher (CL_SetupState). */
typedef enum {
    SETUP_CLOSED, /* the launcher page has the window */
    SETUP_OPEN,   /* the chooser (or its folder browser) has it */
    SETUP_CHOSEN, /* the player chose an install; reported once, and the chooser is closed */
    SETUP_QUIT,   /* Quit with no install to go back to */
} setupState_t;

/* The update row of the launcher page for one updater state (CL_LauncherUpdateView). */
typedef enum { LU_NONE, LU_CHECK, LU_INSTALL, LU_RESTART, LU_RELEASES } launcherUpdateAction_t;
typedef struct {
    char text[288];
    cstring_t button;
    launcherUpdateAction_t action; /* LU_NONE: the button is off */
    float progress;                /* 0..1 while downloading, else below 0 */
} launcherUpdateView_t;

/* One line or paragraph of text in FDF units (CL_SetupText): w is the width it fits or wraps in. */
typedef struct {
    font_t const *font;
    cstring_t text;
    float x, y, w;
    color32_t color;
    uiFontJustificationH_t align;
    bool wrap;
} setupText_t;

extern launcherLook_t look;
extern color32_t const SETUP_YELLOW, SETUP_WHITE, SETUP_GREY, SETUP_OFF, SETUP_RED;

/* cl_setup.c: the look */
bool CL_SetupLayout(size2_t window);
void CL_SceneFDF(void);
void CL_SetupBackground(float W, float H);
void CL_SkinLoad(wc3Data_t const *source);
void CL_SkinEdition(bool tft);
void CL_SkinUnload(void);
float CL_SetupText(setupText_t const *text);
float CL_SetupMeasure(font_t const *font, cstring_t text, float w);
cstring_t CL_SetupFit(font_t const *font, cstring_t text, float w, string_t out, size_t out_size);
void CL_SetupFill(float x, float y, float w, float h, color32_t color);
void CL_SetupPanel(rect_t const *r, int panel);
void CL_SetupHighlight(rect_t const *r, bool focus);
void CL_SetupButton(rect_t const *r, cstring_t label, uint32_t state);
bool CL_SetupInside(rect_t const *r, float x, float y);
void CL_SetupFooter(float W, cstring_t controller, cstring_t keyboard);
bool CL_SetupGameMode(void);

/* cl_setup.c: the install chooser */
void CL_SetupOpen(cstring_t problem, bool can_back);
void CL_SetupClose(void);
bool CL_SetupDrawPage(float W);
bool CL_SetupEvent(SDL_Event const *event);
setupState_t CL_SetupState(wc3Data_t *chosen);
bool CL_SetupProbeFolder(cstring_t path, wc3Data_t *out, string_t notice, size_t size);
void CL_SetupUseFolder(cstring_t path);
void CL_SetupRescan(void);

/* cl_launcher.c */
void CL_LauncherUpdateView(updateStatus_t const *status, launcherUpdateView_t *out);
bool CL_LauncherDirectArg(cstring_t arg);
void CL_LauncherEvent(SDL_Event const *event); /* one event of its window, as CL_LauncherFrame polls them */

#endif
