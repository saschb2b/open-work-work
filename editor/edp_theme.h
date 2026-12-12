/*
 * edp_theme.h - design tokens and dark/light themes for the generalized editor platform (editor/).
 * Surfaces mirror the launcher's obsidian dark-glass visual language (client/cl_launcher_draw.c) alongside a crisp
 * modern light theme, both driven through semantic color and geometry tokens rather than hardcoded widget RGBs.
 */
#ifndef edp_theme_h
#define edp_theme_h

#include "editor/edp_nk.h"
#include "common/shared.h"

#define EDP_FONT_BODY 13.0f    // pixels; primary UI label, field and list text height
#define EDP_FONT_TITLE 14.0f   // pixels; panel header and dialog title text height
#define EDP_FONT_SMALL 11.5f   // pixels; badge, keybinding chip and status metadata height
#define EDP_BAR_H 28.0f        // pixels; top menu/workspace bar height
#define EDP_TABBAR_H 28.0f     // pixels; document tab strip and dock tab bar height
#define EDP_TOOLBAR_H 34.0f    // pixels; primary action toolbar height
#define EDP_STATUS_H 24.0f     // pixels; bottom status bar height
#define EDP_SPLITTER_W 5.0f    // pixels; draggable dock resize handle width
#define EDP_ROW_H 24.0f        // pixels; standard inspector row and list item height
#define EDP_RADIUS_SM 3.0f     // pixels; rounding for buttons, inputs and badges
#define EDP_RADIUS_MD 5.0f     // pixels; rounding for cards, floating popups and modals

typedef enum {
    EDP_THEME_DARK,
    EDP_THEME_LIGHT,
    EDP_THEME_COUNT
} edpThemeId_t;

/* Semantic palette tokens consumed by every editor panel, inspector widget and dialog. */
typedef struct {
    edpThemeId_t id;
    cstring_t name;
    struct nk_color chrome;        /* top bar, tab strip, status bar background */
    struct nk_color surface;       /* primary docked panel and dialog background */
    struct nk_color surface_alt;   /* toolbar, section headers, secondary chrome */
    struct nk_color well;          /* recessed text fields, search boxes, list wells */
    struct nk_color raised;        /* interactive button/pill idle surface */
    struct nk_color raised_hover;  /* interactive button/pill hover surface */
    struct nk_color raised_active; /* interactive button/pill pressed surface */
    struct nk_color border;        /* primary panel and control border */
    struct nk_color border_subtle; /* hairline dividers between rows and tabs */
    struct nk_color text;          /* primary readable text */
    struct nk_color text_muted;    /* secondary labels, keybinding hints, metadata */
    struct nk_color text_disabled; /* inactive menu items and unavailable controls */
    struct nk_color accent;        /* primary selection, active tab indicator, focus */
    struct nk_color accent_hover;  /* hover state on accented primary actions */
    struct nk_color accent_subtle; /* translucent selection fill for rows and active pills */
    struct nk_color success;       /* positive status indicator */
    struct nk_color warning;       /* unsaved/attention indicator */
    struct nk_color danger;        /* destructive action and error indicator */
    struct nk_color scrim;         /* translucent backdrop behind modal dialogs */
    float icon_lift;               /* 0..1; how far the device lifts the lightness of icons drawn dark on a light bar
                                    * (a domain marks them as line art), so they read on this theme's surfaces */
} edpTheme_t;

edpTheme_t const *Edp_Theme(void);
edpThemeId_t Edp_ThemeId(void);
void Edp_ThemeSet(edpThemeId_t id);
void Edp_ThemeSetByName(cstring_t name);
void Edp_ThemeToggle(void);
void Edp_ThemeSetAccent(struct nk_color accent);
void Edp_ThemeApply(struct nk_context *nk);
struct nk_color Edp_ColorMix(struct nk_color a, struct nk_color b, float t);
struct nk_color Edp_ColorAlpha(struct nk_color c, uint8_t a);

#endif
