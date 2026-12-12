/*
 * test_editor_objprops.c - the properties dialogs of placed objects (games/warcraft-3/editor/ed_objprops.c,
 * ed_objprops_data.c, docs/editor/object-properties.md) with test_editor.h's hand, on the pathing maps
 * Maps\Editor\Pathing.w3m and .w3x (tools/wc3fixturegen.py pathing, pathing-tft): war3mapUnits.doo's Hpal, hfoo (player
 * 0, facing 1.57; in subversion 11 item table 1 and two item sets), nfod, nmrl, ngol (player 15, 12500 gold) and sloc;
 * war3map.doo's XTst, XBrg, XBar (a destructable at -320, -320), Zzzz and XNon, each facing 270 degrees with life 100.
 * The fixture data (resources-src/EditorData) moves every number of [UnitPropertiesDialog] and [DoodadPropsDialog] off
 * retail's (by 2 in Reign of Chaos, 4 in The Frozen Throne), tags each string with its edition (-R, -X), and gives
 * HXhe 611 hit points, 222 mana and attributes 21, 12, 17 (TFT 722, 333, 23, 14, 19), XBar 55 hit points (TFT 65) and
 * MiscGame.txt's MaxHeroLevel 12 (TFT 14).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_objprops.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TO_TEXTS 4     // edition texts TO_T keeps at once: a step names at most this many
#define TO_FOOTMAN 1   // hfoo's index in the pathing maps' war3mapUnits.doo
#define TO_MINE 4      // ngol's
#define TO_UNITS 6     // placements the pathing maps' war3mapUnits.doo holds
#define TO_WALL 0      // XTst's index in their war3map.doo: a 4 by 4 wall at 0, -64 (cells 14-17 by 12-15)
#define TO_BARRIER 2   // XBar's: a destructable at -320, -320 that is no bridge, so it stamps no pathing
#define TO_EDIT_H 20.0f  // pixels; a number field's edit box height (ed_objprops.c's ED_OBJ_EDIT_H): a click at half
#define TO_EPSILON 0.001f // radians and scale; how far a stored float may lie from the expected one

/* The edition a test runs in: its fs_expansion, the letter its strings end in, the pathing map, the owner menu's
 * entry for war3map.w3i's player 2, XBar's hit points and MaxHeroLevel. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved, player2;
    uint32_t barrier, max_level;
} const to_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Doc\\ObjProps.w3m", "Spieler 3-R", 55, 12 },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\ObjProps.w3x", "WESTRING_PLAYER_02", 65, 14 },
};

static uint32_t to_ed; /* the edition of the running test */

/* A fixture text of the running edition: text with each # the edition's letter. */
static cstring_t TO_T(cstring_t text) {
    static char out[TO_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    char *s = out[next++ % TO_TEXTS], *at = s;
    snprintf(s, ED_MAX_STRING, "%s", text);
    while ((at = strchr(at, '#'))) *at = to_editions[to_ed].tag;
    return s;
}

static dooUnit_t const *TO_Unit(uint32_t i) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[i]; }
static dooDoodad_t const *TO_Doodad(uint32_t i) { return &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[i]; }

/* A click (single, or the double-click World Editor opens the dialog with) on record index's place in the viewport. */
static bool TO_ClickRecord(edLayer_t layer, uint32_t index, bool twice) {
    float const *pos = Ed_Pos(layer, index);
    struct nk_vec2 p;
    if (!Ed_Project(pos[0], pos[1], pos[2], &p)) return false;
    twice ? TE_DoubleClick(p.x, p.y) : TE_Down(p.x, p.y);
    te.release = true;
    return true;
}

/* A click into the edit box of a number field whose label is drawn as label: the label's place moved by the layout's
 * offset from the label part to the edit part. */
static bool TO_ClickField(cstring_t label, edObjPart_t lab, edObjPart_t edit) {
    teText_t const *t = TE_Find(label);
    if (!t) return false;
    float const dx = (float)(edo.parts[edit].x - edo.parts[lab].x) + 8;
    float const dy = (float)(edo.parts[edit].y - edo.parts[lab].y) + TO_EDIT_H / 2;
    TE_Down(t->rect.x + dx, t->rect.y + dy), te.release = true;
    return true;
}

/* Each edition's parts from its WorldEditLayout.txt sections (the fixture's numbers retail's plus 2 or 4), the texts
 * and MaxHeroLevel. */
