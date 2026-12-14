/*
 * test_editor_testmap.c - Test Map's options and the Play tab (ed_testmap.c, ed_playlog.c,
 * docs/editor/test-map-options.md): the pop-over seats the slots as the game would without it, a click makes
 * another slot the user and the old one a computer, and the options become the game's +set arguments; the test game's
 * output lands in the Play tab line by line, a JASS error marked and linked to the trigger it names, a DisplayText
 * line shown as its text. Through the real windows, World Editor's strings from the fixture data.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_testmap.h"
#include "games/warcraft-3/editor/ed_testmap.h"
#include "games/warcraft-3/editor/ed_trigger.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TM_FORCES "Maps\\SlotList-forces.w3m" // two User slots, then two Computer slots, no fixed player settings

static int32_t tm_trig;
static uint32_t tm_next;

/* The test game's output as it comes, in pieces that split a line; then it ends. */
static cstring_t const tm_chunks[] = {
    "loading map Maps\\Test\\Launch-generated.w3m\n",
    "JASS runtime error: invalid native argument: expected unit (KillUnit in Trig_Spawn_Wave_Actions)\r\n",
    W3_TEST_TEXT "Wave 1 (in Trig_Spawn_Wave_Actions)\nhalf a ",
    "line\n",
};

/* The arguments from +map on once player 2 is the user, player 4 Human, Slow and both options are chosen. */
static cstring_t const tm_args[] = {
    "+map", "Maps\\Test\\F.w3m",
    "+set", W3_TEST_PLAYERS, "c0,u0,n0,n1",
    "+set", W3_TEST_SPEED, "0",
    "+set", W3_TEST_REVEAL, "1",
    "+set", W3_TEST_NOVICDEF, "1",
    "+set", W3_TEST_DIFFICULTY, "1", /* Preferences > Test Map's, always (ed_prefs.c) */
    "+set", W3_TEST_LOG, "1",
};

static int TM_GameLog(char *buf, uint32_t size) {
    if (tm_next == sizeof(tm_chunks) / sizeof(*tm_chunks)) return -1;
    size_t const n = MIN(strlen(tm_chunks[tm_next]), size);
    memcpy(buf, tm_chunks[tm_next++], n);
    return (int)n;
}

static bool TM_Colored(cstring_t text, struct nk_color c) {
    teText_t const *t = TE_Find(text);
    return t && t->color.r == c.r && t->color.g == c.g && t->color.b == c.b;
}

/* The pop-over on the forces map: player 1 the user and player 2 its Random opponent, as the game seats a test; a
 * click on player 2's Control makes it the user and player 1 a computer, a click on the last Race steps it to Human;
 * Slow and the two options; Escape closes it. */
static void TM_StepOptions(void) {
    cstring_t const *args;
    uint32_t count;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_TestMapOpen(), te.stage++;
        break;
    case 1:
        if (!TE_Find("Spieler:-R")) break;
        T_ASSERT(TE_Find("Spieler 1-R") && TE_Find("Spieler 4-R"));
        T_ASSERT(TE_Grey("Benutzer-R"));                  /* the user's own Control does not step */
        T_ASSERT(TE_Find("Computer-R") && TE_Find("Keine-R"));
        T_ASSERT(Ed_TestPlayArgs("Maps\\Test\\F.w3m", &args, &count));
        T_EQ(count, 11u);                                  /* untouched: the difficulty's and the log's switches */
        T_STREQ(args[6], W3_TEST_DIFFICULTY);
        T_STREQ(args[9], W3_TEST_LOG);
        T_ASSERT(TE_Click("Computer-R"));
        te.stage++;
        break;
    case 2:
        T_ASSERT(TE_Grey("Benutzer-R") && TE_Find("Computer-R")); /* player 2 the user now, player 1 a computer */
        T_ASSERT(TE_Click("Zufall-R")); /* the last row's Race */
        te.stage++;
        break;
    case 3:
        T_ASSERT(TE_Find("Mensch-R") != NULL);
        T_ASSERT(TE_Click("Langsam-R"));
        te.stage++;
        break;
    case 4:
        T_ASSERT(TE_Click("Nebel des Krieges deaktivieren-R"));
        te.stage++;
        break;
    case 5:
        T_ASSERT(TE_Click("Sieg-/Niederlagebedingungen deaktivieren-R"));
        te.stage++;
        break;
    case 6:
        T_ASSERT(Ed_TestPlayArgs("Maps\\Test\\F.w3m", &args, &count));
        T_EQ(count, 23u);
        FOR_LOOP(i, sizeof(tm_args) / sizeof(*tm_args)) T_STREQ(args[3 + i], tm_args[i]);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 7:
        T_ASSERT(!Ed_TestMapShown());
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor_testmap, options_seat_the_slots_and_become_the_games_arguments) {
    TE_Begin(TM_StepOptions);
    TE_Run(TM_FORCES);
    T_EQ(te.stage, 8u);
}

/* A trigger Spawn Wave; Test Map with the fake output: every line a row, the JASS error red and tagged JASS, the
 * DisplayText line as its text, the split line whole, the end said; a click on the JASS row opens the trigger. */
static void TM_StepPlay(void) {
    teText_t const *row;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_ASSERT(Ed_TrigEnsure());
        tm_trig = Ed_TrigAddNamed("Spawn Wave", 0, false);
        T_ASSERT(tm_trig >= 0);
        ed.ei.GameLog = TM_GameLog, tm_next = 0;
        Ed_WorkspaceDock()->bottom_h = 300.0f; /* room for every row of the run */
        TE_Key(SDLK_F9, KMOD_LCTRL), te.stage++;
        break;
    case 1:
        if (!TE_Drawn("--- the test game ended ---")) break;
        T_EQ(te.starts, 1u);
        T_ASSERT(TE_Drawn("loading map Maps\\Test\\Launch-generated.w3m"));
        T_ASSERT(TM_Colored("JASS", Edp_Theme()->danger));
        T_ASSERT(TE_Find("TEXT") != NULL);
        T_ASSERT(TE_Find("Wave 1 (in Trig_Spawn_Wave_Actions)") != NULL); /* the mark goes, the text stays */
        T_ASSERT(TE_Find("half a line") != NULL);
        row = TE_Find("JASS runtime error: invalid native argument: expected unit (KillUnit in Trig_Spawn_Wave_Actions)");
        T_ASSERT(row != NULL);
        T_ASSERT(!Ed_TrigShown());
        TE_Down(row->rect.x + 20.0f, row->rect.y + row->rect.h / 2), te.release = true, te.stage++;
        break;
    case 2:
        T_ASSERT(Ed_TrigShown());
        T_EQ(edt.sel, tm_trig);
        ed.quit = true, te.stage++; /* the added trigger is not saved: no save-changes question */
        break;
    }
}

TEST(editor_testmap, play_tab_shows_the_test_games_log) {
    TE_Begin(TM_StepPlay);
    TE_RemoveSaved("Maps\\Test\\Launch-generated.w3m");
    TE_Run("Maps\\Launch-generated.w3m");
    T_EQ(te.stage, 3u);
    TE_RemoveSaved("Maps\\Test\\Launch-generated.w3m");
}
