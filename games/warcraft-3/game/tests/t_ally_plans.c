#ifdef BZ_TESTS
/*
 * t_ally_plans.c — Ally Plans (docs/games/warcraft-3/ally-plans.md), beyond 1.29.2, which shows nothing of another
 * player's screen: a player who chose to sees its allies' pointers, what each is about to order there and what each has
 * selected, of every ally who has not opted out of being seen. The tests read what a machine is sent, the
 * BZ_GAME_DATAGRAM_PEERS section of its game datagram; what the client makes of it is tests/test_net_peers.c's.
 */
#include "t_quick_cast.h"
#include "t_utils.h"
#include "common/cursor.h"
#include "common/game_datagram.h"
#include "common/peers.h"
#include "core/g_strings.h"
#include "g_minimap_markers.h"
#include "player/ally_plans.h"
#include "units/build_preview.h"
#include "units/unit_model.h"

#define APL_BARRACKS MAKEFOURCC('h','b','a','r')
#define APL_ART "TestUI\\Textures\\solid_white.blp" // the fixture's icon of every command (CommandFunc.txt)
#define APL_ITEM_ART "TestUI\\Textures\\checker_8x8.blp" // the icon of the item apl_pack's Hero carries
#define APL_SPELL_ART "TestUI\\Textures\\alpha_ring_16x16.blp" // and of the spell that item casts
#define APL_SHOWN 5 // frames; an order is shown for at least so many, half a second, however soon it was given

void build_menu_selectlocation(edict_t *ent, uint32_t building_id);

typedef struct {
    bool shown; /* the frame carried the section */
    peersHeader_t count;
    peerPointer_t pointers[MAX_PEERS];
    peerGhost_t ghosts[MAX_PEER_GHOSTS];
    peerMark_t marks[MAX_PEER_MARKS];
} aplSeen_t;

/* What the machine now acting for `player` is sent of the others. */
static aplSeen_t apl_seen(uint32_t player) {
    static uint8_t data[MAX_GAME_DATAGRAM_SIZE];
    aplSeen_t seen = { 0 };
    uint32_t const size = G_WriteClientDatagram(g_edicts + player, data, sizeof(data));
    uint32_t at = sizeof(uint16_t);
    uint16_t header = 0, tints;

    memcpy(&header, data, sizeof(header));
    T_EQ(header & (BZ_GAME_DATAGRAM_COUNT_MASK | BZ_GAME_DATAGRAM_LIGHTNING), 0);
    if (header & BZ_GAME_DATAGRAM_ENTITY_TINTS) {
        memcpy(&tints, data + at, sizeof(tints));
        at += sizeof(tints) + tints * (sizeof(uint16_t) + sizeof(color32_t));
    }
    if (!(header & BZ_GAME_DATAGRAM_PEERS)) return seen;
    seen.shown = true;
    memcpy(&seen.count, data + at, sizeof(seen.count)), at += sizeof(seen.count);
    T_ASSERT(at + peers_size(&seen.count) <= size);
    memcpy(seen.pointers, data + at, seen.count.pointers * sizeof(*seen.pointers)), at += seen.count.pointers * sizeof(*seen.pointers);
    memcpy(seen.ghosts, data + at, seen.count.ghosts * sizeof(*seen.ghosts)), at += seen.count.ghosts * sizeof(*seen.ghosts);
    memcpy(seen.marks, data + at, seen.count.marks * sizeof(*seen.marks));
    return seen;
}

static bool apl_named(peerPointer_t const *pointer, cstring_t name) {
    uint32_t const i = pointer->name - 1u;
    cstring_t const pool = pointer->name ? gi.GetConfigstring(CS_GENERAL + i / ENT_NAMES_PER_CS) : NULL;
    return pool && entity_name_slot_equals(pool + i % ENT_NAMES_PER_CS * ENT_NAME_SLOT_SIZE, name);
}

static cstring_t apl_image(uint16_t image) { return image ? gi.GetConfigstring(CS_IMAGES + image) : ""; }

/* A box of the Options' Multiplayer page, as the client tells the game of it. */
static void apl_choose(uint32_t player, cstring_t cvar, bool on) {
    G_ClientCommand(g_edicts + player, 3, (cstring_t[]){ "userinfo", cvar, on ? "1" : "0" });
}

/* The three boxes of what one sees, all alike. */
static void apl_see(uint32_t player, bool on) {
    apl_choose(player, "cl_ally_cursors", on);
    apl_choose(player, "cl_ally_orders", on);
    apl_choose(player, "cl_ally_selections", on);
}

static void apl_point(uint32_t player, int16_t x, int16_t y) {
    globals.ClientInput(g_edicts + player, &(inputCmd_t){ .action = BZ_INPUT_POINTER, .pointer = { true, x, y } });
}

/* The pointer left the world: it is over the HUD, or the window lost its focus. */
static void apl_leave(uint32_t player) {
    globals.ClientInput(g_edicts + player, &(inputCmd_t){ .action = BZ_INPUT_POINTER });
}

static void apl_wait(uint32_t ticks, bool paused) {
    FOR_LOOP(i, ticks) {
        if (paused) globals.PausedFrame(FRAMETIME);
        else G_RunClients();
    }
}

static void apl_run(uint32_t ticks) { apl_wait(ticks, false); }

/* Player 2's pointer rests at 100,100, which its client tells again once a second (CL_ReportPointer). */
static void apl_rest(uint32_t ticks, bool paused) {
    FOR_LOOP(i, ticks) {
        if (!(i % 10)) apl_point(2, 100, 100);
        apl_wait(1, paused);
    }
}

/* One player joins, with every box checked, which its client says before begin. */
static void apl_join(uint32_t player) {
    static char names[][4] = { "Ann", "Bob", "Cem", "Dan" };
    gameClient_t *client = game.clients + player;
    ((mapInfo_t *)level.mapinfo)->players[player].playerType = kPlayerTypeHuman;
    client->ps.name = names[MIN(player, 3u)], client->ps.color = player, client->connected = false;
    client->ps.stats[PLAYERSTATE_OBSERVER] = 0, client->jass.removed = false;
    apl_see(player, true), apl_choose(player, "cl_share_plans", true);
    client->connected = true;
}

/* Both share their sight and leave each other alone. */
static void apl_ally(uint32_t a, uint32_t b) {
    level.alliances[a][b] = level.alliances[b][a] = 1u << ALLIANCE_PASSIVE | 1u << ALLIANCE_SHARED_VISION;
}

