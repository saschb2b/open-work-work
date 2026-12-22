/* test_renderer_peer_cursor.inc — another player's cursor (r_peer_cursor.c, drawCursor_t.peer): the race's hand in its
 * player's colour, drawn beside the own cursor without touching that one's animation. Included by test_renderer_game.c
 * after the own cursor's tests, whose sprite and sequence stand-ins it shares. */
#include "renderer/r_async.h"

/* A cursor's texture, four texels by two. The first three are a green, a violet and a grey hand's, equally bright. */
static color32_t const rpc_art[] = {
    { 96, 148, 64, 255 }, { 110, 90, 148, 255 }, { 148, 148, 148, 255 }, { 9, 9, 9, 0 },
    { 0, 0, 0, 255 }, { 255, 255, 255, 255 }, { 64, 255, 255, 255 }, { 148, 148, 148, 77 },
};
static mdxSequence_t rpc_sequences[] = {
    { .name = "Normal", .interval = { 100, 300 } },
    { .name = "Target", .interval = { 500, 550 } },
    { .name = "TargetSelect", .interval = { 700, 900 } },
    { .name = "HoldItem", .interval = { 1000, 1200 } },
};
static texture_t *rpc_own;            /* that texture as the model's loader left it, in the cache */
static color32_t rpc_baked[8];        /* the texels last uploaded */
static texture_t const *rpc_drawn[2]; /* the model's textures while it was last drawn */
static uint32_t rpc_draws, rpc_reads, rpc_logs;
static bool rpc_unreadable;           /* the texture cannot be read back */
static struct { refImport_t ri; viewDef_t view; rect_t scene; size2_t drawable; } rpc_saved;

static bool R_TestPeerRead(texture_t const *texture, color32_t *pixels) {
    T_ASSERT(texture == rpc_own);
    rpc_reads++;
    if (!rpc_unreadable) memcpy(pixels, rpc_art, sizeof(rpc_art));
    return !rpc_unreadable;
}
static texture_t *R_TestPeerUpload(decodedTexture_t *decoded) {
    T_EQ(decoded->width, 4); T_EQ(decoded->height, 2);
    memcpy(rpc_baked, decoded->mips[0].pixels, sizeof(rpc_baked));
    return R_UploadDecodedTexture(decoded);
}
static void R_TestPeerSprite(drawSprite_t const *sprite, color32_t tint) {
    mdxModel_t const *mdx = sprite->model->mdx;
    rpc_draws++;
    FOR_LOOP(i, mdx->num_textures) rpc_drawn[i] = mdx->textures[i].resolved;
    R_TestCursorSprite(sprite, tint);
}
static int R_TestPeerLog(FILE *file, cstring_t format, ...) { return (void)file, (void)format, (int)++rpc_logs; }
#undef MDLX_DrawSpriteInstance
#define MDLX_DrawSpriteInstance R_TestPeerSprite
#define R_ReadTexture R_TestPeerRead
#define R_UploadDecodedTexture R_TestPeerUpload
#define fprintf R_TestPeerLog
#include "../games/warcraft-3/renderer/r_peer_cursor.c"
#undef fprintf
#undef R_UploadDecodedTexture
#undef R_ReadTexture
#undef MDLX_DrawSpriteInstance
#define MDLX_DrawSpriteInstance R_TestCursorSprite

/* Before RPC_CURSOR, which needs the texture. */
static void rpc_begin(void) {
    rpc_saved.ri = ri, rpc_saved.view = tr.viewDef, rpc_saved.scene = tr.uiScene, rpc_saved.drawable = tr.drawableSize;
    ri.MemAlloc = test_renderer_alloc; ri.MemFree = test_renderer_free;
    tr.viewDef.time = 5000, tr.viewDef.hud_ahead = 0;
    tr.uiScene = (rect_t){ 0 }, tr.drawableSize = (size2_t){ 0 };
    cursor_model = NULL; cursor_active_model = NULL; cursor_anim = NULL; cursor_restart = false;
    memset(&cursor_drawn, 0, sizeof(cursor_drawn)), memset(rpc_drawn, 0, sizeof(rpc_drawn));
    rpc_draws = rpc_reads = rpc_logs = peer_missing = 0, rpc_unreadable = false;
    R_ShutdownTextureCache();
    rpc_own = ri.MemAlloc(sizeof(*rpc_own));
    *rpc_own = (texture_t){ .texid = 71, .width = 4, .height = 2 };
    R_CacheLoadedTexture("hand.blp", rpc_own);
    R_RegisterTextureHandle(rpc_own);
}

