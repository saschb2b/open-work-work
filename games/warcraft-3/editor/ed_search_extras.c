/* The palette's map texts, settings, grid and brushes. Read the loaded map and its live palette, including
 * tileset-specific tools, without adding map-dependent entries to the global command registry. */
#include "ed_search.h"
#include "ed_ai.h"
#include "ed_grid.h"
#include "ed_props.h"
#include "ed_workspace.h"
#include <stdio.h>
#include <string.h>

/* Search terms for the five existing Map Properties pages. */
static struct {
    cstring_t label;
    void (*open)(void);
} const ed_settings[] = {
    { "Map Name, Author, Description and Suggested Players", Ed_CmdMapDescription },
    { "Map Options", Ed_CmdMapOptions },
    { "Map Size and Camera Bounds", Ed_CmdMapSize },
    { "Map Loading Screen", Ed_CmdLoadScreen },
    { "Map Prologue", Ed_CmdPrologue },
};

static void Ed_SearchSetting(void *user, uint32_t i) { (void)user, ed_settings[i].open(); }
static void Ed_SearchGrid(void *user, uint32_t i) { (void)user, Ed_GridChoose((edGrid_t)i); }

static void Ed_SearchTool(void *user, uint32_t i) {
    edPalSection_t p = (edPalSection_t)(uintptr_t)user;
    if (i < ed.pal[p].count) Ed_SearchBrush(p, i);
}

/* The row previews one line, but Enter copies the entire original, including line endings. */
static void Ed_SearchCopy(void *user, uint32_t i) {
    wtsFile_t const *wts = Ed_AIWts();
    (void)user;
    if (!wts || i >= ARRAY_COUNT(wts->strings)) return;
    if (SDL_SetClipboardText(wts->strings[i].text)) {
        fprintf(stderr, "editor: cannot copy map text: %s\n", SDL_GetError());
        Edp_Toast(EDP_TOAST_ERROR, "Could not copy map text");
    } else Edp_Toast(EDP_TOAST_SUCCESS, "Map text copied");
}

static void Ed_SearchTexts(edSearchResults_t *results, cstring_t query) {
    wtsFile_t const *wts = Ed_AIWts();
    FOR_LOOP(i, wts ? ARRAY_COUNT(wts->strings) : 0) {
        wtsString_t const *s = &wts->strings[i];
        if (!s->text || !*s->text) continue;
        edpPaletteHit_t h = { .category = "Map text", .run = Ed_SearchCopy, .index = i,
                              .icon = EDP_ICON_TEXT, .tint = Edp_Theme()->warning };
        snprintf(h.detail, sizeof(h.detail), "TRIGSTR_%03u", s->id);
        h.score = MAX(Edp_FuzzyScore(query, s->text), Edp_FuzzyScore(query, h.detail));
        if (h.score < 0) continue;
        snprintf(h.label, sizeof(h.label), "%s", s->text);
        for (char *p = h.label; *p; p++) if (*p == '\r' || *p == '\n') *p = ' ';
        snprintf(h.detail, sizeof(h.detail), "Copy #%u", s->id);
        Edp_PaletteAddHit(results->hits, results->count, results->max, &h);
    }
}

void Ed_SearchExtras(edSearchResults_t *results, cstring_t query) {
    Ed_SearchTexts(results, query);
    edpPaletteHit_t h = { .category = "Setting", .run = Ed_SearchSetting, .icon = EDP_ICON_FIELD };
    if (Ed_HasProps()) {
        FOR_LOOP(i, sizeof(ed_settings) / sizeof(*ed_settings)) {
            snprintf(h.label, sizeof(h.label), "%s", ed_settings[i].label);
            h.index = i, h.score = Edp_FuzzyScore(query, h.label);
            if (h.score >= 0) Edp_PaletteAddHit(results->hits, results->count, results->max, &h);
        }
    }
    h = (edpPaletteHit_t){ .category = "Command", .run = Ed_SearchGrid };
    FOR_LOOP(i, GRID_COUNT) {
        snprintf(h.label, sizeof(h.label), "Grid: %.120s", Ed_GridName(i));
        h.index = i, h.score = Edp_FuzzyScore(query, h.label);
        if (h.score >= 0) Edp_PaletteAddHit(results->hits, results->count, results->max, &h);
    }
    h.run = Ed_SearchTool;
    FOR_LOOP(p, PAL_REGION) {
        if ((p == PAL_SIZE_CIRCLE || p == PAL_SIZE_SQUARE) && p != PAL_SIZE_CIRCLE + ed.brush.shape) continue;
        FOR_LOOP(i, ed.pal[p].count) {
            snprintf(h.label, sizeof(h.label), "Brush: %.119s", ed.pal[p].rows[i].text);
            h.user = (void *)(uintptr_t)p, h.index = i, h.score = Edp_FuzzyScore(query, h.label);
            if (h.score >= 0) Edp_PaletteAddHit(results->hits, results->count, results->max, &h);
        }
    }
}
