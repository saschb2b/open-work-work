/*
 * test_editor_dialogkeys.c - Return and Tab in the dialogs (games/warcraft-3/editor/ed_dialogkeys.c,
 * docs/editor/dialog-keys.md) with test_editor.h's hand, in each edition, on the pathing maps (war3map.w3i players 0,
 * 2 and 4; Map Description's name, suggested players, description and author): Tab takes the keyboard from field to
 * field in the dialog's order with the field's text selected, past the fields that cannot be edited, Shift+Tab back;
 * Return is OK wherever the keyboard is, but a line break in a field of several lines.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_props.h"
#include "games/warcraft-3/editor/ed_objprops.h"
#include "games/warcraft-3/editor/ed_props.h"
#include "games/warcraft-3/editor/ed_scen.h"

static struct {
    cstring_t expansion, map;
    char tag;
} const ty_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

static uint32_t ty_ed; /* the edition of the running test */

static cstring_t TY_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, ty_editions[ty_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* A key pressed and let go, as a hand does it: Nuklear counts a key as pressed again only after it went up. */
static void TY_Key(SDL_Keycode sym) {
    TE_Key(sym, 0);
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYUP, .state = SDL_RELEASED, .keysym = { .sym = sym } } });
}

/* Shift held, Tab pressed and let go; Shift goes up a step later (TY_ShiftUp), as a hand holds it over the frame. */
static void TY_ShiftTab(void) {
    TE_Key(SDLK_LSHIFT, KMOD_LSHIFT);
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYDOWN, .state = SDL_PRESSED, .keysym = { .sym = SDLK_TAB, .mod = KMOD_LSHIFT } } });
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYUP, .state = SDL_RELEASED, .keysym = { .sym = SDLK_TAB, .mod = KMOD_LSHIFT } } });
}

static void TY_ShiftUp(void) {
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYUP, .state = SDL_RELEASED, .keysym = { .sym = SDLK_LSHIFT } } });
    te.wait = 1;
}

/* A text of war3map.w3i as the map's strings give it, its line breaks as LF: the dialog stores them as the map's
 * war3map.wts has them, CRLF in The Frozen Throne's fixture. */
static cstring_t TY_Text(w3PropText_t t) {
    static char out[ED_MAX_STRING];
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.wts");
    uint32_t n = 0;
    for (cstring_t s = W3_TextOf(f ? f->data : NULL, *W3_PropText(ed.doc.w3i, t)); *s && n < sizeof(out) - 1; s++)
        if (*s != '\r') out[n++] = *s;
    out[n] = '\0';
    return out;
}

/* Map Description. Tab with the keyboard nowhere takes it to the first field, the name, its text selected: a letter
 * typed replaces it (Tab did nothing, and a letter went nowhere). Tab again: the suggested players, then the
 * description, where Return breaks the line and the dialog stays; Tab leaves it (it typed four spaces) for the
 * author; Shift+Tab is back in the description, Tab in the author, and Return there is OK: one edit with all four. */
static void TY_StepDescription(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open) Ed_CmdMapDescription(), te.wait = 2, te.stage++; break;
    case 1: if (TE_Find("Pathing fixture") && TE_Find("Open Work Work")) TY_Key(SDLK_TAB), te.stage++; break;
    case 2: TE_Type("A"), te.stage++; break;
    case 3:
        T_ASSERT(TE_Find("A") && !TE_Find("Pathing fixture") && TE_Find("2-4"));
        TY_Key(SDLK_TAB), te.stage++;
        break;
    case 4: TE_Type("B"), te.stage++; break;
    case 5:
        T_ASSERT(TE_Find("B") && !TE_Find("2-4") && TE_Find("Codec fixture with every field set"));
        TY_Key(SDLK_TAB), te.stage++;
        break;
    case 6: TE_Type("C"), te.stage++; break;
    case 7:
        T_ASSERT(!TE_Find("Codec fixture with every field set"));
        TY_Key(SDLK_RETURN), te.stage++;
        break;
    case 8:
        T_EQ(ed.dialog, DLG_MAPPROPS); /* Return in the description is a line break */
        TE_Type("D"), te.stage++;
        break;
    case 9: TY_Key(SDLK_TAB), te.stage++; break;
    case 10: TE_Type("E"), te.stage++; break;
    case 11:
        T_ASSERT(TE_Find("E") && !TE_Find("Open Work Work"));
        TY_ShiftTab(), te.stage++;
        break;
    case 12: TE_Type("F"), TY_ShiftUp(), te.stage++; break; /* the description, selected: F replaces C, the break, D */
    case 13: TY_Key(SDLK_TAB), te.stage++; break;
    case 14: TY_Key(SDLK_RETURN), te.stage++; break; /* the author's field: OK */
    case 15:
        if (ed.dialog != DLG_NONE) break;
        T_EQ(ed.doc.count, 1u);
        T_STREQ(TY_Text(W3P_NAME), "A");
        T_STREQ(TY_Text(W3P_SUGGESTED), "B");
        T_STREQ(TY_Text(W3P_DESC), "F");
        T_STREQ(TY_Text(W3P_AUTHOR), "E");
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 16: if (!Ed_Dirty()) TE_Close(), te.stage++; break;
    }
}