static void rpc_end(void) {
    R_ShutdownTextureCache();
    cursor_active_model = NULL; cursor_anim = NULL;
    ri = rpc_saved.ri, tr.viewDef = rpc_saved.view, tr.uiScene = rpc_saved.scene, tr.drawableSize = rpc_saved.drawable;
}

/* A cursor as the four races have it: its art in the first texture, the held item's place in the second. */
#define RPC_CURSOR(MODEL) \
    mdxTexture_t MODEL##_textures[] = { { .path = "hand.blp", .texid = 71, .resolved = rpc_own }, { .replaceableID = 21, .texid = -1 } }; \
    mdxModel_t MODEL##_mdx = { .sequences = rpc_sequences, .num_sequences = 4, .textures = MODEL##_textures, .num_textures = 2 }; \
    model_t MODEL = { .modeltype = ID_MDLX, .mdx = &MODEL##_mdx }

static drawCursor_t rpc_peer(model_t const *model, uint16_t interaction, color32_t tint) {
    return (drawCursor_t){ .peer = true, .game = true, .model = model, .interaction = interaction, .tint = tint, .time = 5000 };
}

/* This client's own cursor, idle, at a time of its clock; answers how far its animation is. */
static uint32_t rpc_own_frame(model_t const *model, uint32_t time) {
    R_DrawCursor(&(drawCursor_t){ .game = true, .model = model, .tint = COLOR32_WHITE, .time = time });
    return R_HudTime() - cursor_drawn.start_time;
}

/* The peers' cursors shared the own one's state: each with another model or another pose restarted the own animation,
 * every frame, so a hand that moves (a map's own cursor) stood still while an ally pointed. */
TEST(renderer_cursor, peer_leaves_the_own_animation_as_it_was) {
    static struct { uint32_t time, frame; } const own[] = { { 100, 0 }, { 290, 190 }, { 315, 15 }, { 331, 16 }, { 351, 36 } };
    rpc_begin();
    RPC_CURSOR(hand); RPC_CURSOR(other);
    drawCursor_t const peers[] = {
        rpc_peer(&other, WC3_POINTER_IDLE, (color32_t){ 255, 3, 3, 255 }),
        rpc_peer(&hand, WC3_POINTER_TARGETING, (color32_t){ 0, 66, 255, 90 }),
        rpc_peer(&hand, WC3_POINTER_HOLDING, (color32_t){ 40, 40, 40, 255 }),
        rpc_peer(NULL, WC3_POINTER_IDLE, COLOR32_WHITE),
    };
    FOR_LOOP(i, 5) {
        T_EQ(rpc_own_frame(&hand, own[i].time), own[i].frame);
        T_STREQ(cursor_drawn.anim, "Normal"); T_EQ(cursor_drawn.scale, 0);
        T_EQ(cursor_tint.r, 255); T_EQ(cursor_tint.g, 255); T_EQ(cursor_tint.b, 255);
        FOR_LOOP(j, 4) R_DrawCursor(peers + j);
    }
    T_EQ(rpc_draws, 15);
    rpc_end();
}

/* The hand is drawn with a copy of its texture in the player's colour, made once for each colour; the tint has only the
 * alpha, by which the game fades a pointer. The own cursor, of the same model, keeps the race's own texture. */
TEST(renderer_cursor, peer_has_its_players_colour_and_alpha) {
    rpc_begin();
    RPC_CURSOR(hand);
    drawCursor_t red = rpc_peer(&hand, WC3_POINTER_IDLE, (color32_t){ 255, 3, 3, 128 });
    drawCursor_t const blue = rpc_peer(&hand, WC3_POINTER_TARGETING, (color32_t){ 0, 66, 255, 255 });
    T_ASSERT(R_DrawCursor(&red));
    texture_t const *const copy = rpc_drawn[0];
    T_ASSERT(copy && copy != rpc_own && copy->width == 4 && copy->height == 2); T_NULL(rpc_drawn[1]);
    FOR_LOOP(i, 8) { /* the last of each row is clear, so the black edge */
        color32_t const want = i % 4 == 3 ? COLOR32_BLACK : R_PeerCursorTexel(rpc_art[i], red.tint);
        T_ASSERT(!memcmp(rpc_baked + i, &want, sizeof(want)));
    }
    T_EQ(cursor_tint.r, 255); T_EQ(cursor_tint.g, 255); T_EQ(cursor_tint.b, 255); T_EQ(cursor_tint.a, 128);
    T_ASSERT(hand_textures[0].resolved == rpc_own); T_NULL(hand_textures[1].resolved);

    red.tint.a = 7;
    T_ASSERT(R_DrawCursor(&red));
    T_ASSERT(rpc_drawn[0] == copy); T_EQ(cursor_tint.a, 7);
    T_EQ(rpc_reads, 1);
    T_ASSERT(R_DrawCursor(&blue));
    T_ASSERT(rpc_drawn[0] != copy && rpc_drawn[0] != rpc_own); T_EQ(cursor_tint.a, 255);
    T_EQ(rpc_reads, 2);
    rpc_end();
}

/* A compressed texture cannot be read back. That is tried once for each colour; the hand is then its own one, tinted. */
TEST(renderer_cursor, peer_of_an_unreadable_texture_is_tinted) {
    rpc_begin();
    RPC_CURSOR(hand);
    drawCursor_t const red = rpc_peer(&hand, WC3_POINTER_IDLE, (color32_t){ 255, 3, 3, 200 });
    rpc_unreadable = true;
    FOR_LOOP(i, 3) T_ASSERT(R_DrawCursor(&red));
    T_EQ(rpc_reads, 1);
    T_ASSERT(rpc_drawn[0] == rpc_own);
    T_ASSERT(!memcmp(&cursor_tint, &red.tint, sizeof(cursor_tint)));
    rpc_end();
}

/* The poses are the own cursor's by the same interaction, except that a held item is not in the hand: the client draws
 * its icon beside it. They run on the client's clock, which a sprite loops or holds as the sequence says. */
TEST(renderer_cursor, peer_takes_the_pose_of_its_interaction) {
    static struct { uint16_t interaction; cstring_t anim; } const cases[] = {
        { WC3_POINTER_IDLE, "Normal" },
        { WC3_POINTER_TARGETING, "Target" },
        { WC3_POINTER_HOLDING, "Normal" },
        { WC3_POINTER_SIGNALING, "TargetSelect" },
    };
    rpc_begin();
    RPC_CURSOR(hand);
    tr.viewDef.hud_ahead = 40; /* a paused scene; sprites run on the HUD's clock */
    FOR_LOOP(i, 4) {
        drawCursor_t peer = rpc_peer(&hand, cases[i].interaction, (color32_t){ 255, 3, 3, 255 });
        peer.time = 1234567 + i;
        T_ASSERT(R_DrawCursor(&peer));
        T_STREQ(cursor_drawn.anim, cases[i].anim); T_NULL(cursor_drawn.skin);
        T_EQ(R_HudTime() - cursor_drawn.start_time, peer.time);
        T_ASSERT(cursor_drawn.id && cursor_drawn.id != &cursor_model);
    }
    rpc_end();
}

/* The tip is where the own cursor's would be, to the same half pixel, and the hand about it is smaller. */
TEST(renderer_cursor, peer_is_smaller_about_the_same_hotspot) {
    rpc_begin();
    RPC_CURSOR(hand);
    drawCursor_t peer = rpc_peer(&hand, WC3_POINTER_IDLE, (color32_t){ 255, 3, 3, 255 });
    drawCursor_t own = { .game = true, .model = &hand, .tint = COLOR32_WHITE, .time = 5000 };
    tr.uiScene = (rect_t){ -0.2f, 0, 1.2f, 0.6f }, tr.drawableSize = (size2_t){ 1920, 960 };
    own.origin = peer.origin = (vec2_t){ 0.403125f, 0.30078125f };
    T_ASSERT(R_DrawCursor(&own));
    vec2_t const tip = { cursor_drawn.x, cursor_drawn.y };
    T_FEQ(tip.x, 0.4034375f, 0.0000001f);
    T_ASSERT(R_DrawCursor(&peer));
    T_FEQ(cursor_drawn.x, tip.x, 0.0000001f); T_FEQ(cursor_drawn.y, tip.y, 0.0000001f);
    T_FEQ(cursor_drawn.scale, PEER_CURSOR_SCALE, 0.0001f);
    T_ASSERT(cursor_drawn.scale > 0.5f && cursor_drawn.scale < 1);
    rpc_end();
}

/* A structure in hand stands for the pointer (model 0), a missing model is an empty one, and alpha 0, which a sprite
 * takes for "no tint", is a pointer that has faded away. */
TEST(renderer_cursor, peer_without_a_cursor_draws_nothing) {
    rpc_begin();
    RPC_CURSOR(hand);
    model_t const empty = { 0 };
    model_t menu = hand;
    color32_t const red = { 255, 3, 3, 255 };
    drawCursor_t const none = rpc_peer(NULL, WC3_POINTER_IDLE, red), missing = rpc_peer(&empty, WC3_POINTER_IDLE, red);
    drawCursor_t const faded = rpc_peer(&hand, WC3_POINTER_IDLE, (color32_t){ 255, 3, 3, 0 });
    drawCursor_t const poseless = rpc_peer(&hand, WC3_POINTER_TARGETING, red);
    cursor_model = &menu; /* the menu's own cursor is no stand-in */
    hand_mdx.num_sequences = 1;
    T_ASSERT(!R_DrawCursor(&none));
    T_ASSERT(!R_DrawCursor(&missing));
    T_ASSERT(!R_DrawCursor(&faded));
    T_ASSERT(!R_DrawCursor(&poseless));
    T_EQ(rpc_draws, 0); T_NULL(cursor_drawn.model);
    cursor_model = NULL;
    rpc_end();
}

/* A map's own cursor may lack a pose. Each is reported once: two allies in two missing poses, drawn in turn every frame,
 * wrote two lines a frame as long as only the last one was remembered. */
TEST(renderer_cursor, peer_reports_a_missing_pose_once) {
    rpc_begin();
    RPC_CURSOR(hand);
    color32_t const red = { 255, 3, 3, 255 };
    drawCursor_t const aims = rpc_peer(&hand, WC3_POINTER_TARGETING, red), signals = rpc_peer(&hand, WC3_POINTER_SIGNALING, red);
    hand_mdx.num_sequences = 1;
    FOR_LOOP(i, 3) T_ASSERT(!R_DrawCursor(&aims) && !R_DrawCursor(&signals));
    T_EQ(rpc_logs, 2);
    rpc_end();
}

/* Missing art is the renderer's placeholder, which is recoloured like any other texture and never NULL. */
TEST(renderer_cursor, peer_with_missing_art_draws_the_placeholder) {
    texture_t *const saved = tr.texture[TEX_PLACEHOLDER];
    rpc_begin();
    RPC_CURSOR(hand);
    drawCursor_t const red = rpc_peer(&hand, WC3_POINTER_IDLE, (color32_t){ 255, 3, 3, 255 });
    drawCursor_t const blue = rpc_peer(&hand, WC3_POINTER_IDLE, (color32_t){ 0, 66, 255, 255 });
    tr.texture[TEX_PLACEHOLDER] = rpc_own; /* what R_LoadTexture answers, and logs, for a missing file */
    T_ASSERT(R_DrawCursor(&red) && rpc_drawn[0] && rpc_drawn[0] != rpc_own);
    rpc_unreadable = true;
    T_ASSERT(R_DrawCursor(&blue) && rpc_drawn[0] == rpc_own);
    rpc_end();
    tr.texture[TEX_PLACEHOLDER] = saved;
}

static bool rpc_same(color32_t a, color32_t b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

/* Only a texel's brightness counts. A tint multiplied the colours instead: a red player's cyan crosshair was black and
 * a pink player's green hand brown. */
TEST(renderer_cursor, peer_texel_is_the_players_colour_whatever_the_art_was) {
    color32_t const red = { 255, 3, 3, 200 }, green = { 32, 192, 0, 255 }, pink = { 229, 91, 176, 255 };
    uint8_t const middle = (uint8_t)(255 * PEER_TONE_MIDDLE + 0.5f);
    T_ASSERT(rpc_same(R_PeerCursorTexel(rpc_art[0], pink), R_PeerCursorTexel(rpc_art[2], pink)));
    T_ASSERT(rpc_same(R_PeerCursorTexel(rpc_art[1], pink), R_PeerCursorTexel(rpc_art[2], pink)));
    T_ASSERT(rpc_same(R_PeerCursorTexel((color32_t){ middle, 0, 0, 255 }, green), green));
    T_ASSERT(rpc_same(R_PeerCursorTexel((color32_t){ middle, middle, middle, 255 }, pink), pink));
    color32_t const cross = R_PeerCursorTexel(rpc_art[6], red);
    T_EQ(cross.r, 255); T_ASSERT(cross.g < 128 && cross.b < 128);
    /* The texel's own alpha stays, the player's is the tint's. */
    T_EQ(R_PeerCursorTexel(rpc_art[2], red).a, 255);
    T_EQ(R_PeerCursorTexel(rpc_art[7], red).a, 77);
    /* What is clear is black as well. The art has bright colours there, which filtering brought back as a grey line
     * around the black edge. */
    T_ASSERT(rpc_same(R_PeerCursorTexel((color32_t){ 230, 212, 175, 0 }, red), (color32_t){ 0, 0, 0, 0 }));
}

/* Dark lines stay black and lights go on towards white, so that the hand keeps its shape in every colour: in a tint of
 * coal or brown it was one dark blot. */
TEST(renderer_cursor, peer_texel_keeps_the_arts_light_and_shadow) {
    static color32_t const colors[] = { { 40, 40, 40, 255 }, { 78, 42, 4, 255 }, { 84, 0, 129, 255 }, { 235, 240, 255, 255 }, { 255, 252, 0, 255 } };
    FOR_LOOP(i, 5) {
        color32_t last = R_PeerCursorTexel(rpc_art[4], colors[i]);
        T_ASSERT(rpc_same(last, COLOR32_BLACK));
        for (int v = 1; v < 256; v++) {
            color32_t const now = R_PeerCursorTexel((color32_t){ (uint8_t)v, (uint8_t)v, (uint8_t)v, 255 }, colors[i]);
            T_ASSERT(now.r >= last.r && now.g >= last.g && now.b >= last.b);
            last = now;
        }
        T_ASSERT(last.r >= colors[i].r && last.g >= colors[i].g && last.b >= colors[i].b);
    }
    color32_t const coal = R_PeerCursorTexel(rpc_art[5], colors[0]);
    T_ASSERT(coal.r > 2 * colors[0].r && coal.r < 160); T_EQ(coal.r, coal.b);
}

/* A brown player's crosshair was not to be seen on earth. The black edge is one texel wide around what is drawn, and
 * not in the next cell of the sheet, where it would be a stray line beside another picture. */
TEST(renderer_cursor, peer_edge_goes_round_the_shape_within_its_cell) {
    enum { WIDTH = 2 * PEER_CURSOR_CELL, HEIGHT = 4, LAST = PEER_CURSOR_CELL - 1 };
    static char const *const want[HEIGHT] = { "#e  e", "e  e#", "   ee", "  e#e" }; /* columns 0, 1, LAST - 2, LAST - 1, LAST */
    static uint32_t const columns[] = { 0, 1, LAST - 2, LAST - 1, LAST };
    color32_t sheet[WIDTH * HEIGHT] = { 0 };
    sheet[0].a = sheet[WIDTH + LAST].a = sheet[3 * WIDTH + LAST - 1].a = 255;
    sheet[LAST].a = 100; /* a soft texel is no shape, but the edge takes it */
    FOR_LOOP(y, HEIGHT) {
        FOR_LOOP(i, 5) {
            bool const edge = R_PeerCursorEdge(sheet, (size2_t){ WIDTH, HEIGHT }, columns[i], y);
            T_EQ(edge, want[y][i] == 'e');
        }
        for (uint32_t x = PEER_CURSOR_CELL; x < WIDTH; x++) T_ASSERT(!R_PeerCursorEdge(sheet, (size2_t){ WIDTH, HEIGHT }, x, y));
    }
    /* Down the sheet as well: the first row of a cell has nothing to do with the last row of the one above. */
    color32_t tall[4 * (PEER_CURSOR_CELL + 1)] = { 0 };
    tall[4 * LAST + 1].a = 255;
    T_ASSERT(R_PeerCursorEdge(tall, (size2_t){ 4, PEER_CURSOR_CELL + 1 }, 1, LAST - 1));
    T_ASSERT(!R_PeerCursorEdge(tall, (size2_t){ 4, PEER_CURSOR_CELL + 1 }, 1, LAST + 1));
}
