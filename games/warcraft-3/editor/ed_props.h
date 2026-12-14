/*
 * ed_props.h - the Map Properties dialog (ed_props.c, docs/editor/map-properties.md): the Scenario menu's items that
 * open it on a page, the data World Editor's files give it, and the edit it and the Scenario dialog (ed_scen.h) make
 * (CMD_PROPS): copies of the map's files that OK compares and the document takes, war3map.j's World Editor parts
 * rewritten from war3map.w3i (w3_jassgen.c). ed_ui.c draws it and puts its items in the menu, ed_doc.c runs its edit,
 * ed_we.c has it read its data with the strings (ed_props_data.c).
 */
#ifndef ed_props_h
#define ed_props_h

#include "ed_local.h"
#include "games/warcraft-3/common/w3_props.h"
#include "games/warcraft-3/common/w3_jassgen.h"
#include "common/stb_slk.h"

#define ED_PROPS_FILES 4 // the files CMD_PROPS holds: war3map.w3i, war3map.wts, war3map.j and war3mapUnits.doo
#define ED_PROPS_J 2     // war3map.j's index of them: a change of it reloads the script window (ed_script.c)
#define ED_MAX_SCREENS 128  // [LoadingScreens] rows read: 1.29.2 has 98; one past this many is logged, left out
#define ED_MAX_CHOICES 48   // rows read of [MapSizes], [PrologueScreens], [SoundEnvironment], Weather.slk and
                            // EnvironmentSounds.slk, and imported models listed: 1.29.2's longest is Weather.slk's 21
#define ED_PROPS_KEY 16       // bytes; a numbered row's key: "Size08", "97"

/* The dialog's parts, each a key of a WorldEditLayout.txt section with _Pos and _Size after it (ed_mp_parts). */
typedef enum {
    MP_DLG, MP_TABS, MP_RESET, MP_PANE,
    MP_NAME_LABEL, MP_NAME, MP_SUGG_LABEL, MP_SUGG, MP_DESC_LABEL, MP_DESC, MP_AUTHOR_LABEL, MP_AUTHOR,
    MP_EXP_LABEL, MP_EXP_YESNO, MP_VER_LABEL, MP_VER, MP_EDVER_LABEL, MP_EDVER,
    MP_OPT_LABEL, MP_CHECKS, MP_FOG_CHECK, MP_FOG_BASE, MP_WEATHER_CHECK, MP_WEATHER_MENU, MP_SOUND_CHECK,
    MP_SOUND_MENU, MP_LIGHT_CHECK, MP_LIGHT_MENU, MP_WATER_CHECK, MP_WATER_BUTTON, MP_WATER_IMAGE, MP_DATASET_LABEL,
    MP_DATASET_MENU,
    MP_FOG_STYLE_LABEL, MP_FOG_STYLE_MENU, MP_FOG_START_LABEL, MP_FOG_START, MP_FOG_END_LABEL, MP_FOG_END,
    MP_FOG_DENSE_LABEL, MP_FOG_DENSE, MP_FOG_COLOR_LABEL, MP_FOG_COLOR_BUTTON, MP_FOG_COLOR_IMAGE,
    MP_BORDER_LABEL, MP_CENTER, MP_CAMERA_CHECK, MP_BOUNDS_CHECK, MP_SIZE_LABEL, MP_SIZE_DESC, MP_PLAY_LABEL,
    MP_FULL_LABEL,
    MP_SIZE_TEXT, MP_PLAY, MP_FULL,
    MP_LS_LABEL, MP_LS_DEFAULT, MP_LS_CUSTOM, MP_LS_CUSTOM_MENU, MP_LS_IMPORT, MP_LS_IMPORT_MENU, MP_LS_TITLE_LABEL,
    MP_LS_TITLE, MP_LS_SUB_LABEL, MP_LS_SUB, MP_LS_TEXT_LABEL, MP_LS_TEXT,
    MP_PR_LABEL, MP_PR_DEFAULT, MP_PR_CUSTOM, MP_PR_CUSTOM_MENU, MP_PR_TITLE_LABEL, MP_PR_TITLE, MP_PR_SUB_LABEL,
    MP_PR_SUB, MP_PR_TEXT_LABEL, MP_PR_TEXT,
    MP_COUNT
} edPropPart_t;

