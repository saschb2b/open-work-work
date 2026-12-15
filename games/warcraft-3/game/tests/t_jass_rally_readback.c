#ifdef BZ_TESTS
#include "t_utils.h"

static char const rally_readback_script[] =
    "globals\n"
    "    unit barracks = null\n"
    "    unit footman = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "    set barracks = CreateUnit(Player(0), 'hbar', -320.0, -256.0, 0.0)\n"
    "    set footman = CreateUnit(Player(0), 'hfoo', 384.0, -128.0, 0.0)\n"
    "endfunction\n"
    "function CheckDefaultRally takes nothing returns nothing\n"
    "    local location p = GetUnitRallyPoint(barracks)\n"
    "    call BJassAssert(GetUnitRallyUnit(barracks) == barracks, \"untouched rally targets the producer\")\n"
    "    call BJassAssert(GetLocationX(p) == 0.0 and GetLocationY(p) == 0.0, \"untouched rally point is the origin\")\n"
    "    call RemoveLocation(p)\n"
    "endfunction\n"
    "function CheckPointRally takes nothing returns nothing\n"
    "    local location p = GetUnitRallyPoint(barracks)\n"
    "    call BJassAssert(GetUnitRallyUnit(barracks) == null, \"ground rally has no target unit\")\n"
    "    call BJassAssert(GetLocationX(p) == 512.0 and GetLocationY(p) == 256.0, \"ground rally keeps the click\")\n"
    "    call BJassAssert(GetUnitCurrentOrder(barracks) == 0, \"ground rally leaves the producer idle\")\n"
    "    call RemoveLocation(p)\n"
    "endfunction\n"
    "function CheckUnitRally takes nothing returns nothing\n"
    "    local location p = GetUnitRallyPoint(barracks)\n"
    "    call BJassAssert(GetUnitRallyUnit(barracks) == footman, \"unit rally keeps the clicked unit\")\n"
    "    call BJassAssert(GetLocationX(p) == GetUnitX(footman) and GetLocationY(p) == GetUnitY(footman), \"unit rally follows the unit\")\n"
    "    call RemoveLocation(p)\n"
    "    call SetUnitX(footman, 416.0)\n"
    "    set p = GetUnitRallyPoint(barracks)\n"
    "    call BJassAssert(GetLocationX(p) == 416.0 and GetLocationY(p) == GetUnitY(footman), \"unit rally follows after a move\")\n"
    "    call RemoveLocation(p)\n"
    "endfunction\n"
    "function CheckMove takes nothing returns nothing\n"
    "    call BJassAssert(GetUnitCurrentOrder(footman) == OrderId(\"smart\"), \"ordinary Smart movement still has an order\")\n"
    "endfunction\n";

static edict_t *rally_readback_find(uint32_t class_id) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id) return ent;
    return NULL;
}

static edict_t *rally_readback_setup(void) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    setup_test_world();
    T_ASSERT(run_test_jass(rally_readback_script));
    edict_t *barracks = rally_readback_find(MAKEFOURCC('h','b','a','r'));
    T_NOT_NULL(barracks);
    if (barracks) barracks->data.UnitProfile = &profile;
    return barracks;
}

static void rally_readback_check(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static edict_t *rally_readback_select(edict_t *barracks) {
    edict_t *clent = &g_edicts[0];
    gameClient_t *client = &game.clients[0];
    clent->inuse = true;
    clent->client = client;
    client->connected = true;
    client->ps.number = 0;
    G_SelectEntity(client, barracks);
    return clent;
}

TEST(wc3_jass_rally_readback, fresh_producer_has_self_widget_at_zero_point) {
    if (rally_readback_setup()) rally_readback_check("CheckDefaultRally");
}

TEST(wc3_jass_rally_readback, ground_rally_preserves_the_issued_order_without_a_script_current_order) {
    edict_t *barracks = rally_readback_setup();
    if (!barracks) return;
    edict_t *clent = rally_readback_select(barracks);
    uint32_t const first = level.events.write;
    G_ClientCommand(clent, 3, (cstring_t[]){ "smartpoint", "512", "256" });
    uint32_t const smart = G_OrderId("smart");
    T_EQ(G_GetCurrentOrderId(barracks), smart);
    uint32_t issued = 0;
    for (uint32_t i = first; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER && (uint32_t)event->value == smart) issued++;
    }
    T_EQ(issued, 1u);
    rally_readback_check("CheckPointRally");
}

TEST(wc3_jass_rally_readback, unit_rally_tracks_target_and_ordinary_smart_keeps_its_order) {
    edict_t *barracks = rally_readback_setup();
    edict_t *footman = rally_readback_find(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(footman);
    if (!barracks || !footman) return;

    edict_t *clent = rally_readback_select(barracks);
    char number[16];
    snprintf(number, sizeof(number), "%u", (unsigned)footman->s.number);
    G_ClientCommand(clent, 2, (cstring_t[]){ "smart", number });
    rally_readback_check("CheckUnitRally");

    T_ASSERT(unit_issueorder(footman, "smart", &MAKE(vec2_t, .x = 640, .y = 512)));
    rally_readback_check("CheckMove");
}
#endif
