/*
 * ed_drops.h - what a placed unit or destructable drops on death, by name (ed_drops.c, docs/editor/inspector.md): its
 * own item sets or the war3map.w3i item table it names, flattened into one list; an item's name as the Unit palette
 * names it, a random item's as World Editor's Unit palette composes it ("Random Item", a level, a class); the level
 * an item stands for, which a creep camp's label shows (ed_camps.c); and the Inspector's read-only Items Dropped
 * section. Editing the sets stays the properties dialog's (ed_objprops.c).
 */
#ifndef ed_drops_h
#define ed_drops_h

#include "ed_unit.h"

#define ED_MAX_DROPS 64 // items one record's list holds: a 1.29.2 melee creep's table has 1 to 3 sets of 1 to 6

/* One item of a record's drops: its set, numbered from 0, its id and its chance in percent. */
typedef struct { uint32_t set, id, chance; } edDrop_t;

/* A record's drops: table is its war3map.w3i item table's number (W3_NO_INDEX for none, and where the file has no
 * such field), sets its own (Use Custom Item Table). *from: the map's table used, NULL for its own sets or none. */
typedef struct {
    uint32_t table;
    dooDropSet_t const *sets;
    uint32_t nsets;
} edDropSrc_t;

uint32_t Ed_Drops(edDropSrc_t const *src, edDrop_t out[ED_MAX_DROPS], w3iItemTable_t const **from);
void Ed_DropName(uint32_t id, char out[ED_MAX_STRING]);
int32_t Ed_DropLevel(uint32_t id); /* -1: a random item of any level, an id no item has */
/* A random item's class as an index of the Unit palette's class menu (0 any), else -1: the id is no random item; the
 * id of a random item of a level (0 any, else the level + 1) and a class. */
int32_t Ed_RandClass(uint32_t id);
uint32_t Ed_RandItem(uint32_t level, uint32_t cls);
void Ed_InspectDrops(struct nk_context *nk, edDropSrc_t const *src, bool *open);

#endif
