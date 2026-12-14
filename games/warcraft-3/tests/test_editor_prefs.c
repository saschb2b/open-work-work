/*
 * test_editor_prefs.c - World Editor's Preferences, its Test Map page (ed_prefs.c, docs/editor/preferences.md):
 * File > Preferences... opens it; Difficulty Level, Player Profile, Use Fixed Random Seed and Copied Map File apply as
 * they change, become the test game's switches and the test copy's name, and last as archived cvars; Reset puts them
 * back. Through the real windows, World Editor's strings from the fixture data.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_testmap.h"
#include "games/warcraft-3/editor/ed_prefs.h"

#define TP_FIELD 200.0f // pixels; right of a field's label, inside the field (ed_prefs.c's label column)

/* The value test-play gives switch name, or NULL when it gives none. */
static cstring_t TP_Switch(cstring_t name) {
    cstring_t const *args;
    uint32_t count;
    T_ASSERT(Ed_TestPlayArgs("Maps\\Test\\P.w3m", &args, &count));
    for (uint32_t i = 5; i + 2 < count; i++)
        if (!strcmp(args[i], "+set") && !strcmp(args[i + 1], name)) return args[i + 2];
    return NULL;
}

static void TP_ClickField(cstring_t label) {
    teText_t const *t = TE_Find(label);
    T_ASSERT(t != NULL);
    if (t) TE_Down(t->rect.x + TP_FIELD, t->rect.y + t->rect.h / 2), te.release = true;
}

static void TP_Step(void) {
    char name[64];
    switch (te.stage) {
    case 0:
        if (ed.doc.open && TE_Click("Datei-R")) te.stage++;
        break;
    case 1:
        if (TE_Click("Einstellungen...-R")) te.stage++;
        break;
    case 2:
        if (!TE_Find("Karte testen-R")) break;
        T_ASSERT(TE_Find("Schwierigkeitsgrad-R") && TE_Find("Spielerprofil-R") && TE_Find("Kopierte Kartendatei-R"));
        T_STREQ(TP_Switch(W3_TEST_DIFFICULTY), "1"); /* Normal */
        T_ASSERT(!TP_Switch(W3_TEST_FIXEDSEED) && !TP_Switch(W3_TEST_PROFILE));
        T_ASSERT(TE_Click("Schwer (Spiel)-R"));
        te.stage++;
        break;
    case 3:
        T_ASSERT(TE_Click("Feste Zufallszahl verwenden-R"));
        te.stage++;
        break;
    case 4:
        TP_ClickField("Spielerprofil-R"), te.stage++;
        break;
    case 5:
        TE_Type("Tester"), te.stage++;
        break;
    case 6:
        TP_ClickField("Kopierte Kartendatei-R"), te.stage++;
        break;
    case 7:
        TE_Type("Probe"), te.stage++;
        break;
    case 8:
        T_STREQ(TP_Switch(W3_TEST_DIFFICULTY), "2");
        T_STREQ(TP_Switch(W3_TEST_FIXEDSEED), "0");
        T_STREQ(TP_Switch(W3_TEST_PROFILE), "Tester");
        T_ASSERT(Ed_PrefsTestName("SlotList-plain.w3m", name, sizeof(name)));
        T_STREQ(name, "Probe.w3m");
        T_STREQ(ed.ei.CvarString("ed_test_difficulty", ""), "2"); /* archived: the next session starts with them */
        T_STREQ(ed.ei.CvarString("ed_test_profile", ""), "Tester");
        T_ASSERT(TE_Click("Testeinstellungen zurücksetzen-R"));
        te.stage++;
        break;
    case 9:
        T_STREQ(TP_Switch(W3_TEST_DIFFICULTY), "1");
        T_ASSERT(!TP_Switch(W3_TEST_FIXEDSEED) && !TP_Switch(W3_TEST_PROFILE));
        T_ASSERT(Ed_PrefsTestName("SlotList-plain.w3m", name, sizeof(name)));
        T_STREQ(name, "SlotList-plain.w3m"); /* empty: the map's own name */
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 10:
        T_ASSERT(ed.dialog == DLG_NONE);
        T_STREQ(ed.ei.CvarString("ed_test_profile", "x"), "");
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor_prefs, test_map_page_applies_lasts_and_resets) {
    TE_Begin(TP_Step);
    TE_Run("Maps\\SlotList-plain.w3m");
    T_EQ(te.stage, 11u);
}
