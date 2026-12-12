/*
 * test_editor_trigedit_keep.c - OK in the Trigger Editor's function dialog on an existing function keeps what the
 * dialog does not show (ed_trigfuncs.c, docs/editor/trigger-functions.md): a parameter's array index and nested call,
 * and the functions nested in it (an If's branches, a loop's actions). Before, Ed_TfCommit rebuilt the function
 * from the dialog's shown values, so opening "Set UnitBuckets[M] = (Units in Rec Bucket 01)" and pressing OK without a
 * change saved "Set UnitBuckets = GetUnitsInRectAll", and an If lost its whole body.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

static uint32_t tk_at;

/* The first text of the frame that contains part. */
static teText_t const *TK_FindPart(cstring_t part) {
    FOR_LOOP(i, te.num_texts) if (strstr(te.texts[i].text, part)) return &te.texts[i];
    return NULL;
}

static char *TK_S(cstring_t s) { return strdup(s); }

/* A condition Score[2] == (1 + 1)-shaped: its first parameter an array variable with an index, its third a call, and
 * one function nested in it, all on the heap as a loaded map's are (the editor frees them). */
static void TK_Inject(wtgTrigger_t *g) {
    wtgParam_t *idx = calloc(1, sizeof(*idx)), *ps = calloc(3, sizeof(*ps)), *cp = calloc(1, sizeof(*cp));
    wtgFunc_t *call = calloc(1, sizeof(*call)), *sub = calloc(1, sizeof(*sub));
    wtgFunc_t *grown = realloc(g->funcs, (ARRAY_COUNT(g->funcs) + 1) * sizeof(*grown));
    T_ASSERT(idx && ps && cp && call && sub && grown);
    *idx = (wtgParam_t){ .type = WTG_STRING, .value = TK_S("2") };
    *cp = (wtgParam_t){ .type = WTG_STRING, .value = TK_S("1") };
    *call = (wtgFunc_t){ .kind = WTG_CALL, .name = TK_S("GetPlayerState"), .enabled = 1, .params = cp, .params_count = 1 };
    ps[0] = (wtgParam_t){ .type = WTG_VARIABLE, .value = TK_S("Score"), .array = 1, .index = idx };
    ps[1] = (wtgParam_t){ .type = WTG_PRESET, .value = TK_S("OperatorIntEqual") };
    ps[2] = (wtgParam_t){ .type = WTG_FUNCTION, .value = TK_S("GetPlayerState"), .hascall = 1, .call = call };
    *sub = (wtgFunc_t){ .kind = WTG_ACTION, .group = 1, .name = TK_S("DoNothing"), .enabled = 1 };
    tk_at = ARRAY_COUNT(g->funcs);
    g->funcs = grown, ARRAY_COUNT(g->funcs)++;
    g->funcs[tk_at] = (wtgFunc_t){ .kind = WTG_CONDITION, .name = TK_S("OperatorCompareInteger"), .enabled = 1,
                                    .params = ps, .params_count = 3, .subs = sub, .subs_count = 1 };
}

static void TK_Step(void) {
    teText_t const *t;
    wtgTrigger_t *g = Ed_TrigSel();
    wtgFunc_t const *f = g && tk_at < ARRAY_COUNT(g->funcs) ? &g->funcs[tk_at] : NULL;
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn("Maps\\Launch-generated.w3m")) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1:
        if (TE_Click("Nahkampf-Initialisierung-R")) te.stage++;
        break;
    case 2:
        if (!g) break;
        TK_Inject(g), te.stage++;
        break;
    case 3: /* the injected condition's row, opened as a double click opens it: a click, then a press SDL counts 2 */
        if (!(t = TK_FindPart("Score[2]"))) break;
        TE_Down(t->rect.x + 4, t->rect.y + t->rect.h * 0.5f), te.release = true, te.stage++;
        break;
    case 4:
        if (!(t = TK_FindPart("Score[2]"))) break;
        TE_DoubleClick(t->rect.x + 4, t->rect.y + t->rect.h * 0.5f), te.stage++;
        break;
    case 5: /* Nuklear's double click counts on its release, which SDL also counts 2 (ed_main.c) */
        if (!(t = TK_FindPart("Score[2]"))) break;
        SDL_PushEvent(&(SDL_Event){ .button = { .type = SDL_MOUSEBUTTONUP, .button = SDL_BUTTON_LEFT, .state = SDL_RELEASED,
                                                .clicks = 2, .x = (int)(t->rect.x + 4), .y = (int)(t->rect.y + t->rect.h * 0.5f) } });
        te.stage++;
        break;
    case 6:
        if (ed.dialog == DLG_TRIGGER && TE_Click("OK-R")) te.stage++;
        break;
    case 7:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(f && !strcmp(f->name, "OperatorCompareInteger") && ARRAY_COUNT(f->params) == 3);
        if (f && ARRAY_COUNT(f->params) == 3) {
            T_ASSERT(f->params[0].array && f->params[0].index && !strcmp(f->params[0].index->value, "2"));
            T_ASSERT(f->params[2].hascall && f->params[2].call && !strcmp(f->params[2].call->name, "GetPlayerState"));
            T_EQ(ARRAY_COUNT(f->subs), 1u);
            T_ASSERT(ARRAY_COUNT(f->subs) == 1 && !strcmp(f->subs[0].name, "DoNothing"));
        }
        Ed_Undo(); /* the map as opened, so it closes without asking to save */
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_trigedit_keep, ok_on_an_unchanged_function_keeps_index_call_and_nested_functions) {
    TE_Begin(TK_Step);
    Cvar_Set("fs_expansion", "0");
    TE_Run("Maps\\Launch-generated.w3m");
    T_EQ(te.stage, 8u);
}
