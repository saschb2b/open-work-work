#ifndef SKILLS_S_AI_SPELL_RULES_H
#define SKILLS_S_AI_SPELL_RULES_H

#include "g_local.h"

/* What a computer's units and creeps ask before they cast in a fight: s_ai_notice.c brings the occasion, s_ai_spell_rules.c
 * holds the rule of each class of spell (docs/games/warcraft-3/ai-spell-rules.md). */

/* One question to one spell. */
typedef struct {
    edict_t *caster;
    edict_t *enemy; // the occasion: he has struck, the captain or the camp goes at him, or he came near
    edict_t *mate; // the one in need: the caster itself at its own hit or when it is sent at the enemy
    uint32_t code, level;
    bool came; // `enemy` has just come within reach of the spell
    bool hit; // the caster is about to lose life to `enemy`
    bool blow; // and to a weapon
} aiNotice_t;

typedef bool (*aiSpellRule_t)(aiNotice_t const *told); // whether the occasion is worth the spell

/* When a spell is asked, and about whom. */
#define AI_ASK_TOLD (1u << 0) // an enemy strikes the caster or a friend that calls it, or the caster is sent at him
#define AI_ASK_CAME (1u << 1) // an enemy comes within the cast range and `watch`
#define AI_ASK_HIT (1u << 2) // an enemy hurts the caster itself, asked before AI_ASK_TOLD
#define AI_ASK_SCAN (1u << 3) // every two seconds, about each enemy within the cast range
#define AI_ASK_CREEPS (1u << 4) // about the neutral players' units too; no spell without it goes at a creep

/* The rule of one class of spell, by its registered procedure, so that a map's own version has it too. */
typedef struct {
    abilityProc_t proc;
    aiSpellRule_t wants;
    uint32_t asks;
    float watch; // world units beyond the cast range at which it notices who comes near
} aiSpellRow_t;

aiSpellRow_t const *S_AISpellRow(abilityProc_t proc); // NULL: s_ai_cast.c has the spell's turns, or no computer casts it

#endif
