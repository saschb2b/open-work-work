/* The Esc options dialog's original VideoPanel has exactly the controls calibration needs. Keep its slider,
 * four popups and five readouts, including the FDF's anchors, artwork, font, OK and Cancel transaction. */
static optionsMenuItem_t const esc_hdr_white[] = {
    { "80 nits", 80 }, { "100 nits", 100 }, { "120 nits", 120 }, { "140 nits", 140 },
    { "160 nits", 160 }, { "180 nits", 180 }, { "203 nits", 203 }, { "250 nits", 250 },
};
static optionsMenuItem_t const esc_hdr_pattern[] = {
    { "Scene", 0 }, { "1. White", 1 }, { "2. Highlights", 2 }, { "3. Shadows", 3 },
};
static optionsMenuItem_t const esc_hdr_compare[] = { { "Adjusted", 0 }, { "Saved", 1 } };
static optionsRow_t const esc_hdr_rows[] = {
    { "HDR:", "r_hdr", opt_hdr, 2, 0 },
    { "White level:", "r_hdr_white", esc_hdr_white, 8, 4 },
    { "Preview:", "r_hdr_calibrate", esc_hdr_pattern, 4, 0 },
    { "Compare:", "r_hdr_compare", esc_hdr_compare, 2, 0 },
};

static void EscHDRLabel(frameDef_t *panel, cstring_t name, cstring_t text) {
    frameDef_t *label = UI_FindChildFrame(panel, name);
    if (label) UI_SetText(label, "%s", text);
}

/* Put the common range in the first two thirds of the slider. The left edge returns to the display's peak. */
static frameDef_t *EscHDRPage(EscMenuOptionsPanel_t *o) {
    static struct { cstring_t active, inactive; } const guide[] = {
        { UI_WINDOW_HDR_SIGNAL, NULL },
        { "1. Match white to the room.", UI_WINDOW_HDR_INACTIVE "1. Enable display HDR." },
        { "2. Keep checks just visible.", UI_WINDOW_HDR_INACTIVE "2. Set HDR to On above." },
        { "If they stay clear, use Auto.", UI_WINDOW_HDR_INACTIVE "3. Click OK and restart." },
        { "3. Look for steps out of black.", UI_WINDOW_HDR_INACTIVE "Needs Wayland, MSAA off." },
    };
    frameDef_t *panel = UI_CloneFrameTree(o->VideoPanel, (frameDef_t *)o->VideoPanel->Parent);
    frameDef_t *slider = panel ? UI_FindChildFrame(panel, "GammaSlider") : NULL;
    if (!slider) {
        fprintf(stderr, "Options: no VideoPanel slider for HDR calibration\n");
        return NULL;
    }
    snprintf(panel->Name, sizeof(panel->Name), "HDRPanel");
    EscRows(panel, esc_hdr_rows, ESC_SLOTS);
    EscHDRLabel(panel, "VideoTitleText", "HDR Calibration");
    EscHDRLabel(panel, "GammaLabel", UI_WINDOW_HDR_PEAK);
    EscHDRLabel(panel, "GammaDarkLabel", "Auto");
    EscHDRLabel(panel, "GammaBrightLabel", "Peak");
    UI_SetHidden(UI_FindChildFrame(panel, "GammaNotch"), true);
    UI_SetEnabled(slider, true);
    UI_SetOnClick(slider, UI_WINDOW_CVAR_SLIDER_PREFIX "r_hdr_peak 0:0 .08:300 .4:1000 .65:1800 .9:4000 1:10000");
    FOR_LOOP(i, sizeof(guide) / sizeof(*guide)) {
        frameDef_t *label = EscFind(panel, "", esc_text_rows[i], "Label");
        frameDef_t *value = EscFind(panel, "", esc_text_rows[i], "Value");
        if (label) {
            UI_SetText(label, "%s", guide[i].active);
            label->Tip = guide[i].inactive;
            /* The client resolves the status after layout. Reserve the slider's width for the longest status. */
            if (!i) UI_SetSize(label, slider->Width, label->Height);
        }
        if (value) UI_SetHidden(value, true);
    }
    UI_SetHidden(panel, true);
    return panel;
}

/* The last category is retail's unused Network button. It is cloned while adding Graphics and Interface. */
static void EscHDRButton(frameDef_t *button) {
    if (!button) return;
    EscHDRLabel(button, "NetworkButtonText", "|CffffffffH|RDR Calibration");
    snprintf(button->Control.ShortcutKey, sizeof(button->Control.ShortcutKey), "H");
    UI_SetEnabled(button, true);
    UI_SetOnClick(button, MENU_OPTIONS_PAGE_COMMAND "video hdr");
}
