/*
 * ed_agent.c - the Agent panel (ed_agent.h, docs/editor/agent-panel.md), after Unreal Engine's Multi-User activity
 * feed and Unity's AI Assistant: what an AI does through the live bridge is a feed the user reads, reviews and takes
 * back, request by request. A card opens when the host reads a request (editorExport_t.BridgeBegin) and closes when it
 * wrote the answer (BridgeEnd); in between every edit, undo and redo goes into its chips (Ed_AgentChanged), every
 * error into its badge, and ed_begin's label names it. Each edit the request pushes carries its serial
 * (edCmd_t.req), so Revert knows whether the request's edits are still what Ctrl+Z takes back next.
 */
#include "ed_agent.h"
#include "ed_agent_follow.h"
#include "ed_agent_input.h"
#include "ed_agent_review.h"
#include "ed_ai.h"
#include "ed_batch.h"
#include "ed_context.h"
#include "ed_fit.h"
#include "ed_group.h"
#include "ed_history.h"
#include "ed_select.h"
#include "ed_viewsel.h"
#include "ed_workspace.h"
#include <stdlib.h>
#include <string.h>

#define ED_AGENT_SHOW_MIN 512.0f // world units; the least Show frames across, so one unit is not zoomed onto
#define ED_AGENT_CHIPS 16        // chips one card shows at most: two per layer and one per kind chip
#define ED_AGENT_CHIP 32         // bytes; one chip's text, "+512 doodads"
#define ED_AGENT_PAD 14.0f       // pixels; a chip's or a badge's text inset, both sides together
#define ED_AGENT_BADGE 84.0f     // pixels; the state badge's cell: "12 errors" fits
#define ED_AGENT_HEAD 22.0f      // pixels; the header row's height (counts, Pin, Clear) and the pin's row under it
#define ED_AGENT_EDGE 24.0f      // pixels; the panel window's padding on both sides together, and the group's border
#define ED_AGENT_CLEAR 60.0f     // pixels; the Clear button's width
#define ED_AGENT_PILL "AI working..."

/* What a card is at: its request runs, ran, was taken back by Revert or accepted by Keep. With Ask first, a request
 * that edited waits for review once its commands ran (pending), then is Kept by Accept or rejected by Reject. */
typedef enum { AGENT_WORKING, AGENT_DONE, AGENT_REVERTED, AGENT_KEPT, AGENT_PENDING, AGENT_REJECTED } edAgentState_t;

/* One request's card. net: per layer the records it put in less those it took out; changed: those it moved or
 * modified; kinds: a bit per edCmdKind_t it made; rect: the world rectangle of terrain it touched (area). edits: the
 * edits it pushed, whose history entries carry serial (edCmd_t.req). map: the document it edited, the only one Show
 * and Revert act on. refs: the first ED_AGENT_REFS records it touched, for Show. */
typedef struct {
    uint32_t serial, edits, errors, kinds;
    edAgentState_t state;
    bool named, area;
    float rect[4];
    int32_t net[LAYER_COUNT], changed[LAYER_COUNT];
    char name[ED_AGENT_TEXT], error[ED_AGENT_TEXT];
    PATHSTR map;
    ARRAY(edAgentRef_t, refs);
} edAgentCard_t;

/* What the chips call a layer's records, one and many; none for the pathing layer, which holds no records. */
static struct { cstring_t one, many; } const ed_agent_layers[LAYER_COUNT] = {
    [LAYER_DOODADS] = { "doodad", "doodads" },
    [LAYER_UNITS] = { "unit", "units" },
    [LAYER_PATHING] = { NULL, NULL },
    [LAYER_REGIONS] = { "region", "regions" },
    [LAYER_CAMERAS] = { "camera", "cameras" },
};

