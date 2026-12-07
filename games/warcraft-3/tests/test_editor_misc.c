/*
 * test_editor_misc.c - the Advanced menu's Gameplay Constants and Game Interface (games/warcraft-3/editor/ed_misc.c,
 * games/warcraft-3/common/w3_misc.c, docs/editor/gameplay-constants.md) with test_editor.h's hand, on the pathing maps
 * (a war3map.wts, no war3mapMisc.txt or war3mapSkin.txt). The fixture data (resources-src/EditorData) differs per
 * edition and from retail:
 *   - Units\MiscMetaData.slk: FoodCeiling (1 to 333, TFT 444), DecayTime (0 to 500), MaxHeroLevel, BuildingAngle,
 *     CanDeactivateAvatar (a flag), UpkeepUsage (a list), [TWN1] Name (a text of war3map.wts) and The Frozen Throne's
 *     HeroExpRange; Units\MiscGame.txt's DecayTime 77 (TFT 88) and CanDeactivateAvatar 1 (TFT 0);
 *   - UI\SkinMetaData.slk: [CustomSkin] GoldIcon from UI\war3skins.txt's [Default], [FrameDef] GOLD from
 *     UI\FrameDef\GlobalStrings.fdf, [Errors] Nogold from Units\CommandStrings.txt, and The Frozen Throne's
 *     CommandMove; the two texts named as retail's are, by FrameDefDefault and ErrorStringDefault;
 *   - [MiscDataDialog] 470 by 330 (TFT 490 by 350), retail's 400 by 300, and every string tagged with its edition.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_misc.h"

#define TM_TEXTS 8 // edition texts TM_T keeps at once: a step names at most this many
#define TM_ORIG "[Misc]\r\nGoldMineMaxGold=12500\r\n" /* the pathing maps' war3mapMisc.txt, a key no fixture field names */

/* The edition a test runs in: its fs_expansion, the letter its strings end in, its map and where the test saves, the
 * standard decay time and whether Avatar can be turned off, as the list shows them, and the dialog's width. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved, edited;
    cstring_t decay, level, avatar, toggled;
    float width;
} const tm_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Doc\\Misc.w3m", "Maps\\Doc\\MiscEdited.w3m", "77", "12", "Wahr-R", "Falsch-R", 470 },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\Misc.w3x", "Maps\\Doc\\MiscEdited.w3x", "88", "14", "Falsch-X", "Wahr-X", 490 },
};

static uint32_t tm_ed; /* the edition of the running test */

static cstring_t TM_T(cstring_t text) {
    static char out[TM_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tm_editions[tm_ed].tag, out[next++ % TM_TEXTS], ED_MAX_STRING);
}

/* The text drawn after a field's name: its value. NULL when the name is not drawn. */
static teText_t const *TM_Value(cstring_t label) {
    teText_t const *t = TE_Find(label);
    return t && t + 1 < te.texts + te.num_texts ? t + 1 : NULL;
}

static bool TM_Is(cstring_t label, cstring_t value) {
    teText_t const *v = TM_Value(label);
    return v && !strcmp(v->text, value);
}

/* The dialog's copy of the map's file: a key's value, "" without the key. */
static cstring_t TM_Key(blobFile_t const *file, cstring_t section, cstring_t key) {
    static char out[W3M_MAX_VALUE];
    if (!file || !W3_TxtGet(file, section, key, out, sizeof(out))) out[0] = '\0';
    return out;
}

static blobFile_t const *TM_File(w3MapDoc_t *doc, cstring_t name) {
    w3MapFile_t const *f = W3Map_Find(doc, name);
    return f ? f->data : NULL;
}

static wtsFile_t const *TM_Wts(w3MapDoc_t *doc) {
    w3MapFile_t const *f = W3Map_Find(doc, "war3map.wts");
    return f ? f->data : NULL;
}

static void TM_StepMiscDoc(void);

/* By mouse and keyboard in each edition: Advanced > Gameplay Constants opens the dialog [MiscDataDialog] sizes, every
 * field of the metadata by World Editor's name with the game's standard value (a comment after it left out), "use
 * custom gameplay constants" ticked as the map has the file. Edit Value sets a number within the field's limits (501
 * is refused, the dialog stays), a double click edits a flag as a check box, a text goes into war3map.wts; raw data
 * shows section and key; Reset Value takes a key out. From OK on, TM_StepMiscDoc. */