/* Players 0 and 2 are allies and 1 is their enemy. All three chose to see everything and let their allies see them. */
static void apl_players(void) {
    memset(level.alliances, 0, sizeof(level.alliances));
    apl_ally(0, 2);
    FOR_LOOP(i, 3) apl_join(i);
}

static void apl_world(void) { setup_test_world(), G_ResetClientViews(), apl_players(); }

static edict_t *apl_unit(uint32_t player, float x, float y) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    unit->s.player = player, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->stand = unit_stand;
    return unit;
}

/* A Peasant of player 2's with a Barracks in hand. */
static edict_t *apl_builder(void) {
    static UnitProfile_t const profile = { .builds = "hbar" };
    gameClient_t *client = game.clients + 2;
    edict_t *worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), -256, -256);
    worker->data.UnitProfile = &profile;
    worker->s.player = 2, worker->svflags |= SVF_MONSTER, worker->stand = unit_stand;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 10000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    G_SelectEntity(client, worker);
    build_menu_selectlocation(g_edicts + 2, APL_BARRACKS);
    T_ASSERT(client->menu.on_location_selected == build_menu_send_builder);
    return worker;
}

/* Through the game's own frame: each ally gets the other's pointer, with its player's name, colour and cursor. */
TEST(wc3_ally_plans, two_allies_see_each_others_pointer) {
    aplSeen_t seen;
    apl_world();
    apl_point(0, 300, -200), apl_point(1, 40, 40), apl_point(2, -64, 640);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    level.started = level.scriptsStarted = false;
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, 1);
    T_EQ(seen.pointers[0].id, 2); T_EQ(seen.pointers[0].color, 2);
    T_EQ(seen.pointers[0].x, -64); T_EQ(seen.pointers[0].y, 640);
    T_EQ(seen.pointers[0].alpha, 255); T_EQ(seen.pointers[0].interaction, WC3_POINTER_IDLE);
    T_STREQ(gi.GetConfigstring(CS_MODELS + seen.pointers[0].model), "TestUI\\Models\\anim_pulse.mdx");
    T_ASSERT(apl_named(seen.pointers, "Cem"));
    T_NE(seen.count.font, 0);
    T_EQ(seen.pointers[0].icon, 0); T_EQ(seen.pointers[0].area, 0);
    seen = apl_seen(2);
    T_EQ(seen.count.pointers, 1);
    T_EQ(seen.pointers[0].id, 0); T_EQ(seen.pointers[0].x, 300); T_EQ(seen.pointers[0].y, -200);
    T_ASSERT(!apl_seen(1).shown);
}

/* A map that counts kills in its players' names (SetPlayerName) renames them all game long. Each name an ally was shown
 * took a place for good in the pool of 256 the items' names share, so a pointer keeps the name it was first shown with. */
TEST(wc3_ally_plans, a_pointer_keeps_its_first_name) {
    static char name[32];
    uint16_t first;

    apl_world(), apl_run(1), apl_point(2, 10, 10), apl_run(1);
    first = apl_seen(0).pointers[0].name;
    T_NE(first, 0);
    FOR_LOOP(i, 300) {
        snprintf(name, sizeof(name), "Cem [%u kills]", (unsigned)i);
        game.clients[2].ps.name = name;
        apl_point(2, (int16_t)i, 10), apl_run(1);
        T_EQ(apl_seen(0).pointers[0].name, first);
    }
    T_ASSERT(apl_named(&(peerPointer_t){ .name = first }, "Cem"));
    T_NE(G_NameConfigstring("Potion of Healing"), 0);
}

static uint32_t apl_pool_reads; /* of the names' pool, all of it once for a name it has no place for */
static cstring_t (*apl_old_read)(uint32_t);
static cstring_t apl_pool_read(uint32_t index) {
    apl_pool_reads += index >= CS_GENERAL && index < CS_GENERAL + CS_MAX_NAMES / ENT_NAMES_PER_CS;
    return apl_old_read(index);
}

static void apl_clear_pool(void) {
    FOR_LOOP(i, CS_MAX_NAMES / ENT_NAMES_PER_CS) gi.configstring(CS_GENERAL + i, "");
    G_ResetStringCaches();
}

/* A map whose items fill that pool leaves the pointer without a name for good. It was asked for with every report, ten
 * times a second, each time with a search through the pool and a line in the log. */
TEST(wc3_ally_plans, a_full_name_pool_is_asked_once) {
    char text[32];

    apl_world(), apl_clear_pool();
    FOR_LOOP(i, CS_MAX_NAMES) snprintf(text, sizeof(text), "Item %u", (unsigned)i), G_NameConfigstring(text);
    T_EQ(G_NameConfigstring("Cem"), 0);
    apl_old_read = gi.GetConfigstring, gi.GetConfigstring = apl_pool_read;
    apl_run(1), apl_point(2, 0, 10), apl_pool_reads = 0;
    FOR_LOOP(i, 20) apl_point(2, (int16_t)i, 10), apl_run(1);
    gi.GetConfigstring = apl_old_read;
    T_EQ(apl_pool_reads, 0);
    T_EQ(apl_seen(0).count.pointers, 1); T_EQ(apl_seen(0).pointers[0].name, 0);
    apl_clear_pool();
}

/* What one sees is one's own choice. An ally who left every box as it was sees nothing and is seen all the same,
 * pointer, order and selection: whoever wants to see plans has nobody to talk into it first. */
TEST(wc3_ally_plans, one_player_turning_it_on_is_enough) {
    FOR_LOOP(i, 2) {
        uint32_t const off = i * 2, on = 2 - off;
        aplSeen_t seen;
        apl_world();
        apl_see(off, false);
        G_SelectEntity(game.clients + off, apl_unit(off, 0, 0));
        G_ClientCommand(g_edicts + off, 2, (cstring_t[]){ "button", "CmdAttack" });
        apl_point(off, 10, 10), apl_point(on, 20, 20), apl_run(1);
        T_ASSERT(!apl_seen(off).shown);
        seen = apl_seen(on);
        T_EQ(seen.count.pointers, 1); T_EQ(seen.count.marks, 1);
        T_EQ(seen.pointers[0].id, off); T_EQ(seen.pointers[0].x, 10);
        T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);
    }
}

static bool apl_asked(uint32_t player) {
    return game.clients[player].ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS] & CURSOR_INPUT_REPORT;
}

