#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
void setup_test_world(void);

/* The shape of EscMenuOptionsPanel.fdf's GameplayPanel (names and anchor chains of 1.29.2's file; the retail file is
 * not in the fixture data), and the Video page's Shadows popup the client rows are copies of. */
static char const opt_gameplay_fdf[] =
    "Frame \"FRAME\" \"EscMenuOptionsPanel\" {\n"
    "  Width 0.5, Height 0.4,\n"
    "  Frame \"FRAME\" \"GameplayPanel\" {\n"
    "    Frame \"TEXT\" \"GameSpeedLabel\" { SetPoint TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05, }\n"
    "    Frame \"SLIDER\" \"GameSpeedSlider\" { Width 0.209, SetPoint TOPLEFT, \"GameSpeedLabel\", BOTTOMLEFT, 0.00375, -0.0025, }\n"
    "    Frame \"TEXT\" \"MouseScrollLabel\" { SetPoint TOPLEFT, \"GameSpeedLabel\", BOTTOMLEFT, 0.0, -0.025, }\n"
    "    Frame \"SLIDER\" \"MouseScrollSlider\" { Width 0.125, SetPoint TOPLEFT, \"MouseScrollLabel\", BOTTOMLEFT, 0.04275, -0.0025, }\n"
    "    Frame \"TEXT\" \"MouseScrollSlowLabel\" { SetPoint RIGHT, \"MouseScrollSlider\", LEFT, -0.00375, 0.0, }\n"
    "    Frame \"GLUECHECKBOX\" \"MouseScrollDisable\" { Width 0.024, Height 0.024, SetPoint TOPLEFT, \"MouseScrollSlowLabel\", BOTTOMLEFT, -0.00375, -0.01, }\n"
    "    Frame \"TEXT\" \"MouseScrollDisableLabel\" { SetPoint LEFT, \"MouseScrollDisable\", RIGHT, 0.005, 0.0, }\n"
    "    Frame \"TEXT\" \"KeyScrollLabel\" { SetPoint TOPLEFT, \"MouseScrollLabel\", BOTTOMLEFT, 0.0, -0.05, }\n"
    "    Frame \"SLIDER\" \"KeyScrollSlider\" { Width 0.125, SetPoint TOPLEFT, \"KeyScrollLabel\", BOTTOMLEFT, 0.04275, -0.0025, }\n"
    "    Frame \"GLUECHECKBOX\" \"TooltipsCheckBox\" { Width 0.024, Height 0.024, SetPoint TOPLEFT, \"KeyScrollLabel\", BOTTOMLEFT, 0.0, -0.023, }\n"
    "    Frame \"TEXT\" \"TooltipsLabel\" { SetPoint LEFT, \"TooltipsCheckBox\", RIGHT, 0.003, 0.0, }\n"
    "    Frame \"GLUECHECKBOX\" \"SubgroupCheckBox\" { Width 0.024, Height 0.024, SetPoint TOPLEFT, \"TooltipsCheckBox\", BOTTOMLEFT, 0.0, 0.0, }\n"
    "    Frame \"TEXT\" \"SubgroupLabel\" { SetPoint LEFT, \"SubgroupCheckBox\", RIGHT, 0.003, 0.0, }\n"
    "    Frame \"GLUECHECKBOX\" \"FormationToggleCheckBox\" { Width 0.024, Height 0.024, SetPoint TOPLEFT, \"SubgroupCheckBox\", BOTTOMLEFT, 0.0, 0.0, }\n"
    "    Frame \"TEXT\" \"FormationToggleLabel\" { SetPoint LEFT, \"FormationToggleCheckBox\", RIGHT, 0.003, 0.0, }\n"
    "    Frame \"GLUECHECKBOX\" \"HealthBarsCheckBox\" { Width 0.024, Height 0.024, SetPoint TOPLEFT, \"FormationToggleCheckBox\", BOTTOMLEFT, 0.0, 0.0, }\n"
    "    Frame \"TEXT\" \"HealthBarsLabel\" { Text \"Always show Health Bars\", SetPoint LEFT, \"HealthBarsCheckBox\", RIGHT, 0.003, 0.0, }\n"
    "    Frame \"TEXT\" \"CustomKeysLabel\" { SetPoint TOPLEFT, \"HealthBarsCheckBox\", BOTTOMLEFT, 0.0, -0.01125, }\n"
    "    Frame \"TEXT\" \"CustomKeysValue\" { SetPoint TOPRIGHT, \"CustomKeysLabel\", TOPLEFT, 0.216, 0.0, }\n"
    "    Frame \"TEXT\" \"DifficultyLabel\" { SetPoint TOPLEFT, \"CustomKeysLabel\", BOTTOMLEFT, 0.0, -0.01125, }\n"
    "    Frame \"TEXT\" \"DifficultyValue\" { SetPoint TOPRIGHT, \"DifficultyLabel\", TOPLEFT, 0.216, 0.0, }\n"
    "  }\n"
    "  Frame \"FRAME\" \"VideoPanel\" {\n"
    "    Frame \"POPUPMENU\" \"EscOptionsShadowsMenu\" {\n"
    "      Width 0.1375, Height 0.0245, SetPoint TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.2, -0.1,\n"
    "      PopupMenuFrame \"EscOptionsShadowsPopupMenuMenu\",\n"
    "      Frame \"MENU\" \"EscOptionsShadowsPopupMenuMenu\" { MenuItemHeight 0.02, MenuItem \"LOW\", -2, }\n"
    "    }\n"
    "  }\n"
    "}\n";

