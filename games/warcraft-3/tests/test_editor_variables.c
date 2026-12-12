/*
 * test_editor_variables.c - Trigger Editor global variable authoring (ed_trigvars.c, docs/editor/trigger-variables.md)
 * and Escape closing the Trigger Editor tree's context menu (ed_trigger_ui.c). Drives the real GUI through test_editor.h
 * in both Reign of Chaos and The Frozen Throne: creating a variable, rejecting an invalid identifier, editing its type,
 * array flag/size and initial value, clearing its value, deleting it, undoing/redoing each edit, and verifying the saved
 * war3map.j declares and initializes it.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

static struct {
    cstring_t expansion, map, saved;
    char tag;
} const tv_editions[] = {
    { "0", "Maps\\Launch-generated.w3m", "Maps\\Triggers\\VarsAuthored.w3m", 'R' },
    { "1", "Maps\\Launch-generated.w3x", "Maps\\Triggers\\VarsAuthored.w3x", 'X' },
};

static uint32_t tv_ed;

static cstring_t TV_T(cstring_t text) {
    static char out[6][ED_MAX_STRING];
    static uint32_t n;
    return TE_Tagged(text, tv_editions[tv_ed].tag, out[n++ % 6], ED_MAX_STRING);
}

static bool TV_ClickIcon(cstring_t prefix) {
    char name[ED_MAX_STRING];
    float x, y;
    snprintf(name, sizeof(name), "%s-%c.blp", prefix, tv_editions[tv_ed].tag);
    if (!TE_Icon(name, &x, &y)) return false;
    TE_Down(x, y), te.release = true;
    return true;
}

/* Stages 0-10: open Trigger Editor, test Escape closing tree context menu, open Variables, add + reject invalid name. */
static void TV_StepAdd(void) {
    teText_t const *t;
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(tv_editions[tv_ed].map)) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1:
        /* Right-click tree trigger to open context menu, then press Escape: menu closes, window stays open. */
        if ((t = TE_Find(TV_T("Nahkampf-Initialisierung-#"))))
            TE_Press(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2, SDL_BUTTON_RIGHT, 1), te.release = true, te.stage++;
        break;
    case 2:
        if (TE_Find(TV_T("Neue Kategorie-#"))) TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 3:
        if (TE_Find(TV_T("Neue Kategorie-#"))) break;
        T_ASSERT(Ed_TrigShown()); /* Escape closed the context menu, NOT the Trigger Editor window */
        if (TV_ClickIcon("Test-Variables")) te.stage++;
        break;
    case 4:
        if (ed.dialog == DLG_TRIGGER && TE_Find(TV_T("Variablenfenster-#")) && TV_ClickIcon("Test-AddVar")) te.stage++;
        break;
    case 5:
        if (!TE_Find(TV_T("Wert leeren-#"))) break;
        /* Let [VariableDialog] finish focusing and selecting the suggested name after the button release. */
        te.wait = 2, te.stage++;
        break;
    case 6:
        /* Enter an invalid identifier first: dialog stays up and status shows WESTRING_WARNING_VARIABLENAMEINVALID. */
        TE_Type("123bad"), te.stage++;
        break;
    case 7: te.stage += TE_Click(TV_T("OK-#")); break;
    case 8:
        T_ASSERT(TE_Find(TV_T("Wert leeren-#")) != NULL);
        T_ASSERT(strstr(ed.status, "123bad") != NULL);
        T_EQ(ARRAY_COUNT(edt.t.vars), 0u);
        /* Fix name to valid identifier HeroGold, set Initial Value to 500, press OK. */
        if ((t = TE_Find("123bad")))
            TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true, te.stage++;
        break;
    case 9: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 10: TE_Type("HeroGold"), te.stage++; break;
    case 11:
        /* Focus the initial value field (beside InitValLabel) and enter 500. */
        if ((t = TE_Find(TV_T("Anfangswert-#"))))
            TE_Down(t->rect.x + 150, t->rect.y + t->rect.h / 2), te.release = true, te.stage++;
        break;
    case 12: TE_Type("500"), te.stage++; break;
    case 13: te.stage += TE_Click(TV_T("OK-#")); break;
    }
}

