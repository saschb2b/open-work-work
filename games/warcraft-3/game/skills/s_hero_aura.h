#ifndef s_hero_aura_h
#define s_hero_aura_h

/*
 * s_hero_aura.h -- what the aura values (s_hero_passives.c: who owns which aura, whom it reaches, how much it gives)
 * and the aura art (s_aura_art.c: the carrier's ground pattern, the recipient's glow, its buff) share.
 */
#include "s_skills.h"

#define ID_BRILLIANCE MAKEFOURCC('A', 'H', 'a', 'b')
#define ID_DEVOTION_AURA MAKEFOURCC('A', 'H', 'a', 'd')
#define ID_UNHOLY_AURA MAKEFOURCC('A', 'U', 'a', 'u')
#define ID_ENDURANCE_AURA MAKEFOURCC('A', 'O', 'a', 'e')
#define ID_VAMPIRIC_AURA MAKEFOURCC('A', 'U', 'a', 'v')
#define ID_THORNS_AURA MAKEFOURCC('A', 'E', 'a', 'h')
#define ID_TRUESHOT_AURA MAKEFOURCC('A', 'E', 'a', 'r')
#define ID_SLOW_AURA MAKEFOURCC('A', 'a', 's', 'l')
#define ID_COMMAND_AURA MAKEFOURCC('A', 'C', 'a', 'c')
#define ID_COMMAND_AURA_NEUTRAL MAKEFOURCC('A', 'O', 'a', 'c')
#define ID_WAR_DRUMS MAKEFOURCC('A', 'a', 'k', 'b')
#define ID_REGEN_LIFE_ORC MAKEFOURCC('A', 'o', 'a', 'r')
#define ID_REGEN_LIFE_BLIGHT MAKEFOURCC('A', 'a', 'b', 'r')
#define ID_REGEN_MANA MAKEFOURCC('A', 'a', 'r', 'm')

/* An owned aura: the actual rawcode and its rank. */
typedef struct {
    uint32_t alias;
    uint32_t level;
} auraAbilityRef_t;

/* Distinct provider families, in lookup order; s_hero_passives.c's aura_owned_codes names each one's base rawcode.
 * The three regeneration families come first. */
typedef enum {
    AURA_OWNED_LIFE_ORC,
    AURA_OWNED_LIFE_BLIGHT,
    AURA_OWNED_MANA,
    AURA_OWNED_DEVOTION,
    AURA_OWNED_UNHOLY,
    AURA_OWNED_BRILLIANCE,
    AURA_OWNED_ENDURANCE,
    AURA_OWNED_VAMPIRIC,
    AURA_OWNED_TRUESHOT,
    AURA_OWNED_THORNS,
    AURA_OWNED_COMMAND,         /* ACac where its row names no code; with AOac as its code it is the next one too */
    AURA_OWNED_COMMAND_NEUTRAL, /* AOac: every Command Aura */
    AURA_OWNED_WAR_DRUMS,
    AURA_OWNED_SLOW,
    AURA_OWNED_COUNT
} auraOwnedSlot_t;

/* One unit that owns an aura in this frame's provider snapshot, dead and hidden ones included. */
typedef struct {
    edict_t *source;
    bool active;
    auraAbilityRef_t owned[AURA_OWNED_COUNT];
} auraProvider_t;

/* The strongest regeneration aura that reaches a unit. */
typedef struct {
    float amount; /* the strongest source in reach, for the recipient art */
    float live;   /* the strongest source not on the check grid (s_regen_grid.c), for the regeneration value */
    uint32_t alias;
    uint32_t buff;
} regenerationAuraInfo_t;

/* s_hero_passives.c */
auraProvider_t const *S_AuraProviders(uint32_t *count);                              /* this frame's snapshot */
uint32_t S_AuraBuffCode(cstring_t buff_id);                                          /* 0 for an empty BuffID */
regenerationAuraInfo_t const *S_RegenAuraInfo(edict_t *unit, auraOwnedSlot_t slot);  /* a regeneration family's */
bool S_AuraReaches(edict_t *source, edict_t *unit, abilityLevel_t const *row, bool enemy); /* Area, targs, side */
bool S_AuraAttackAllows(edict_t const *unit, uint32_t base_code, abilityLevel_t const *row);
bool S_AuraRecipientActive(edict_t const *unit, uint32_t base_code);
bool S_AuraLingers(edict_t *unit, auraOwnedSlot_t slot, auraAbilityRef_t *last); /* a lost aura whose buff stays */
bool S_AuraRemoved(edict_t const *unit, auraOwnedSlot_t slot); /* by a script, until the next regular check */
void S_RemoveAuraValues(edict_t *unit, uint32_t slots);        /* one bit per auraOwnedSlot_t */
void S_RefreshAuraValues(edict_t *unit);                       /* the recipient's 2 s check, when due */
float S_HeroAuraBonus(edict_t *unit, uint32_t code);           /* DataA of the 2 s cache, without timed instances */

/* s_aura_art.c */
void S_AuraArtReset(void);
void S_AuraArtForget(void);                   /* the buffs, when the clock went back */
void S_AuraArtUnbind(uint32_t rows);          /* before a scan binds this frame's effects again */
bool S_IsAuraArtCode(uint32_t code);
void S_AuraArtBind(edict_t *effect);
bool S_TimedAuraArtStale(edict_t *unit);
void S_AuraArtUnitDied(edict_t *unit);
#ifdef BZ_TESTS
size_t S_TestAuraArtCopy(void *to); /* the bindings, for S_TestAuraScanMatchesFull; the size with NULL */
#endif

#endif
