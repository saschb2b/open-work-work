/*
 * edp_history.c - polymorphic undo/redo stack with transaction grouping and op merging (editor/edp_history.h).
 */
#include "editor/edp_history.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    edpUndoOp_t base;
    char name[EDP_UNDO_LABEL];
    ARRAY(edpUndoOp_t *, items);
} edpGroupOp_t;

static void Edp_OpFree(edpUndoOp_t *op) {
    if (!op) return;
    if (op->vtbl->free) op->vtbl->free(op);
    else free(op);
}

static void Edp_GroupApply(edpUndoOp_t *base, bool forward) {
    edpGroupOp_t *g = (edpGroupOp_t *)base;
    uint32_t const n = ARRAY_COUNT(g->items);
    if (forward) FOR_LOOP(i, n) g->items[i]->vtbl->apply(g->items[i], true);
    else for (uint32_t i = n; i-- > 0;) g->items[i]->vtbl->apply(g->items[i], false);
}

static void Edp_GroupFree(edpUndoOp_t *base) {
    edpGroupOp_t *g = (edpGroupOp_t *)base;
    FOR_LOOP(i, ARRAY_COUNT(g->items)) Edp_OpFree(g->items[i]);
    free(g->items), free(g);
}

static void Edp_GroupLabel(edpUndoOp_t const *base, char *out, size_t size) {
    edpGroupOp_t const *g = (edpGroupOp_t const *)base;
    if (g->name[0]) snprintf(out, size, "%s", g->name);
    else if (ARRAY_COUNT(g->items)) g->items[0]->vtbl->label(g->items[0], out, size);
    else out[0] = '\0';
}

static edpUndoVtbl_t const edp_group_vtbl = {
    .apply = Edp_GroupApply,
    .free = Edp_GroupFree,
    .label = Edp_GroupLabel,
};

void Edp_HistoryInit(edpHistory_t *h, uint32_t limit) {
    memset(h, 0, sizeof(*h));
    h->limit = limit && limit <= EDP_HISTORY_MAX ? limit : EDP_HISTORY_MAX;
}

void Edp_HistoryClear(edpHistory_t *h) {
    FOR_LOOP(i, h->count) Edp_OpFree(h->ops[i]);
    FOR_LOOP(d, h->group_depth) {
        FOR_LOOP(i, ARRAY_COUNT(h->groups[d].ops)) Edp_OpFree(h->groups[d].ops[i]);
        free(h->groups[d].ops);
    }
    uint32_t const lim = h->limit ? h->limit : EDP_HISTORY_MAX;
    memset(h, 0, sizeof(*h));
    h->limit = lim;
}

static void Edp_HistoryCommit(edpHistory_t *h, edpUndoOp_t *op) {
    if (!h->limit) h->limit = EDP_HISTORY_MAX;
    for (uint32_t i = h->done; i < h->count; i++) Edp_OpFree(h->ops[i]), h->ops[i] = NULL;
    h->count = h->done;
    if (h->saved > (int32_t)h->done) h->saved = -1;
    /* Attempt coalescing consecutive compatible edits (e.g. continuous typing or drag nudges) when not at save point. */
    if (h->done > 0 && (int32_t)h->done != h->saved) {
        edpUndoOp_t *prev = h->ops[h->done - 1];
        if (prev->vtbl == op->vtbl && prev->vtbl->merge && prev->vtbl->merge(prev, op)) {
            Edp_OpFree(op);
            return;
        }
    }
    if (h->count == h->limit) {
        Edp_OpFree(h->ops[0]);
        memmove(h->ops, h->ops + 1, (h->count - 1) * sizeof(*h->ops));
        h->count--, h->done--;
        h->saved = h->saved > 0 ? h->saved - 1 : -1;
    }
    h->ops[h->done++] = op, h->count = h->done;
}

