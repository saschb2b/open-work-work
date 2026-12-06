/*
 * test_editor_props.c - the map editor's Map Properties dialog (games/warcraft-3/editor/ed_props.c, ed_props_data.c,
 * docs/editor/map-properties.md) with test_editor.h's hand, and war3map.w3i's properties as World Editor writes them
 * (games/warcraft-3/common/w3_props.c). The fixture data (resources-src/EditorData) moves every number of the dialog's
 * WorldEditLayout.txt sections off retail's (by 2 in Reign of Chaos, 4 in The Frozen Throne), tags each string with
 * its edition (-R, -X) and lists loading screens, map sizes, weather and sound environments of its own. The pathing map
 * is the codec map's war3map.w3i and war3map.wts (tools/wc3fixturegen.py): its author is TRIGSTR_002 ("Open Work
 * Work"), its prologue title empty, its war3map.wts entries 1, 2, 10, 11 and 12. Launch-direct.w3m is 33 by 33 vertices
 * with every camera margin 4 and no war3map.wts.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_props.h"

#define TP_TEXTS 4      // edition texts TP_T keeps at once: a step names at most this many
#define TP_ARROWS 8     // the Size page's arrows, the last triangles of its frame: each side's grow, then shrink
#define TP_LAUNCH "Maps\\Launch-direct.w3m" /* a map large enough for ordered camera bounds (wc3fixturegen.py) */

/* The edition a mouse test runs in: its fs_expansion, the letter its strings end in, the pathing map. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved;
} const tp_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Doc\\Props.w3m" },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\Props.w3x" },
};

static uint32_t tp_ed; /* the edition of the running mouse test */

/* A fixture text of the running edition: text with each # the edition's letter. */
static cstring_t TP_T(cstring_t text) {
    static char out[TP_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tp_editions[tp_ed].tag, out[next++ % TP_TEXTS], ED_MAX_STRING);
}

static wtsFile_t const *TP_Wts(void) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.wts");
    return f ? f->data : NULL;
}

/* The text of the document's war3map.wts entry id, NULL when it has none. */
static cstring_t TP_Entry(wtsFile_t const *wts, uint32_t id) {
    FOR_LOOP(i, wts ? ARRAY_COUNT(wts->strings) : 0) if (wts->strings[i].id == id) return wts->strings[i].text;
    return NULL;
}

/* A click into the empty field below a label: label's text, then as far down as the layout puts the field. */
static bool TP_ClickBelow(cstring_t label, edPropPart_t lab, edPropPart_t field) {
    teText_t const *t = TE_Find(label);
    if (!t) return false;
    float const dy = (float)(edp.parts[field].y - edp.parts[lab].y) + (float)edp.parts[field].h / 2;
    TE_Down(t->rect.x + 8, t->rect.y + dy), te.release = true;
    return true;
}

/* A click on a page tab: the last text drawn that its label starts with, as much of it as the tab shows (ed_props.c's
 * Ed_Tabs cuts the texts when they do not fit). */
static bool TP_Tab(cstring_t label) {
    for (uint32_t i = te.num_texts; i-- > 0;) {
        teText_t const *t = &te.texts[i];
        size_t const n = strlen(t->text);
        if (n < 3 || strncmp(label, t->text, n)) continue;
        return TE_Down(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2), te.release = true, true;
    }
    return false;
}

static void TP_Arrow(uint32_t n) {
    struct nk_vec2 const at = te.tris[te.num_tris - TP_ARROWS + n];
    TE_Down(at.x, at.y), te.release = true;
}

/* Each edition's parts from its WorldEditLayout.txt sections with their origins added (the page's Pane_Pos, the flags'
 * bottom, [FogControls]' FogBase_Pos), the numbers MP_Options and MP_Size give, the strings, and WorldEditData.txt's
 * loading screens (The Frozen Throne's after //#LINENOBETA marked), prologue screens, map sizes, sound environment
 * defaults and colours (A,R,G,B), Weather.slk's and EnvironmentSounds.slk's rows named from the strings. */