static void TM_StepMisc(void) {
    if (te.stage >= 23) return TM_StepMiscDoc();
    cstring_t const decay = TM_T("Verwesungszeit (Sek.)-#"), avatar = TM_T("Avatar abschaltbar-#");
    cstring_t const town = TM_T("Abhängigkeit - Rathaus 1 - Name-#"), edit = TM_T("Wert bearbeiten-#");
    teText_t const *t;
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TM_T("Erweitert-#"))) te.stage++; break;
    case 1: if (TE_Click(TM_T("Gameplay-Konstanten-# ..."))) te.stage++; break;
    case 2:
        if (ed.dialog != DLG_MISC || !TE_Find(decay)) break;
        T_ASSERT(TM_File(&ed.doc.map, "war3mapMisc.txt") && edmi.custom); /* the map's own file: custom constants */
        T_ASSERT(TE_Find(TM_T("Gameplay-Konstanten-#")) && TE_Find(TM_T("Name-#")) && TE_Find(TM_T("Wert-#")));
        T_EQ(edmi.lay.dlg[0], (int32_t)tm_editions[tm_ed].width);
        T_ASSERT(TM_Is(decay, tm_editions[tm_ed].decay) && TM_Is(avatar, tm_editions[tm_ed].avatar));
        T_ASSERT(TM_Is(TM_T("Helden - Maximale Stufe-#"), tm_editions[tm_ed].level));
        T_ASSERT(TM_Is(TM_T("Gebäude - Winkel-#"), tm_ed ? "180" : "270"));
        T_ASSERT(!TE_Find("Helden - EP-Reichweite-X") == !tm_ed); /* The Frozen Throne's field alone */
        T_EQ(ARRAY_COUNT(edmi.data[W3M_MISC].fields), tm_ed ? 8u : 7u);
        T_ASSERT(!TE_Grey(decay) && TE_Grey(edit) && !TE_Drawn("WESTRING_")); /* no field chosen: nothing to edit */
        te.stage++;
        break;
    case 3: if (TE_Click(decay)) te.stage++; break;
    case 4: if (edmi.sel >= 0 && !TE_Grey(edit) && TE_Click(edit)) te.stage++; break;
    case 5:
        if (!edmi.editing || !TE_Find(TM_T("Gameplay-Konstante bearbeiten-# - Verwesungszeit (Sek.)-#"))) break;
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 6: TE_Type("501"), te.stage++; break;
    case 7: TE_Key(SDLK_RETURN, 0), te.stage++, te.wait = 2; break;
    case 8:
        T_ASSERT(edmi.editing && !*TM_Key(edmi.work, "Misc", "DecayTime")); /* over the field's 500: refused */
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 9: TE_Type("123.5"), te.stage++; break;
    case 10: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 11:
        if (edmi.editing || !(t = TM_Value(decay))) break;
        T_STREQ(t->text, "123.5");
        T_ASSERT(t->color.r == 192 && t->color.g == 0 && t->color.b == 192); /* a value of the map's own */
        T_STREQ(TM_Key(edmi.work, "Misc", "DecayTime"), "123.5");
        t = TE_Find(avatar);
        TE_Press(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2, SDL_BUTTON_LEFT, 2), te.release = true, te.stage++;
        break;
    case 12: /* the flag's check box, named as the field */
        if (TE_Find(TM_T("Gameplay-Konstante bearbeiten-# - Avatar abschaltbar-#")) && TE_Click(avatar)) te.stage++;
        break;
    case 13: if (TE_Click(TM_T("OK-#"))) te.stage++; break;
    case 14:
        if (edmi.editing || !TM_Is(avatar, tm_editions[tm_ed].toggled)) break;
        T_STREQ(TM_Key(edmi.work, "Misc", "CanDeactivateAvatar"), tm_ed ? "1" : "0");
        if (TE_Click(town)) te.stage++;
        break;
    case 15: if (TE_Click(edit)) te.stage++; break;
    case 16:
        if (!edmi.editing || !TE_Find(TM_T("Gameplay-Konstante bearbeiten-# - Abhängigkeit - Rathaus 1 - Name-#"))) break;
        TE_Type(TM_T("Burg-#")), te.stage++;
        break;
    case 17: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 18:
        if (edmi.editing || !TM_Is(town, TM_T("Burg-#"))) break;
        T_ASSERT(!strncmp(TM_Key(edmi.work, "TWN1", "Name"), "TRIGSTR_", 8)); /* stringExt: the text is war3map.wts's */
        T_STREQ(W3_TextOf(edmi.wts, TM_Key(edmi.work, "TWN1", "Name")), TM_T("Burg-#"));
        if (TE_Click(TM_T("Werte als Rohdaten anzeigen-#"))) te.stage++;
        break;
    case 19:
        if (!TE_Find("Misc - DecayTime")) break;
        T_ASSERT(TM_Is("Misc - DecayTime", "123.5") && TM_Is("Misc - CanDeactivateAvatar", tm_ed ? "1" : "0"));
        T_ASSERT((t = TM_Value("TWN1 - Name")) && !strncmp(t->text, "TRIGSTR_", 8));
        if (TE_Click(TM_T("Werte als Rohdaten anzeigen-#"))) te.stage++;
        break;
    case 20: if (TE_Find(decay) && TE_Click(avatar)) te.stage++; break;
    case 21: if (TE_Click(TM_T("Wert zurücksetzen-#"))) te.stage++; break;
    case 22:
        if (!TM_Is(avatar, tm_editions[tm_ed].avatar)) break;
        T_STREQ(TM_Key(edmi.work, "Misc", "CanDeactivateAvatar"), "");
        T_ASSERT(TE_Grey(TM_T("Wert zurücksetzen-#")) && ed.doc.count == 0); /* a standard value has nothing to reset */
        if (TE_Click(TM_T("OK-#"))) te.stage++;
        break;
    }
}

