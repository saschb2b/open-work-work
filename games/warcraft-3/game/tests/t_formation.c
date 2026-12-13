/* t_formation.c — formation movement (1.29.2, issue #563, docs/games/warcraft-3/formation-movement.md): a group move
 * walks at its slowest member's speed while the player's formation preference is on, the default; with it off (the
 * minimap button, Alt-F) each unit walks at its own. Alt on an order flips the preference for that order: the client
 * adds the word "formation" when its Formation toggle option is on. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void unit_stand(edict_t *self);
void unit_die(edict_t *self, edict_t *attacker);

#define FM_FOOTMAN_SPEED 270 // world units per second; hfoo's UnitBalance spd
#define FM_PEASANT_SPEED 190 // world units per second; hpea's, the group's slowest

/* A unit of player 0 that walks and stops, as t_subgroup_orders.c's. */
static edict_t *fm_unit(uint32_t class_id, float x, float speed) {
    edict_t *ent = alloc_test_unit(class_id, x, 0.0f);
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ent->s.player = 0;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->unitinfo.MoveSpeed = speed;
    ent->targtype = TARG_GROUND;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

static void fm_noop_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void fm_noop_unicast(edict_t *ent) { (void)ent; }

/* Two Footmen and a Peasant selected, a Footman focused; formation back at its default. */
static edict_t *fm_setup(edict_t *units[3]) {
    edict_t *clent = &g_edicts[0];
    setup_test_world();
    G_SetFormationOn(-1, true);
    clent->inuse = true;
    clent->client->connected = true;
    clent->client->ps.number = 0;
    units[0] = fm_unit(MAKEFOURCC('h','f','o','o'), 0.0f, FM_FOOTMAN_SPEED);
    units[1] = fm_unit(MAKEFOURCC('h','f','o','o'), 64.0f, FM_FOOTMAN_SPEED);
    units[2] = fm_unit(MAKEFOURCC('h','p','e','a'), 128.0f, FM_PEASANT_SPEED);
    FOR_LOOP(i, 3) G_SelectEntity(clent->client, units[i]);
    T_ASSERT(G_FocusSelectedUnit(clent->client, units[0]));
    return clent;
}

/* Dispatches one client command line, as the server hands it to the game. */
static void fm_command(edict_t *clent, cstring_t text) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    char buffer[128], *tok;
    cstring_t argv[8];
    uint32_t argc = 0;
    strlcpy(buffer, text, sizeof(buffer));
    for (tok = strtok(buffer, " "); tok && argc < 8; tok = strtok(NULL, " ")) argv[argc++] = tok;
    gi.Write = fm_noop_write, gi.unicast = fm_noop_unicast;
    G_ClientCommand(clent, argc, argv);
    gi.Write = old_write, gi.unicast = old_unicast;
}

/* Whether the unit walks with the group's pace: a group id and the slowest member's speed as its cap. */
static bool fm_in_formation(edict_t const *ent) {
    return ent->goalentity && ent->movement->group_move_id &&
           fabsf(ent->movement->group_speed - FM_PEASANT_SPEED) < 1.0f;
}

/* Whether the unit walks alone: no group, no cap. */
static bool fm_on_its_own(edict_t const *ent) {
    return ent->goalentity && !ent->movement->group_move_id && ent->movement->group_speed == 0.0f;
}

TEST(wc3_formation, a_group_move_keeps_formation_by_default) {
    edict_t *units[3], *clent = fm_setup(units);

    T_ASSERT(G_FormationOn(0));
    fm_command(clent, "smartpoint 0 900");
    FOR_LOOP(i, 3) T_ASSERT(fm_in_formation(units[i]));
}

/* 1.29.2 with the minimap button off: a Knight in a group of Footmen and Riflemen ran 1602 units in 5 s, the
 * Footmen about 1130: each at its own speed. */
TEST(wc3_formation, with_formation_off_each_unit_walks_at_its_own_speed) {
    edict_t *units[3], *clent = fm_setup(units);

    fm_command(clent, "formation");
    T_ASSERT(!G_FormationOn(0));
    fm_command(clent, "smartpoint 0 900");
    FOR_LOOP(i, 3) T_ASSERT(fm_on_its_own(units[i]));
    fm_command(clent, "formation");
    T_ASSERT(G_FormationOn(0));
    G_SetFormationOn(-1, true);
}

