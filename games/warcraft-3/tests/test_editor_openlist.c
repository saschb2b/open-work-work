/*
 * test_editor_openlist.c - the Open dialog's list by keyboard (games/warcraft-3/editor/ed_openlist.c,
 * docs/editor/open-list.md) with test_editor.h's hand, in each edition, on the fixture's maps below Maps\Codec (six of
 * them): one row of the list is always the chosen one, the first match after the filter changed, Up and Down move
 * it, and Return or OK opens it. Return opened the filter's text itself, which is no map.
 */
#include <string.h>

#include "test_editor.h"

#define TL_ROWS 8 // list rows a step keeps: the six maps below Maps\Codec and room to see one too many

static char tl_rows[TL_ROWS][MAX_PATHLEN]; /* the list as drawn after the filter was typed */
static uint32_t tl_count, tl_downs;

/* A key pressed and let go: Nuklear counts a key as pressed again only after it went up. */
static void TL_Key(SDL_Keycode sym) {
    TE_Key(sym, 0);
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYUP, .state = SDL_RELEASED, .keysym = { .sym = sym } } });
}

/* The map paths the frame drew, top down, into tl_rows: the list's rows, not the status bar's line, which begins
 * with the open map's path and goes on with its counts. */
static void TL_Read(void) {
    tl_count = 0;
    FOR_LOOP(i, te.num_texts)
        if (!strncmp(te.texts[i].text, "Maps\\", 5) && !strchr(te.texts[i].text, ' ') && tl_count < TL_ROWS)
            snprintf(tl_rows[tl_count++], sizeof(*tl_rows), "%s", te.texts[i].text);
}

/* Ctrl+O and the filter typed over what the field holds (the folder of the map opened before, docs/editor/
 * last-folder.md), then the list read: true once that is done (four steps). */
static bool TL_Filtered(uint32_t *at, cstring_t filter) {
    if (*at == 0) TE_Key(SDLK_o, KMOD_LCTRL), ++*at;
    else if (*at == 1 && ed.dialog == DLG_OPEN) TE_Key(SDLK_a, KMOD_LCTRL), ++*at;
    else if (*at == 2) TE_Type(filter), ++*at;
    else if (*at == 3) TL_Read(), ++*at;
    return *at == 4;
}

/* Four times Open with "Codec\" typed. Down, Return: the second map. Return alone: the first. Down eight times (it
 * stops at the last), Up, Return: the one before the last. Down, then a T typed: the filter changed, so the chosen
 * row is the first match again, the only one, and OK by mouse opens it. */
static void TL_Step(void) {
    static uint32_t at;
    switch (te.stage) {
    case 0: at = 0, tl_downs = 0, te.stage++; break;
    case 1:
        if (!TL_Filtered(&at, "Codec\\")) break;
        T_EQ(tl_count, 6u);
        TL_Key(SDLK_DOWN), te.stage++;
        break;
    case 2: TL_Key(SDLK_RETURN), te.stage++; break;
    case 3:
        T_EQ(ed.dialog, DLG_NONE);
        T_STREQ(ed.pending, tl_rows[1]);
        at = 0, te.stage++;
        break;
    case 4: if (TL_Filtered(&at, "Codec\\")) TL_Key(SDLK_RETURN), te.stage++; break;
    case 5:
        T_STREQ(ed.pending, tl_rows[0]);
        at = 0, te.stage++;
        break;
    case 6: if (TL_Filtered(&at, "Codec\\")) te.stage++; break;
    case 7:
        if (tl_downs++ < 8) TL_Key(SDLK_DOWN);
        else TL_Key(SDLK_UP), te.stage++;
        break;
    case 8: TL_Key(SDLK_RETURN), te.stage++; break;
    case 9:
        T_STREQ(ed.pending, tl_rows[4]);
        at = 0, te.stage++;
        break;
    case 10: if (TL_Filtered(&at, "Codec\\")) TL_Key(SDLK_DOWN), te.stage++; break;
    case 11: TE_Type("T"), te.stage++; break;
    case 12:
        TL_Read();
        T_EQ(tl_count, 1u);
        if (TE_Click("OK-R") || TE_Click("OK-X")) te.stage++;
        break;
    case 13:
        if (ed.dialog != DLG_NONE) break;
        T_STREQ(ed.pending, "Maps\\Codec\\TFT.w3x");
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, the_open_list_moves_by_arrow_keys_and_return_opens_the_chosen_map) {
    FOR_LOOP(e, 2) {
        TE_Begin(TL_Step);
        Cvar_Set("fs_expansion", e ? "1" : "0");
        TE_Run(NULL);
        T_EQ(te.stage, 14u);
    }
    Cvar_Set("fs_expansion", "0");
}
