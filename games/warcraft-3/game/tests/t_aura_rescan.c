/*
 * t_aura_rescan.c - the per-frame aura provider scan (regen_aura_cache_update in s_hero_passives.c) walks the edicts
 * once, skips edicts with neither unit ability metadata nor unit state, and clears only the overlay rows live edicts
 * can have written (#1268). These pin what it must keep: a source whose aura is only a learned hero rank still
 * provides it, and a recipient spawned past every row cleared so far keeps exactly one overlay frame after frame and
 * gets a new one when its art is removed. (aura_art_sync re-checks a slot before keeping it, so the row
 * bound saves the memset without any slot ever being trusted stale.)
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "t_aura_clock.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

void setup_test_world(void);
void reset_entities(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

/* Devotion Aura rank 3, 900 reach, 3 armor, buff Biml. */
static const char ars_slk[] =
    "ID;PWXL;N;EBB;Y2;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y1;X4;K\"Area3\"\nC;Y1;X5;K\"DataA3\"\nC;Y1;X6;K\"BuffID3\"\n"
    "C;Y2;X1;K\"AHad\"\nC;Y2;X2;K\"AHad\"\nC;Y2;X3;K3\n"
    "C;Y2;X4;K900\nC;Y2;X5;K3\nC;Y2;X6;K\"Biml\"\nE\n";

/* A Paladin owning Devotion only through its learned rank, with no unit ability metadata at all. */
static edict_t *ars_source(void) {
    edict_t *src;
    reset_entities(); setup_test_world();
    src = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    src->health.value = src->health.max_value = 500;
    src->svflags |= SVF_MONSTER; src->movetype = MOVETYPE_NONE; src->s.player = 0;
    src->data.UnitAbilities = NULL;
    T_NOT_NULL(src->unit_state);
    if (src->unit_state) src->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','a','d'), .level = 3);
    return src;
}

static edict_t *ars_footman(float x) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->s.player = 0; unit->targtype = TARG_GROUND;
    return unit;
}

/* Devotion recipient art edicts bound to this unit. */
static uint32_t ars_overlays(edict_t const *unit) {
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->summon_ability == MAKEFOURCC('A','H','a','d') && ent->goalentity == unit)
        count++;
    return count;
}

TEST(wc3_aura_rescan, a_learned_rank_provides_its_aura_without_unit_ability_data) {
    slkTestData_t *rows = parse_slk_string(ars_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *src = ars_source(), *footman = ars_footman(40);
    T_FEQ(S_DevotionArmorBonus(footman), 3.0f, 0.001f);
    src->unit_state->ranks[0].level = 0;
    S_AuraProviderOwnershipChanged(src);
    /* 1.29.2 keeps what a removed aura gave to the end of its 4 s (#1695, item-aura-linger.j's Devotion pair). */
    T_FEQ(S_DevotionArmorBonus(footman), 3.0f, 0.001f);
    level.time += AURA_UPDATE_MS;
    T_FEQ(S_DevotionArmorBonus(footman), 3.0f, 0.001f);
    level.time += AURA_UPDATE_MS;
    T_FEQ(S_DevotionArmorBonus(footman), 0.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_aura_rescan, a_recipient_spawned_past_the_cleared_rows_keeps_one_overlay) {
    slkTestData_t *rows = parse_slk_string(ars_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *first, *late;
    ars_source();
    first = ars_footman(40);
    monster_think(first);
    T_EQ(ars_overlays(first), 1);
    /* Spawned after the scan above, so its row lies past every row that scan cleared. */
    late = ars_footman(60);
    T_ASSERT(late->s.number > first->s.number);
    FOR_LOOP(frame, 3) {
        level.framenum++;
        level.time += AURA_CHECK_MS; /* the source's next check finds it */
        monster_think(first); monster_think(late);
        T_EQ(ars_overlays(first), 1);
        T_EQ(ars_overlays(late), 1);
        T_EQ(S_DevotionAuraBuff(late), MAKEFOURCC('B','i','m','l'));
        /* Remove the late unit's art: the next scan must clear its row so a new one is bound, not the freed one. */
        FILTER_EDICTS(ent, ent->inuse && ent->summon_ability == MAKEFOURCC('A','H','a','d') && ent->goalentity == late)
            G_FreeEdict(ent);
        S_AuraProviderOwnershipChanged(late); /* refresh the art now rather than at its periodic deadline */
    }
    level.framenum++;
    monster_think(late);
    T_EQ(ars_overlays(late), 1);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