#define OPT_GAMEPLAY_FRAME(NAME) .NAME = UI_FindFrame(#NAME)

/* Parses the fixture and points `o` at its frames, as UI_LoadHudMenu does; t_difficulty_row.c shares it. */
bool opt_gameplay_load(EscMenuOptionsPanel_t *o) {
    char fdf[sizeof(opt_gameplay_fdf)];
    UI_ClearTemplates();
    memcpy(fdf, opt_gameplay_fdf, sizeof(fdf)); /* the parser writes into its buffer */
    if (!UI_ParseFDF_Buffer("t_options_gameplay.fdf", fdf)) return false;
    *o = (EscMenuOptionsPanel_t){
        OPT_GAMEPLAY_FRAME(EscMenuOptionsPanel), OPT_GAMEPLAY_FRAME(GameplayPanel), OPT_GAMEPLAY_FRAME(GameSpeedSlider),
        OPT_GAMEPLAY_FRAME(MouseScrollSlider), OPT_GAMEPLAY_FRAME(MouseScrollDisable),
        OPT_GAMEPLAY_FRAME(KeyScrollSlider), OPT_GAMEPLAY_FRAME(TooltipsCheckBox), OPT_GAMEPLAY_FRAME(TooltipsLabel),
        OPT_GAMEPLAY_FRAME(SubgroupCheckBox), OPT_GAMEPLAY_FRAME(SubgroupLabel),
        OPT_GAMEPLAY_FRAME(FormationToggleCheckBox), OPT_GAMEPLAY_FRAME(FormationToggleLabel),
        OPT_GAMEPLAY_FRAME(HealthBarsCheckBox), OPT_GAMEPLAY_FRAME(HealthBarsLabel),
        OPT_GAMEPLAY_FRAME(CustomKeysLabel), OPT_GAMEPLAY_FRAME(CustomKeysValue),
        OPT_GAMEPLAY_FRAME(DifficultyLabel), OPT_GAMEPLAY_FRAME(DifficultyValue),
        OPT_GAMEPLAY_FRAME(EscOptionsShadowsMenu),
    };
    return true;
}

