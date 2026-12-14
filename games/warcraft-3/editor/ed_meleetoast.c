/*
 * ed_meleetoast.c - an edit that ends the melee map says so where it is seen (ed_meleetoast.h,
 * docs/editor/melee-toast.md). World Editor 1.29.2 stops the work with a message box listing every reason; the
 * editor said it on the status bar only, where it is cut at the bar's width and gone with the next message. A toast
 * with Undo, as Gmail's and Figma's after an action with consequences, tells it without stopping the work and makes
 * it one click to take back (the game-design skill's guidance-and-feedback.md: "undo beats confirm", act at once and
 * offer the way back); What changes? opens World Editor's list of reasons with what the game then does differently. The
 * Inspector keeps the verdict and its first reason in sight for as long as it holds.
 */
#include "ed_meleetoast.h"
#include "ed_melee.h"
#include "ed_changes.h"
#include "ed_escape.h"
#include "editor/edp.h"
#include "games/warcraft-3/common/w3_melee.h"
#include "common/mapinfo.h"

#define ED_MT_W 520.0f // pixels; the What changes? dialog's width at least: the game's two lines wrap in two each
#define ED_MT_WRAP 2   // message lines each of the game's texts takes, wrapped at that width

/* The toast on screen (its Edp_ToastAction id, 0 none) and the revision of the edit it is about. */
static struct {
    uint32_t toast, rev;
} edmt;

/* Whether the last edit of the history is the one that ended the melee map: then its Undo makes it one again. */
static bool Ed_MeleeUndoable(void) {
    edCmd_t const *cmd = Ed_CanUndo() ? Ed_UndoCmd() : NULL;
    return cmd && cmd->melee && ed.doc.w3i && !(ed.doc.w3i->flags & melee_map);
}

static void Ed_MeleeAct(uint32_t act, void *user) {
    (void)user, edmt.toast = 0;
    if (act == 0) ed.dialog = DLG_MELEE;
    else if (Ed_Rev() == edmt.rev && Ed_MeleeUndoable()) Ed_Undo();
}

void Ed_MeleeEnded(cstring_t reason) {
    char msg[EDP_TOAST_TEXT];
    snprintf(msg, sizeof(msg), "%s %s", Ed_MeleeText(MELEE_WARNING), reason);
    Edp_ToastDismiss(edmt.toast);
    edmt.rev = Ed_Rev();
    edmt.toast = Edp_ToastAction(&(edpToastAct_t){ .kind = EDP_TOAST_WARNING, .msg = msg, .acts = { ED_MELEE_WHAT, Ed_Text(S_TOOLBAR_UNDO) }, .fn = Ed_MeleeAct });
}

void Ed_MeleeFrame(void) {
    if (edmt.toast && (Ed_Rev() != edmt.rev || !ed.doc.open)) Edp_ToastDismiss(edmt.toast), edmt.toast = 0;
}

void Ed_MeleeWhyFrame(void) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    uint32_t const why = Ed_MeleeWhy();
    bool const undo = Ed_MeleeUndoable(), forces = ed.doc.w3i && ed.doc.w3i->flags & use_custom_forces;
    char head[2 * ED_MAX_STRING + 4];
    if (!why) { ed.dialog = DLG_NONE; return; } /* a melee map again (its Undo, the forces taken away) */
    if (undo) snprintf(head, sizeof(head), "%s", Ed_MeleeText(MELEE_WARNING));
    else Ed_MeleeStatus(head, sizeof(head));
    uint32_t lines = 1;
    FOR_LOOP(i, W3_NM_COUNT) lines += !!(why & 1u << i);
    float const line = (float)s->msg_size[1], x = (float)s->msg_pos[0];
    float const w = MAX(MAX((float)s->dlg[0], ED_MT_W), Ed_TextWidth(head) + 2 * x);
    float const h = (float)s->dlg[1] + (float)(lines + ED_MT_WRAP * (1 + forces)) * line;
    bool const shown = Ed_DialogBegin("melee", Ed_Text(S_APPNAME), w, h);
    if (shown) {
        float y = (float)s->msg_pos[1];
        Ed_Put(x, y, w - 2 * x, line), nk_label(ed.nk, head, NK_TEXT_LEFT), y += line;
        FOR_LOOP(i, W3_NM_COUNT) {
            if (!(why & 1u << i)) continue;
            Ed_Put(2 * x, y, w - 3 * x, line), nk_label(ed.nk, Ed_MeleeText(MELEE_REASONS + i), NK_TEXT_LEFT), y += line;
        }
        y += line; /* the reasons are World Editor's; what follows is what the game makes of them */
        Ed_Put(x, y, w - 2 * x, ED_MT_WRAP * line), nk_label_wrap(ed.nk, ED_MELEE_DATA), y += ED_MT_WRAP * line;
        if (forces) Ed_Put(x, y, w - 2 * x, ED_MT_WRAP * line), nk_label_wrap(ed.nk, ED_MELEE_FORCES);
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_TOOLBAR_UNDO }, undo ? 2 : 1);
        if (hit >= 0 || Ed_Escaped()) ed.dialog = DLG_NONE;
        if (hit == 1) Ed_Undo();
    }
    Ed_DialogEnd(shown);
}

void Ed_MeleeInspect(struct nk_context *nk) {
    w3iFile_t const *w = ed.doc.w3i;
    uint32_t const why = w && !(w->flags & melee_map) ? Ed_MeleeWhy() : 0;
    char line[4 * ED_MAX_STRING], more[32] = "";
    if (!w) { Edp_PropStatic(nk, "Status", "Custom"); return; } /* war3map.w3i kept as read: no flag to judge */
    if (!why) { Edp_PropStatic(nk, Ed_MeleeText(MELEE_STAT), Ed_MeleeText(w->flags & melee_map ? MELEE_YES : MELEE_NO)); return; }
    uint32_t first = 0, count = 0;
    FOR_LOOP(i, W3_NM_COUNT) if (why & 1u << i) first = count++ ? first : i;
    if (count > 1) snprintf(more, sizeof(more), "; " ED_MELEE_MORE, count - 1);
    snprintf(line, sizeof(line), "%s: %s, " ED_MELEE_BECAUSE " %s%s", Ed_MeleeText(MELEE_STAT), Ed_MeleeText(MELEE_NO), Ed_MeleeText(MELEE_REASONS + first), more);
    nk_layout_row_dynamic(nk, 2 * EDP_ROW_H, 1);
    nk_label_colored_wrap(nk, line, Edp_Theme()->warning);
    nk_layout_row_dynamic(nk, EDP_ROW_H, 1);
    if (nk_button_label(nk, ED_MELEE_WHAT)) ed.dialog = DLG_MELEE;
}
