#include "../menu_local.h"
#include "../menu_screen.h"
#include "../generated/map_list_box.h"
#include "../generated/custom_campaign_menu.h"
#include "common/w3_campaign.h"

/* The Custom Campaign screen (UI\FrameDef\Glue\CustomCampaignMenu.fdf, #575): the .w3n files of every Campaigns folder
 * in the glue MapListBox that fills the FDF's empty FileListFrame, as retail fills it at runtime; the selected
 * campaign's name, author, difficulty, mission count and description from its war3campaign.w3f; and OK, which opens
 * its missions on the campaign screen (single_player.c). docs/games/warcraft-3/file-docs/w3n.md. */

#define CUSTOM_CAMPAIGN_ROWS 15 // rows; FileListFrame's 0.3 height / 0.019 per row, less the MapListBox insets
#define CUSTOM_CAMPAIGN_LIST_BYTES 16384 // bytes; the NUL-separated names FS_GetFileList returns

static CustomCampaignMenu_t cc_frames;
static MapListBox_t cc_list_art;
static frameDef_t *cc_file_list;
static uiMapListState_t cc_files;

/* A campaign's war3campaign.w3f, its texts through war3campaign.wts into `strings` (the caller frees both with
 * W3N_FreeInfo and UI_FreeMapInfo); NULL, logged, when the file is no campaign. */
w3nInfo_t *UI_ReadCustomCampaign(cstring_t campaign, mapInfo_t *strings) {
    PATHSTR path;
    char err[160];
    void *data = NULL;
    w3nInfo_t *info = NULL;
    int size;

    memset(strings, 0, sizeof(*strings));
    snprintf(path, sizeof(path), "%s\\%s", campaign, W3N_STRINGS_FILE);
    if ((size = mi.FS_ReadFile(path, &data)) > 0 && data) {
        string_t text = mi.MemAlloc((size_t)size + 1);
        memcpy(text, data, (size_t)size), text[size] = '\0';
        UI_ParseTrigStrings(text, strings);
        mi.MemFree(text);
    }
    if (data) mi.FS_FreeFile(data), data = NULL;
    snprintf(path, sizeof(path), "%s\\%s", campaign, W3N_INFO_FILE);
    if ((size = mi.FS_ReadFile(path, &data)) <= 0 || !data)
        fprintf(stderr, "Custom campaign: %s has no %s\n", campaign, W3N_INFO_FILE);
    else if (!(info = W3N_DecodeInfo(data, (uint32_t)size, err, sizeof(err))))
        fprintf(stderr, "Custom campaign: %s: %s\n", path, err);
    if (data) mi.FS_FreeFile(data);
    return info;
}

/* The selected campaign's pane; OK only with a campaign to open. */
void CustomCampaign_SelectIndex(uint32_t index) {
    mapInfo_t strings;
    w3nInfo_t *info;
    char text[1024];

    if (index >= cc_files.count) return;
    cc_files.selected = index;
    info = UI_ReadCustomCampaign(cc_files.items[index].path, &strings);
    UI_ResolveMapInfoString(&strings, info ? info->name : cc_files.items[index].name, text, sizeof(text));
    UI_SetText(cc_frames.CampaignNameValue, "%s", text);
    UI_ResolveMapInfoString(&strings, info ? info->author : "", text, sizeof(text));
    UI_SetText(cc_frames.AuthorValue, "%s", text);
    UI_ResolveMapInfoString(&strings, info ? info->difficulty : "", text, sizeof(text));
    UI_SetText(cc_frames.DifficultyValue, "%s", text);
    UI_SetText(cc_frames.NumMissionsValue, "%u", info ? (unsigned)ARRAY_COUNT(info->buttons) : 0u);
    UI_ResolveMapInfoString(&strings, info ? info->description : "", text, sizeof(text));
    UI_SetText(cc_frames.MapDescValue, "%s", text);
    UI_SetEnabled(cc_frames.OKButton, info && !IS_ARRAY_EMPTY(info->buttons));
    W3N_FreeInfo(info);
    UI_FreeMapInfo(&strings);
}

cstring_t CustomCampaign_Selected(void) {
    return cc_files.selected < cc_files.count ? cc_files.items[cc_files.selected].path : NULL;
}

