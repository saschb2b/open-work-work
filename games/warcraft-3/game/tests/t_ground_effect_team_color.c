#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"

/* Issue #606: an effect placed on the ground published no colour, so the renderer drew team-coloured models in red.
 * Measured in 1.29.2 with Player 0 recoloured green: a Footman model from AddSpecialEffect and the same model as Flame
 * Strike's art, cast by Player 2's (teal) Blood Mage, both showed Player 0's green, not the caster's teal. */
#define GE_MODEL "TestUI\\Models\\anim_pulse.mdx" // fixture model of the test archive; the colour is what is tested
#define GE_GREEN 6 // PLAYER_COLOR_GREEN; Player 0's colour after SetPlayerColor in the measurement
#define GE_TEAL 2 // PLAYER_COLOR_CYAN; the caster's colour, which ground art does not take

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static uint32_t ge_color(edict_t const *effect) {
    uint32_t const encoded = (effect->s.effect_flags & EFX_TEAM_COLOR_MASK) >> EFX_TEAM_COLOR_SHIFT;
    return encoded ? encoded - 1u : UINT32_MAX;
}

TEST(wc3_effect_color, ground_effects_take_player_zeros_colour_not_the_casters) {
    gameClient_t saved = game.clients[0];
    vec2_t const point = { 64.0f, 32.0f };
    edict_t *caster, *effect;
    reset_entities(); setup_test_world(); level.time = 1000;
    game.clients[0].ps.number = 0;
    game.clients[0].ps.color = GE_GREEN;
    caster = alloc_test_unit(MAKEFOURCC('H','b','l','m'), 0, 0);
    caster->svflags |= SVF_MONSTER;
    caster->s.player = 2;
    G_SetUnitTeamColor(caster, GE_TEAL);

    effect = G_SpawnModelEffect(GE_MODEL, &point, NULL, NULL, false);
    T_NOT_NULL(effect);
    if (effect) T_EQ(ge_color(effect), GE_GREEN);
    /* A spell's ground art: the fixture's AEmb names the model as TargetArt. */
    effect = G_SpawnOwnedAbilityEffectAtPoint(caster, MAKEFOURCC('A','E','m','b'), WC3_EFFECT_TARGET, 0, &point);
    T_NOT_NULL(effect);
    if (effect) T_EQ(ge_color(effect), GE_GREEN);
    /* Art on a unit keeps the unit's own colour. */
    effect = G_SpawnModelEffect(GE_MODEL, NULL, caster, "origin", false);
    T_NOT_NULL(effect);
    if (effect) T_EQ(ge_color(effect), GE_TEAL);
    game.clients[0] = saved;
}

#endif