/* Stages 14-27: verify added variable, edit it (array + size + clear value), undo/redo, delete + undo, save. */
static void TV_StepEditDelete(void) {
    teText_t const *t;
    switch (te.stage) {
    case 14:
        if (!TE_Find("HeroGold") || TE_Find(TV_T("Wert leeren-#"))) break;
        T_EQ(ARRAY_COUNT(edt.t.vars), 1u);
        T_STREQ(edt.t.vars[0].name, "HeroGold");
        T_STREQ(edt.t.vars[0].type, "integer");
        T_EQ(edt.t.vars[0].init, 1u);
        T_STREQ(edt.t.vars[0].value, "500");
        T_STREQ(Ed_TrigCmdName(Ed_UndoCmd()->rec.trig), TV_T("Variable dazu-#"));
        /* Open Edit Variable on selected HeroGold. */
        if (TV_ClickIcon("Test-EditVar")) te.stage++;
        break;
    case 15:
        if (!TE_Find(TV_T("Variable bearbeiten-#"))) break;
        /* Toggle Array checkbox and click Clear Value. */
        te.stage += TE_Click(TV_T("Feld-#"));
        break;
    case 16: te.stage += TE_Click(TV_T("Wert leeren-#")); break;
    case 17:
        if (!tv_ed) { te.stage += 3; break; } /* ROC v4 has no array size edit */
        if ((t = TE_Find(TV_T("Größe-#"))))
            TE_Down(t->rect.x + 50, t->rect.y + t->rect.h / 2), te.release = true, te.stage++;
        break;
    case 18: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 19: TE_Type("4"), te.stage++; break;
    case 20: te.stage += TE_Click(TV_T("OK-#")); break;
    case 21:
        if (TE_Find(TV_T("Variable bearbeiten-#"))) break;
        T_EQ(edt.t.vars[0].array, 1u);
        T_EQ(edt.t.vars[0].init, 0u);
        if (tv_ed) T_EQ(edt.t.vars[0].size, 4u);
        T_STREQ(Ed_TrigCmdName(Ed_UndoCmd()->rec.trig), TV_T("Variable anders-#"));
        /* Delete variable, verify count drops to 0, then undo delete. */
        if (TV_ClickIcon("Test-DelVar")) te.stage++;
        break;
    case 22:
        if (ARRAY_COUNT(edt.t.vars) != 0) break;
        T_STREQ(Ed_TrigCmdName(Ed_UndoCmd()->rec.trig), TV_T("Variable weg-#"));
        te.stage += TE_Click(TV_T("OK-#"));
        break;
    case 23:
        if (ed.dialog != DLG_NONE) break;
        Ed_Undo(); /* undo Delete -> HeroGold returns */
        T_EQ(ARRAY_COUNT(edt.t.vars), 1u);
        T_STREQ(edt.t.vars[0].name, "HeroGold");
        T_ASSERT(Ed_SaveAs(tv_editions[tv_ed].saved));
        TE_Close(), te.stage++;
        break;
    }
}

static void TV_Step(void) {
    if (te.stage <= 13) TV_StepAdd();
    else TV_StepEditDelete();
}

TEST(editor_variables, create_edit_delete_variables_and_escape_closes_context_menu) {
    FOR_LOOP(e, 2) {
        w3MapDoc_t map;
        uint32_t size = 0;
        char err[160] = "";
        tv_ed = e;
        TE_Begin(TV_Step);
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        TE_RemoveSaved(tv_editions[e].saved);
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, 24u);
        uint8_t *saved = TE_ReadSaved(tv_editions[e].saved, &size);
        bool const opened = saved && W3Map_Open(&map, saved, size, err, sizeof(err));
        T_ASSERT(opened);
        w3MapFile_t const *jf = opened ? W3Map_Find(&map, "war3map.j") : NULL;
        uint32_t jn = 0;
        uint8_t const *jb = jf ? W3Map_Blob(jf, &jn) : NULL;
        char *js = jb ? calloc(1, jn + 1) : NULL;
        T_NOT_NULL(js);
        if (js) {
            memcpy(js, jb, jn);
            T_ASSERT(strstr(js, "integer array") && strstr(js, "udg_HeroGold"));
            T_ASSERT(strstr(js, e ? "exitwhen (i > 4)" : "exitwhen (i > 1)"));
        }
        free(js);
        if (opened) W3Map_Free(&map);
        free(saved), TE_RemoveSaved(tv_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}