/* Whoever opts out is not seen at all, neither the pointer nor a structure in hand, an ordered site or a selection, and
 * its client is not even asked where the pointer is. It goes on seeing its allies. Opting out in the middle of all this
 * takes effect in the same tick, and so does letting them see it again. */
TEST(wc3_ally_plans, a_player_can_opt_out_of_being_seen) {
    aplSeen_t seen;
    apl_world();
    apl_builder(), apl_point(0, 50, 50), apl_point(2, 300, 200);
    G_ClientCommand(g_edicts + 2, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, 1); T_EQ(seen.count.ghosts, 2); T_EQ(seen.count.marks, 1);
    apl_choose(2, "cl_share_plans", false), apl_run(1);
    T_ASSERT(!apl_seen(0).shown);
    T_ASSERT(!apl_asked(2)); T_ASSERT(apl_asked(0));
    T_EQ(apl_seen(2).count.pointers, 1);
    apl_choose(2, "cl_share_plans", true), apl_run(1), apl_point(2, 300, 200), apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, 1); T_EQ(seen.count.ghosts, 2); T_EQ(seen.count.marks, 1);
    T_ASSERT(apl_asked(2));

    /* A client that has not said yet whether it shares is not shown, so one that opted out never blinks into view. */
    apl_world(), G_ResetClientViews(), apl_see(0, true), apl_see(2, true);
    apl_point(2, 10, 10), apl_run(1);
    T_ASSERT(!apl_seen(0).shown);
}

/* Player 0 has this one box checked and none of the others: an ally with nothing armed, with Attack armed and with a
 * Barracks in hand after one was ordered. */
static void apl_one_box(cstring_t box) {
    bool const cursors = !strcmp(box, "cl_ally_cursors"), orders = !strcmp(box, "cl_ally_orders");
    bool const selections = !strcmp(box, "cl_ally_selections");
    edict_t *unit;
    aplSeen_t seen;

    apl_world(), apl_see(0, false), apl_see(2, false), apl_choose(0, box, true);
    G_SelectEntity(game.clients + 2, unit = apl_unit(2, 0, 0));
    apl_run(1), apl_point(2, 300, 200), apl_run(1);
    T_EQ(apl_asked(2), !selections);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, cursors); T_EQ(seen.count.ghosts, 0); T_EQ(seen.count.marks, selections);

    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdAttack" }), apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, !selections); T_EQ(seen.count.marks, selections);
    if (!selections) T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
    T_STREQ(apl_image(seen.pointers[0].icon), orders ? APL_ART : "");
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdCancel" }), apl_run(APL_SHOWN);
    T_EQ(apl_seen(0).count.pointers, cursors);

    G_DeselectEntity(game.clients + 2, unit), apl_builder();
    G_ClientCommand(g_edicts + 2, 4, (cstring_t[]){ "point", "64", "64", "queue" }), apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, !selections); T_EQ(seen.count.ghosts, orders ? 2 : 0);
    if (!selections) T_EQ(!seen.pointers[0].model, orders); /* to who sees it, the structure stands for the hand */
}

/* Each box shows its own part and nothing of the others'. Cursors: the pointer as on its player's screen, the hand also
 * where that screen has the structure instead, and no word of what is armed. */
TEST(wc3_ally_plans, the_cursor_box_shows_the_pointer_alone) { apl_one_box("cl_ally_cursors"); }

/* Orders: nothing until something is armed, then the pointer it hangs from, and the structures. */
TEST(wc3_ally_plans, the_order_box_shows_what_is_armed_alone) { apl_one_box("cl_ally_orders"); }

/* Selections: the rings, for which nobody's pointer is asked. */
TEST(wc3_ally_plans, the_selection_box_shows_the_rings_alone) { apl_one_box("cl_ally_selections"); }

/* An ally may start to watch at any time: what is armed already shows whole, a command, a spell with its area and a
 * structure in hand alike, and what was armed and cancelled unwatched does not come back. */
TEST(wc3_ally_plans, an_order_armed_before_somebody_watches_shows_whole) {
    qcWorld_t w = qc_begin("300", false);
    aplSeen_t seen;

    T_ASSERT(G_TestPushAbilityConfig("[Aclf]\nArt=" APL_ART "\n"));
    apl_players(), apl_see(2, false);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "Aclf" });
    apl_run(3);
    T_ASSERT(!apl_seen(2).shown);
    apl_see(2, true), apl_run(1), apl_point(0, 100, 100), apl_run(1);
    seen = apl_seen(2);
    T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
    T_EQ(seen.pointers[0].area_radius, 300);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);
    apl_see(2, false), apl_run(1);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "CmdCancel" });
    apl_see(2, true), apl_run(1), apl_point(0, 100, 100), apl_run(1);
    seen = apl_seen(2);
    T_EQ(seen.pointers[0].icon, 0); T_EQ(seen.pointers[0].area, 0); T_EQ(seen.pointers[0].area_radius, 0);
    G_TestPopAbilityConfig();
    qc_end(&w);

    apl_world(), apl_see(0, false);
    apl_builder(), apl_run(3);
    apl_see(0, true), apl_run(1), apl_point(2, 300, 200), apl_run(1);
    T_EQ(apl_seen(0).count.ghosts, 1);
    T_EQ(apl_seen(0).pointers[0].model, 0);
}

/* Both have to treat each other as an ally and the one shown has to share its sight; who only watches the game, was
 * taken out of it or has left takes no part. Each is read every tick, as a game may change it at any time. */
TEST(wc3_ally_plans, only_an_ally_in_the_game_is_shown) {
    FOR_LOOP(i, 6) {
        gameClient_t *client = game.clients + 2;
        apl_world();
        apl_point(0, 10, 10), apl_point(2, 20, 20), apl_run(1);
        T_ASSERT(apl_seen(0).shown);
        if (i == 0) level.alliances[2][0] &= ~(1u << ALLIANCE_PASSIVE);
        if (i == 1) level.alliances[0][2] &= ~(1u << ALLIANCE_PASSIVE);
        if (i == 2) level.alliances[2][0] &= ~(1u << ALLIANCE_SHARED_VISION);
        if (i == 3) client->ps.stats[PLAYERSTATE_OBSERVER] = 1;
        if (i == 4) client->jass.removed = true;
        if (i == 5) client->connected = false;
        apl_run(1);
        T_ASSERT(!apl_seen(0).shown);
        T_EQ(apl_seen(2).shown, i == 2); /* player 0 still shares its sight */
    }
}

