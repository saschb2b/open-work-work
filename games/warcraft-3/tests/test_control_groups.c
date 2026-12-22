#include "test.h"
#include "cl_control_groups.h"
#include "../../client/ui_layout.h"

void SCR_LayoutDrawCommandButton(uiFrame_t const *frame, rect_t const *screen);
static struct { drawImage_t draws[4]; uint32_t count; } button_art;
static void capture_button_art(drawImage_t const *draw) {
    if (button_art.count < sizeof(button_art.draws) / sizeof(*button_art.draws))
        button_art.draws[button_art.count++] = *draw;
}

/* Draws the button and answers whether its lit picture went over the icon: the whole of it, added, on the icon's own
 * place. 1.29.2's is a texture of the skin (#3316); ours was an effect of the button's shader. */
static bool button_is_framed(uiFrame_t const *frame, rect_t const *screen) {
    drawImage_t const *icon = button_art.draws, *lit = icon + 1;
    memset(&button_art, 0, sizeof(button_art));
    SCR_LayoutDrawCommandButton(frame, screen);
    T_ASSERT(button_art.count && icon->texture == cl.pics[1]);
    if (button_art.count != 2) return false;
    T_ASSERT(lit->texture == cl.pics[2]);
    T_EQ(lit->alphamode, BLEND_MODE_ADD);
    T_EQ(memcmp(&lit->screen, &icon->screen, sizeof(rect_t)), 0);
    T_ASSERT(lit->uv.x == 0.0f && lit->uv.y == 0.0f && lit->uv.w == 1.0f && lit->uv.h == 1.0f);
    return true;
}

/* Test the renderer submission, including the shared sentinel and the flags of what is done and of an autocast. */
TEST(client_layout, command_glow_requires_the_current_action) {
    void (*saved_draw)(drawImage_t const *) = re.DrawImageEx;
    uint32_t saved_count = cl.num_entities;
    entityState_t saved_ent = cl.ents[0].current;
    texture_t const *saved_pics[2] = { cl.pics[1], cl.pics[2] };
    uiFrame_t frame = { .flags.type = FT_COMMANDBUTTON, .stat = UINT8_MAX, .tex = { .index = 1, .index2 = 2 } };
    rect_t screen = { .w = 0.039f, .h = 0.039f };
    re.DrawImageEx = capture_button_art;
    cl.pics[1] = (texture_t *)(uintptr_t)1, cl.pics[2] = (texture_t *)(uintptr_t)2;
    cl.num_entities = 1;
    cl.ents[0].current = (entityState_t){ .renderfx = RF_SELECTED, .ability = UINT8_MAX };
    T_ASSERT(!button_is_framed(&frame, &screen));
    frame.stat = cl.ents[0].current.ability = 0;
    T_ASSERT(button_is_framed(&frame, &screen));
    frame.stat = 1;
    T_ASSERT(!button_is_framed(&frame, &screen));
    /* 1.29.2 shows an autocast that is on with its sprite and no green frame (input-lit-buttons.j, s17 and s19). */
    frame.flagsvalue = UIFLAG_ALTERNATE_ACTIVE;
    T_ASSERT(!button_is_framed(&frame, &screen));
    frame.flagsvalue |= UIFLAG_ABILITY_ENGAGED;
    T_ASSERT(button_is_framed(&frame, &screen));
    /* A game that names no picture gets none. */
    frame.tex.index2 = 0;
    T_ASSERT(!button_is_framed(&frame, &screen));
    frame.tex.index2 = 2;
    cl.num_entities = 0;
    frame.flagsvalue = 0;
    T_ASSERT(!button_is_framed(&frame, &screen));
    cl.pics[1] = saved_pics[0], cl.pics[2] = saved_pics[1];
    re.DrawImageEx = saved_draw;
    cl.num_entities = saved_count;
    cl.ents[0].current = saved_ent;
}

static float button_shade(uiFrame_t const *frame, rect_t const *screen) {
    memset(&button_art, 0, sizeof(button_art));
    SCR_LayoutDrawCommandButton(frame, screen);
    return button_art.draws[0].uRadialShade;
}

