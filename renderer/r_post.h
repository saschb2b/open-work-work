#ifndef r_post_h
#define r_post_h

#include "renderer/r_local.h"

/* The 3D view's post-processing and the frame's display gamma
 * (r_post.c, docs/video-and-graphics-options.md#post-processing). */

/* What R_PostComposite brings to the drawable: the offscreen view R_BeginScaledView rendered, where it goes, and the
 * view's clip rectangle (normalized drawable coordinates) the last pass keeps to. */
typedef struct {
    GLuint tex;
    size2_t size;
    GLuint drawable;
    size2_t native;
    rect_t clip;
} postComposite_t;

/* One full-screen pass of the 3D view's chain, in the order they run. */
typedef enum { R_POST_FXAA, R_POST_EASU, R_POST_RCAS, R_POST_COPY } postPass_t;

/* The settings the chain follows: r_fxaa, r_upscale (1 = FSR 1) and r_sharpen (0..100). */
typedef struct { bool fxaa; int upscale, sharpen; } postSettings_t;

#define R_POST_MAX_PASSES 3 // full-screen passes at most: FXAA at the render size, an upscale, a sharpen

/* The passes for a view rendered at `size` and shown at `native`, and the size each writes; none when nothing
 * applies and a blit will do. FXAA runs before the upscale, RCAS after it; bilinear scaling and FXAA alone end in
 * a copy, since the last pass must write the drawable's size. */
static inline uint32_t R_PostPlan(postSettings_t set, size2_t size, size2_t native, postPass_t *pass, size2_t *out) {
    bool const scaled = size.width != native.width || size.height != native.height;
    uint32_t n = 0;
    if (!set.fxaa && set.sharpen <= 0 && !(scaled && set.upscale == 1)) return 0;
    if (set.fxaa) pass[n] = R_POST_FXAA, out[n++] = size;
    if (scaled && set.upscale == 1) pass[n] = R_POST_EASU, out[n++] = native;
    if (set.sharpen > 0) pass[n] = R_POST_RCAS, out[n++] = native;
    if (out[n - 1].width != native.width || out[n - 1].height != native.height) pass[n] = R_POST_COPY, out[n++] = native;
    return n;
}

bool R_PostWanted(void);
bool R_PostComposite(postComposite_t const *in);
void R_PostGamma(GLuint drawable, size2_t size);
GLuint R_HDRBegin(GLuint drawable, float displayPeak);
void R_HDRCaptureScene(void);
int R_HDRPeak(void);
void R_CalibrateHDR(hdrCalibration_t const *preview);
void R_HDRScreenshot(void);
GLuint R_HDREnd(void);
void R_ShutdownPost(void);

#endif
