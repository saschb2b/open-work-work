#ifdef BZ_TESTS
/*
 * t_quick_cast.c - Quick Cast (issue #569, docs/games/warcraft-3/quick-cast.md).
 *
 * With the Gameplay option on, a command button's hotkey reaches the game as "quickcast <entity> <x> <y> <command>":
 * the cursor's target, then the command the hotkey sends today. When that command opens a spell's target mode, the
 * game finishes it at once as the click on that target would, or, for a spell with an area preview, when the key is
 * let go ("-quickcast <entity> <x> <y>"). The unit gets the same order a click gives; an invalid target fails as the
 * click does and leaves the target mode open.
 *
 * The AbilityData rows are 1.29.2's Storm Bolt and Cloud, Cloud with or without its Area.
 */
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

static int qc_sound_index(cstring_t path) { return path && strstr(path, "InterfaceError") ? 91 : 1; }
static int qc_sound_alias(cstring_t path, cstring_t alias) { (void)alias; return qc_sound_index(path); }
static void qc_sound(edict_t *ent, int channel, int sound, float volume, float attenuation, float timeofs) {
    (void)ent, (void)channel, (void)volume, (void)attenuation, (void)timeofs;
    qc_error_sounds += sound == 91;
}
static void qc_sound_policy(vec3_t const *origin, edict_t *ent, int channel, int sound, float volume,
                            float attenuation, float timeofs, soundPolicy_t const *policy) {
    (void)origin, (void)policy;
    qc_sound(ent, channel, sound, volume, attenuation, timeofs);
}

/* A fresh world: player 0's connected client with a hero that knows Storm Bolt and Cloud selected, Cloud's Area
 * `area` ("-" for none). */
static qcWorld_t qc_begin(cstring_t area) {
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
    G_SelectEntity(w.player->client, w.caster);
    qc_error_sounds = 0;
    game_test_media.SoundIndex = qc_sound_index, game_test_media.SoundIndexAlias = qc_sound_alias;
    game_test_media.Sound = qc_sound, game_test_media.SoundPolicy = qc_sound_policy;
    return w;
}

static void qc_end(qcWorld_t *w) {
    game_test_media.SoundIndex = NULL, game_test_media.SoundIndexAlias = NULL;
    game_test_media.Sound = NULL, game_test_media.SoundPolicy = NULL;
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* A unit of `player` at x. */
static edict_t *qc_unit(uint32_t player, float x) {
    edict_t *unit = alloc_test_unit(QC('h', 'f', 'o', 'o'), x, 0);
    unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = player;
    unit->health.value = unit->health.max_value = 500;
    return unit;
}

/* The Quick Cast press of `code`'s hotkey with the cursor on entity `ent` ("-" for none) over ground x,y. */
static void qc_press(qcWorld_t *w, cstring_t ent, cstring_t x, cstring_t y, uint32_t code) {
    G_ClientCommand(w->player, 6, (cstring_t[]){ "quickcast", ent, x, y, "button", GetClassName(code) });
}

static void qc_release(qcWorld_t *w, cstring_t ent, cstring_t x, cstring_t y) {
    G_ClientCommand(w->player, 4, (cstring_t[]){ "-quickcast", ent, x, y });
}

static bool qc_targeting(qcWorld_t *w) {
    return w->player->client->menu.on_entity_selected || w->player->client->menu.on_location_selected;
}

static void qc_expect_point(edict_t *unit, float x, float y) {
    vec2_t spot;
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("cloudoffog"));
    T_ASSERT(G_GetIssuedOrderPoint(unit, &spot));
    T_FEQ(spot.x, x, 0.01f);
    T_FEQ(spot.y, y, 0.01f);
}

/* The issue's probe: Storm Bolt's hotkey over an enemy casts at once, as the click on it would. */
TEST(wc3_quick_cast, unit_target_hotkey_casts_on_the_unit_under_the_cursor) {
    qcWorld_t w = qc_begin("-");
    edict_t *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, 200);
    char number[16];
    snprintf(number, sizeof(number), "%d", foe->s.number);
    qc_press(&w, number, "200", "0", QC_BOLT);
    T_EQ(G_GetIssuedOrderId(w.caster), G_OrderId("thunderbolt"));
    T_EQ(G_GetIssuedOrderTarget(w.caster), foe);
    T_ASSERT(!qc_targeting(&w));
    qc_end(&w);
}