/* The numbers of WorldEditLayout.txt the dialog reads that are no part: the flags' checkbox height and their total, the
 * Size page's image side, its arrows' side and their gap from the image. */
typedef enum { MPV_CHECK_H, MPV_CHECKS_H, MPV_IMAGE, MPV_ARROW, MPV_ARROW_GAP, MPV_COUNT } edPropValue_t;

/* The dialog's strings: one key of UI\WorldEditStrings.txt each (ed_mp_keys). */
typedef enum {
    P_TAB_DESC, P_TAB_OPTIONS, P_TAB_SIZE, P_TAB_LOAD, P_TAB_PROLOGUE,
    P_RESET_DESC, P_RESET_OPTIONS, P_RESET_SIZE, P_RESET_LOAD, P_RESET_PROLOGUE,
    P_NAME, P_SUGGESTED, P_DESC, P_AUTHOR, P_EXPANSION, P_MAPVERSION, P_EDITORVERSION,
    P_OPTIONS, P_FLAG_HIDEMINIMAP, P_FLAG_DARKMASK, P_FLAG_CLIFFWAVES, P_FLAG_ROLLINGWAVES, P_FLAG_ITEMCLASS,
    P_USEFOG, P_FOGSTYLE, P_FOGZSTART, P_FOGZEND, P_FOGDENSITY, P_FOGCOLOR, P_SETFOGCOLOR,
    P_FOG_LINEAR, P_FOG_EXP1, P_FOG_EXP2,
    P_USEWEATHER, P_SOUNDENV, P_LIGHTENV, P_WATERCOLOR, P_WATERCOLOR_SET, P_GAMEDATASET,
    P_DATASET_DEFAULT, P_DATASET_CUSTOM, P_DATASET_MELEE,
    P_MODIFYCAMERABOUNDS, P_MODIFYMAPBOUNDS, P_MAPSIZE, P_SIZE, P_PLAYABLE, P_FULL, P_ADJUST_ADD, P_ADJUST_SUB,
    P_ERR_NOTMULTIPLE, P_WARN_MAPSIZE,
    P_LS_GRAPHIC, P_LS_DEFAULT, P_LS_CAMPAIGN, P_LS_IMPORT, P_LS_TITLE, P_LS_SUBTITLE, P_LS_TEXT,
    P_PR_GRAPHIC, P_PR_DEFAULT, P_PR_CAMPAIGN, P_PR_TITLE, P_PR_SUBTITLE, P_PR_TEXT,
    P_COUNT
} edPropString_t;

/* A [LoadingScreens] or [PrologueScreens] row, "expansion,WESTRING_KEY,sequence,model": whether only The Frozen Throne
 * has it (the rows after the //#LINENOBETA mark), its name, its model. */
typedef struct {
    uint32_t tft;
    char name[ED_MAX_STRING];
    PATHSTR model;
} edScreen_t;

/* A row of a choice: [MapSizes]' playable area and name, a weather effect's id and name, a sound environment's id and
 * name, [SoundEnvironment]'s tileset letter and the environment it starts with. */
typedef struct {
    uint32_t value;
    char id[ED_MAX_STRING], name[ED_MAX_STRING];
} edChoice_t;

/* What World Editor's data gives the dialog, read with the strings (ed_props_data.c's Ed_LoadProps); each part's
 * rectangle in the dialog's client area, its origin added. */