/* The chips of the edit kinds that hold no placed record, in the order they show; one chip for several kinds. */
static struct { cstring_t text; uint32_t kinds; } const ed_agent_kinds[] = {
    { "terrain", 1u << CMD_TERRAIN | 1u << CMD_REPLACE_TILES | 1u << CMD_REPLACE_CLIFFS },
    { "tileset", 1u << CMD_TILESET },
    { "triggers", 1u << CMD_TRIGGERS | 1u << CMD_SCRIPT },
    { "objects", 1u << CMD_OBJECTS },
    { "map properties", 1u << CMD_PROPS | 1u << CMD_FILES | 1u << CMD_MISC | 1u << CMD_RESIZE },
};

/* A card's buttons: what each does and why it is greyed (agent-panel.md's button table). */
typedef enum { AGENT_SHOW, AGENT_REVERT, AGENT_RESTORE, AGENT_KEEP, AGENT_ACCEPT, AGENT_REJECT, AGENT_CHIP } edAgentAct_t;
static struct { cstring_t label, tip, why; } const ed_agent_buttons[AGENT_CHIP] = {
    [AGENT_SHOW] = { "Show", "Select what it touched and frame it", "Its map is not the open one" },
    [AGENT_REVERT] = { "Revert", "Take its edits back", "A later change is on top of it: undo that first" },
    [AGENT_RESTORE] = { "Restore", "Put its edits back", "An edit made since ended the redo history" },
    [AGENT_KEEP] = { "Keep", "Accept it: the card offers no Revert any more", "" },
    [AGENT_ACCEPT] = { "Accept", "Keep its edits; the AI goes on", "" },
    [AGENT_REJECT] = { "Reject", "Take its edits back and tell the AI", "Your edit since is on top of it: undo that first" },
};

/* One thing in a card's flow of chips and buttons: a chip's text, or a button (act) and whether it can run. */
typedef struct { cstring_t text; edAgentAct_t act; bool can; } edAgentItem_t;

/* The cards, newest first; busy while cards[0]'s request runs. queries: requests that only read (no card stays for
 * them). shown: the panel came to the front at the session's first request, which it does once, so a user who put it
 * away is not given it back at every request. */
static struct {
    edAgentCard_t cards[ED_AGENT_CARDS];
    uint32_t count, serial, queries;
    bool busy, shown;
} eda;

/* A request runs its commands: not while none does, nor while one waits for review, when every edit is the user's. */
static bool Ed_AgentRunning(void) { return eda.busy && eda.cards[0].state == AGENT_WORKING; }
/* An edit by the user's hand while the request runs (its wait, ed_stroke) is the user's (ed_agent_input.c) */
uint32_t Ed_AgentReq(void) { return Ed_AgentRunning() && !Ed_AgentHand() ? eda.cards[0].serial : 0; }
uint32_t Ed_AgentRunningReq(void) { return Ed_AgentRunning() ? eda.cards[0].serial : 0; }

/* Whether a card is shown: its request is named, or changed the map, or failed. An AI reads the map between its edits
 * (ed_info, ed_list, ed_changes, screenshot) far more often than it edits; a card for each buried the edits, and one
 * that came and went within a frame flickered. The status bar's pill still says the AI works. */
static bool Ed_AgentSeen(edAgentCard_t const *c) { return c->named || c->kinds || c->errors; }

/* A card's name until ed_begin gives one: the request's first command that is not ed_begin, ed_end, wait or a
 * comment, else its id. */
static void Ed_AgentName(edAgentCard_t *c, cstring_t id, cstring_t cmds) {
    static cstring_t const skip[] = { "ed_begin", "ed_end", "wait", "//" };
    for (cstring_t p = cmds; *p;) {
        p += strspn(p, " \t\r\n");
        size_t const len = strcspn(p, "\r\n");
        bool keep = len > 0;
        FOR_LOOP(i, sizeof(skip) / sizeof(*skip)) keep = keep && strncmp(p, skip[i], strlen(skip[i]));
        if (keep) return (void)snprintf(c->name, sizeof(c->name), "%.*s", (int)len, p);
        p += len;
    }
    snprintf(c->name, sizeof(c->name), *id ? "request %s" : "request", id);
}

