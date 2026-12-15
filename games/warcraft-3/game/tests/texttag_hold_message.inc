/* A change during a fade must not restore full opacity or restart the original lifespan. */
TEST(wc3_texttag_suspend, holds_current_opacity_and_resumes_with_edited_velocity) {
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.multicast) multicast = gi.multicast;
    __typeof__(game_test_media.FontIndex) font = game_test_media.FontIndex;
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n  texttag t = null\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  set t = CreateTextTag()\n"
        "  call SetTextTagText(t, \"hold\", 0.024)\n"
        "  call SetTextTagPos(t, 0., 0., 0.)\n"
        "  call SetTextTagColor(t, 255, 255, 255, 200)\n"
        "  call SetTextTagLifespan(t, 2.)\n"
        "  call SetTextTagFadepoint(t, 1.)\n"
        "  call SetTextTagAge(t, 1.5)\n"
        "  call SetTextTagPermanent(t, false)\n"
        "  call SetTextTagSuspended(t, true)\n"
        "endfunction\n"
        "function EditHeld takes nothing returns nothing\n"
        "  call SetTextTagVelocity(t, 0.05, -0.05)\n"
        "endfunction\n"
        "function ResumeHeld takes nothing returns nothing\n"
        "  call SetTextTagSuspended(t, false)\n"
        "endfunction\n"));
    gi.Write = texttag_capture_write, gi.multicast = texttag_capture_multicast;
    game_test_media.FontIndex = texttag_capture_font;
    FOR_LOOP(i, 2) {
        memset(&texttag_capture, 0, sizeof(texttag_capture));
        jass_callbyname(level.vm, i ? "ResumeHeld" : "EditHeld", false);
        T_EQ(texttag_capture.count, 18u);
        T_EQ((uint32_t)texttag_capture.integral[10] >> 24, 100u);
        T_EQ(texttag_capture.integral[13], i ? 500 : 0);
        T_EQ(texttag_capture.integral[14], 0);
        T_FEQ(texttag_capture.real[15], i ? 0.03f : 0, 0.0001f);
        T_FEQ(texttag_capture.real[16], i ? -0.03f : 0, 0.0001f);
        T_EQ(texttag_capture.integral[17], !i);
    }
    gi.Write = write, gi.multicast = multicast, game_test_media.FontIndex = font;
}
