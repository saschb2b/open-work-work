#ifdef BZ_TESTS
/* Esc, Options, Video, Calibrate: the page about HDR, which edits client cvars like every page and takes its two readouts
 * and its remarks from the client (client/cl_hdr_window.inc). */
#include "test.h"
#include "t_options_dialog.h"
#include "common/options_pages.h"

/* The shown text under root that reads `text`; NULL when there is none. */
static frameDef_t const *thd_text(frameDef_t const *root, cstring_t text) {
    frameDef_t const *tree[OPT_DIALOG_TREE];
    uint32_t const count = UI_CollectFrameTree(root, tree, OPT_DIALOG_TREE);
    FOR_LOOP(i, MIN(count, OPT_DIALOG_TREE)) if (tree[i]->Type == FT_TEXT && tree[i]->Text && !strcmp(tree[i]->Text, text)) return tree[i];
    return NULL;
}

/* The button stands at the end of the HDR row, in line with the pop-ups, its row's words end before it, and it opens the
 * page; the list has no button for it. */
TEST(wc3_options_video, calibrate_ends_the_hdr_row_and_opens_its_page) {
    EscMenuOptionsPanel_t const *o = &hud.options;
    optDialog_t d;
    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options");
    T_ASSERT(!opt_action(o->OptionsPanel, MENU_OPTIONS_PAGE_COMMAND "video hdr"));
    opt_dialog_command(&d, "wc3_menu_options_video");
    frameDef_t const *button = opt_action(o->VideoPanel, UI_WINDOW_CVAR_TX_STEP_COMMAND_PREFIX "wc3_menu_options_video hdr");
    frameDef_t const *box = opt_control(o->VideoPanel, "r_hdr"), *words = opt_beside(o->VideoPanel, box);
    T_ASSERT(button && box && words);
    if (button && box && words) {
        T_ASSERT(!button->disabled && button->Points.y[FPP_MID].relativeTo == box && button->Points.x[FPP_MAX].relativeTo == box);
        T_FEQ(button->Points.x[FPP_MAX].offset, o->ResolutionValue->SetPoint.x, 0.0001f);
        T_FEQ(button->Height, o->EscOptionsParticlesMenu->Height, 0.0001f);
        T_ASSERT(words->Width > 0 && box->Width + words->Points.x[FPP_MIN].offset + words->Width + button->Width <= o->ResolutionValue->SetPoint.x + 0.0001f);
        frameDef_t const *text = UI_FindChildFrame((frameDef_t *)button, button->TextStorage);
        T_STREQ(button->Control.ShortcutKey, "B"); /* Cancel has Calibrate's C */
        T_STREQ(text ? text->Text : "", "Cali|Cffffffffb|Rrate"); /* small inside a word, as in retail's strings */
        if (text) { /* in the middle of the button, in the page's letters: a full button's sat on its lower edge */
            T_FEQ(text->Font.Size, words->Font.Size, 0.0001f);
            T_EQ(text->Font.Justification.Horizontal, FONT_JUSTIFYCENTER);
            T_FEQ(text->Font.Justification.Offset.y, 0, 0.0001f);
        }
    }
    opt_dialog_command(&d, "wc3_menu_options_video hdr");
    frameDef_t const *page = UI_GameMenuOptionsPanel(o, MENU_OPTIONS_HDR);
    T_ASSERT(page && !page->hidden && o->VideoPanel->hidden && !o->BottomButtonPanel->hidden);
    opt_dialog_command(&d, "wc3_menu_options_video");
    T_ASSERT(page && page->hidden && !o->VideoPanel->hidden);
    opt_dialog_end(&d);
}

/* Every way off the page leads back to Video, whose button opened it, and ends the page's own changes alone: a Cancel that
 * ended Video's with them would untick the HDR the player had just ticked there. From Video they lead to the list. */
TEST(wc3_options_video, hdr_calibration_leads_back_to_video) {
    EscMenuOptionsPanel_t const *o = &hud.options;
    char escape[32];
    optDialog_t d;
    snprintf(escape, sizeof(escape), "%s %u", UI_WINDOW_ESCAPE_COMMAND, (unsigned)BZ_WC3_WINDOW_MENU);
    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options_video hdr");
    T_STREQ(o->OptionsOKButton->OnClick, UI_WINDOW_CVAR_TX_STEP_ACCEPT_COMMAND_PREFIX "wc3_menu_options_video");
    T_STREQ(o->OptionsCancelButton->OnClick, UI_WINDOW_CVAR_TX_STEP_CANCEL_COMMAND_PREFIX "wc3_menu_options_video");
    opt_dialog_command(&d, escape);
    T_ASSERT(!o->VideoPanel->hidden && o->OptionsPanel->hidden);
    T_STREQ(o->OptionsOKButton->OnClick, UI_WINDOW_CVAR_TX_ACCEPT_COMMAND_PREFIX "wc3_menu_options");
    T_STREQ(o->OptionsCancelButton->OnClick, UI_WINDOW_CVAR_TX_CANCEL_COMMAND_PREFIX "wc3_menu_options");
    opt_dialog_command(&d, escape);
    T_ASSERT(o->VideoPanel->hidden && !o->OptionsPanel->hidden);
    opt_dialog_end(&d);
}

