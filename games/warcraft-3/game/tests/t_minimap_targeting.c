#ifdef BZ_TESTS
/* Minimap clicks while an order waits for its target (#2901), measured in 1.29.2
 * (docs/games/warcraft-3/minimap-clicks.md): the left button gives the target, the right one moves the view and
 * keeps the targeting, and while a building is placed both move the view. */
#include "t_utils.h"
#include "../g_local.h"
#include "../g_minimap_markers.h"
#include "../hud/hud_local.h"
#include "../skills/s_skills.h"
#include "games/warcraft-3/common/cursor.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

static edict_t *mmt_unit;

/* Player 0 with one selected Footman-shaped worker. */
static edict_t *mmt_setup(void) {
    static UnitAbilities_t const abilities = { .abilList = "Ahar,Arep" };
    edict_t *clent = &g_edicts[0];
    reset_entities(), setup_test_world(), level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    clent->client->ps.number = 0;
    memset(&clent->client->menu, 0, sizeof(clent->client->menu));
    mmt_unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    mmt_unit->svflags |= SVF_MONSTER, mmt_unit->targtype = TARG_GROUND;
    mmt_unit->health.value = mmt_unit->health.max_value = 400;
    mmt_unit->data.UnitAbilities = &abilities;
    G_SelectEntity(clent->client, mmt_unit);
    return clent;
}

static uint32_t mmt_flags(edict_t *clent) {
    UI_UpdateCursorPresentation(clent->client);
    return clent->client->ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS];
}

static bool mmt_targeting(edict_t *clent) {
    return clent->client->menu.on_entity_selected || clent->client->menu.on_location_selected;
}

/* The right button on the minimap at 300, 200, and whether the view went there. */
static bool mmt_looks(edict_t *clent) {
    vec2_t const at = { 300, 200 }, want = G_ClampCameraPosition(clent->client, &at);
    clent->client->camera.state.position = (vec2_t){ -777, -777 };
    G_ClientCommand(clent, 4, (cstring_t[]){ "smartpoint", "300", "200", "minimap" });
    vec2_t const got = clent->client->camera.state.position;
    return fabsf(got.x - want.x) < 0.01f && fabsf(got.y - want.y) < 0.01f;
}

TEST(wc3_minimap_targeting, move_attack_and_patrol_take_the_left_click) {
    static cstring_t const commands[] = { STR_CmdMove, STR_CmdAttack, STR_CmdPatrol };
    FOR_LOOP(i, sizeof(commands) / sizeof(*commands)) {
        edict_t *clent = mmt_setup();
        T_EQ(mmt_flags(clent), 0u);
        G_ClientCommand(clent, 2, (cstring_t[]){ "button", commands[i] });
        T_ASSERT(mmt_targeting(clent));
        T_ASSERT(mmt_flags(clent) & CURSOR_INPUT_MINIMAP_POINT);
    }
}

TEST(wc3_minimap_targeting, the_right_click_moves_the_view_and_keeps_the_targeting) {
    static cstring_t const commands[] = { STR_CmdMove, STR_CmdAttack, STR_CmdPatrol, "Ahar" };
    FOR_LOOP(i, sizeof(commands) / sizeof(*commands)) {
        edict_t *clent = mmt_setup();
        G_ClientCommand(clent, 2, (cstring_t[]){ "button", commands[i] });
        T_ASSERT(mmt_targeting(clent));
        FOR_LOOP(again, 2) T_ASSERT(mmt_looks(clent));
        T_ASSERT(mmt_targeting(clent));
        /* In the world the same button still cancels, and gives no order. */
        G_ClientCommand(clent, 3, (cstring_t[]){ "smartpoint", "300", "200" });
        T_ASSERT(!mmt_targeting(clent));
        T_EQ(G_GetCurrentOrderId(mmt_unit), 0u);
    }
}

TEST(wc3_minimap_targeting, without_a_target_mode_the_right_click_is_an_order) {
    edict_t *clent = mmt_setup();
    T_ASSERT(!mmt_looks(clent));
}

TEST(wc3_minimap_targeting, placing_a_building_moves_the_view_with_both_buttons) {
    edict_t *clent = mmt_setup();
    clent->client->menu.on_location_selected = build_menu_send_builder;
    T_ASSERT(!(mmt_flags(clent) & CURSOR_INPUT_MINIMAP_POINT));
    /* Nor has it the target pointer: 1.29.2 shows the building alone, and over the HUD the hand (#2769). */
    T_EQ(clent->client->ps.stats[UI_PLAYERSTAT_CURSOR_INTERACTION], WC3_POINTER_IDLE);
    T_ASSERT(mmt_looks(clent));
    T_ASSERT(clent->client->menu.on_location_selected == build_menu_send_builder);
}

/* Repair and Gather want a unit: 1.29.2 names what they need, leaves the view and keeps the cursor. */
TEST(wc3_minimap_targeting, a_left_click_for_a_unit_only_command_keeps_it_waiting) {
    static cstring_t const commands[] = { "Ahar", "Arep" };
    FOR_LOOP(i, sizeof(commands) / sizeof(*commands)) {
        edict_t *clent = mmt_setup();
        G_ClientCommand(clent, 2, (cstring_t[]){ "button", commands[i] });
        T_ASSERT(mmt_flags(clent) & CURSOR_INPUT_MINIMAP_POINT);
        T_ASSERT(clent->client->menu.on_location_selected != NULL);
        T_ASSERT(!(mmt_flags(clent) & CURSOR_INPUT_LOCATION_POINT));
        G_ClientCommand(clent, 3, (cstring_t[]){ "point", "300", "200" });
        T_ASSERT(mmt_targeting(clent));
        T_EQ(G_GetCurrentOrderId(mmt_unit), 0u);
    }
}
#endif