/* Every Campaigns folder's .w3n files, sorted by the filesystem; a name comes back with or without its folder. */
static void CustomCampaign_List(void) {
    char names[CUSTOM_CAMPAIGN_LIST_BYTES];
    int count = mi.FS_GetFileList(W3N_CAMPAIGNS_DIR, ".w3n", names, sizeof(names));

    memset(&cc_files, 0, sizeof(cc_files));
    for (cstring_t name = names; count-- > 0 && *name; name += strlen(name) + 1) {
        uiMapListItem_t *item = &cc_files.items[cc_files.count];
        if (cc_files.count == UI_MAX_MAP_LIST_ITEMS) {
            fprintf(stderr, "Custom campaign: more than %u campaigns; the rest are not listed\n", UI_MAX_MAP_LIST_ITEMS);
            break;
        }
        if (snprintf(item->path, sizeof(item->path), "%s%s", strpbrk(name, "\\/") ? "" : W3N_CAMPAIGNS_DIR "\\", name) >=
            (int)sizeof(item->path)) {
            fprintf(stderr, "Custom campaign: %s is too long a path; it is not listed\n", name);
            continue;
        }
        UI_DefaultMapName(item->path, item->name, sizeof(item->name));
        item->kind = UI_MAP_ITEM_TEXT, cc_files.count++;
    }
    cc_files.generation++;
}

/* The MapListBox clone survives navigation (the FDF tree outlives the screen), so it is found again by name. */
static bool CustomCampaign_Load(void) {
    MapListBox_t box = { 0 };

    if (!CustomCampaignMenu_Load(&cc_frames) || !MapListBox_Load(&box)) return false;
    if (!(cc_file_list = UI_FindChildFrame(cc_frames.FileListFrame, "CustomCampaignList")) &&
        (cc_file_list = UI_CloneFrameTree(box.MapListBox, cc_frames.FileListFrame))) {
        snprintf(cc_file_list->Name, sizeof(cc_file_list->Name), "CustomCampaignList");
        UI_SetPoint(cc_file_list, FRAMEPOINT_TOPLEFT, cc_frames.FileListFrame, FRAMEPOINT_TOPLEFT, 0, 0);
        UI_SetPoint(cc_file_list, FRAMEPOINT_BOTTOMRIGHT, cc_frames.FileListFrame, FRAMEPOINT_BOTTOMRIGHT, 0, 0);
    }
    if (!cc_file_list) fprintf(stderr, "Custom campaign: MapListBox did not load; the campaign list is empty\n");
    /* TODO: CustomCampaignMenu.fdf gives the campaign's name no anchor, so retail's own code places it (not measured,
     * #659): the pane's top-left, where MapInfoPane.fdf starts a map's name. AuthIcon is the seal of a Blizzard-signed
     * file, which the menu cannot check for a .w3n, so it stays hidden. */
    UI_SetPoint(cc_frames.CampaignNameValue, FRAMEPOINT_TOPLEFT, cc_frames.CampaignInfoPane, FRAMEPOINT_TOPLEFT, 0, 0);
    UI_SetHidden(cc_frames.AuthIcon, true);
    return cc_file_list && MapListBox_Bind(&cc_list_art, cc_file_list);
}

/* TODO: the difficulty pop-up (campaigns with W3N_VARIABLE_DIFFICULTY) is hidden: a custom campaign's maps play on
 * the campaign difficulty only once the game knows the campaign allows a choice (#659). */
static void CustomCampaign_Init(void) {
    CustomCampaign_List();
    UI_BindMapList(cc_file_list, &cc_files, NULL, CUSTOM_CAMPAIGN_ROWS, "menu_custom_campaign_select %u");
    UI_SetHidden(cc_frames.DifficultyPanel, true);
    UI_SetOnClick(cc_frames.OKButton, "menu_custom_campaign_play");
    UI_SetOnClick(cc_frames.CancelButton, "menu_game");
    UI_SetEnabled(cc_frames.OKButton, false);
    CustomCampaign_SelectIndex(0);
}

static void CustomCampaign_Draw(void) { UI_DrawFrame(cc_frames.CustomCampaignMenu); }

static cstring_t const custom_campaign_lft[] = {
    "GameSettingsPanel",
    NULL,
};

uiScreen_t customCampaignScreen = {
    .name = "custom-campaign",
    .left = custom_campaign_lft,
    .glue = { .panel = UI_GLUE_SINGLE_PLAYER, .tab = 1 },
    .load = CustomCampaign_Load,
    .init = CustomCampaign_Init,
    .draw = CustomCampaign_Draw,
};
