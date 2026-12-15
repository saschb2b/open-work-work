#ifndef G_JASS_ABILITY_TEXT_H
#define G_JASS_ABILITY_TEXT_H

#include <stdbool.h>
#include <stdint.h>

char const *G_AbilityTooltipOverride(uint32_t code, int32_t rank, bool extended);
void G_SetAbilityTooltipOverride(uint32_t code, int32_t rank, bool extended, char const *text);
void G_ClearAbilityTooltipOverrides(void);

#endif
