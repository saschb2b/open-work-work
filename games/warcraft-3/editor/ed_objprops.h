/*
 * ed_objprops.h - the properties dialogs of placed objects (ed_objprops.c, docs/editor/object-properties.md): World
 * Editor's Unit Properties for a unit, building, hero, item or start location of war3mapUnits.doo and its Doodad
 * Properties for a doodad or destructable of war3map.doo. A double-click on a placed object or the Edit menu's Edit
 * Properties opens the one for the selection; its OK is one edit (CMD_MODIFY, ed_doc.c's Ed_Modify). Its parts come
 * from UI\WorldEditLayout.txt's [UnitPropertiesDialog] and [DoodadPropsDialog], its texts from UI\WorldEditStrings.txt
 * (ed_objprops_data.c, read with the strings in ed_we.c).
 */
#ifndef ed_objprops_h
#define ed_objprops_h

#include "ed_local.h"

#define ED_OBJ_NUMBER 16   // bytes; a number field's text: "-2147483648" and its end
#define ED_OBJ_COLORS 12   // the custom colour menu's colours after None: WESTRING_UNITCOLOR_00 to _11, the 12 players
                           // a map of 1.29.2 has
#define ED_OBJ_INV 6       // inventory slots the Inventory page lists: a hero's (UnitData.slk's AInv, 6 slots)
#define ED_OBJ_VARIATIONS 32 // the variation menu's entries at most: 1.29.2's Doodads.slk numVar is at most 10
#define ED_ABIL_GOLD MAKEFOURCC('A', 'g', 'l', 'd') // UnitAbilities.slk abilList: a gold mine, with a gold amount (the
                                                    // dialog's and the Inspector's Gold Amount)

/* The dialogs' parts: keys of [UnitPropertiesDialog] (OU_) and [DoodadPropsDialog] (OD_) with _Pos and _Size after
 * them (ed_objprops_data.c's ed_obj_parts), each relative to its area as the file says. */
typedef enum {
    OU_DLG, OU_TABS, OU_PANE, OU_ICON, OU_NAME,
    OU_OWNER_LABEL, OU_OWNER_MENU, OU_ROT_LABEL, OU_ROT_EDIT, OU_HP_LABEL, OU_HP_INFO, OU_HP_EDIT,
    OU_MANA_LABEL, OU_MANA_INFO, OU_MANA_EDIT, OU_LEVEL_LABEL, OU_LEVEL_INFO, OU_LEVEL_EDIT,
    OU_ATT_AREA, OU_ATT_CHECK, OU_STR_LABEL, OU_STR_EDIT, OU_AGI_LABEL, OU_AGI_EDIT, OU_INT_LABEL, OU_INT_EDIT,
    OU_ACQ_LABEL, OU_ACQ_NORMAL, OU_ACQ_CAMP, OU_RES_LABEL, OU_RES_EDIT,
    OU_WG_ACTIVE, OU_WG_LABEL, OU_WG_MENU, OU_COLOR_LABEL, OU_COLOR_MENU,
    OU_DROP_CHECK, OU_DROP_TYPE, OU_DROP_TABLE_LABEL, OU_DROP_TABLE_MENU, OU_DROP_EDIT, OU_DROP_LIST,
    OU_INV_LABEL, OU_INV_SLOTS, OU_INV_BUTTON, OU_INV_IMAGE, OU_INV_NAME,
    OD_DLG, OD_TABS, OD_PANE, OD_ICON, OD_NAME,
    OD_VAR_LABEL, OD_VAR_MENU, OD_ROT_LABEL, OD_ROT_EDIT, OD_SCALE_LABEL,
    OD_SX_LABEL, OD_SX_EDIT, OD_SY_LABEL, OD_SY_EDIT, OD_SZ_LABEL, OD_SZ_EDIT, OD_HP_LABEL, OD_HP_INFO, OD_HP_EDIT,
    OD_DROP_CHECK, OD_DROP_TYPE, OD_DROP_TABLE_LABEL, OD_DROP_TABLE_MENU, OD_DROP_EDIT, OD_DROP_LIST,
    OP_PARTS
} edObjPart_t;

/* The areas of a dialog's General page, top to bottom in the file's order; each is its <name>AreaH high
 * (ed_obj_heights). The name areas (OA_NAME, OA_DNAME) sit in the band over the tabs instead, on every page, and the
 * attributes at AttArea_Pos beside the facing and the hit points. */
typedef enum {
    OA_NAME, OA_OWNER, OA_ROT, OA_HP, OA_MANA, OA_LEVEL, OA_ACQ, OA_RES, OA_WAYGATE, OA_COLOR,
    OA_DNAME, OA_VAR, OA_DROT, OA_SCALE, OA_DHP, OA_INV_ROW,
    OA_COUNT
} edObjArea_t;

/* The dialogs' strings: one key of UI\WorldEditStrings.txt each (ed_obj_keys). */
typedef enum {
    O_UNITPROPS, O_DOODPROPS,
    O_TAB_GENERAL, O_TAB_INVENTORY, O_TAB_DROPS, O_DTAB_GENERAL, O_DTAB_DROPS,
    O_OWNER, O_ROTATION, O_HITPOINTS, O_HPINFO, O_MANA, O_MPINFO, O_LEVEL, O_LEVELINFO,
    O_DEFATTS, O_STR, O_AGI, O_INT, O_ACQUIRE, O_AR_NORMAL, O_AR_CAMP, O_GOLD,
    O_WAYGATE, O_WAYGATE_DEST, O_NOREGIONS, O_COLOR, O_NONE,
    O_DROPS, O_DROPS_FROMMAP, O_DROPS_CUSTOM, O_DROPS_TABLE, O_DROPS_NOTABLES, O_DROPS_EDIT, O_DROPS_SET,
    O_DROPS_NEWSET, O_DROPS_DELSET, O_DROPS_NEWITEM, O_DROPS_DELITEM, O_DROPS_EDITITEM,
    O_INVENTORY, O_INVSLOT, O_VARIATION, O_DROTATION, O_SCALE, O_SX, O_SY, O_SZ, O_DLIFE, O_DHPINFO,
    O_COLOR_00,
    O_COUNT = O_COLOR_00 + ED_OBJ_COLORS
} edObjString_t;

/* What World Editor's data gives the dialogs (ed_objprops_data.c's Ed_LoadObjProps): each part's rectangle as the
 * file gives it, each area's height, the texts, and Units\MiscData.txt's MaxHeroLevel for the level's "of %d". */
typedef struct {
    edRect_t parts[OP_PARTS];
    int32_t heights[OA_COUNT];
    char text[O_COUNT][ED_MAX_STRING];
    uint32_t max_level;
} edObjData_t;

extern edObjData_t edo;

/* ed_objprops_data.c */
void Ed_LoadObjProps(stbIniCache_t const *strings);
/* ed_objprops.c */
bool Ed_HasObjectProps(void);
void Ed_CmdObjectProps(void);
void Ed_ObjPropsFrame(void);

#endif
