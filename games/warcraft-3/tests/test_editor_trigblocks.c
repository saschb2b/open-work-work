/* The block view edits the very same trigger as the list. Drive the editor, then read the saved map and script. */
#include "test_editor.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"
#include "games/warcraft-3/editor/ed_trigblocks.h"
#include "games/warcraft-3/editor/ed_trigcheck.h"
#include "games/warcraft-3/common/w3_jassgen.h"

/* The two fixture archives give the message a preset audience and a call respectively. */
static struct {
    cstring_t expansion, map, saved, ok;
} const tb_maps[] = {
    { "0", "Maps\\Launch-generated.w3m", "Maps\\Triggers\\Blocks.w3m", "OK-R" },
    { "1", "Maps\\Launch-generated.w3x", "Maps\\Triggers\\Blocks.w3x", "OK-X" },
};
static uint32_t tb_ed;

/* Start from the map row, without having to know which icon adds an empty trigger. */
static void TB_Start(void) {
    wtgTrigger_t const *g = Ed_TrigSel();
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(tb_maps[tb_ed].map)) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1: te.stage += TE_Click("+ New rule"); break;
    case 2:
        if (!TE_Find("When") || !TE_Find("Only if") || !TE_Find("Then")) break;
        te.stage += TE_Click("Delayed message");
        break;
    case 3:
        if (!g || ARRAY_COUNT(g->funcs) != 2 || !TE_Find("5.00")) break;
        T_EQ(g->funcs[1].params[0].type, tb_ed ? WTG_FUNCTION : WTG_PRESET);
        te.stage += TE_Click("Welcome!");
        break;
    case 4:
        if (ed.dialog == DLG_TRIGGER) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 5: TE_Type("Wave one"), te.stage++; break;
    case 6: te.stage += TE_Click(tb_maps[tb_ed].ok); break;
    case 7:
        if (!TE_Find("Wave one") || ed.dialog != DLG_NONE) break;
        Ed_Undo(), te.stage++;
        break;
    case 8:
        if (TE_Find("Welcome!")) Ed_Redo(), te.stage++;
        break;
    case 9:
        if (TE_Find("Wave one")) te.stage += TE_Click("List");
        break;
    case 10:
        if (!TE_Drawn("den Text Wave one")) break;
        T_ASSERT(Ed_SaveAs(tb_maps[tb_ed].saved));
        TE_Close(), te.stage++;
        break;
    }
}

/* Read back the saved archive, including the script the game will load. */
static char *TB_Script(cstring_t path) {
    w3MapDoc_t map;
    char err[160] = "";
    uint32_t size = 0, len = 0;
    uint8_t *saved = TE_ReadSaved(path, &size);
    bool const open = saved && W3Map_Open(&map, saved, size, err, sizeof(err));
    w3MapFile_t const *file = open ? W3Map_Find(&map, "war3map.j") : NULL;
    uint8_t const *blob = file ? W3Map_Blob(file, &len) : NULL;
    char *js = blob ? calloc(1, len + 1) : NULL;
    T_NOT_NULL(js);
    if (js) memcpy(js, blob, len);
    if (open) W3Map_Free(&map);
    free(saved), TE_RemoveSaved(path);
    return js;
}

TEST(editor_trigblocks, start_edit_undo_switch_views_and_save) {
    FOR_LOOP(i, 2) {
        tb_ed = i;
        TE_Begin(TB_Start);
        Cvar_Set("fs_expansion", tb_maps[i].expansion);
        TE_RemoveSaved(tb_maps[i].saved);
        TE_Run(tb_maps[i].map);
        T_EQ(te.stage, 11u);
        char *js = TB_Script(tb_maps[i].saved);
        if (js) {
            T_ASSERT(strstr(js, "call TriggerRegisterTimerEventSingle(") && strstr(js, ", 5.00 )"));
            T_NOT_NULL(strstr(js, "call DisplayTextToForce( GetPlayersAll(), \"Wave one\" )"));
            free(js);
        }
    }
    Cvar_Set("fs_expansion", "0");
}

