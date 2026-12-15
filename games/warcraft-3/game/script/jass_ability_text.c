#include "g_local.h"
#include "script/jass_ability_text.h"

typedef struct abilityTooltipOverride_s {
    struct abilityTooltipOverride_s *next;
    uint32_t code;
    int32_t rank;
    bool extended;
    string_t text;
} abilityTooltipOverride_t;

static abilityTooltipOverride_t *ability_tooltip_overrides;

static abilityTooltipOverride_t *FindAbilityTooltipOverride(uint32_t code, int32_t rank, bool extended) {
    for (abilityTooltipOverride_t *entry = ability_tooltip_overrides; entry; entry = entry->next) {
        if (entry->code == code && entry->rank == rank && entry->extended == extended) return entry;
    }
    return NULL;
}

cstring_t G_AbilityTooltipOverride(uint32_t code, int32_t rank, bool extended) {
    if (!ability_tooltip_overrides) return NULL;
    int32_t const ranks = G_AbilityData(code)->levels;
    abilityTooltipOverride_t const *entry = FindAbilityTooltipOverride(
        code, rank >= 1 && rank <= ranks ? rank : ranks, extended);
    return entry ? entry->text : NULL;
}

void G_SetAbilityTooltipOverride(uint32_t code, int32_t rank, bool extended, cstring_t text) {
    if (!*text || rank < 1 || rank > G_AbilityData(code)->levels) return;
    abilityTooltipOverride_t *entry = FindAbilityTooltipOverride(code, rank, extended);
    if (!entry) {
        entry = gi.MemAlloc(sizeof(*entry));
        *entry = MAKE(abilityTooltipOverride_t, .next = ability_tooltip_overrides, .code = code,
                      .rank = rank, .extended = extended);
        ability_tooltip_overrides = entry;
    }
    string_t const old = entry->text;
    if (old && !strcmp(old, text)) return;
    size_t const size = strlen(text) + 1;
    entry->text = gi.MemAlloc(size);
    memcpy(entry->text, text, size);
    if (old) gi.MemFree(old);
    FOR_LOOP(i, game.max_clients) game.clients[i].commands_dirty = true;
}

void G_ClearAbilityTooltipOverrides(void) {
    while (ability_tooltip_overrides) {
        abilityTooltipOverride_t *entry = ability_tooltip_overrides;
        ability_tooltip_overrides = entry->next;
        gi.MemFree(entry->text);
        gi.MemFree(entry);
    }
}
