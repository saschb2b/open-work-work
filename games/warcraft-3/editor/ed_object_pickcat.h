/*
 * ed_object_pickcat.h - the icon picker's categories (ed_object_pickcat.c, docs/editor/asset-picker.md), the drop-down
 * World Editor 1.29.2's [IconDialog] has over its icons. Its lists are in World Editor's code, not its data, so they
 * are built from the data the Object Editor reads: Any (WESTRING_ANY), then each Object Editor tab whose *MetaData.slk
 * has a field of type icon, named by the tab (units, items, abilities, buffs and upgrades in 1.29.2), then Other
 * (WESTRING_IMP_TYPE_OTHER). A game icon is in a tab's category when a standard object of the tab names it in such a
 * field of the profile files; Other holds the icons no object names, World Editor's [ExtraIcons] among them.
 * ed_object_pick.c filters the game data's tab by the category chosen and draws the drop-down.
 */
#ifndef ed_object_pickcat_h
#define ed_object_pickcat_h

#include "ed_object.h"

#define ED_PICK_CATS (W3O_KINDS + 2) // categories at most: Any, one per Object Editor tab, Other

/* The names of Any and Other from World Editor's strings; the categories are built again at their next use. */
void Ed_PickCatLoad(stbIniCache_t const *strings);
void Ed_PickCatFree(void);
/* How many categories there are, built from the Object Editor's data the first time after a load. */
uint32_t Ed_PickCats(void);
cstring_t Ed_PickCatName(uint32_t c);
/* The category the picker shows (0: Any, as it opens) and choosing one; a choice past the last is Any. */
uint32_t Ed_PickCat(void);
void Ed_PickCatSet(uint32_t c);
/* Whether the chosen category holds a game icon's path (Any: every path). */
bool Ed_PickCatKeeps(cstring_t path);
/* The drop-down at x, y, w wide, one row high, over the picker's list. */
void Ed_PickCatCombo(float x, float y, float w);

#endif