typedef struct {
    edRect_t parts[MP_COUNT];
    int32_t values[MPV_COUNT];
    char text[P_COUNT][ED_MAX_STRING];
    edScreen_t screens[ED_MAX_SCREENS], prologues[ED_MAX_CHOICES];
    uint32_t num_screens, num_prologues;
    edChoice_t sizes[ED_MAX_CHOICES], weather[ED_MAX_CHOICES], sounds[ED_MAX_CHOICES], defaults[ED_MAX_CHOICES];
    uint32_t num_sizes, num_weather, num_sounds, num_defaults;
    struct nk_color border, camera, fresh; /* [WorldEditColors] MapSizeDlg_BorderOverlay, _CameraBounds, _NewTerrain */
} edPropsData_t;

extern edPropsData_t edp;


/* CMD_PROPS: each file's bytes before OK and after, which undo and redo decode into the document's struct, and the
 * dialog's title the Edit menu names it by. A file the map lacks or keeps as read, or one OK left as it was, holds
 * none. The command owns them. */
typedef struct { ARRAY(uint8_t, bytes); } edBytes_t;

struct edProps {
    edBytes_t file[ED_PROPS_FILES][2];
    edString_t name;
};

/* What a properties dialog works on while it is up: copies of the files (NULL for one the map lacks or keeps as read),
 * which Cancel drops, and their bytes as it opened, which OK compares. */
typedef struct {
    union {
        void *file[ED_PROPS_FILES];
        struct { w3iFile_t *w3i; wtsFile_t *wts; blobFile_t *j; unitsFile_t *units; };
    };
    edBytes_t before[ED_PROPS_FILES];
} edCopies_t;

/* ed_props_data.c */
void Ed_LoadProps(stbIniCache_t const *strings);
/* ed_props.c */
bool Ed_HasProps(void);
void Ed_CmdMapDescription(void);
void Ed_CmdMapOptions(void);
void Ed_CmdMapSize(void);
void Ed_CmdLoadScreen(void);
void Ed_CmdPrologue(void);
void Ed_PropsFrame(void);
void Ed_PropsApply(struct edProps const *p, bool forward);
void Ed_PropsFree(struct edProps *p);
/* Copies of the open map's files; false, logged, when one does not write or read back (none is then held). */
bool Ed_WorkOpen(edCopies_t *w);
void Ed_WorkClose(edCopies_t *w);
/* OK: war3map.j's World Editor parts rewritten from the copy of war3map.w3i (a script not in World Editor's form is
 * left as it is, which the status bar says once a map), then what differs from the files as they opened becomes one
 * edit named name, which the document takes, and the copies go; nothing that differs, no edit. False, logged, when a
 * file does not write: the copies stay for the dialog. */
bool Ed_WorkOK(edCopies_t *w, edString_t name);
/* A copy of text in place of *at's, the old one freed; *at kept, logged, when memory runs out. */
void Ed_SetString(char **at, cstring_t text);

/* ed_we.c: a text file of the data as one string; NULL, logged, when the data has no such file; the rows of a table of
 * the data through its schema, 0, logged, when it has none; a dialog part, a WorldEditLayout.txt section's key with
 * _Pos and _Size after it, 0, logged, where the section has neither */
char *Ed_ReadText(cstring_t name);
uint32_t Ed_LoadSlk(cstring_t name, slkField_t const *schema, void **rows, size_t size);
void Ed_ReadPart(stbIniCache_t const *ini, cstring_t section, cstring_t key, edRect_t *r);
/* ed_props.c: the [MapSizes] name of a playable area of that many tiles (New Map shows it too) */
cstring_t Ed_SizeName(uint32_t area);
/* ed_tileset.c: a drop-down at r showing names[chosen], the names while it is open; the one picked, else -1 */
int32_t Ed_Combo(struct nk_rect r, cstring_t const *names, uint32_t count, uint32_t chosen);
/* ed_tileset.c: a drop-down's width w, or more where its widest name and the arrow need it (the editor's font is wider
 * than World Editor's, whose layout sizes the menus for its own) */
float Ed_ComboWidth(float w, float h, cstring_t const *names, uint32_t count);
#define ED_BUTTON_TEXT_PAD 12.0f // pixels; a button's room beside its text, Nuklear's button padding at both ends: a
                                 // button the layout sizes for World Editor's narrower font grows to this

#endif
