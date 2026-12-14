#ifndef T_QUICK_CAST_H
#define T_QUICK_CAST_H
#ifdef BZ_TESTS

/* The Quick Cast tests' world (t_quick_cast.c, t_quick_cast_per_ability.c; docs/games/warcraft-3/quick-cast.md): a hero
 * of player 0 that knows Storm Bolt and Cloud, selected by player 0's connected client, whose Quick Cast option is
 * `on` ("userinfo cl_quick_cast", as its client tells the game before begin). The AbilityData rows are 1.29.2's
 * Storm Bolt and Cloud, Cloud with or without its Area. */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define QC(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define QC_BOLT QC('A', 'H', 't', 'b')
#define QC_CLOUD QC('A', 'c', 'l', 'f')

static char const qc_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"BuffID1\"\nC;X8;K\"Area1\"\nC;X9;K\"Cost1\"\n"
    "C;X1;Y2;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral,organic\"\nC;X5;K600\nC;X6;K5\n"
    "C;X7;K\"BHtb\"\nC;X8;K\"-\"\nC;X9;K75\n"
    "C;X1;Y3;K\"Aclf\"\nC;X2;K\"Aclf\"\nC;X3;K1\nC;X4;K\"vuln,invu,structure\"\nC;X5;K1000\nC;X6;K30\n"
    "C;X7;K\"Bclf\"\nC;X8;K%s\nC;X9;K100\n"
    "E\n";

static char const qc_profile[] = "[AHtb]\nOrder=thunderbolt\n[Aclf]\nOrder=cloudoffog\n";

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *player; } qcWorld_t;

static int qc_error_sounds; /* InterfaceError sounds played since qc_begin */

static inline int qc_sound_index(cstring_t path) { return path && strstr(path, "InterfaceError") ? 91 : 1; }
static inline int qc_sound_alias(cstring_t path, cstring_t alias) { (void)alias; return qc_sound_index(path); }
static inline void qc_sound(edict_t *ent, int channel, int sound, float volume, float attenuation, float timeofs) {
    (void)ent, (void)channel, (void)volume, (void)attenuation, (void)timeofs;
    qc_error_sounds += sound == 91;
}
static inline void qc_sound_policy(vec3_t const *origin, edict_t *ent, int channel, int sound, float volume,
                            float attenuation, float timeofs, soundPolicy_t const *policy) {
    (void)origin, (void)policy;
    qc_sound(ent, channel, sound, volume, attenuation, timeofs);
}

/* A fresh world: player 0's connected client with a hero that knows Storm Bolt and Cloud selected, Cloud's Area
 * `area` ("-" for none), the player's Quick Cast option `on`. */
static inline qcWorld_t qc_begin(cstring_t area, bool on) {
    static UnitAbilities_t const kit = { .abilList = "AHtb,Aclf" };
    char text[sizeof(qc_abilities) + 16];
    qcWorld_t w;
    snprintf(text, sizeof(text), qc_abilities, area);
    w.rows = parse_slk_string(text);
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(qc_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    w.caster = alloc_test_unit(QC('H', 'm', 'k', 'g'), 0, 0);
    w.caster->svflags |= SVF_MONSTER, w.caster->targtype = TARG_GROUND, w.caster->s.player = 0;
    w.caster->health.value = w.caster->health.max_value = 500;
    w.caster->mana.value = w.caster->mana.max_value = 500;
    w.caster->data.UnitAbilities = (UnitAbilities_t *)&kit;
    w.player = &g_edicts[0];
    w.player->inuse = true, w.player->client = game.clients;
    w.player->client->connected = true, w.player->client->ps.number = 0;
    memset(&w.player->client->menu, 0, sizeof(w.player->client->menu)); /* no target mode left open by a test before */
    G_SelectEntity(w.player->client, w.caster);
    G_ClientCommand(w.player, 3, (cstring_t[]){ "userinfo", "cl_quick_cast", on ? "1" : "0" });
    qc_error_sounds = 0;
    game_test_media.SoundIndex = qc_sound_index, game_test_media.SoundIndexAlias = qc_sound_alias;
    game_test_media.Sound = qc_sound, game_test_media.SoundPolicy = qc_sound_policy;
    return w;
}

static inline void qc_end(qcWorld_t *w) {
    game_test_media.SoundIndex = NULL, game_test_media.SoundIndexAlias = NULL;
    game_test_media.Sound = NULL, game_test_media.SoundPolicy = NULL;
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* A unit of `player` at x. */
static inline edict_t *qc_unit(uint32_t player, float x) {
    edict_t *unit = alloc_test_unit(QC('h', 'f', 'o', 'o'), x, 0);
    unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = player;
    unit->health.value = unit->health.max_value = 500;
    return unit;
}

/* The Quick Cast press of `code`'s hotkey with the cursor on entity `ent` ("-" for none) over ground x,y. */
static inline void qc_press(qcWorld_t *w, cstring_t ent, cstring_t x, cstring_t y, uint32_t code) {
    G_ClientCommand(w->player, 6, (cstring_t[]){ "quickcast", ent, x, y, "button", GetClassName(code) });
}

static inline void qc_release(qcWorld_t *w, cstring_t ent, cstring_t x, cstring_t y) {
    G_ClientCommand(w->player, 4, (cstring_t[]){ "-quickcast", ent, x, y });
}

static inline bool qc_targeting(qcWorld_t *w) {
    return w->player->client->menu.on_entity_selected || w->player->client->menu.on_location_selected;
}

static inline void qc_expect_point(edict_t *unit, float x, float y) {
    vec2_t spot;
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("cloudoffog"));
    T_ASSERT(G_GetIssuedOrderPoint(unit, &spot));
    T_FEQ(spot.x, x, 0.01f);
    T_FEQ(spot.y, y, 0.01f);
}

#endif
#endif