void Ed_AgentBegin(cstring_t id, cstring_t cmds) {
    if (eda.busy) Ed_AgentEnd(true); /* never: the host ends a request before it reads the next */
    if (eda.count == ED_AGENT_CARDS) free(eda.cards[--eda.count].refs);
    memmove(eda.cards + 1, eda.cards, eda.count++ * sizeof(*eda.cards));
    edAgentCard_t *c = &eda.cards[0];
    *c = (edAgentCard_t){ .serial = ++eda.serial, .state = AGENT_WORKING };
    snprintf(c->map, sizeof(c->map), "%s", ed.doc.open ? ed.doc.path : "");
    Ed_AgentName(c, id, cmds);
    Ed_FollowBegin(cmds);
    eda.busy = true;
    if (!eda.shown) eda.shown = true, Ed_WorkspaceActivatePanel("wc3.agent");
}

void Ed_AgentEnd(bool ok) {
    if (!eda.busy) return;
    edAgentCard_t *c = &eda.cards[0];
    /* an error the module did not reply itself, such as the host's unreadable request; a rejection is not one */
    if (!ok && !c->errors && c->state != AGENT_REJECTED) c->errors = 1, snprintf(c->error, sizeof(c->error), "the request failed");
    /* A batch the request opened and never closed ends with it: one that failed half way, or a script without
     * ed_end. Before, it stayed open until the user's next edit, so the card's Revert was greyed meanwhile. */
    Ed_BatchEndReq(c->serial);
    c->state = c->state == AGENT_WORKING ? AGENT_DONE : c->state, eda.busy = false; /* Kept and Rejected stay */
    if (Ed_AgentSeen(c)) return;
    free(c->refs), eda.queries++; /* it only read: counted, no card */
    memmove(eda.cards, eda.cards + 1, --eda.count * sizeof(*eda.cards));
}

void Ed_AgentLabel(cstring_t label) {
    if (!Ed_AgentRunning() || eda.cards[0].named) return;
    snprintf(eda.cards[0].name, sizeof(eda.cards[0].name), "%s", label);
    eda.cards[0].named = true;
}

/* The first error stays on the card: what follows it often only follows from it. */
void Ed_AgentError(cstring_t msg) {
    if (!Ed_AgentRunning()) return;
    if (!eda.cards[0].errors++) snprintf(eda.cards[0].error, sizeof(eda.cards[0].error), "%s", msg);
}

/* One edit, or each of a group's, run forward or back into a card's chips and records. */
static void Ed_AgentAdd(edAgentCard_t *c, edCmd_t const *cmd, bool forward) {
    if (cmd->kind == CMD_GROUP) {
        FOR_EACH_ARRAY(edCmd_t, sub, cmd->rec.group->cmds) Ed_AgentAdd(c, sub, forward);
        return;
    }
    c->kinds |= 1u << cmd->kind;
    c->area = Ed_ChangeArea(cmd, c->rect, c->area) || c->area;
    if (cmd->kind > CMD_MODIFY || !ed_agent_layers[cmd->layer].one) return;
    int32_t const sign = forward ? 1 : -1;
    if (cmd->kind == CMD_PLACE || cmd->kind == CMD_DELETE) c->net[cmd->layer] += cmd->kind == CMD_PLACE ? sign : -sign;
    else c->changed[cmd->layer] += sign;
    if (!c->refs) c->refs = malloc(ED_AGENT_REFS * sizeof(*c->refs));
    if (!c->refs) return (void)fprintf(stderr, "editor: out of memory for the Agent panel's records; Show selects none\n");
    if (ARRAY_COUNT(c->refs) < ED_AGENT_REFS) c->refs[ARRAY_COUNT(c->refs)++] = (edAgentRef_t){ cmd->layer, Ed_ChangeRef(cmd, forward) };
}

void Ed_AgentChanged(edCmd_t const *cmd, edChangeAct_t act) {
    if (!Ed_AgentReq()) return; /* a hand edit while a request runs or waits for review is the user's, not its chips */
    edAgentCard_t *c = &eda.cards[0];
    c->edits += act == CHANGE_EDIT;
    snprintf(c->map, sizeof(c->map), "%s", ed.doc.path); /* a request that opened a map edits that one */
    Ed_AgentAdd(c, cmd, act != CHANGE_UNDO);
}

