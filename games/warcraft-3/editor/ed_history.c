/*
 * ed_history.c - the History panel (ed_history.h, docs/editor/history-panel.md), after Photoshop's and Blender's undo
 * history: the map's undo steps as rows, newest first as the Agent panel's cards beside it, so the latest is in view
 * without scrolling. Row i is the map after i steps; the row of the map as it is now is highlighted, the rows after
 * it say "undone" (in words, not only in grey). A click undoes or redoes to a row: a jump is itself undone with a
 * click, so it asks nothing (undo beats confirm). Each step's badge says who made it: AI (edCmd_t.req, a bridge
 * request) or You.
 */
#include "ed_history.h"
#include "ed_agent.h"
#include "ed_batch.h"
#include "ed_fit.h"
#include "ed_workspace.h"
#include <string.h>

#define ED_HISTORY_STATE 64.0f // pixels; the right cell that says "undone"

/* Undo or Redo until the map is after `to` steps; stops where neither moves it (never: both close a batch first,
 * which the panel does not offer to jump over). */
static void Ed_HistoryJump(uint32_t to) {    for (uint32_t was = ~0u; ed.doc.done != to && ed.doc.done != was;) {
        was = ed.doc.done;
        if (ed.doc.done > to) Ed_Undo();
        else Ed_Redo();
    }
}

/* Row i: its badge, its name (AI's without the Edit menu's "AI: ", which the badge says), whether it is undone. True
 * when it was clicked and a jump can run. The hovered row's tooltip goes into tip, which the panel opens after every
 * row rather than as a popup in the middle of a row's layout. */
static bool Ed_HistoryRow(struct nk_context *nk, uint32_t i, float w, bool can, cstring_t *tip) {
    edpTheme_t const *t = Edp_Theme();
    edCmd_t const *cmd = i ? &ed.doc.history[i - 1] : NULL;
    cstring_t name = cmd ? Ed_CmdText(cmd) : "Start of history";
    nk_bool sel = i == ed.doc.done;
    bool const undone = i > ed.doc.done;
    if (cmd && cmd->req && !strncmp(name, ED_BATCH_AI, strlen(ED_BATCH_AI))) name += strlen(ED_BATCH_AI);
    nk_layout_row_begin(nk, NK_STATIC, ED_HISTORY_ROW, 3);
    nk_layout_row_push(nk, ED_HISTORY_BADGE);
    if (!cmd) nk_label(nk, "", NK_TEXT_LEFT);
    else if (cmd->req) Ed_AgentChip(nk, "AI", t->accent, t->raised);
    else Ed_AgentChip(nk, "You", t->text_muted, t->surface_alt);
    nk_layout_row_push(nk, MAX(80.0f, w - ED_HISTORY_BADGE - ED_HISTORY_STATE - 2 * nk->style.window.spacing.x));
    if (nk_widget_is_hovered(nk)) *tip = can ? (undone ? "Redo up to here" : "Undo back to here") : "Wait until the AI request ends";
    /* an undone row muted, still clickable (Ed_Grey disables): it is where Redo goes; every row greyed while it cannot */
    if (!can) Ed_Grey(true);
    else if (undone) nk_style_push_color(nk, &nk->style.selectable.text_normal, t->text_muted);
    bool const hit = nk_selectable_label(nk, name, NK_TEXT_LEFT, &sel) && can;
    if (!can) Ed_Grey(false);
    else if (undone) nk_style_pop_color(nk);
    nk_layout_row_push(nk, ED_HISTORY_STATE);
    /* a label even when empty: nk_spacing in a row's last cell allocated the next row, a blank row under each step */
    nk_label_colored(nk, undone ? "undone" : "", NK_TEXT_RIGHT, t->text_muted);
    nk_layout_row_end(nk);
    return hit;
}

/* The panel: one row per step and one for the start, newest first. No jump while an AI request runs or a batch is
 * open: the history is still growing, and the jump would close the batch under the request. */
static void Ed_HistoryPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    (void)panel;
    if (nk_begin(nk, "ed_history_panel", bounds, Ed_BarFlags())) {
        bool const can = !Ed_AgentReq() && !Ed_BatchOpen();
        int32_t to = -1;
        cstring_t tip = NULL;
        if (!ed.doc.open) nk_layout_row_dynamic(nk, ED_HISTORY_ROW, 1), nk_label_colored(nk, "No map is open.", NK_TEXT_LEFT, Edp_Theme()->text_muted);
        for (int32_t i = ed.doc.open ? (int32_t)ed.doc.count : -1; i >= 0; i--)
            if (Ed_HistoryRow(nk, (uint32_t)i, nk_window_get_content_region(nk).w, can, &tip)) to = i;
        if (tip) Ed_Tooltip(tip);
        if (to >= 0) Ed_HistoryJump((uint32_t)to);
    }
    nk_end(nk);
}

void Ed_HistoryPanelInit(void) {
    Edp_PanelRegister(Ed_WorkspaceDock(), &(edpPanel_t){
        .id = "wc3.history", .title = "History", .slot = EDP_SLOT_BOTTOM, .order = 2, .open = true,
        .draw = Ed_HistoryPanelDraw,
    });
}
