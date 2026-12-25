/*
 * t_script_images.c - the images and ubersplats a map's script lays on the ground (world/g_ground_images.c, #3164): who
 * sees one, how it lies, when an ubersplat is over and what the machines are told of it. The numbers of 1.29.2 are from
 * tools/parity/probes/input-images.j (docs/games/warcraft-3/script-images.md). Nothing was drawn of any before.
 */
#ifdef BZ_TESTS
#include "t_utils.h"

extern player_t *currentplayer;

#define SGI_HEARD 32 // messages; more than any of these tests has sent in one frame
#define SGI_PICTURE 7 // CS_IMAGES number of the test's picture
#define SGI_RELOADED 9 // its number after a load

typedef struct { uint32_t player; groundImage_t image; } sgiHeard_t;

/* What the machines were told in the last frame. */
static struct {
    sgiHeard_t list[SGI_HEARD];
    uint32_t count;
    groundImage_t next;
    bool open;
    int picture;
} sgi;

static void sgi_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE) sgi.open = *(int32_t const *)data == svc_ground_image;
    if (type != PF_DATA || !sgi.open) return;
    pfWriteData_t const *body = data;
    sgi.next = MAKE(groundImage_t, 0);
    memcpy(&sgi.next, body->data, MIN(body->size, sizeof(sgi.next)));
    T_EQ(body->size, ground_image_bytes(&sgi.next));
}

static void sgi_unicast(edict_t *ent) {
    if (sgi.open && sgi.count < SGI_HEARD) sgi.list[sgi.count++] = MAKE(sgiHeard_t, ent->client->ps.number, sgi.next);
    sgi.open = false;
}

static int sgi_image_index(cstring_t path) { return strcmp(path, "TestUI\\pic.blp") ? 0 : sgi.picture; }

static struct {
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    gameTestMedia_t media;
} sgi_old;

/* Players 0 and 1 are in the game. */
static void sgi_begin(void) {
    sgi_old.write = gi.Write, sgi_old.unicast = gi.unicast, sgi_old.media = game_test_media;
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    memset(&sgi, 0, sizeof(sgi));
    sgi.picture = SGI_PICTURE;
    game.clients[0].connected = game.clients[1].connected = true;
    game_test_media.ImageIndex = sgi_image_index;
    gi.Write = sgi_write, gi.unicast = sgi_unicast;
    level.time = 1000;
}

static void sgi_end(void) {
    gi.Write = sgi_old.write, gi.unicast = sgi_old.unicast, game_test_media = sgi_old.media;
    game.clients[0].connected = game.clients[1].connected = false;
    G_ClearScriptImages();
}

static void sgi_frame(uint32_t msec) {
    sgi.count = 0;
    level.time += msec;
    G_RunScriptImages();
}

/* The function of the script, and what the machines hear of it. */
static void sgi_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    sgi_frame(100);
}

/* What the player was told in the last frame, NULL for nothing; the last one of several. */
static groundImage_t const *sgi_heard(uint32_t player) {
    groundImage_t const *image = NULL;
    FOR_LOOP(i, sgi.count) if (sgi.list[i].player == player) image = &sgi.list[i].image;
    return image;
}

static bool sgi_gone(uint32_t player) {
    groundImage_t const *image = sgi_heard(player);
    return image && (image->flags & GROUND_IMAGE_GONE);
}

