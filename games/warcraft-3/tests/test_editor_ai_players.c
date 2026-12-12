/*
 * test_editor_ai_players.c - ed_player and ed_mapinfo (games/warcraft-3/editor/ed_ai_scen.c,
 * docs/editor/ai-players.md): an AI request turns a player slot on with its controller, race, name and start
 * location, sets Map Properties' texts, each as one undoable edit, and the map saved and opened again keeps them. The
 * commands run from the command buffer in the host's real loop, as a bridge request's lines do. Before them the bridge
 * had no way to add a player: ed_spawn refused every owner but player 0 of a new map, so no map it built had two.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_ai.h"
#include "games/warcraft-3/common/w3_props.h"

static struct { cstring_t expansion, map, saved; } const tp_editions[] = {
    { "0", TE_PATHING, "Maps\\AI\\Players.w3m" },
    { "1", TE_PATHING_TFT, "Maps\\AI\\Players.w3x" },
};

static uint32_t tp_edition, tp_ran, tp_done;

/* Commands into the buffer, and a cvar set after them: they all ran when tp_done has the count. */
static void TP_Run(cstring_t cmds) {
    char text[1024];
    snprintf(text, sizeof(text), "%s\nset tp_done %u\n", cmds, ++tp_ran);
    Cbuf_AddText(text);
    te.stage++;
}

static w3iPlayer_t const *TP_Player(uint32_t number) {
    FOR_EACH_ARRAY(w3iPlayer_t, p, ed.doc.w3i->playerList) if (p->number == number) return p;
    return NULL;
}

/* The start locations player number owns. */
static uint32_t TP_Starts(uint32_t number) {
    uint32_t n = 0;
    edList_t const *l = Ed_List(LAYER_UNITS);
    FOR_LOOP(i, ARRAY_COUNT(l->recs)) {
        dooUnit_t const *u = &((dooUnit_t const *)l->recs)[i];
        n += u->id == MAKEFOURCC('s', 'l', 'o', 'c') && u->player == number;
    }
    return n;
}

static cstring_t TP_Text(char const *field) { return W3_TextOf(Ed_AIWts(), field); }

/* The saved map read back through the game's codecs: player 3 a user undead with its start location, the name set. */
static void TP_CheckSaved(void) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tp_editions[tp_edition].saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *wf = W3Map_Find(&doc, "war3map.w3i"), *sf = W3Map_Find(&doc, "war3map.wts");
    w3MapFile_t const *uf = W3Map_Find(&doc, "war3mapUnits.doo");
    w3iFile_t const *w3i = wf ? wf->data : NULL;
    unitsFile_t const *units = uf ? uf->data : NULL;
    T_ASSERT(w3i && units);
    w3iPlayer_t const *p = NULL;
    if (w3i) FOR_EACH_ARRAY(w3iPlayer_t, q, w3i->playerList) if (q->number == 3) p = q;
    T_EQ(p ? p->type : 0, 1u);
    T_EQ(p ? p->race : 0, 3u);
    if (w3i) T_STREQ(W3_TextOf(sf ? sf->data : NULL, w3i->name), "Twin Rivers");
    uint32_t starts = 0;
    if (units) FOR_EACH_ARRAY(dooUnit_t, u, units->units) starts += u->id == MAKEFOURCC('s', 'l', 'o', 'c') && u->player == 3;
    T_EQ(starts, 1u);
    W3Map_Free(&doc);
    free(saved);
}

/* Player 3 (a slot the fixture leaves empty) on, the texts set, undo and redo, then off again, then saved with it on
 * and opened again. */
static void TP_Step(void) {
    w3iPlayer_t const *p;
    if (Cvar_Integer("tp_done", 0) != (int)tp_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        T_ASSERT(ed.doc.w3i != NULL);
        T_ASSERT(TP_Player(3) == NULL);
        tp_done = ed.doc.done;
        TP_Run("ed_player 3 computer orc Red Horde\ned_mapinfo name Twin Rivers\ned_mapinfo author \"The AI\"\n"
               "ed_mapinfo desc Two bases and a river.\ned_mapinfo players 1v1");
        break;
    case 1:
        T_NOT_NULL(p = TP_Player(3));
        if (!p) return;
        T_EQ(p->type, 2u); /* computer */
        T_EQ(p->race, 2u); /* orc */
        T_STREQ(TP_Text(p->name), "Red Horde");
        T_EQ(TP_Starts(3), 1u);
        T_STREQ(TP_Text(ed.doc.w3i->name), "Twin Rivers");
        T_STREQ(TP_Text(ed.doc.w3i->author), "The AI");
        T_STREQ(TP_Text(ed.doc.w3i->desc), "Two bases and a river.");
        T_STREQ(TP_Text(ed.doc.w3i->players), "1v1");
        T_EQ(ed.doc.done, tp_done + 5);
        TP_Run("ed_undo 5");
        break;
    case 2:
        T_ASSERT(TP_Player(3) == NULL);
        T_EQ(TP_Starts(3), 0u);
        T_ASSERT(strcmp(TP_Text(ed.doc.w3i->name), "Twin Rivers") != 0);
        TP_Run("ed_redo 5\ned_player 3 none");
        break;
    case 3:
        T_ASSERT(TP_Player(3) == NULL);
        T_EQ(TP_Starts(3), 0u);
        T_STREQ(TP_Text(ed.doc.w3i->name), "Twin Rivers");
        T_EQ(ed.doc.done, tp_done + 6);
        /* a bad word changes nothing */
        TP_Run("ed_player 3 boss\ned_player 99 user\ned_mapinfo title X");
        break;
    case 4: {
        char cmds[256];
        T_EQ(ed.doc.done, tp_done + 6);
        snprintf(cmds, sizeof(cmds), "ed_player 3 user undead\ned_saveas %s", tp_editions[tp_edition].saved);
        TP_Run(cmds);
        break;
    }
    case 5:
        T_STREQ(ed.doc.path, tp_editions[tp_edition].saved);
        TP_CheckSaved();
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_players, ed_player_and_ed_mapinfo_edit_players_and_texts_undoably) {
    FOR_LOOP(e, sizeof(tp_editions) / sizeof(*tp_editions)) {
        tp_edition = e, tp_ran = 0;
        TE_Begin(TP_Step);
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        Cvar_Set("tp_done", "0");
        TE_Run(tp_editions[e].map);
        T_EQ(te.stage, 6u);
        TE_RemoveSaved(tp_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}
