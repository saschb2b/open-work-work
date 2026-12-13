/* Plunder Isle #1008. Recycling starts a fresh guard assignment even after an explicit stop or removal.
 * A gathered unit left alone after a script move only rejoins the gathering when its guard is recycled. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define RG_BOT 2 // Player slot running the idle AI
#define RG_FOOT MAKEFOURCC('h','f','o','o')
#define RG_PAL MAKEFOURCC('H','p','a','l')

static edict_t *rg_begin(uint32_t type) {
    player_t *player = &game.clients[RG_BOT].ps;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[RG_BOT].playerType = kPlayerTypeComputer;
    game.clients[RG_BOT].jass.controller = 1;
    player->number = RG_BOT;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    T_ASSERT(G_BotStart(player, "test_idle.ai", BOT_MELEE));
    G_BotSetCaptainHome(player, 1, -500, 250);
    G_BotSetCaptainHome(player, 2, 300, -500);
    level.started = level.scriptsStarted = true;
    return unit_create(RG_BOT, type, &MAKE(vec2_t, -256, -500), 270);
}

static void rg_end(void) {
    G_BotStop(RG_BOT);
    game.clients[RG_BOT].jass.controller = 0;
    reset_entities();
}

static void rg_walk(edict_t *unit) {
    edict_t const *target = G_GetIssuedOrderTarget(unit);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    T_ASSERT(target);
    if (target) {
        T_FEQ(target->s.origin2.x, 300, 0.1f);
        T_FEQ(target->s.origin2.y, -500, 0.1f);
    }
    T_EQ(ARRAY_COUNT(level.bots[RG_BOT].homing), 1u);
}

static void rg_recycle(edict_t *unit, bool removed, bool defend) {
    uint32_t const ids[] = {851972, 852056, 851972, 851974, 851986};
    uint32_t next = removed ? 1 : 0;
    uint32_t from = level.events.write;
    G_BotRecycleGuardPosition(unit);
    for (uint32_t i = from; i < level.events.write; ++i) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict != unit || (event->type != EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            event->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)) continue;
        if (next == 1 && !defend) ++next;
        T_ASSERT(next < 5);
        if (next < 5) T_EQ((uint32_t)event->value, ids[next]);
        ++next;
    }
    T_EQ(next, 5u);
    rg_walk(unit);
}

TEST(wc3_ai_recycle_guard, stopped_and_removed_footman_lower_defend_and_walk_again) {
    static UnitAbilities_t const abilities = { .abilList = "Adef" };
    edict_t *unit = rg_begin(RG_FOOT);
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\nB;X3;Y2;D0\nC;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\n"
        "C;X1;Y2;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[Adef]\nOrder=defend\nUnorder=undefend\n"));
    unit->data.UnitAbilities = &abilities;
    rg_walk(unit);
    T_ASSERT(unit_issueimmediateorder(unit, "stop"));
    rg_recycle(unit, false, true);
    G_BotRemoveGuardPosition(unit);
    T_EQ(ARRAY_COUNT(level.bots[RG_BOT].homing), 0u);
    rg_recycle(unit, true, true);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    rg_end();
}

static void rg_advance(uint32_t ms) {
    uint32_t end = level.time + ms;
    while (level.time < end) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

static void rg_arrived(float distance) {
    edict_t *unit = rg_begin(RG_PAL);
    rg_advance(4000);
    T_EQ(G_GetIssuedOrderId(unit), 851974u);
    T_ASSERT(unit_issueorder(unit, "move", &MAKE(vec2_t, 300 - distance, -500)));
    rg_advance(11000);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("move"));
    T_EQ(G_GetCurrentOrderId(unit), 0u);
    rg_recycle(unit, false, false);
    rg_advance(1000);
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("AImove"));
    rg_end();
}

TEST(wc3_ai_recycle_guard, arrived_unit_moved_400_away_waits_for_recycle) { rg_arrived(400); }
TEST(wc3_ai_recycle_guard, arrived_unit_moved_900_away_waits_for_recycle) { rg_arrived(900); }
#endif
