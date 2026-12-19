#ifdef BZ_TESTS
/*
 * t_widget_selection.c - a click on an item or a barrel selects it (#3068). Measured in 1.29.2 with
 * tools/parity/probes/input-select-widget.j: alone, in place of the units, and until it dies, is taken or a unit is
 * selected. Ours selected nothing.
 */
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../player/widget_selection.h"

static char const wsl_items[] =
    "ID;PWXL;N;EBB;Y3;X5\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"HP\"\nC;Y1;X4;K\"selSize\"\nC;Y1;X5;K\"droppable\"\n"
    "C;Y2;X1;K\"ratf\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y2;X3;K75\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"gfor\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y3;X3;K75\nC;Y3;X4;K120\nC;Y3;X5;K1\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *player, *unit, *item, *other;
    gameClient_t *client;
} wslWorld_t;

static edict_t *wsl_item(uint32_t id, float x) {
    edict_t *item = G_Spawn();
    item->class_id = id;
    item->s.origin.x = x;
    G_BindEntityData(item);
    SP_SpawnItem(item);
    return item;
}

static wslWorld_t wsl_setup(void) {
    wslWorld_t w = { .rows = parse_slk_string(wsl_items) };
    setup_test_world();
    w.old = G_SetSLKRows("ItemData", w.rows);
    w.player = G_GetPlayerEntityByNumber(0);
    w.client = w.player->client;
    w.client->connected = true;
    w.unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 0, 0);
    w.unit->svflags |= SVF_MONSTER;
    w.item = wsl_item(MAKEFOURCC('r', 'a', 't', 'f'), 64);
    w.other = wsl_item(MAKEFOURCC('g', 'f', 'o', 'r'), 128);
    return w;
}

static void wsl_end(wslWorld_t *w) {
    reset_entities();
    G_SetSLKRows("ItemData", w->old);
    free_slk_rows(w->rows);
}

/* Sends "select A [B] [word]" as the client's click and box do. */
static void wsl_select(wslWorld_t *w, edict_t const *a, edict_t const *b, cstring_t word) {
    char first[12], second[12];
    cstring_t argv[4] = { "select", first };
    uint32_t argc = 2;
    snprintf(first, sizeof(first), "%u", a->s.number);
    if (b) snprintf(second, sizeof(second), "%u", b->s.number), argv[argc++] = second;
    if (word) argv[argc++] = word;
    globals.ClientCommand(w->player, argc, argv);
}

static uint32_t wsl_units(gameClient_t *client) {
    uint32_t n = 0;
    FOR_SELECTED_UNITS(client, ent) (void)ent, n++;
    return n;
}

TEST(wc3_widget_selection, a_click_on_an_item_takes_the_place_of_the_units) {
    wslWorld_t w = wsl_setup();
    entityState_t seen;

    wsl_select(&w, w.unit, NULL, NULL);
    T_EQ(G_GetMainSelectedUnit(w.client), w.unit);
    wsl_select(&w, w.item, NULL, NULL);
    T_EQ(G_SelectedWidget(w.client), w.item);
    T_EQ(wsl_units(w.client), 0);
    T_NULL(G_GetMainSelectedUnit(w.client));
    seen = w.item->s;
    globals.CustomizeEntity(w.client->ps.number, w.item, &seen);
    T_ASSERT((seen.renderfx & RF_SELECTED) && (seen.flags & EF_NEUTRAL)); /* the yellow ring */
    seen = w.unit->s;
    globals.CustomizeEntity(w.client->ps.number, w.unit, &seen);
    T_ASSERT(!(seen.renderfx & RF_SELECTED));

    wsl_select(&w, w.other, NULL, "sametype"); /* a double click */
    T_EQ(G_SelectedWidget(w.client), w.other);
    wsl_select(&w, w.unit, NULL, "queue"); /* Shift: the unit does not join it */
    T_NULL(G_SelectedWidget(w.client));
    T_EQ(wsl_units(w.client), 1);
    wsl_select(&w, w.item, NULL, "queue");
    T_EQ(G_SelectedWidget(w.client), w.item);
    T_EQ(wsl_units(w.client), 0);
    wsl_end(&w);
}

TEST(wc3_widget_selection, a_box_takes_units_first_and_else_the_first_named) {
    wslWorld_t w = wsl_setup();
    wsl_select(&w, w.other, w.item, "box");
    T_EQ(G_SelectedWidget(w.client), w.other);
    wsl_select(&w, w.item, w.unit, "box");
    T_NULL(G_SelectedWidget(w.client));
    T_EQ(G_GetMainSelectedUnit(w.client), w.unit);
    wsl_end(&w);
}

