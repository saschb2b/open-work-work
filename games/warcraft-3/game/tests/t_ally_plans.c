#ifdef BZ_TESTS
/*
 * t_ally_plans.c — Ally Plans (docs/games/warcraft-3/ally-plans.md), an option beyond 1.29.2, which shows nothing of
 * another player's screen: who turns it on sees its allies' pointers, what each is about to order there and what each
 * has selected. The tests read what a machine is sent, the BZ_GAME_DATAGRAM_PEERS section of its game datagram; what
 * the client makes of it is tests/test_net_peers.c's.
 */
#include "t_quick_cast.h"
#include "t_utils.h"
#include "common/cursor.h"
#include "common/game_datagram.h"
#include "common/peers.h"
#include "common/video_options.h"
#include "player/ally_plans.h"
#include "units/unit_model.h"

#define APL_BARRACKS MAKEFOURCC('h','b','a','r')
#define APL_ART "TestUI\\Textures\\solid_white.blp" // the fixture's icon of every command (CommandFunc.txt)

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

static void apl_choose(uint32_t player, cstring_t choice) {
    G_ClientCommand(g_edicts + player, 3, (cstring_t[]){ "userinfo", "cl_ally_plans", choice });
}

static void apl_point(uint32_t player, int16_t x, int16_t y) {
    globals.ClientInput(g_edicts + player, &(inputCmd_t){ .action = BZ_INPUT_POINTER, .pointer = { true, x, y } });
}

/* The pointer left the world: it is over the HUD, or the window lost its focus. */
static void apl_leave(uint32_t player) {
    globals.ClientInput(g_edicts + player, &(inputCmd_t){ .action = BZ_INPUT_POINTER });
}

static void apl_run(uint32_t ticks) { FOR_LOOP(i, ticks) G_RunClients(); }

/* Players 0 and 2 are allies who share their sight and 1 is their enemy. All three chose to see everything, which their
 * clients say before begin. */
static void apl_players(void) {
    static char names[][4] = { "Ann", "Bob", "Cem" };
    memset(level.alliances, 0, sizeof(level.alliances));
    level.alliances[0][2] = level.alliances[2][0] = 1u << ALLIANCE_PASSIVE | 1u << ALLIANCE_SHARED_VISION;
    FOR_LOOP(i, 3) {
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        game.clients[i].ps.name = names[i], game.clients[i].ps.color = i, game.clients[i].connected = false;
        game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0, game.clients[i].jass.removed = false;
        apl_choose(i, "2");
        game.clients[i].connected = true;
    }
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

/* Options, Interface, in the main menu and in a game: off until the player turns it on, since retail has none of it. */
TEST(wc3_ally_plans, the_option_is_off_by_default) {
    optionsRow_t const *row = NULL;
    FOR_LOOP(i, GAMEPLAY_ROW_COUNT) if (!strcmp(gameplay_rows[i].cvar, "cl_ally_plans")) row = &gameplay_rows[i];
    T_NOT_NULL(row);
    if (!row) return;
    T_STREQ(row->label, "Ally Plans:");
    T_EQ(row->count, 3);
    T_EQ(row->items[row->fallback].value, ALLY_PLANS_OFF);
    T_EQ(row->items[1].value, ALLY_PLANS_CURSORS);
    T_EQ(row->items[2].value, ALLY_PLANS_ALL);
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

/* The option is what its own player sees. An ally who keeps it off sees nothing and is seen all the same, pointer,
 * order and selection: whoever wants to see plans has nobody to talk into it first. */
TEST(wc3_ally_plans, one_player_turning_it_on_is_enough) {
    FOR_LOOP(i, 2) {
        uint32_t const off = i * 2, on = 2 - off;
        aplSeen_t seen;
        apl_world();
        apl_choose(off, "0");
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

/* An ally may start to watch at any time: what is armed already shows whole, a command, a spell with its area and a
 * structure in hand alike, and what was armed and cancelled unwatched does not come back. */
TEST(wc3_ally_plans, an_order_armed_before_somebody_watches_shows_whole) {
    qcWorld_t w = qc_begin("300", false);
    aplSeen_t seen;

    T_ASSERT(G_TestPushAbilityConfig("[Aclf]\nArt=" APL_ART "\n"));
    apl_players(), apl_choose(2, "0");
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "Aclf" });
    apl_run(3);
    T_ASSERT(!apl_seen(2).shown);
    apl_choose(2, "2"), apl_run(1), apl_point(0, 100, 100), apl_run(1);
    seen = apl_seen(2);
    T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
    T_EQ(seen.pointers[0].area_radius, 300);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);
    apl_choose(2, "0"), apl_run(1);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "CmdCancel" });
    apl_choose(2, "2"), apl_run(1), apl_point(0, 100, 100), apl_run(1);
    seen = apl_seen(2);
    T_EQ(seen.pointers[0].icon, 0); T_EQ(seen.pointers[0].area, 0); T_EQ(seen.pointers[0].area_radius, 0);
    G_TestPopAbilityConfig();
    qc_end(&w);

    apl_world(), apl_choose(0, "0");
    apl_builder(), apl_run(3);
    apl_choose(0, "1"), apl_run(1), apl_point(2, 300, 200), apl_run(1);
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