/* Find a branch's own add button, independent of row height and translations. */
static bool TB_In(cstring_t label, cstring_t button) {
    teText_t const *row = TE_Find(label);
    if (!row || ed.dialog != DLG_NONE) return false;
    FOR_LOOP(i, te.num_texts) {
        teText_t const *t = &te.texts[i];
        if (strcmp(t->text, button) || fabsf(t->rect.y - row->rect.y) > 5) continue;
        TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true;
        return true;
    }
    return false;
}

/* Add the Else branch first. Check that the If branch still precedes both actions after save and reload. */
static void TB_Branches(void) {
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(tb_maps[1].map)) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1: te.stage += TE_Click("+ New rule"); break;
    case 2: te.stage += TE_Click("+ Action"); break;
    case 3: te.stage += TE_Click("Abzweigung"); break;
    case 4: te.stage += TE_Click("OK-X"); break;
    case 5: te.stage += TB_In("Sonst-X", "+ Action"); break;
    case 6: te.stage += TE_Click("DoNothing"); break;
    case 7: te.stage += TE_Click("OK-X"); break;
    case 8: te.stage += TB_In("Wenn-X", "+ Condition"); break;
    case 9: te.stage += TE_Click("OperatorCompareInteger"); break;
    case 10: te.stage += TE_Click("OK-X"); break;
    case 11:
        if (TE_Find("Gleich-X")) te.stage += TE_Click("1");
        break;
    case 12: te.stage += TE_Click("Choose a value"); break;
    case 13: te.stage += TE_Click("Punkte"); break;
    case 14: te.stage += TE_Click("OK-X"); break;
    case 15:
        if (!TE_Find("Spieler Vier-X")) break;
        te.stage += TB_In("Dann-X", "+ Action");
        break;
    case 16: te.stage += TE_Click("Wiederholen"); break;
    case 17: te.stage += TE_Click("OK-X"); break;
    case 18: te.stage += TB_In("Schleife - Aktionen-X", "+ Action"); break;
    case 19: te.stage += TE_Click("Sieg"); break;
    case 20: te.stage += TE_Click("OK-X"); break;
    case 21: {
        if (ed.dialog != DLG_NONE || !TE_Find("Siegbedingungen pruefen-X")) break;
        T_ASSERT(!Ed_TrigCheckBadge(edt.sel));
        T_ASSERT(Ed_SaveAs(tb_maps[1].saved));
        w3Triggers_t copy = { 0 };
        char err[160] = "";
        T_ASSERT(W3Map_ReadTriggers(&ed.doc.map, &edt.data, &copy, err, sizeof(err)));
        if ((uint32_t)edt.sel >= ARRAY_COUNT(copy.triggers)) {
            W3_FreeTriggers(&copy), TE_Close();
            break;
        }
        wtgTrigger_t const *g = &copy.triggers[edt.sel];
        T_EQ(ARRAY_COUNT(g->funcs), 1u);
        if (ARRAY_COUNT(g->funcs)) {
            T_EQ(ARRAY_COUNT(g->funcs[0].subs), 3u);
            FOR_LOOP(i, ARRAY_COUNT(g->funcs[0].subs)) T_EQ(g->funcs[0].subs[i].group, i);
        }
        w3Text_t out = { 0 };
        w3JassWhole_t const w = { .triggers = &copy, .trigdata = &edt.data };
        W3_JassTrigger(&w, g, "\n", &out);
        T_ASSERT(out.text && strstr(out.text, "1 == GetPlayerState(Player(3), PLAYER_STATE_RESOURCE_GOLD)"));
        T_ASSERT(out.text && strstr(out.text, "set bj_forLoopAIndexEnd = 4"));
        T_ASSERT(out.text && strstr(out.text, "call MeleeInitVictoryDefeat("));
        T_ASSERT(out.text && strstr(out.text, "else\n        call DoNothing("));
        W3_TextFree(&out), W3_FreeTriggers(&copy);
        TE_Close(), te.stage++;
        break;
    }
    }
}