TEST(editor, tab_walks_a_dialogs_fields_and_return_is_ok) {
    FOR_LOOP(e, sizeof(ty_editions) / sizeof(*ty_editions)) {
        ty_ed = e;
        TE_Begin(TY_StepDescription);
        Cvar_Set("fs_expansion", ty_editions[e].expansion);
        TE_Run(ty_editions[e].map);
        T_EQ(te.stage, 17u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The description's line break stays a line break: typed, then OK by mouse, the text holds it. */
static void TY_StepBreak(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open) Ed_CmdMapDescription(), te.wait = 2, te.stage++; break;
    case 1: if (TE_Click("Codec fixture with every field set")) te.stage++; break;
    case 2: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 3: TE_Type("C"), te.stage++; break;
    case 4: TY_Key(SDLK_RETURN), te.stage++; break;
    case 5: TE_Type("D"), te.stage++; break;
    case 6:
        T_EQ(ed.dialog, DLG_MAPPROPS);
        if (TE_Click(TY_T("OK-#"))) te.stage++;
        break;
    case 7:
        if (ed.dialog != DLG_NONE) break;
        T_STREQ(TY_Text(W3P_DESC), "C\nD");
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 8: if (!Ed_Dirty()) TE_Close(), te.stage++; break;
    }
}

TEST(editor, return_in_a_field_of_several_lines_breaks_the_line) {
    FOR_LOOP(e, sizeof(ty_editions) / sizeof(*ty_editions)) {
        ty_ed = e;
        TE_Begin(TY_StepBreak);
        Cvar_Set("fs_expansion", ty_editions[e].expansion);
        TE_Run(ty_editions[e].map);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* Player Properties, whose name fields of the empty slots cannot be edited: Tab goes from player 1's name past
 * slot 2's to player 3's, Shift+Tab back; Escape drops it all. Then a placed unit's properties with the keyboard
 * nowhere: Return is OK and the dialog closes (it stayed up). */
static void TY_StepPlayers(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open) Ed_CmdPlayers(), te.wait = 2, te.stage++; break;
    case 1: if (ed.dialog == DLG_SCENARIO && TE_Find(TY_T("Abbrechen-#"))) TY_Key(SDLK_TAB), te.stage++; break;
    case 2: TE_Type("P"), te.stage++; break;
    case 3:
        T_STREQ(ed_sc.names[0], "P");
        TY_Key(SDLK_TAB), te.stage++;
        break;
    case 4: TE_Type("Q"), te.stage++; break;
    case 5:
        T_STREQ(ed_sc.names[2], "Q");
        T_ASSERT(strcmp(ed_sc.names[1], "Q") && strcmp(ed_sc.names[0], "Q"));
        TY_ShiftTab(), te.stage++;
        break;
    case 6: TE_Type("R"), TY_ShiftUp(), te.stage++; break;
    case 7:
        T_STREQ(ed_sc.names[0], "R");
        T_STREQ(ed_sc.names[2], "Q");
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 8:
        T_ASSERT(ed.dialog == DLG_NONE && !ed.doc.count);
        ed.sel = (edPick_t){ LAYER_UNITS, 0 }, Ed_CmdObjectProps(), te.wait = 2, te.stage++;
        break;
    case 9: if (ed.dialog == DLG_OBJPROPS && TE_Find(TY_T("Abbrechen-#"))) TY_Key(SDLK_RETURN), te.stage++; break;
    case 10:
        T_ASSERT(ed.dialog == DLG_NONE && !ed.doc.count); /* OK with nothing changed is no edit */
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, tab_skips_fields_that_cannot_be_edited_and_return_needs_no_field) {
    FOR_LOOP(e, sizeof(ty_editions) / sizeof(*ty_editions)) {
        ty_ed = e;
        TE_Begin(TY_StepPlayers);
        Cvar_Set("fs_expansion", ty_editions[e].expansion);
        TE_Run(ty_editions[e].map);
        T_EQ(te.stage, 11u);
    }
    Cvar_Set("fs_expansion", "0");
}
