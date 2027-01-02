/* reforged_tables.h - Reforged's tables in the shape of the classic ones. The caller frees what these return with
 * free(). */
#ifndef REFORGED_TABLES_H
#define REFORGED_TABLES_H

#include "shared.h"

/* A SYLK table with the keys of an INI file as further columns, each section in the row of the same id. */
string_t Reforged_JoinTable(cstring_t slk, cstring_t looks);
/* A table of sounds whose FileNames are bare names, each with its path from one of `lists`, the SYLK tables of spoken
 * lines. A name with a path of its own, or in no list, stays as it is. */
string_t Reforged_JoinPaths(cstring_t slk, cstring_t const *lists, uint32_t count);
/* An INI file with each "key:hd" in the place of its key, and without the other variants. */
string_t Reforged_PlainText(cstring_t text);

#endif