static bool Ed_AgentHere(edAgentCard_t const *c) { return ed.doc.open && !strcmp(ed.doc.path, c->map); }

/* Whether the card's edits are what Ctrl+Z takes back next (redo false), or what Ctrl+Y puts back (true): the history's
 * entry there carries its serial. Not while a request runs or a batch is open, whose edits are not in the history. */
static bool Ed_AgentTop(edAgentCard_t const *c, bool redo) {
    if (!Ed_AgentHere(c) || Ed_AgentRunning() || Ed_BatchOpen()) return false;
    if (redo) return ed.doc.done < ed.doc.count && ed.doc.history[ed.doc.done].req == c->serial;
    return ed.doc.done > 0 && ed.doc.history[ed.doc.done - 1].req == c->serial;
}

/* Revert: the card's edits undone while they are on top (a request sent without a batch has one entry per edit);
 * Restore: redone. */
static void Ed_AgentRevert(edAgentCard_t *c, bool redo) {
    while (Ed_AgentTop(c, redo)) redo ? Ed_Redo() : Ed_Undo();
    c->state = redo ? AGENT_DONE : AGENT_REVERTED;
}

int32_t Ed_AgentFind(edAgentRef_t const *it) {
    edList_t const *list = Ed_List(it->layer);
    uint32_t const n = list ? ARRAY_COUNT(list->recs) : 0, size = ed_places[it->layer].size;
    if (it->layer == LAYER_CAMERAS) return it->ref < n ? (int32_t)it->ref : -1;
    FOR_LOOP(i, n) if (Ed_RecRef(it->layer, list->recs + i * size) == it->ref) return (int32_t)i;
    return -1;
}

/* Ask before applying: a request that edited, its commands done, waits for the user (Ask first on). Its batch goes
 * into the history now, so Reject is a Revert and a hand edit meanwhile lands after it as the user's. */
bool Ed_AgentHold(void) {
    edAgentCard_t *c = &eda.cards[0];
    if (!eda.busy) return false;
    if (c->state == AGENT_WORKING && c->edits && Ed_AgentAsking()) {
        Ed_BatchEndReq(c->serial);
        c->state = AGENT_PENDING;
        Ed_Reply("review pending: %u edit%s wait for the user's Accept or Reject", c->edits, c->edits == 1 ? "" : "s");
        Ed_WorkspaceActivatePanel("wc3.agent");
    }
    return c->state == AGENT_PENDING;
}

bool Ed_AgentPending(edAgentMarks_t *out) {
    edAgentCard_t const *c = &eda.cards[0];
    if (!eda.busy || c->state != AGENT_PENDING || !Ed_AgentHere(c)) return false;
    *out = (edAgentMarks_t){ .name = c->name, .refs = c->refs, .count = ARRAY_COUNT(c->refs), .area = c->area };
    memcpy(out->rect, c->rect, sizeof(out->rect));
    return true;
}

bool Ed_AgentLast(edAgentMarks_t *out) {
    FOR_LOOP(i, eda.count) {
        edAgentCard_t const *c = &eda.cards[i];
        if (IS_ARRAY_EMPTY(c->refs) || c->state == AGENT_REVERTED || c->state == AGENT_REJECTED || !Ed_AgentHere(c)) continue;
        *out = (edAgentMarks_t){ .name = c->name, .refs = c->refs, .count = ARRAY_COUNT(c->refs), .area = c->area };
        memcpy(out->rect, c->rect, sizeof(out->rect));
        return true;
    }
    return false;
}

/* Accept keeps the waiting request's edits, Reject takes them back (as Revert, only while they are on top); either
 * answers the AI, Reject with an error so its request is ok:false, and lets the host write the answer. */
static void Ed_AgentDecide(edAgentCard_t *c, bool keep) {
    if (keep) return c->state = AGENT_KEPT, Ed_Reply("review accepted: the user kept its %u edit%s", c->edits, c->edits == 1 ? "" : "s");
    Ed_AgentRevert(c, false);
    c->state = AGENT_REJECTED;
    Ed_Reply("error: review rejected: the user took back its %u edit%s", c->edits, c->edits == 1 ? "" : "s");
}