/* The shown frame under root whose action is `action`. */
static frameDef_t *opt_gameplay_action(frameDef_t const *root, cstring_t action) {
    frameDef_t const *tree[128];
    uint32_t const count = UI_CollectFrameTree(root, tree, 128);
    FOR_LOOP(i, count) if (!tree[i]->hidden && !strcmp(tree[i]->OnClick, action)) return (frameDef_t *)tree[i];
    return NULL;
}

/* A window carries only shown frames and resolves an anchor only to one written before it (hud.c FindFrameNumber). */
static bool opt_gameplay_anchors_resolve(frameDef_t const *root) {
    frameDef_t const *tree[128];
    uint32_t const count = UI_CollectFrameTree(root, tree, 128);
    FOR_LOOP(i, count) FOR_LOOP(p, FPP_COUNT) {
        frameDef_t const *to[2] = { tree[i]->Points.x[p].relativeTo, tree[i]->Points.y[p].relativeTo };
        FOR_LOOP(k, 2) {
            bool found = !to[k] || to[k] == tree[i]->Parent;
            FOR_LOOP(j, i) found = found || tree[j] == to[k];
            if (!found) {
                fprintf(stderr, "t_options_gameplay: %s anchors on %s, not written before it\n", tree[i]->Name, to[k]->Name);
                return false;
            }
        }
    }
    return true;
}

static bool opt_gameplay_below(frameDef_t const *frame, frameDef_t const *above) {
    FOR_LOOP(i, FPP_COUNT) if (frame && frame->Points.y[i].used && frame->Points.y[i].relativeTo == above) return true;
    return false;
}

/* Esc, Options, Gameplay: every main-menu Gameplay row but Game Port changes its client cvar in a game, the same cvar
 * and scale as the main menu's (common/options_controls.h): the scroll sliders, Disable Mouse Scroll (checked is 0),
 * Enhanced Tooltips, Subgroup order modifier key below it, the Formation toggle below that, Always show Health Bars
 * below that, Automatically Save Replays below Health Bars, then Custom Keyboard Shortcuts and Difficulty. The client's
 * own settings are the Interface page's (issue #1214, t_options_pages.c), so none hangs below Difficulty. */
