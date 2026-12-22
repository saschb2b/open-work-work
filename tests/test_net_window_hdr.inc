/* Use the real transient-window hit tests, including the inactive state of a window on an SDR output. */
static int hdr_test_display(void) { return 1400; }

static void hdr_test_click(void) {
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_DOWN, 128, 256, 1));
    T_ASSERT(CL_WindowMouseEvent(MENU_MOUSE_UP, 128, 256, 1));
}

TEST(client_hdr, peak_edits_require_hdr_and_escape_restores_the_original) {
    test_client_stubs_init();
    CL_WindowClear();
    test_client_stubs_clear_cvars();
    test_ui_cvar("r_hdr_peak", "1200");
    test_ui_cvar("r_hdr_compare", "1");
    test_ui_cvar("r_hdr_calibrate", "2");
    test_send_window(50, 150, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE, 0.05f,
                     "Options", UI_WINDOW_CVAR_TX_BEGIN_COMMAND_PREFIX "wc3_menu_options");
    hdr_test_click();
    CL_WindowClose(50);
    test_send_slider_window(51, UI_WINDOW_CVAR_SLIDER_PREFIX "r_hdr_peak 0:0 1:4000");
    re.HDRPeak = NULL;
    hdr_test_click();
    T_EQ(Cvar_Integer("r_hdr_peak", 0), 1200);
    T_EQ(Cvar_Integer("r_hdr_compare", 0), 1);
    re.HDRPeak = hdr_test_display;
    hdr_test_click();
    T_EQ(Cvar_Integer("r_hdr_peak", 0), 1000);
    T_EQ(Cvar_Integer("r_hdr_compare", 1), 0);
    T_ASSERT(CL_WindowKeyEvent(K_ESCAPE, 0));
    T_EQ(Cvar_Integer("r_hdr_peak", 0), 1200);
    T_EQ(Cvar_Integer("r_hdr_calibrate", 1), 0);
    CL_WindowClear();
    test_client_stubs_init();
}

/* "Show the saved values" compares with what Cancel on the page brings back. The page opened again after OK starts from
 * what that OK kept, not from the values before its first visit. */
TEST(client_hdr, the_comparison_shows_what_cancel_brings_back) {
    test_client_stubs_init();
    CL_WindowClear();
    test_client_stubs_clear_cvars();
    test_ui_cvar("r_hdr_peak", "2000");
    test_ui_cvar("r_hdr_compare", "0");
    re.HDRPeak = hdr_test_display;
    FOR_LOOP(visit, 2) {
        test_send_window(52, 152, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE, 0.05f,
                         "Calibrate", UI_WINDOW_CVAR_TX_STEP_COMMAND_PREFIX "wc3_menu_options_video hdr");
        hdr_test_click();
        CL_WindowClose(52);
        test_send_slider_window(53, UI_WINDOW_CVAR_SLIDER_PREFIX "r_hdr_peak 0:0 1:4000");
        if (!visit) hdr_test_click();
        T_EQ(Cvar_Integer("r_hdr_peak", 0), 1000);
        Cvar_Set("r_hdr_compare", "1");
        CL_WindowMouseOver(128, 256); /* lays the window out */
        T_FEQ(SCR_Frame(1)->value, visit ? 0.25f : 0.5f, 0.0001f);
        CL_WindowClose(53);
        test_send_window(54, 154, UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE, 0.05f,
                         "OK", UI_WINDOW_CVAR_TX_STEP_ACCEPT_COMMAND_PREFIX "wc3_menu_options_video");
        hdr_test_click();
        CL_WindowClose(54);
        T_EQ(Cvar_Integer("r_hdr_compare", 1), 0);
    }
    CL_WindowClear();
    test_client_stubs_init();
}
