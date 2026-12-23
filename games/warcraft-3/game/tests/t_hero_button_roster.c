#ifdef BZ_TESTS
/* Which Heroes have a button at the left edge, at which place, and what a click on it or F1-F7 does (#3046, #3047).
 * Measured 2026-12-19 in 1.29.2 with tools/parity/probes/input-hero-buttons.j, input-hero-shared.j and
 * input-hero-given.j; docs/games/warcraft-3/unit-shortcuts.md#hero-roster has the results. We drew a button for every
 * Hero, dropped the one hidden with ShowUnit, and kept number and bars on a dead one's. */
#include "t_utils.h"

#define HBR_HEROES 12 // Heroes one test makes at most
#define HBR_STRIDE 0.0500f // UI units; from one button to the next
#define HBR_SPLIT MAKEFOURCC('A','N','e','f') // Storm, Earth, and Fire

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

/* One place of the column as the layout shows it: the Hero its command names (0 on a button that takes no click) and
 * what is drawn with it. */
typedef struct {
    bool button, bars, number;
    uint32_t hero;
} hbrPlace_t;

/* A transport's hold and the split with the order of its three elementals. */
static char const hbr_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
    "C;Y2;X1;K\"Sch3\"\nC;X2;K\"Acar\"\nC;X3;K1\nC;X4;K8\n"
    "C;Y3;X1;K\"ANef\"\nC;X2;K\"ANef\"\nC;X3;K1\nC;X4;K\"npn1,npn2,npn3\"\nE\n";
static hbrPlace_t hbr_places[HBR_HEROES];
static edict_t *hbr_clent, *hbr_heroes[HBR_HEROES];
static uint32_t hbr_count;
static UnitProfile_t hbr_profile;

static int hbr_image(cstring_t name) { return name && *name; }
static int hbr_font(cstring_t name, uint32_t size) { return (void)size, name && *name; }
static void hbr_unicast(edict_t *ent) { (void)ent; }

/* The number belongs to its button, which is written before it. */
static void hbr_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    static uint32_t button, button_row;
    if (type != PF_UIFRAME || !frame) return;
    if (frame->flags.type == FT_TEXT && frame->parent == button) {
        hbr_places[button_row].number = true;
        return;
    }
    float const y = -(float)frame->points.y[FPP_MIN].offset / UI_FRAMEPOINT_SCALE;
    int32_t const row = (int32_t)((y - 0.02625f + 0.0001f) / HBR_STRIDE);
    if (row < 0 || row >= HBR_HEROES) return;
    hbrPlace_t *place = &hbr_places[row];
    if (frame->flags.type == FT_COMMANDBUTTON && frame->flagsvalue & UIFLAG_GAMEPAD_STATUS_ICON) {
        button = frame->number, button_row = row;
        place->button = true;
        if (frame->onclick) sscanf(frame->onclick, "herobutton %u", &place->hero);
    }
    if (frame->flags.type == FT_SIMPLESTATUSBAR) place->bars = true;
}

static void hbr_draw(void) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    memset(hbr_places, 0, sizeof(hbr_places));
    gi.Write = hbr_write, gi.unicast = hbr_unicast;
    game_test_media.ImageIndex = hbr_image, game_test_media.FontIndex = hbr_font;
    UI_WriteUnitShortcutLayer(hbr_clent);
    gi.Write = old_write, gi.unicast = old_unicast;
    game_test_media.ImageIndex = old_image, game_test_media.FontIndex = old_font;
    G_ClearUnitShortcutVitals(hbr_clent->client);
}

/* A Hero with one point to spend, so a live one's button shows the number. */
static edict_t *hbr_hero(uint32_t player) {
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 64.0f + 64.0f * hbr_count, 64.0f);
    hbr_profile = *hero->data.UnitProfile;
    hbr_profile.art = "TestUI\\Textures\\solid_white.blp";
    hero->data.UnitProfile = &hbr_profile;
    hero->svflags |= SVF_MONSTER, hero->s.player = player;
    hero->unit_state->hero.skillpoints = 1;
    hero->spawn_time = G_Time();
    return hbr_heroes[hbr_count++] = hero;
}

/* Player 0 watches; player 1 is his ally and shares what `grant` says. */
static void hbr_begin(uint32_t grant) {
    reset_entities(), setup_test_world();
    hbr_count = 0;
    hbr_clent = &g_edicts[0];
    hbr_clent->client->connected = false;
    level.time = 100000;
    level.alliances[0][1] = 1u << ALLIANCE_PASSIVE;
    level.alliances[1][0] = 1u << ALLIANCE_PASSIVE | grant;
}

