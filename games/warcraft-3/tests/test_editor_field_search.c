/* Regression coverage for the Object Editor and Ctrl+K on both editions of the pathing map. */
#include "test_editor.h"
#include "editor/edp.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_object_filter.h"
#include "games/warcraft-3/editor/ed_grid.h"
#include <string.h>

static char fs_tag;

static cstring_t FS_Tag(cstring_t text) {
    static char buf[ED_MAX_STRING];
    return TE_Tagged(text, fs_tag, buf, sizeof(buf));
}

static void FS_Select(w3ObjKind_t tab, uint32_t id) {
    Ed_ObjTab(tab), Ed_ObjOpen();
    FOR_LOOP(i, ARRAY_COUNT(edoe.objs))
        if (edoe.objs[i].id == id) return Ed_ObjSelect((int32_t)i);
    T_ASSERT(false);
}

/* Hit Points is above Defense Type. The two requirements have different icons. */
static void FS_Common(void) {
    float x = 0, y = 0, x2 = 0, y2 = 0;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        FS_Select(W3O_UNITS, MAKEFOURCC('h','X','f','t')), te.stage++;
        break;
    case 1: {
        teText_t const *hp = TE_Find(FS_Tag("Werte-# - Trefferpunkte-#"));
        teText_t const *def = TE_Find(FS_Tag("Kampf-# - Rüstungsart-#"));
        T_ASSERT(hp && def && hp->rect.y < def->rect.y);
        uint32_t rows = 0;
        FOR_LOOP(i, te.num_texts) if (!strcmp(te.texts[i].text, FS_Tag("Werte-# - Trefferpunkte-#"))) rows++;
        T_EQ(rows, 1u);
        FS_Select(W3O_UPGRADES, MAKEFOURCC('R','X','h','w'));
        Ed_ObjFilterFocus(), te.stage++;
        break;
    }
    case 2: if (Ed_ObjFilterTyping()) TE_Type("greq"), te.stage++; break;
    case 3:
        if (!TE_Find(FS_Tag("Stufe 3-# - Technik-# - Voraussetzungen-#"))) break;
        T_ASSERT(TE_IconN(FS_Tag("BTNTesthXbl-#.blp"), 1, &x, &y));
        T_ASSERT(TE_Icon(FS_Tag("BTNTesthXca-#.blp"), &x2, &y2));
        T_ASSERT(x < x2 && y == y2);
        TE_Key(SDLK_d, KMOD_LCTRL), te.stage++;
        break;
    case 4:
        if (!edoe.raw) break;
        T_ASSERT(TE_Find("hXbl,hXca") && !TE_Icon(FS_Tag("BTNTesthXca-#.blp"), &x, &y));
        T_ASSERT(!Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

/* Enter must edit the right object and level. The search itself must leave the document alone. */
static void FS_Search(void) {
    uint32_t n;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        TE_Key(SDLK_k, KMOD_LCTRL), te.stage++;
        break;
    case 1: {
        Edp_PaletteSetQuery("trefferpunkte");
        edpPaletteHit_t const *hits = Edp_PaletteHits(&n);
        T_ASSERT(n && !strcmp(hits[0].category, "Field") && hits[0].icon == EDP_ICON_FIELD);
        Edp_PaletteSetQuery("RXhw greq 4"), hits = Edp_PaletteHits(&n);
        T_EQ(n, 0u);
        Edp_PaletteSetQuery(""), TE_Type("Fußvolk treff"), te.stage++;
        break;
    }
    case 2: {
        edpPaletteHit_t const *hits = Edp_PaletteHits(&n);
        T_ASSERT(n && !strcmp(hits[0].category, "Field") && strstr(hits[0].label, "Trefferpunkte"));
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    }
    case 3:
        T_ASSERT(ed.dialog == DLG_OBJECT && edoe.dialog == OD_FIELD && edoe.sel >= 0);
        T_ASSERT(edoe.sel >= 0 && edoe.objs[edoe.sel].id == MAKEFOURCC('h','X','f','t'));
        T_ASSERT(edoe.field >= 0 && edoe.data[edoe.tab].fields[edoe.field].id == MAKEFOURCC('u','h','p','m'));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 4:
        Ed_ObjClose(), Edp_PaletteOpen(), Edp_PaletteSetQuery("RXhw greq 3");
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 5:
        T_ASSERT(ed.dialog == DLG_OBJECT && edoe.tab == W3O_UPGRADES && edoe.level == 3);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 6: {
        Ed_ObjClose(), Edp_PaletteOpen(), Edp_PaletteSetQuery("second line");
        edpPaletteHit_t const *hits = Edp_PaletteHits(&n);
        T_ASSERT(n && !strcmp(hits[0].category, "Map text") && strstr(hits[0].detail, "10"));
        Edp_PaletteSetQuery("map name"), TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    }
    case 7:
        T_EQ(ed.dialog, DLG_MAPPROPS);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 8:
        Edp_PaletteOpen(), Edp_PaletteSetQuery("grid mittel"), TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 9:
        T_ASSERT(Ed_GridDrawn()->step > 0);
        Ed_SetGrid(GRID_NONE, false);
        Edp_PaletteOpen(), Edp_PaletteSetQuery("brush erhöhen"), TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 10:
        T_ASSERT(ed.brush.tool == BRUSH_RAISE && !Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

static void FS_Run(teStep_t step, uint32_t stages) {
    FOR_LOOP(e, 2) {
        TE_Begin(step);
        fs_tag = e ? 'X' : 'R';
        Cvar_Set("fs_expansion", e ? "1" : "0");
        TE_Run(e ? TE_PATHING_TFT : TE_PATHING);
        T_EQ(te.stage, stages);
    }
    Cvar_Set("fs_expansion", "0");
}

TEST(editor_field_search, common_fields_and_list_icons) { FS_Run(FS_Common, 5); }
TEST(editor_field_search, palette_opens_fields_text_settings_grid_and_brushes) { FS_Run(FS_Search, 11); }
