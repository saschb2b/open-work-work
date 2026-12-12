/*
 * ed_context.c - what the user points the AI at (ed_context.h, docs/editor/agent-panel.md), after Unity's AI
 * Assistant, which takes the selection as the prompt's context. ed_context replies the selected doodads and units by
 * creation number (a selected region by creation number, a camera by index) and the view's middle, the point the
 * user looks at. Pin in the Agent panel keeps them, so the user can go on clicking while the AI works from the pin.
 */
#include "ed_context.h"
#include "ed_ai.h"
#include "ed_changes.h"
#include "ed_select.h"
#include <string.h>

#define ED_CONTEXT_PIN "Pin selection"
#define ED_CONTEXT_UNPIN "Unpin"

/* A context: per layer how many records, the first ED_CONTEXT_REFS of their creation numbers (cameras: indices), and
 * the view's middle. */
typedef struct {
    uint32_t count[LAYER_COUNT], refs[LAYER_COUNT][ED_CONTEXT_REFS];
    float point[2];
} edContext_t;

/* What ed_context calls a layer; none for the pathing layer, which holds no records. */
static cstring_t const ed_context_layers[LAYER_COUNT] = {
    [LAYER_DOODADS] = "doodads",
    [LAYER_UNITS] = "units",
    [LAYER_PATHING] = NULL,
    [LAYER_REGIONS] = "regions",
    [LAYER_CAMERAS] = "cameras",
};

/* The pin: what Pin selection kept, on which map; pinned false while none. */
static struct {
    bool pinned;
    edContext_t pin;
    PATHSTR map;
} edx;

static void Ed_ContextAdd(edContext_t *c, edLayer_t layer, uint32_t index) {
    edList_t const *list = Ed_List(layer);
    uint32_t const n = c->count[layer]++;
    if (n < ED_CONTEXT_REFS)
        c->refs[layer][n] = layer == LAYER_CAMERAS ? index : Ed_RecRef(layer, list->recs + index * ed_places[layer].size);
}

/* The selection and the view's middle now: every selected doodad and unit, else the region or camera ed.sel names. */
static void Ed_ContextNow(edContext_t *c) {
    *c = (edContext_t){ .point = { ed.cam.pos.x, ed.cam.pos.y } };
    FOR_LOOP(l, LAYER_UNITS + 1) {
        edList_t const *list = Ed_List(l);
        FOR_LOOP(i, list ? ARRAY_COUNT(list->recs) : 0) if (Ed_Selected(l, i)) Ed_ContextAdd(c, l, i);
    }
    if (ed.sel.layer > LAYER_PATHING && ed.sel.index >= 0) Ed_ContextAdd(c, ed.sel.layer, (uint32_t)ed.sel.index);
}

/* ed_context: the pin while one is kept for the open map, else the selection now. One line: context pinned=0|1
 * point=x,y [doodads=#N,...] [units=...] [regions=...] [cameras=I,...]. */
static void Ed_Context_f(void) {
    char line[ED_AI_LINE];
    edContext_t now;
    if (!Ed_AINeedMap("ed_context")) return;
    bool const pinned = edx.pinned && !strcmp(edx.map, ed.doc.path);
    if (!pinned) Ed_ContextNow(&now);
    edContext_t const *c = pinned ? &edx.pin : &now;
    size_t n = (size_t)snprintf(line, sizeof(line), "context pinned=%d point=%g,%g", pinned, c->point[0], c->point[1]);
    FOR_LOOP(l, LAYER_COUNT) {
        if (!c->count[l] || n >= sizeof(line)) continue;
        n += (size_t)snprintf(line + n, sizeof(line) - n, " %s=", ed_context_layers[l]);
        FOR_LOOP(i, MIN(c->count[l], ED_CONTEXT_REFS)) if (n < sizeof(line))
            n += (size_t)snprintf(line + n, sizeof(line) - n, "%s%s%u", i ? "," : "", l == LAYER_CAMERAS ? "" : "#", c->refs[l][i]);
        if (c->count[l] > ED_CONTEXT_REFS && n < sizeof(line)) n += (size_t)snprintf(line + n, sizeof(line) - n, ",+%u", c->count[l] - ED_CONTEXT_REFS);
    }
    Ed_Reply("%s", line);
}

float Ed_ContextPinWidth(void) { return Ed_TextWidth(edx.pinned ? ED_CONTEXT_UNPIN : ED_CONTEXT_PIN) + 28.0f; }

void Ed_ContextPin(struct nk_context *nk) {
    if (!ed.doc.open) Ed_Grey(true);
    bool const hit = nk_button_label(nk, edx.pinned ? ED_CONTEXT_UNPIN : ED_CONTEXT_PIN) && ed.doc.open;
    if (!ed.doc.open) Ed_Grey(false);
    if (!hit) return;
    edx.pinned = !edx.pinned;
    if (edx.pinned) Ed_ContextNow(&edx.pin), snprintf(edx.map, sizeof(edx.map), "%s", ed.doc.path);
}

void Ed_ContextSummary(char *out, size_t size) {
    size_t n = 0;
    out[0] = '\0';
    if (!edx.pinned) return;
    n = (size_t)snprintf(out, size, "; pinned for ed_context:");
    FOR_LOOP(l, LAYER_COUNT) if (edx.pin.count[l] && n < size)
        n += (size_t)snprintf(out + n, size - n, " %u %s", edx.pin.count[l], ed_context_layers[l]);
    if (n < size) snprintf(out + n, size - n, " around %g,%g", edx.pin.point[0], edx.pin.point[1]);
}

void Ed_ContextInit(void) {
    memset(&edx, 0, sizeof(edx));
    ed.ei.AddCommand("ed_context", Ed_Context_f);
}

void Ed_ContextShutdown(void) { ed.ei.RemoveCommand("ed_context"); }