/* A script may end an alliance, take a player out or make an observer of one later in the tick that has worked out who
 * is asked for a pointer. That very tick's frame shows nothing already: the former ally's was sent once more. */
TEST(wc3_ally_plans, a_former_ally_is_not_shown_once_more) {
    FOR_LOOP(i, 3) {
        apl_world();
        G_SelectEntity(game.clients + 2, apl_unit(2, 0, 0));
        apl_point(2, 100, 100), apl_run(1);
        T_ASSERT(apl_seen(0).count.pointers && apl_seen(0).count.marks);
        if (i == 0) level.alliances[2][0] = 0;
        if (i == 1) game.clients[2].jass.removed = true;
        if (i == 2) game.clients[0].ps.stats[PLAYERSTATE_OBSERVER] = 1;
        T_ASSERT(!apl_seen(0).shown);
    }
}

/* A client reports its pointer only while the game asks (CURSOR_INPUT_REPORT), so nobody pays for what nobody sees. The
 * asking follows who watches, not who chose to see plans. */
TEST(wc3_ally_plans, only_a_watched_pointer_is_asked_for) {
    apl_world(), apl_run(1);
    T_ASSERT(apl_asked(0)); T_ASSERT(!apl_asked(1)); T_ASSERT(apl_asked(2));
    apl_see(2, false), apl_run(1);
    T_ASSERT(!apl_asked(0)); T_ASSERT(!apl_asked(1)); T_ASSERT(apl_asked(2));
    apl_see(0, false), apl_run(1);
    FOR_LOOP(i, 3) T_ASSERT(!apl_asked(i));
}

/* A pointer that rests points at nothing any more: after four seconds it fades within one, and it is back at once when
 * it moves. That its client tells the same place again is no move. Over the HUD it fades sooner. */
TEST(wc3_ally_plans, a_pointer_at_rest_fades_and_comes_back) {
    uint8_t alpha;
    apl_world();
    apl_rest(39, false);
    T_EQ(apl_seen(0).pointers[0].alpha, 255);
    apl_rest(5, false);
    alpha = apl_seen(0).pointers[0].alpha;
    T_ASSERT(alpha > 0 && alpha < 255);
    apl_run(6);
    T_ASSERT(!apl_seen(0).shown);
    apl_point(2, 101, 100), apl_run(1);
    T_EQ(apl_seen(0).pointers[0].alpha, 255);
    apl_leave(2), apl_run(1);
    alpha = apl_seen(0).pointers[0].alpha;
    T_ASSERT(alpha > 0 && alpha < 255);
    T_EQ(apl_seen(0).pointers[0].x, 101);
    apl_run(2);
    T_ASSERT(!apl_seen(0).shown);
}

/* A client whose game hangs, was killed or lost its line tells nothing any more, also not once a second. What it was
 * aiming hung there for the twenty seconds until the server gave it up; it goes after three, in a pause too, and is
 * back with the client's next word. The selection stays, as that is the game's to know. */
TEST(wc3_ally_plans, the_order_of_a_client_gone_silent_goes) {
    FOR_LOOP(paused, 2) {
        edict_t *unit;
        apl_world();
        G_SelectEntity(game.clients + 2, unit = apl_unit(2, 0, 0));
        G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdAttack" });
        apl_rest(1, false), apl_wait(29, paused);
        T_EQ(apl_seen(0).pointers[0].alpha, 255);
        apl_wait(3, paused);
        T_EQ(apl_seen(0).count.pointers, 0); T_EQ(apl_seen(0).count.marks, 1);
        apl_rest(1, paused);
        T_EQ(apl_seen(0).pointers[0].alpha, 255);
        T_STREQ(apl_image(apl_seen(0).pointers[0].icon), APL_ART);
        G_FreeEdict(unit);
    }
}

/* In a pause players show each other the plan: a resting pointer stays, a moved one is seen, and when somebody chooses
 * to see plans then, the allies are asked for their pointers although no frame runs. */
TEST(wc3_ally_plans, a_paused_game_goes_on_showing_plans) {
    apl_world();
    apl_rest(1, false), apl_rest(100, true);
    T_EQ(apl_seen(0).pointers[0].alpha, 255);
    apl_point(2, 300, 100), globals.PausedFrame(FRAMETIME);
    T_EQ(apl_seen(0).pointers[0].x, 300);
    apl_see(0, false), globals.PausedFrame(FRAMETIME);
    T_ASSERT(!apl_seen(0).shown);
    T_ASSERT(!apl_asked(2)); T_ASSERT(apl_asked(0));
    apl_see(0, true), globals.PausedFrame(FRAMETIME);
    T_ASSERT(apl_asked(2)); T_ASSERT(apl_asked(0));
}

/* The Attack button pressed and not yet clicked anywhere: the pointer aims and carries the button's icon, and does not
 * fade while the player thinks about it. */
TEST(wc3_ally_plans, an_armed_command_shows_until_it_is_cancelled) {
    aplSeen_t seen;
    apl_world();
    G_SelectEntity(game.clients + 2, apl_unit(2, 0, 0));
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdAttack" });
    apl_rest(80, false);
    seen = apl_seen(0);
    T_EQ(seen.pointers[0].alpha, 255);
    T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);
    T_EQ(seen.pointers[0].area, 0);
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdCancel" });
    apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.pointers[0].interaction, WC3_POINTER_IDLE);
    T_EQ(seen.pointers[0].icon, 0);
    T_ASSERT(seen.pointers[0].alpha < 255);
}

/* Who knows the keys gives an order in less than a frame: the letter and the click both come between two ticks, and no
 * frame had the order. It is shown for half a second from the letter on, crosshair and icon, to who sees orders and no
 * cursors too, and at full strength although the pointer had faded. The pause a player stops the game with in that time
 * keeps it. */
