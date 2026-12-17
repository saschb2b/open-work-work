/* The window owns the actual drawable. HDR may substitute a float target for exactly one frame. */
static GLuint hdr_target;
static int hdr_presents;
GLuint R_HDRBegin(GLuint drawable, float peak) { (void)peak; return hdr_target ? hdr_target : drawable; }
GLuint R_HDREnd(void) { hdr_presents++; return 0; }

TEST(renderer_frame, hdr_restores_drawable_and_follows_loss_of_headroom) {
    memset(&frame_test, 0, sizeof(frame_test));
    ri.CvarString = frame_cvar;
    drawable_dirty = false;
    hdr_target = 17;
    hdr_presents = 0;
    R_BeginFrame();
    T_EQ(r_default_framebuffer, 17);
    R_EndFrame();
    T_EQ(r_default_framebuffer, 0);
    T_EQ(hdr_presents, 1);
    hdr_target = 0;
    R_BeginFrame();
    T_EQ(r_default_framebuffer, 0);
    R_EndFrame();
    T_EQ(hdr_presents, 1);
    T_EQ(frame_test.swaps, 2);
}