TEST(editor, map_properties_data_follows_the_edition) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(NULL));
    T_ASSERT(edp.parts[MP_DLG].w == 396 && edp.parts[MP_DLG].h == 417);
    T_ASSERT(edp.parts[MP_NAME].x == 7 + 12 && edp.parts[MP_NAME].y == 27 + 28 && edp.parts[MP_NAME].w == 362);
    T_ASSERT(edp.parts[MP_FOG_START].x == 7 + 172 + 42 && edp.parts[MP_FOG_START].y == 27 + 28 + 95 + 2 + 24);
    T_ASSERT(edp.parts[MP_WEATHER_MENU].y == 27 + 28 + 95 + 108);
    T_ASSERT(edp.values[MPV_CHECK_H] == 19 && edp.values[MPV_CHECKS_H] == 95 && edp.values[MPV_IMAGE] == 190);
    T_ASSERT(edp.values[MPV_ARROW] == 18 && edp.values[MPV_ARROW_GAP] == 4);
    T_STREQ(edp.text[P_TAB_SIZE], "Größe und Kameragrenzen-R");
    T_STREQ(edp.text[P_AUTHOR], "Autor-R");
    T_STREQ(Ed_Text(S_MAPPROPS), "Karten-Eigenschaften-R");
    T_EQ(edp.num_screens, 3u);
    T_ASSERT(!edp.screens[1].tft && edp.screens[2].tft && !strcmp(edp.screens[2].name, "Nachtelfen X01-R"));
    T_STREQ(edp.screens[0].model, "UI\\Glues\\Loading\\Backgrounds\\Campaigns\\TestTutorial-R.mdl");
    T_ASSERT(edp.num_prologues == 1 && !strcmp(edp.prologues[0].name, "Unbekannt-R"));
    T_ASSERT(edp.num_sizes == 3 && edp.sizes[1].value == 600 && !strcmp(edp.sizes[1].name, "Mittel-R"));
    T_ASSERT(edp.num_weather == 2 && edp.weather[0].value == MAKEFOURCC('R', 'A', 'h', 'r'));
    T_STREQ(edp.weather[1].name, "Lordaeron-Regen (leicht)-R");
    T_ASSERT(edp.num_sounds == 2 && !strcmp(edp.sounds[1].id, "Dungeon") && !strcmp(edp.sounds[1].name, "Dungeon-R"));
    T_ASSERT(edp.num_defaults == 2 && edp.defaults[0].value == 'L' && !strcmp(edp.defaults[0].id, "Dungeon"));
    T_ASSERT(edp.border.r == 10 && edp.border.b == 40 && edp.border.a == 100 && edp.camera.r == 200);
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(ex.Init(NULL));
    T_ASSERT(edp.parts[MP_DLG].w == 398 && edp.parts[MP_NAME].x == 9 + 14);
    T_ASSERT(edp.values[MPV_CHECK_H] == 20 && edp.values[MPV_IMAGE] == 200 && edp.values[MPV_ARROW] == 20);
    T_STREQ(edp.text[P_TAB_SIZE], "Größe und Kameragrenzen-X");
    T_ASSERT(edp.num_screens == 4 && edp.screens[3].tft);
    T_ASSERT(edp.num_weather == 3 && edp.num_sounds == 3 && !strcmp(edp.sounds[2].name, "See-X"));
    T_EQ(edp.border.b, 30);
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");
}

/* By mouse and keyboard in each edition: Scenario > Map Description shows the texts as war3map.wts gives them; the
 * author's (TRIGSTR_002) becomes another, which the entry takes in place; Options hides the minimap in previews; the
 * loading screen becomes the default; the empty prologue title takes text, a new entry (13, one past the highest).
 * OK is one edit named Map Properties; Undo takes the map back to its bytes (a save is the archive as read), Redo
 * brings the edit again and a save holds it. */
