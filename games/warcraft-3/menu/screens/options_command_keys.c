/*
 * menu/screens/options_command_keys.c — the keys of the Hotkeys page's "Items and army"
 * (docs/games/warcraft-3/hotkey-editor.md#items-and-army).
 *
 * The six item slots and the army key are commands of the client's key bindings (share/config.cfg), not buttons that
 * CustomKeys.txt knows, so a change is a changed binding, kept in the player's config.cfg. A key that does something
 * else is named first, and only a second press takes it: the loser may be a control group or the game menu, which the
 * page does not show. options_hotkeys.c draws the page.
 */
#include "options_local.h"
#include "client/keys.h"

#define CK_KEY_BACKSPACE 8 // SDL keycode: takes the key away
#define CK_KEY_DELETE 127 // SDL keycode: the same, as in an edit box
#define CK_ITEMS 6 // slots; the inventory's, the first commands of the page
#define CK_ITEM_COMMAND "cmd inventory " // the slots' command, the slot's number behind it

typedef struct {
    int key;
    uint32_t mods; /* KEY_MOD_* */
} ckStroke_t;

static struct {
    cstring_t name, binding, icon; /* icon: a war3skins.txt key */
} const ck_commands[COMMAND_KEYS] = {
    { "Item slot 1", CK_ITEM_COMMAND "0", "CargoBackdrop" }, /* an empty socket of the inventory */
    { "Item slot 2", CK_ITEM_COMMAND "1", "CargoBackdrop" },
    { "Item slot 3", CK_ITEM_COMMAND "2", "CargoBackdrop" },
    { "Item slot 4", CK_ITEM_COMMAND "3", "CargoBackdrop" },
    { "Item slot 5", CK_ITEM_COMMAND "4", "CargoBackdrop" },
    { "Item slot 6", CK_ITEM_COMMAND "5", "CargoBackdrop" },
    { "Whole army", "cmd selectarmy", "CommandAttack" },
};

/* All six slots at once. The number pad's digits stand as the slots do, 1.29.2's keys; Alt and a digit is for a keyboard
 * without a pad: the control groups have the digit alone and with Shift or Ctrl, the command card the letters. */
static struct {
    cstring_t name;
    uint32_t mods;
    int keys[CK_ITEMS];
} const ck_presets[COMMAND_KEY_PRESETS] = {
    { "Number pad", 0, { K_KP_7, K_KP_8, K_KP_4, K_KP_5, K_KP_1, K_KP_2 } },
    { "Alt+1 to Alt+6", KEY_MOD_ALT, { '1', '2', '3', '4', '5', '6' } },
};

/* What the shipped bindings do, in words, by how the command begins; numbered: the number behind it follows the words,
 * counted from 1 where the command counts from 0 (add). */
static struct {
    cstring_t binding, words;
    bool numbered;
    uint32_t add;
} const ck_uses[] = {
    { "group assign ", "setting control group", true, 0 },
    { "group add ", "adding to control group", true, 0 },
    { "group ", "control group", true, 0 },
    { "cmd herokey ", "Hero", true, 1 },
    { CK_ITEM_COMMAND, "item slot", true, 1 },
    { "cmd selectarmy", "the whole army" },
    { "cmd idleworker", "idle workers" },
    { "cmd quickcamera", "the last event's place" },
    { "cmd cyclesubgroup", "the next kind of unit" },
    { "cmd quests", "Quests" },
    { "cmd menu", "the game menu" },
    { "cmd allies", "Allies" },
    { "cmd log", "the message log" },
    { "cmd signal", "the minimap signal" },
    { "cmd allycolors", "ally colors" },
    { "cmd creepcamps", "the creep camps" },
    { "cmd formation", "formation movement" },
    { "messagemode", "chat" },
    { "+entityoverlay", "health bars" },
    { "+cam", "the camera" },
    { "zoom", "the camera" },
    { "save ", "saving the game" },
    { "screenshot", "screenshots" },
};

/* The view's state until the next click or pick. */
static struct {
    char note[192];   /* what the last change did, or what it asks */
    uint32_t waiting; /* the command that waits for its key, counted from 1; 0 for none */
    ckStroke_t asked; /* a key in use, which a second press takes */
    uint32_t preset;  /* a preset with a key in use, which a second pick takes, counted from 1 */
} ck;

/* The view was just opened, or the next click, key or pick is about to say something new. */
void CommandKeys_Forget(void) { memset(&ck, 0, sizeof(ck)); }

cstring_t CommandKeys_Note(void) { return ck.note; }

cstring_t CommandKeys_Icon(uint32_t which) { return ck_commands[which].icon; }

/* The command's key in words, '?' while it waits for one. An item slot's stands alone, beside the slot. */
void CommandKeys_Words(uint32_t which, string_t out, uint32_t size) {
    char key[48];
    uint32_t mods;
    int code;
    if (ck.waiting == which + 1)
        snprintf(key, sizeof(key), "?");
    else if (!mi.Key_OfCommand(ck_commands[which].binding, &code, &mods) || !mi.Key_Label(code, mods, key, sizeof(key)))
        snprintf(key, sizeof(key), "no key");
    snprintf(out, size, "%s%s%s", which < CK_ITEMS ? "" : ck_commands[which].name, which < CK_ITEMS ? "" : ": ", key);
}

/* What a key does now, in words; false for a free one. A letter, alone or with Shift, is the command card's: a bound key
 * never reaches the card (Key_Event), so the button of that letter would lose its hotkey. */
