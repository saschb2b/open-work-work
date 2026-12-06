/*
 * ed_choose.c - a script chooses a palette's object by its id (docs/editor/choose-by-id.md). The Unit palette's
 * objects are icons and the Doodad palette's a list of names in the install's language, so a script could only choose
 * one by the pixel it had read off a screenshot, and had to ask ed_state whether the click hit. ed_choose id [owner]
 * leaves the palettes as the clicks would: the Layer menu's palette, the owner, race, Melee or Campaign and the item
 * menus (Ed_UnitChoose, ed_unit.c) or the category (Ed_DoodadChoose, ed_doodad.c), then the object. World Editor 1.29.2
 * has no such way; this is a script's command, not a window's, and shows no text.
 */
#include "ed_choose.h"
#include "ed_unit.h"
#include <stdlib.h>

/* The owner menu's entry of a player number, as ed_state's owner= writes it; num_owners for none. */
static uint32_t Ed_OwnerOf(unsigned long player) {
    uint32_t i = 0;
    while (i < edu.num_owners && edu.owners[i].value != player) i++;
    return i;
}

/* ed_choose id [owner]: the object of a four-letter id chosen in the Unit palette for the owner of that player number
 * (the chosen owner when left out), else, without an owner, in the Doodad palette. An id neither palette of the open
 * map lists (unknown, hidden in the editor, The Frozen Throne's in a Reign of Chaos map, another tileset's doodad, a
 * start location for a neutral), an owner the map lacks, no map or a dialog up is an error line, and nothing changes.
 * The rest of the script waits a frame, which draws the palette with the choice. */
void Ed_Choose_f(void) {
    int const argc = ed.ei.Argc();
    cstring_t const arg = argc > 1 ? ed.ei.Argv(1) : "", who = argc > 2 ? ed.ei.Argv(2) : "";
    char *end = NULL;
    unsigned long const player = strtoul(who, &end, 10);
    uint32_t id = 0, owner = edu.owner;
    if (argc < 2 || argc > 3 || strlen(arg) != ED_ID_LEN || (argc == 3 && (!*who || *end))) {
        fprintf(stderr, "editor: error: usage: ed_choose id [owner], a four-letter id and a player number\n");
        return;
    }
    if (!ed.doc.open || ed.dialog != DLG_NONE) {
        fprintf(stderr, "editor: error: ed_choose %s: %s\n", arg, ed.doc.open ? "a dialog is up" : "no map is open");
        return;
    }
    if (argc == 3 && (owner = Ed_OwnerOf(player)) == edu.num_owners) {
        fprintf(stderr, "editor: error: ed_choose %s %s: the Unit palette's owners have no player %s\n", arg, who, who);
        return;
    }
    memcpy(&id, arg, ED_ID_LEN);
    if (Ed_UnitChoose(id, owner))
        fprintf(stderr, "editor: ed_choose %s: the Unit palette's, owner %u\n", arg, edu.owners[owner].value);
    else if (argc == 2 && Ed_DoodadChoose(id)) {
        edu.object = -1; /* the Layer menu's Doodads puts the Unit palette's object down (ed_ui.c's Ed_CmdDoodads) */
        fprintf(stderr, "editor: ed_choose %s: the Doodad palette's\n", arg);
    } else {
        fprintf(stderr, "editor: error: ed_choose %s: the Unit palette does not offer it to owner %u%s\n", arg,
                edu.owners[owner].value, argc == 2 ? ", nor does the Doodad palette list it" : "");
        return;
    }
    ed.ei.InsertText("wait");
}