TEST(editor_trigblocks, add_a_branch_expression_loop_and_else_in_the_canvas) {
    TE_Begin(TB_Branches);
    Cvar_Set("fs_expansion", "1");
    TE_RemoveSaved(tb_maps[1].saved);
    TE_Run(tb_maps[1].map);
    T_EQ(te.stage, 22u);
    TE_RemoveSaved(tb_maps[1].saved);
    Cvar_Set("fs_expansion", "0");
}

/* Numeric limits, cancel, insertion by shortcut and the drag handle. The first action is deliberately moved
 * across a second one before testing its checkbox and removal. */
static void TB_Income(void) {
    teText_t const *t;
    wtgTrigger_t *g = Ed_TrigSel();
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(tb_maps[1].map)) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1: te.stage += TE_Click("+ New rule"); break;
    case 2: te.stage += TE_Click("Gold income"); break;
    case 3:
        if (TE_Find("Kleiner-X") && TE_Find("Testgold-X")) te.stage += TE_Click("10");
        break;
    case 4:
        if (ed.dialog == DLG_TRIGGER) TE_Type("-1"), te.stage++;
        break;
    case 5:
        if (!TE_Find("Enter a number within the allowed range")) break;
        T_ASSERT(!TE_Find("OK-X"));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 6:
        if (ed.dialog == DLG_NONE && TE_Find("10")) te.stage += TE_Click("+ Action");
        break;
    case 7: te.stage += TE_Click("Show a message"); break;
    case 8:
        if (ed.dialog != DLG_NONE || !TE_Find("Choose Text")) break;
        T_NOT_NULL(Ed_TrigCheckBadge(edt.sel));
        te.stage += TE_Click("Choose Text");
        break;
    case 9:
        if (ed.dialog == DLG_TRIGGER) TE_Type("Payday"), te.stage++;
        break;
    case 10: te.stage += TE_Click("OK-X"); break;
    case 11:
        if (ed.dialog != DLG_NONE || !TE_Find("Payday") || !(t = TE_Find("Zeige"))) break;
        T_ASSERT(!Ed_TrigCheckBadge(edt.sel));
        TE_Down(t->rect.x - 30, t->rect.y + t->rect.h / 2), te.stage++;
        break;
    case 12:
        if ((t = TE_Find("Gib"))) TE_Move(t->rect.x, t->rect.y + t->rect.h / 2), te.stage++;
        break;
    case 13: TE_Up(), te.stage++; break;
    case 14:
        if (!(t = TE_Find("Zeige"))) break;
        T_STREQ(g->funcs[2].name, "DisplayTextToForce");
        TE_Down(t->rect.x - 14, t->rect.y + t->rect.h / 2), te.release = true, te.stage++;
        break;
    case 15: {
        teText_t const *const add = TE_Find("+ Action");
        if (!(t = TE_Find("Zeige")) || !add) break;
        T_EQ(g->funcs[2].enabled, 0u);
        T_EQ(g->funcs[3].enabled, 1u);
        TE_Down(add->rect.x + add->rect.w - 6, t->rect.y + t->rect.h / 2), te.release = true, te.stage++;
        break;
    }
    case 16:
        T_EQ(ARRAY_COUNT(g->funcs), 3u);
        T_STREQ(g->funcs[2].name, "AdjustPlayerStateBJ");
        T_ASSERT(Ed_SaveAs(tb_maps[1].saved));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_trigblocks, income_cancel_limits_complete_reorder_toggle_and_remove) {
    TE_Begin(TB_Income);
    Cvar_Set("fs_expansion", "1");
    TE_RemoveSaved(tb_maps[1].saved);
    TE_Run(tb_maps[1].map);
    T_EQ(te.stage, 17u);
    char *js = TB_Script(tb_maps[1].saved);
    if (js) {
        T_ASSERT(strstr(js, "call TriggerRegisterTimerEventPeriodic(") && strstr(js, ", 10 )"));
        /* A melee map starts at 500. The first payment must be visible without spending anything. */
        T_NOT_NULL(strstr(js, "GetPlayerState(Player(3), PLAYER_STATE_RESOURCE_GOLD) < 900"));
        T_NOT_NULL(strstr(js, "call AdjustPlayerStateBJ( 100, Player(3), PLAYER_STATE_RESOURCE_GOLD )"));
        T_NULL(strstr(js, "Payday"));
        free(js);
    }
    Cvar_Set("fs_expansion", "0");
}

