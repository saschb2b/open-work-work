/*
 * t_area_item_effect.c - who shows the effect of the runes and scrolls that heal or give mana to an area (#3069).
 * 1.29.2 plays it on every unit the item takes, missing something or not; mana only on units that have mana
 * (tools/parity/probes/input-rune-full.j). Ours played it only on units that got something.
 * docs/games/warcraft-3/inventory-and-items.md
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define AIE_LIFE 66.0f // hit points; the fixture's non-stock DataA of AIha and AIra
#define AIE_MANA 77.0f // mana; the fixture's non-stock DataA of AImr and DataB of AIra

static char const aie_abilities[] =
    "ID;PWXL;N;EBB;Y4;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"targs1\"\n"
    "C;Y2;X1;K\"AImr\"\nC;X2;K\"AImr\"\nC;X3;K1\nC;X4;K77\nC;X6;K500\nC;X7;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;Y3;X1;K\"AIha\"\nC;X2;K\"AIha\"\nC;X3;K1\nC;X4;K66\nC;X6;K500\nC;X7;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;Y4;X1;K\"AIra\"\nC;X2;K\"AIra\"\nC;X3;K1\nC;X4;K66\nC;X5;K77\nC;X6;K500\n"
    "C;X7;K\"air,ground,friend,self,vuln,invu\"\nE\n";

static char const aie_art[] =
    "[AImr]\nTargetArt=TestUI\\Models\\anim_pulse.mdx\n"
    "[AIha]\nTargetArt=TestUI\\Models\\anim_pulse.mdx\n"
    "[AIra]\nTargetArt=TestUI\\Models\\anim_pulse.mdx\n";

/* The units around the user, who is whole himself. */
enum { AIE_WHOLE, AIE_HURT, AIE_DRAINED, AIE_NO_MANA, AIE_ENEMY, AIE_FAR, AIE_UNITS };

typedef struct { slkTestData_t *rows, *old; edict_t *user, *units[AIE_UNITS]; } aieFix_t;

static edict_t *aie_unit(float x, uint32_t player) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','m','p','r'), x, 0);
    u->s.player = player; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND; u->collision = 16.0f;
    u->health.max_value = u->health.value = u->mana.max_value = u->mana.value = 1000;
    gi.LinkEntity(u);
    return u;
}

static void aie_begin(aieFix_t *fix) {
    reset_entities(); setup_test_world();
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(aie_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(aie_art));
    fix->user = aie_unit(0, 0);
    FOR_LOOP(i, AIE_UNITS) fix->units[i] = aie_unit(i == AIE_FAR ? 700.0f : 60.0f * (i + 1), i == AIE_ENEMY);
    fix->units[AIE_HURT]->health.value = 50;
    fix->units[AIE_DRAINED]->mana.value = 0;
    fix->units[AIE_NO_MANA]->mana.max_value = fix->units[AIE_NO_MANA]->mana.value = 0;
}

static void aie_end(aieFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void aie_use(aieFix_t *fix, uint32_t code) {
    abilityitem_t item = S_AbilityItem(code);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .entity = fix->user);
    T_ASSERT(item.ability && S_AbilityMessage(fix->user, A_ITEM_USE, &call));
}

static uint32_t aie_effects(edict_t const *unit) {
    uint32_t n = 0;
    FILTER_EDICTS(effect, effect->goalentity == unit && (effect->unit_flags & UNIT_FLAG_SPECIAL_EFFECT)) n++;
    return n;
}

/* Healing shows on everybody it takes, and heals who is hurt. */
TEST(wc3_area_item_effect, a_healing_item_shows_on_every_friend) {
    aieFix_t fix;
    aie_begin(&fix);
    aie_use(&fix, MAKEFOURCC('A','I','h','a'));
    T_EQ(aie_effects(fix.user), 1);
    FOR_LOOP(i, AIE_UNITS) T_EQ(aie_effects(fix.units[i]), i < AIE_ENEMY);
    T_FEQ(fix.units[AIE_HURT]->health.value, 50.0f + AIE_LIFE, 0.01f);
    T_FEQ(fix.units[AIE_WHOLE]->health.value, 1000.0f, 0.01f);
    aie_end(&fix);
}

/* Mana shows on who has mana, full or not, and on nobody without. */
TEST(wc3_area_item_effect, a_mana_item_shows_on_every_friend_with_mana) {
    aieFix_t fix;
    aie_begin(&fix);
    aie_use(&fix, MAKEFOURCC('A','I','m','r'));
    T_EQ(aie_effects(fix.user), 1);
    FOR_LOOP(i, AIE_UNITS) T_EQ(aie_effects(fix.units[i]), i < AIE_NO_MANA);
    T_FEQ(fix.units[AIE_DRAINED]->mana.value, AIE_MANA, 0.01f);
    T_FEQ(fix.units[AIE_WHOLE]->mana.value, 1000.0f, 0.01f);
    T_FEQ(fix.units[AIE_NO_MANA]->mana.value, 0.0f, 0.01f);
    aie_end(&fix);
}

/* Restoration shows on everybody it takes, also on who has no mana and is whole. */
TEST(wc3_area_item_effect, a_restoration_item_shows_on_every_friend) {
    aieFix_t fix;
    aie_begin(&fix);
    aie_use(&fix, MAKEFOURCC('A','I','r','a'));
    T_EQ(aie_effects(fix.user), 1);
    FOR_LOOP(i, AIE_UNITS) T_EQ(aie_effects(fix.units[i]), i < AIE_ENEMY);
    T_FEQ(fix.units[AIE_HURT]->health.value, 50.0f + AIE_LIFE, 0.01f);
    T_FEQ(fix.units[AIE_DRAINED]->mana.value, AIE_MANA, 0.01f);
    aie_end(&fix);
}
#endif