static void hbr_end(void) {
    level.alliances[0][1] = level.alliances[1][0] = 0;
    FOR_LOOP(i, game.max_clients) game.clients[i].shortcuts.reserved_heroes = 0;
    reset_entities(), setup_test_world();
}

/* The places from the top, as indices into hbr_heroes; -1 is an empty place and the rest of the column is empty. */
static void hbr_expect(int32_t const *want, uint32_t count) {
    hbr_draw();
    FOR_LOOP(i, HBR_HEROES) {
        int32_t const hero = i < count ? want[i] : -1;
        T_EQ(hbr_places[i].button, hero >= 0);
        T_EQ(hbr_places[i].hero, hero >= 0 ? hbr_heroes[hero]->s.number : 0);
        T_EQ(hbr_places[i].bars, hero >= 0);
        T_EQ(hbr_places[i].number, hero >= 0);
    }
}
#define HBR_EXPECT(...) hbr_expect((int32_t const[]){ __VA_ARGS__ }, sizeof((int32_t const[]){ __VA_ARGS__ }) / sizeof(int32_t))

static void hbr_click(edict_t *hero) { G_ActivateHeroButton(hbr_clent, hero->s.number); }

static void hbr_double_click(edict_t *hero) { level.time += 1000, hbr_click(hero), level.time += 100, hbr_click(hero); }

static uint32_t hbr_selected(void) {
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && G_IsEntitySelected(hbr_clent->client, ent)) count++;
    return count;
}

static void hbr_camera(float x, float y) {
    hbr_clent->client->camera.state.position = hbr_clent->client->camera.old_state.position = (vec2_t){ x, y };
}

static void hbr_expect_camera(float x, float y) {
    T_FEQ(hbr_clent->client->camera.state.position.x, x, 0.001f);
    T_FEQ(hbr_clent->client->camera.state.position.y, y, 0.001f);
}

/* A click, a double click and the F-key of a Hero who does not answer change neither selection nor camera. */
static void hbr_expect_no_answer(edict_t *hero, uint32_t key) {
    edict_t *other = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 512.0f, 512.0f);
    other->svflags |= SVF_MONSTER, other->s.player = 0;
    G_SelectEntity(hbr_clent->client, other);
    hbr_camera(96.0f, 128.0f);
    hbr_double_click(hero);
    level.time += 1000, G_ActivateHeroKey(hbr_clent, key), level.time += 100, G_ActivateHeroKey(hbr_clent, key);
    T_ASSERT(G_IsEntitySelected(hbr_clent->client, other));
    T_EQ(hbr_selected(), 1);
    hbr_expect_camera(96.0f, 128.0f);
}

TEST(wc3_hero_button_roster, seven_buttons_and_the_eighth_hero_waits_for_a_place) {
    hbr_begin(0);
    FOR_LOOP(i, 9) hbr_hero(0);
    HBR_EXPECT(0, 1, 2, 3, 4, 5, 6);
    level.time += 1000, G_ActivateHeroKey(hbr_clent, 6);
    T_ASSERT(G_IsEntitySelected(hbr_clent->client, hbr_heroes[6]));
    G_FreeEdict(hbr_heroes[2]);
    HBR_EXPECT(0, 1, 3, 4, 5, 6, 7);
    level.time += 1000, G_ActivateHeroKey(hbr_clent, 6);
    T_ASSERT(G_IsEntitySelected(hbr_clent->client, hbr_heroes[7]));
    hbr_end();
}

/* ShowUnit(false), by the native: the button, the number and the bars stay, and nobody answers it. */
TEST(wc3_hero_button_roster, a_hidden_hero_keeps_his_button_which_selects_nobody) {
    hbr_begin(0);
    FOR_LOOP(i, 3) hbr_hero(0);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 900.0, 900.0, 0.0)\n"
        "  call ShowUnit(u, false)\n"
        "endfunction\n"));
    edict_t *hidden = NULL;
    FILTER_EDICTS(ent, ent->inuse && G_UnitHasFlag(ent, UNIT_FLAG_SCRIPT_HIDDEN)) hidden = ent;
    T_NOT_NULL(hidden);
    if (!hidden) return;
    hidden->data.UnitProfile = &hbr_profile, hidden->unit_state->hero.skillpoints = 1;
    hbr_heroes[hbr_count++] = hidden;
    HBR_EXPECT(0, 1, 2, 3);
    hbr_expect_no_answer(hidden, 3);
    hbr_end();
}

