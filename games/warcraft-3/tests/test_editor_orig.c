/*
 * test_editor_orig.c - the original a first save keeps (games/warcraft-3/editor/ed_orig.c, docs/editor/backup.md)
 * with test_editor.h's hand: a map the editor did not write, saved over with Ctrl+S, is kept once as
 * <name>.orig.w3m, and a second save leaves that file as it was; Ctrl+Shift+S writes a new file under the typed name,
 * and that map, the editor's own, keeps no original when it is saved over.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

#define TO_CODEC "Maps\\Codec\\RoC.w3m"
#define TO_MAP "Maps\\Orig\\Download.w3m"      /* a map put into the user's folder from outside, as a download */
#define TO_ORIG "Maps\\Orig\\Download.orig.w3m"
#define TO_MINE "Maps\\Orig\\Mine.w3m"         /* Save As's new file */
#define TO_MINE_ORIG "Maps\\Orig\\Mine.orig.w3m"

static uint8_t *to_was; /* the map's file after the second save */
static uint32_t to_size;

static bool TO_Exists(cstring_t path) {
    uint32_t size = 0;
    uint8_t *data = TE_ReadSaved(path, &size);
    free(data);
    return data != NULL;
}

static void TO_Step(void) {
    uint32_t size = 0;
    uint8_t *now;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_ASSERT(!TO_Exists(TO_ORIG));
        Ed_Delete(LAYER_DOODADS, 0);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 1:
        if (Ed_Dirty()) break;
        T_ASSERT(TE_SameAs(TO_ORIG, TO_CODEC)); /* the download as it came */
        T_ASSERT(!TE_SameAs(TO_MAP, TO_CODEC));
        Ed_Delete(LAYER_UNITS, 0);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 2:
        if (Ed_Dirty()) break;
        T_ASSERT(TE_SameAs(TO_ORIG, TO_CODEC)); /* the second save left it as it was */
        free(to_was), to_was = TE_ReadSaved(TO_MAP, &to_size);
        T_NOT_NULL(to_was);
        TE_Key(SDLK_s, KMOD_LCTRL | KMOD_LSHIFT), te.stage++;
        break;
    case 3: if (ed.dialog == DLG_SAVE_AS) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 4: TE_Type(TO_MINE), te.stage++; break;
    case 5: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 6:
        if (ed.dialog != DLG_NONE || strcmp(ed.doc.path, TO_MINE)) break;
        T_ASSERT(TO_Exists(TO_MINE));
        now = TE_ReadSaved(TO_MAP, &size);
        T_ASSERT(now && size == to_size && !memcmp(now, to_was, size)); /* Save As left the map it came from */
        free(now);
        Ed_Delete(LAYER_UNITS, 0);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 7:
        if (Ed_Dirty()) break;
        T_ASSERT(!TO_Exists(TO_MINE_ORIG)); /* the editor wrote Mine.w3m: there is no original to keep */
        T_ASSERT(TE_SameAs(TO_ORIG, TO_CODEC));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, first_save_over_a_foreign_map_keeps_it_once_as_orig) {
    void *buf;
    PATHSTR disk;
    TE_Begin(TO_Step);
    int const len = FS_ReadFileQ3(TO_CODEC, &buf);
    T_ASSERT(len > 0 && FS_UserMapDiskPath(TO_MAP, disk, sizeof(disk)));
    FILE *f = fopen(disk, "wb");
    T_NOT_NULL(f);
    T_EQ(fwrite(buf, 1, (size_t)len, f), (size_t)len);
    fclose(f), FS_FreeFile(buf);
    FS_AddUserMapsDirectory(); /* as the game does at its start (common/main.c) */
    TE_Run(TO_MAP);
    T_EQ(te.stage, 8u);
    free(to_was), to_was = NULL;
}