TEST(wc3_ally_plans, an_order_given_at_once_is_shown_for_half_a_second) {
    FOR_LOOP(i, 3) {
        bool const cursors = i > 0, paused = i == 2;
        aplSeen_t seen;
        apl_world(), apl_choose(0, "cl_ally_cursors", cursors);
        G_SelectEntity(game.clients + 2, apl_unit(2, 0, 0));
        apl_run(1), apl_rest(80, false);
        T_ASSERT(!apl_seen(0).count.pointers);
        G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdAttack" });
        G_ClientCommand(g_edicts + 2, 3, (cstring_t[]){ "point", "100", "100" });
        T_NULL(game.clients[2].menu.on_location_selected); /* given: nothing waits for a click any more */
        FOR_LOOP(tick, APL_SHOWN) {
            apl_run(1);
            if (paused) apl_rest(20, true);
            seen = apl_seen(0);
            T_EQ(seen.count.pointers, 1); T_EQ(seen.pointers[0].alpha, 255);
            T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
            T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);
        }
        apl_run(1), seen = apl_seen(0);
        T_EQ(seen.count.pointers, cursors);
        T_EQ(seen.pointers[0].interaction, WC3_POINTER_IDLE); T_EQ(seen.pointers[0].icon, 0);
        T_ASSERT(seen.pointers[0].alpha < 255);
    }
}

/* Quick Cast clicks for its player within the very command. The ally sees which spell it was all the same, a tapped area
 * spell's circle with it, and a second order at once takes the place of the first. */
TEST(wc3_ally_plans, a_spell_cast_at_once_is_shown_too) {
    qcWorld_t w = qc_begin("300", true);
    char foe[8];
    aplSeen_t seen;

    T_ASSERT(G_TestPushAbilityConfig("[Aclf]\nArt=" APL_SPELL_ART "\n"));
    apl_players();
    snprintf(foe, sizeof(foe), "%u", (unsigned)qc_unit(1, 200)->s.number);
    apl_run(1), apl_point(0, 200, 0), apl_run(1);
    qc_press(&w, foe, "200", "0", QC_BOLT);
    T_ASSERT(!qc_targeting(&w));
    apl_run(1), seen = apl_seen(2);
    T_NOT_NULL(strstr(apl_image(seen.pointers[0].icon), "BTN-AHtb")); /* the fixture has one for it */
    T_EQ(seen.pointers[0].area_radius, 0);
    qc_press(&w, "-", "100", "100", QC_CLOUD), qc_release(&w, "-", "100", "100");
    T_ASSERT(!qc_targeting(&w));
    FOR_LOOP(tick, APL_SHOWN) {
        apl_run(1), seen = apl_seen(2);
        T_STREQ(apl_image(seen.pointers[0].icon), APL_SPELL_ART);
        T_EQ(seen.pointers[0].area_radius, 300); T_NE(seen.pointers[0].area, 0);
    }
    apl_run(1), seen = apl_seen(2);
    T_EQ(seen.count.pointers, 1);
    T_EQ(seen.pointers[0].icon, 0); T_EQ(seen.pointers[0].area, 0); T_EQ(seen.pointers[0].area_radius, 0);
    G_TestPopAbilityConfig();
    qc_end(&w);
}

/* Cloud with its area: the ally sees the circle the caster's own pointer carries, until the spell is cancelled. */
TEST(wc3_ally_plans, a_spell_shows_its_icon_and_its_area) {
    qcWorld_t w = qc_begin("300", false);
    aplSeen_t seen;

    T_ASSERT(G_TestPushAbilityConfig("[Aclf]\nArt=" APL_ART "\n"));
    apl_players();
    apl_run(1), apl_point(0, 100, 100);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "Aclf" });
    apl_run(1);
    seen = apl_seen(2);
    T_EQ(seen.pointers[0].area_radius, 300);
    T_NE(seen.pointers[0].area, 0);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "CmdCancel" });
    apl_run(APL_SHOWN);
    seen = apl_seen(2);
    T_EQ(seen.count.pointers, 1);
    T_EQ(seen.pointers[0].icon, 0); T_EQ(seen.pointers[0].area, 0); T_EQ(seen.pointers[0].area_radius, 0);
    G_TestPopAbilityConfig();
    qc_end(&w);
}

typedef struct { slkTestData_t *rows, *old; edict_t *hero, *item; } aplPack_t;

/* A Hero of player 2's, selected, with one item to use: Cloud (Aclf) wants a place, Thunder Clap (AHtc) nothing. */
static aplPack_t apl_pack(ItemData_t const *data) {
    static char const abilities[] =
        "ID;PWXL;N;E\nB;X9;Y4;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
        "C;X7;K\"DataA1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataE1\"\n"
        "C;X1;Y2;K\"Aclf\"\nC;X2;K\"Aclf\"\nC;X3;K1\nC;X4;K\"vuln,invu,structure\"\nC;X5;K1000\nC;X6;K300\n"
        "C;X1;Y3;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X7;K6\nC;X8;K1\nC;X9;K1\n" /* six slots, items used and dropped */
        "C;X1;Y4;K\"AHtc\"\nC;X2;K\"AHtc\"\nC;X3;K1\nC;X4;K\"ground,enemy\"\nC;X5;K0\nC;X6;K250\nE\n";
    static UnitAbilities_t const slots = { .abilList = "AInv" };
    aplPack_t pack = { .rows = parse_slk_string(abilities) };

    pack.old = G_SetSLKRows("AbilityData", pack.rows);
    T_ASSERT(G_TestPushAbilityConfig("[Aclf]\nOrder=cloudoffog\nArt=" APL_SPELL_ART "\n[AHtc]\nOrder=thunderclap\nArt=" APL_SPELL_ART
                                     "\n[stwp]\nArt=" APL_ITEM_ART "\n"));
    apl_world();
    pack.hero = apl_unit(2, 0, 0), pack.hero->data.UnitAbilities = &slots;
    pack.hero->health.value = pack.hero->health.max_value = pack.hero->mana.value = pack.hero->mana.max_value = 500;
    pack.item = alloc_test_unit(MAKEFOURCC('s','t','w','p'), 0, 0);
    pack.item->targtype = TARG_ITEM, pack.item->data.ItemData = data;
    G_AddItem(pack.item);
    G_GetItem(pack.item)->inventory_slot = -1, G_GetItem(pack.item)->in_world = true, G_GetItem(pack.item)->charges = 2;
    T_ASSERT(G_AddItemToSlot(pack.hero, pack.item, 0));
    G_SelectEntity(game.clients + 2, pack.hero);
    return pack;
}

static void apl_unpack(aplPack_t const *pack) {
    G_FreeEdict(pack->item), G_FreeEdict(pack->hero); /* with the cast it may still be at */
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", pack->old);
    free_slk_rows(pack->rows);
}

/* What is armed stays what it was while its player reads a scroll that wants no target, and while a script has the Hero
 * use an item: the next click still attacks. Allies saw the item's icon on the crosshair, also those who began to
 * watch only then. */
