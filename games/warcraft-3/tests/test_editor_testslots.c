/*
 * test_editor_testslots.c - a Test Map slot's Team, Color, Handicap and AI Difficulty (ed_testmap.c,
 * docs/editor/test-map-options.md): they come up as a lobby seats the map's slots, step as Control and Race do, and
 * once one changed every slot goes to the game as a long word. A map whose forces fix the teams greys Team, and AI
 * Difficulty is a computer's only. Through the real windows, World Editor's strings from the fixture data.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_testmap.h"
#include "games/warcraft-3/editor/ed_testmap.h"

/* Plain: two User slots, no forces, so the lobby's teams are the players' own (each slot its own team). */
static void TS_StepPlain(void) {
    cstring_t const *args;
    uint32_t count;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_TestMapOpen(), te.stage++;
        break;
    case 1:
        if (!TE_Find("Team-R")) break;
        T_ASSERT(TE_Find("Farbe-R") && TE_Find("Handicap-R") && TE_Find("KI-Schwierigkeit-R"));
        T_ASSERT(TE_Find("Team 1-R") && TE_Find("Team 2-R")); /* player 1 the user, player 2 its computer */
        T_ASSERT(TE_Find("Rot-R") && TE_Find("Blau-R") && TE_Find("100%"));
        T_ASSERT(!TE_Grey("Normal (KI)-R")); /* the computer's */
        T_ASSERT(TE_Click("Team 1-R"));
        te.stage++;
        break;
    case 2:
        T_ASSERT(!TE_Find("Team 1-R")); /* both on Team 2 */
        T_ASSERT(TE_Click("Blau-R"));
        te.stage++;
        break;
    case 3:
        T_ASSERT(TE_Find("Graublau-R") != NULL);
        T_ASSERT(TE_Click("100%")); /* the computer's, the last drawn: on from 100% is the lowest */
        te.stage++;
        break;
    case 4:
        T_ASSERT(TE_Find("50%") != NULL);
        T_ASSERT(TE_Click("Normal (KI)-R"));
        te.stage++;
        break;
    case 5: /* a level of our own comes before Insane, with World Editor's word for a hard game (#2139) */
        T_ASSERT(TE_Find("Schwer-R") != NULL);
        T_ASSERT(Ed_TestPlayArgs("Maps\\Test\\P.w3m", &args, &count));
        T_EQ(count, 14u); /* the program's three, +map and the map, the players', the difficulty's and the log's */
        T_STREQ(args[6], W3_TEST_PLAYERS);
        T_STREQ(args[7], "u0:1:0:100:1,c0:1:2:50:3");
        T_ASSERT(TE_Click("Schwer-R"));
        te.stage++;
        break;
    case 6:
        T_ASSERT(TE_Find("Wahnsinnig-R") != NULL);
        T_ASSERT(Ed_TestPlayArgs("Maps\\Test\\P.w3m", &args, &count));
        T_STREQ(args[7], "u0:1:0:100:1,c0:1:2:50:2");
        T_ASSERT(TE_Click("Wahnsinnig-R"));
        te.stage++;
        break;
    case 7: /* and the other one after it, which World Editor has no word for */
        T_ASSERT(TE_Find("Master") != NULL);
        T_ASSERT(Ed_TestPlayArgs("Maps\\Test\\P.w3m", &args, &count));
        T_STREQ(args[7], "u0:1:0:100:1,c0:1:2:50:4");
        TE_Key(SDLK_ESCAPE, 0), TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor_testslots, team_color_handicap_and_difficulty_become_long_words) {
    TE_Begin(TS_StepPlain);
    TE_Run("Maps\\SlotList-plain.w3m");
    T_EQ(te.stage, 8u);
}

/* Forces: two forces fix the teams, so Team shows each slot's force greyed; the empty computers' AI Difficulty is
 * greyed too. */
static void TS_StepForces(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_TestMapOpen(), te.stage++;
        break;
    case 1:
        if (!TE_Find("Team-R")) break;
        T_ASSERT(TE_Grey("Team 1-R") && TE_Grey("Team 2-R"));
        T_ASSERT(TE_Grey("Normal (KI)-R")); /* player 4's, left out */
        TE_Key(SDLK_ESCAPE, 0), TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor_testslots, forces_fix_the_team) {
    TE_Begin(TS_StepForces);
    TE_Run("Maps\\SlotList-forces.w3m");
    T_EQ(te.stage, 2u);
}