/* Show: the doodads and units the request touched that are still on the map selected (else a region or camera it
 * touched), and the view on them and its terrain. A record taken out since is skipped. */
static void Ed_AgentShow(edAgentCard_t const *c) {
    float r[4] = { c->rect[0], c->rect[1], c->rect[2], c->rect[3] };
    bool any = c->area;
    Ed_SelNone();
    FOR_EACH_ARRAY(edAgentRef_t, it, c->refs) {
        int32_t const at = Ed_AgentFind(it);
        if (at < 0) continue;
        float const *p = Ed_Pos(it->layer, (uint32_t)at);
        bool const box = it->layer == LAYER_REGIONS; /* a region's position is its rectangle */
        float const q[4] = { p[0], p[1], box ? p[2] : p[0], box ? p[3] : p[1] };
        FOR_LOOP(k, 2) r[k] = any ? MIN(r[k], q[k]) : q[k], r[k + 2] = any ? MAX(r[k + 2], q[k + 2]) : q[k + 2];
        any = true;
        if (it->layer <= LAYER_UNITS) Ed_SelAdd((edPick_t){ it->layer, at });
        else if (ed.sel.index < 0) ed.sel = (edPick_t){ it->layer, at };
    }
    if (ARRAY_COUNT(c->refs) == ED_AGENT_REFS)
        fprintf(stderr, "editor: Show selects the first %u records the request touched\n", ED_AGENT_REFS);
    if (!any) return;
    FOR_LOOP(k, 2) {
        float const mid = (r[k] + r[k + 2]) / 2, half = MAX(r[k + 2] - r[k], ED_AGENT_SHOW_MIN) / 2;
        r[k] = mid - half, r[k + 2] = mid + half;
    }
    Ed_ViewRect(r);
}

/* The card's chips into chips: per layer the records put in or taken out and those changed, then the other kinds. */
static uint32_t Ed_AgentChips(edAgentCard_t const *c, char chips[ED_AGENT_CHIPS][ED_AGENT_CHIP]) {
    uint32_t n = 0;
    FOR_LOOP(l, LAYER_COUNT) {
        cstring_t const one = ed_agent_layers[l].one, many = ed_agent_layers[l].many;
        int32_t const v = abs(c->net[l]), m = c->changed[l];
        if (one && v) snprintf(chips[n++], ED_AGENT_CHIP, "%c%d %s", c->net[l] > 0 ? '+' : '-', v, v == 1 ? one : many);
        if (one && m > 0) snprintf(chips[n++], ED_AGENT_CHIP, "%d %s changed", m, m == 1 ? one : many);
    }
    FOR_LOOP(k, sizeof(ed_agent_kinds) / sizeof(*ed_agent_kinds))
        if (c->kinds & ed_agent_kinds[k].kinds) snprintf(chips[n++], ED_AGENT_CHIP, "%s", ed_agent_kinds[k].text);
    return n;
}

/* A chip: text on a rounded fill, in the next cell of the row. */
void Ed_AgentChip(struct nk_context *nk, cstring_t text, struct nk_color fg, struct nk_color bg) {
    struct nk_rect r;
    if (!nk_widget(&r, nk)) return;
    struct nk_user_font const *f = nk->style.font;
    int const len = (int)strlen(text);
    float const w = f->width(f->userdata, f->height, text, len);
    struct nk_command_buffer *out = nk_window_get_canvas(nk);
    nk_fill_rect(out, r, EDP_RADIUS_SM, bg);
    nk_draw_text(out, nk_rect(r.x + (r.w - w) / 2, r.y + (r.h - f->height) / 2, w, f->height), text, len, f, bg, fg);
}