static void TP_StepEdit(void) {
    wtsFile_t const *wts = TP_Wts();
    w3iFile_t const *w = ed.doc.w3i;
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TP_T("Szenario-#"))) te.stage++; break;
    case 1: if (TE_Click(TP_T("Kartenbeschreibung-# ..."))) te.stage++; break;
    case 2:
        if (!TE_Find("Open Work Work")) break;
        T_ASSERT(TE_Find("Pathing fixture") && TE_Find("2-4") && TE_Find("Codec fixture with every field set"));
        T_ASSERT(TE_Find(TP_T("Erweiterung benötigt-#")) && TE_Find(TP_T("Nein-#")) && TE_Find("12"));
        T_ASSERT(TE_Find(tp_ed ? "6072" : "6052") && TE_Grey(TP_T("Beschreibung auf Vorgabe zurücksetzen-#")));
        if (TE_Click("Open Work Work")) te.stage++;
        break;
    case 3: TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 4: TE_Type(TP_T("Neu-#")), te.stage++; break;
    case 5: if (TE_Find(TP_T("Neu-#")) && TP_Tab(TP_T("Optionen-#"))) te.stage++; break;
    case 6:
        if (!TE_Find(TP_T("Karten-Optionen-#"))) break;
        T_ASSERT(!TE_Find("Open Work Work"));
        T_ASSERT(!tp_ed == !TE_Find(TP_T("Ashenvale-Regen (stark)-#"))); /* The Frozen Throne's fields */
        T_ASSERT(!tp_ed || (TE_Grey(TP_T("Z-Beginn-#")) && TE_Find(TP_T("Exponential 1-#")))); /* no terrain fog */
        if (TE_Click(TP_T("Minikarte in Preview-Bildschirmen verbergen-#"))) te.stage++;
        break;
    case 7: if (TP_Tab(TP_T("Lade-Bildschirm-#"))) te.stage++; break;
    case 8:
        if (!TE_Find(TP_T("Lade-Bildschirm-Grafik-#"))) break;
        T_ASSERT(TE_Find("Loading text") && TE_Find("Subtitle"));
        T_ASSERT(!tp_ed ? TE_Grey(TP_T("Importierte Datei verwenden-#")) : !!TE_Find("Objects\\LoadingScreen.mdx"));
        if (TE_Click(TP_T("Vorgabe-Bildschirm benutzen-#"))) te.stage++;
        break;
    case 9: if (TP_Tab(TP_T("Prolog-Bildschirm-#"))) te.stage++; break;
    case 10:
        if (TE_Find(TP_T("Prolog-Bildschirm-Grafik-#")) && TE_Find("Prologue") &&
            TP_ClickBelow(TP_T("Prolog-Bildschirm-Titel-#"), MP_PR_TITLE_LABEL, MP_PR_TITLE))
            te.stage++;
        break;
    case 11: TE_Type(TP_T("Prolog-Titel-#")), te.stage++; break;
    case 12:
        if (!TE_Find(TP_T("Prolog-Titel-#"))) break;
        T_ASSERT(ed.doc.count == 0 && !strcmp(TP_Entry(wts, 2), "Open Work Work")); /* nothing before OK */
        if (TE_Click(TP_T("OK-#"))) te.stage++;
        break;
    case 13: {
        if (ed.dialog != DLG_NONE) break;
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(ed.doc.count == 1 && cmd && cmd->kind == CMD_PROPS);
        T_STREQ(w->author, "TRIGSTR_002");
        T_STREQ(TP_Entry(wts, 2), TP_T("Neu-#"));
        T_STREQ(w->prolTitle, "TRIGSTR_013");
        T_STREQ(TP_Entry(wts, 13), TP_T("Prolog-Titel-#"));
        /* a hidden minimap ends the melee map: the edit takes the melee flag with it (ed_melee.c), Undo gives it back */
        T_ASSERT(w->flags == ((0x8C04 & ~melee_map) | hide_minimap_in_preview_screens) && w->background == ~0u);
        T_ASSERT(cmd->melee);
        T_ASSERT(!tp_ed || !strcmp(w->loadModel, ""));
        if (TE_Click(TP_T("Bearbeiten-#"))) te.stage++;
        break;
    }
    case 14: if (TE_Click(TP_T("Rückgängig-#: Karten-Eigenschaften-#"))) te.stage++; break;
    case 15:
        if (ed.doc.done) break;
        T_ASSERT(!strcmp(TP_Entry(wts, 2), "Open Work Work") && !TP_Entry(wts, 13) && !strcmp(w->prolTitle, ""));
        T_ASSERT(w->flags == 0x8C04 && w->background == (tp_ed ? 3u : 2u));
        TE_RemoveSaved(tp_editions[tp_ed].saved);
        T_ASSERT(Ed_SaveAs(tp_editions[tp_ed].saved));
        T_ASSERT(TE_SameAs(tp_editions[tp_ed].saved, tp_editions[tp_ed].map));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 16: {
        if (!ed.doc.done) break;
        T_ASSERT(!strcmp(TP_Entry(wts, 2), TP_T("Neu-#")) && w->flags & hide_minimap_in_preview_screens);
        TE_RemoveSaved(tp_editions[tp_ed].saved);
        T_ASSERT(Ed_SaveAs(tp_editions[tp_ed].saved));
        uint32_t size = 0;
        uint8_t *saved = TE_ReadSaved(tp_editions[tp_ed].saved, &size);
        w3MapDoc_t doc;
        char err[160] = "";
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3MapFile_t const *i = W3Map_Find(&doc, "war3map.w3i"), *s = W3Map_Find(&doc, "war3map.wts");
            T_ASSERT(i && i->data && s && s->data);
            if (i && i->data) T_EQ(((w3iFile_t const *)i->data)->flags, w->flags);
            if (s && s->data) T_STREQ(TP_Entry(s->data, 13), TP_T("Prolog-Titel-#"));
            W3Map_Free(&doc);
        }
        free(saved);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
    }
}