TEST(wc3_options_gameplay, ingame_gameplay_rows_set_live_cvars) {
    EscMenuOptionsPanel_t old_options = hud.options, *o = &hud.options;
    frameDef_t *mouse, *edge, *keys, *tips, *subs, *form, *health, *replays, *modern, *diff;
    frameDef_t const *tree[128];
    uint32_t count;

    setup_test_world();
    T_ASSERT(opt_gameplay_load(o));

    UI_ConfigureGameMenuGameplay(o);
    UI_SetGameMenuOptionsPage(o, MENU_OPTIONS_GAMEPLAY);

    mouse = opt_gameplay_action(o->GameplayPanel, UI_WINDOW_CVAR_SLIDER_PREFIX "cl_camera_mouse_scroll_speed 0:200 1:2600");
    keys = opt_gameplay_action(o->GameplayPanel, UI_WINDOW_CVAR_SLIDER_PREFIX "cl_camera_scroll_speed 0:200 1:2600");
    edge = opt_gameplay_action(o->GameplayPanel, UI_WINDOW_CVAR_CHECKBOX_PREFIX "cl_camera_edge_scroll 1 0");
    tips = opt_gameplay_action(o->GameplayPanel, UI_WINDOW_CVAR_CHECKBOX_PREFIX "cl_enhanced_tooltips");
    subs = opt_gameplay_action(o->GameplayPanel, UI_WINDOW_CVAR_CHECKBOX_PREFIX "cl_subgroup_order");
    form = opt_gameplay_action(o->GameplayPanel, UI_WINDOW_CVAR_CHECKBOX_PREFIX "cl_formation_toggle");
    health = opt_gameplay_action(o->GameplayPanel, UI_WINDOW_CVAR_CHECKBOX_PREFIX "cl_entity_overlay_default");
    replays = opt_gameplay_action(o->GameplayPanel, UI_WINDOW_CVAR_CHECKBOX_PREFIX "sv_replay_autosave");
    modern = opt_gameplay_action(o->GameplayPanel, UI_WINDOW_CVAR_CHECKBOX_PREFIX "ui_hud_mode");
    T_ASSERT(mouse == UI_FindFrame("MouseScrollSlider") && !mouse->disabled);
    T_ASSERT(keys == UI_FindFrame("KeyScrollSlider") && !keys->disabled);
    T_ASSERT(edge == UI_FindFrame("MouseScrollDisable") && !edge->disabled);
    T_ASSERT(tips == UI_FindFrame("TooltipsCheckBox") && !tips->disabled && !UI_FindFrame("TooltipsLabel")->hidden);
    T_ASSERT(subs == UI_FindFrame("SubgroupCheckBox") && !subs->disabled && !UI_FindFrame("SubgroupLabel")->hidden);
    T_ASSERT(form == UI_FindFrame("FormationToggleCheckBox") && !form->disabled && !form->hidden);
    T_ASSERT(!UI_FindFrame("FormationToggleLabel")->hidden);
    T_ASSERT(health == UI_FindFrame("HealthBarsCheckBox") && !health->disabled);
    T_NOT_NULL(replays);
    T_ASSERT(!modern); /* on the Interface page */
    T_ASSERT(UI_FindFrame("GameSpeedSlider")->disabled); /* the game's speed, not a client cvar */

    /* Every checkbox row keeps its place; the read-only Custom Keyboard Shortcuts row (a copy, the original hidden)
     * hangs below Automatically Save Replays. */
    T_ASSERT(UI_FindFrame("CustomKeysLabel")->hidden);
    T_ASSERT(opt_gameplay_below(tips, UI_FindFrame("KeyScrollLabel")));
    T_ASSERT(opt_gameplay_below(subs, tips));
    T_ASSERT(opt_gameplay_below(form, subs));
    T_ASSERT(opt_gameplay_below(health, form));
    T_ASSERT(opt_gameplay_below(replays, health) && !replays->disabled);
    T_ASSERT(o->CustomKeysLabel && !o->CustomKeysLabel->hidden && opt_gameplay_below(o->CustomKeysLabel, replays));
    T_ASSERT(o->CustomKeysValue && !o->CustomKeysValue->hidden && opt_gameplay_below(o->CustomKeysValue, o->CustomKeysLabel));
    diff = o->DifficultyLabel;
    T_ASSERT(diff && !diff->hidden && opt_gameplay_below(diff, o->CustomKeysLabel));
    count = UI_CollectFrameTree(o->GameplayPanel, tree, 128);
    FOR_LOOP(i, count) T_ASSERT(tree[i]->hidden || tree[i] == o->DifficultyValue || !opt_gameplay_below(tree[i], diff));
    if (replays) { /* its label hangs beside it as Health Bars' does, with retail's main-menu text */
        frameDef_t const *label = NULL;
        FOR_LOOP(i, count) /* LEFT on the box's RIGHT, centred on it; Difficulty below hangs TOPLEFT from it */
            if (tree[i]->Type == FT_TEXT && tree[i]->Points.y[FPP_MID].used && tree[i]->Points.y[FPP_MID].relativeTo == replays)
                label = tree[i];
        T_ASSERT(label && !label->hidden);
        if (label) { /* and wraps where the read-only values end: German's ran on to the dialog's frame */
            T_STREQ(label->Text, UI_GetString("AUTOSAVE_REPLAY"));
            T_FEQ(replays->Width + label->Points.x[FPP_MIN].offset + label->Width, 0.216f, 0.0001f);
        }
    }
    T_ASSERT(opt_gameplay_anchors_resolve(o->EscMenuOptionsPanel));

    UI_ClearTemplates();
    hud.options = old_options;
}
#endif
