#ifndef script_handle_ids_h
#define script_handle_ids_h

#include "g_local.h"

#define JASS_OBJECT_ID_FIRST (HASHTABLE_HANDLE_ID_BASE + MAX_CLIENTS)
#define JASS_HASHTABLE_ID_FIRST (HASHTABLE_HANDLE_ID_BASE + 0x3000u)
#define JASS_EVENT_ID_FIRST (HASHTABLE_HANDLE_ID_BASE + 0x5000u)

uint32_t G_UpcomingJassObjectId(jass_t *j);
uint32_t G_NewJassOwnedId(jass_t *j, cstring_t type);
uint32_t G_JassHostObjectId(handle_t value, cstring_t type);
uint32_t G_JassTimerTriggerSerial(handle_t value, cstring_t type);
bool G_JassObjectIdValid(uint32_t id);
uint32_t G_JassFallbackId(uint32_t hash);
int32_t G_JassTextTagId(texttag_t const *tag);
bool G_JassIsZeroHandle(handle_t value);

#endif
