#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
void reset_entities(void);
bool run_test_jass_reforged(cstring_t script);

static uint32_t fml_cell(float x, float y) {
    uint32_t cx = G_FowWorldToCellX(x);
    uint32_t cy = G_FowWorldToCellY(y);
    return cy * level.fow.width + cx;
}

/* Overwriting a JASS variable holding an active fogmodifier (as Blizzard.j's
 * CreateFogModifierRectBJ does to bj_lastCreatedFogModifier inside ForForce)
 * must not free the modifier while the FOW system still runs it. */
TEST(wc3_fog_modifier, active_modifiers_survive_jass_variable_overwrite) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    FOR_LOOP(p, 4) G_FowConnectPlayer(p);

    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local rect r = Rect(-128.0, -128.0, 128.0, 128.0)\n"
        "  local fogmodifier m = null\n"
        "  local fogmodifier array junk\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i >= 4\n"
        "    set m = CreateFogModifierRect(Player(i), FOG_OF_WAR_VISIBLE, r, false, false)\n"
        "    call FogModifierStart(m)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  set m = null\n"
        "  set i = 0\n"
        "  loop\n"
        "    exitwhen i >= 16\n"
        "    set junk[i] = CreateFogModifierRect(Player(15), FOG_OF_WAR_MASKED, r, false, false)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"));

    G_FowUpdate();
    uint32_t const idx = fml_cell(0.0f, 0.0f);
    FOR_LOOP(p, 4) {
        T_EQ(level.fow.players[p].explored[idx], 1);
        T_EQ(level.fow.players[p].visible[idx], 1);
    }
}

/* DestroyFogModifier stops visibility and returns the slot to the pool so
 * long-running maps can create and destroy modifiers without exhausting it. */
TEST(wc3_fog_modifier, destroy_stops_modifier_and_reuses_pool_slots) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);

    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local fogmodifier m = null\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i >= 300\n"
        "    set m = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0.0, 0.0, 128.0, false, false)\n"
        "    call FogModifierStart(m)\n"
        "    call DestroyFogModifier(m)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  set m = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 384.0, 0.0, 128.0, false, false)\n"
        "  call FogModifierStart(m)\n"
        "  set m = null\n"
        "endfunction\n"));

    G_FowUpdate();
    uint32_t const destroyed_idx = fml_cell(0.0f, 0.0f);
    uint32_t const live_idx = fml_cell(384.0f, 0.0f); /* one-tile circles light the 2x2 tiles at their corner */
    T_EQ(level.fow.players[0].explored[destroyed_idx], 1);
    T_EQ(level.fow.players[0].visible[destroyed_idx], 0);
    T_EQ(level.fow.players[0].explored[live_idx], 1);
    T_EQ(level.fow.players[0].visible[live_idx], 1);
}
#endif
