/*
 * test_editor_escape.c - Escape and the open pop-ups (games/warcraft-3/editor/ed_escape.c, docs/editor/escape.md) with
 * test_editor.h's hand, in each edition: Escape closes the open menu, drop-down or context menu and nothing else, and
 * is Cancel in every dialog the editor has (ed_local.h's edDialog_t; Save As's question in test_editor_overwrite.c);
 * a click in a window part never reaches the map, nor does the press that closes an open drop-down. The pathing maps
 * Maps\Editor\Pathing.w3m and .w3x hold regions, cameras and units; the Codec maps have the GUI triggers the script
 * warning needs.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_newmap.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_objprops.h"
#include "games/warcraft-3/editor/ed_props.h"
#include "games/warcraft-3/editor/ed_region.h"
#include "games/warcraft-3/editor/ed_scen.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TX_TEXTS 8  // edition texts TX_T keeps at once: a step names at most this many
#define TX_BELOW 30 // pixels below the Unit palette's window where the test clicks: on the map, past the window's edge

/* An edition: its fs_expansion, the letter its strings end in, its pathing and Codec maps, its Footman's hit points. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, codec, hp;
} const tx_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Codec\\RoC.w3m", "425" },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Codec\\TFT.w3x", "435" },
};

/* A dialog a menu item or a list opens, by the function the item runs, and the edDialog_t it puts up. */
typedef struct {
    void (*open)(void);
    edDialog_t dialog;
} txDialog_t;

static void TX_OpenRegion(void) { Ed_OpenObject(LAYER_REGIONS, 0); }
static void TX_OpenCamera(void) { Ed_OpenObject(LAYER_CAMERAS, 0); }
static void TX_OpenUnit(void) { ed.sel = (edPick_t){ LAYER_UNITS, 0 }, Ed_CmdObjectProps(); }

static txDialog_t const tx_dialogs[] = {
    { Ed_CmdNewMap, DLG_NEWMAP },
    { Ed_CmdMapDescription, DLG_MAPPROPS },
    { Ed_CmdPlayers, DLG_SCENARIO },
    { Ed_CmdModifyTileset, DLG_TILESET },
    { Ed_CmdReplaceTiles, DLG_REPLACE_TILES },
    { Ed_CmdReplaceCliffs, DLG_REPLACE_CLIFFS },
    { TX_OpenRegion, DLG_REGION },
    { TX_OpenCamera, DLG_CAMERA },
    { TX_OpenUnit, DLG_OBJPROPS },
};

/* The clicks from the Module menu down the Object Editor's tree to the fixture's Footman. */
static cstring_t const tx_footman[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                        "Einheiten-#", "Fußvolk-#", NULL };

static uint32_t tx_ed;    /* the edition of the running test */
static uint32_t tx_at;    /* the row of tx_dialogs, or the click of tx_footman, a stage is at */
static uint32_t tx_phase; /* within a row: 0 open it, 1 Escape once it is drawn, 2 it is gone */
static uint32_t tx_count; /* units, or objects of the Object Editor's tab, before a step that must not add one */

static cstring_t TX_T(cstring_t text) {
    static char out[TX_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tx_editions[tx_ed].tag, out[next++ % TX_TEXTS], ED_MAX_STRING);
}

static void TX_Escape(void) { TE_Key(SDLK_ESCAPE, 0); }
static uint32_t TX_Units(void) { return ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs); }

/* The text drawn after a label: an Object Editor field's value. */
static bool TX_Value(cstring_t label, cstring_t value) {
    teText_t const *t = TE_Find(label);
    return t && t + 1 < te.texts + te.num_texts && !strcmp(t[1].text, value);
}

/* A right click on the middle of a text. */
static bool TX_RightClick(cstring_t label) {
    teText_t const *t = TE_Find(label);
    if (t) TE_Press(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2, SDL_BUTTON_RIGHT, 1), te.release = true;
    return t != NULL;
}

/* One row of tx_dialogs a call, over several frames: opened, Escape once its Cancel is drawn, gone with no edit made.
 * True when every row is done. */