/* Change the index without replacing the assignment. A change of target type clears the value and Undo
 * restores the complete expression, even when its index is itself a call with two arguments. */
static void TB_Variables(void) {
    char why[160] = "";
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(tb_maps[1].map)) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1: te.stage += TE_Click("+ New rule"); break;
    case 2:
        if (!TE_Find("When")) break;
        T_ASSERT(Ed_TrigSetVar("Scores", "integer", 12, "", why, sizeof(why)));
        T_ASSERT(Ed_TrigSetVar("Caption", "string", 0, "", why, sizeof(why)));
        te.stage++;
        break;
    case 3: te.stage += TE_Click("+ Action"); break;
    case 4: te.stage += TE_Click("SetVariable"); break;
    case 5: te.stage += TE_Click("OK-X"); break;
    case 6: te.stage += TE_Click("Choose Target"); break;
    case 7: te.stage += TE_Click("Scores"); break;
    case 8: te.stage += TE_Click("OK-X"); break;
    case 9:
        if (TE_Find("0")) te.stage += TE_Click("Choose Value");
        break;
    case 10:
        if (ed.dialog == DLG_TRIGGER) TE_Type("42"), te.stage++;
        break;
    case 11: te.stage += TE_Click("OK-X"); break;
    case 12:
        if (TE_Find("42")) te.stage += TE_Click("0");
        break;
    case 13: te.stage += TE_Click("Choose a value"); break;
    case 14:
        if (!TE_Find("Punkte")) break;
        T_ASSERT(!TE_Find("Caption"));
        te.stage += TE_Click("Punkte");
        break;
    case 15: te.stage += TE_Click("OK-X"); break;
    case 16:
        if (TE_Find("Testgold-X")) te.stage += TE_Click("Spieler Vier-X");
        break;
    case 17:
        if (ed.dialog == DLG_TRIGGER) TE_Type("zzzzzzzz"), te.stage++;
        break;
    case 18:
        if (!TE_Find("No matching values")) break;
        T_ASSERT(!TE_Find("OK-X"));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 19:
        if (ed.dialog == DLG_NONE) te.stage += TE_Click("Scores");
        break;
    case 20: te.stage += TE_Click("Caption"); break;
    case 21: te.stage += TE_Click("OK-X"); break;
    case 22:
        if (!TE_Find("Choose Value") || !TE_Find("Caption")) break;
        T_NOT_NULL(Ed_TrigCheckBadge(edt.sel));
        Ed_Undo(), te.stage++;
        break;
    case 23:
        if (!TE_Find("Spieler Vier-X") || !TE_Find("Testgold-X") || !TE_Find("42")) break;
        T_ASSERT(!Ed_TrigCheckBadge(edt.sel));
        T_ASSERT(Ed_SaveAs(tb_maps[1].saved));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_trigblocks, array_index_expression_and_target_type) {
    TE_Begin(TB_Variables);
    Cvar_Set("fs_expansion", "1");
    TE_RemoveSaved(tb_maps[1].saved);
    TE_Run(tb_maps[1].map);
    T_EQ(te.stage, 24u);
    char *js = TB_Script(tb_maps[1].saved);
    if (js) {
        T_NOT_NULL(strstr(js, "set udg_Scores[GetPlayerState(Player(3), PLAYER_STATE_RESOURCE_GOLD)] = 42"));
        free(js);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The slot and the popup overlap. Just opening the player picker and accepting must leave the rule unchanged,
 * even with enough choices that a different row appears directly under the original click. */
static void TB_OpenPlayer(void) {
    char name[32], why[160] = "";
    static uint32_t edits;
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(tb_maps[1].map)) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1: te.stage += TE_Click("+ New rule"); break;
    case 2: te.stage += TE_Click("Gold income"); break;
    case 3:
        if (!TE_Find("Spieler Vier-X")) break;
        FOR_LOOP(i, 24) {
            snprintf(name, sizeof(name), "Participant%u", i);
            T_ASSERT(Ed_TrigSetVar(name, "player", 0, "", why, sizeof(why)));
        }
        edits = edt.edits, te.stage++;
        break;
    case 4:
        FOR_LOOP(i, te.num_texts) {
            teText_t const *t = &te.texts[i];
            if (strcmp(t->text, "Spieler Vier-X")) continue;
            TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true, te.stage++;
            break;
        }
        break;
    case 5: te.stage += TE_Click("OK-X"); break;
    case 6:
        if (ed.dialog != DLG_NONE) break;
        T_STREQ(Ed_TrigSel()->funcs[1].params[0].call->params[0].value, "PlayerTest");
        T_EQ(edt.edits, edits);
        te.stage += TE_Click("10");
        break;
    case 7:
        if (ed.dialog == DLG_TRIGGER) TE_Type("-1"), te.stage++;
        break;
    case 8:
        if (TE_Find("Enter a number within the allowed range")) TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 9:
        T_EQ(ed.dialog, DLG_TRIGGER);
        T_NOT_NULL(TE_Find("Enter a number within the allowed range"));
        if (ed.dialog == DLG_TRIGGER) TE_Key(SDLK_ESCAPE, 0);
        te.stage++;
        break;
    case 10: TE_Close(), te.stage++; break;
    case 11: te.stage += TE_Click("Nein-X"); break;
    }
}