TEST(wc3_hero_button_roster, a_dead_hero_keeps_a_dark_button_without_number_bars_or_click) {
    hbr_begin(0);
    FOR_LOOP(i, 3) hbr_hero(0);
    unit_die(hbr_heroes[1], NULL);
    T_ASSERT(M_IsDead(hbr_heroes[1]));
    hbr_draw();
    T_ASSERT(hbr_places[1].button);
    T_EQ(hbr_places[1].hero, 0);
    T_ASSERT(!hbr_places[1].bars && !hbr_places[1].number);
    T_EQ(hbr_places[2].hero, hbr_heroes[2]->s.number);
    hbr_expect_no_answer(hbr_heroes[1], 1);
    /* Hidden and then dead is dark too. */
    hbr_heroes[2]->s.renderfx |= RF_HIDDEN;
    unit_die(hbr_heroes[2], NULL);
    hbr_draw();
    T_ASSERT(hbr_places[2].button && !hbr_places[2].hero && !hbr_places[2].bars);
    hbr_end();
}

/* Shared control gives no buttons, advanced control does: behind the three places that stay the player's own, in the
 * order his allies' Heroes came into play, and pushed out by his own. */
TEST(wc3_hero_button_roster, allied_heroes_follow_the_three_own_places) {
    hbr_begin(1u << ALLIANCE_SHARED_CONTROL);
    hbr_hero(1), hbr_hero(1), hbr_hero(0);
    HBR_EXPECT(2);
    level.alliances[1][0] |= 1u << ALLIANCE_SHARED_ADVANCED_CONTROL;
    HBR_EXPECT(2, -1, -1, 0, 1);
    level.time += 1000, G_ActivateHeroKey(hbr_clent, 1);
    T_EQ(hbr_selected(), 0);
    level.time += 1000, G_ActivateHeroKey(hbr_clent, 3);
    T_ASSERT(G_IsEntitySelected(hbr_clent->client, hbr_heroes[0]));
    FOR_LOOP(i, 4) hbr_hero(0);
    HBR_EXPECT(2, 3, 4, 5, 6, 0, 1);
    FOR_LOOP(i, 1) hbr_hero(0);
    HBR_EXPECT(2, 3, 4, 5, 6, 7, 0);
    hbr_end();
}

/* A map sets how many places stay the player's own; a loaded game keeps it. */
TEST(wc3_hero_button_roster, the_native_sets_the_reserved_places) {
    cstring_t const path = Test_TempPath("hero-button-reserved.bin");
    hbr_begin(1u << ALLIANCE_SHARED_CONTROL | 1u << ALLIANCE_SHARED_ADVANCED_CONTROL);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\nendfunction\n"
        "function none takes nothing returns nothing\n  call SetReservedLocalHeroButtons(0)\nendfunction\n"
        "function three takes nothing returns nothing\n  call SetReservedLocalHeroButtons(3)\nendfunction\n"
        "function five takes nothing returns nothing\n  call SetReservedLocalHeroButtons(5)\nendfunction\n"));
    hbr_hero(0), hbr_hero(1);
    HBR_EXPECT(0, -1, -1, 1);
    jass_callbyname(level.vm, "none", false);
    HBR_EXPECT(0, 1);
    hbr_clent->client->shortcuts.dirty = false;
    jass_callbyname(level.vm, "five", false);
    T_ASSERT(hbr_clent->client->shortcuts.dirty);
    HBR_EXPECT(0, -1, -1, -1, -1, 1);
    T_ASSERT(WriteGame(path));
    jass_callbyname(level.vm, "three", false);
    HBR_EXPECT(0, -1, -1, 1);
    T_ASSERT(ReadGame(path));
    remove(path);
    FOR_LOOP(i, 2) hbr_heroes[i]->data.UnitProfile = &hbr_profile;
    HBR_EXPECT(0, -1, -1, -1, -1, 1);
    hbr_end();
}

/* SetUnitOwner puts a Hero behind the new owner's others, also one taken away and given back; a loaded game keeps it. */
TEST(wc3_hero_button_roster, a_given_hero_goes_to_the_end) {
    cstring_t const path = Test_TempPath("hero-button-given.bin");
    hbr_begin(0);
    hbr_hero(1), hbr_hero(0), hbr_hero(0), hbr_hero(0);
    HBR_EXPECT(1, 2, 3);
    G_SetUnitPlayer(hbr_heroes[0], 0);
    HBR_EXPECT(1, 2, 3, 0);
    G_SetUnitPlayer(hbr_heroes[1], 1);
    HBR_EXPECT(2, 3, 0);
    G_SetUnitPlayer(hbr_heroes[1], 0);
    HBR_EXPECT(2, 3, 0, 1);
    hbr_hero(0);
    HBR_EXPECT(2, 3, 0, 1, 4);
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    remove(path);
    FOR_LOOP(i, hbr_count) hbr_heroes[i]->data.UnitProfile = &hbr_profile;
    HBR_EXPECT(2, 3, 0, 1, 4);
    hbr_end();
}