static bool TX_Dialogs(void) {
    txDialog_t const *d = &tx_dialogs[tx_at];
    if (tx_at == sizeof(tx_dialogs) / sizeof(*tx_dialogs)) return true;
    if (tx_phase == 0 && ed.dialog == DLG_NONE) d->open(), te.wait = 1, tx_phase = 1;
    else if (tx_phase == 1 && TE_Find(TX_T("Abbrechen-#"))) {
        T_EQ(ed.dialog, d->dialog);
        TX_Escape(), tx_phase = 2;
    } else if (tx_phase == 2) {
        T_EQ(ed.dialog, DLG_NONE);
        T_ASSERT(!TE_Find(TX_T("Abbrechen-#")) && !ed.doc.count);
        tx_at++, tx_phase = 0;
    }
    return false;
}

/* The menus and the dialogs of the shell: a doodad is selected; the File menu opens and Escape closes it, the doodad
 * still selected, and the next Escape, with nothing open, deselects as before; Escape cancels Open, Save As, each row
 * of tx_dialogs, Choose Color (back in Region Properties, as its Cancel) and Rename, and closes the Region palette's
 * context menu. An edit, then Exit asks to save: Escape stays in the editor. */
static void TX_StepShell(void) {
    struct nk_vec2 p;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !Ed_Project(Ed_Pos(LAYER_DOODADS, 0)[0], Ed_Pos(LAYER_DOODADS, 0)[1], 0, &p)) break;
        TE_Down(p.x, p.y), TE_Up(), te.stage++;
        break;
    case 1:
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == 0);
        if (TE_Click(TX_T("Datei-#"))) te.stage++;
        break;
    case 2: if (TE_Find(TX_T("Karte öffnen-# ..."))) TX_Escape(), te.stage++; break;
    case 3:
        T_ASSERT(!TE_Find(TX_T("Karte öffnen-# ..."))); /* the menu is closed */
        T_EQ(ed.sel.index, 0);                          /* and took the key: nothing else followed it */
        TX_Escape(), te.stage++;
        break;
    case 4:
        T_EQ(ed.sel.index, -1);
        TE_Key(SDLK_o, KMOD_LCTRL), te.stage++;
        break;
    case 5: if (ed.dialog == DLG_OPEN && TE_Find(TX_T("Abbrechen-#"))) TX_Escape(), te.stage++; break;
    case 6:
        T_EQ(ed.dialog, DLG_NONE);
        if (TE_Click(TX_T("Datei-#"))) te.stage++;
        break;
    case 7: if (TE_Click(TX_T("Karte speichern unter-# ..."))) te.stage++; break;
    case 8: if (ed.dialog == DLG_SAVE_AS && TE_Find(TX_T("Abbrechen-#"))) TX_Escape(), te.stage++; break;
    case 9:
        T_EQ(ed.dialog, DLG_NONE);
        T_STREQ(ed.doc.path, tx_editions[tx_ed].map);
        tx_at = tx_phase = 0, te.stage++;
        break;
    case 10: if (TX_Dialogs()) TX_OpenRegion(), te.wait = 1, te.stage++; break;
    case 11: if (TE_Click(TX_T("Farbe wählen-#"))) te.stage++; break;
    case 12: if (ed.dialog == DLG_COLOR && TE_Find(TX_T("Wählen Sie eine Farbe-#"))) TX_Escape(), te.stage++; break;
    case 13:
        T_EQ(ed.dialog, DLG_REGION);
        TX_Escape(), te.stage++;
        break;
    case 14:
        T_EQ(ed.dialog, DLG_NONE);
        TE_Key(SDLK_r, 0), te.stage++;
        break;
    case 15: if (TX_RightClick("Region 000")) te.stage++; break;
    case 16: if (TE_Find(TX_T("Gebiet umbenennen-#"))) TX_Escape(), te.stage++; break;
    case 17:
        T_ASSERT(!TE_Find(TX_T("Gebiet umbenennen-#")) && ed.dialog == DLG_NONE);
        if (TX_RightClick("Region 000")) te.stage++;
        break;
    case 18: if (TE_Click(TX_T("Gebiet umbenennen-#"))) te.stage++; break;
    case 19: if (ed.dialog == DLG_RENAME && TE_Find(TX_T("Abbrechen-#"))) TE_Type("Anders"), te.stage++; break;
    case 20: TX_Escape(), te.stage++; break;
    case 21:
        T_EQ(ed.dialog, DLG_NONE);
        T_STREQ(((w3rRegion_t const *)Ed_List(LAYER_REGIONS)->recs)[0].name, "Region 000");
        T_EQ(ed.doc.count, 0u);
        Ed_Delete(LAYER_DOODADS, 0);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 22: if (ed.dialog == DLG_DISCARD && TE_Find(TX_T("Abbrechen-#"))) TX_Escape(), te.stage++; break;
    case 23:
        T_ASSERT(ed.dialog == DLG_NONE && !ed.quit && ed.after == AFTER_NONE);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 24: if (!Ed_Dirty()) TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; break;
    }
}