/* A point spell without an area preview casts at the cursor's ground point on the press, also over a unit. */
TEST(wc3_quick_cast, point_target_hotkey_casts_at_the_cursor) {
    qcWorld_t w = qc_begin("-");
    edict_t *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, 300);
    char number[16];
    snprintf(number, sizeof(number), "%d", foe->s.number);
    qc_press(&w, number, "300", "40", QC_CLOUD);
    qc_expect_point(w.caster, 300, 40);
    T_ASSERT(!qc_targeting(&w));
    qc_end(&w);
}

/* An area spell keeps its target mode while the key is held and casts where the cursor is when it is let go. */
TEST(wc3_quick_cast, area_hotkey_casts_on_release) {
    qcWorld_t w = qc_begin("300");
    qc_press(&w, "-", "300", "40", QC_CLOUD);
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_ASSERT(qc_targeting(&w));
    qc_release(&w, "-", "320", "60");
    qc_expect_point(w.caster, 320, 60);
    T_ASSERT(!qc_targeting(&w));
    qc_end(&w);
}

/* Escape (the Cancel button's command) or a right-click while the area key is held cancels: the release casts nothing. */
TEST(wc3_quick_cast, cancel_while_held_drops_the_release) {
    FOR_LOOP(i, 2) {
        qcWorld_t w = qc_begin("300");
        qc_press(&w, "-", "300", "40", QC_CLOUD);
        if (i) G_ClientCommand(w.player, 3, (cstring_t[]){ "smart", "0", "0" });
        else G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "CmdCancel" });
        T_ASSERT(!qc_targeting(&w));
        qc_release(&w, "-", "320", "60");
        T_EQ(G_GetIssuedOrderId(w.caster), 0);
        qc_end(&w);
    }
}

/* A target the click refuses is refused the same way: Storm Bolt's hotkey over the caster's own footman issues no
 * order, plays the click's error sound and keeps the target mode open (its line: t_spell_refusal.c, #1211); over an
 * enemy without the mana it plays the error sound again. */
TEST(wc3_quick_cast, invalid_target_fails_as_the_click_and_keeps_targeting) {
    qcWorld_t w = qc_begin("-");
    edict_t *own = qc_unit(0, 200), *foe = qc_unit(PLAYER_NEUTRAL_AGGRESSIVE, -200);
    char number[16];
    snprintf(number, sizeof(number), "%d", own->s.number);
    qc_press(&w, number, "200", "0", QC_BOLT);
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_EQ(qc_error_sounds, 1);
    T_ASSERT(qc_targeting(&w));
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "CmdCancel" });

    w.caster->mana.value = 0;
    snprintf(number, sizeof(number), "%d", foe->s.number);
    qc_press(&w, number, "-200", "0", QC_BOLT);
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_EQ(qc_error_sounds, 2);
    T_ASSERT(qc_targeting(&w));
    qc_end(&w);
}

/* With the option off the client sends the plain command: the target mode opens and waits for the click, as today.
 * A release with no Quick Cast pending, and a press whose command is not a spell's target mode, do nothing more than
 * that command. */
TEST(wc3_quick_cast, without_quick_cast_targeting_is_unchanged) {
    qcWorld_t w = qc_begin("-");
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "AHtb" });
    T_ASSERT(qc_targeting(&w));
    qc_release(&w, "-", "320", "60");
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    T_ASSERT(qc_targeting(&w));
    qc_end(&w);

    w = qc_begin("-");
    G_ClientCommand(w.player, 6, (cstring_t[]){ "quickcast", "-", "300", "40", "button", "CmdMove" });
    T_ASSERT(qc_targeting(&w));
    T_EQ(G_GetIssuedOrderId(w.caster), 0);
    qc_end(&w);
}
#endif