TEST(wc3_options_video, hdr_calibration_edits_client_cvars_and_reads_the_display) {
    EscMenuOptionsPanel_t const *o = &hud.options;
    optDialog_t d;
    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options_video hdr");
    frameDef_t const *page = UI_GameMenuOptionsPanel(o, MENU_OPTIONS_HDR), *note;
    T_ASSERT(page && opt_control(page, "r_hdr_peak") && opt_control(page, "r_hdr_white") && opt_control(page, "r_hdr_calibrate"));
    if (page && opt_control(page, "r_hdr_peak") && opt_control(page, "r_hdr_white") && opt_control(page, "r_hdr_calibrate")) {
        T_NOT_NULL(thd_text(page, "HDR Calibration"));
        T_STREQ(opt_control(page, "r_hdr_peak")->OnClick, UI_WINDOW_CVAR_SLIDER_PREFIX "r_hdr_peak 0:0 .08:300 .4:1000 .65:1800 .9:4000 1:10000");
        T_STREQ(opt_control(page, "r_hdr_white")->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "r_hdr_white 80 100 120 140 160 180 203 250");
        T_STREQ(opt_control(page, "r_hdr_calibrate")->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "r_hdr_calibrate 0 1 2 3");
        T_ASSERT(opt_control(page, "r_hdr_compare") && opt_control(page, "r_hdr_compare")->Type == FT_GLUECHECKBOX);
        T_ASSERT(!opt_control(page, "r_hdr") && !opt_control(page, "r_gamma")); /* the Video page's, whose Gamma row this copies */
        /* The client looks for these two texts and fills them in, and shows a remark's other words without HDR. */
        T_NOT_NULL(thd_text(page, UI_WINDOW_HDR_PEAK));
        T_NOT_NULL(thd_text(page, UI_WINDOW_HDR_SIGNAL));
        note = thd_text(page, "2. Keep checks just visible.");
        T_ASSERT(note && note->Tip);
        if (note && note->Tip) T_STREQ(note->Tip, UI_WINDOW_HDR_INACTIVE "2. Tick HDR on the Video page.");
    }
    opt_dialog_end(&d);
}

/* Image Quality's Choose opens the page about what Reforged draws, as Video's Calibrate does its own, and every way off
 * it leads back. */
TEST(wc3_options_video, choose_opens_the_kinds_of_reforged_art) {
    EscMenuOptionsPanel_t const *o = &hud.options;
    optDialog_t d;
    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options_quality");
    frameDef_t const *quality = UI_GameMenuOptionsPanel(o, MENU_OPTIONS_QUALITY);
    T_NOT_NULL(opt_action(quality, UI_WINDOW_CVAR_TX_STEP_COMMAND_PREFIX "wc3_menu_options_quality reforged"));
    opt_dialog_command(&d, "wc3_menu_options_quality reforged");
    frameDef_t *page = UI_GameMenuOptionsPanel(o, MENU_OPTIONS_REFORGED);
    T_ASSERT(page && !page->hidden && quality->hidden);
    T_STREQ(o->OptionsOKButton->OnClick, UI_WINDOW_CVAR_TX_STEP_ACCEPT_COMMAND_PREFIX "wc3_menu_options_quality");
    T_STREQ(o->OptionsCancelButton->OnClick, UI_WINDOW_CVAR_TX_STEP_CANCEL_COMMAND_PREFIX "wc3_menu_options_quality");
    T_STREQ(opt_control(page, "r_reforged_units")->OnClick, UI_WINDOW_CVAR_CHECKBOX_PREFIX "r_reforged_units");
    T_STREQ(OptionsPage_Find(page, "r_reforged_units", "Reforged")->Text, UI_SAMPLE_PREFIX "3");
    opt_dialog_command(&d, "wc3_menu_options_quality");
    T_ASSERT(page->hidden && !quality->hidden);
    opt_dialog_end(&d);
}
#endif