TEST(wc3_widget_selection, it_goes_when_it_dies_is_hidden_or_a_script_selects_a_unit) {
    wslWorld_t w = wsl_setup();

    wsl_select(&w, w.item, NULL, NULL);
    G_UpdateClientSelections();
    T_EQ(G_SelectedWidget(w.client), w.item);
    G_SetItemLife(w.item, 0.0f);
    G_UpdateClientSelections();
    T_ASSERT(!w.item->selected);

    wsl_select(&w, w.other, NULL, NULL);
    w.other->s.renderfx |= RF_HIDDEN;
    G_UpdateClientSelections();
    T_ASSERT(!w.other->selected);
    w.other->s.renderfx &= ~RF_HIDDEN;

    wsl_select(&w, w.other, NULL, NULL);
    T_EQ(G_SelectedWidget(w.client), w.other);
    w.unit->selected |= G_ClientViewBit(w.client); /* what SelectUnit sets */
    G_UpdateClientSelections();
    T_NULL(G_SelectedWidget(w.client));
    T_EQ(G_GetMainSelectedUnit(w.client), w.unit);

    wsl_select(&w, w.other, NULL, NULL);
    T_EQ(G_SelectedWidget(w.client), w.other);
    G_SelectEntity(w.client, w.unit); /* the Hero key */
    T_NULL(G_SelectedWidget(w.client));
    wsl_end(&w);
}

TEST(wc3_widget_selection, every_item_has_a_footmans_ring) {
    wslWorld_t w = wsl_setup();
    T_EQ(w.item->s.radius, SEL_SCALE / 2);
    T_EQ(w.other->s.radius, SEL_SCALE / 2); /* selSize 120 is not the ring */
    wsl_end(&w);
}

TEST(wc3_widget_selection, a_barrel_is_selected_and_a_tree_is_not) {
    static DestructableData_t const barrel = { .file = "Barrel.mdx", .displayName = "Barrel", .selectable = true };
    static DestructableData_t const tree = { .file = "Tree.mdx", .displayName = "Tree" };
    destructable_t states[2] = { 0 };
    wslWorld_t w = wsl_setup();
    edict_t *ents[2];
    FOR_LOOP(i, 2) {
        ents[i] = G_Spawn();
        ents[i]->svflags = SVF_STATIC_SCENERY;
        ents[i]->class_id = MAKEFOURCC('L', 'T', 'b', 'r' + i);
        ents[i]->targtype = i ? TARG_TREE : TARG_DEBRIS;
        ents[i]->data.DestructableData = i ? &tree : &barrel;
        ents[i]->health.value = ents[i]->health.max_value = 20;
        ents[i]->s.model = 1;
        G_AttachComponent(ents[i], &states[i].component, COMPONENT_DESTRUCTABLE);
    }
    wsl_select(&w, ents[1], ents[0], "box");
    T_EQ(G_SelectedWidget(w.client), ents[0]);
    wsl_select(&w, ents[1], NULL, NULL); /* a tree leaves the selection alone */
    T_EQ(G_SelectedWidget(w.client), ents[0]);
    states[0].dead = true;
    ents[0]->health.value = 0;
    G_UpdateClientSelections();
    T_ASSERT(!ents[0]->selected);
    wsl_end(&w);
}

static unsigned wsl_portraits, wsl_buttons;
static uint32_t wsl_portrait, wsl_portrait_color;

static void wsl_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame) return;
    if (frame->flags.type == FT_PORTRAIT) {
        wsl_portraits++;
        wsl_portrait = frame->tex.index;
        wsl_portrait_color = frame->stat;
    }
    if (frame->flags.type == FT_COMMANDBUTTON) wsl_buttons++;
}

static void wsl_send(edict_t *ent) { (void)ent; }

TEST(wc3_widget_selection, the_panel_names_and_describes_the_item) {
    SimpleInfoPanel_t simple = hud.simple;
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) send = gi.unicast;
    wslWorld_t w = wsl_setup();
    T_ASSERT(G_TestPushAbilityConfig("[ratf]\nName=Claws\nDescription=Boosts attack damage.\n[gfor]\nName=Glyph\n"));
    FOR_LOOP(i, sizeof(simple) / sizeof(*frames)) frames[i] = UI_Spawn(FT_FRAME, NULL);
    hud.simple.SimpleItemNameValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelItemDetail);
    hud.simple.SimpleItemDescriptionValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelItemDetail);
    gi.Write = wsl_write;
    gi.unicast = wsl_send;

    wsl_portraits = wsl_buttons = 0;
    wsl_select(&w, w.item, NULL, NULL);
    T_STREQ(hud.simple.SimpleItemNameValue->Text, "Claws");
    T_STREQ(hud.simple.SimpleItemDescriptionValue->Text, "Boosts attack damage.");
    T_ASSERT(wsl_portraits == 1 && wsl_portrait == w.item->s.model && wsl_buttons == 0);
    T_EQ(wsl_portrait_color, PLAYER_NEUTRAL_PASSIVE); /* a barrel stood before the first player's red */
    wsl_select(&w, w.other, NULL, NULL);
    T_STREQ(hud.simple.SimpleItemNameValue->Text, "Glyph");
    T_STREQ(hud.simple.SimpleItemDescriptionValue->Text, "");

    wsl_portraits = 0;
    G_SetItemLife(w.other, 0.0f);
    G_UpdateClientSelections();
    T_EQ(wsl_portraits, 0);
    gi.Write = write;
    gi.unicast = send;
    hud.simple = simple;
    G_TestPopAbilityConfig();
    wsl_end(&w);
}
#endif