/* The badge: what the request is at, in the theme's color for it. */
static void Ed_AgentBadge(struct nk_context *nk, edAgentCard_t const *c) {
    edpTheme_t const *t = Edp_Theme();
    char text[32];
    struct nk_color fg = t->text_muted;
    if (c->state == AGENT_WORKING) snprintf(text, sizeof(text), "Working..."), fg = t->accent;
    else if (c->state == AGENT_REVERTED) snprintf(text, sizeof(text), "Reverted");
    else if (c->state == AGENT_KEPT) snprintf(text, sizeof(text), "Kept");
    else if (c->state == AGENT_PENDING) snprintf(text, sizeof(text), "Review"), fg = t->warning;
    else if (c->state == AGENT_REJECTED) snprintf(text, sizeof(text), "Rejected");
    else if (c->errors) snprintf(text, sizeof(text), "%u error%s", c->errors, c->errors == 1 ? "" : "s"), fg = t->danger;
    else snprintf(text, sizeof(text), "Done"), fg = t->success;
    nk_layout_row_push(nk, ED_AGENT_BADGE);
    Ed_AgentChip(nk, text, fg, t->raised);
}

/* An item's cell: a chip's text with its inset, a button's with room for its frame. */
static float Ed_AgentItemWidth(edAgentItem_t const *it) {
    return Ed_TextWidth(it->text) + (it->act == AGENT_CHIP ? ED_AGENT_PAD : 2 * ED_AGENT_PAD);
}

/* A button greyed while it cannot run, its tooltip saying what it does or why it cannot. True when it was clicked and
 * can run. */
static bool Ed_AgentButton(struct nk_context *nk, edAgentItem_t const *it) {
    if (nk_widget_is_hovered(nk)) Ed_Tooltip(it->can ? ed_agent_buttons[it->act].tip : ed_agent_buttons[it->act].why);
    if (!it->can) Ed_Grey(true);
    bool const hit = nk_button_label(nk, it->text) && it->can;
    if (!it->can) Ed_Grey(false);
    return hit;
}

/* A card's chips and buttons in rows of width w, as many to a row as fit: the bottom dock is about a third of the
 * window wide, so one row of badge, name, chips and buttons overflowed into a scrollbar. The button clicked, or
 * AGENT_CHIP for none. */
static edAgentAct_t Ed_AgentFlow(struct nk_context *nk, edAgentItem_t const *items, uint32_t n, float w) {
    edpTheme_t const *t = Edp_Theme();
    float const gap = nk->style.window.spacing.x;
    edAgentAct_t hit = AGENT_CHIP;
    for (uint32_t i = 0, j; i < n; i = j) {
        float used = 0;
        for (j = i; j < n && (j == i || used + Ed_AgentItemWidth(&items[j]) <= w); j++)
            used += Ed_AgentItemWidth(&items[j]) + gap;
        nk_layout_row_begin(nk, NK_STATIC, ED_AGENT_ROW, (int)(j - i));
        for (edAgentItem_t const *it = &items[i]; it < &items[j]; it++) {
            nk_layout_row_push(nk, Ed_AgentItemWidth(it));
            if (it->act == AGENT_CHIP) Ed_AgentChip(nk, it->text, t->text_muted, t->surface_alt);
            else if (Ed_AgentButton(nk, it)) hit = it->act;
        }
        nk_layout_row_end(nk);
    }
    return hit;
}

/* One card in the panel's width w under a hairline: its badge and name, its chips and buttons, its first error.
 * Revert, Restore and Keep only on a card whose request made edits; Revert while done, Restore once reverted. */