TEST(client_layout, command_cooldown_uses_local_clock_for_radial_shade) {
    void (*saved_draw)(drawImage_t const *) = re.DrawImageEx;
    uint32_t const saved_time = cl.time;
    uiCommandButton_t state = { .radialStartTime = 1000, .radialEndTime = 5000 };
    uiFrame_t frame = { .flags.type = FT_COMMANDBUTTON, .stat = UINT8_MAX };
    rect_t screen = { .w = 0.039f, .h = 0.039f };

    frame.flagsvalue |= UIFLAG_RADIAL_SHADE;
    frame.buffer.data = &state;
    frame.buffer.size = sizeof(state);
    re.DrawImageEx = capture_button_art;
    cl.time = 2000;
    T_FEQ(button_shade(&frame, &screen), 0.75f, 0.001f);
    /* The sweep darkens the lit picture with the icon: 1.29.2's Mana Flare keeps 0.4 of both (input-lit-buttons.j, s14). */
    frame.tex.index2 = 2;
    frame.flagsvalue |= UIFLAG_ABILITY_ENGAGED;
    T_FEQ(button_shade(&frame, &screen), 0.75f, 0.001f);
    T_EQ(button_art.count, 2);
    T_FEQ(button_art.draws[1].uRadialShade, 0.75f, 0.001f);
    T_EQ(button_art.draws[1].shader, button_art.draws[0].shader);
    frame.tex.index2 = 0;
    frame.flagsvalue &= ~UIFLAG_ABILITY_ENGAGED;
    frame.flagsvalue &= ~UIFLAG_RADIAL_SHADE;
    T_FEQ(button_shade(&frame, &screen), 0.0f, 0.001f);
    frame.flagsvalue |= UIFLAG_RADIAL_SHADE;
    cl.time = 5000;
    T_FEQ(button_shade(&frame, &screen), 0.0f, 0.001f);

    re.DrawImageEx = saved_draw;
    cl.time = saved_time;
}

TEST(client_groups, append_preserves_existing_order_and_deduplicates) {
    uint32_t group[6] = { 10, 20 };
    uint32_t incoming[] = { 20, 30, 10, 40 };
    uint32_t count = CL_ControlGroupAppendUnique(group, 2, 6, incoming, 4);

    T_EQ(count, 4);
    T_EQ(group[0], 10);
    T_EQ(group[1], 20);
    T_EQ(group[2], 30);
    T_EQ(group[3], 40);
}

TEST(client_layout, snapshot_selection_cache_resolves_first_selected_and_clears) {
    void (*saved_draw)(drawImage_t const *) = re.DrawImageEx;
    uint32_t const saved_count = cl.num_entities;
    uint32_t const saved_first = cl.first_selected;
    bool const saved_valid = cl.snapshot_selection_valid;
    entityState_t const saved_ent = cl.ents[5].current;
    uiFrame_t frame = { .flags.type = FT_COMMANDBUTTON, .stat = 2, .tex = { .index = 1, .index2 = 2 } };
    rect_t screen = { .w = 0.039f, .h = 0.039f };

    re.DrawImageEx = capture_button_art;
    cl.num_entities = MAX_CLIENT_ENTITIES;
    cl.ents[5].current = (entityState_t){ .renderfx = RF_SELECTED, .ability = 2 };
    cl.first_selected = 5;
    cl.snapshot_selection_valid = true;
    T_ASSERT(button_is_framed(&frame, &screen));

    /* Cached empty selection skips scanning and frames no button. */
    cl.first_selected = UINT32_MAX;
    T_ASSERT(!button_is_framed(&frame, &screen));

    /* Unselected cached slot is treated as cleared rather than framing by stale state. */
    cl.ents[5].current.renderfx = 0;
    cl.first_selected = 5;
    T_ASSERT(!button_is_framed(&frame, &screen));

    re.DrawImageEx = saved_draw;
    cl.num_entities = saved_count;
    cl.first_selected = saved_first;
    cl.snapshot_selection_valid = saved_valid;
    cl.ents[5].current = saved_ent;
}

TEST(client_groups, append_to_empty_group_assigns_current_selection) {
    uint32_t group[4] = { 0 };
    uint32_t incoming[] = { 7, 8 };
    uint32_t count = CL_ControlGroupAppendUnique(group, 0, 4, incoming, 2);

    T_EQ(count, 2);
    T_EQ(group[0], 7);
    T_EQ(group[1], 8);
}

TEST(client_groups, append_keeps_existing_members_when_capacity_is_reached) {
    uint32_t group[4] = { 1, 2, 3 };
    uint32_t incoming[] = { 2, 4, 5 };
    uint32_t count = CL_ControlGroupAppendUnique(group, 3, 4, incoming, 3);

    T_EQ(count, 4);
    T_EQ(group[0], 1);
    T_EQ(group[1], 2);
    T_EQ(group[2], 3);
    T_EQ(group[3], 4);
}
