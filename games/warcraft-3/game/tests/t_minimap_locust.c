/*
 * t_minimap_locust.c -- A unit with Locust (Aloc) has no minimap contact, as in 1.29.2. Pudge Wars Advanced 1.25
 * puts a Neutral Passive "Lightpost image" (n004, based on the Fountain of Health, so its Neutral Building Minimap
 * Icon is on) with Aloc on four spots of its dark-masked map: retail draws none of them, not even over never-explored
 * ground where a neutral building's icon always shows; ours drew four neutral-building icons there.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/minimap.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);

/* A living unit of `player` with `spells` and `ui`, its ability traits applied as a spawn applies them. */
static edict_t *ml_unit(uint32_t player, float x, UnitAbilities_t const *spells, UnitUI_t const *ui) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('n','f','o','h'), x, 0.0f);
    unit->s.player = player; unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 100.0f;
    unit->data.UnitAbilities = spells; unit->data.UnitUI = ui;
    G_ApplyUnitAbilityTraits(unit);
    return unit;
}

TEST(wc3_minimap_locust, a_locust_unit_has_no_minimap_contact) {
    static UnitAbilities_t const locust = { .abilList = "Avul,Aloc" }, plain = { .abilList = "Avul" };
    static UnitUI_t const neutral = { .neutralBuildingMinimapIcon = true }, ordinary = { 0 };
    edict_t *lamp, *fountain, *dummy, *footman;

    reset_entities(); setup_test_world();
    lamp = ml_unit(PLAYER_NEUTRAL_PASSIVE, -600.0f, &locust, &neutral);
    fountain = ml_unit(PLAYER_NEUTRAL_PASSIVE, -200.0f, &plain, &neutral);
    dummy = ml_unit(0, 200.0f, &locust, &ordinary);
    footman = ml_unit(0, 600.0f, &plain, &ordinary);
    T_EQ(G_WC3_MinimapMarkerForEntity(lamp, &lamp->s), WC3_MINIMAP_CONTACT_NONE);
    T_EQ(G_WC3_MinimapMarkerForEntity(fountain, &fountain->s), WC3_MINIMAP_CONTACT_NEUTRAL_BUILDING);
    T_EQ(G_WC3_MinimapMarkerForEntity(dummy, &dummy->s), WC3_MINIMAP_CONTACT_NONE);
    T_EQ(G_WC3_MinimapMarkerForEntity(footman, &footman->s), WC3_MINIMAP_CONTACT_UNIT);
    reset_entities(); setup_test_world();
}

#endif
