#ifdef BZ_TESTS
/*
 * t_spell_refusal.c - a click a unit-target spell refuses shows 1.29.2's CommandStrings [Errors] line and keeps the
 * targeting cursor (issue #1211). Measured in 1.29.2 by clicking each target with the spell's hotkey armed
 * (docs/games/warcraft-3/spell-target-refusals.md). The ability rows carry the stock targs of Storm Bolt, Entangling
 * Roots, Holy Light, Death Coil, Healing Wave, Unsummon Building and Sacrifice under the test's own
 * rawcodes.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define SREF(a, b, c, d) MAKEFOURCC(a, b, c, d)

static char const sref_abilities[] =
    "ID;PWXL;N;E\nB;X5;Y11;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\n"
    "C;X1;Y2;K\"A1SB\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K\"air,ground,debris,enemy,neutral,organic\"\nC;X5;K600\n"
    "C;X1;Y3;K\"A1ER\"\nC;X2;K\"AEer\"\nC;X3;K1\nC;X4;K\"ground,enemy,neutral,organic\"\nC;X5;K800\n"
    "C;X1;Y4;K\"A1HL\"\nC;X2;K\"AHhb\"\nC;X3;K1\nC;X4;K\"air,ground,organic,notself,invu,vuln,nonancient\"\nC;X5;K800\n"
    "C;X1;Y5;K\"A1DC\"\nC;X2;K\"AUdc\"\nC;X3;K1\nC;X4;K\"air,ground,organic,notself,invu,vuln,nonancient\"\nC;X5;K800\n"
    "C;X1;Y6;K\"A1HW\"\nC;X2;K\"AOhw\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,vuln,invu,organic\"\nC;X5;K700\n"
    "C;X1;Y7;K\"ACmi\"\nC;X2;K\"ACmi\"\nC;X3;K1\nC;X4;K\"_\"\n"
    "C;X1;Y8;K\"A1CH\"\nC;X2;K\"ANch\"\nC;X3;K1\nC;X4;K\"air,ground,nonhero,enemy,neutral,organic\"\nC;X5;K700\n"
    "C;X1;Y9;K\"A1WB\"\nC;X2;K\"Aweb\"\nC;X3;K1\nC;X4;K\"air,enemy,neutral\"\nC;X5;K500\n"
    "C;X1;Y10;K\"A1UN\"\nC;X2;K\"Auns\"\nC;X3;K1\nC;X4;K\"structure,player\"\nC;X5;K0\n"
    "C;X1;Y11;K\"A1LM\"\nC;X2;K\"Alam\"\nC;X3;K1\nC;X4;K\"structure,player\"\nC;X5;K0\nE\n";

static char sref_text[256]; /* the last command error line written to the player */
static bool sref_armed;     /* the layer byte of the command error was the last header byte */
static int sref_sounds;     /* owner-only UI sounds played to the player since the click: the error sound */

static void sref_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE && data) sref_armed = *(int32_t const *)data == WC3_LAYER_COMMAND_ERROR;
    if (type != PF_UIFRAME || !data || !sref_armed) return;
    uiFrame_t const *frame = data;
    if (frame->text && frame->text[0]) snprintf(sref_text, sizeof(sref_text), "%s", frame->text), sref_armed = false;
}

static void sref_sound(edict_t *ent, int channel, int sound, float volume, float atten, float timeofs) {
    (void)ent, (void)sound, (void)volume, (void)atten, (void)timeofs;
    sref_sounds += channel == (CHAN_OWNER | CHAN_RELIABLE);
}

static void sref_policy_sound(vec3_t const *origin, edict_t *ent, int channel, int sound, float volume, float atten, float timeofs, soundPolicy_t const *policy) {
    (void)origin, (void)policy;
    sref_sound(ent, channel, sound, volume, atten, timeofs);
}

typedef struct { slkTestData_t *rows, *old; void (*write)(pfWriteType_t, void const *); edict_t *player, *hero; } srefWorld_t;

/* A world with a connected player 0, an enemy player 1, and a player-0 Paladin-shaped hero knowing `code`. */
static srefWorld_t sref_begin(uint32_t code) {
    srefWorld_t w = { parse_slk_string(sref_abilities), NULL, gi.Write, &g_edicts[0], NULL };
    reset_entities(); setup_test_world(); level.time = 1000;
    w.old = G_SetSLKRows("AbilityData", w.rows);
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    w.player->client->ps.number = 0;
    G_SetClientConnected(w.player, true);
    w.hero = alloc_test_unit(SREF('H','p','a','l'), 0, 0);
    w.hero->svflags |= SVF_MONSTER, w.hero->targtype = TARG_GROUND;
    w.hero->health.value = w.hero->health.max_value = 500;
    w.hero->mana.value = w.hero->mana.max_value = 500;
    w.hero->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    gi.Write = sref_write, game_test_media.SoundPolicy = sref_policy_sound, game_test_media.Sound = sref_sound;
    return w;
}