static char const sgi_script[] =
    "globals\n"
    "  image pic = null\n"
    "endglobals\n"
    "function Render takes nothing returns nothing\n"
    "  call SetImageRender(pic, true)\n"
    "endfunction\n"
    "function Always takes nothing returns nothing\n"
    "  call SetImageRenderAlways(pic, true)\n"
    "endfunction\n"
    "function NoRender takes nothing returns nothing\n"
    "  call SetImageRender(pic, false)\n"
    "endfunction\n"
    "function Hide takes nothing returns nothing\n"
    "  call ShowImage(pic, false)\n"
    "endfunction\n"
    "function Show takes nothing returns nothing\n"
    "  call ShowImage(pic, true)\n"
    "endfunction\n"
    "function Destroy takes nothing returns nothing\n"
    "  call DestroyImage(pic)\n"
    "endfunction\n"
    "function Low takes nothing returns nothing\n"
    "  call SetImageType(pic, 2)\n"
    "endfunction\n"
    "function High takes nothing returns nothing\n"
    "  call SetImageType(pic, 3)\n"
    "endfunction\n"
    "function Top takes nothing returns nothing\n"
    "  call SetImageType(pic, 1)\n"
    "endfunction\n"
    "function NoType takes nothing returns nothing\n"
    "  call SetImageType(pic, 5)\n"
    "endfunction\n"
    "function Colour takes nothing returns nothing\n"
    "  call SetImageColor(pic, 300, 64, -5, 128)\n"
    "endfunction\n"
    "function Flat takes nothing returns nothing\n"
    "  call SetImageConstantHeight(pic, true, 90.0)\n"
    "endfunction\n"
    "function OnGround takes nothing returns nothing\n"
    "  call SetImageConstantHeight(pic, false, 90.0)\n"
    "endfunction\n"
    "function OnWater takes nothing returns nothing\n"
    "  call SetImageAboveWater(pic, true, false)\n"
    "endfunction\n"
    "function OnClearWater takes nothing returns nothing\n"
    "  call SetImageAboveWater(pic, true, true)\n"
    "endfunction\n"
    "function HideFromSecond takes nothing returns nothing\n"
    "  if GetLocalPlayer() == Player(1) then\n"
    "    call ShowImage(pic, false)\n"
    "  endif\n"
    "endfunction\n"
    "function MoveForSecond takes nothing returns nothing\n"
    "  if GetLocalPlayer() == Player(1) then\n"
    "    call SetImagePosition(pic, 900.0, 800.0, 0.0)\n"
    "  endif\n"
    "endfunction\n"
    "function Move takes nothing returns nothing\n"
    "  call SetImagePosition(pic, 32.0, 16.0, 0.0)\n"
    "endfunction\n"
    "function OwnPicture takes nothing returns nothing\n"
    "  local string path = \"TestUI\\\\pic.blp\"\n"
    "  if GetLocalPlayer() == Player(1) then\n"
    "    set path = \"\"\n"
    "  endif\n"
    "  set pic = CreateImage(path, 64.0, 64.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 4)\n"
    "  call SetImageRenderAlways(pic, true)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set pic = CreateImage(\"TestUI\\\\pic.blp\", 100.0, 60.0, 5.0, 200.0, 300.0, 40.0, 50.0, 30.0, 7.0, 4)\n"
    "endfunction\n";

TEST(wc3_script_images, only_render_always_makes_one_appear) {
    sgi_begin();
    T_ASSERT(run_test_jass(sgi_script));
    sgi_frame(100);
    T_EQ(sgi.count, 0u); /* made, and nothing more */
    sgi_call("Render");
    T_EQ(sgi.count, 0u);
    sgi_call("Always");
    T_EQ(sgi.count, 2u);
    T_NOT_NULL(sgi_heard(0));
    T_NOT_NULL(sgi_heard(1));
    if (sgi_heard(0)) {
        groundImage_t const image = *sgi_heard(0);
        T_EQ(image.flags, GROUND_IMAGE_TERRAIN);
        T_EQ(image.image, SGI_PICTURE);
        T_FEQ(image.origin.x, 150.0f, 0.001f); /* the place less the origin */
        T_FEQ(image.origin.y, 270.0f, 0.001f);
        T_FEQ(image.origin.z, 0.0f, 0.001f); /* neither its place's height nor its own thickness */
        T_FEQ(image.size.x, 100.0f, 0.001f);
        T_FEQ(image.size.y, 60.0f, 0.001f);
        T_EQ(image.color.r + image.color.g + image.color.b + image.color.a, 4 * 255);
    }
    sgi_call("NoRender");
    T_EQ(sgi.count, 0u);
    sgi_call("Hide");
    T_EQ(sgi.count, 2u);
    T_ASSERT(sgi_gone(0) && sgi_gone(1));
    sgi_call("Show");
    T_EQ(sgi.count, 2u);
    T_ASSERT(!sgi_gone(0) && !sgi_gone(1));
    sgi_frame(100);
    T_EQ(sgi.count, 0u); /* once is enough */
    sgi_call("Destroy");
    T_EQ(sgi.count, 2u);
    T_ASSERT(sgi_gone(0) && sgi_gone(1));
    T_EQ(ARRAY_COUNT(level.script_images), 0u);
    sgi_call("Show"); /* of a picture that is gone */
    T_EQ(sgi.count, 0u);
    sgi_end();
}

