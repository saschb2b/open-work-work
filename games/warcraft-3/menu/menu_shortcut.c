/*
 * menu_shortcut.c — the keys that press the glue buttons, as in 1.29.2: a button's white letter, and Tab with Return
 *
 * The FDFs name the letter with ControlShortcutKey, already in the player's language, and the way of Tab with
 * TabFocusDefault and TabFocusNext. The menu drew the letters and read all of it in, but asked for it nowhere, so no key
 * but Escape and Return did anything (#3372). The windows of a running game have a reader of their own,
 * client/cl_window.c. Measured: docs/games/warcraft-3/menu-keys.md.
 */

#include "menu_local.h"
#include "client/keys.h"

#define UI_TAB_STOPS 32 // frames on one way of Tab; the longest retail has, Single Player's, names 11

static frameDef_t const *tab_focus; /* the button Tab stopped at last; it holds while a click could reach it */

static bool UI_IsEditBox(frameDef_t const *f) { return f->Type == FT_EDITBOX || f->Type == FT_GLUEEDITBOX || f->Type == FT_SLASHCHATBOX; }

/* Whether the keyboard may use the frame now: a button or an edit box that a click on its middle would reach. So a hidden
 * or greyed one, one behind a dialog and one under an open list are left alone the same way as with the mouse. */
static bool UI_KeyReaches(frameDef_t const *frame) {
    rect_t rect;
    return (frame->OnClick[0] || UI_IsEditBox(frame)) && UI_FrameLaidOutRect(frame, &rect) &&
        UI_HitTest(rect.x + rect.w * 0.5f, rect.y + rect.h * 0.5f) == frame;
}

/* A click on the button. What it opens starts without a focus. */
static bool UI_KeyPress(frameDef_t *button) {
    tab_focus = NULL;
    button->event_handler(button, MENU_MOUSE_DOWN, 0, 0, 1);
    button->event_handler(button, MENU_MOUSE_UP, 0, 0, 1);
    return true;
}

/* The button's letter as a key event has it, in lower case, or 0. A layout may hold the name of a string in its place
 * (KEY_SAVE_E). A letter outside ASCII never gets here: the client has no key code for it (CL_SDLKeyToKeyCode). */
static int UI_ShortcutOf(frameDef_t const *frame) {
    cstring_t key = frame->Control.ShortcutKey;
    if (key[0] && key[1]) key = UI_GetString(key);
    return key[0] && !key[1] ? key[0] >= 'A' && key[0] <= 'Z' ? key[0] + 32 : key[0] : 0;
}

/* Where Tab goes on from a frame: to the one TabFocusNext names. The main menu's Single Player names a button no layout
 * has, and 1.29.2 goes on to the next one of the file that has a place on the way. NULL ends the way. */
static frameDef_t *UI_TabNext(frameDef_t const *frame) {
    frameDef_t *next;
    if (!frame->Control.TabFocusNext[0]) return NULL;
    next = UI_FindFrameNear(frame, frame->Control.TabFocusNext);
    if (next) return next;
    for (next = (frameDef_t *)frame + 1; next < frames + MAX_UI_CLASSES; next++)
        if (next->inuse && next->Control.TabFocusNext[0]) return next;
    return NULL;
}

/* Where Tab stops, in its order: the way from the first default frame that comes past one the keyboard reaches. The
 * frames of other screens are loaded too, and an open dialog has a default of its own. */
static uint32_t UI_TabStops(frameDef_t *stops[UI_TAB_STOPS]) {
    uint32_t count = 0;
    for (frameDef_t *start = frames; !count && start < frames + MAX_UI_CLASSES; start++) {
        frameDef_t *way[UI_TAB_STOPS], *frame = start;
        uint32_t steps = 0;
        if (!start->inuse || !start->Control.TabFocusDefault) continue;
        while (frame && steps < UI_TAB_STOPS) {
            FOR_LOOP(i, steps) if (way[i] == frame) frame = NULL;
            if (!frame) break; /* round: the last one names the first */
            way[steps++] = frame;
            if (UI_KeyReaches(frame)) stops[count++] = frame;
            frame = UI_TabNext(frame);
        }
    }
    return count;
}

/* Tab to the next stop, Shift+Tab to the one before it, round at either end. The first press goes to the first stop. */
static bool UI_TabTo(bool back) {
    frameDef_t *stops[UI_TAB_STOPS], *stop;
    uint32_t const count = UI_TabStops(stops);
    uint32_t at = 0;
    while (at < count && stops[at] != tab_focus && !UI_EditHasFocus(stops[at])) at++;
    if (!count) return false;
    stop = stops[at == count ? 0 : (at + (back ? count - 1 : 1)) % count];
    UI_ClearEditFocus();
    UI_EditboxFocusOnHit(stop); /* an edit box takes the letters; a button only waits for Return */
    tab_focus = UI_IsEditBox(stop) ? NULL : stop;
    return true;
}

bool UI_HasTabFocus(frameDef_t const *frame) { return frame == tab_focus; }
void UI_ClearTabFocus(void) { tab_focus = NULL; }

/* A key press for the screen's buttons; false when it is for none of them. What is typed in an edit box belongs to the
 * box, but for Tab, which leaves it. */
bool UI_ButtonKey(int key, uint32_t mods) {
    if (mods & (KEY_MOD_CTRL | KEY_MOD_ALT)) return false;
    if (tab_focus && !UI_KeyReaches(tab_focus)) tab_focus = NULL;
    if (key == K_TAB) return UI_TabTo(mods & KEY_MOD_SHIFT);
    if (UI_EditHasFocus(NULL)) return false;
    if (tab_focus && (key == K_ENTER || key == K_SPACE)) return UI_KeyPress((frameDef_t *)tab_focus);
    FOR_LOOP(i, MAX_UI_CLASSES)
        if (frames[i].inuse && UI_ShortcutOf(&frames[i]) == key && UI_KeyReaches(&frames[i])) return UI_KeyPress(&frames[i]);
    return false;
}