/* Alt on the order flips the preference for that order only: off with it on, on with it off. */
TEST(wc3_formation, the_word_flips_formation_for_one_order) {
    edict_t *units[3], *clent = fm_setup(units);

    fm_command(clent, "smartpoint 0 900 formation");
    FOR_LOOP(i, 3) T_ASSERT(fm_on_its_own(units[i]));
    T_ASSERT(G_FormationOn(0));
    fm_command(clent, "smartpoint 0 600");
    FOR_LOOP(i, 3) T_ASSERT(fm_in_formation(units[i]));

    G_SetFormationOn(0, false);
    fm_command(clent, "smartpoint 0 900 formation");
    FOR_LOOP(i, 3) T_ASSERT(fm_in_formation(units[i]));
    G_SetFormationOn(-1, true);
}

/* The Formation button shows the preference: On or Off art from war3skins.txt, a click runs "formation". A change
 * drops the console cache so the button is sent again with its new art. */
static char fm_images[64][80]; /* every image the console write names, in first-use order */
static struct { uint32_t normal; char onclick[32]; } fm_button;
static int fm_image(cstring_t name) {
    FOR_LOOP(i, 64) {
        if (!fm_images[i][0]) strlcpy(fm_images[i], name ? name : "", sizeof(fm_images[i]));
        if (!strcmp(fm_images[i], name ? name : "")) return (int)i + 1;
    }
    return 0;
}
static void fm_capture(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_SIMPLEBUTTON || !frame->onclick) return;
    if (strcmp(frame->onclick, "formation") || !frame->buffer.data) return;
    fm_button.normal = ((uiSimpleButton_t const *)frame->buffer.data)->normal.texture;
    strlcpy(fm_button.onclick, frame->onclick, sizeof(fm_button.onclick));
}

TEST(wc3_formation, the_button_shows_the_preference) {
    edict_t *ent = &g_edicts[0];
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    stbIniCache_t const theme = game.config.theme;
    cstring_t const art[] = { "formation-on.blp", "formation-off.blp" };

    memset(fm_images, 0, sizeof(fm_images));
    memset(&game.config.theme, 0, sizeof(game.config.theme));
    T_ASSERT(Stb_IniCacheLoad(&game.config.theme, "UI\\war3skins.txt"));
    gi.Write = fm_capture, gi.unicast = fm_noop_unicast, game_test_media.ImageIndex = fm_image;
    ent->client->connected = true;
    FOR_LOOP(i, 2) {
        G_SetFormationOn(ent->client->ps.number, i == 0);
        T_EQ(ent->client->resourcebar.gold, -1);
        memset(&fm_button, 0, sizeof(fm_button));
        UI_WriteStart(LAYER_CONSOLE);
        UI_WriteMinimapButtons(ent->client);
        UI_WriteEnd(ent);
        T_STREQ(fm_button.onclick, "formation");
        T_ASSERT(fm_button.normal && strstr(fm_images[fm_button.normal - 1], art[i]));
    }
    G_SetFormationOn(-1, true);
    gi.Write = old_write, gi.unicast = old_unicast, game_test_media.ImageIndex = old_image;
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = theme;
}

/* The word comes before Ctrl's "subgroup" and after Shift's "queue"; each keeps its meaning. */
TEST(wc3_formation, the_word_combines_with_subgroup_and_queue) {
    edict_t *units[3], *clent = fm_setup(units);

    fm_command(clent, "smartpoint 0 900 formation subgroup");
    T_ASSERT(fm_on_its_own(units[0]) && fm_on_its_own(units[1]));
    T_ASSERT(!units[2]->goalentity);
    /* Shift still queues: the first leg's goal stays while the second waits. */
    edict_t *const goal = units[0]->goalentity;
    fm_command(clent, "smartpoint 0 600 queue formation");
    T_ASSERT(units[0]->goalentity == goal);
    T_ASSERT(G_FormationOn(0));
}
#endif
