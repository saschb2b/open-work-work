/*
 * ed_doodad.h - the Doodad palette's state (ed_doodad.c, docs/editor/placement.md): its categories, which
 * ed_we.c reads from UI\WorldEditData.txt, the objects of Doodads\Doodads.slk and Units\DestructableData.slk with their
 * names, the choice a click on the map places (ed_view.c), and which palette the palette window shows (ed_ui.c).
 */
#ifndef ed_doodad_h
#define ed_doodad_h

#include "ed_local.h"
#include "games/warcraft-3/common/w3_placing.h"

#define ED_MAX_CATEGORIES 16 // Doodad palette categories: [DoodadCategories] and [DestructibleCategories] rows; retail
                             // has 6 and 3, a row past this many is logged and left out
/* TODO: World Editor 1.29.2's Doodad palette is its own dialog resource, not in its data; the list's height is the
 * editor's own. */
#define ED_OBJECT_ROWS 18    // lines of the Doodad palette's object list, each [StandardLabel] Height high

/* The palette the palette window shows: the Layer menu's choice. */
typedef enum {
    PALETTE_TERRAIN, PALETTE_DOODADS, PALETTE_UNITS, PALETTE_REGIONS, PALETTE_CAMERAS, PALETTE_COUNT
} edPaletteKind_t;

/* A category: a row of [DoodadCategories] or [DestructibleCategories], "WESTRING_KEY,icon" under the letter the
 * tables' category column names. */
typedef struct {
    edButton_t b;         /* the name's string, the icon; value the letter */
    w3PlaceTable_t table; /* the table whose rows name the letter */
} edCategory_t;

/* An object the palette can place: its row of Doodads.slk or DestructableData.slk and its name as shown, a
 * destructable's EditorSuffix after it. */
typedef struct {
    w3PlaceRow_t const *row;
    w3PlaceTable_t table;
    char name[2 * ED_MAX_STRING];
} edObject_t;

/* The Doodad palette, ed_doodad.c's; empty and nothing chosen until World Editor's data loads. */
typedef struct {
    edPaletteKind_t palette;    /* the Layer menu's palette */
    edCategory_t cats[ED_MAX_CATEGORIES]; /* doodads' categories, then destructables' */
    uint32_t num_cats;
    ARRAY(edObject_t, objects); /* every row of both tables, by table */
    uint32_t cat;               /* the category shown, an index of cats */
    int32_t object;             /* the object a click places, an index of objects; -1: none, the pointer selects */
    uint32_t rng;               /* the placements' generator (W3_Rand) */
    ARRAY(uint32_t, listed);    /* the objects the palette lists (the tileset's, the map's edition), by name */
    uint8_t tileset;            /* the tileset listed: the open map's until the palette's drop-down names another */
    float width;                /* pixels; the widest listed name, 0 until the palette measures it */
} edDoodads_t;

extern edDoodads_t edd;

void Ed_LoadObjects(stbIniCache_t const *strings);
void Ed_FreeObjects(void);
void Ed_DoodadOpen(void);
void Ed_DoodadList(uint8_t tileset);
bool Ed_PlaceAt(float x, float y);
/* Where an object of an id would go in the open map (Ed_PlaceAt's site); false when neither table lists the id. */
bool Ed_DoodadSite(uint32_t id, w3Site_t *site);
bool Ed_PlaceTurned(float x, float y, float const *turn);
bool Ed_DoodadChoose(uint32_t id);
void Ed_DoodadPalette(float min_w);
bool Ed_Placing(dooDoodad_t *d);
void Ed_DrawPlacing(struct nk_command_buffer *out);
void Ed_DrawOutline(struct nk_command_buffer *out, float const pos[3]);

#endif
