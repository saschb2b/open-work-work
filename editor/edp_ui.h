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

typedef enum {
    EDP_TOAST_INFO,
    EDP_TOAST_SUCCESS,
    EDP_TOAST_WARNING,
    EDP_TOAST_ERROR
} edpToastKind_t;

void Edp_ToastInit(void);
void Edp_Toast(edpToastKind_t kind, cstring_t msg);
void Edp_ToastTick(uint32_t msec);
void Edp_ToastDraw(struct nk_context *nk, float win_w, float win_h);
uint32_t Edp_ToastCount(void);

bool Edp_ButtonAccent(struct nk_context *nk, cstring_t label);
bool Edp_ButtonPill(struct nk_context *nk, cstring_t label, bool active);
bool Edp_ModalBegin(struct nk_context *nk, cstring_t id, cstring_t title, float w, float h, float win_w, float win_h);
void Edp_ModalEnd(struct nk_context *nk);
int Edp_ModalButtons(struct nk_context *nk, cstring_t const *labels, uint32_t count);

#endif