/* An altar's Hero exists here from the order on, hidden; his place is that of the moment he comes out, as 1.29.2 makes
 * him then. */
TEST(wc3_hero_button_roster, a_trained_hero_joins_when_he_comes_out) {
    UnitProfile_t profile = { .trains = "Hpal" };
    hbr_begin(0);
    gameClient_t *client = hbr_clent->client;
    edict_t *altar = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 512.0f, 512.0f);
    altar->svflags |= SVF_MONSTER, altar->s.player = 0, altar->stand = unit_stand;
    altar->data.UnitProfile = &profile;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 10000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    T_ASSERT(SP_TrainUnit(altar, MAKEFOURCC('H','p','a','l')));
    edict_t *trained = altar->build;
    T_NOT_NULL(trained);
    T_ASSERT(altar->currentmove && altar->currentmove->think);
    if (!trained || !altar->currentmove || !altar->currentmove->think) return;
    level.time += 1000, hbr_hero(0);
    client->cheat_instant_build = true;
    altar->currentmove->think(altar);
    client->cheat_instant_build = false;
    T_ASSERT(!G_UnitHasFlag(trained, UNIT_FLAG_TRAINING));
    trained->data.UnitProfile = &hbr_profile, trained->unit_state->hero.skillpoints = 1;
    hbr_heroes[hbr_count++] = trained;
    HBR_EXPECT(0, 1);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    hbr_end();
}

/* The button of a Hero on board selects the transport and a double click goes to it. */
TEST(wc3_hero_button_roster, the_button_of_a_hero_on_board_selects_the_transport) {
    static UnitAbilities_t const skills = { .abilList = "Sch3" };
    hbr_begin(0);
    slkTestData_t *rows = parse_slk_string(hbr_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *ship = alloc_test_unit(FS_SLKKey("obot"), 64.0f, 64.0f);
    ship->data.UnitAbilities = &skills;
    ship->svflags |= SVF_MONSTER, ship->s.player = 0;
    edict_t *hero = hbr_hero(0);
    T_ASSERT(S_CargoTryLoad(ship, hero));
    T_ASSERT(S_CargoTransportForUnit(hero) == ship);
    ship->s.origin2 = (vec2_t){ 640.0f, 320.0f };
    HBR_EXPECT(0);
    hbr_camera(96.0f, 128.0f);
    hbr_double_click(hero);
    T_ASSERT(G_IsEntitySelected(hbr_clent->client, ship));
    T_EQ(hbr_selected(), 1);
    hbr_expect_camera(640.0f, 320.0f);
    hbr_end();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Storm, Earth, and Fire: the Brewmaster's button selects his living elementals and a double click goes to the first
 * one of the ability's list, not to the Hero. */
TEST(wc3_hero_button_roster, the_button_of_a_split_hero_selects_the_elementals) {
    edict_t *spirits[3];
    hbr_begin(0);
    slkTestData_t *rows = parse_slk_string(hbr_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *hero = hbr_hero(0);
    FOR_LOOP(i, 3) {
        spirits[i] = alloc_test_unit(FS_SLKKey("hfoo"), 400.0f + 64.0f * i, 320.0f);
        spirits[i]->class_id = MAKEFOURCC('n','p','n','3' - i); /* the list's last one made first */
        spirits[i]->svflags |= SVF_MONSTER, spirits[i]->s.player = 0;
        spirits[i]->owner = hero, spirits[i]->summon_ability = HBR_SPLIT;
    }
    edict_t *controller = S_SpellIdentityThinker(hero, HBR_SPLIT, NULL);
    T_NOT_NULL(controller);
    if (!controller) return;
    controller->think = brewmaster_split_think;
    controller->freetime = G_Time() + 60000;
    hero->aiflags |= AI_SOUL_TRAPPED;
    hero->s.renderfx |= RF_HIDDEN, hero->svflags |= SVF_NOCLIENT, hero->s.flags |= EF_NOT_SELECTABLE;
    HBR_EXPECT(0);
    hbr_camera(96.0f, 128.0f);
    hbr_double_click(hero);
    FOR_LOOP(i, 3) T_ASSERT(G_IsEntitySelected(hbr_clent->client, spirits[i]));
    T_EQ(hbr_selected(), 3);
    hbr_expect_camera(spirits[2]->s.origin2.x, spirits[2]->s.origin2.y);
    G_SetHealth(spirits[0], 0.0f), G_SetHealth(spirits[2], 0.0f);
    level.time += 1000, G_ActivateHeroKey(hbr_clent, 0);
    T_EQ(hbr_selected(), 1);
    T_ASSERT(G_IsEntitySelected(hbr_clent->client, spirits[1]));
    hbr_end();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
