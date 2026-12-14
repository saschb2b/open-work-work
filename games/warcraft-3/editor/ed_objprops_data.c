/*
 * ed_objprops_data.c - what World Editor's data gives the properties dialogs of placed objects (ed_objprops.c,
 * docs/editor/object-properties.md): their parts and areas from UI\WorldEditLayout.txt's [UnitPropertiesDialog] and
 * [DoodadPropsDialog], their texts from UI\WorldEditStrings.txt, the heroes' highest level from Units\MiscGame.txt.
 * Read once with the strings (ed_we.c).
 */
#include "ed_objprops.h"
#include "ed_props.h"

#define ED_UNIT_SECTION "UnitPropertiesDialog"
#define ED_DOOD_SECTION "DoodadPropsDialog"

edObjData_t edo;

/* A part: its section and key, and the key of its size where the file spells it otherwise (WayGateRegionMenu_Size). */
static struct {
    cstring_t section, key, size;
} const ed_obj_parts[OP_PARTS] = {
    [OU_DLG] = { ED_UNIT_SECTION, "Dlg" },
    [OU_TABS] = { ED_UNIT_SECTION, "Tabs" },
    [OU_PANE] = { ED_UNIT_SECTION, "Pane" },
    [OU_ICON] = { ED_UNIT_SECTION, "Icon" },
    [OU_NAME] = { ED_UNIT_SECTION, "NameText" },
    [OU_OWNER_LABEL] = { ED_UNIT_SECTION, "OwnerLabel" },
    [OU_OWNER_MENU] = { ED_UNIT_SECTION, "OwnerMenu" },
    [OU_ROT_LABEL] = { ED_UNIT_SECTION, "RotationLabel" },
    [OU_ROT_EDIT] = { ED_UNIT_SECTION, "RotationEdit" },
    [OU_HP_LABEL] = { ED_UNIT_SECTION, "HPLabel" },
    [OU_HP_INFO] = { ED_UNIT_SECTION, "HPInfoLabel" },
    [OU_HP_EDIT] = { ED_UNIT_SECTION, "HPEdit" },
    [OU_MANA_LABEL] = { ED_UNIT_SECTION, "ManaLabel" },
    [OU_MANA_INFO] = { ED_UNIT_SECTION, "ManaInfoLabel" },
    [OU_MANA_EDIT] = { ED_UNIT_SECTION, "ManaEdit" },
    [OU_LEVEL_LABEL] = { ED_UNIT_SECTION, "LevelLabel" },
    [OU_LEVEL_INFO] = { ED_UNIT_SECTION, "LevelInfoLabel" },
    [OU_LEVEL_EDIT] = { ED_UNIT_SECTION, "LevelEdit" },
    [OU_ATT_AREA] = { ED_UNIT_SECTION, "AttArea" },
    [OU_ATT_CHECK] = { ED_UNIT_SECTION, "AttDefaultCheck" },
    [OU_STR_LABEL] = { ED_UNIT_SECTION, "AttStrLabel" },
    [OU_STR_EDIT] = { ED_UNIT_SECTION, "AttStrEdit" },
    [OU_AGI_LABEL] = { ED_UNIT_SECTION, "AttAgiLabel" },
    [OU_AGI_EDIT] = { ED_UNIT_SECTION, "AttAgiEdit" },
    [OU_INT_LABEL] = { ED_UNIT_SECTION, "AttIntLabel" },
    [OU_INT_EDIT] = { ED_UNIT_SECTION, "AttIntEdit" },
    [OU_ACQ_LABEL] = { ED_UNIT_SECTION, "AcqLabel" },
    [OU_ACQ_NORMAL] = { ED_UNIT_SECTION, "AcqNormalRadio" },
    [OU_ACQ_CAMP] = { ED_UNIT_SECTION, "AcqCampRadio" },
    [OU_RES_LABEL] = { ED_UNIT_SECTION, "ResourceLabel" },
    [OU_RES_EDIT] = { ED_UNIT_SECTION, "ResourceEdit" },
    [OU_WG_ACTIVE] = { ED_UNIT_SECTION, "WaygateActive" },
    [OU_WG_LABEL] = { ED_UNIT_SECTION, "WaygateRegionLabel" },
    [OU_WG_MENU] = { ED_UNIT_SECTION, "WaygateRegionMenu", "WayGateRegionMenu" },
    [OU_COLOR_LABEL] = { ED_UNIT_SECTION, "ColorLabel" },
    [OU_COLOR_MENU] = { ED_UNIT_SECTION, "ColorMenu" },
    [OU_DROP_CHECK] = { ED_UNIT_SECTION, "DropLabel" },
    [OU_DROP_TYPE] = { ED_UNIT_SECTION, "DropTypeMenu" },
    [OU_DROP_TABLE_LABEL] = { ED_UNIT_SECTION, "DropTableLabel" },
    [OU_DROP_TABLE_MENU] = { ED_UNIT_SECTION, "DropTableMenu" },
    [OU_DROP_EDIT] = { ED_UNIT_SECTION, "DropTableEditButton" },
    [OU_DROP_LIST] = { ED_UNIT_SECTION, "DropTable" },
    [OU_INV_LABEL] = { ED_UNIT_SECTION, "InvLabel" },
    [OU_INV_SLOTS] = { ED_UNIT_SECTION, "InvSlots" },
    [OU_INV_BUTTON] = { ED_UNIT_SECTION, "InvSlotButton" },
    [OU_INV_IMAGE] = { ED_UNIT_SECTION, "InvSlotImage" },
    [OU_INV_NAME] = { ED_UNIT_SECTION, "InvSlotName" },
    [OD_DLG] = { ED_DOOD_SECTION, "Dlg" },
    [OD_TABS] = { ED_DOOD_SECTION, "Tabs" },
    [OD_PANE] = { ED_DOOD_SECTION, "Pane" },
    [OD_ICON] = { ED_DOOD_SECTION, "Icon" },
    [OD_NAME] = { ED_DOOD_SECTION, "NameTextSingle" },
    [OD_VAR_LABEL] = { ED_DOOD_SECTION, "VariationLabel" },
    [OD_VAR_MENU] = { ED_DOOD_SECTION, "VariationMenu" },
    [OD_ROT_LABEL] = { ED_DOOD_SECTION, "RotationLabel" },
    [OD_ROT_EDIT] = { ED_DOOD_SECTION, "RotationEdit" },
    [OD_SCALE_LABEL] = { ED_DOOD_SECTION, "ScaleLabel" },
    [OD_SX_LABEL] = { ED_DOOD_SECTION, "ScaleXLabel" },
    [OD_SX_EDIT] = { ED_DOOD_SECTION, "ScaleXEdit" },
    [OD_SY_LABEL] = { ED_DOOD_SECTION, "ScaleYLabel" },
    [OD_SY_EDIT] = { ED_DOOD_SECTION, "ScaleYEdit" },
    [OD_SZ_LABEL] = { ED_DOOD_SECTION, "ScaleZLabel" },
    [OD_SZ_EDIT] = { ED_DOOD_SECTION, "ScaleZEdit" },
    [OD_HP_LABEL] = { ED_DOOD_SECTION, "HPLabel" },
    [OD_HP_INFO] = { ED_DOOD_SECTION, "HPInfoLabel" },
    [OD_HP_EDIT] = { ED_DOOD_SECTION, "HPEdit" },
    [OD_DROP_CHECK] = { ED_DOOD_SECTION, "DropLabel" },
    [OD_DROP_TYPE] = { ED_DOOD_SECTION, "DropTypeMenu" },
    [OD_DROP_TABLE_LABEL] = { ED_DOOD_SECTION, "DropTableLabel" },
    [OD_DROP_TABLE_MENU] = { ED_DOOD_SECTION, "DropTableMenu" },
    [OD_DROP_EDIT] = { ED_DOOD_SECTION, "DropTableEditButton" },
    [OD_DROP_LIST] = { ED_DOOD_SECTION, "DropTable" },
};

