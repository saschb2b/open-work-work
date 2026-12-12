/*
 * test_editor_ai_spawn_neutral.c - ed_spawn's and ed_unit_prop's owner words hostile and passive (ed_ai.c,
 * docs/editor/ai-bridge.md): a creep for Neutral Hostile and a critter for Neutral Passive, placed without the
 * player number, which a map numbers from 12 or from 24 (W3_NeutralSlot). Before them an agent had to know that
 * number: ed_spawn ewsp 15 on a 1.29 map was "unknown player". On the pathing maps (test_editor_units.c's fixture),
 * whose neutrals are 12 to 15 in Reign of Chaos and 24 to 27 in The Frozen Throne. The commands run from the command
 * buffer in the host's real loop, as a bridge request's lines do.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_units.h"

static struct { cstring_t expansion, map; uint32_t hostile; } const tn_editions[] = {
    { "0", TE_PATHING, 12 },
    { "1", TE_PATHING_TFT, 24 },
};

static uint32_t tn_edition, tn_ran, tn_done, tn_count;

static void TN_Run(cstring_t cmds) {
    char text[512];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset tn_done %u\n", cmds, ++tn_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

static unitsFile_t const *TN_File(void) { return ed.doc.place[LAYER_UNITS]; }
static uint32_t TN_Count(void) { return ARRAY_COUNT(TN_File()->units); }

static void TN_Step(void) {
    uint32_t const hostile = tn_editions[tn_edition].hostile;
    char cmds[160];
    if (Cvar_Integer("tn_done", 0) != (int)tn_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        T_EQ(W3_NeutralSlot(ed.doc.w3i), hostile);
        tn_count = TN_Count(), tn_done = ed.doc.done;
        /* the words; then refused: a start location for a neutral, a word no owner has */
        TN_Run("ed_spawn nXcr hostile 256 256 90\ned_spawn nXcp passive -256 256\n"
               "ed_spawn sloc hostile 0 0\ned_spawn nXcr creeps 0 0");
        break;
    case 1:
        T_EQ(TN_Count(), tn_count + 2);
        T_EQ(ed.doc.done, tn_done + 2);
        if (TN_Count() != tn_count + 2) return TE_Close(), te.stage = 4, (void)0;
        T_EQ(TN_File()->units[tn_count].id, MAKEFOURCC('n', 'X', 'c', 'r'));
        T_EQ(TN_File()->units[tn_count].player, hostile);
        T_EQ(TN_File()->units[tn_count + 1].id, MAKEFOURCC('n', 'X', 'c', 'p'));
        T_EQ(TN_File()->units[tn_count + 1].player, hostile + W3_PASSIVE);
        snprintf(cmds, sizeof(cmds), "ed_unit_prop %u owner hostile\ned_unit_prop %u owner allies", tn_count + 1, tn_count);
        TN_Run(cmds);
        break;
    case 2: /* ed_unit_prop's owner takes the words too */
        T_EQ(TN_File()->units[tn_count + 1].player, hostile);
        T_EQ(TN_File()->units[tn_count].player, hostile);
        T_EQ(ed.doc.done, tn_done + 3);
        TN_Run("ed_undo 3");
        break;
    case 3: /* the map as opened, so it closes without asking to save */
        T_EQ(TN_Count(), tn_count);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_spawn_neutral, ed_spawn_places_for_neutral_hostile_and_passive_by_word) {
    FOR_LOOP(e, sizeof(tn_editions) / sizeof(*tn_editions)) {
        tn_edition = e, tn_ran = 0;
        TE_Begin(TN_Step);
        Cvar_Set("fs_expansion", tn_editions[e].expansion);
        Cvar_Set("tn_done", "0");
        TE_Run(tn_editions[e].map);
        T_EQ(te.stage, 4u);
    }
    Cvar_Set("fs_expansion", "0");
}
