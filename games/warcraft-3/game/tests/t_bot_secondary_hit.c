#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

void bhh_secondary(void (*hit)(edict_t *, edict_t *, edict_t *));

/* #1652, seated TFT Paladin beside the intended victim. Check the actual damage separately from the heal. */
static void bsh_splash(edict_t *foe, edict_t *primary, edict_t *hero) {
    artillery_t profile = { .attack_type = ATK_CHAOS, .area_targets = WC3_TARGET_FLAG_GROUND, .area_full = 100 };
    S_ResolveArtilleryPointHit(foe, primary, &primary->s.origin2, 20, &profile);
    T_ASSERT(hero->hurt_time == level.time);
}

static void bsh_cleave(edict_t *foe, edict_t *primary, edict_t *hero) {
    foe->unit_state->attack1.type = ATK_CHAOS;
    foe->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','N','c','a'), .level = 1);
    S_ResolveAttackHit(foe, primary, 40);
    T_ASSERT(hero->hurt_time == level.time);
}

TEST(wc3_bot_secondary_hit, artillery_splash) {
    bhh_secondary(bsh_splash);
}

TEST(wc3_bot_secondary_hit, cleave) {
    bhh_secondary(bsh_cleave);
}
#endif
