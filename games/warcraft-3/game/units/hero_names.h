#ifndef BZ_HERO_NAMES_H
#define BZ_HERO_NAMES_H

#include "g_local.h"

void G_ClearHeroNames(void);
void G_NameHeroes(uint32_t type); /* the names a Hero of the type can get, for the clients */
bool G_WriteHeroNames(FILE *f);
bool G_ReadHeroNames(FILE *f);

#endif
