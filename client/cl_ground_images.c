/*
 * cl_ground_images.c - the pictures the game keeps lying on the ground (svc_ground_image, common/ground_image.h).
 *
 * The game tells of each one as it comes, at every change and as it goes. This file keeps them in the order they were
 * made and hands all of them to the renderer every frame. One that is moved goes with the entities of its snapshot, so a
 * circle that a script keeps under a unit stays under it.
 */
#include "cl_ground_images.h"

#define GROUND_IMAGES_ROOM 64u // pictures; the lists grow by this many
#define GROUND_IMAGE_GLIDE 512.0f // world units in one frame of the game, ten times what the fastest unit walks: a
                                  // picture that went further was put there and is there at once

typedef struct {
    groundImage_t now; /* as it was told last */
    vec3_t from;       /* world units; its origin before that */
    bool moves;        /* it is still on its way from there */
    int told;          /* the last snapshot's number when it was told of: the one it belongs to comes behind it */
    int glides;        /* that one's number, 0 until it is here */
} clientImage_t;

static struct {
    clientImage_t *list;        /* by id, so the oldest first */
    renderGroundImage_t *drawn; /* as many: what the renderer gets */
    uint32_t count, room;
} images;

void CL_ClearGroundImages(void) { images.count = 0; }

/* Where picture `id` is in the list, or where it would go. */
static uint32_t CL_FindGroundImage(uint32_t id) {
    uint32_t low = 0, high = images.count;
    while (low < high) {
        uint32_t const mid = (low + high) / 2;
        if (images.list[mid].now.id < id) low = mid + 1;
        else high = mid;
    }
    return low;
}

static void CL_GrowGroundImages(void) {
    uint32_t const room = images.room + GROUND_IMAGES_ROOM;
    clientImage_t *list = MemAlloc((long)(room * sizeof(*list)));
    if (images.count) memcpy(list, images.list, images.count * sizeof(*list));
    SAFE_DELETE(images.list, MemFree);
    SAFE_DELETE(images.drawn, MemFree);
    images.list = list, images.room = room;
    images.drawn = MemAlloc((long)(room * sizeof(*images.drawn)));
}

static void CL_MoveGroundImage(clientImage_t *image, groundImage_t const *told) {
    bool const waits = image->moves && !image->glides && image->told == cl.frame.serverframe;
    if (!waits) image->from = image->now.origin; /* else told of again in front of the same snapshot */
    image->now = *told;
    image->moves = memcmp(&image->from, &told->origin, sizeof(image->from)) &&
                   Vector3_distance(&image->from, &told->origin) <= GROUND_IMAGE_GLIDE;
    image->told = cl.frame.serverframe, image->glides = 0;
}

bool CL_ParseGroundImage(sizeBuf_t *msg) {
    uint32_t const left = msg->cursize - msg->readcount;
    groundImage_t told = { 0 };
    if (left >= GROUND_IMAGE_KEY_BYTES) memcpy(&told, msg->data + msg->readcount, GROUND_IMAGE_KEY_BYTES);
    if (left < GROUND_IMAGE_KEY_BYTES || left < ground_image_bytes(&told)) {
        fprintf(stderr, "CL_ParseGroundImage: a picture is cut off after %u bytes\n", (unsigned)left);
        return false;
    }
    MSG_Read(msg, &told, ground_image_bytes(&told));
    uint32_t const at = CL_FindGroundImage(told.id);
    bool const known = at < images.count && images.list[at].now.id == told.id;
    if (told.flags & GROUND_IMAGE_GONE) {
        if (!known) return true;
        images.count--;
        memmove(images.list + at, images.list + at + 1, (images.count - at) * sizeof(*images.list));
        return true;
    }
    if (known) {
        CL_MoveGroundImage(images.list + at, &told);
        return true;
    }
    if (images.count == images.room) CL_GrowGroundImages();
    memmove(images.list + at + 1, images.list + at, (images.count - at) * sizeof(*images.list));
    images.list[at] = (clientImage_t){ .now = told };
    images.count++;
    return true;
}

/* Where it lies in the frame being drawn. A change is told in front of the snapshot it belongs to, and the picture goes
 * to its new place while that one's entities do, by the same share (viewDef_t.lerpfrac). */
static vec3_t CL_GroundImageOrigin(clientImage_t *image) {
    int const frame = cl.frame.serverframe;
    if (image->moves && frame == image->told) return image->from;
    if (image->moves && !image->glides) image->glides = frame;
    if (image->moves && frame == image->glides) return Vector3_lerp(&image->from, &image->now.origin, cl.viewDef.lerpfrac);
    image->moves = false;
    return image->now.origin;
}

void CL_AddGroundImages(viewDef_t *view) {
    FOR_LOOP(i, images.count) {
        groundImage_t const *now = &images.list[i].now;
        images.drawn[i] = (renderGroundImage_t){
            .texture = CL_Pic(now->image),
            .origin = CL_GroundImageOrigin(images.list + i),
            .size = now->size,
            .color = now->color,
            .flags = now->flags,
        };
    }
    view->num_ground_images = images.count, view->ground_images = images.drawn;
}
