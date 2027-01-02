#ifndef OPTIONS_KEYS_H
#define OPTIONS_KEYS_H

/* The hotkey letters of the buttons that lead to the Options pages, in the main menu and in the in-game dialog
 * (docs/options-pages.md). */
#include "common/options_pages.h"

/* True when no other button under `list` answers to the letter. */
static inline bool OptionsPage_KeyFree(frameDef_t const *list, frameDef_t const *button, char letter) {
    FOR_LOOP(i, MAX_UI_CLASSES) {
        frameDef_t const *up = frames[i].Parent;
        cstring_t const key = frames[i].Control.ShortcutKey;
        if (!frames[i].inuse || &frames[i] == button || !key[0] || key[1] || (key[0] | 32) != (letter | 32)) continue;
        while (up && up != list) up = up->Parent;
        if (up) return false;
    }
    return true;
}

/* A button's words with its hotkey in white, as retail writes one ("|CffffffffV|Rideo"). It keeps the letter the words
 * mark unless another button under `list` has it (English Previous Menu has Multiplayer's M), and takes the first free
 * letter of its words then; none free, or none on a keyboard, and it has no hotkey and no white letter. */
static inline void OptionsPage_Hotkey(frameDef_t *button, frameDef_t const *list, cstring_t words) {
    frameDef_t *text = button->TextStorage[0] ? UI_FindChildFrame(button, button->TextStorage) : NULL;
    char plain[sizeof(UINAME)] = { 0 };
    uint32_t len = 0, at = 0;
    bool marked = false;
    button->Control.ShortcutKey[0] = '\0';
    for (cstring_t c = UI_GetString(words); *c && len + 1 < sizeof(plain);) {
        if (c[0] == '|' && (c[1] | 32) == 'c' && strlen(c) > 10) {
            if (!marked) at = len;
            marked = true, c += 10; /* |Caarrggbb */
        } else if (c[0] == '|' && (c[1] | 32) == 'r') {
            c += 2;
        } else {
            plain[len++] = *c++;
        }
    }
    for (uint32_t i = 0; i <= len; i++) { /* the marked letter, then each letter from the first */
        uint32_t const n = i ? i - 1 : at;
        char const letter = plain[n];
        if ((letter | 32) < 'a' || (letter | 32) > 'z' || !OptionsPage_KeyFree(list, button, letter)) continue;
        if (text) UI_SetText(text, "%.*s|Cffffffff%c|R%s", (int)n, plain, letter, plain + n + 1);
        snprintf(button->Control.ShortcutKey, sizeof(button->Control.ShortcutKey), "%c", letter & ~32);
        return;
    }
    if (text) UI_SetText(text, "%s", plain);
}

#endif
