/*
 * test_client_layer_numbers.c - the pictures, fonts, models and units a layout names are numbers from the host, and so
 * is the length of a frame's payload. The client used them as they came: a number past its table was read out of the
 * memory behind the table and handed to the renderer as a picture, and a selection panel could ask for sixty thousand
 * tiles. A tampered host could crash every player who joined it.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);

/* What stands behind each table of client_state. The tests plant something there that must never be drawn. */
#define CLN_BEHIND(field, table) (offsetof(struct client_state, field) == \
                                  offsetof(struct client_state, table) + sizeof(cl.table))
_Static_assert(CLN_BEHIND(portraits, models), "the tests plant a model behind cl.models");
_Static_assert(CLN_BEHIND(dynamicPics, pics), "the tests plant a picture behind cl.pics");
_Static_assert(CLN_BEHIND(configstrings, fonts), "the tests plant a font behind cl.fonts");
_Static_assert(CLN_BEHIND(ui_entity_stats, ents), "the tests plant a unit behind cl.ents");

#define CLN_PAYLOAD(data) { &(data), sizeof(data) }
#define CLN_WINDOW MAX_LAYOUT_LAYERS // no layer; cln_layout makes the frames a window's

static uint8_t cln_past; /* its address is the planted picture, model and font */
static uint32_t cln_draws, cln_past_draws, cln_texts;
static float cln_text_x, cln_bar_w; /* where the last text was drawn, and the width of the last picture 1 */

static void cln_see(void const *art) { cln_draws++, cln_past_draws += art == &cln_past; }
static void cln_image(texture_t const *texture, rect_t const *screen, rect_t const *uv, color32_t color) {
    (void)uv, (void)color;
    cln_see(texture);
    if (texture && texture == cl.pics[1]) cln_bar_w = screen->w;
}
static void cln_image_ex(drawImage_t const *image) { cln_see(image->texture); }
static void cln_text(drawText_t const *text) { cln_see(text->font), cln_texts++, cln_text_x = text->rect.x; }
static void cln_sprite(drawSprite_t const *sprite) { cln_see(sprite->model); }
static void cln_backdrop(drawBackdrop_t const *box) { cln_see(box->bg.texture), cln_see(box->edge.texture); }
static vec2_t cln_text_size(drawText_t const *text) { cln_see(text->font); return (vec2_t){ 0.01f, 0.9f }; }

static void cln_begin(void) {
    void const *const past = &cln_past;
    test_client_stubs_init();
    cl.portraits[0] = (model_t *)&cln_past, cl.dynamicPics[0] = (texture_t *)&cln_past;
    memcpy(cl.configstrings[0], &past, sizeof(past));
    memset(cl.ui_entity_stats, UINT8_MAX, sizeof(cl.ui_entity_stats));
    cl.pics[1] = (texture_t *)&cln_draws;
    re.DrawImage = cln_image, re.DrawImageEx = cln_image_ex, re.DrawBackdrop = cln_backdrop;
    re.DrawText = cln_text, re.GetTextSize = cln_text_size, re.DrawSprite = cln_sprite;
}

static void cln_end(void) {
    SCR_LayoutSetPointer(NULL, 0, false);
    SCR_Clear(NULL);
    test_client_stubs_init(); /* the planted pointers are no one's to release */
}

/* Frames 1 to `count` as the current layout, each 0.2 by 0.1 at the top left. Their payloads stay where the compiler
 * aligned them, as a packed layout's would not. Returns the layout, by which a window's frames are found. */
static handle_t cln_layout(uiFrame_t const *list, uint32_t count, uint32_t layer) {
    static uint8_t data[1024];
    sizeBuf_t msg = { .data = data + sizeof(uint32_t), .maxsize = sizeof(data) - sizeof(uint32_t) };
    FOR_LOOP(i, count) {
        uiFrame_t const none = { 0 }, bare = { .number = i + 1, .flags.type = FT_FRAME };
        if (layer == CLN_WINDOW) MSG_WriteDeltaUIWindowFrame(&msg, &none, &bare, true);
        else MSG_WriteDeltaUIFrame(&msg, &none, &bare, true);
        MSG_WriteByte(&msg, 0);
    }
    MSG_WriteLong(&msg, 0), MSG_WriteShort(&msg, 0);
    if (layer == CLN_WINDOW) MSG_WriteLong(&msg, 1), MSG_WriteByte(&msg, 0); /* a window's texts: the empty one */
    memcpy(data, &msg.cursize, sizeof(uint32_t)); /* the parsers keep a layout behind its size */
    if (layer == CLN_WINDOW) SCR_WindowPrepare(data, NULL);
    else SCR_ClearLayer(data, layer);
    FOR_LOOP(i, count) {
        *SCR_Frame(i + 1) = list[i];
        SCR_LayoutPlaceFrame(&list[i], &(rect_t){ 0, 0, 0.2f, 0.1f });
    }
    cln_draws = cln_past_draws = cln_texts = 0;
    return data;
}