TEST(wc3_script_images, what_a_script_sets_reaches_the_machines) {
    static struct { cstring_t call; uint32_t flags; float height; } const steps[] = {
        { "Always", GROUND_IMAGE_TERRAIN, 0.0f },
        { "Low", GROUND_IMAGE_LOW, 0.0f },
        { "High", GROUND_IMAGE_HIGH, 0.0f },
        { "Top", GROUND_IMAGE_TOP, 0.0f },
        { "Flat", GROUND_IMAGE_TOP | GROUND_IMAGE_FLAT, 90.0f },
        { "OnGround", GROUND_IMAGE_TOP, 0.0f },
        { "OnWater", GROUND_IMAGE_TOP | GROUND_IMAGE_SURFACE, 0.0f },
        { "OnClearWater", GROUND_IMAGE_TOP | GROUND_IMAGE_SURFACE | GROUND_IMAGE_WATER_ALPHA, 0.0f },
    };
    sgi_begin();
    T_ASSERT(run_test_jass(sgi_script));
    FOR_LOOP(i, sizeof(steps) / sizeof(*steps)) {
        sgi_call(steps[i].call);
        T_NOT_NULL(sgi_heard(1));
        if (!sgi_heard(1)) continue;
        T_EQ(sgi_heard(1)->flags, steps[i].flags);
        T_FEQ(sgi_heard(1)->origin.z, steps[i].height, 0.001f);
    }
    sgi_call("Colour");
    T_NOT_NULL(sgi_heard(0));
    if (sgi_heard(0)) {
        T_EQ(sgi_heard(0)->color.r, 255); T_EQ(sgi_heard(0)->color.g, 64);
        T_EQ(sgi_heard(0)->color.b, 0); T_EQ(sgi_heard(0)->color.a, 128);
    }
    sgi_call("NoType"); /* 0, 5 and 6 draw nothing */
    T_ASSERT(sgi_gone(0) && sgi_gone(1));
    sgi_call("Low");
    T_ASSERT(sgi_heard(0) && !sgi_gone(0));
    sgi_end();
}

/* A machine is told nothing of a picture its player does not see, and a script gives each player a place of their own. */
TEST(wc3_script_images, a_local_player_has_an_own_one) {
    sgi_begin();
    T_ASSERT(run_test_jass(sgi_script));
    sgi_call("Always");
    T_EQ(sgi.count, 2u);
    sgi_call("HideFromSecond");
    T_EQ(sgi.count, 1u);
    T_ASSERT(sgi_gone(1));
    T_EQ(ARRAY_COUNT(level.script_images), 1u); /* a bit for each player, and still one picture */
    sgi_call("MoveForSecond");
    T_EQ(sgi.count, 0u); /* it is hidden */
    sgi_call("Show");
    T_EQ(sgi.count, 1u); /* the first player's is as it was */
    T_NOT_NULL(sgi_heard(1));
    if (sgi_heard(1)) T_FEQ(sgi_heard(1)->origin.x, 850.0f, 0.001f);
    sgi_call("Move");
    T_EQ(sgi.count, 2u);
    T_ASSERT(sgi_heard(0) && sgi_heard(1));
    if (sgi_heard(0) && sgi_heard(1)) {
        T_FEQ(sgi_heard(0)->origin.x, -18.0f, 0.001f);
        T_FEQ(sgi_heard(1)->origin.x, -18.0f, 0.001f);
        T_EQ(sgi_heard(0)->id, sgi_heard(1)->id);
    }
    sgi_call("Destroy");
    T_ASSERT(sgi_gone(0) && sgi_gone(1));
    T_EQ(ARRAY_COUNT(level.script_images), 0u);
    sgi_call("OwnPicture"); /* the usual way to show one to a player alone: the others' has no file */
    T_EQ(sgi.count, 1u);
    T_ASSERT(sgi_heard(0) && !sgi_heard(1));
    sgi_end();
}