static void Ed_AgentCard(struct nk_context *nk, edAgentCard_t *c, float w) {
    edpTheme_t const *t = Edp_Theme();
    char chips[ED_AGENT_CHIPS][ED_AGENT_CHIP];
    edAgentItem_t items[ED_AGENT_CHIPS + 3]; /* the chips, Show and two buttons */
    uint32_t const nc = Ed_AgentChips(c, chips);
    uint32_t n = 0;
    bool const made = c->edits && (c->state == AGENT_DONE || c->state == AGENT_REVERTED), done = c->state == AGENT_DONE;
    edAgentAct_t const back = done ? AGENT_REVERT : AGENT_RESTORE;
    FOR_LOOP(i, nc) items[n++] = (edAgentItem_t){ chips[i], AGENT_CHIP, true };
    if (!IS_ARRAY_EMPTY(c->refs) || c->area)
        items[n++] = (edAgentItem_t){ ed_agent_buttons[AGENT_SHOW].label, AGENT_SHOW, Ed_AgentHere(c) };
    if (made) items[n++] = (edAgentItem_t){ ed_agent_buttons[back].label, back, Ed_AgentTop(c, !done) };
    if (made && done) items[n++] = (edAgentItem_t){ ed_agent_buttons[AGENT_KEEP].label, AGENT_KEEP, true };
    if (c->state == AGENT_PENDING) {
        items[n++] = (edAgentItem_t){ ed_agent_buttons[AGENT_ACCEPT].label, AGENT_ACCEPT, true };
        items[n++] = (edAgentItem_t){ ed_agent_buttons[AGENT_REJECT].label, AGENT_REJECT, Ed_AgentTop(c, false) };
    }
    nk_layout_row_begin(nk, NK_STATIC, ED_AGENT_ROW, 2);
    struct nk_rect const top = nk_widget_bounds(nk); /* a hairline over the card: a spacing row is a text row tall */
    nk_stroke_line(nk_window_get_canvas(nk), top.x, top.y - 2, top.x + w, top.y - 2, 1.0f, t->border_subtle);
    Ed_AgentBadge(nk, c);
    nk_layout_row_push(nk, MAX(80.0f, w - ED_AGENT_BADGE - nk->style.window.spacing.x));
    nk_label_colored(nk, c->name, NK_TEXT_LEFT, c->state == AGENT_REVERTED || c->state == AGENT_REJECTED ? t->text_muted : t->text);
    nk_layout_row_end(nk);
    switch (Ed_AgentFlow(nk, items, n, w)) {
    case AGENT_SHOW: Ed_AgentShow(c); break;
    case AGENT_REVERT: Ed_AgentRevert(c, false); break;
    case AGENT_RESTORE: Ed_AgentRevert(c, true); break;
    case AGENT_KEEP: c->state = AGENT_KEPT; break;
    case AGENT_ACCEPT: Ed_AgentDecide(c, true); break;
    case AGENT_REJECT: Ed_AgentDecide(c, false); break;
    case AGENT_CHIP: break;
    }
    if (c->error[0]) {
        nk_layout_row_dynamic(nk, ED_AGENT_ROW - 6.0f, 1);
        nk_label_colored(nk, c->error, NK_TEXT_LEFT, t->danger);
    }
}

/* The finished cards let go, and the count of queries; a running request's card stays. */
static void Ed_AgentClear(void) {
    for (uint32_t i = eda.busy; i < eda.count; i++) free(eda.cards[i].refs);
    eda.count = eda.busy, eda.queries = 0;
}

/* Keep the controls on one line when they fit. In a narrow dock put the two toggles together above Pin and
 * Clear, with the counts below. The header must stay reachable even with a very short drawer at 200% scale. */
static int Ed_AgentHeader(struct nk_context *nk, float w, cstring_t head) {
    float const gap = nk->style.window.spacing.x, ask = Ed_AgentAskWidth(), follow = Ed_FollowWidth();
    float const pin = Ed_ContextPinWidth(), room = w - follow - ask - pin - ED_AGENT_CLEAR - 4 * gap;
    bool const counts = room >= Ed_TextWidth(head), split = room < 0;
    nk_layout_row_begin(nk, NK_STATIC, ED_AGENT_HEAD, split ? 2 : 4 + counts);
    if (counts) {
        nk_layout_row_push(nk, room);
        nk_label_colored(nk, head, NK_TEXT_LEFT, Edp_Theme()->text_muted);
    }
    nk_layout_row_push(nk, follow);
    Ed_FollowToggle(nk);
    nk_layout_row_push(nk, ask);
    Ed_AgentAskToggle(nk);
    if (split) {
        nk_layout_row_end(nk);
        nk_layout_row_begin(nk, NK_STATIC, ED_AGENT_HEAD, 2);
    }
    nk_layout_row_push(nk, pin);
    Ed_ContextPin(nk);
    nk_layout_row_push(nk, ED_AGENT_CLEAR);
    if (nk_button_label(nk, "Clear")) Ed_AgentClear();
    nk_layout_row_end(nk);
    if (!counts) {
        nk_layout_row_dynamic(nk, ED_AGENT_HEAD, 1);
        nk_label_colored(nk, head, NK_TEXT_LEFT, Edp_Theme()->text_muted);
    }
    return 1 + split + !counts;
}