/* Each area's height: a key of its section. */
static struct {
    cstring_t section, key;
} const ed_obj_heights[OA_COUNT] = {
    [OA_NAME] = { ED_UNIT_SECTION, "NameAreaH" },
    [OA_OWNER] = { ED_UNIT_SECTION, "OwnerAreaH" },
    [OA_ROT] = { ED_UNIT_SECTION, "RotationAreaH" },
    [OA_HP] = { ED_UNIT_SECTION, "HPAreaH" },
    [OA_MANA] = { ED_UNIT_SECTION, "ManaAreaH" },
    [OA_LEVEL] = { ED_UNIT_SECTION, "LevelAreaH" },
    [OA_ACQ] = { ED_UNIT_SECTION, "AcqAreaH" },
    [OA_RES] = { ED_UNIT_SECTION, "ResourceAreaH" },
    [OA_WAYGATE] = { ED_UNIT_SECTION, "WaygateAreaH" },
    [OA_COLOR] = { ED_UNIT_SECTION, "ColorAreaH" },
    [OA_DNAME] = { ED_DOOD_SECTION, "NameAreaH" },
    [OA_VAR] = { ED_DOOD_SECTION, "VariationAreaH" },
    [OA_DROT] = { ED_DOOD_SECTION, "RotationAreaH" },
    [OA_SCALE] = { ED_DOOD_SECTION, "ScaleAreaH" },
    [OA_DHP] = { ED_DOOD_SECTION, "HPAreaH" },
    [OA_INV_ROW] = { ED_UNIT_SECTION, "InvSlotH" },
};