/* Birth, pause and decay are of three lengths, so that each end below names its parts. */
static char const sgi_splat_slk[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"Name\"\nC;X2;K\"Dir\"\nC;X3;K\"file\"\nC;X4;K\"BlendMode\"\nC;X5;K\"Scale\"\n"
    "C;X6;K\"BirthTime\"\nC;X7;K\"PauseTime\"\nC;X8;K\"Decay\"\n"
    "C;X1;Y2;K\"TEST\"\nC;X2;K\"TestUI\"\nC;X3;K\"pic\"\nC;X4;K1\nC;X5;K75\nC;X6;K1\nC;X7;K2\nC;X8;K4\nE\n";

typedef enum { SGI_KEEP, SGI_FINISH, SGI_RESET } sgiStep_t;

TEST(wc3_script_images, an_ubersplat_is_over_after_its_times) {
    static struct { bool paused, grown; sgiStep_t step; uint32_t at, over; } const lives[] = {
        { false, false, SGI_KEEP, 0, 7000 },
        { false, true, SGI_KEEP, 0, 6000 },
        { true, false, SGI_KEEP, 0, 0 }, /* forcePaused: never */
        { true, true, SGI_KEEP, 0, 0 },
        { false, false, SGI_FINISH, 500, 4500 }, /* the decay at once, from its birth on */
        { false, false, SGI_FINISH, 2000, 6000 },
        { true, false, SGI_FINISH, 2000, 6000 },
        { false, false, SGI_RESET, 3000, 9000 }, /* the pause again */
        { true, false, SGI_RESET, 3000, 0 },
    };
    slkTestData_t *rows = parse_slk_string(sgi_splat_slk), *old = G_SetSLKRows("UberSplatData", rows);
    sgi_begin();
    FOR_LOOP(i, sizeof(lives) / sizeof(*lives)) {
        uint32_t const start = level.time;
        uint32_t over = 0;
        G_AddScriptUbersplat(~0u, &MAKE(scriptUbersplat_t, .row = MAKEFOURCC('T', 'E', 'S', 'T'), .color = COLOR32_WHITE,
                                        .paused = lives[i].paused, .grown = lives[i].grown));
        T_EQ(ARRAY_COUNT(level.script_images), 1u);
        while (!over && level.time - start < 12000) {
            if (lives[i].step == SGI_FINISH && level.time - start == lives[i].at) G_FinishScriptUbersplat(level.script_images);
            if (lives[i].step == SGI_RESET && level.time - start == lives[i].at) G_ResetScriptUbersplat(level.script_images);
            sgi_frame(100);
            if (IS_ARRAY_EMPTY(level.script_images)) over = level.time - start;
        }
        T_EQ(over, lives[i].over);
        G_ClearScriptImages();
    }
    sgi_end();
    G_SetSLKRows("UberSplatData", old), free_slk_rows(rows);
}

/* The square its row makes, in the colour of the call. */
TEST(wc3_script_images, an_ubersplat_lies_as_its_row_says) {
    slkTestData_t *rows = parse_slk_string(sgi_splat_slk), *old = G_SetSLKRows("UberSplatData", rows);
    sgi_begin();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  ubersplat splat = null\n"
        "endglobals\n"
        "function Render takes nothing returns nothing\n"
        "  call SetUbersplatRender(splat, true)\n"
        "endfunction\n"
        "function Always takes nothing returns nothing\n"
        "  call SetUbersplatRenderAlways(splat, true)\n"
        "endfunction\n"
        "function Finish takes nothing returns nothing\n"
        "  call FinishUbersplat(splat)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set splat = CreateUbersplat(200.0, 300.0, \"TEST\", 255, 128, 0, 200, true, false)\n"
        "endfunction\n"));
    sgi_call("Render");
    T_EQ(sgi.count, 0u);
    sgi_call("Always");
    T_NOT_NULL(sgi_heard(0));
    if (sgi_heard(0)) {
        groundImage_t const image = *sgi_heard(0);
        T_EQ(image.flags, GROUND_IMAGE_TERRAIN | GROUND_IMAGE_ADDITIVE); /* BlendMode 1 */
        T_FEQ(image.origin.x, 125.0f, 0.001f);
        T_FEQ(image.origin.y, 225.0f, 0.001f);
        T_FEQ(image.size.x, 150.0f, 0.001f);
        T_FEQ(image.size.y, 150.0f, 0.001f);
        T_EQ(image.color.g, 128); T_EQ(image.color.a, 200);
    }
    sgi_call("Finish");
    T_EQ(sgi.count, 0u); /* no fade */
    sgi_frame(3800);
    T_EQ(sgi.count, 0u);
    sgi_frame(100);
    T_ASSERT(sgi_gone(0) && sgi_gone(1));
    sgi_end();
    G_SetSLKRows("UberSplatData", old), free_slk_rows(rows);
}

