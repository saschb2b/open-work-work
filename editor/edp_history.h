/*
 * edp_history.h - game-neutral polymorphic undo/redo stack for the editor platform (editor/).
 * Domain modules push heap-allocated operations carrying an edpUndoVtbl_t (apply, free, label, optional merge),
 * eliminating the need to edit any shared union or enum when adding new edit kinds. Supports nested transactions
 * (Edp_HistoryBeginGroup / EndGroup) and save-point dirty tracking.
 */
#ifndef edp_history_h
#define edp_history_h

#include "common/shared.h"

#define EDP_HISTORY_MAX 256   // operations; bounded ring of undoable steps before the oldest is dropped
#define EDP_GROUP_DEPTH 8     // nested transaction groups allowed at once
#define EDP_UNDO_LABEL 128    // bytes; human-readable label buffer for menu/tooltip display

typedef struct edpUndoOp_s edpUndoOp_t;

typedef struct {
    void (*apply)(edpUndoOp_t *op, bool forward);
    void (*free)(edpUndoOp_t *op);
    void (*label)(edpUndoOp_t const *op, char *out, size_t size);
    bool (*merge)(edpUndoOp_t *prev, edpUndoOp_t const *next); /* optional: return true if merged into prev */
} edpUndoVtbl_t;

/* Embed at offset 0 of any domain operation struct (or use payload directly for lightweight ops). */
struct edpUndoOp_s {
    edpUndoVtbl_t const *vtbl;
    void *payload;
};

typedef struct {
    char name[EDP_UNDO_LABEL];
    ARRAY(edpUndoOp_t *, ops);
} edpUndoGroup_t;

typedef struct {
    edpUndoOp_t *ops[EDP_HISTORY_MAX];
    uint32_t done, count;
    int32_t saved;            /* done count at last save; -1 once that state has been evicted or overwritten */
    uint32_t limit;           /* active capacity (defaults to EDP_HISTORY_MAX) */
    uint32_t group_depth;
    edpUndoGroup_t groups[EDP_GROUP_DEPTH];
} edpHistory_t;

void Edp_HistoryInit(edpHistory_t *h, uint32_t limit);
void Edp_HistoryClear(edpHistory_t *h);
void Edp_HistoryPush(edpHistory_t *h, edpUndoOp_t *op, bool apply_now);
bool Edp_HistoryUndo(edpHistory_t *h);
bool Edp_HistoryRedo(edpHistory_t *h);
bool Edp_HistoryCanUndo(edpHistory_t const *h);
bool Edp_HistoryCanRedo(edpHistory_t const *h);
bool Edp_HistoryDirty(edpHistory_t const *h);
void Edp_HistoryMarkSaved(edpHistory_t *h);
cstring_t Edp_HistoryUndoLabel(edpHistory_t const *h, char *out, size_t size);
cstring_t Edp_HistoryRedoLabel(edpHistory_t const *h, char *out, size_t size);
void Edp_HistoryBeginGroup(edpHistory_t *h, cstring_t name);
void Edp_HistoryEndGroup(edpHistory_t *h);

#endif