static bool apl_asked(uint32_t player) {
    return game.clients[player].ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS] & CURSOR_INPUT_REPORT;
}

/* A client reports its pointer only while the game asks (CURSOR_INPUT_REPORT), so nobody pays for what nobody sees. The
 * asking follows who watches, not who has the option on. */
TEST(wc3_ally_plans, only_a_watched_pointer_is_asked_for) {
    apl_world(), apl_run(1);
    T_ASSERT(apl_asked(0)); T_ASSERT(!apl_asked(1)); T_ASSERT(apl_asked(2));
    apl_choose(2, "0"), apl_run(1);
    T_ASSERT(!apl_asked(0)); T_ASSERT(!apl_asked(1)); T_ASSERT(apl_asked(2));
    apl_choose(0, "0"), apl_run(1);
    FOR_LOOP(i, 3) T_ASSERT(!apl_asked(i));
}

/* A pointer that rests points at nothing any more: after four seconds it fades within one, and it is back at once when
 * it moves. Its client tells the same place again every second, which is no move. Over the HUD it fades sooner. */
TEST(wc3_ally_plans, a_pointer_at_rest_fades_and_comes_back) {
    uint8_t alpha;
    apl_world();
    apl_point(2, 100, 100), apl_run(39);
    T_EQ(apl_seen(0).pointers[0].alpha, 255);
    apl_point(2, 100, 100), apl_run(5);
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

/* In a pause players show each other the plan: a resting pointer stays, a moved one is seen, and when somebody turns the
 * option on then, its allies are asked for their pointers although no frame runs. */
TEST(wc3_ally_plans, a_paused_game_goes_on_showing_plans) {
    apl_world();
    apl_point(2, 100, 100), apl_run(1);
    FOR_LOOP(i, 100) globals.PausedFrame(FRAMETIME);
    T_EQ(apl_seen(0).pointers[0].alpha, 255);
    apl_point(2, 300, 100), globals.PausedFrame(FRAMETIME);
    T_EQ(apl_seen(0).pointers[0].x, 300);
    apl_choose(0, "0"), globals.PausedFrame(FRAMETIME);
    T_ASSERT(!apl_seen(0).shown);
    T_ASSERT(!apl_asked(2)); T_ASSERT(apl_asked(0));
    apl_choose(0, "2"), globals.PausedFrame(FRAMETIME);
    T_ASSERT(apl_asked(2)); T_ASSERT(apl_asked(0));
}

/* The Attack button pressed and not yet clicked anywhere: the pointer aims and carries the button's icon, and does not
 * fade while the player thinks about it. */
TEST(wc3_ally_plans, an_armed_command_shows_until_it_is_cancelled) {
    aplSeen_t seen;
    apl_world();
    G_SelectEntity(game.clients + 2, apl_unit(2, 0, 0));
    apl_point(2, 100, 100);
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "button", "CmdAttack" });
    apl_run(80);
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

