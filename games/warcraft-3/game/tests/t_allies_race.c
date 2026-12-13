#ifdef BZ_TESTS
/*
 * t_allies_race.c — the race icon beside each name in the Allies dialog (F11), as Reforged 2.0 shows it (#567,
 * docs/games/warcraft-3/allies-menu.md): an ally's real race, an enemy's fixed race, and the Random icon for an enemy
 * who picked Random, whose drawn race the dialog must not leak.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

#define AR_PLAYERS 4 // players; viewer 0 and its ally 1 against enemies 2 and 3
#define AR_IMAGES 64 // images; distinct paths one Allies window registers, far fewer than this
#define AR_ICONS "UI\\Widgets\\BattleNet\\chaticons\\tier2-" // the race icon set's path prefix
#define AR_FRAMES 512 // frames; the Allies window with four rows writes fewer than this

/* One window frame as the server wrote it: window text travels as offsets into the PF_DATA arena sent last. */
typedef struct {
    uint32_t parent, tex, text;
    FRAMETYPE type;
} alliesRaceFrame_t;

typedef struct {
    PATHSTR images[AR_IMAGES];
    uint32_t image_count, count;
    alliesRaceFrame_t frames[AR_FRAMES];
    char text[MAX_MSGLEN]; /* the window's text arena */
    char icon[AR_PLAYERS][MAX_PATHLEN]; /* the race icon written in each player's row */
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    int (*image)(cstring_t);
} alliesRaceCap_t;

static alliesRaceCap_t ar_cap;
static mapInfo_t ar_info;
static mapInfo_t const *ar_saved;
static char ar_names[AR_PLAYERS][16] = { "Viewer", "Ally", "RandomFoe", "ElfFoe" };

/* One index per distinct path, so a frame's texture index names the path the client would load. */
static int ar_image(cstring_t name) {
    FOR_LOOP(i, ar_cap.image_count) if (!strcmp(ar_cap.images[i], name)) return (int)i + 1;
    if (ar_cap.image_count == AR_IMAGES) return 0;
    snprintf(ar_cap.images[ar_cap.image_count], sizeof(ar_cap.images[0]), "%s", name);
    return (int)++ar_cap.image_count;
}

static void ar_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    pfWriteData_t const *data = value;
    if (type == PF_DATA && data->size <= sizeof(ar_cap.text)) memcpy(ar_cap.text, data->data, data->size);
    if (type != PF_UIWINDOWFRAME || ar_cap.count == AR_FRAMES) return;
    ar_cap.frames[ar_cap.count++] = (alliesRaceFrame_t){
        frame->parent, frame->tex.index, (uint32_t)(uintptr_t)frame->text, frame->flags.type,
    };
}

/* Pair each race icon with the player name label of the same row (the same parent slot frame). */
static void ar_pair_rows(void) {
    FOR_LOOP(i, ar_cap.count) {
        alliesRaceFrame_t const *icon = ar_cap.frames + i;
        if (icon->type != FT_TEXTURE || !icon->tex || icon->tex > ar_cap.image_count) continue;
        cstring_t path = ar_cap.images[icon->tex - 1];
        if (strncmp(path, AR_ICONS, strlen(AR_ICONS))) continue;
        FOR_LOOP(j, ar_cap.count) {
            alliesRaceFrame_t const *label = ar_cap.frames + j;
            if (label->type != FT_TEXT || label->parent != icon->parent || !label->text) continue;
            FOR_LOOP(p, AR_PLAYERS)
                if (!strcmp(ar_cap.text + label->text, ar_names[p]))
                    snprintf(ar_cap.icon[p], sizeof(ar_cap.icon[p]), "%s", path);
        }
    }
}
static void ar_unicast(edict_t *ent) { (void)ent; }

/* A 2v2: the viewer and its ally picked Random, so did enemy 2; enemy 3 picked Night Elf. Each drew a real race. */
static void ar_seat(void) {
    static playerRace_t const races[AR_PLAYERS] = {
        kPlayerRaceOrc, kPlayerRaceUndead, kPlayerRaceHuman, kPlayerRaceNightElf,
    };
    static uint32_t const prefs[AR_PLAYERS] = { 32, 32, 32, 4 };
    setup_test_world();
    memset(&ar_info, 0, sizeof(ar_info));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, AR_PLAYERS) {
        gameClient_t *client = game.clients + i;
        ar_info.players[i].used = true;
        ar_info.players[i].playerType = kPlayerTypeHuman;
        client->mapplayer = ar_info.players + i;
        client->ps.number = i, client->ps.color = i, client->ps.name = ar_names[i], client->ps.race = races[i];
        client->jass.name[0] = 0, client->jass.race_pref = prefs[i];
        client->connected = true;
    }
    ar_saved = level.mapinfo, level.mapinfo = &ar_info;
    FOR_LOOP(a, AR_PLAYERS) FOR_LOOP(b, AR_PLAYERS)
        if (a != b && (a < 2) == (b < 2)) level.alliances[a][b] |= 1u << ALLIANCE_PASSIVE;
}

static void ar_show(uint32_t viewer) {
    memset(&ar_cap, 0, sizeof(ar_cap));
    ar_cap.write = gi.Write, ar_cap.unicast = gi.unicast, ar_cap.image = game_test_media.ImageIndex;
    gi.Write = ar_write, gi.unicast = ar_unicast, game_test_media.ImageIndex = ar_image;
    UI_ResetHud();
    UI_LoadHudAllies();
    UI_ShowAllies(g_edicts + viewer);
    UI_AlliesCancel(g_edicts + viewer);
    gi.Write = ar_cap.write, gi.unicast = ar_cap.unicast, game_test_media.ImageIndex = ar_cap.image;
    level.mapinfo = ar_saved;
    ar_pair_rows();
}

TEST(wc3_allies_race, ally_shows_its_race_and_a_random_enemy_shows_random) {
    ar_seat();
    ar_show(0);
    T_STREQ(ar_cap.icon[0], "");
    T_STREQ(ar_cap.icon[1], AR_ICONS "undead.blp");
    T_STREQ(ar_cap.icon[2], AR_ICONS "random.blp");
    T_STREQ(ar_cap.icon[3], AR_ICONS "nightelf.blp");
    /* The Random enemy's drawn race never reaches the viewer's client, not even as a registered image. */
    FOR_LOOP(i, ar_cap.image_count) T_ASSERT(strcmp(ar_cap.images[i], AR_ICONS "human.blp") != 0);
}

/* The rule is the target's alliance toward the viewer: enemy 2's ally 3 sees its real race, and the viewer's own
 * Random shows Random to the enemies. */
TEST(wc3_allies_race, the_enemy_side_sees_the_viewer_as_random) {
    ar_seat();
    ar_show(3);
    T_STREQ(ar_cap.icon[0], AR_ICONS "random.blp");
    T_STREQ(ar_cap.icon[1], AR_ICONS "random.blp");
    T_STREQ(ar_cap.icon[2], AR_ICONS "human.blp");
    T_STREQ(ar_cap.icon[3], "");
}
#endif