TEST(editor, map_properties_edit_the_map_as_one_edit) {
    FOR_LOOP(e, 2) {
        TE_Begin(TP_StepEdit);
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        tp_ed = e;
        TE_Run(tp_editions[e].map);
        T_EQ(te.stage, 17u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* Cancel drops what the dialog changed; OK with nothing changed (the map has its properties-opened flag already) is no
 * edit. */
static void TP_StepCancel(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TP_T("Szenario-#"))) te.stage++; break;
    case 1: if (TE_Click(TP_T("Karten-Optionen-# ..."))) te.stage++; break;
    case 2: if (TE_Click(TP_T("Minikarte in Preview-Bildschirmen verbergen-#"))) te.stage++; break;
    case 3: if (TE_Click(TP_T("Abbrechen-#"))) te.stage++; break;
    case 4:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 0 && ed.doc.w3i->flags == 0x8C04 && !Ed_Dirty());
        if (TE_Click(TP_T("Szenario-#"))) te.stage++;
        break;
    case 5: if (TE_Click(TP_T("Karten-Prolog-Bildschirm-# ..."))) te.stage++; break;
    case 6: if (TE_Find(TP_T("Prolog-Bildschirm-Grafik-#")) && TE_Click(TP_T("OK-#"))) te.stage++; break;
    case 7:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 0 && !Ed_Dirty());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, map_properties_cancel_and_unchanged_ok_make_no_edit) {
    FOR_LOOP(e, 2) {
        TE_Begin(TP_StepCancel);
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        tp_ed = e;
        TE_Run(tp_editions[e].map);
        T_EQ(te.stage, 8u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* Map Size and Camera Bounds on a 32 by 32 map with margins of 4: playable 24 by 24 (Medium: [MapSizes] up to 600).
 * The arrows do nothing until Modify Camera Bounds is checked; then the left one out twice (26 by 24, Legendary) and
 * the top one in once (26 by 23). OK: the margins, the playable area and the camera bounds as World Editor writes
 * them (W3_CameraFits); Undo puts them back. */
static void TP_StepSize(void) {
    w3iFile_t const *w = ed.doc.w3i;
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TP_T("Szenario-#"))) te.stage++; break;
    case 1: if (TE_Click(TP_T("Kartengröße und Kameragrenzen-# ..."))) te.stage++; break;
    case 2:
        if (!TE_Find(TP_T("Spielbar-#"))) break;
        T_ASSERT(TE_Find("24 x 24") && TE_Find("32 x 32") && TE_Find(TP_T("Mittel-#")) && TE_Find("4"));
        /* Modify Map Bounds is offered since the map can be resized: test_editor_resize.c */
        T_ASSERT(te.num_tris >= TP_ARROWS && !TE_Grey(TP_T("Kartengrenzen modifizieren-#")));
        TP_Arrow(0), te.stage++;
        break;
    case 3: if (TE_Find("24 x 24") && TE_Click(TP_T("Kameragrenzen modifizieren-#"))) te.stage++; break;
    case 4: TP_Arrow(0), te.stage++; break;
    case 5: if (TE_Find("25 x 24") && TE_Find(TP_T("Mittel-#"))) TP_Arrow(0), te.stage++; break;
    case 6: if (TE_Find("26 x 24") && TE_Find(TP_T("Legendär-#"))) TP_Arrow(7), te.stage++; break;
    case 7: if (TE_Find("26 x 23") && TE_Click(TP_T("OK-#"))) te.stage++; break;
    case 8:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(w->margins[0] == 2 && w->margins[1] == 4 && w->margins[2] == 4 && w->margins[3] == 5);
        T_ASSERT(w->width == 26 && w->height == 23 && W3_CameraFits(w, ed.doc.w3e));
        T_ASSERT(w->camera[0] == -2048 + 2 * 128 + W3_CAMERA_SIDE && w->camera[3] == 1152);
        T_EQ(ed.doc.count, 1u);
        Ed_Undo();
        T_ASSERT(w->margins[0] == 4 && w->margins[3] == 4 && w->width == 24 && w->height == 24);
        T_ASSERT(w->camera[0] == -1536 && w->camera[3] == 1536);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, map_properties_arrows_move_the_camera_bounds) {
    FOR_LOOP(e, 2) {
        TE_Begin(TP_StepSize);
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        tp_ed = e;
        TE_Run(TP_LAUNCH);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* w3_props.c on its own: the camera bounds follow the margins on a terrain's size and corner; a text field takes
 * text in its war3map.wts entry, a new entry past the highest for an empty field (in the file's line ends), and in
 * war3map.w3i itself on a map without war3map.wts. */
TEST(editor, map_properties_texts_and_bounds_follow_world_editor) {
    w3eFile_t e = { .width = 65, .height = 33, .center = { -4096, -2048 } };
    w3iFile_t w = { .margins = { 6, 6, 4, 8 } };
    W3_CameraBounds(&w, &e);
    T_ASSERT(w.width == 52 && w.height == 20 && W3_CameraFits(&w, &e));
    T_ASSERT(w.camera[0] == -4096 + 6 * 128 + 512 && w.camera[1] == -2048 + 4 * 128 + 256);
    T_ASSERT(w.camera[2] == -4096 + 58 * 128 - 512 && w.camera[3] == -2048 + 24 * 128 - 256);
    T_ASSERT(w.camera[4] == w.camera[0] && w.camera[5] == w.camera[3] && w.camera[6] == w.camera[2]);
    w.camera[7] += 1;
    T_ASSERT(!W3_CameraFits(&w, &e));

    static uint8_t const text[] = "STRING 2\r\n{\r\nAuthor\r\n}\r\n\r\nSTRING 7\r\n{\r\nName\r\n}\r\n";
    char err[160] = "";
    wtsFile_t *wts = W3_DecodeFile(W3F_WTS, text, sizeof(text) - 1, NULL, err, sizeof(err));
    T_NOT_NULL(wts);
    if (!wts) return;
    char *author = strdup("TRIGSTR_002"), *title = strdup(""), *name = strdup("Literal");
    T_ASSERT(W3_SetText(&author, wts, "Neu") && !strcmp(author, "TRIGSTR_002"));
    T_STREQ(W3_TextOf(wts, author), "Neu");
    T_ASSERT(W3_SetText(&title, wts, "Titel") && !strcmp(title, "TRIGSTR_008") && W3_TrigStr(wts, title) == 2);
    T_EQ(W3_TrigStr(wts, "TRIGSTR_009"), -1);
    T_ASSERT(W3_SetText(&name, NULL, "Andere") && !strcmp(name, "Andere"));
    uint8_t *out = NULL;
    uint32_t size = 0;
    T_ASSERT(W3_EncodeFile(W3F_WTS, wts, &out, &size, err, sizeof(err)));
    static char const want[] = "STRING 2\r\n{\r\nNeu\r\n}\r\n\r\n"
                               "STRING 7\r\n{\r\nName\r\n}\r\n\r\n"
                               "STRING 8\r\n{\r\nTitel\r\n}\r\n";
    T_ASSERT(out && size == sizeof(want) - 1 && !memcmp(out, want, size));
    free(out), free(author), free(title), free(name);
    W3_FreeFile(W3F_WTS, wts);
}