static void sref_end(srefWorld_t *w) {
    gi.Write = w->write, game_test_media.SoundPolicy = NULL, game_test_media.Sound = NULL;
    G_SetClientConnected(w->player, false);
    G_CommandErrorReset();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* A living unit of `owner` 300 east of the hero. */
static edict_t *sref_unit(uint32_t owner, TARGTYPE type) {
    edict_t *unit = alloc_test_unit(SREF('h','f','o','o'), 300, 0);
    unit->s.player = owner, unit->svflags |= SVF_MONSTER, unit->targtype = type;
    unit->health.value = unit->health.max_value = 400;
    if (type == TARG_STRUCTURE) unit->s.flags |= EF_BUILDING;
    return unit;
}

/* Arms `button` and clicks `target` (the ground 300 east when NULL); returns the error line, "" for none. A refusal
 * plays the error sound and keeps the cursor armed. */
static cstring_t sref_click(srefWorld_t *w, cstring_t button, edict_t *target) {
    char number[16];
    sref_text[0] = 0, sref_armed = false, sref_sounds = 0;
    G_SelectEntity(w->player->client, w->hero);
    G_ClientCommand(w->player, 2, (cstring_t[]){ "button", button });
    T_ASSERT(w->player->client->menu.on_entity_selected != NULL);
    snprintf(number, sizeof(number), "%d", target ? (int)(target - g_edicts) : 0);
    if (target) G_ClientCommand(w->player, 2, (cstring_t[]){ "select", number });
    else G_ClientCommand(w->player, 3, (cstring_t[]){ "point", "300", "0" });
    if (sref_text[0]) T_ASSERT(w->player->client->menu.on_entity_selected != NULL);
    T_EQ(sref_sounds, sref_text[0] ? 1 : 0);
    return sref_text;
}

TEST(wc3_spell_refusal, storm_bolt_on_own_unit) {
    srefWorld_t w = sref_begin(SREF('A','1','S','B'));
    T_STREQ(sref_click(&w, "A1SB", sref_unit(0, TARG_GROUND)), "Unable to target your own units.");
    sref_end(&w);
}

TEST(wc3_spell_refusal, storm_bolt_on_buildings_before_ownership) {
    srefWorld_t w = sref_begin(SREF('A','1','S','B'));
    T_STREQ(sref_click(&w, "A1SB", sref_unit(1, TARG_STRUCTURE)), "Unable to target buildings.");
    T_STREQ(sref_click(&w, "A1SB", sref_unit(0, TARG_STRUCTURE)), "Unable to target buildings.");
    sref_end(&w);
}

TEST(wc3_spell_refusal, storm_bolt_on_mechanical_immune_and_invulnerable) {
    srefWorld_t w = sref_begin(SREF('A','1','S','B'));
    edict_t *immune = sref_unit(1, TARG_GROUND), *invu = sref_unit(1, TARG_GROUND);
    T_STREQ(sref_click(&w, "A1SB", sref_unit(1, TARG_MECHANICAL)), "Must target organic units.");
    T_ASSERT(G_ActorAddSkill(immune, SREF('A','C','m','i')));
    T_STREQ(sref_click(&w, "A1SB", immune), "That unit is immune to magic.");
    G_SetUnitFlag(invu, UNIT_FLAG_INVULNERABLE, true);
    T_STREQ(sref_click(&w, "A1SB", invu), "That target is invulnerable.");
    sref_end(&w);
}

TEST(wc3_spell_refusal, storm_bolt_on_self_and_on_the_ground) {
    srefWorld_t w = sref_begin(SREF('A','1','S','B'));
    T_STREQ(sref_click(&w, "A1SB", w.hero), "Unable to target self.");
    T_STREQ(sref_click(&w, "A1SB", NULL), "Must target a unit with this action.");
    sref_end(&w);
}

TEST(wc3_spell_refusal, ground_only_roots_on_air_and_friend_only_wave_on_enemy) {
    srefWorld_t w = sref_begin(SREF('A','1','E','R'));
    T_STREQ(sref_click(&w, "A1ER", sref_unit(1, TARG_AIR)), "Must target a ground unit.");
    sref_end(&w);
    w = sref_begin(SREF('A','1','H','W'));
    T_STREQ(sref_click(&w, "A1HW", sref_unit(1, TARG_GROUND)), "Unable to target enemy units.");
    sref_end(&w);
}

TEST(wc3_spell_refusal, holy_light_and_death_coil_name_their_targets) {
    srefWorld_t w = sref_begin(SREF('A','1','H','L'));
    T_STREQ(sref_click(&w, "A1HL", sref_unit(1, TARG_GROUND)), "Must target friendly living units or enemy Undead units.");
    T_STREQ(sref_click(&w, "A1HL", sref_unit(0, TARG_GROUND)), "Already at full health.");
    sref_end(&w);
    w = sref_begin(SREF('A','1','D','C'));
    T_STREQ(sref_click(&w, "A1DC", sref_unit(0, TARG_GROUND)), "Must target enemy living units or friendly Undead units.");
    sref_end(&w);
}

/* Quick Cast (#569) clicks the cursor's target through the same command, so its refusal shows the same line. */
TEST(wc3_spell_refusal, quick_cast_refusal_shows_the_line) {
    srefWorld_t w = sref_begin(SREF('A','1','S','B'));
    edict_t *own = sref_unit(0, TARG_GROUND);
    char number[16];
    snprintf(number, sizeof(number), "%d", (int)(own - g_edicts));
    sref_text[0] = 0, sref_armed = false, sref_sounds = 0;
    G_SelectEntity(w.player->client, w.hero);
    G_ClientCommand(w.player, 3, (cstring_t[]){ "userinfo", "cl_quick_cast", "1" }); /* the player's option (#2136) */
    G_ClientCommand(w.player, 6, (cstring_t[]){ "quickcast", number, "300", "0", "button", "A1SB" });
    T_STREQ(sref_text, "Unable to target your own units.");
    T_EQ(sref_sounds, 1);
    T_ASSERT(w.player->client->menu.on_entity_selected != NULL);
    G_ClientCommand(w.player, 3, (cstring_t[]){ "userinfo", "cl_quick_cast", "0" });
    sref_end(&w);
}

/* #1259, measured with refuse4.j: Charm (nonhero) on a Hero, Storm Bolt on a ward (refused as no unit at all) and on
 * an ally's unit, Healing Wave on a Neutral Passive unit, Web (air only) on a ground unit, Holy Light on an
 * invulnerable undead enemy, Death Coil on a full friendly undead. */
static UnitBalance_t const sref_hero_balance = { .strength = 18 };

TEST(wc3_spell_refusal, heroes_wards_allies_and_neutrals) {
    srefWorld_t w = sref_begin(SREF('A','1','C','H'));
    edict_t *hero = sref_unit(1, TARG_GROUND);
    hero->data.UnitBalance = &sref_hero_balance;
    T_STREQ(sref_click(&w, "A1CH", hero), "Unable to target Heroes.");
    sref_end(&w);
    w = sref_begin(SREF('A','1','S','B'));
    T_STREQ(sref_click(&w, "A1SB", sref_unit(1, TARG_WARD)), "Must target a unit with this action.");
    uint32_t const ally = 1u << ALLIANCE_PASSIVE | 1u << ALLIANCE_SHARED_SPELLS; // passive alone is neutral (#2931)
    level.alliances[0][2] |= ally;
    ((mapInfo_t *)level.mapinfo)->players[2].playerType = kPlayerTypeHuman;
    T_STREQ(sref_click(&w, "A1SB", sref_unit(2, TARG_GROUND)), "Unable to target friendly units.");
    level.alliances[0][2] &= ~ally;
    sref_end(&w);
    w = sref_begin(SREF('A','1','H','W'));
    mapPlayer_t *slot = &((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_PASSIVE];
    playerType_t const type = slot->playerType;
    slot->playerType = kPlayerTypeNeutral; /* as a loaded map has it, passive towards player 0 (G_InitPlayerAlliances) */
    level.alliances[0][PLAYER_NEUTRAL_PASSIVE] |= 1u << ALLIANCE_PASSIVE;
    edict_t *passive = sref_unit(PLAYER_NEUTRAL_PASSIVE, TARG_GROUND);
    passive->health.value = 100;
    T_ASSERT(!S_SpellIsEnemy(w.hero, passive));
    T_STREQ(sref_click(&w, "A1HW", passive), "Unable to target neutral units.");
    T_FEQ(passive->health.value, 100.0f, 0.5f);
    level.alliances[0][PLAYER_NEUTRAL_PASSIVE] &= ~(1u << ALLIANCE_PASSIVE);
    slot->playerType = type;
    sref_end(&w);
}

TEST(wc3_spell_refusal, air_only_web_and_the_undead_lines) {
    srefWorld_t w = sref_begin(SREF('A','1','W','B'));
    T_STREQ(sref_click(&w, "A1WB", sref_unit(1, TARG_GROUND)), "Must target an air unit.");
    sref_end(&w);
    w = sref_begin(SREF('A','1','H','L'));
    edict_t *ghoul = sref_unit(1, TARG_GROUND);
    ghoul->script_unit_types |= 1u << 14; /* undead */
    G_SetUnitFlag(ghoul, UNIT_FLAG_INVULNERABLE, true);
    T_STREQ(sref_click(&w, "A1HL", ghoul), "That target is invulnerable.");
    sref_end(&w);
    w = sref_begin(SREF('A','1','D','C'));
    ghoul = sref_unit(0, TARG_GROUND);
    ghoul->script_unit_types |= 1u << 14;
    T_STREQ(sref_click(&w, "A1DC", ghoul), "Already at full health.");
    sref_end(&w);
}

/* #2837, measured with unsummon-race.j: Unsummon Building takes a building of race undead only, whatever the caster's
 * race, and each other click has its own line. It took every owned building and refused the rest in silence. */
static UnitData_t const sref_undead_data = { .race = STR_UNDEAD }, sref_human_data = { .race = STR_HUMAN };

static edict_t *sref_building(uint32_t owner, UnitData_t const *data) {
    edict_t *building = sref_unit(owner, TARG_STRUCTURE);
    building->data.UnitData = data, building->collision = 64.0f;
    return building;
}

TEST(wc3_spell_refusal, unsummon_names_each_refused_target) {
    srefWorld_t w = sref_begin(SREF('A','1','U','N'));
    edict_t *farm = sref_building(0, &sref_human_data), *busy = sref_building(0, &sref_undead_data);
    edict_t *unfinished = sref_building(0, &sref_undead_data);
    w.hero->data.UnitData = &sref_human_data, w.hero->movetype = MOVETYPE_STEP, w.hero->unitinfo.MoveSpeed = 270.0f;
    T_STREQ(sref_click(&w, "A1UN", farm), "Must target an Undead building.");
    farm->script_unit_types |= 1u << 14; /* UnitAddType(UNIT_TYPE_UNDEAD) does not change the race */
    T_STREQ(sref_click(&w, "A1UN", farm), "Must target an Undead building.");
    T_STREQ(sref_click(&w, "A1UN", sref_unit(0, TARG_GROUND)), "Must target a building.");
    T_STREQ(sref_click(&w, "A1UN", w.hero), "Must target a building.");
    T_STREQ(sref_click(&w, "A1UN", NULL), "Must target a building.");
    T_STREQ(sref_click(&w, "A1UN", sref_building(1, &sref_undead_data)), "Unable to target enemy units.");
    unit_addstatus(busy, "Buns", 1);
    T_STREQ(sref_click(&w, "A1UN", busy), "Target is being unsummoned.");
    T_ASSERT(G_StartUndeadConstruction(sref_unit(0, TARG_GROUND), unfinished)); /* another worker's site */
    T_STREQ(sref_click(&w, "A1UN", unfinished), "That building is currently under construction.");
    G_StopConstruction(unfinished);
    T_STREQ(sref_click(&w, "A1UN", sref_building(0, &sref_undead_data)), "");
    T_ASSERT(w.player->client->menu.on_entity_selected == NULL); /* taken: the cursor is gone */
    sref_end(&w);
}

/* The Acolyte's Sacrifice, the other building-only spell of the same card: a building that is no Sacrificial Pit and the
 * ground ask for the pit, a unit asks for a building (#2837). The unit and the building were refused in silence, and the
 * ground asked for a unit. */
TEST(wc3_spell_refusal, sacrifice_asks_for_the_pit) {
    srefWorld_t w = sref_begin(SREF('A','1','L','M'));
    T_STREQ(sref_click(&w, "A1LM", sref_building(0, &sref_undead_data)), "Must target a Sacrificial Pit.");
    T_STREQ(sref_click(&w, "A1LM", sref_unit(0, TARG_GROUND)), "Must target a building.");
    T_STREQ(sref_click(&w, "A1LM", NULL), "Must target a Sacrificial Pit.");
    sref_end(&w);
}

/* The valid click still casts in silence and leaves target mode. */
TEST(wc3_spell_refusal, storm_bolt_on_an_enemy_is_taken) {
    srefWorld_t w = sref_begin(SREF('A','1','S','B'));
    T_STREQ(sref_click(&w, "A1SB", sref_unit(1, TARG_GROUND)), "");
    T_ASSERT(w.player->client->menu.on_entity_selected == NULL);
    sref_end(&w);
}
#endif
