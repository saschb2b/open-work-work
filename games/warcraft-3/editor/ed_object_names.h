/*
 * ed_object_names.h - object ids in a field's value shown by their objects' names (ed_object_names.c,
 * docs/editor/object-filter.md): a unit's abilities "Adef,Aihn" as "Defend, Inner Fire", an upgrade's requirements
 * as the units' names, outside the raw data view. ed_object_find.c's Ed_ObjValueText asks here first.
 */
#ifndef ed_object_names_h
#define ed_object_names_h

#include "ed_object.h"

/* A value of a field whose type holds object ids (abilityList, unitList, techList ...) as the list shows it: each id
 * of an object the tables or the map's object data have by that object's name (Ed_ObjName), any other as it is,
 * joined by ", ". False, out untouched, for a field of any other type. */
bool Ed_ObjIdsShown(w3ObjField_t const *f, cstring_t value, char *out, size_t size);
void Ed_ObjDrawValue(w3ObjField_t const *f, cstring_t value, struct nk_color color);

#endif