/* TODO: the Doodad Properties dialog's facing label is not named by the data; WESTRING_ROTATION is the strings' only
 * plain one. Not compared with World Editor 1.29.2. */
static cstring_t const ed_obj_keys[O_COUNT] = {
    [O_UNITPROPS] = "WESTRING_UNITPROPS",
    [O_DOODPROPS] = "WESTRING_DOODPROPS",
    [O_TAB_GENERAL] = "WESTRING_UPTAB_GENERAL",
    [O_TAB_INVENTORY] = "WESTRING_UPTAB_INVENTORY",
    [O_TAB_DROPS] = "WESTRING_UPTAB_DROPTABLE",
    [O_DTAB_GENERAL] = "WESTRING_DPTAB_GENERAL",
    [O_DTAB_DROPS] = "WESTRING_DPTAB_DROPTABLE",
    [O_OWNER] = "WESTRING_OWNER",
    [O_ROTATION] = "WESTRING_UPROPS_ROTATION",
    [O_HITPOINTS] = "WESTRING_UPROPS_HITPOINTS",
    [O_HPINFO] = "WESTRING_UPROPS_HPINFO",
    [O_MANA] = "WESTRING_UPROPS_MANA",
    [O_MPINFO] = "WESTRING_UPROPS_MPINFO",
    [O_LEVEL] = "WESTRING_UPROPS_LEVEL",
    [O_LEVELINFO] = "WESTRING_UPROPS_LEVELINFO",
    [O_DEFATTS] = "WESTRING_UPROPS_DEFATTS",
    [O_STR] = "WESTRING_UPROPS_STR",
    [O_AGI] = "WESTRING_UPROPS_AGI",
    [O_INT] = "WESTRING_UPROPS_INT",
    [O_ACQUIRE] = "WESTRING_UPROPS_ACQUIRERADIUS",
    [O_AR_NORMAL] = "WESTRING_UPROPS_AR_NORMAL",
    [O_AR_CAMP] = "WESTRING_UPROPS_AR_CAMP",
    [O_GOLD] = "WESTRING_GOLDAMOUNT",
    [O_WAYGATE] = "WESTRING_UPROPS_WAYGATEACTIVE",
    [O_WAYGATE_DEST] = "WESTRING_UPROPS_WAYGATEDEST",
    [O_NOREGIONS] = "WESTRING_UPROPS_NOREGIONS",
    [O_COLOR] = "WESTRING_UPROPS_CUSTOMCOLOR",
    [O_NONE] = "WESTRING_NONE",
    [O_DROPS] = "WESTRING_UPROPS_DROPTABLE",
    [O_DROPS_FROMMAP] = "WESTRING_UPROPS_DROPTABLE_FROMMAP",
    [O_DROPS_CUSTOM] = "WESTRING_UPROPS_DROPTABLE_CUSTOM",
    [O_DROPS_TABLE] = "WESTRING_UPROPS_DROPTABLE_TABLEID",
    [O_DROPS_NOTABLES] = "WESTRING_UPROPS_DROPTABLE_NOTABLES",
    [O_DROPS_EDIT] = "WESTRING_UPROPS_DROPTABLE_EDITTABLES",
    [O_DROPS_SET] = "WESTRING_UPROPS_DROPTABLE_ITEMSET",
    [O_DROPS_NEWSET] = "WESTRING_UPROPS_DROPTABLE_NEWSET",
    [O_DROPS_DELSET] = "WESTRING_UPROPS_DROPTABLE_DELETESET",
    [O_DROPS_NEWITEM] = "WESTRING_UPROPS_DROPTABLE_NEWITEM",
    [O_DROPS_DELITEM] = "WESTRING_UPROPS_DROPTABLE_DELETEITEM",
    [O_DROPS_EDITITEM] = "WESTRING_UPROPS_DROPTABLE_EDITITEM",
    [O_INVENTORY] = "WESTRING_UPROPS_INVENTORY",
    [O_INVSLOT] = "WESTRING_UPROPS_INVSLOT",
    [O_VARIATION] = "WESTRING_VARIATION",
    [O_DROTATION] = "WESTRING_ROTATION",
    [O_SCALE] = "WESTRING_DP_SCALE",
    [O_SX] = "WESTRING_DP_SCALE_X",
    [O_SY] = "WESTRING_DP_SCALE_Y",
    [O_SZ] = "WESTRING_DP_SCALE_Z",
    [O_DLIFE] = "WESTRING_DP_LIFE",
    [O_DHPINFO] = "WESTRING_DPROPS_HPINFO",
};

