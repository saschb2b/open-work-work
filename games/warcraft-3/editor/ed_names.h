/*
 * ed_names.h - what the Inspector, the Outliner and the properties dialog call a placed object and its owner
 * (ed_names.c, docs/editor/inspector.md): an owner's name as World Editor's Unit Properties names it, its short badge
 * and its colour; a type's object in the Unit or Doodad palette, whose name and icon stand for it; and the few World
 * Editor strings the Inspector shows beyond the dialog's. ed_we.c loads the strings with the rest.
 */
#ifndef ed_names_h
#define ed_names_h

#include "ed_unit.h"

#define ED_TAG 8 // bytes; an owner's badge: "P24" and its end, with room for a first letter of two UTF-8 bytes

/* World Editor's strings ed_names.c resolves (ed_name_keys): the four neutral players from Neutral Hostile on, the
 * Default toggle beside a value war3mapUnits.doo may leave to the unit's own, the Object Editor's "Edit %s" and the
 * Unit palette's "Random Item", which names a random item of a drop list (ed_drops.c). */
typedef enum { EN_HOSTILE, EN_VICTIM, EN_EXTRA, EN_PASSIVE, EN_DEFAULT, EN_EDIT, EN_RANDITEM, EN_COUNT } edNameText_t;

void Ed_LoadNames(stbIniCache_t const *strings);
cstring_t Ed_NameText(edNameText_t text);
cstring_t Ed_OwnerName(uint32_t player, char out[ED_MAX_STRING]);
void Ed_OwnerTag(uint32_t player, char tag[ED_TAG]);
struct nk_color Ed_OwnerColor(uint32_t player);
edUnitObj_t *Ed_UnitObjOf(uint32_t id);
edObject_t const *Ed_DoodadObjOf(uint32_t id);

#endif