/* Cloud with its area: the ally sees the circle the caster's own pointer carries, until the spell is cancelled. */
TEST(wc3_ally_plans, a_spell_shows_its_icon_and_its_area) {
    qcWorld_t w = qc_begin("300", false);
    aplSeen_t seen;

    T_ASSERT(G_TestPushAbilityConfig("[Aclf]\nArt=" APL_ART "\n"));
    apl_players();
    apl_point(0, 100, 100);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "Aclf" });
    apl_run(1);
    seen = apl_seen(2);
    T_EQ(seen.pointers[0].area_radius, 300);
    T_NE(seen.pointers[0].area, 0);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "CmdCancel" });
    apl_run(1);
    seen = apl_seen(2);
    T_EQ(seen.count.pointers, 1);
    T_EQ(seen.pointers[0].icon, 0); T_EQ(seen.pointers[0].area, 0); T_EQ(seen.pointers[0].area_radius, 0);
    G_TestPopAbilityConfig();
    qc_end(&w);
}

/* An item that has to be aimed shows the item, which is what its player clicked, not the spell it casts. */
TEST(wc3_ally_plans, an_item_shows_its_own_icon) {
    static char const abilities[] =
        "ID;PWXL;N;E\nB;X8;Y3;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
        "C;X7;K\"DataA1\"\nC;X8;K\"DataC1\"\n"
        "C;X1;Y2;K\"Aclf\"\nC;X2;K\"Aclf\"\nC;X3;K1\nC;X4;K\"vuln,invu,structure\"\nC;X5;K1000\nC;X6;K300\n"
        "C;X1;Y3;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X7;K6\nC;X8;K1\nE\n"; /* six slots, whose items can be used */
    static UnitAbilities_t const pack = { .abilList = "AInv" };
    static ItemData_t const cloud = { .abilList = "Aclf", .uses = 2 };
    slkTestData_t *rows = parse_slk_string(abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *hero, *item;
    aplSeen_t seen;

    T_ASSERT(G_TestPushAbilityConfig("[Aclf]\nOrder=cloudoffog\nArt=" APL_ART "\n[stwp]\nArt=TestUI\\Textures\\checker.blp\n"));
    apl_world();
    hero = apl_unit(2, 0, 0), hero->data.UnitAbilities = &pack;
    item = alloc_test_unit(MAKEFOURCC('s','t','w','p'), 0, 0);
    item->targtype = TARG_ITEM, item->data.ItemData = &cloud;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1, G_GetItem(item)->in_world = true, G_GetItem(item)->charges = 2;
    T_ASSERT(G_AddItemToSlot(hero, item, 0));
    G_SelectEntity(game.clients + 2, hero);
    apl_point(2, 100, 100);
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "inventory", "0" });
    T_EQ(game.clients[2].menu.ability_item, item);
    apl_run(1);
    seen = apl_seen(0);
    T_STREQ(apl_image(seen.pointers[0].icon), "TestUI\\Textures\\checker.blp");
    T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
    T_EQ(seen.pointers[0].area_radius, 300);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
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

    /* Cursors alone: one sees no selections, and is seen as before. */
    apl_choose(0, "1"), apl_point(2, 10, 10), apl_run(1);
    T_EQ(apl_seen(0).count.pointers, 1);
    T_EQ(apl_seen(0).count.marks, 0);
    T_EQ(apl_seen(2).count.marks, 1);
}

static cstring_t apl_view_name(edict_t *ent, int32_t view) { (void)ent; return view == 1 ? "Guest" : NULL; }

/* Two machines on one player, as in a co-op campaign: each has its own pointer and selection and sees the other's, under
 * the name of the person at it. Both leave the game's records when the machine does. */
TEST(wc3_ally_plans, two_machines_of_one_player_see_each_other) {
    __typeof__(gi.ViewName) old = gi.ViewName;
    edict_t *pick, *clent = g_edicts;
    aplSeen_t seen;

    apl_world();
    gi.ViewName = apl_view_name;
    pick = apl_unit(0, 64, 64);
    globals.ClientView(clent, 1, CLIENT_VIEW_ENTER);
    apl_choose(0, "2"), apl_point(0, 500, 500), G_SelectEntity(clent->client, pick);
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
    apl_choose(0, "0"), apl_run(1);
    G_BlightMarkClientFull(g_edicts);
    alone = G_WriteClientDatagram(g_edicts, data, 200);
    memcpy(&header, data, sizeof(header));
    T_ASSERT(!(header & BZ_GAME_DATAGRAM_PEERS));
    T_ASSERT(header & BZ_GAME_DATAGRAM_TERRAIN_MASK);
    T_ASSERT(alone <= 200);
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
#endif