TEST(editor, object_properties_data_follows_the_edition) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, 2) {
        Cvar_Set("fs_expansion", to_editions[e].expansion);
        to_ed = e;
        T_ASSERT(ex.Init(NULL));
        int32_t const d = e ? 4 : 2;
        T_ASSERT(edo.parts[OU_DLG].w == 344 + d && edo.parts[OU_DLG].h == 290 + d); /* retail's Dlg_Size 344,290 */
        T_ASSERT(edo.parts[OU_RES_EDIT].x == 70 + d && edo.parts[OU_RES_EDIT].w == 50 + d && !edo.parts[OU_RES_EDIT].h);
        T_EQ(edo.heights[OA_OWNER], 25 + d);
        T_STREQ(edo.text[O_UNITPROPS], TO_T("Einheiten-Eigenschaften-#"));
        T_STREQ(edo.text[O_DOODPROPS], TO_T("Doodad-Eigenschaften-#"));
        T_STREQ(edo.text[O_GOLD], TO_T("Menge Gold-#"));
        T_STREQ(edo.text[O_DHPINFO], TO_T("von %d Leben-#"));
        T_STREQ(edo.text[O_COLOR_00], TO_T("Rot-#"));
        T_STREQ(Ed_Text(S_UNDO_MODIFY_UNIT), TO_T("Einheiten modifizieren-#"));
        T_EQ(edo.max_level, to_editions[e].max_level);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* By mouse and keyboard in each edition: a click selects the gold mine, a double-click opens Unit Properties with its
 * owner and gold; the gold becomes 7777 by typing and Enter, one edit named Modify Units. Undo takes the map back to
 * its bytes (a save is the archive as read), Redo brings the edit again. */
static void TO_StepGold(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TO_ClickRecord(LAYER_UNITS, TO_MINE, false)) te.stage++; break;
    case 1:
        if (ed.sel.layer != LAYER_UNITS || ed.sel.index != TO_MINE) break;
        TO_ClickRecord(LAYER_UNITS, TO_MINE, true), te.stage++;
        break;
    case 2:
        if (ed.dialog != DLG_OBJPROPS || !TE_Find(TO_T("Einheiten-Eigenschaften-#"))) break;
        T_ASSERT(TE_Find(TO_T("Menge Gold-#")) && TE_Find(TO_T("Besitzer-#")) && TE_Find(TO_T("Allgemein-#")));
        /* 15 is no neutral of the TFT map's 24 to 27: World Editor's player name, here the key the fixture lacks */
        T_ASSERT(TE_Find(to_ed ? "WESTRING_PLAYER_15" : "Spieler NP-R"));
        T_ASSERT(!TE_Find(TO_T("Stufe-#")) && !TE_Find(TO_T("Inventar-#"))); /* no hero, no inventory */
        T_EQ(ed.doc.count, 0u);
        if (TE_Click("12500")) te.stage++;
        break;
    case 3: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 4: TE_Type("7777"), te.stage++; break;
    case 5:
        if (!TE_Find("7777")) break;
        T_ASSERT(ed.doc.count == 0 && TO_Unit(TO_MINE)->gold == W3_UNIT_GOLD); /* nothing before OK */
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 6: {
        if (ed.dialog != DLG_NONE) break;
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(ed.doc.count == 1 && cmd && cmd->kind == CMD_MODIFY && cmd->layer == LAYER_UNITS);
        T_EQ(TO_Unit(TO_MINE)->gold, 7777u);
        T_ASSERT(ed.sel.layer == LAYER_UNITS && ed.sel.index == TO_MINE);
        if (TE_Click(TO_T("Bearbeiten-#"))) te.stage++;
        break;
    }
    case 7: if (TE_Click(TO_T("Rückgängig-#: Einheiten modifizieren-#"))) te.stage++; break;
    case 8:
        if (ed.doc.done) break;
        T_EQ(TO_Unit(TO_MINE)->gold, W3_UNIT_GOLD);
        TE_RemoveSaved(to_editions[to_ed].saved);
        T_ASSERT(Ed_SaveAs(to_editions[to_ed].saved));
        T_ASSERT(TE_SameAs(to_editions[to_ed].saved, to_editions[to_ed].map));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 9:
        if (!ed.doc.done) break;
        T_EQ(TO_Unit(TO_MINE)->gold, 7777u);
        TE_RemoveSaved(to_editions[to_ed].saved);
        T_ASSERT(Ed_SaveAs(to_editions[to_ed].saved));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_properties_gold_is_one_edit) {
    FOR_LOOP(e, 2) {
        TE_Begin(TO_StepGold);
        Cvar_Set("fs_expansion", to_editions[e].expansion);
        to_ed = e;
        TE_Run(to_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* Edit > Edit Properties opens the selection's dialog too; the owner menu gives the footman to player 2 (the map's
 * third player) and OK makes it one edit: the viewport draws the footman in its new owner's colour, and Undo gives it
 * back. Cancel then drops a typed facing, and an unchanged OK is no edit. */
static void TO_StepOwner(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TO_ClickRecord(LAYER_UNITS, TO_FOOTMAN, false)) te.stage++; break;
    case 1: if (ed.sel.index == TO_FOOTMAN && TE_Click(TO_T("Bearbeiten-#"))) te.stage++; break;
    case 2: if (TE_Click(TO_T("Eigenschaften bearbeiten-# ..."))) te.stage++; break;
    case 3:
        if (ed.dialog != DLG_OBJPROPS || !TE_Find(TO_T("Spieler 1-#"))) break;
        T_ASSERT(TE_Find("90") && TE_Find(TO_T("Trefferpunkte %-#")) && !TE_Find(TO_T("Menge Gold-#")));
        T_ASSERT(TE_Find(TO_T("Abgelegte Gegenstände-#"))); /* a unit's Items Dropped page */
        if (TE_Click(TO_T("Spieler 1-#"))) te.stage++;
        break;
    case 4: if (TE_Click(to_editions[to_ed].player2)) te.stage++; break;
    case 5: if (TE_Find(to_editions[to_ed].player2) && TE_Click(TO_T("OK-#"))) te.stage++; break;
    case 6: {
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 1 && TO_Unit(TO_FOOTMAN)->player == 2);
        renderEntity_t const *e = TE_Entity(LAYER_UNITS, TO_FOOTMAN);
        if (!e || e->owner != 2) break; /* the next render draws it */
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    }
    case 7: {
        renderEntity_t const *e = TE_Entity(LAYER_UNITS, TO_FOOTMAN);
        if (ed.doc.done || !e || e->owner != 0) break;
        T_EQ(TO_Unit(TO_FOOTMAN)->player, 0u);
        TO_ClickRecord(LAYER_UNITS, TO_FOOTMAN, true), te.stage++;
        break;
    }
    case 8: if (ed.dialog == DLG_OBJPROPS && TE_Click("90")) te.stage++; break;
    case 9: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 10: TE_Type("45"), te.stage++; break;
    case 11: if (TE_Find("45") && TE_Click(TO_T("Abbrechen-#"))) te.stage++; break;
    case 12:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(!ed.doc.done && fabsf(TO_Unit(TO_FOOTMAN)->angle - 1.57f) <= TO_EPSILON);
        TO_ClickRecord(LAYER_UNITS, TO_FOOTMAN, true), te.stage++;
        break;
    case 13: if (ed.dialog == DLG_OBJPROPS && TE_Find("90") && TE_Click(TO_T("OK-#"))) te.stage++; break;
    case 14:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(!ed.doc.done && ed.doc.count == 1); /* only the undone owner change is held */
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_properties_owner_redraws_and_cancel_makes_no_edit) {
    FOR_LOOP(e, 2) {
        TE_Begin(TO_StepOwner);
        Cvar_Set("fs_expansion", to_editions[e].expansion);
        to_ed = e;
        TE_Run(to_editions[e].map);
        T_EQ(te.stage, 15u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* Doodad Properties of the destructable XBar: its life as "of 55 Life" (TFT 65) from DestructableData.slk; scale X 150%
 * and life 40% typed, OK is one edit named Modify Doodads that rebuilds the pathing under it, and Undo restores. */
static void TO_StepDoodad(void) {
    static uint32_t const wall[4] = { 14, 12, 17, 15 }, all[4] = { 0, 0, 31, 31 }; /* XTst's cells; the map's */
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_EQ(TE_Rebuilt(all), 0u);
        if (TO_ClickRecord(LAYER_DOODADS, TO_BARRIER, true)) te.stage++;
        break;
    case 1: {
        char hp[ED_MAX_STRING];
        snprintf(hp, sizeof(hp), TO_T("von %u Leben-#"), to_editions[to_ed].barrier);
        if (ed.dialog != DLG_OBJPROPS || !TE_Find(TO_T("Doodad-Eigenschaften-#"))) break;
        T_ASSERT(TE_Find(hp) && TE_Find("270") && TE_Find(TO_T("Skalierung (%)-#")) && TE_Find(TO_T("Allgemein-D#")));
        if (TE_Click("100")) te.stage++; /* the life, the last of the four 100s */
        break;
    }
    case 2: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 3: TE_Type("40"), te.stage++; break;
    case 4: if (TE_Find("40") && TO_ClickField(TO_T("X-#"), OD_SX_LABEL, OD_SX_EDIT)) te.stage++; break;
    case 5: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 6: TE_Type("150"), te.stage++; break;
    case 7: if (TE_Find("150") && TE_Click(TO_T("OK-#"))) te.stage++; break;
    case 8: {
        if (ed.dialog != DLG_NONE) break;
        dooDoodad_t const *d = TO_Doodad(TO_BARRIER);
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(ed.doc.count == 1 && cmd && cmd->kind == CMD_MODIFY && cmd->layer == LAYER_DOODADS);
        T_ASSERT(fabsf(d->scale[0] - 1.5f) <= TO_EPSILON && d->scale[1] == 1 && d->life == 40);
        T_ASSERT(!cmd->path.count && !TE_Rebuilt(all)); /* a destructable that is no bridge stamps nothing */
        if (TE_Click(TO_T("Bearbeiten-#"))) te.stage++;
        break;
    }
    case 9: if (TE_Click(TO_T("Rückgängig-#: Doodads modifizieren-#"))) te.stage++; break;
    case 10:
        if (ed.doc.done) break;
        T_ASSERT(TO_Doodad(TO_BARRIER)->scale[0] == 1 && TO_Doodad(TO_BARRIER)->life == 100);
        TO_ClickRecord(LAYER_DOODADS, TO_WALL, true), te.stage++;
        break;
    case 11: if (ed.dialog == DLG_OBJPROPS && !TE_Find(TO_T("Leben (%)-#")) && TE_Click("270")) te.stage++; break;
    case 12: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 13: TE_Type("0"), te.stage++; break;
    case 14: if (!TE_Find("270") && TE_Click(TO_T("OK-#"))) te.stage++; break;
    case 15: {
        if (ed.dialog != DLG_NONE) break;
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_MODIFY && cmd->path.count == 2 && TO_Doodad(TO_WALL)->angle == 0);
        T_EQ(TE_Rebuilt(wall), 16u); /* the wall's 4 by 4 cells as it stood and as it stands */
        T_EQ(TE_Rebuilt(all), 16u);
        Ed_Undo();
        T_ASSERT(fabsf(TO_Doodad(TO_WALL)->angle - 1.5f * (float)M_PI) <= TO_EPSILON && !TE_Rebuilt(all));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
    }
}

TEST(editor, object_properties_doodad_scale_and_life) {
    FOR_LOOP(e, 2) {
        TE_Begin(TO_StepDoodad);
        Cvar_Set("fs_expansion", to_editions[e].expansion);
        to_ed = e;
        TE_Run(to_editions[e].map);
        T_EQ(te.stage, 16u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* A hero placed from the Unit palette: its dialog shows hit points and mana of UnitBalance.slk's, the level "of 12
 * Levels" (TFT 14) and an Inventory page; a typed level 20 is kept to MaxHeroLevel. In The Frozen Throne's format,
 * Use Default Attributes unchecked writes UnitBalance.slk's attributes. The new hero still keeps World Editor's rules
 * but the level (W3_UnitCheck). */
static void TO_StepHero(void) {
    switch (te.stage) {
    case 0: {
        if (!ed.doc.open) break;
        FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects)
            if (o->b.value == FS_SLKKey("HXhe")) edu.object = (int32_t)(o - edu.objects), edu.owner = 0;
        T_ASSERT(edu.object >= 0 && Ed_UnitPlaceAt(-150, -200));
        edu.object = -1;
        te.stage++;
        break;
    }
    case 1: if (TO_ClickRecord(LAYER_UNITS, TO_UNITS, true)) te.stage++; break;
    case 2:
        if (ed.dialog != DLG_OBJPROPS || !TE_Find(TO_T("Stufe-#"))) break;
        T_ASSERT(TE_Find(TO_T(to_ed ? "von 722-#" : "von 611-#")) && TE_Find(TO_T(to_ed ? "von 333 Mana-#" :
                 "von 222 Mana-#")));
        T_ASSERT(TE_Find(TO_T(to_ed ? "von 14 Stufen-#" : "von 12 Stufen-#")) && TE_Find(TO_T("Inventar-#")));
        T_ASSERT(!to_ed == !TE_Find(TO_T("Vorgabe-Attribute verwenden-#"))); /* subversion 11's attributes */
        if (TO_ClickField(TO_T("Stufe-#"), OU_LEVEL_LABEL, OU_LEVEL_EDIT)) te.stage++;
        break;
    case 3: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 4: TE_Type("20"), te.stage++; break;
    case 5:
        if (!TE_Find("20")) break;
        if (!to_ed) {
            te.stage = 7;
            break;
        }
        if (TE_Click(TO_T("Vorgabe-Attribute verwenden-#"))) te.stage++;
        break;
    case 6: if (TE_Find("23") && !TE_Grey("23")) te.stage++; break;
    case 7: if (TE_Click(TO_T("OK-#"))) te.stage++; break;
    case 8: {
        if (ed.dialog != DLG_NONE) break;
        dooUnit_t const *u = TO_Unit(TO_UNITS);
        T_ASSERT(ed.doc.count == 2 && Ed_UndoCmd()->kind == CMD_MODIFY);
        T_EQ(u->level, to_editions[to_ed].max_level);
        T_ASSERT(to_ed ? u->stats[0] == 23 && u->stats[1] == 14 && u->stats[2] == 19 : !u->stats[0]);
        w3UnitSite_t site = { .w3e = ed.doc.w3e, .subver = ((unitsFile_t const *)ed.doc.place[LAYER_UNITS])->subver };
        T_ASSERT(W3_UnitSiteOf(&edu.tables, u->id, &site));
        site.player = u->player;
        T_EQ(W3_UnitCheck(&site, u), 1u << W3_UR_LEVEL); /* life and mana kept as World Editor keeps them */
        TE_RemoveSaved(to_editions[to_ed].saved);
        T_ASSERT(Ed_SaveAs(to_editions[to_ed].saved));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
    }
}

TEST(editor, object_properties_hero_level_and_attributes) {
    FOR_LOOP(e, 2) {
        TE_Begin(TO_StepHero);
        Cvar_Set("fs_expansion", to_editions[e].expansion);
        to_ed = e;
        TE_Run(to_editions[e].map);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The writer the dialog and maptool -units -set share (w3_units.c): full life and a unit's own mana are kept as
 * W3_UNIT_OWN, the forms the 1.29.2 maps keep, so a placement given them back keeps every World Editor rule; a facing
 * wraps to 0 to 2 pi; a level stays within MaxHeroLevel; the names maptool takes. */
TEST(editor, unit_fields_are_written_as_world_editor_keeps_them) {
    w3UnitRow_t const row = { .id = FS_SLKKey("HXhe"), .mana = 222 };
    dooUnit_t u = { .life = 50, .mana = 10, .level = 3 };
    W3_SetUnitField(&u, &row, &(w3UnitSet_t){ W3_UF_LIFE, 100, 0 });
    W3_SetUnitField(&u, &row, &(w3UnitSet_t){ W3_UF_MANA, 222, 0 });
    T_ASSERT(u.life == W3_UNIT_OWN && u.mana == W3_UNIT_OWN);
    W3_SetUnitField(&u, &row, &(w3UnitSet_t){ W3_UF_LIFE, 0, 0 });
    W3_SetUnitField(&u, &row, &(w3UnitSet_t){ W3_UF_MANA, 50, 0 });
    T_ASSERT(u.life == 1 && u.mana == 50);
    W3_SetUnitField(&u, NULL, &(w3UnitSet_t){ W3_UF_MANA, 222, 0 });
    T_EQ(u.mana, 222);
    W3_SetUnitField(&u, &row, &(w3UnitSet_t){ W3_UF_FACING, -90, 0 });
    T_ASSERT(fabsf(u.angle - (float)DEG2RAD(270)) <= TO_EPSILON);
    W3_SetUnitField(&u, &row, &(w3UnitSet_t){ W3_UF_LEVEL, 30, 10 });
    T_EQ(u.level, 10u);
    W3_SetUnitField(&u, &row, &(w3UnitSet_t){ W3_UF_LEVEL, 0, 10 });
    T_EQ(u.level, 1u);
    W3_SetUnitField(&u, &row, &(w3UnitSet_t){ W3_UF_GOLD, -5, 0 });
    W3_SetUnitField(&u, &row, &(w3UnitSet_t){ W3_UF_OWNER, 27, 0 });
    T_ASSERT(u.gold == 0 && u.player == 27);
    T_ASSERT(W3_UnitFieldByName("gold") == W3_UF_GOLD && W3_UnitFieldByName("owner") == W3_UF_OWNER);
    T_EQ(W3_UnitFieldByName("color"), W3_UF_COUNT);
}
