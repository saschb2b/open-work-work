#ifdef BZ_TESTS
/* CustomKeys.txt: the player's own hotkeys, button positions and tips. Measured in 1.29.2 (Booty Bay with the map's
 * hpea ubpx=1 and uhot=X, docs/games/warcraft-3/custom-keys.md#measured-in-1292): the file's [hpea] Buttonpos=3,2,
 * Hotkey=Z and Tip put the Peasant at 1,2 (the map's x, the file's y) with the file's tip, and X trains it, Z does
 * not; [Amil] Buttonpos=2,1 Hotkey=K and [CmdStop] Buttonpos=3,2 move Call to Arms and Stop, and K calls to arms.
 * The fixture's Repair (Arep, 1,1 and R) stands in for Call to Arms. The file is this machine's, so it changes only
 * the card of a player playing here. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t source);

#define CK_HALL MAKEFOURCC('h','t','o','w')
#define CK_PEASANT MAKEFOURCC('h','p','e','a')
/* Parallel ROC and TFT shards used to remove each other's file between setup and G_LoadCustomKeys. */
#define CK_PATH Test_TempPath("t_custom_keys.txt")

static char const ck_file[] =
    "// a grid layout's lines\r\n"
    "[hpea]\r\nButtonpos=3,2\r\nHotkey=Z\r\nTip=Train CK Peasant (Z)\r\n\r\n"
    "[Arep]\r\nButtonpos=2,1\r\nHotkey=K\r\n\r\n"
    "[CmdStop]\r\nButtonpos=3,2\r\n";

static bool ck_local = true;
static cstring_t ck_option = "1";

static bool CK_ClientIsLocal(edict_t *ent) { return ent && ent->client && ck_local; }
static cstring_t CK_Cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "cl_custom_keys") ? ck_option : fallback; }
static bool CK_Storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out, uint32_t size) {
    (void)access;
    return kind == GAME_STORAGE_USER && !strcmp(name, "CustomKeyBindings/CustomKeys.txt") &&
           strlcpy(out, CK_PATH, size) < size;
}

typedef struct {
    struct game_import saved;
    mapInfo_t const *mapinfo;
    gameClient_t *ui_client;
    edict_t *hall, *peasant;
} ckFix_t;

/* A Town Hall and a Peasant of player 0, whose client is the edict 0's, and the file in the stubbed home; the file
 * is read by the test, after it has the data's buttons. */
static ckFix_t CK_Setup(mapInfo_t const *mapinfo) {
    static mapInfo_t blank; /* a map that edits nothing */
    ckFix_t f = { .saved = gi, .mapinfo = level.mapinfo, .ui_client = ui_current_client };
    FILE *file = fopen(CK_PATH, "wb");
    T_NOT_NULL(file);
    if (file) {
        T_EQ(fwrite(ck_file, 1, sizeof(ck_file) - 1, file), sizeof(ck_file) - 1);
        T_EQ(fclose(file), 0);
    }
    reset_entities(); setup_test_world();
    gi.ClientIsLocal = CK_ClientIsLocal, gi.CvarString = CK_Cvar, gi.StoragePath = CK_Storage;
    level.mapinfo = mapinfo = mapinfo ? mapinfo : &blank;
    G_SetMapUnitOverrides(mapinfo);
    G_SetCustomKeys(NULL);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "    call CreateUnit(Player(0), 'htow', 0.0, 0.0, 270.0)\n"
                           "    call CreateUnit(Player(0), 'hpea', 300.0, 0.0, 270.0)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == CK_HALL) f.hall = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == CK_PEASANT) f.peasant = ent;
    T_ASSERT(f.hall && f.peasant);
    g_edicts[0].client = &game.clients[0];
    game.clients[0].ps.number = 0;
    ui_current_client = &game.clients[0];
    return f;
}

static void CK_Teardown(ckFix_t *f) {
    ui_current_client = f->ui_client;
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = f->mapinfo;
    ck_local = true, ck_option = "0";
    G_LoadCustomKeys(); /* the option off, as the next test finds it */
    gi = f->saved;
    ck_option = "1";
    T_EQ(remove(CK_PATH), 0);
    g_edicts[0].client = NULL;
    reset_entities(); setup_test_world();
}

static gameCommandButton_t CK_Button(edict_t *ent, cstring_t code) {
    gameCommandButton_t button = { 0 };
    T_ASSERT(ent && G_BuildCommandButton(ent, code, false, 0, &button));
    return button;
}

static void CK_AssertSame(gameCommandButton_t const *a, gameCommandButton_t const *b) {
    T_EQ(a->x, b->x); T_EQ(a->y, b->y); T_EQ(a->hotkey, b->hotkey); T_STREQ(a->tooltip, b->tooltip);
}

TEST(wc3_custom_keys, file_moves_buttons_and_hotkeys_of_the_player_here) {
    ckFix_t f = CK_Setup(NULL);
    gameCommandButton_t b;
    if (f.hall && f.peasant) {
        G_LoadCustomKeys();
        b = CK_Button(f.hall, "hpea");
        T_EQ(b.x, 3); T_EQ(b.y, 2); T_EQ(b.hotkey, 'Z');
        T_STREQ(b.tooltip, "Train CK Peasant (Z)");
        b = CK_Button(f.peasant, "Arep");
        T_EQ(b.x, 2); T_EQ(b.y, 1); T_EQ(b.hotkey, 'K');
        b = CK_Button(f.peasant, STR_CmdStop);
        T_EQ(b.x, 3); T_EQ(b.y, 2);
    }
    CK_Teardown(&f);
}