/* After the dialog's OK: one edit named Gameplay Constants, the map's war3mapMisc.txt with the new keys after the
 * ones it had and war3map.wts with the text. Undo puts the file back as read and a save is the map as read; redone
 * and saved, the map reads back with the values. "Use custom" unticked greys the list, shows the standard values
 * and OK takes the file out of the map. */
static void TM_StepMiscDoc(void) {
    cstring_t const decay = TM_T("Verwesungszeit (Sek.)-#"), town = TM_T("Abhängigkeit - Rathaus 1 - Name-#");
    switch (te.stage) {
    case 23: {
        if (ed.dialog != DLG_NONE) break;
        edCmd_t const *cmd = Ed_UndoCmd();
        blobFile_t const *file = TM_File(&ed.doc.map, "war3mapMisc.txt");
        char want[128];
        T_ASSERT(ed.doc.count == 1 && cmd && cmd->kind == CMD_MISC && Ed_Dirty() && file);
        snprintf(want, sizeof(want), TM_ORIG "DecayTime=123.5\r\n[TWN1]\r\nName=%s\r\n\r\n", TM_Key(file, "TWN1", "Name"));
        T_ASSERT(file && ARRAY_COUNT(file->bytes) == strlen(want) && !memcmp(file->bytes, want, strlen(want)));
        T_STREQ(W3_TextOf(TM_Wts(&ed.doc.map), TM_Key(file, "TWN1", "Name")), TM_T("Burg-#"));
        if (TE_Click(TM_T("Bearbeiten-#"))) te.stage++;
        break;
    }
    case 24: if (TE_Click(TM_T("Rückgängig-#: Gameplay-Konstanten-#"))) te.stage++; break;
    case 25: {
        if (ed.doc.done) break;
        blobFile_t const *file = TM_File(&ed.doc.map, "war3mapMisc.txt");
        T_ASSERT(file && ARRAY_COUNT(file->bytes) == strlen(TM_ORIG) && !memcmp(file->bytes, TM_ORIG, strlen(TM_ORIG)));
        TE_RemoveSaved(tm_editions[tm_ed].saved);
        T_ASSERT(Ed_SaveAs(tm_editions[tm_ed].saved));
        T_ASSERT(TE_SameAs(tm_editions[tm_ed].saved, tm_editions[tm_ed].map));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    }
    case 26: {
        if (!ed.doc.done) break;
        uint32_t size = 0;
        w3MapDoc_t doc;
        char err[160] = "";
        TE_RemoveSaved(tm_editions[tm_ed].edited);
        T_ASSERT(Ed_SaveAs(tm_editions[tm_ed].edited));
        uint8_t *saved = TE_ReadSaved(tm_editions[tm_ed].edited, &size);
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            blobFile_t const *got = TM_File(&doc, "war3mapMisc.txt");
            T_ASSERT(got);
            T_STREQ(TM_Key(got, "Misc", "DecayTime"), "123.5");
            T_STREQ(W3_TextOf(TM_Wts(&doc), TM_Key(got, "TWN1", "Name")), TM_T("Burg-#"));
            W3Map_Free(&doc);
        }
        free(saved);
        if (TE_Click(TM_T("Erweitert-#"))) te.stage++;
        break;
    }
    case 27: if (TE_Click(TM_T("Gameplay-Konstanten-# ..."))) te.stage++; break;
    case 28:
        if (ed.dialog != DLG_MISC || !TE_Find(decay)) break;
        T_ASSERT(edmi.custom && TM_Is(decay, "123.5") && TM_Is(town, TM_T("Burg-#")));
        if (TE_Click(TM_T("Eigene Gameplay-Konstanten verwenden-#"))) te.stage++;
        break;
    case 29:
        if (edmi.custom) break;
        T_ASSERT(TM_Is(decay, tm_editions[tm_ed].decay) && TE_Grey(decay)); /* the standard values, not to be edited */
        if (TE_Click(TM_T("OK-#"))) te.stage++;
        break;
    case 30:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 2 && !TM_File(&ed.doc.map, "war3mapMisc.txt")); /* no custom constants, no file */
        Ed_Undo(); /* as saved, the editor closes without asking */
        T_ASSERT(TM_File(&ed.doc.map, "war3mapMisc.txt"));
        T_ASSERT(!Ed_Dirty());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, gameplay_constants_edit_war3mapmisc_as_world_editor_does) {
    FOR_LOOP(e, 2) {
        TE_Begin(TM_StepMisc);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        tm_ed = e;
        TE_Run(tm_editions[e].map);
        T_EQ(te.stage, 31u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* Advanced > Game Interface is the same dialog on war3mapSkin.txt with UI\SkinMetaData.slk's fields: an icon's
 * standard path from UI\war3skins.txt, a text's from the game's string list and its error texts. A text set is one
 * edit named Game Interface, the file's [FrameDef] key a reference into war3map.wts; undone, the map has no file. */
static void TM_StepSkin(void) {
    cstring_t const gold = TM_T("Text - Allgemein-# - 'Gold-#'"); /* a text's name: the format with its standard text */
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TM_T("Erweitert-#"))) te.stage++; break;
    case 1: if (TE_Click(TM_T("Spiel-Interface-# ..."))) te.stage++; break;
    case 2:
        if (ed.dialog != DLG_MISC || !TE_Find(gold)) break;
        T_ASSERT(edmi.kind == W3M_SKIN && TE_Find(TM_T("Spiel-Interface-#")) && !TE_Drawn("WESTRING_"));
        T_ASSERT(TM_Is(gold, TM_T("Gold-#")) && TM_Is(TM_T("Text - Nachricht-# - 'Nicht genug Gold-#.'"), TM_T("Nicht genug Gold-#.")));
        T_ASSERT(TM_Is(TM_T("Symbol - Gold-#"), TM_T("UI\\Feedback\\Resources\\TestGold-#.blp")));
        T_ASSERT(!TE_Find("Symbol - Bewegen-X") == !tm_ed);
        if (TE_Click(TM_T("Eigenes Spiel-Interface verwenden-#"))) te.stage++;
        break;
    case 3: if (edmi.custom && TE_Click(gold)) te.stage++; break;
    case 4: if (edmi.sel >= 0 && TE_Click(TM_T("Wert bearbeiten-#"))) te.stage++; break;
    case 5:
        if (!edmi.editing || !TE_Find(TM_T("Interface-Wert bearbeiten-# - Text - Allgemein-# - 'Gold-#'"))) break;
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 6: TE_Type(TM_T("Taler-#")), te.stage++; break;
    case 7: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 8: if (!edmi.editing && TM_Is(gold, TM_T("Taler-#")) && TE_Click(TM_T("OK-#"))) te.stage++; break;
    case 9: {
        if (ed.dialog != DLG_NONE) break;
        blobFile_t const *file = TM_File(&ed.doc.map, "war3mapSkin.txt");
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(file && ed.doc.count == 1 && cmd && cmd->kind == CMD_MISC);
        T_ASSERT(file && ARRAY_COUNT(file->bytes) > 11 && !memcmp(file->bytes, "[FrameDef]\r\nGOLD=TRIGSTR_", 25));
        T_STREQ(W3_TextOf(TM_Wts(&ed.doc.map), TM_Key(file, "FrameDef", "GOLD")), TM_T("Taler-#"));
        if (TE_Click(TM_T("Bearbeiten-#"))) te.stage++;
        break;
    }
    case 10: if (TE_Click(TM_T("Rückgängig-#: Spiel-Interface-#"))) te.stage++; break;
    case 11:
        if (ed.doc.done) break;
        T_ASSERT(!TM_File(&ed.doc.map, "war3mapSkin.txt") && !Ed_Dirty());
        TE_RemoveSaved(tm_editions[tm_ed].saved);
        T_ASSERT(Ed_SaveAs(tm_editions[tm_ed].saved));
        T_ASSERT(TE_SameAs(tm_editions[tm_ed].saved, tm_editions[tm_ed].map));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, game_interface_edits_war3mapskin_and_its_texts) {
    FOR_LOOP(e, 2) {
        TE_Begin(TM_StepSkin);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        tm_ed = e;
        TE_Run(tm_editions[e].map);
        T_EQ(te.stage, 12u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The text edits a hand-written file survives: a key's value replaced in place, a new key at its section's end, a new
 * section after the text in the text's newline style, a byte order mark and a last line without its newline kept;
 * a key taken out takes its emptied section with it. */
TEST(editor, map_text_files_change_a_key_and_keep_every_other_byte) {
    static cstring_t const bom = "\xEF\xBB\xBF[FrameDef]\n// kept\nGOLD=Taler\nURL=http://x//y\n[Other]\nA=1";
    blobFile_t f = { .bytes = malloc(strlen(bom)) };
    char out[W3M_MAX_VALUE];
    w3TxtPair_t it = { 0 };
    uint32_t pairs = 0;
    memcpy(f.bytes, bom, strlen(bom)), ARRAY_COUNT(f.bytes) = (uint32_t)strlen(bom);
    while (W3_TxtNext(&f, &it)) pairs++;
    T_EQ(pairs, 3u);
    T_ASSERT(W3_TxtGet(&f, "FrameDef", "url", out, sizeof(out))); /* keys without case, as the game reads them */
    T_STREQ(out, "http://x//y");
    T_ASSERT(!W3_TxtGet(&f, "FrameDef", "kept", out, sizeof(out)) && !W3_TxtGet(&f, "Other", "GOLD", out, sizeof(out)));
    T_ASSERT(W3_TxtSet(&f, "FrameDef", "GOLD", "Mark") && W3_TxtSet(&f, "FrameDef", "LUMBER", "Holz"));
    T_ASSERT(W3_TxtSet(&f, "Other", "B", "2") && W3_TxtSet(&f, "New", "C", "3"));
    cstring_t const want = "\xEF\xBB\xBF[FrameDef]\n// kept\nGOLD=Mark\nURL=http://x//y\nLUMBER=Holz\n[Other]\nA=1\nB=2\n[New]\nC=3\n\n";
    T_ASSERT(ARRAY_COUNT(f.bytes) == strlen(want) && !memcmp(f.bytes, want, strlen(want)));
    T_ASSERT(W3_TxtUnset(&f, "New", "C") && W3_TxtUnset(&f, "FrameDef", "LUMBER") && !W3_TxtUnset(&f, "Other", "C"));
    cstring_t const left = "\xEF\xBB\xBF[FrameDef]\n// kept\nGOLD=Mark\nURL=http://x//y\n[Other]\nA=1\nB=2\n";
    T_ASSERT(ARRAY_COUNT(f.bytes) == strlen(left) && !memcmp(f.bytes, left, strlen(left)));
    free(f.bytes);
}