/* The parts and area heights; one the file lacks is logged and stays 0. */
static void Ed_LoadObjLayout(void) {
    char *text = Ed_ReadText("UI\\WorldEditLayout.txt");
    stbIniCache_t ini = { 0 };
    if (!text || !Stb_IniCacheLoadBuffer(&ini, text)) return free(text);
    FOR_LOOP(p, OP_PARTS) {
        char key[ED_MAX_STRING];
        edRect_t *r = &edo.parts[p];
        snprintf(key, sizeof(key), "%s_Pos", ed_obj_parts[p].key);
        cstring_t const pos = Stb_IniCacheFind(&ini, ed_obj_parts[p].section, key);
        snprintf(key, sizeof(key), "%s_Size", ed_obj_parts[p].size ? ed_obj_parts[p].size : ed_obj_parts[p].key);
        cstring_t const size = Stb_IniCacheFind(&ini, ed_obj_parts[p].section, key);
        if (pos) sscanf(pos, "%d , %d", &r->x, &r->y);
        if (size) sscanf(size, "%d , %d", &r->w, &r->h);
        if (!pos && !size)
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s_Pos or _Size in [%s]\n", ed_obj_parts[p].key,
                    ed_obj_parts[p].section);
    }
    FOR_LOOP(a, OA_COUNT) {
        cstring_t const h = Stb_IniCacheFind(&ini, ed_obj_heights[a].section, ed_obj_heights[a].key);
        edo.heights[a] = h ? atoi(h) : 0;
        if (!h)
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [%s]\n", ed_obj_heights[a].key,
                    ed_obj_heights[a].section);
    }
    Stb_IniCacheFree(&ini);
    free(text);
}

/* Units\MiscGame.txt's MaxHeroLevel, the level field's "of %d"; 0, logged, when the data lacks it. */
static void Ed_LoadMaxLevel(void) {
    char *text = Ed_ReadText("Units\\MiscGame.txt");
    stbIniCache_t ini = { 0 };
    cstring_t const v = text && Stb_IniCacheLoadBuffer(&ini, text) ? Stb_IniCacheFind(&ini, "Misc", "MaxHeroLevel")
                                                                    : NULL;
    edo.max_level = v ? (uint32_t)atoi(v) : 0;
    if (!v) fprintf(stderr, "editor: Units\\MiscGame.txt has no MaxHeroLevel in [Misc]\n");
    Stb_IniCacheFree(&ini);
    free(text);
}

/* Everything the dialogs show from World Editor's data; called with the strings open (ed_we.c's Ed_LoadStrings). */
void Ed_LoadObjProps(stbIniCache_t const *strings) {
    memset(&edo, 0, sizeof(edo));
    FOR_LOOP(s, O_COLOR_00) Ed_Resolve(strings, ed_obj_keys[s], edo.text[s]);
    FOR_LOOP(c, ED_OBJ_COLORS) {
        char key[ED_MAX_STRING];
        snprintf(key, sizeof(key), "WESTRING_UNITCOLOR_%02u", c);
        Ed_Resolve(strings, key, edo.text[O_COLOR_00 + c]);
    }
    Ed_LoadObjLayout();
    Ed_LoadMaxLevel();
}
