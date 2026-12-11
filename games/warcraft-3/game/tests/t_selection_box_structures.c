/* Retail 1.29.2 drag box over structures alone: it keeps one type of structure, while a control-group recall through
 * the same "select" command keeps a mixed set. The box filter is 0x5fa130; selection-rules.md has the addresses. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define BOX_ME 0 // player slot; the selecting player
#define BOX_ENEMY 2 // player slot; an enemy player
#define BOX_MAX_ARGS 8 // tokens; "select", the units and the tail these tests send

static gameClient_t *box_setup(void) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 3) game.clients[i].ps.number = i;
    game.clients[BOX_ME].connected = true;
    g_edicts[0].client = &game.clients[BOX_ME];
    return &game.clients[BOX_ME];
}

/* A Footman made a structure of the given type, as t_selection_retail.c does: only the type id and the flag count. */
static edict_t *box_structure(uint32_t owner, uint32_t class_id) {
    static float x;
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x += 96.0f, 0.0f);
    ent->svflags |= SVF_MONSTER;
    ent->s.flags |= EF_BUILDING;
    ent->s.player = owner;
    ent->class_id = class_id;
    return ent;
}

/* Sends "select N N ... [tail ...]" the way the client's marquee (tail "box", Shift "box queue") and a control-group
 * recall (no tail) do. */
static void box_send(edict_t *const *units, uint32_t n, cstring_t const *tail, uint32_t ntail) {
    static char numbers[BOX_MAX_ARGS][12];
    cstring_t argv[BOX_MAX_ARGS] = { "select" };
    uint32_t argc = 1;
    FOR_LOOP(i, n) {
        snprintf(numbers[i], sizeof(numbers[i]), "%u", units[i]->s.number);
        argv[argc++] = numbers[i];
    }
    FOR_LOOP(i, ntail) argv[argc++] = tail[i];
    globals.ClientCommand(&g_edicts[0], argc, argv);
}

static uint32_t box_count(gameClient_t *client) {
    uint32_t n = 0;
    FOR_SELECTED_UNITS(client, ent) (void)ent, n++;
    return n;
}

static cstring_t const box_tail[] = { "box", "queue" };

TEST(wc3_selection_box_structures, box_over_barracks_and_farm_keeps_the_first_ones_type) {
    gameClient_t *client = box_setup();
    edict_t *barracks = box_structure(BOX_ME, MAKEFOURCC('h','b','a','r'));
    edict_t *farm = box_structure(BOX_ME, MAKEFOURCC('h','h','o','u'));
    edict_t *farm2 = box_structure(BOX_ME, MAKEFOURCC('h','h','o','u'));

    box_send((edict_t *[]){ barracks, farm }, 2, box_tail, 1);
    T_ASSERT(G_IsEntitySelected(client, barracks));
    T_ASSERT(!G_IsEntitySelected(client, farm));
    T_EQ(box_count(client), 1);

    box_send((edict_t *[]){ farm, barracks, farm2 }, 3, box_tail, 1);
    T_ASSERT(G_IsEntitySelected(client, farm));
    T_ASSERT(G_IsEntitySelected(client, farm2));
    T_ASSERT(!G_IsEntitySelected(client, barracks));
    T_EQ(box_count(client), 2);
}

TEST(wc3_selection_box_structures, box_over_two_barracks_keeps_both) {
    gameClient_t *client = box_setup();
    edict_t *barracks = box_structure(BOX_ME, MAKEFOURCC('h','b','a','r'));
    edict_t *barracks2 = box_structure(BOX_ME, MAKEFOURCC('h','b','a','r'));
    edict_t *enemy = box_structure(BOX_ENEMY, MAKEFOURCC('h','b','a','r'));

    box_send((edict_t *[]){ barracks, enemy, barracks2 }, 3, box_tail, 1);
    T_ASSERT(G_IsEntitySelected(client, barracks));
    T_ASSERT(G_IsEntitySelected(client, barracks2));
    T_ASSERT(!G_IsEntitySelected(client, enemy));
    T_EQ(box_count(client), 2);
}

/* A recall sends the group's whole membership with no "box", and a group of mixed buildings stays whole. */
TEST(wc3_selection_box_structures, control_group_recall_keeps_barracks_and_farm) {
    gameClient_t *client = box_setup();
    edict_t *barracks = box_structure(BOX_ME, MAKEFOURCC('h','b','a','r'));
    edict_t *farm = box_structure(BOX_ME, MAKEFOURCC('h','h','o','u'));

    box_send((edict_t *[]){ barracks, farm }, 2, NULL, 0);
    T_ASSERT(G_IsEntitySelected(client, barracks));
    T_ASSERT(G_IsEntitySelected(client, farm));
    T_EQ(box_count(client), 2);
}

/* With Shift and a structure as the main unit, 0x5fa130 takes the main unit's type instead of the first hit's. */
TEST(wc3_selection_box_structures, shift_box_adds_structures_of_the_main_units_type) {
    gameClient_t *client = box_setup();
    edict_t *barracks = box_structure(BOX_ME, MAKEFOURCC('h','b','a','r'));
    edict_t *barracks2 = box_structure(BOX_ME, MAKEFOURCC('h','b','a','r'));
    edict_t *farm = box_structure(BOX_ME, MAKEFOURCC('h','h','o','u'));

    box_send(&barracks, 1, NULL, 0);
    box_send((edict_t *[]){ farm, barracks2 }, 2, box_tail, 2);
    T_ASSERT(G_IsEntitySelected(client, barracks));
    T_ASSERT(G_IsEntitySelected(client, barracks2));
    T_ASSERT(!G_IsEntitySelected(client, farm));
    T_EQ(box_count(client), 2);
}

/* A box that hits one structure is a click (0x5f9b40 hands one candidate to 0x5fff10), with or without "box". */
TEST(wc3_selection_box_structures, box_over_one_structure_selects_it) {
    gameClient_t *client = box_setup();
    edict_t *barracks = box_structure(BOX_ME, MAKEFOURCC('h','b','a','r'));
    edict_t *farm = box_structure(BOX_ME, MAKEFOURCC('h','h','o','u'));

    box_send(&barracks, 1, NULL, 0);
    box_send(&farm, 1, box_tail, 1);
    T_ASSERT(G_IsEntitySelected(client, farm));
    T_EQ(box_count(client), 1);
}

#endif
