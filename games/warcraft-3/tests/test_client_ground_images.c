/*
 * test_client_ground_images.c - the pictures the game keeps on the ground as a client has them (client/cl_ground_images.c,
 * svc_ground_image, #3164): one comes, changes and goes, the oldest is drawn first, and one that is moved goes along with
 * the entities of its snapshot. Part of test-core.
 */
#include "../../client/client.h"
#include "../../client/cl_ground_images.h"
#include "shared/test.h"

void test_client_stubs_init(void);

static texture_t *const cgi_texture = (texture_t *)0x40; /* never read, only handed on */

/* The client is told of one in front of the snapshot `frame` + 1. */
static void cgi_tell(int frame, groundImage_t const *image) {
    uint8_t data[64];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    MSG_WriteByte(&msg, svc_ground_image);
    MSG_Write(&msg, image, ground_image_bytes(image));
    cl.frame.serverframe = frame;
    CL_ParseServerMessage(&msg);
    T_EQ(msg.readcount, msg.cursize);
}

/* What the renderer gets in snapshot `frame`, `part` of the way to the next. */
static renderGroundImage_t const *cgi_view(int frame, float part) {
    cl.frame.serverframe = frame;
    cl.viewDef.lerpfrac = part;
    CL_AddGroundImages(&cl.viewDef);
    return cl.viewDef.ground_images;
}

static groundImage_t cgi_image(uint32_t id, float x) {
    return (groundImage_t){ .id = id, .image = 3, .flags = GROUND_IMAGE_LOW, .origin = { x, 50, 0 }, .size = { 64, 32 },
                            .color = { 1, 2, 3, 4 } };
}

static void cgi_begin(void) {
    test_client_stubs_init();
    cl.pics[3] = cgi_texture;
}

TEST(client_ground_images, they_come_change_and_go_in_the_order_they_were_made) {
    cgi_begin();
    groundImage_t const late = cgi_image(9, 900), early = cgi_image(4, 400);
    cgi_tell(1, &late);
    cgi_tell(1, &early); /* shown later, made earlier */
    renderGroundImage_t const *drawn = cgi_view(2, 0);
    T_EQ(cl.viewDef.num_ground_images, 2u);
    T_FEQ(drawn[0].origin.x, 400, 0.001f);
    T_FEQ(drawn[1].origin.x, 900, 0.001f);
    T_ASSERT(drawn[0].texture == cgi_texture);
    T_FEQ(drawn[0].size.y, 32, 0.001f);
    T_EQ(drawn[0].color.a, 4);
    T_EQ(drawn[0].flags, GROUND_IMAGE_LOW);

    groundImage_t changed = early;
    changed.flags = GROUND_IMAGE_TOP;
    cgi_tell(2, &changed);
    drawn = cgi_view(3, 0);
    T_EQ(cl.viewDef.num_ground_images, 2u);
    T_EQ(drawn[0].flags, GROUND_IMAGE_TOP);

    cgi_tell(3, &(groundImage_t){ .id = 4, .flags = GROUND_IMAGE_GONE });
    cgi_tell(3, &(groundImage_t){ .id = 5, .flags = GROUND_IMAGE_GONE }); /* one it never had */
    drawn = cgi_view(4, 0);
    T_EQ(cl.viewDef.num_ground_images, 1u);
    T_FEQ(drawn[0].origin.x, 900, 0.001f);
    CL_ClearGroundImages(); /* the next map */
    cgi_view(4, 0);
    T_EQ(cl.viewDef.num_ground_images, 0u);
}

/* The lists grow, and none is lost. */
TEST(client_ground_images, a_script_may_make_hundreds) {
    cgi_begin();
    FOR_LOOP(i, 200) {
        groundImage_t const image = cgi_image(200 - i, 200 - i);
        cgi_tell(1, &image);
    }
    renderGroundImage_t const *drawn = cgi_view(2, 0);
    T_EQ(cl.viewDef.num_ground_images, 200u);
    FOR_LOOP(i, 200) T_FEQ(drawn[i].origin.x, i + 1, 0.001f);
}

/* A script that keeps a circle under a unit moves it ten times a second, and the unit goes smoothly between two
 * snapshots. The message comes in front of the snapshot it belongs to. */
TEST(client_ground_images, a_moved_one_goes_with_its_snapshot) {
    cgi_begin();
    groundImage_t image = cgi_image(1, 100);
    cgi_tell(1, &image);
    T_FEQ(cgi_view(2, 0.5f)->origin.x, 100, 0.001f); /* new, so it is where it was put */
    image.origin.x = 140;
    cgi_tell(2, &image);
    T_FEQ(cgi_view(2, 0.9f)->origin.x, 100, 0.001f); /* its snapshot is not here yet */
    T_FEQ(cgi_view(3, 0.25f)->origin.x, 110, 0.001f);
    T_FEQ(cgi_view(3, 1.0f)->origin.x, 140, 0.001f);
    T_FEQ(cgi_view(4, 0.0f)->origin.x, 140, 0.001f);
    image.origin.x = 180;
    cgi_tell(4, &image);
    image.color.a = 9; /* told twice before one snapshot */
    cgi_tell(4, &image);
    T_FEQ(cgi_view(5, 0.5f)->origin.x, 160, 0.001f);
    image.origin.x = 5000; /* put somewhere else */
    cgi_tell(5, &image);
    T_FEQ(cgi_view(6, 0.5f)->origin.x, 5000, 0.001f);
}

/* A cut message leaves the cursor where it was, and the rest of the packet is dropped with it. */
TEST(client_ground_images, one_that_is_cut_off_changes_nothing) {
    uint8_t data[64];
    groundImage_t const image = cgi_image(1, 100);
    cgi_begin();
    FOR_LOOP(size, sizeof(image)) {
        sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
        MSG_Write(&msg, &image, size);
        T_ASSERT(!CL_ParseGroundImage(&msg));
        T_EQ(msg.readcount, 0);
    }
    cgi_view(2, 0);
    T_EQ(cl.viewDef.num_ground_images, 0u);
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    MSG_WriteByte(&msg, svc_ground_image);
    MSG_Write(&msg, &image, GROUND_IMAGE_KEY_BYTES);
    CL_ParseServerMessage(&msg);
    T_EQ(msg.readcount, msg.cursize);
}