/* A guest that joins or comes back, and a replay's STATE record, which every seek starts from. */
TEST(wc3_script_images, a_machine_that_has_none_hears_of_all) {
    sgi_begin();
    G_FowInit();
    T_ASSERT(run_test_jass(sgi_script));
    game.clients[1].connected = false;
    sgi_call("Always");
    T_EQ(sgi.count, 1u);
    T_NOT_NULL(sgi_heard(0));
    game.clients[1].connected = true;
    sgi_frame(100);
    T_EQ(sgi.count, 1u);
    T_ASSERT(sgi_heard(1) && !sgi_gone(1));
    G_ResendScriptImages(1);
    sgi_frame(100);
    T_EQ(sgi.count, 1u);
    T_ASSERT(sgi_heard(1) && !sgi_gone(1));
    G_FowConnectPlayer(0);
    sgi.count = 0;
    globals.WritePlayerState(&g_edicts[0]);
    T_EQ(sgi.count, 1u);
    T_ASSERT(sgi_heard(0) && !sgi_gone(0));
    sgi_frame(100);
    T_EQ(sgi.count, 0u); /* the STATE changed nothing for the machines */
    G_FowShutdown();
    sgi_end();
}

TEST(wc3_script_images, a_save_keeps_them_and_their_handles) {
    cstring_t const path = Test_TempPath("wc3-script-images.bin");
    sgi_begin();
    T_ASSERT(run_test_jass(sgi_script));
    sgi_call("Always");
    sgi_call("MoveForSecond");
    T_EQ(ARRAY_COUNT(level.script_images), 2u);
    T_ASSERT(WriteGame(path));
    sgi_call("Destroy");
    sgi.picture = SGI_RELOADED;
    T_ASSERT(ReadGame(path));
    T_EQ(ARRAY_COUNT(level.script_images), 2u);
    game.clients[0].connected = game.clients[1].connected = true;
    sgi_frame(100);
    T_ASSERT(sgi_heard(0) && sgi_heard(1));
    if (sgi_heard(0) && sgi_heard(1)) {
        T_EQ(sgi_heard(0)->image, SGI_RELOADED);
        T_FEQ(sgi_heard(0)->origin.x, 150.0f, 0.001f);
        T_FEQ(sgi_heard(1)->origin.x, 850.0f, 0.001f);
    }
    sgi_call("Hide"); /* the script's variable still names it */
    T_ASSERT(sgi_gone(0) && sgi_gone(1));
    remove(path);
    sgi_end();
}
#endif