/* The panel header, the pin while one is kept, then the cards. */
static void Ed_AgentPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    edpTheme_t const *t = Edp_Theme();
    char head[96], pin[192];
    (void)panel;
    if (nk_begin(nk, "ed_agent_panel", bounds, Ed_BarFlags() & ~(nk_flags)NK_WINDOW_NO_SCROLLBAR)) {
        uint32_t shown = 0;
        FOR_LOOP(i, eda.count) shown += Ed_AgentSeen(&eda.cards[i]);
        Ed_ContextSummary(pin, sizeof(pin));
        snprintf(head, sizeof(head), "%u request%s, %u read-only", shown, shown == 1 ? "" : "s", eda.queries);
        int const rows = Ed_AgentHeader(nk, nk_window_get_content_region(nk).w, head) + (pin[0] != 0);
        if (pin[0]) nk_layout_row_dynamic(nk, ED_AGENT_HEAD, 1), nk_label_colored(nk, pin, NK_TEXT_LEFT, t->accent);
        nk_layout_row_dynamic(nk, MAX(40.0f, bounds.h - rows * (ED_AGENT_HEAD + 4.0f) - ED_AGENT_EDGE), 1);
        if (nk_group_begin(nk, "ed_agent_cards", NK_WINDOW_BORDER)) {
            /* only while there is nothing to show: an empty row still takes its height above the cards */
            if (!shown) nk_layout_row_dynamic(nk, 20.0f, 1), nk_label_colored(nk, "No AI edits yet. What an AI changes through the editor's bridge shows here as it runs.", NK_TEXT_LEFT, t->text_muted);
            /* A scrollable drawer leaves less width inside the group. Using the dock width added a horizontal bar. */
            float const width = nk_window_get_content_region(nk).w;
            FOR_LOOP(i, eda.count) if (Ed_AgentSeen(&eda.cards[i])) Ed_AgentCard(nk, &eda.cards[i], width);
            nk_group_end(nk);
        }
    }
    nk_end(nk);
}

/* The pill's text: the request runs, or waits for the user's review */
static cstring_t Ed_AgentPillText(void) { return Ed_AgentRunning() ? ED_AGENT_PILL : ED_REVIEW_PILL; }
float Ed_AgentPillWidth(void) { return eda.busy ? Ed_TextWidth(Ed_AgentPillText()) + 2 * ED_AGENT_PAD : 0; }

void Ed_AgentPill(struct nk_context *nk) {
    if (!eda.busy) return nk_spacing(nk, 1);
    if (Edp_ButtonPill(nk, Ed_AgentPillText(), true)) Ed_WorkspaceActivatePanel("wc3.agent");
}

void Ed_AgentInit(void) {
    memset(&eda, 0, sizeof(eda));
    Ed_ContextInit();
    Ed_FollowInit();
    Ed_AgentReviewInit(); /* Ask first as the last session left it */
    Edp_PanelRegister(Ed_WorkspaceDock(), &(edpPanel_t){
        .id = "wc3.agent", .title = "Agent", .slot = EDP_SLOT_BOTTOM, .order = 1, .open = true,
        .draw = Ed_AgentPanelDraw,
    });
    Ed_HistoryPanelInit(); /* its tab after the Agent's */
}

void Ed_AgentShutdown(void) {
    Ed_ContextShutdown();
    eda.busy = false, Ed_AgentClear();
    memset(&eda, 0, sizeof(eda));
}
