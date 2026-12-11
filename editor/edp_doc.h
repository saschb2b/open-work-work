/*
 * edp_doc.h - game-neutral multi-tab document manager for the editor platform (editor/).
 * Tracks open documents in a top tab strip with active-tab highlight, dirty indicator, close button and '+' new
 * button. Domain modules attach an opaque payload per tab and supply activate/deactivate/close hooks.
 */
#ifndef edp_doc_h
#define edp_doc_h

#include "editor/edp_nk.h"
#include "common/shared.h"

#define EDP_MAX_DOCS 16        // simultaneously open document tabs
#define EDP_DOC_TITLE_MAX 128  // bytes; short tab label (filename or Untitled)

typedef struct {
    uint32_t id;
    char title[EDP_DOC_TITLE_MAX];
    PATHSTR path;
    bool dirty;
    void *user;
} edpDocTab_t;

typedef struct {
    void (*on_activate)(uint32_t id, void *user);
    void (*on_deactivate)(uint32_t id, void *user);
    void (*on_close_request)(uint32_t id, void *user);
    void (*on_new_request)(void);
} edpDocCallbacks_t;

typedef struct {
    edpDocTab_t tabs[EDP_MAX_DOCS];
    uint32_t count;
    int32_t active; /* index into tabs[], -1 when none open */
    uint32_t next_id;
    edpDocCallbacks_t cb;
} edpDocMgr_t;

void Edp_DocsInit(edpDocMgr_t *m, edpDocCallbacks_t const *cb);
void Edp_DocsShutdown(edpDocMgr_t *m);
uint32_t Edp_DocsAdd(edpDocMgr_t *m, cstring_t title, cstring_t path, void *user, bool activate);
bool Edp_DocsRemove(edpDocMgr_t *m, uint32_t id);
bool Edp_DocsActivate(edpDocMgr_t *m, uint32_t id);
int32_t Edp_DocsFind(edpDocMgr_t const *m, uint32_t id);
int32_t Edp_DocsFindPath(edpDocMgr_t const *m, cstring_t path);
edpDocTab_t *Edp_DocsActive(edpDocMgr_t *m);
void Edp_DocsUpdate(edpDocMgr_t *m, uint32_t id, cstring_t title, cstring_t path, bool dirty);
void Edp_DocsDrawBar(edpDocMgr_t *m, struct nk_context *nk, struct nk_rect bounds, bool modal_lock);

#endif