/* The frames that draw nothing, or something that stands behind a table. A child is drawn by its parent. */
static uint32_t cln_wrong_frames(uiFrame_t const *list, uint32_t count, uint32_t layer) {
    uint32_t wrong = 0;
    cln_layout(list, count, layer);
    FOR_LOOP(i, count) {
        cln_draws = cln_past_draws = 0;
        SCR_LayoutDrawFrame(SCR_Frame(i + 1));
        if (list[i].parent || (cln_draws && !cln_past_draws)) continue;
        fprintf(stderr, "a frame of type %u: %u draws, %u of them from past a table\n",
                (unsigned)list[i].flags.type, (unsigned)cln_draws, (unsigned)cln_past_draws);
        wrong++;
    }
    return wrong;
}

TEST(client_layout, a_number_past_its_table_names_no_art) {
    _Alignas(uiMultiselect_t) uint8_t tiles[sizeof(uiMultiselect_t) + sizeof(uiMultiselectItem_t)];
    _Alignas(uiBuildQueue_t) uint8_t queue[sizeof(uiBuildQueue_t) + 2 * sizeof(uiBuildQueueItem_t)];
    uiMultiselectItem_t const tile = { .image = MAX_IMAGES, .entity = 1, .flags = UI_MULTISELECT_ITEM_FOCUSED };
    uiBuildQueueItem_t const waiting[2] = { { .image = MAX_IMAGES }, { .image = MAX_IMAGES } };
    uiSimpleButton_t button = { .disabled = { .texture = 1, .font = MAX_FONTSTYLES } };
    uiLabel_t label = { .font = MAX_FONTSTYLES };
    uiListBox_t list = { .text.font = MAX_FONTSTYLES, .itemHeight = 0.02f, .selectedIndex = -1 };
    uiEditBox_t edit = { .font = MAX_FONTSTYLES };
    uiMessageQueue_t message = { .title_font = MAX_FONTSTYLES, .body_font = MAX_FONTSTYLES, .flags = UI_MESSAGE_OPEN };
    uiFrame_t const frames[] = {
        { .number = 1, .flags.type = FT_TEXTURE, .tex.index = MAX_IMAGES },
        { .number = 2, .flags.type = FT_SIMPLESTATUSBAR, .value = 1, .tex = { MAX_IMAGES, MAX_IMAGES } },
        { .number = 3, .flags.type = FT_COMMANDBUTTON, .tex.index = MAX_IMAGES },
        { .number = 4, .flags.type = FT_SPRITE, .tex.index = MAX_MODELS },
        { .number = 5, .flags.type = FT_BUILDQUEUE, .buffer = CLN_PAYLOAD(queue) },
        { .number = 6, .flags.type = FT_MULTISELECT, .buffer = CLN_PAYLOAD(tiles) },
        { .number = 7, .flags.type = FT_MULTISELECT, .buffer = CLN_PAYLOAD(tiles), .value = 0.01f,
          .tex = { MAX_IMAGES, MAX_IMAGES } },
        { .number = 8, .flags.type = FT_SIMPLEBUTTON, .text = "Menu", .buffer = CLN_PAYLOAD(button) },
        { .number = 9, .flags.type = FT_STRING, .text = "Gold", .buffer = CLN_PAYLOAD(label) },
        { .number = 10, .flags.type = FT_LISTBOX, .text = "Save", .buffer = CLN_PAYLOAD(list) },
        { .number = 11, .flags.type = FT_EDITBOX, .buffer = CLN_PAYLOAD(edit) },
        { .number = 12, .parent = 11, .flags.type = FT_TEXT, .text = "Name", .buffer = CLN_PAYLOAD(label) },
        { .number = 13, .flags.type = FT_MESSAGE_QUEUE, .text = "Quest", .buffer = CLN_PAYLOAD(message) },
    };
    uiFrame_t const cargo = { .number = 1, .flags.type = FT_SEGMENTED_STATUSBAR, .stat = ENT_CARGO,
                              .tex = { MAX_IMAGES, MAX_IMAGES } };

    memcpy(tiles, &(uiMultiselect_t){ .hp_bar = MAX_IMAGES, .mana_bar = MAX_IMAGES, .focus_highlight = MAX_IMAGES,
                                      .numcolumns = 6, .numitems = 1 }, sizeof(uiMultiselect_t));
    memcpy(tiles + sizeof(uiMultiselect_t), &tile, sizeof(tile));
    memcpy(queue, &(uiBuildQueue_t){ .itemoffset = 0.03f, .numitems = 2 }, sizeof(uiBuildQueue_t));
    memcpy(queue + sizeof(uiBuildQueue_t), waiting, sizeof(waiting));
    cln_begin();
    cl.ents[1].current = (entityState_t){ .model = 1, .flags = EF_HOVER_HEALTH | EF_OVERLAY_MANA,
        .stats = { [ENT_HEALTH] = 255, [ENT_MANA] = 255, [ENT_CARGO] = EntityCargoPack(1, 2) } };
    cl.hover_entity = 1;
    T_EQ(cln_wrong_frames(frames, sizeof(frames) / sizeof(*frames), LAYER_CONSOLE), 0);
    T_EQ(cln_wrong_frames(&cargo, 1, LAYER_WORLD_HOVER), 0);
    cln_end();
}