TEST(editor, escape_closes_the_open_menu_and_cancels_each_dialog) {
    FOR_LOOP(e, sizeof(tx_editions) / sizeof(*tx_editions)) {
        tx_ed = e;
        TE_Begin(TX_StepShell);
        Cvar_Set("fs_expansion", tx_editions[e].expansion);
        TE_Run(tx_editions[e].map);
        T_EQ(te.stage, 25u);
        T_EQ(tx_at, (uint32_t)(sizeof(tx_dialogs) / sizeof(*tx_dialogs)));
    }
    Cvar_Set("fs_expansion", "0");
}

/* The Object Editor: Enter on the Footman's Hit Points opens the value dialog, 777 is typed over the value and Escape
 * cancels: the value is the table's, no edit was made. Its Edit menu opens and Escape closes it, the window staying.
 * New Custom Unit from the menu, a name typed, Escape: no object was made. */
static void TX_StepObjects(void) {
    cstring_t const hp = TX_T("Werte-# - Trefferpunkte-#");
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        if (!tx_footman[tx_at]) te.stage++;
        else if (TE_Click(TX_T(tx_footman[tx_at]))) tx_at++;
        break;
    case 1: if (TE_Click(hp)) te.stage++; break;
    case 2: if (edoe.field >= 0) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 3:
        if (ed.dialog != DLG_OBJECT || !TE_Find(tx_editions[tx_ed].hp)) break;
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 4: TE_Type("777"), te.stage++; break;
    case 5: if (!strcmp(edoe.value, "777")) TX_Escape(), te.stage++; break;
    case 6:
        T_EQ(ed.dialog, DLG_NONE);
        T_ASSERT(TX_Value(hp, tx_editions[tx_ed].hp) && edoe.open);
        T_ASSERT(!ed.doc.count && !Ed_Dirty());
        if (TE_Click(TX_T("Bearbeiten-#"))) te.stage++; /* the window's own Edit menu, drawn after the shell's */
        break;
    case 7: if (TE_Find(TX_T("Neues Objekt (Einheit) ...-#"))) TX_Escape(), te.stage++; break;
    case 8:
        T_ASSERT(!TE_Find(TX_T("Neues Objekt (Einheit) ...-#")) && edoe.open && ed.dialog == DLG_NONE);
        if (TE_Click(TX_T("Bearbeiten-#"))) te.stage++;
        break;
    case 9: if (TE_Click(TX_T("Neues Objekt (Einheit) ...-#"))) te.stage++; break;
    case 10:
        if (ed.dialog != DLG_OBJECT || !TE_Find(TX_T("Basis-Einheit:-#"))) break;
        tx_count = ARRAY_COUNT(edoe.objs);
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 11: TE_Type("Neu"), te.stage++; break;
    case 12: if (!strcmp(edoe.value, "Neu")) TX_Escape(), te.stage++; break;
    case 13:
        T_EQ(ed.dialog, DLG_NONE);
        T_EQ(ARRAY_COUNT(edoe.objs), tx_count);
        T_ASSERT(!TE_Find("Neu") && !ed.doc.count && !Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, escape_cancels_the_object_editors_value_and_new_object_dialogs) {
    FOR_LOOP(e, sizeof(tx_editions) / sizeof(*tx_editions)) {
        tx_ed = e, tx_at = 0;
        TE_Begin(TX_StepObjects);
        Cvar_Set("fs_expansion", tx_editions[e].expansion);
        TE_Run(tx_editions[e].map);
        T_EQ(te.stage, 14u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The two dialogs with OK alone, where Escape is that button as in a Windows message box: the warning before the
 * first edit of a script made from GUI triggers, and ScriptErrorDialog after Validate found the typed line. */
static void TX_StepScript(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_F4, 0), te.stage++; break;
    case 1: if (Ed_ScriptShown() && TE_Find("1")) TE_Down(200, 160), te.release = true, te.stage++; break;
    case 2: TE_Key(SDLK_HOME, 0), te.stage++; break;
    case 3: TE_Type("no jass "), te.stage++; break;
    case 4: if (ed.dialog == DLG_SCRIPT_GUI && TE_Find(TX_T("OK-#"))) TX_Escape(), te.stage++; break;
    case 5:
        T_EQ(ed.dialog, DLG_NONE);
        Ed_CmdValidate(), te.wait = 1, te.stage++;
        break;
    case 6: if (ed.dialog == DLG_SCRIPT_ERRORS && TE_Find(TX_T("OK-#"))) TX_Escape(), te.stage++; break;
    case 7:
        T_EQ(ed.dialog, DLG_NONE);
        T_ASSERT(Ed_Dirty()); /* the typed line stays: Escape closed the dialogs and took nothing back */
        TE_Close(), te.stage++;
        break;
    case 8: if (ed.dialog == DLG_DISCARD && TE_Click(TX_T("Nein-#"))) te.stage++; break;
    }
}

TEST(editor, escape_closes_the_script_dialogs_that_have_ok_alone) {
    FOR_LOOP(e, sizeof(tx_editions) / sizeof(*tx_editions)) {
        tx_ed = e;
        TE_Begin(TX_StepScript);
        Cvar_Set("fs_expansion", tx_editions[e].expansion);
        TE_Run(tx_editions[e].codec);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The Unit palette with a building chosen. Clicks inside its window where no control is (the title, its left edge,
 * the strip under the list) place nothing and leave the building chosen. With the player menu open, Escape closes the
 * menu alone; open again, a press on the map below the window closes it and places nothing (it placed the building:
 * the press went on to the map), and the next click there, on the map with no menu open, places one. */
static void TX_StepPalette(void) {
    struct nk_window const *w = ed.doc.open ? nk_window_find(ed.nk, "units") : NULL;
    struct nk_rect const r = w ? w->bounds : nk_rect(0, 0, 0, 0);
    struct nk_vec2 const inside[] = { { r.x + r.w / 2, r.y + 4 }, { r.x + 1, r.y + r.h / 2 },
                                      { r.x + r.w / 2, r.y + r.h - 2 } };
    float x, y;
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_u, 0), te.stage++; break;
    case 1:
        if (!w || !TE_Icon(TX_T("BTNTesthXbl-#.blp"), &x, &y)) break;
        tx_count = TX_Units(), tx_at = 0;
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 2:
        if (edu.object < 0) break;
        T_EQ(TX_Units(), tx_count);
        if (tx_at == sizeof(inside) / sizeof(*inside)) te.stage++;
        else TE_Down(inside[tx_at].x, inside[tx_at].y), te.release = true, tx_at++;
        break;
    case 3: if (TE_Click(TX_T("Spieler 1-#"))) te.stage++; break;
    case 4: if (TE_Find(TX_T("Spieler NP-#"))) TX_Escape(), te.stage++; break;
    case 5:
        T_ASSERT(!TE_Find(TX_T("Spieler NP-#")) && edu.object >= 0); /* the menu went, the building stays chosen */
        if (TE_Click(TX_T("Spieler 1-#"))) te.stage++;
        break;
    case 6:
        if (!TE_Find(TX_T("Spieler NP-#"))) break;
        TE_Down(r.x + r.w / 2, r.y + r.h + TX_BELOW), te.release = true, te.stage++;
        break;
    case 7:
        T_ASSERT(!TE_Find(TX_T("Spieler NP-#")) && edu.object >= 0);
        T_EQ(TX_Units(), tx_count);
        T_EQ(ed.doc.count, 0u);
        TE_Down(r.x + r.w / 2, r.y + r.h + TX_BELOW), te.release = true, te.stage++;
        break;
    case 8:
        T_EQ(TX_Units(), tx_count + 1); /* below the window is the map */
        TX_Escape(), te.stage++;
        break;
    case 9:
        T_EQ(edu.object, -1);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 10: if (!Ed_Dirty()) TE_Close(), te.stage++; break;
    }
}

TEST(editor, clicks_in_the_unit_palette_and_on_its_open_menu_stay_off_the_map) {
    FOR_LOOP(e, sizeof(tx_editions) / sizeof(*tx_editions)) {
        tx_ed = e;
        TE_Begin(TX_StepPalette);
        Cvar_Set("fs_expansion", tx_editions[e].expansion);
        TE_Run(tx_editions[e].map);
        T_EQ(te.stage, 11u);
    }
    Cvar_Set("fs_expansion", "0");
}