/* A player at another machine keeps the data's card: the file is not theirs. */
TEST(wc3_custom_keys, player_elsewhere_keeps_the_data) {
    ckFix_t f = CK_Setup(NULL);
    if (f.hall && f.peasant) {
        gameCommandButton_t const unit = CK_Button(f.hall, "hpea"), repair = CK_Button(f.peasant, "Arep");
        gameCommandButton_t now;
        G_LoadCustomKeys();
        ck_local = false;
        now = CK_Button(f.hall, "hpea"), CK_AssertSame(&now, &unit);
        now = CK_Button(f.peasant, "Arep"), CK_AssertSame(&now, &repair);
    }
    CK_Teardown(&f);
}

/* With Custom Keyboard Shortcuts off the file is not read at the next map: the data's buttons come back. */
TEST(wc3_custom_keys, option_off_restores_the_data) {
    ckFix_t f = CK_Setup(NULL);
    if (f.hall && f.peasant) {
        gameCommandButton_t const unit = CK_Button(f.hall, "hpea"), repair = CK_Button(f.peasant, "Arep");
        gameCommandButton_t now;
        G_LoadCustomKeys();
        T_EQ(CK_Button(f.hall, "hpea").hotkey, 'Z');
        ck_option = "0";
        G_LoadCustomKeys();
        now = CK_Button(f.hall, "hpea"), CK_AssertSame(&now, &unit);
        now = CK_Button(f.peasant, "Arep"), CK_AssertSame(&now, &repair);
    }
    CK_Teardown(&f);
}

/* The map's own edit of a field wins, coordinate by coordinate: its ubpx and uhot, the file's y and tip. */
TEST(wc3_custom_keys, map_edit_wins_field_by_field) {
    static int32_t x = 1;
    static unitModification_t mods[] = {
        { .modID = MAKEFOURCC('u','b','p','x'), .type = mod_int, .data = &x },
        { .modID = MAKEFOURCC('u','h','o','t'), .type = mod_string, .data = "X" },
    };
    static unitData_t stock[] = { { .originalUnitID = CK_PEASANT, .numbeOfModifications = 2, .modifications = mods } };
    static mapInfo_t mapinfo = { .num_originalUnits = 1, .originalUnits = stock };
    ckFix_t f = CK_Setup(&mapinfo);
    gameCommandButton_t b;
    if (f.hall) {
        G_LoadCustomKeys();
        b = CK_Button(f.hall, "hpea");
        T_EQ(b.x, 1); T_EQ(b.y, 2); T_EQ(b.hotkey, 'X');
        T_STREQ(b.tooltip, "Train CK Peasant (Z)");
    }
    CK_Teardown(&f);
}

/* Esc, Options, Gameplay: the read-only Custom Keyboard Shortcuts row says On for the player here while the option was
 * on at the map's load, and Off for a player elsewhere, whose card keeps the data, and after a map loads with it off. */
TEST(wc3_custom_keys, ingame_options_row_shows_the_players_option) {
    ckFix_t f = CK_Setup(NULL);
    EscMenuOptionsPanel_t o = { 0 };
    char fdf[] = "Frame \"TEXT\" \"CustomKeysValue\" { }\n";
    UI_ClearTemplates();
    T_ASSERT(UI_ParseFDF_Buffer("t_custom_keys.fdf", fdf));
    if ((o.CustomKeysValue = UI_FindFrame("CustomKeysValue"))) {
        G_LoadCustomKeys();
        UI_ShowGameMenuCustomKeys(&o, ui_current_client);
        T_STREQ(o.CustomKeysValue->Text, UI_GetString("ON"));
        ck_local = false;
        UI_ShowGameMenuCustomKeys(&o, ui_current_client);
        T_STREQ(o.CustomKeysValue->Text, UI_GetString("OFF"));
        ck_local = true, ck_option = "0";
        G_LoadCustomKeys();
        UI_ShowGameMenuCustomKeys(&o, ui_current_client);
        T_STREQ(o.CustomKeysValue->Text, UI_GetString("OFF"));
    }
    UI_ClearTemplates();
    CK_Teardown(&f);
}

/* Unknown keys and sections are logged and dropped; Hotkey=512 is CustomKeyInfo.txt's Esc, which every Cancel button
 * already answers, so it leaves no letter; another key code is not one a button can carry and is dropped. The last of
 * two assignments wins, as in the data's files. */
TEST(wc3_custom_keys, parser_keeps_only_known_entries) {
    T_EQ(G_SetCustomKeys("[hpea]\nHotkey=Z\nColour=Red\n[zzzz]\nHotkey=Q\n"
                         "[CmdCancel]\nHotkey=512\n[CmdStop]\nHotkey=513\n"), 2);
    T_STREQ(G_CustomKeyValue("hpea", "Hotkey"), "Z");
    T_STREQ(G_CustomKeyValue("CmdCancel", "Hotkey"), "");
    T_ASSERT(!G_CustomKeyValue("CmdStop", "Hotkey"));
    T_ASSERT(!G_CustomKeyValue("hpea", "Colour"));
    T_EQ(G_SetCustomKeys("[hpea]\nHotkey=Z\nHotkey=Y\n"), 2);
    T_STREQ(G_CustomKeyValue("hpea", "Hotkey"), "Y");
    T_EQ(G_SetCustomKeys(NULL), 0);
    T_ASSERT(!G_CustomKeyValue("hpea", "Hotkey"));
}

#endif
