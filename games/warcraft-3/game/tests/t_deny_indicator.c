#ifdef BZ_TESTS
/*
 * t_deny_indicator.c — Deny Indicator (issue #566, after Reforged 2.0): a unit killed by its owner or an ally gets a
 * floating "Denied" over it, sent to every player who sees the death and shown only by a client with
 * cl_deny_indicator on (UI_TEXT_OPTION, common/shared.h). An enemy kill sends nothing, nor does a spell that gives up
 * its caster's own unit. Reforged's look is not measured (docs/games/warcraft-3/deny-indicator.md).
 */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "common/options_pages.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define DNY_LIFE 100.0f // hit points; the victim's, below the one hit a test lands
#define DNY_HIT 1000 // damage; a killing blow
#define DNY_TEXT "\x10" "cl_deny_indicator" "\x10" "Denied" // the gated text the game writes

/* What the game sent: deny texts and to whom. */
static struct {
    uint32_t texts, viewers;
    bool deny;
} dny;

static void dny_write(pfWriteType_t type, void const *value) {
    if (type == PF_STRING && value && !strcmp(value, DNY_TEXT)) dny.deny = true;
}
static void dny_unicast(edict_t *viewer) {
    if (dny.deny && viewer && viewer->client) dny.texts++, dny.viewers |= 1u << viewer->client->ps.number;
    dny.deny = false;
}
static int dny_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

/* Players 0, 1 and 2 connected; 0 and 2 allied, 1 their enemy. */
typedef struct {
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    int (*font)(cstring_t, uint32_t);
    gameClient_t clients[3];
    gameClient_t *entity_client[3];
} dnyFix_t;

static void dny_begin(dnyFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
    level.alliances[0][2] = level.alliances[2][0] = 1u << ALLIANCE_PASSIVE | 1u << ALLIANCE_SHARED_SPELLS;
    memset(fix, 0, sizeof(*fix));
    FOR_LOOP(i, 3) {
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        fix->clients[i] = game.clients[i]; fix->entity_client[i] = g_edicts[i].client;
        game.clients[i].ps.number = i; game.clients[i].connected = true; g_edicts[i].client = &game.clients[i];
    }
    fix->write = gi.Write; fix->unicast = gi.unicast; fix->font = game_test_media.FontIndex;
    gi.Write = dny_write; gi.unicast = dny_unicast; game_test_media.FontIndex = dny_font;
    memset(&dny, 0, sizeof(dny));
}

static void dny_end(dnyFix_t *fix) {
    gi.Write = fix->write; gi.unicast = fix->unicast; game_test_media.FontIndex = fix->font;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 3) game.clients[i] = fix->clients[i], g_edicts[i].client = fix->entity_client[i];
    G_FowShutdown();
    reset_entities(); setup_test_world();
}

static edict_t *dny_footman(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 64.0f);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = DNY_LIFE;
    ent->stand = unit_stand; ent->die = unit_die; ent->think = monster_think;
    return ent;
}

/* Options, Interface, both screens: a checkbox setting cl_deny_indicator, ticked until the player clears it. */
TEST(wc3_deny_indicator, interface_page_offers_the_option_on_by_default) {
    optionsPage_t const *page = &options_pages[OPTP_INTERFACE];
    optionsControl_t const *control = NULL;
    FOR_LOOP(i, page->count) if (page->lines[i].control == &options_controls[OPTC_DENY_INDICATOR]) control = page->lines[i].control;
    T_NOT_NULL(control);
    if (!control) return;
    T_STREQ(control->cvar, "cl_deny_indicator");
    T_STREQ(control->label, "\"Denied\" over denied units");
    T_EQ(control->kind, OPT_CHECK);
    T_FEQ(control->fallback, 1.0f, 0.0001f);
}

/* A footman killed by its owner's footman: both players see the marker. */
TEST(wc3_deny_indicator, denying_a_footman_shows_to_both_players) {
    dnyFix_t fix;
    edict_t *victim;
    dny_begin(&fix);
    victim = dny_footman(0, 192.0f);
    T_Damage(victim, dny_footman(0, 256.0f), DNY_HIT);
    T_ASSERT(M_IsDead(victim));
    T_EQ(dny.texts, 3);
    T_EQ(dny.viewers, 7u);
    dny_end(&fix);
}

/* An ally's kill is a deny too. */
TEST(wc3_deny_indicator, an_allys_kill_is_a_deny) {
    dnyFix_t fix;
    dny_begin(&fix);
    T_Damage(dny_footman(0, 192.0f), dny_footman(2, 256.0f), DNY_HIT);
    T_EQ(dny.texts, 3);
    dny_end(&fix);
}

