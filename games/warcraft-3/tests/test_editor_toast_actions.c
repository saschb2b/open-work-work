/*
 * test_editor_toast_actions.c - the platform's toasts with action buttons (editor/edp_ui.c, docs/editor/melee-toast.md):
 * each has an id its owner dismisses it by once its actions no longer apply, it stays on screen longer than a passive
 * notice, and a full queue drops the oldest toast rather than the new one. The buttons' clicks are driven through the
 * editor in test_editor_melee_toast.c.
 */
#include "editor/edp.h"
#include "test.h"

static uint32_t tta_calls;

static void TTA_Act(uint32_t act, void *user) { (void)act, (void)user, tta_calls++; }

TEST(editor_toast_actions, ids_dismiss_and_lifetime) {
    Edp_ToastInit();
    uint32_t const a = Edp_ToastAction(&(edpToastAct_t){ .kind = EDP_TOAST_WARNING, .msg = "Edit ended it", .acts = { "Why?", "Undo" }, .fn = TTA_Act });
    uint32_t const b = Edp_ToastAction(&(edpToastAct_t){ .kind = EDP_TOAST_INFO, .msg = "Second", .acts = { "Undo" }, .fn = TTA_Act });
    T_ASSERT(a && b && a != b);
    T_ASSERT(Edp_ToastShown(a) && Edp_ToastShown(b));
    T_EQ(Edp_ToastAction(&(edpToastAct_t){ .kind = EDP_TOAST_INFO, .msg = "" }), 0u); /* nothing to say: no toast */
    Edp_Toast(EDP_TOAST_INFO, "Passive");
    T_EQ(Edp_ToastCount(), 3u);
    Edp_ToastDismiss(b);
    T_ASSERT(Edp_ToastShown(a) && !Edp_ToastShown(b));
    T_EQ(Edp_ToastCount(), 2u);
    Edp_ToastDismiss(b); /* gone already: nothing else goes */
    Edp_ToastDismiss(0);
    T_EQ(Edp_ToastCount(), 2u);
    /* a passive notice is read at a glance; one with buttons asks for a decision and stays */
    Edp_ToastTick(EDP_TOAST_MS + 10);
    T_ASSERT(Edp_ToastShown(a));
    T_EQ(Edp_ToastCount(), 1u);
    Edp_ToastTick(EDP_TOAST_ACT_MS);
    T_ASSERT(!Edp_ToastShown(a));
    T_EQ(Edp_ToastCount(), 0u);
    /* a full queue drops its oldest toast, which then no longer counts as shown */
    uint32_t const old = Edp_ToastAction(&(edpToastAct_t){ .kind = EDP_TOAST_INFO, .msg = "Oldest", .acts = { "Undo" }, .fn = TTA_Act });
    FOR_LOOP(i, EDP_MAX_TOASTS) Edp_Toast(EDP_TOAST_INFO, "Notice");
    T_ASSERT(!Edp_ToastShown(old));
    T_EQ(Edp_ToastCount(), (uint32_t)EDP_MAX_TOASTS);
    T_EQ(tta_calls, 0u); /* no button was pressed: no action ran */
    Edp_ToastInit();
}