/* A selection panel says how many tiles it has. The client drew that many, wherever its payload ended. */
TEST(client_layout, a_selection_panel_ends_with_its_payload) {
    _Alignas(uiMultiselect_t) uint8_t data[sizeof(uiMultiselect_t) + 3 * sizeof(uiMultiselectItem_t)] = { 0 };
    uiMultiselect_t *const panel = (uiMultiselect_t *)data;
    uiFrame_t frame = { .number = 1, .flags.type = FT_MULTISELECT, .buffer = CLN_PAYLOAD(data) };
    cln_begin();
    panel->numcolumns = 6, panel->numitems = 3;
    cln_layout(&frame, 1, LAYER_CONSOLE);
    SCR_LayoutDrawFrame(&frame);
    uint32_t const three = cln_draws;
    T_ASSERT(three > 0);
    cln_draws = 0, frame.buffer.size -= sizeof(uiMultiselectItem_t); /* the third is no longer the panel's */
    SCR_LayoutDrawFrame(&frame);
    T_EQ(cln_draws * 3, three * 2);
    cln_draws = 0, frame.buffer.size = sizeof(uiMultiselect_t) - 1; /* nor is the count itself */
    SCR_LayoutDrawFrame(&frame);
    T_EQ(cln_draws, 0);
    cln_end();
}

/* A tile's unit is a 16-bit number and the table holds half of them. One past it has no life to show; the bar was as
 * long as the bytes found there said, or the game crashed. */
TEST(client_layout, a_tile_of_a_unit_past_the_table_has_an_empty_bar) {
    _Alignas(uiMultiselect_t) uint8_t data[sizeof(uiMultiselect_t) + sizeof(uiMultiselectItem_t)] = { 0 };
    uiMultiselect_t *const panel = (uiMultiselect_t *)data;
    uiFrame_t frame = { .number = 1, .flags.type = FT_MULTISELECT, .buffer = CLN_PAYLOAD(data) };
    cln_begin();
    panel->hp_bar = 1, panel->numcolumns = 6, panel->numitems = 1;
    cl.ents[MAX_CLIENT_ENTITIES - 1].current.stats[ENT_HEALTH] = 255;
    FOR_LOOP(past, 2) {
        panel->items[0].entity = MAX_CLIENT_ENTITIES - 1 + past;
        FOR_LOOP(framed, 2) {
            frame.tex.index = framed, frame.value = framed ? 0.01f : 0;
            cln_layout(&frame, 1, LAYER_CONSOLE);
            SCR_LayoutDrawFrame(&frame);
            if (framed) T_EQ(cln_draws, past ? 4 : 5); /* back, picture, its frame, the bar, what fills it */
            else T_FEQ(cln_bar_w, past ? 0 : 0.2f, 0.0001f);
        }
    }
    cln_end();
}

/* A payload shorter than its type is a frame that cannot be drawn. The missing end was read from the next frame's
 * bytes, and past the last frame from behind the layout. */
