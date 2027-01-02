/* reforged_tables.h - Reforged's tables in the shape of the classic ones. The caller frees what these return with
 * free(). */
#ifndef REFORGED_TABLES_H
#define REFORGED_TABLES_H

#include "shared.h"

/* A SYLK table with the keys of an INI file as further columns, each section in the row of the same id. */
string_t Reforged_JoinTable(cstring_t slk, cstring_t looks);
/* An INI file with each "key:hd" in the place of its key, and without the other variants. */
string_t Reforged_PlainText(cstring_t text);

#endif
