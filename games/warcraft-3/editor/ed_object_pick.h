/*
 * ed_object_pick.h - the Object Editor's asset picker (ed_object_pick.c, docs/editor/asset-picker.md): the value
 * dialog of a field of type icon, model, modelList (a click adds a model to the list or takes it away) or soundLabel
 * (the UI\SoundInfo tables' labels, with Play and Stop). Two tabs, the map's imported files (WESTRING_SNE_IMPORTED)
 * and the game data's (WESTRING_SNE_INTERNAL), a filter that ranks by the Command Palette's fuzzy score, the icons as a grid of
 * pictures with their names, and the path as a field that takes any path. OK sets the field as the value dialog
 * does, one edit. ed_we.c hands it World Editor's data, ed_object_ui.c the dialog.
 */
#ifndef ed_object_pick_h
#define ed_object_pick_h

#include "ed_object.h"

/* World Editor's texts and the rows of [ExtraIcons] and [ExtraModels]; NULL data lets them go. */
void Ed_PickLoad(stbIniCache_t const *data, stbIniCache_t const *strings);
void Ed_PickFree(void);
/* Whether the picker is the value dialog of a field of this type. */
bool Ed_PickTakes(cstring_t type);
/* The value dialog opens on the chosen field (Ed_ObjCmdModify): the filter empty and focused, the tab the value's. */
void Ed_PickOpen(void);
/* The dialog, each frame it is up, on the chosen object's field f at edoe.level; edoe.value is its path. */
void Ed_PickDialog(w3ObjField_t const *f);
/* What a tab of a field type lists, filtered and ranked by query, the game data's icons kept to the category chosen
 * (ed_object_pickcat.h): entry i's path and name (empty for a file, whose name is its path's last part), the count.
 * The tests read it; the dialog draws it. */
uint32_t Ed_PickList(cstring_t type, bool imported, cstring_t query);
cstring_t Ed_PickPath(uint32_t i);
cstring_t Ed_PickName(uint32_t i);

#endif