TEST(client_layout, a_payload_shorter_than_its_type_is_not_drawn) {
    uiBackdrop_t box = { .Background = 1, .BackgroundSize = 0.1f };
    uiHighlight_t shine = { .alphaFile = 1 };
    uiNameTag_t tag = { .background = box };
    uiTextArea_t area = { .background = box };
    uiListBox_t list = { .background = box, .itemHeight = 0.02f, .selectedIndex = -1 };
    uiCheckBox_t check = { .disabled = box };
    uiSimpleButton_t simple = { .disabled.texture = 1 };
    uiGlueTextButton_t button = { .disabled = box };
    struct { FRAMETYPE type; struct { handle_t data; uint32_t size; } whole; } const kinds[] = {
        { FT_HIGHLIGHT, CLN_PAYLOAD(shine) },
        { FT_BACKDROP, CLN_PAYLOAD(box) },
        { FT_NAMETAG, CLN_PAYLOAD(tag) },
        { FT_TEXTAREA, CLN_PAYLOAD(area) },
        { FT_LISTBOX, CLN_PAYLOAD(list) },
        { FT_MENU, CLN_PAYLOAD(list) },
        { FT_CHECKBOX, CLN_PAYLOAD(check) },
        { FT_GLUECHECKBOX, CLN_PAYLOAD(check) },
        { FT_SIMPLECHECKBOX, CLN_PAYLOAD(check) },
        { FT_SIMPLEBUTTON, CLN_PAYLOAD(simple) },
        { FT_BUTTON, CLN_PAYLOAD(button) },
        { FT_TEXTBUTTON, CLN_PAYLOAD(button) },
        { FT_POPUPMENU, CLN_PAYLOAD(button) },
        { FT_GLUEPOPUPMENU, CLN_PAYLOAD(button) },
        { FT_GLUETEXTBUTTON, CLN_PAYLOAD(button) },
        { FT_GLUEBUTTON, CLN_PAYLOAD(button) },
    };
    uint32_t wrong = 0;
    cln_begin();
    FOR_LOOP(i, sizeof(kinds) / sizeof(*kinds)) {
        uiFrame_t frame = { .number = 1, .flags.type = kinds[i].type, .color = COLOR32_WHITE,
                            .buffer = { kinds[i].whole.data, kinds[i].whole.size } };
        cln_layout(&frame, 1, LAYER_CONSOLE);
        SCR_LayoutDrawFrame(&frame);
        uint32_t const whole = cln_draws;
        cln_draws = 0, frame.buffer.size--;
        SCR_LayoutDrawFrame(&frame);
        if (whole && !cln_draws) continue;
        fprintf(stderr, "a frame of type %u: %u draws, %u without its last byte\n",
                (unsigned)frame.flags.type, (unsigned)whole, (unsigned)cln_draws);
        wrong++;
    }
    T_EQ(wrong, 0);
    cln_end();
}

/* Payloads are read outside the drawers too: to measure a name tag, to scroll a text, to light the button under the
 * pointer and to shift the text of a pressed one. */
TEST(client_layout, a_short_payload_is_not_read_outside_the_drawers) {
    uiNameTag_t tag = { .background.Background = 1 };
    uiTextArea_t area = { .background.Background = 1 };
    uiGlueTextButton_t button = { .highlight.alphaFile = 1, .pushedTextOffset = { 0.05f, 0 } };
    uiFrame_t const name = { .number = 1, .flags.type = FT_NAMETAG, .text = "Peon", .buffer = { &tag, sizeof(tag) - 1 } };
    uiFrame_t text = { .number = 1, .flags.type = FT_TEXTAREA, .text = "Hints", .buffer = CLN_PAYLOAD(area) };
    uiFrame_t pressed[] = {
        { .number = 1, .flags.type = FT_GLUETEXTBUTTON, .onclick = "menu", .buffer = CLN_PAYLOAD(button) },
        { .number = 2, .parent = 1, .flags.type = FT_TEXT, .text = "OK" },
    };

    cln_begin();
    SCR_Clear(NULL);
    cln_draws = 0;
    T_FEQ(SCR_LayoutRect(&name)->w, 0, 0.0001f);
    T_EQ(cln_draws, 0);

    cln_layout(&text, 1, LAYER_CONSOLE);
    T_ASSERT(SCR_LayoutTextAreaMaxScroll(&text) > 0);
    text.buffer.size--;
    T_FEQ(SCR_LayoutTextAreaMaxScroll(&text), 0, 0.0001f);

    FOR_LOOP(cut, 2) {
        pressed[0].buffer.size = sizeof(button) - cut;
        handle_t const window = cln_layout(pressed, 2, CLN_WINDOW);
        SCR_LayoutSetPointer(window, 1, true);
        SCR_LayoutDrawOverlay(window);
        T_EQ(cln_texts, 1);
        T_FEQ(cln_text_x, cut ? 0 : 0.05f, 0.0001f);
        T_EQ(cln_draws, cut ? 1 : 2); /* the text, and the light over a whole button */
    }
    cln_end();
}
