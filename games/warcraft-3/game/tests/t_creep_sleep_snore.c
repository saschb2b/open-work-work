#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

/* Issue #756: a creep asleep at night was silent. Measured in 1.29.2 (tools/oww.py retail --audio --video, probe pw4,
 * docs/games/warcraft-3/ability-effect-sounds.md#where-they-play): a Furbolg asleep snores CreepSleepSnoreLoop
 * (CreepSleepLoop1.wav, AmbienceSounds.slk) exactly while its Zzz shows, and not once UnitWakeUp wakes it; a probe
 * that muted the ambient volume group heard nothing, so the loop plays on the ambient bus. */
#define CSS_SNORE 84 // sound index the capture gives the stock label CreepSleepSnoreLoop

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const css_buff_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsoundlooped\"\n"
    "C;Y2;X1;K\"ACsp\"\nC;Y2;X2;K\"CreepSleepSnoreLoop\"\nE\n";
static char const css_sound_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y1;X5;K\"Channel\"\n"
    "C;Y2;X1;K\"CreepSleepSnoreLoop\"\nC;Y2;X2;K\"snore.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K\"120\"\n"
    "C;Y2;X5;K\"10\"\nE\n";

static int css_sound_index(cstring_t path, cstring_t alias) {
    (void)path;
    return alias && !strncmp(alias, "CreepSleepSnoreLoop", 19) ? CSS_SNORE : 0;
}

/* The live entity sounding the snore, if any. */
static edict_t *css_snore(void) {
    FILTER_EDICTS(e, e->inuse && e->s.sound == CSS_SNORE) return e;
    return NULL;
}

TEST(wc3_creep_sleep_snore, a_sleeping_creep_snores_on_the_ambient_bus_until_it_wakes) {
    static cstring_t const tables[2] = { "AbilityBuffData", "AmbienceSounds" };
    char const *const text[2] = { css_buff_slk, css_sound_slk };
    slkTestData_t *rows[2], *old[2];
    gameTestMedia_t media = game_test_media;
    edict_t *creep, *snore;
    reset_entities(); setup_test_world();
    FOR_LOOP(i, 2) rows[i] = parse_slk_string(text[i]), old[i] = G_SetSLKRows(tables[i], rows[i]);
    game_test_media.SoundIndexAlias = css_sound_index;
    creep = alloc_test_unit(MAKEFOURCC('n','f','r','l'), 0, 0);
    creep->health.value = creep->health.max_value = 300.0f;
    creep->stand = unit_stand, creep->svflags |= SVF_MONSTER, creep->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    ((sleep_t *)G_AddSleep(creep))->can_sleep = true;
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].ps.stats[WC3_PLAYERSTATE_NO_CREEP_SLEEP] = 0;
    unit_stand(creep);
    G_SetTimeOfDay(game.constants.duskTimeGameHours);
    G_UpdateTimeOfDay();
    ai_stand(creep);
    T_ASSERT(G_UnitIsSleeping(creep));
    snore = css_snore();
    T_NOT_NULL(snore);
    if (snore) {
        T_ASSERT(snore->owner == creep);
        T_ASSERT(snore->s.flags & EF_SOUND_AMBIENT);
    }
    G_UnitWakeUp(creep);
    T_ASSERT(!G_UnitIsSleeping(creep));
    T_NULL(css_snore());
    G_SetTimeOfDay(12.0f);
    G_UpdateTimeOfDay();
    game_test_media = media;
    FOR_LOOP(i, 2) G_SetSLKRows(tables[i], old[i]), free_slk_rows(rows[i]);
}
#endif
