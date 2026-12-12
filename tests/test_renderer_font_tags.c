/* Text between '<' and '>' (issue #522). 1.29.2 has no tags in its text: a map's "-givegold <amount> (-gg)" draws
 * "<amount>", and so do "<>", an unclosed '<', a '<' inside a colour code and even "<Icon,1>" or an unresolved
 * "<hpea,Name>" (a probe map's DisplayTextToPlayer lines, docs/text-angle-brackets.md). The renderer consumes
 * only the one tag of its own, the game's "<Icon,N>" in text drawn with an icon table, and draws everything else,
 * measuring what it draws so centring and wrapping place it where it is drawn. */
#include "tests/test_font_build.h"

#define TAG_CHARS 4.5f // box advances; the wrap width: room for four boxes, not five

extern rect_t font_test_quads[64]; /* test_renderer_font.c's R_AddQuad records each drawn glyph's screen rect */
extern uint32_t font_test_quad_count;

static fbFont_t tag_fonts[] = {
    { "tag.ttf", { '<', '>', 'A' }, 1000, 800 }, /* '<', '>' and 'A': one 1000-unit box each */
};

static font_t *tag_font(void) {
    fb_use_fonts(tag_fonts, sizeof(tag_fonts) / sizeof(*tag_fonts));
    R_SetFontFallbacks(NULL, 0);
    return R_LoadFont("tag.ttf", FB_SIZE);
}

/* One box's advance (x) and one line's height (y): the size of "A". */
static vec2_t tag_box(font_t *font) { return R_GetTextSize(&MAKE(drawText_t, .font = font, .text = "A")); }

static drawText_t tag_text(font_t *font, cstring_t text) {
    float const width = TAG_CHARS * tag_box(font).x;
    return (drawText_t){
        .font = font, .text = text, .rect = { 0.0f, 0.0f, width, 1.0f }, .color = COLOR32_WHITE,
        .flags = DRAW_WORD_WRAP, .textWidth = width, .halign = FONT_JUSTIFYLEFT, .valign = FONT_JUSTIFYTOP,
    };
}

/* Glyphs R_DrawText emits for dt. */
static uint32_t tag_drawn(drawText_t const *dt) {
    font_test_quad_count = 0;
    R_DrawText(dt);
    return font_test_quad_count;
}

TEST(renderer_font_tags, a_word_in_angle_brackets_draws) {
    font_t *font = tag_font();
    drawText_t const dt = tag_text(font, "A<A>");
    T_EQ(tag_drawn(&dt), 4u);
    T_FEQ(R_GetTextSize(&dt).x, 4.0f * tag_box(font).x, 0.0001f);
}

TEST(renderer_font_tags, an_empty_pair_and_an_unclosed_bracket_draw) {
    font_t *font = tag_font();
    drawText_t const pair = tag_text(font, "<>"), open = tag_text(font, "A<A");
    T_EQ(tag_drawn(&pair), 2u);
    T_EQ(tag_drawn(&open), 3u); /* the text used to end at a '<' with no '>' after it */
    T_FEQ(R_GetTextSize(&open).x, 3.0f * tag_box(font).x, 0.0001f);
}

TEST(renderer_font_tags, brackets_inside_a_colour_code_draw) {
    font_t *font = tag_font();
    drawText_t const dt = tag_text(font, "|cffff0000<A>|rA");
    T_EQ(tag_drawn(&dt), 4u);
}

TEST(renderer_font_tags, an_icon_tag_draws_as_text_without_an_icon_table) {
    font_t *font = tag_font();
    texture_t const *icons[2] = { NULL, (texture_t const *)tag_fonts };
    drawText_t plain = tag_text(font, "A<Icon,1>A"), game = plain;
    plain.flags = game.flags = 0;
    game.icons = icons;
    T_EQ(tag_drawn(&plain), 10u); /* A < I c o n , 1 > A: the letters the box font lacks draw .notdef */
    T_EQ(tag_drawn(&game), 2u);   /* the game's own tag is an icon, drawn as an image, not as glyphs */
    T_ASSERT(R_GetTextSize(&game).x > 2.0f * tag_box(font).x);
}

TEST(renderer_font_tags, centring_measures_the_brackets) {
    font_t *font = tag_font();
    drawText_t left = tag_text(font, "<A>"), mid = left;
    mid.halign = FONT_JUSTIFYCENTER;
    T_EQ(tag_drawn(&left), 3u);
    float const x = font_test_quads[0].x;
    T_EQ(tag_drawn(&mid), 3u);
    /* Three boxes in a 4.5-box line leave 1.5 boxes, half of them before the text. */
    T_FEQ(font_test_quads[0].x - x, 0.75f * tag_box(font).x, 0.0001f);
}

TEST(renderer_font_tags, a_bracketed_word_wraps_as_a_word) {
    font_t *font = tag_font();
    vec2_t const box = tag_box(font);
    drawText_t const dt = tag_text(font, "AA <A>");
    /* "AA " fills three boxes; "<A>" needs three more and moves to the next line. */
    T_FEQ(R_GetTextSize(&dt).y, 2.0f * box.y, 0.0001f);
    T_EQ(tag_drawn(&dt), 6u);
    T_FEQ(font_test_quads[3].y - font_test_quads[0].y, box.y, 0.0001f);
}