static bool CK_UsedFor(ckStroke_t const *at, string_t out, uint32_t size) {
    cstring_t const has = mi.Key_GetBinding(at->key, at->mods);
    snprintf(out, size, "%s", *has ? has : "the command buttons");
    if (!*has) return at->key >= 'a' && at->key <= 'z' && !(at->mods & ~KEY_MOD_SHIFT);
    FOR_LOOP(i, sizeof(ck_uses) / sizeof(*ck_uses)) {
        size_t const n = strlen(ck_uses[i].binding);
        if (strncmp(has, ck_uses[i].binding, n)) continue;
        if (ck_uses[i].numbered) snprintf(out, size, "%s %u", ck_uses[i].words, (unsigned)(atoi(has + n) + ck_uses[i].add));
        else snprintf(out, size, "%s", ck_uses[i].words);
        return true;
    }
    return true;
}

/* The command on this key alone, or on none (NULL): its former keys do nothing afterwards, so the page shows every key
 * there is. */
static void CK_Bind(uint32_t which, ckStroke_t const *at) {
    ckStroke_t old;
    while (mi.Key_OfCommand(ck_commands[which].binding, &old.key, &old.mods)) mi.Key_SetBinding(old.key, old.mods, NULL);
    if (at) mi.Key_SetBinding(at->key, at->mods, ck_commands[which].binding);
}

static void CK_Save(void) { mi.Cmd_ExecuteText("writeconfig\n"); }

/* A click on a command: it waits for its key. */
void CommandKeys_Choose(uint32_t which) {
    CommandKeys_Forget();
    ck.waiting = which + 1;
    snprintf(ck.note, sizeof(ck.note), "Press the new key for %s%s (Esc keeps it, Backspace takes it away).",
             which < CK_ITEMS ? "" : "the ", which < CK_ITEMS ? ck_commands[which].name : "whole army");
}

/* A key press, while a command waits for its key; returns whether one did. Alt held down on the way to Alt+1 has no words
 * of its own and changes nothing, and a key in use asks for a second press. */
bool CommandKeys_Press(int key, uint32_t mods) {
    ckStroke_t const at = { key, mods & KEY_MOD_MASK }, asked = ck.asked;
    uint32_t const which = ck.waiting - 1;
    char label[48], used[64];
    if (!ck.waiting) return false;
    if (key == K_ESCAPE || key == CK_KEY_BACKSPACE || key == CK_KEY_DELETE) {
        CommandKeys_Forget();
        if (key == K_ESCAPE) return true;
        CK_Bind(which, NULL), CK_Save();
        snprintf(ck.note, sizeof(ck.note), "%s has no key now.", ck_commands[which].name);
        return true;
    }
    if (!mi.Key_Label(key, at.mods, label, sizeof(label))) return true;
    CommandKeys_Forget();
    if (strcmp(mi.Key_GetBinding(key, at.mods), ck_commands[which].binding) && CK_UsedFor(&at, used, sizeof(used)) &&
        memcmp(&at, &asked, sizeof(at))) {
        ck.waiting = which + 1, ck.asked = at;
        snprintf(ck.note, sizeof(ck.note), "|cffff4040%s is used for %s.|r Press it again to take it, or another key.", label, used);
        return true;
    }
    CK_Bind(which, &at), CK_Save();
    snprintf(ck.note, sizeof(ck.note), "%s is now on %s.", ck_commands[which].name, label);
    return true;
}

/* The pop-up of the presets; "My own" is shown only while the slots are on neither. Returns how many it has. */
uint32_t CommandKeys_Presets(optionsMenuItem_t items[COMMAND_KEY_PRESETS + 1], uint32_t *selected) {
    *selected = COMMAND_KEY_PRESETS;
    FOR_LOOP(p, COMMAND_KEY_PRESETS) {
        uint32_t fits = 0;
        FOR_LOOP(i, CK_ITEMS)
            fits += !strcmp(mi.Key_GetBinding(ck_presets[p].keys[i], ck_presets[p].mods), ck_commands[i].binding);
        if (fits == CK_ITEMS) *selected = p;
        items[p] = (optionsMenuItem_t){ ck_presets[p].name, (int32_t)p };
    }
    items[COMMAND_KEY_PRESETS] = (optionsMenuItem_t){ "My own", COMMAND_KEY_PRESETS };
    return COMMAND_KEY_PRESETS + (*selected == COMMAND_KEY_PRESETS);
}

/* A preset picked: a key of it that the player gave to something else is named, and a second pick takes it. */
void CommandKeys_SetPreset(uint32_t preset) {
    bool const sure = ck.preset == preset + 1;
    char label[48], used[64];
    CommandKeys_Forget();
    if (preset >= COMMAND_KEY_PRESETS) return;
    FOR_LOOP(i, CK_ITEMS) {
        ckStroke_t const at = { ck_presets[preset].keys[i], ck_presets[preset].mods };
        if (sure || !strncmp(mi.Key_GetBinding(at.key, at.mods), CK_ITEM_COMMAND, strlen(CK_ITEM_COMMAND)) ||
            !CK_UsedFor(&at, used, sizeof(used))) continue;
        ck.preset = preset + 1;
        mi.Key_Label(at.key, at.mods, label, sizeof(label));
        snprintf(ck.note, sizeof(ck.note), "|cffff4040%s is used for %s.|r Choose %s again to take it.", label, used,
                 ck_presets[preset].name);
        return;
    }
    FOR_LOOP(i, CK_ITEMS) CK_Bind(i, &(ckStroke_t){ ck_presets[preset].keys[i], ck_presets[preset].mods });
    CK_Save();
    snprintf(ck.note, sizeof(ck.note), "The item slots are now on %s.", ck_presets[preset].name);
}