TEST(editor_trigblocks, opening_a_picker_preserves_the_original_choice) {
    TE_Begin(TB_OpenPlayer);
    Cvar_Set("fs_expansion", "1");
    TE_Run(tb_maps[1].map);
    T_EQ(te.stage, 12u);
    Cvar_Set("fs_expansion", "0");
}

/* A new action at the end of a long rule needs to be visible so its unfinished value can be filled in. */
static void TB_Reveal(void) {
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Drawn(tb_maps[1].map)) TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 1: te.stage += TE_Click("+ New rule"); break;
    case 2: {
        wtgTrigger_t *g = Ed_TrigSel();
        if (!g || !TE_Find("When")) break;
        edBlockList_t const list = { &g->funcs, &ARRAY_COUNT(g->funcs), 0, WTG_ACTION };
        FOR_LOOP(i, 20) T_ASSERT(Ed_BlockAdd(list, "DoNothing"));
        T_ASSERT(Ed_BlockAdd(list, "DisplayTextToForce"));
        te.wait = 4, te.stage++;
        break;
    }
    case 3: {
        teText_t const *t = TE_Find("Choose Text");
        T_ASSERT(t && t->rect.y > 0 && t->rect.y + t->rect.h < TE_WINDOW_H);
        TE_Close(), te.stage++;
        break;
    }
    case 4: te.stage += TE_Click("Nein-X"); break;
    }
}

TEST(editor_trigblocks, reveal_new_block_in_a_long_rule) {
    TE_Begin(TB_Reveal);
    Cvar_Set("fs_expansion", "1");
    TE_Run(tb_maps[1].map);
    T_EQ(te.stage, 5u);
    Cvar_Set("fs_expansion", "0");
}
