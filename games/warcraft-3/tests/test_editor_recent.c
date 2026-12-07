/*
 * test_editor_recent.c - the recent maps (games/warcraft-3/editor/ed_recent.c, docs/editor/recent-maps.md) with
 * test_editor.h's hand, in each edition, on the pathing maps: a map opened or saved under a name is the first of
 * eight recent maps, kept in the cvars ed_recent_0 to _7; the File menu lists them below its items and a click opens
 * one; Open's list begins with them, then the maps of the user's own folder, then the install's.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_recent.h"

static struct {
    cstring_t expansion, map, saved, file, open, cancel;
} const tr_editions[] = {
    { "0", TE_PATHING, "Maps\\Zz\\PathingKept.w3m", "Datei-R", "Karte öffnen-R ...", "Abbrechen-R" },
    { "1", TE_PATHING_TFT, "Maps\\Zz\\PathingKept.w3x", "Datei-X", "Karte öffnen-X ...", "Abbrechen-X" },
};

static uint32_t tr_ed; /* the edition of the running test */

static cstring_t TR_Cvar(uint32_t i) {
    char name[32];
    snprintf(name, sizeof(name), "ed_recent_%u", i);
    return Cvar_String(name, "");
}

/* The k-th map path the frame drew as a row of its own (the status bar's line goes on after the path). */
static cstring_t TR_Row(uint32_t k) {
    FOR_LOOP(i, te.num_texts)
        if (!strncmp(te.texts[i].text, "Maps\\", 5) && !strchr(te.texts[i].text, ' ') && !k--) return te.texts[i].text;
    return "";
}

/* The map the editor started with is the first recent map; saved under a name in the user's folder, that name is,
 * and the map second. The File menu lists both below its items in that order, and a click on the second opens it:
 * now it is the first. Open's list begins with the two. Eight more maps opened elsewhere push both out (the list
 * holds eight): filtered to the three Pathing maps, Open's list still begins with the saved one, the user's own. */
static void TR_Step(void) {
    cstring_t const map = tr_editions[tr_ed].map, saved = tr_editions[tr_ed].saved;
    switch (te.stage) {
    case 0: if (ed.doc.open) te.wait = 2, te.stage++; break;
    case 1:
        T_STREQ(TR_Cvar(0), map);
        T_STREQ(TR_Cvar(1), "");
        T_ASSERT(Ed_SaveAs(saved));
        te.wait = 2, te.stage++;
        break;
    case 2:
        T_STREQ(TR_Cvar(0), saved);
        T_STREQ(TR_Cvar(1), map);
        if (TE_Click(tr_editions[tr_ed].file)) te.stage++;
        break;
    case 3: {
        teText_t const *a = TE_Find(saved), *b = TE_Find(map);
        if (!TE_Find(tr_editions[tr_ed].open)) break; /* the menu is not open yet */
        T_ASSERT(a && b && a->rect.y < b->rect.y);
        if (TE_Click(map)) te.stage++;
        break;
    }
    case 4:
        if (strcmp(ed.doc.path, map)) break;
        te.wait = 2, te.stage++;
        break;
    case 5:
        T_STREQ(TR_Cvar(0), map);
        T_STREQ(TR_Cvar(1), saved);
        T_STREQ(TR_Cvar(2), "");
        TE_Key(SDLK_o, KMOD_LCTRL), te.stage++;
        break;
    case 6:
        if (ed.dialog != DLG_OPEN || !*TR_Row(1)) break;
        T_STREQ(TR_Row(0), map);
        T_STREQ(TR_Row(1), saved);
        if (TE_Click(tr_editions[tr_ed].cancel)) te.stage++;
        break;
    case 7: {
        static uint32_t added; /* one a step: the cvars take a list on the frame after it was made */
        char other[64];
        if (ed.dialog != DLG_NONE) break;
        snprintf(other, sizeof(other), "Maps\\Elsewhere\\%u.w3m", added);
        Ed_RecentAdd(other);
        te.wait = 2;
        if (++added > ED_RECENT) added = 0, te.stage++;
        break;
    }
    case 8:
        T_STREQ(TR_Cvar(0), "Maps\\Elsewhere\\8.w3m");
        T_STREQ(TR_Cvar(ED_RECENT - 1), "Maps\\Elsewhere\\1.w3m"); /* 0 fell out with the two maps */
        TE_Key(SDLK_o, KMOD_LCTRL), te.stage++;
        break;
    case 9: if (ed.dialog == DLG_OPEN) TE_Type("Pathing"), te.stage++; break;
    case 10: {
        /* no recent map is in the list: of those with Pathing in their path, the user's folder's come before the
         * archive's (the saved one came last, as the paths sort; other tests leave maps of theirs in that folder) */
        teText_t const *a = TE_Find(saved), *b = TE_Find(map);
        if (!a) break;
        T_ASSERT(b && a->rect.y < b->rect.y);
        if (TE_Click(tr_editions[tr_ed].cancel)) te.stage++;
        break;
    }
    case 11: if (ed.dialog == DLG_NONE) TE_Close(), te.stage++; break;
    }
}

TEST(editor, recent_maps_lead_the_file_menu_and_the_open_list) {
    FOR_LOOP(e, sizeof(tr_editions) / sizeof(*tr_editions)) {
        tr_ed = e;
        TE_Begin(TR_Step);
        FOR_LOOP(i, ED_RECENT) {
            char name[32];
            snprintf(name, sizeof(name), "ed_recent_%u", i);
            Cvar_Set(name, ""); /* what the tests before this one opened */
        }
        TE_RemoveSaved(tr_editions[e].saved);
        FS_AddUserMapsDirectory(); /* as the game does at its start (common/main.c): the user's maps are listed */
        Cvar_Set("fs_expansion", tr_editions[e].expansion);
        TE_Run(tr_editions[e].map);
        T_EQ(te.stage, 12u);
        TE_RemoveSaved(tr_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}
