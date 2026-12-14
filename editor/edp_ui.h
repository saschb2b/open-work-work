/*
 * edp_ui.h - modern UI chrome helpers: fading toast notifications, responsive modal dialogs, accented primary buttons
 * and pill toggles for the editor platform (editor/).
 */
#ifndef edp_ui_h
#define edp_ui_h

#include "editor/edp_nk.h"
#include "common/shared.h"

#define EDP_MAX_TOASTS 6     // stacked non-blocking toast notifications
#define EDP_TOAST_TEXT 192   // bytes; toast message buffer
#define EDP_TOAST_MS 3600    // milliseconds; toast display duration before auto-dismissal
#define EDP_TOAST_ACTS 2     // buttons one toast offers at most: the melee notice's "What changes?" and Undo
#define EDP_TOAST_LABEL 64   // bytes; one button's label
#define EDP_TOAST_ACT_MS 12000 // milliseconds; a toast with buttons asks for a decision, not a glance: about Gmail's
                               // Undo bar, paused while the pointer is over it

typedef enum {
    EDP_TOAST_INFO,
    EDP_TOAST_SUCCESS,
    EDP_TOAST_WARNING,
    EDP_TOAST_ERROR
} edpToastKind_t;

/* A toast's button was pressed: act is its index in acts. The toast is gone by then, so fn may raise another. */
typedef void (*edpToastFn_t)(uint32_t act, void *user);

/* A toast with buttons (docs/editor/melee-toast.md): what Edp_ToastAction shows; the strings are copied. */
typedef struct {
    edpToastKind_t kind;
    cstring_t msg;
    cstring_t acts[EDP_TOAST_ACTS]; /* NULL ends the list; none: a passive notice */
    edpToastFn_t fn;
    void *user;
} edpToastAct_t;

void Edp_ToastInit(void);
void Edp_Toast(edpToastKind_t kind, cstring_t msg);
/* A toast, with buttons when t has acts: its id, which its owner dismisses it by once the actions no longer apply;
 * 0 for an empty message. */
uint32_t Edp_ToastAction(edpToastAct_t const *t);
void Edp_ToastDismiss(uint32_t id);
bool Edp_ToastShown(uint32_t id);
void Edp_ToastTick(uint32_t msec);
void Edp_ToastDraw(struct nk_context *nk, float win_w, float win_h);
/* Before a frame's input: a window that closed at the last frame's end (nk_clear) handed the focus to the top window,
 * a toast; the window under the toasts gets it back, so the frame's keys reach it (edp_ui.c, Edp_ToastUnblock). */
void Edp_ToastSettle(struct nk_context *nk);
uint32_t Edp_ToastCount(void);

bool Edp_ButtonAccent(struct nk_context *nk, cstring_t label);
bool Edp_ButtonPill(struct nk_context *nk, cstring_t label, bool active);
bool Edp_ModalBegin(struct nk_context *nk, cstring_t id, cstring_t title, float w, float h, float win_w, float win_h);
void Edp_ModalEnd(struct nk_context *nk);
int Edp_ModalButtons(struct nk_context *nk, cstring_t const *labels, uint32_t count);

#endif