TEST(wc3_ally_plans, an_armed_order_keeps_its_icon_while_items_are_used) {
    static ItemData_t const scroll = { .abilList = "AHtc", .uses = 2 }, cloud = { .abilList = "Aclf", .uses = 2, .usable = 1 };
    FOR_LOOP(i, 4) {
        bool const script = i & 1, late = i & 2;
        aplPack_t const pack = apl_pack(script ? &cloud : &scroll);
        aplSeen_t seen;

        apl_see(0, !late), apl_run(1), apl_point(2, 100, 100);
        G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdAttack" });
        apl_run(1);
        __typeof__(game.clients->menu.on_entity_selected) const attack = game.clients[2].menu.on_entity_selected;
        T_NOT_NULL(attack);
        if (script) G_OrderUseItem(pack.hero, pack.item, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 200, 0 }));
        else G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "inventory", "0" });
        apl_see(0, true), apl_run(1), apl_point(2, 100, 100), apl_run(1);
        T_EQ(G_GetItem(pack.item)->charges, 1); /* it was used */
        T_ASSERT(game.clients[2].menu.on_entity_selected == attack);
        seen = apl_seen(0);
        T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
        T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);
        apl_unpack(&pack);
    }
}

/* An item that has to be aimed shows the item, which is what its player clicked, not the spell it casts. One picked up to
 * be dropped or given away is an order about to be given too, so whoever sees orders sees it held. */
TEST(wc3_ally_plans, an_item_shows_its_own_icon) {
    static ItemData_t const cloud = { .abilList = "Aclf", .uses = 2 };
    aplPack_t const pack = apl_pack(&cloud);
    aplSeen_t seen;

    apl_run(1), apl_point(2, 100, 100);
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "inventory", "0" });
    T_EQ(game.clients[2].menu.ability_item, pack.item);
    apl_run(1);
    seen = apl_seen(0);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_ITEM_ART);
    T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
    T_EQ(seen.pointers[0].area_radius, 300);

    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdCancel" });
    apl_choose(0, "cl_ally_cursors", false), apl_run(APL_SHOWN);
    T_EQ(apl_seen(0).count.pointers, 0);
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "itemdrag", "0" }), apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, 1);
    T_EQ(seen.pointers[0].interaction, WC3_POINTER_HOLDING);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_ITEM_ART);
    T_EQ(seen.pointers[0].area_radius, 0);
    apl_unpack(&pack);
}

/* The Barracks in hand stands under the pointer on the building grid, where the click would put it, and the hand is gone
 * as it is on the builder's own screen. Places already ordered stand on until a builder starts there, those queued with
 * Shift too. */
TEST(wc3_ally_plans, structures_to_be_built_stand_where_they_will) {
    UnitUI_t *type = (UnitUI_t *)G_UnitUI(APL_BARRACKS); /* the fixture's row names no size */
    float const old_scale = type->modelScale;
    edict_t *worker;
    aplSeen_t seen;
    vec2_t at = { 300, 200 };

    type->modelScale = 1.25f;
    apl_world();
    worker = apl_builder();
    apl_point(2, 300, 200), apl_run(1);
    G_SnapBuildingPoint(APL_BARRACKS, &at);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, 1);
    T_EQ(seen.pointers[0].model, 0); T_EQ(seen.pointers[0].icon, 0);
    T_ASSERT(apl_named(seen.pointers, "Cem"));
    T_EQ(seen.count.ghosts, 1);
    T_EQ(seen.ghosts[0].x, (int16_t)at.x); T_EQ(seen.ghosts[0].y, (int16_t)at.y);
    T_EQ(seen.ghosts[0].model, G_UnitModel(G_UnitUI(APL_BARRACKS)));
    T_EQ(seen.ghosts[0].color, 2);
    T_FEQ(seen.ghosts[0].angle, -(float)M_PI / 2, 0.001f);
    T_FEQ(seen.ghosts[0].scale, 1.25f, 0.001f);
    T_ASSERT(seen.ghosts[0].alpha > 0 && seen.ghosts[0].alpha < 255);

    G_ClientCommand(g_edicts + 2, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    G_ClientCommand(g_edicts + 2, 4, (cstring_t[]){ "point", "512", "64", "queue" });
    apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.ghosts, 3);
    T_EQ(seen.ghosts[1].x, 64); T_EQ(seen.ghosts[1].y, 64); T_EQ(seen.ghosts[1].color, 2);
    T_EQ(seen.ghosts[2].x, 512); T_EQ(seen.ghosts[2].y, 64);
    T_EQ(seen.ghosts[2].model, seen.ghosts[0].model);
    T_FEQ(seen.ghosts[2].scale, 1.25f, 0.001f);
    T_EQ(seen.ghosts[2].alpha, seen.ghosts[0].alpha);
    T_EQ(apl_seen(2).count.ghosts, 0);
    T_ASSERT(!apl_seen(1).shown);

    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdCancel" });
    apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.ghosts, 2);
    T_NE(seen.pointers[0].model, 0);
    G_ClearUnitOrderQueue(worker), G_ClearBuildPreview(worker);
    T_EQ(apl_seen(0).count.ghosts, 0);
    type->modelScale = old_scale;
}

/* A Haunted Gold Mine goes where the mine stands, wherever in its cell the pointer is. That place is not the building
 * grid's, so it tells of the mine: an ally who does not see one got to know where it is, and so did one whose builder
 * pointed at the dark by chance. Both are shown the structure on the grid. */
