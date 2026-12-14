/*
 * r_backdrop.c — Single-mesh backdrop renderer.
 *
 * Builds all 9-slice quads (background + up to 8 edge/corner pieces) into
 * vertex arrays and draws them in at most 2 drawcalls (background texture,
 * edge texture), replacing per-piece DrawImageEx calls in the client layout
 * renderer.
 */

#include "r_local.h"
#include "r_game.h"

#define NUM_BACKDROP_CORNERS 8

static void backdrop_rects(rect_t const *screen, rect_t *rects, float corner_size) {
    /* Clamp corners to half the shorter side so compact frames (e.g. MultiBoard's 0.024 chrome with 0.0125 corners)
     * never overlap corners or produce inverted negative-size middle edge quads. */
    float const c = MAX(0.0f, MIN(corner_size, MIN(screen->w, screen->h) * 0.5f));
    float x[] = { 0, c, screen->w - c, screen->w };
    float y[] = { 0, c, screen->h - c, screen->h };
    FOR_LOOP(i, BACKDROP_SIZE) {
        rects[i].x = screen->x + x[i % 3];
        rects[i].y = screen->y + y[i / 3];
        rects[i].w = x[(i % 3) + 1] - x[i % 3];
        rects[i].h = y[(i / 3) + 1] - y[i / 3];
    }
}

static float backdrop_edge_tile(rect_t const *rect, BACKDROPCORNER edge, float imagesize) {
    switch (edge) {
        case BACKDROP_LEFT_EDGE:
        case BACKDROP_RIGHT_EDGE:
            return imagesize > 0 ? ceilf(rect->h / imagesize) : 1;
        case BACKDROP_TOP_EDGE:
        case BACKDROP_BOTTOM_EDGE:
            return imagesize > 0 ? ceilf(rect->w / imagesize) : 1;
        default:
            return 1;
    }
}

static bool backdrop_edge_flip(BACKDROPCORNER edge) {
    return edge == BACKDROP_TOP_EDGE || edge == BACKDROP_BOTTOM_EDGE;
}

static rect_t backdrop_edge_uv(float tile, int idx) {
    /* WC3 edge files hold 8 equal horizontal strips. */
    float const k = 1.0f / NUM_BACKDROP_CORNERS;
    return (rect_t){ idx * k, 0, k, tile };
}

void R_DrawBackdrop(drawBackdrop_t const *db) {
    rect_t rects[BACKDROP_SIZE];
    rect_t background;
    vertex_t vertices[(1 + NUM_BACKDROP_CORNERS) * 6];
    uint32_t num_vertices;
    BACKDROPCORNER const corners[NUM_BACKDROP_CORNERS] = {
        BACKDROP_LEFT_EDGE,
        BACKDROP_RIGHT_EDGE,
        BACKDROP_TOP_EDGE,
        BACKDROP_BOTTOM_EDGE,
        BACKDROP_TOP_LEFT_CORNER,
        BACKDROP_TOP_RIGHT_CORNER,
        BACKDROP_BOTTOM_LEFT_CORNER,
        BACKDROP_BOTTOM_RIGHT_CORNER,
    };
    size2_t backSize, edgeSize;

    if (!db || (!db->bg.texture && !db->edge.texture)) {
        return;
    }

    backdrop_rects(&db->screen, rects, db->corner.size);

    /* --- background quad (possibly tiled) --- */
    if (db->bg.texture) {
        backSize = R_GetTextureSize(db->bg.texture);

        background = db->screen;
        background.x += db->insets.left;
        background.y += db->insets.top;
        background.w -= db->insets.left + db->insets.right;
        background.h -= db->insets.top + db->insets.bottom;

        if (background.w > 0.0f && background.h > 0.0f) {
            rect_t bg_uv = { 0, 0, 1, 1 };
            if ((db->flags & DRAW_TILE) && db->backgroundSize > 0) {
                /* FDF tile spans include the insets; using raw texture pixels cropped inset button icons off-center. */
                float size = db->backgroundSize - (db->insets.left + db->insets.right + db->insets.top + db->insets.bottom) * 0.5f;
                if (size <= 0) {
                    fprintf(stderr, "R_DrawBackdrop: background size %g is consumed by insets\n", db->backgroundSize);
                    return;
                }
                bg_uv.w = background.w / size;
                bg_uv.h = background.h / size;
            } else if ((db->flags & DRAW_TILE) && backSize.width > 0 && backSize.height > 0) {
                bg_uv.w = background.w / (backSize.width / 1000.f);
                bg_uv.h = background.h / (backSize.height / 1000.f);
            }

            /* FDF mirroring is independent of tiling; untiled button art also uses it. */
            if (db->flags & DRAW_MIRRORED) {
                bg_uv.x = bg_uv.w;
                bg_uv.w = -bg_uv.w;
            }
            num_vertices = 0;
            R_AddQuad(vertices + num_vertices, &background, &bg_uv, db->bg.color, 0);
            num_vertices += 6;

            /* Opaque is opt-in (Q2 Draw_Pic keeps alpha); a translucent tint always blends. */
            R_DrawImageBatchEx(&(drawImageBatchParams_t){
                .texture = db->bg.texture,
                .shader = SHADER_UI,
                .alphamode = BLEND_MODE_BLEND,
                .vertices = vertices,
                .vertexCount = num_vertices,
                .repeat = (db->flags & DRAW_TILE) && (fabsf(bg_uv.w) > 1 || bg_uv.h > 1),
                .opaque = (db->flags & DRAW_BG_OPAQUE) && db->bg.color.a == 255,
            });
        }
    }

    /* --- edge/corner quads (batched into one drawcall) --- */
    if (db->edge.texture) {
        edgeSize = R_GetTextureSize(db->edge.texture);
        bool edge_repeat = false;

        num_vertices = 0;
        FOR_LOOP(i, NUM_BACKDROP_CORNERS) {
            BACKDROPCORNER const c = corners[i];
            if ((db->corner.flags & (1 << c)) == 0 || rects[c].w <= 0.0f || rects[c].h <= 0.0f)
                continue;

            float const tile = backdrop_edge_tile(rects + c, c, edgeSize.height / 1000.f);
            rect_t const uv = backdrop_edge_uv(tile, i);
            bool const flip = backdrop_edge_flip(c);

            if (tile > 1.0f) edge_repeat = true;
            R_AddQuad(vertices + num_vertices, rects + c, &uv, db->edge.color, 0);
            if (flip) {
                vec2_t tmp = vertices[num_vertices + 1].texcoord;
                vertices[num_vertices + 1].texcoord = vertices[num_vertices + 5].texcoord;
                vertices[num_vertices + 5].texcoord = tmp;
            }
            num_vertices += 6;
        }

        if (num_vertices > 0) {
            /* The 8 strips sit side by side in one texture, so its smaller mip levels blend each strip into its
               neighbours: edges keep level 0, as every UI image did before mips (docs/renderer-backend.md). */
            R_DrawImageBatchEx(&(drawImageBatchParams_t){ .texture = db->edge.texture, .shader = SHADER_UI, .alphamode = BLEND_MODE_BLEND, .vertices = vertices, .vertexCount = num_vertices, .repeat = edge_repeat, .atlas = true });
        }
    }
}