/* An enemy's kill shows no marker. */
TEST(wc3_deny_indicator, an_enemy_kill_shows_none) {
    dnyFix_t fix;
    edict_t *victim;
    dny_begin(&fix);
    victim = dny_footman(0, 192.0f);
    T_Damage(victim, dny_footman(1, 256.0f), DNY_HIT);
    T_ASSERT(M_IsDead(victim));
    T_EQ(dny.texts, 0);
    dny_end(&fix);
}

/* A critter is on nobody's side: every player is passive to Neutral Passive, and to a slot whose units wait for their
 * rescue, as to an ally, so the word stood over each sheep a player's unit killed. */
TEST(wc3_deny_indicator, a_critter_is_no_deny) {
    dnyFix_t fix;
    edict_t *sheep;
    dny_begin(&fix);
    level.alliances[0][PLAYER_NEUTRAL_PASSIVE] = level.alliances[PLAYER_NEUTRAL_PASSIVE][0] = 1u << ALLIANCE_PASSIVE;
    sheep = dny_footman(PLAYER_NEUTRAL_PASSIVE, 192.0f);
    T_Damage(sheep, dny_footman(0, 256.0f), DNY_HIT);
    T_ASSERT(M_IsDead(sheep));
    T_EQ(dny.texts, 0);
    dny_end(&fix);
}

/* Fog: the enemy who does not see the dying footman is not told it was denied, nor where it stood. */
TEST(wc3_deny_indicator, a_player_who_does_not_see_the_death_gets_nothing) {
    dnyFix_t fix;
    dny_begin(&fix);
    G_FowInit();
    FOR_LOOP(i, 3) G_FowConnectPlayer(i), game.clients[i].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    T_Damage(dny_footman(0, 192.0f), dny_footman(0, 256.0f), DNY_HIT);
    T_EQ(dny.viewers & 2u, 0u);
    T_EQ(dny.viewers & 1u, 1u);
    dny_end(&fix);
}

/* A cutscene hides the player's interface, and what its script lets units do to each other is no news: a player in one
 * gets nothing, whoever plays on does. */
TEST(wc3_deny_indicator, a_player_in_a_cutscene_gets_nothing) {
    dnyFix_t fix;
    dny_begin(&fix);
    game.clients[1].ps.client_ui_state = CLIENT_UI_CINEMATIC;
    T_Damage(dny_footman(0, 192.0f), dny_footman(0, 256.0f), DNY_HIT);
    T_EQ(dny.viewers, 5u);
    dny_end(&fix);
}

/* A spell that gives up its caster's own unit costs nobody a kill: Dark Ritual is how a Lich fills its mana. The word
 * stood over each of its Skeletons, an unsummoned building and the wolves that a new Feral Spirit replaces. */
TEST(wc3_deny_indicator, a_spell_that_gives_up_a_unit_is_no_deny) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\n"
        "C;Y2;X1;K\"AUdr\"\nC;Y2;X2;K\"AUdr\"\nC;Y2;X3;K\"0.33\"\nE\n";
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    abilityitem_t const ritual = S_AbilityItem(FS_SLKKey("AUdr"));
    dnyFix_t fix;
    dny_begin(&fix);
    spellTarget_t const at = { .type = SPELL_TARGET_UNIT, .entity = dny_footman(0, 192.0f) };
    T_ASSERT(CAbilityDarkRitual(dny_footman(0, 256.0f), A_EXECUTE, &(abilityCall_t){ .item = &ritual, .target = &at }));
    T_ASSERT(M_IsDead(at.entity));
    T_EQ(dny.texts, 0);
    dny_end(&fix);
    G_SetSLKRows("AbilityData", old), free_slk_rows(rows);
}

/* A unit that comes back was denied to nobody. */
TEST(wc3_deny_indicator, a_unit_that_comes_back_is_no_deny) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y2;X5\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"Cool1\"\n"
        "C;Y2;X1;K\"AOre\"\nC;Y2;X2;K\"AOre\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"5\"\nC;Y2;X5;K\"100\"\nE\n";
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    dnyFix_t fix;
    edict_t *victim;
    dny_begin(&fix);
    level.time = 1000; /* a cooldown that ended at 0 reads as ready */
    victim = dny_footman(0, 192.0f);
    victim->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','O','r','e'), .level = 1);
    T_Damage(victim, dny_footman(0, 256.0f), DNY_HIT);
    T_ASSERT(M_IsDead(victim));
    T_EQ(dny.texts, 0);
    dny_end(&fix);
    G_SetSLKRows("AbilityData", old), free_slk_rows(rows);
}
#endif