TEST(wc3_ally_plans, a_structure_tells_of_no_mine_in_the_fog) {
    static UnitData_t const ground = { .canBuildOn = true };
    UnitData_t *type = (UnitData_t *)G_UnitData(APL_BARRACKS);
    bool const old = type->isBuildOn;

    FOR_LOOP(i, 4) {
        bool const viewer = i & 1, builder = i & 2;
        edict_t *mine;
        vec2_t at = { 190, 150 };
        aplSeen_t seen;

        apl_world(), G_FowInit();
        FOR_LOOP(p, 3) G_FowConnectPlayer(p), game.clients[p].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK | RDF_DARKMASK);
        type->isBuildOn = true;
        apl_builder();
        mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 210, 130);
        mine->data.UnitData = &ground, mine->s.flags |= EF_BUILDING, mine->s.player = PLAYER_NEUTRAL_PASSIVE;
        if (viewer) G_FowSetStateRadius(&(fogWrite_t){ 0, WC3_FOG_STATE_VISIBLE, false }, &mine->s.origin2, 256);
        if (builder) G_FowSetStateRadius(&(fogWrite_t){ 2, WC3_FOG_STATE_VISIBLE, false }, &mine->s.origin2, 256);
        T_EQ(G_SnapshotCanSeeEntity(0, mine), viewer); T_EQ(G_SnapshotCanSeeEntity(2, mine), builder);
        apl_point(2, 190, 150), apl_run(1);
        G_SnapBuildingPoint(APL_BARRACKS, &at);
        T_ASSERT(at.x != 210 && at.y != 130); /* the grid's own place is another */
        seen = apl_seen(0);
        T_EQ(seen.count.ghosts, 1);
        T_EQ(seen.ghosts[0].x, viewer && builder ? 210 : (int16_t)at.x);
        T_EQ(seen.ghosts[0].y, viewer && builder ? 130 : (int16_t)at.y);
        type->isBuildOn = old;
        G_FowShutdown();
    }
}

/* A frame has room for sixty-four structures. An ally who queues more than that with Shift leaves the others theirs: what
 * is left out is the end of the longest row. */
TEST(wc3_ally_plans, one_allys_many_sites_leave_the_others_their_few) {
    enum { FEW = 10 }; // sites of the ally whose builder was the last to be made
    uint32_t sites[3] = { 0 };
    edict_t *many, *few;
    aplSeen_t seen;

    apl_world(), apl_ally(0, 1);
    many = apl_unit(1, 0, 0), few = apl_unit(2, 0, 0);
    FOR_LOOP(i, MAX_PEER_GHOSTS + 8) T_NOT_NULL(G_CreateBuildPreview(many, APL_BARRACKS, &(vec2_t){ i * 32.0f, 512 }));
    FOR_LOOP(i, FEW) T_NOT_NULL(G_CreateBuildPreview(few, APL_BARRACKS, &(vec2_t){ i * 32.0f, -512 }));
    apl_run(1), seen = apl_seen(0);
    T_EQ(seen.count.ghosts, MAX_PEER_GHOSTS);
    FOR_LOOP(i, seen.count.ghosts) {
        sites[seen.ghosts[i].color]++;
        T_ASSERT(seen.ghosts[i].color == 2 || seen.ghosts[i].x < (MAX_PEER_GHOSTS - FEW) * 32); /* the first ones ordered */
    }
    T_EQ(sites[1], MAX_PEER_GHOSTS - FEW); T_EQ(sites[2], FEW);
}

/* What an ally has selected is marked, also a unit of somebody else's, but never one the viewer's own snapshot leaves
 * out: the marks name entities, and the fog hides that they are there. */
TEST(wc3_ally_plans, selections_are_marked_on_what_the_viewer_sees) {
    edict_t *own, *mine, *foe;
    aplSeen_t seen;

    apl_world();
    G_FowInit();
    FOR_LOOP(i, 3) G_FowConnectPlayer(i), game.clients[i].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    own = apl_unit(2, 64, 64), mine = apl_unit(0, 128, 64), foe = apl_unit(1, 192, 64);
    G_SelectEntity(game.clients + 2, own), G_SelectEntity(game.clients + 2, mine), G_SelectEntity(game.clients + 2, foe);
    G_SelectEntity(game.clients + 0, mine);
    apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.marks, 2);
    T_EQ(seen.marks[0].entity, own->s.number); T_EQ(seen.marks[0].color, 2);
    T_EQ(seen.marks[1].entity, mine->s.number); T_EQ(seen.marks[1].color, 2);
    seen = apl_seen(2);
    T_EQ(seen.count.marks, 1);
    T_EQ(seen.marks[0].entity, mine->s.number); T_EQ(seen.marks[0].color, 0);

    /* Player 1 joins them: two allies with the same unit are two marks, always in the same order. */
    level.alliances[0][1] = level.alliances[1][0] = level.alliances[0][2];
    G_SelectEntity(game.clients + 1, mine), apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.marks, 4); /* and the foe is an ally whose sight is shared now */
    T_EQ(seen.marks[1].entity, mine->s.number); T_EQ(seen.marks[1].color, 1);
    T_EQ(seen.marks[2].entity, mine->s.number); T_EQ(seen.marks[2].color, 2);
}

/* In the largest game, twenty-four allies against the creeps, every one of them can have a whole selection: the last
 * players' had no room, since a selection was taken for the twelve units of 1.29.2. */
TEST(wc3_ally_plans, a_whole_selection_of_every_ally_fits) {
    enum { PLAYERS = 24 }; // the players a map has at most
    uint32_t marks[PLAYERS] = { 0 };
    aplSeen_t seen;

    apl_world();
    FOR_LOOP(i, PLAYERS) {
        FOR_LOOP(j, i) apl_ally(i, j);
        apl_join(i);
        FOR_LOOP(n, WC3_SELECTION_MAX) G_SelectEntity(game.clients + i, apl_unit(i, 32.0f * n, 32.0f * i));
    }
    apl_run(1), seen = apl_seen(0);
    FOR_LOOP(i, seen.count.marks) marks[seen.marks[i].color]++;
    FOR_LOOP(i, PLAYERS) T_EQ(marks[i], i ? WC3_SELECTION_MAX : 0);
    for (uint32_t i = 3; i < PLAYERS; i++) game.clients[i].connected = false;
}

static bool apl_guest_plays;
static cstring_t apl_view_name(edict_t *ent, int32_t view) { (void)ent; return view == 1 && apl_guest_plays ? "Guest" : NULL; }

/* Two machines on one player, as in a co-op campaign: each has its own pointer and selection and sees the other's, under
 * the name of the person at it, and each has its own choice to be seen. Both leave the game's records when the machine
 * does. A guest makes its choices before it plays, when the server does not answer its name yet. */
