#ifdef BZ_TESTS
#include "t_utils.h"

static char const sbm_ability[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\n"
    "C;Y2;X1;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K1\nC;X4;K65\nE\n";
static color32_t const sbm_blue = {64, 64, 255, 255};

/* Test capture of the viewer's Holy Light command, its cooldown payload, and the refusal text. */
static struct {
    uint32_t writes, art, hotkey, flags, viewer;
    uiCommandButton_t cooldown;
    color32_t color;
    bool refused;
} sbm_card;

/* Identify the Holy Light texture among the card's media. */
static int sbm_image(cstring_t path) {
    return path && strstr(path, "BTNHolyBolt.blp") ? 1 : 3;
}

static void sbm_write(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME || !data) return;
    uiFrame_t const *frame = data;
    if (frame->text && !strcmp(frame->text, "Not enough mana.")) sbm_card.refused = true;
    if (frame->flags.type != FT_COMMANDBUTTON || !frame->onclick || strcmp(frame->onclick, "button AHhb")) return;
    sbm_card.writes++;
    sbm_card.art = frame->tex.index;
    sbm_card.hotkey = frame->hotkey;
    sbm_card.flags = frame->flagsvalue;
    sbm_card.viewer = ui_current_client ? ui_current_client->ps.number : MAX_PLAYERS;
    sbm_card.color = frame->color;
    if (frame->buffer.size == sizeof(sbm_card.cooldown))
        memcpy(&sbm_card.cooldown, frame->buffer.data, sizeof(sbm_card.cooldown));
}

static void sbm_unicast(edict_t *ent) { (void)ent; }
static bool sbm_color_is(color32_t color) { return !memcmp(&sbm_card.color, &color, sizeof(color)); }

/* Run the real per-frame refresh so a mana change has to reach an already published card. */
static void sbm_frame(void) {
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* Match input-cooldown.j's Holy Light button, viewed from a player with shared control. */
TEST(wc3_spell_button_mana, shared_paladin_crosses_mana_cost_without_resetting_cooldown) {
    uint32_t const light = MAKEFOURCC('A','H','h','b');
    slkTestData_t *rows = parse_slk_string(sbm_ability), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *viewer = G_GetPlayerEntityByNumber(1);
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    gameClient_t *owner = &game.clients[0];
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;

    setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    T_ASSERT(G_TestPushAbilityConfig("[AHhb]\nArt=Icons\\BTNHolyBolt.blp\nButtonpos=0,2\nHotkey=T\n"));
    gi.Write = sbm_write;
    gi.unicast = sbm_unicast;
    game_test_media.ImageIndex = sbm_image;
    G_SetClientConnected(viewer, true);
    G_SetPlayerAlliance(&viewer->client->ps, &owner->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&owner->ps, &viewer->client->ps, ALLIANCE_SHARED_CONTROL, true);
    G_SetPlayerAlliance(&owner->ps, &viewer->client->ps, ALLIANCE_SHARED_VISION, true);
    hero->s.player = owner->ps.number;
    hero->svflags |= SVF_MONSTER;
    hero->mana.value = 65.0f;
    hero->mana.max_value = 100.0f;
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = light, .level = 1);
    G_SelectEntity(viewer->client, hero);
    UI_SeedInfoPanelCache(viewer, (edict_t *[]){ hero }, 1);
    T_ASSERT(G_UnitCanControl(viewer->client, hero));
    level.started = level.scriptsStarted = true;
    level.time = 1000;
    S_SpellStartCooldownDuration(hero, light, 5.0f);

    memset(&sbm_card, 0, sizeof(sbm_card));
    Get_Commands_f(viewer);
    T_EQ(sbm_card.art, 1);
    T_ASSERT(sbm_color_is(COLOR32_WHITE));
    T_EQ(sbm_card.hotkey, 'T');
    T_ASSERT(sbm_card.flags & UIFLAG_RADIAL_SHADE);
    uint32_t const end = sbm_card.cooldown.radialEndTime;
    T_EQ(end, 6000);

    hero->mana.value = 0.0f;
    sbm_card.writes = 0;
    sbm_frame();
    T_EQ(sbm_card.writes, 1);
    T_EQ(sbm_card.art, 1);
    T_ASSERT(sbm_color_is(sbm_blue));
    T_EQ(sbm_card.viewer, viewer->client->ps.number);
    T_EQ(sbm_card.hotkey, 'T');
    T_EQ(sbm_card.cooldown.radialEndTime, end);
    T_ASSERT(sbm_card.flags & UIFLAG_RADIAL_SHADE);

    hero->mana.value = 1.0f;
    sbm_card.writes = 0;
    sbm_frame();
    T_EQ(sbm_card.writes, 0);

    S_SpellEndCooldown(hero, light);
    sbm_frame();
    T_ASSERT(sbm_color_is(sbm_blue));
    T_ASSERT(!(sbm_card.flags & UIFLAG_RADIAL_SHADE));
    G_ClientCommand(viewer, 2, (cstring_t[]){ "button", "AHhb" });
    T_ASSERT(sbm_card.refused);
    T_NULL(viewer->client->menu.on_entity_selected);

    hero->mana.value = 65.0f;
    sbm_card.writes = 0;
    sbm_frame();
    T_EQ(sbm_card.writes, 1);
    T_ASSERT(sbm_color_is(COLOR32_WHITE));
    T_ASSERT(S_SpellSetUnitCost(hero, light, 1, 66));
    sbm_frame();
    T_ASSERT(sbm_color_is(sbm_blue));
    T_ASSERT(S_SpellSetUnitCost(hero, light, 1, 65));
    sbm_frame();
    T_ASSERT(sbm_color_is(COLOR32_WHITE));
    G_ClientCommand(viewer, 2, (cstring_t[]){ "button", "AHhb" });
    T_NOT_NULL(viewer->client->menu.on_entity_selected);

    G_SetClientConnected(viewer, false);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.ImageIndex = old_image;
    G_TestPopAbilityConfig();
    reset_entities();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(old);
    free_slk_rows(rows);
}
#endif
