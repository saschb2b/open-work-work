/*
 * ed_ai_tileset.c - a map's tile lists for the AI bridge (ed_ai.h, docs/editor/ai-tileset.md): ed_tileset replies the
 * base tileset, the custom flag, the ground tiles and the cliff types, and adds or removes one ground tile as Advanced
 * > Modify Tileset does with Use custom tileset on (ed_tileset.c's Ed_TilesetTile: the dialog's Add Tile and Remove
 * Tile, its refusals and its OK), one undoable edit. A map so takes a ground tile of any tileset, which ed_terrain
 * then paints.
 */
#include "ed_ai.h"

#define ED_AI_TILE_IDS (5 * W3_MAX_GROUNDS) // bytes; the most ids a vertex names, four letters and a comma each

/* The map's tile lists, one line; left is the texture space Modify Tileset shows. */
static void Ed_AITilesetReply(void) {
    w3eFile_t const *w3e = ed.doc.w3e;
    uint32_t const n = ARRAY_COUNT(w3e->grounds);
    char tiles[ED_AI_TILE_IDS], cliffs[ED_AI_TILE_IDS];
    Ed_AIIdList(w3e->grounds, n, tiles, sizeof(tiles));
    Ed_AIIdList(w3e->cliffs, ARRAY_COUNT(w3e->cliffs), cliffs, sizeof(cliffs));
    Ed_Reply("tileset base=%c custom=%d tiles=%s cliffs=%s left=%u history=%u/%u", w3e->tileset, w3e->custom != 0,
             tiles, cliffs, ED_MAX_TILES - MIN(n, ED_MAX_TILES), ed.doc.done, ed.doc.count);
}

/* ed_tileset [add|remove <tile4cc>]: the lists, or one ground tile added or removed; a removed tile's vertices take
 * the list's first. */
static void Ed_Tileset_f(void) {
    uint32_t id = 0;
    char first[5];
    int const argc = ed.ei.Argc();
    bool const add = argc == 3 && !strcasecmp(ed.ei.Argv(1), "add");
    if (!Ed_AINeedMap("ed_tileset")) return;
    if (argc == 1) return Ed_AITilesetReply();
    if (argc != 3 || (!add && strcasecmp(ed.ei.Argv(1), "remove")) || !Ed_AIId(ed.ei.Argv(2), &id))
        return Ed_ReplyError("usage: ed_tileset [add|remove <tile4cc>]");
    cstring_t const why = Ed_TilesetTile(id, add);
    if (why) return Ed_ReplyError("ed_tileset: %s %s", ed.ei.Argv(2), why);
    if (!add)
        Ed_Reply("tileset removed %s; its vertices took %s", ed.ei.Argv(2), Ed_AIIdStr(ed.doc.w3e->grounds[0], first));
    Ed_AITilesetReply();
}

void Ed_AITilesetInit(void) { ed.ei.AddCommand("ed_tileset", Ed_Tileset_f); }
void Ed_AITilesetShutdown(void) { ed.ei.RemoveCommand("ed_tileset"); }
