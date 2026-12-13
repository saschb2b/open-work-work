/*
 * hud_frame_target.c — the wire number of a frame another frame names, such as the button Enter in an edit box
 * clicks or a button a box or a list gates (uiEditBox_t.enterTarget and .enables, uiListBox_t.enables; #843).
 */
#include "hud_local.h"

/* hud.c numbers frames as they are written, so a target has a number only once it went out before the frame naming
 * it; one that did not leaves that control without it, which is logged rather than dropped silently. */
uint32_t UI_WrittenTarget(frameDef_t const *frame, frameDef_t const *target) {
    uint32_t const number = target ? UI_GetWrittenFrameNumber(target) : 0;
    if (target && !number)
        fprintf(stderr, "UI: %s names %s, not written before it\n", frame->Name, target->Name);
    return number;
}
