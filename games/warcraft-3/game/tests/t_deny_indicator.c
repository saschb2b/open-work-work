#ifdef BZ_TESTS
/*
 * t_deny_indicator.c — Deny Indicator (issue #566, after Reforged 2.0): a unit killed by its owner or an ally gets a
 * floating "Denied" over it, sent to every player who sees the death and shown only by a client with
 * cl_deny_indicator on (UI_TEXT_OPTION, common/shared.h). An enemy kill sends nothing. Reforged's look is not
 * measured (docs/games/warcraft-3/deny-indicator.md).
 */
#include "test.h"
#include "t_utils.h"
#include "common/video_options.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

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
    level.alliances[0][2] = level.alliances[2][0] = 1u << ALLIANCE_PASSIVE;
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

/* Options, Gameplay, both screens: a popup row setting cl_deny_indicator, Off by default. */
TEST(wc3_deny_indicator, gameplay_page_offers_the_option_off_by_default) {
    optionsRow_t const *row = NULL;
    FOR_LOOP(i, GAMEPLAY_ROW_COUNT) if (!strcmp(gameplay_rows[i].cvar, "cl_deny_indicator")) row = &gameplay_rows[i];
    T_NOT_NULL(row);
    if (!row) return;
    T_STREQ(row->label, "Deny Indicator:");
    T_EQ(row->count, 2);
    T_EQ(row->items[row->fallback].value, 0);
    T_EQ(row->items[1].value, 1);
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
#endif