TEST(wc3_ally_plans, two_machines_of_one_player_see_each_other) {
    __typeof__(gi.ViewName) old = gi.ViewName;
    edict_t *pick, *clent = g_edicts;
    aplSeen_t seen;

    apl_world();
    gi.ViewName = apl_view_name, apl_guest_plays = false;
    pick = apl_unit(0, 64, 64);
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    apl_see(0, true), apl_choose(0, "cl_share_plans", true);
    apl_guest_plays = true;
    apl_point(0, 500, 500), G_SelectEntity(clent->client, pick);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    apl_point(0, -500, 0), apl_run(1);

    seen = apl_seen(0);
    T_EQ(seen.count.pointers, 1);
    T_EQ(seen.pointers[0].id, MAX_PLAYERS); T_EQ(seen.pointers[0].x, 500); T_EQ(seen.pointers[0].color, 0);
    T_ASSERT(apl_named(seen.pointers, "Guest"));
    T_EQ(seen.count.marks, 1);
    T_EQ(seen.marks[0].entity, pick->s.number);
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    T_ASSERT(clent->client->ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS] & CURSOR_INPUT_REPORT);
    seen = apl_seen(0);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    T_EQ(seen.count.pointers, 1);
    T_EQ(seen.pointers[0].id, 0); T_EQ(seen.pointers[0].x, -500);
    T_ASSERT(apl_named(seen.pointers, "Ann"));
    T_EQ(seen.count.marks, 0);
    T_EQ(apl_seen(2).count.pointers, 2); /* the ally sees both */

    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    apl_choose(0, "cl_share_plans", false);
    globals.ClientView(clent, 1, CLIENT_VIEW_EXIT);
    apl_run(1);
    T_ASSERT(!apl_seen(0).shown);
    seen = apl_seen(2);
    T_EQ(seen.count.pointers, 1); T_EQ(seen.pointers[0].id, 0); T_EQ(seen.count.marks, 0);

    globals.ClientView(clent, 1, CLIENT_VIEW_GONE);
    apl_run(1);
    T_ASSERT(!apl_seen(0).shown);
    T_EQ(apl_seen(2).count.pointers, 1);
    gi.ViewName = old;
}

/* What does not fit is left out from the end, the marks first: whose pointer it is matters most. */
TEST(wc3_ally_plans, a_tight_frame_drops_marks_first) {
    static uint8_t data[1024];
    uint32_t const pointer = sizeof(peersHeader_t) + sizeof(peerPointer_t), mark = sizeof(peerMark_t);
    peersHeader_t count;

    apl_world();
    FOR_LOOP(i, 12) G_SelectEntity(game.clients + 2, apl_unit(2, 64.0f * i, 0));
    apl_point(2, 10, 10), apl_run(1);
    T_EQ(G_WriteAllyPlans(g_edicts, data, sizeof(data)), pointer + 12 * mark);
    T_EQ(G_WriteAllyPlans(g_edicts, data, pointer + 4 * mark - 1), pointer + 3 * mark);
    memcpy(&count, data, sizeof(count));
    T_EQ(count.pointers, 1); T_EQ(count.marks, 3);
    T_EQ(G_WriteAllyPlans(g_edicts, data, pointer - 1), 0u);
    T_EQ(G_WriteAllyPlans(NULL, data, sizeof(data)), 0u);
}

/* The section lies before the terrain mask, which takes the room that is left. */
TEST(wc3_ally_plans, the_terrain_mask_still_fits_behind_it) {
    static uint8_t data[MAX_GAME_DATAGRAM_SIZE];
    uint16_t header;
    uint32_t alone, both;

    apl_world();
    apl_point(2, 10, 10), apl_run(1);
    G_BlightMarkClientFull(g_edicts);
    both = G_WriteClientDatagram(g_edicts, data, 200);
    memcpy(&header, data, sizeof(header));
    T_ASSERT(header & BZ_GAME_DATAGRAM_PEERS);
    T_ASSERT(header & BZ_GAME_DATAGRAM_TERRAIN_MASK);
    T_ASSERT(both <= 200);
    apl_see(0, false), apl_run(1);
    G_BlightMarkClientFull(g_edicts);
    alone = G_WriteClientDatagram(g_edicts, data, 200);
    memcpy(&header, data, sizeof(header));
    T_ASSERT(!(header & BZ_GAME_DATAGRAM_PEERS));
    T_ASSERT(header & BZ_GAME_DATAGRAM_TERRAIN_MASK);
    T_ASSERT(alone <= 200);
}

/* A row of the mask always goes out, also one of blight in patches, which no run length shortens, and also when the
 * section takes all that the mask's reserve leaves. The reserve lacked the byte that tells how the row is packed. */
TEST(wc3_ally_plans, the_terrain_mask_moves_on_behind_a_full_frame) {
    static uint8_t data[MAX_GAME_DATAGRAM_SIZE];
    uint32_t whole, seed = 1;

    apl_world();
    FOR_LOOP(i, WC3_SELECTION_MAX) G_SelectEntity(game.clients + 2, apl_unit(2, 32.0f * i, 0));
    apl_run(1), apl_point(2, 100, 100), apl_run(1);
    FOR_LOOP(i, level.blight.width * level.blight.height)
        seed = seed * 1103515245u + 12345u, level.blight.cells[i] = seed >> 16 & 1;
    whole = sizeof(peersHeader_t) + sizeof(peerPointer_t) + WC3_SELECTION_MAX * sizeof(peerMark_t);
    for (uint32_t size = whole; size < whole + 8; size++) {
        uint16_t header;
        G_BlightMarkClientFull(g_edicts);
        T_ASSERT(G_WriteClientDatagram(g_edicts, data, size) <= size);
        memcpy(&header, data, sizeof(header));
        T_ASSERT(header & BZ_GAME_DATAGRAM_PEERS);
        T_ASSERT(header & BZ_GAME_DATAGRAM_TERRAIN_MASK);
    }
}

/* A cinematic hides the players' own interface, so it hides the others' too; whoever still plays goes on seeing them. */
TEST(wc3_ally_plans, a_cinematic_shows_nothing) {
    apl_world();
    apl_point(0, 10, 10), apl_point(2, 20, 20), apl_run(1);
    game.clients[0].ps.client_ui_state = CLIENT_UI_CINEMATIC;
    apl_run(1);
    T_ASSERT(!apl_seen(0).shown);
    T_ASSERT(apl_seen(2).shown);
}

/* Views are numbered anew on a map, so nothing of the last one may stay. */
TEST(wc3_ally_plans, a_new_map_forgets_every_plan) {
    apl_world();
    apl_point(2, 10, 10), apl_run(1);
    T_ASSERT(apl_seen(0).shown);
    G_ResetClientViews(), apl_run(1);
    T_ASSERT(!apl_seen(0).shown);
}

#include "t_ally_plans_frame.inc"
#include "t_ally_plans_hand.inc"
#include "t_ally_plans_game.inc"
#endif