void Edp_HistoryPush(edpHistory_t *h, edpUndoOp_t *op, bool apply_now) {
    if (!op) return;
    if (apply_now) op->vtbl->apply(op, true);
    if (h->group_depth > 0) {
        edpUndoGroup_t *grp = &h->groups[h->group_depth - 1];
        uint32_t const n = ARRAY_COUNT(grp->ops);
        edpUndoOp_t **grown = realloc(grp->ops, (n + 1) * sizeof(*grown));
        if (!grown) {
            fprintf(stderr, "editor: out of memory appending undo group item\n");
            Edp_OpFree(op);
            return;
        }
        grp->ops = grown, grp->ops[n] = op, ARRAY_COUNT(grp->ops) = n + 1;
        return;
    }
    Edp_HistoryCommit(h, op);
}

bool Edp_HistoryUndo(edpHistory_t *h) {
    if (!h->done) return false;
    edpUndoOp_t *op = h->ops[--h->done];
    op->vtbl->apply(op, false);
    return true;
}

bool Edp_HistoryRedo(edpHistory_t *h) {
    if (h->done >= h->count) return false;
    h->ops[h->done]->vtbl->apply(h->ops[h->done], true);
    h->done++;
    return true;
}

bool Edp_HistoryCanUndo(edpHistory_t const *h) { return h->done > 0; }
bool Edp_HistoryCanRedo(edpHistory_t const *h) { return h->done < h->count; }
bool Edp_HistoryDirty(edpHistory_t const *h) { return h->saved != (int32_t)h->done; }
void Edp_HistoryMarkSaved(edpHistory_t *h) { h->saved = (int32_t)h->done; }

cstring_t Edp_HistoryUndoLabel(edpHistory_t const *h, char *out, size_t size) {
    if (!h->done) return out[0] = '\0', out;
    h->ops[h->done - 1]->vtbl->label(h->ops[h->done - 1], out, size);
    return out;
}

cstring_t Edp_HistoryRedoLabel(edpHistory_t const *h, char *out, size_t size) {
    if (h->done >= h->count) return out[0] = '\0', out;
    h->ops[h->done]->vtbl->label(h->ops[h->done], out, size);
    return out;
}

void Edp_HistoryBeginGroup(edpHistory_t *h, cstring_t name) {
    if (h->group_depth >= EDP_GROUP_DEPTH) {
        fprintf(stderr, "editor: undo group nesting exceeded %d\n", EDP_GROUP_DEPTH);
        return;
    }
    edpUndoGroup_t *grp = &h->groups[h->group_depth++];
    snprintf(grp->name, sizeof(grp->name), "%s", name ? name : "");
    grp->ops = NULL, ARRAY_COUNT(grp->ops) = 0;
}

void Edp_HistoryEndGroup(edpHistory_t *h) {
    if (!h->group_depth) return;
    edpUndoGroup_t *grp = &h->groups[--h->group_depth];
    uint32_t const n = ARRAY_COUNT(grp->ops);
    if (!n) {
        free(grp->ops), grp->ops = NULL, ARRAY_COUNT(grp->ops) = 0;
        return;
    }
    if (n == 1 && !grp->name[0]) {
        edpUndoOp_t *only = grp->ops[0];
        free(grp->ops), grp->ops = NULL, ARRAY_COUNT(grp->ops) = 0;
        Edp_HistoryPush(h, only, false);
        return;
    }
    edpGroupOp_t *g = calloc(1, sizeof(*g));
    if (!g) {
        fprintf(stderr, "editor: out of memory finalizing undo group\n");
        FOR_LOOP(i, n) Edp_OpFree(grp->ops[i]);
        free(grp->ops), grp->ops = NULL, ARRAY_COUNT(grp->ops) = 0;
        return;
    }
    g->base.vtbl = &edp_group_vtbl;
    snprintf(g->name, sizeof(g->name), "%s", grp->name);
    g->items = grp->ops, ARRAY_COUNT(g->items) = n;
    grp->ops = NULL, ARRAY_COUNT(grp->ops) = 0;
    Edp_HistoryPush(h, &g->base, false);
}
