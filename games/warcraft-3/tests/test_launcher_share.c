/*
 * test_launcher_share.c - copying the game files between two computers, as the launcher shows it
 * (client/cl_launcher_share.c, docs/launcher-lan-share.md): the chooser's network row and copy view, and the prompt on
 * the computer with the files. Both ends run in this process over loopback, on a port of this process's own; the
 * transfer itself is tested in tests/test_lan_share.c.
 */

#include "test_launcher.h"
#include "common/update.h"

#ifdef _WIN32
#include <process.h>
#define lts_pid() _getpid()
#define lts_setenv(name, value) _putenv_s(name, value)
#define LTS_HOME "USERPROFILE"
#else
#include <unistd.h>
#define lts_pid() getpid()
#define lts_setenv(name, value) setenv(name, value, 1)
#define LTS_HOME "HOME"
#endif

static char lts_dest[MAX_PATHLEN + 16]; /* where the copy goes */
static bool lts_told;                   /* the host's page said it is sending, on some frame of the copy */

static uint32_t lts_no_networks(netInterface_t *out, uint32_t max) { (void)out, (void)max; return 0; }

/* Port 9 is the discard port: no launcher at home shares there, so none joins a test's chooser. */
void LT_ShareReset(void) {
    Cvar_Set("cl_share", "0"), Cvar_Set("cl_share_allow", ""), Cvar_Set("cl_share_port", "9");
    NET_SetInterfaceHook(lts_no_networks);
}

/* Below the systems' own port ranges, and beside tests/test_lan_share.c's, which may run at the same time. */
static uint16_t lts_port(void) { return (uint16_t)(26000 + lts_pid() % 6000); }

static bool lts_waits(void) { return true; } /* the network and the copy are real threads: frames give them real time */

static bool lts_copied(cstring_t name) {
    char path[MAX_PATHLEN + 64];
    snprintf(path, sizeof(path), "%s/%s", lts_dest, name);
    FILE *f = fopen(path, "rb");
    return f ? (fclose(f), true) : false;
}

static void lts_begin(ltStep_t step) {
    char port[8];
    LT_Begin(step);
    lt.wait = lts_waits;
    snprintf(port, sizeof(port), "%u", (unsigned)lts_port());
    Cvar_Set("cl_share_port", port);
}

static void lts_end(void) {
    T_ASSERT(!LS_HostRunning()); /* the launcher closing ends sharing */
    LT_ShareReset();
}

/* The computer without the files: another launcher's row, the copy view, a decline there, then the files and Play. */
static void lts_step_copy(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Chooser() || !LT_Find("Copy from TESTHOST")) return;
        T_ASSERT(LT_Find("On your network"));
        T_ASSERT(LT_Find("Copy...")); /* the only thing to choose is chosen, so the first button offers it */
        T_ASSERT(LT_Click("Copy from TESTHOST"));
        lt.stage++;
        break;
    case 1:
        if (!LT_Find("Change Folder...")) return;
        T_ASSERT(LT_DrawnPart("share-home/Warcraft III")); /* where it goes, before anything is written */
        T_ASSERT(LT_DrawnPart("asks its player before it sends them"));
        T_ASSERT(LT_Click("Copy"));
        lt.stage++;
        break;
    case 2: /* the host is this process, so its prompt is here too; Enter lands on Decline */
        if (!LT_DrawnPart("wants to copy your Warcraft III files")) return;
        LT_Key(SDLK_RETURN);
        lt.stage++;
        break;
    case 3:
        if (!LT_DrawnPart("TESTHOST declined")) return;
        T_ASSERT(!lts_copied("War3.mpq"));
        T_ASSERT(LT_Click("Copy Again"));
        lt.stage++;
        break;
    case 4:
        if (!LT_DrawnPart("wants to copy your Warcraft III files")) return;
        LT_Key(SDLK_RIGHT), LT_Key(SDLK_RETURN); /* Allow */
        lt.stage++;
        break;
    case 5:
        if (LT_Chooser() || LT_DrawnPart("Copy from") || !LT_Find("Play")) return;
        LT_Pad(SDL_CONTROLLER_BUTTON_B);
        lt.stage++;
        break;
    }
}

TEST(launcher, copies_the_files_from_a_launcher_on_the_network) {
    lanShareSelf_t const host = { "1111111111111111", "TESTHOST" };
    PATHSTR dir, home, before;
    cstring_t const old = getenv(LTS_HOME);
    lts_begin(lts_step_copy);
    LT_Install("launcher-share-host", true, dir);
    snprintf(home, sizeof(home), "%s", Test_TempPath("launcher-share-home"));
    snprintf(before, sizeof(before), "%s", old ? old : "");
    snprintf(lts_dest, sizeof(lts_dest), "%s/Warcraft III", home);
    UPD_RemoveTree(home);
    lts_setenv(LTS_HOME, home);
    T_ASSERT(LS_HostStart(&host, dir, "Reign of Chaos + The Frozen Throne", "", lts_port()));
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 6u);
    T_ASSERT(lts_copied("War3.mpq") && lts_copied("War3x.mpq") && lts_copied("War3Local.mpq"));
    T_STREQ(Cvar_String("data", ""), lts_dest); /* the copy is the install in use, kept for the next start */
    lts_setenv(LTS_HOME, before);
    lts_end();
}

/* The computer with the files: off by default, then a request shows who asks; B declines, and Always allow is kept. */
static void lts_step_host(void) {
    lanShareSelf_t const laptop = { "2222222222222222", "LAPTOP" };
    lanSharePeer_t peer = { .port = lts_port(), .name = "DESKTOP" };
    lanShareCopyStatus_t status;
    memcpy(&peer.addr, (uint8_t const[4]){ 127, 0, 0, 1 }, sizeof(peer.addr));
    LS_CopyStatus(&status);
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        T_ASSERT(!LS_HostRunning());
        LT_Pad(SDL_CONTROLLER_BUTTON_Y);
        lt.stage++;
        break;
    case 1:
        if (!LT_Find("Share files on my network")) return;
        T_ASSERT(LT_Click("Share files on my network"));
        lt.stage++;
        break;
    case 2:
        if (!LS_HostRunning()) return;
        T_STREQ(Cvar_String("cl_share", ""), "1");
        T_ASSERT(LT_DrawnPart("Each one asks here first"));
        LT_Key(SDLK_ESCAPE);
        T_ASSERT(LS_CopyStart(&laptop, &peer, lts_dest));
        lt.stage++;
        break;
    case 3:
        if (!LT_DrawnPart("LAPTOP (127.0.0.1) wants to copy your Warcraft III files")) return;
        T_ASSERT(LT_Find("Always allow this computer") && LT_Find("Decline") && LT_Find("Allow"));
        LT_Pad(SDL_CONTROLLER_BUTTON_B);
        lt.stage++;
        break;
    case 4: /* the launcher puts a copy that ended away, so IDLE says the decline arrived */
        if (status.state != LSC_IDLE) return;
        T_ASSERT(!LT_DrawnPart("wants to copy") && !lts_copied("War3.mpq"));
        T_STREQ(Cvar_String("cl_share_allow", ""), "");
        T_ASSERT(LS_CopyStart(&laptop, &peer, lts_dest));
        lt.stage++;
        break;
    case 5:
        if (!LT_DrawnPart("wants to copy")) return;
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_UP), LT_Pad(SDL_CONTROLLER_BUTTON_A); /* Always allow */
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_RIGHT), LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        LT_Pad(SDL_CONTROLLER_BUTTON_A); /* Allow */
        lt.stage++;
        break;
    case 6:
        lts_told |= LT_DrawnPart("Checking shared files") || LT_DrawnPart("Sending files: ");
        if (status.state != LSC_IDLE) return;
        T_ASSERT(lts_copied("War3.mpq") && lts_copied("War3xLocal.mpq"));
        T_STREQ(Cvar_String("cl_share_allow", ""), "2222222222222222");
        LT_Pad(SDL_CONTROLLER_BUTTON_B);
        lt.stage++;
        break;
    }
}

/* A map large enough that hashing and sending it takes many launcher frames, for the status line. */
static void lts_large_map(cstring_t install) {
    static char const zeros[65536];
    char path[MAX_PATHLEN + 32];
    snprintf(path, sizeof(path), "%s/Maps/Large.w3x", install);
    UPD_MakeDirs(path);
    FILE *f = fopen(path, "wb");
    FOR_LOOP(i, 256) T_EQ(fwrite(zeros, 1, sizeof(zeros), f), sizeof(zeros)); /* 16 MB */
    fclose(f);
}

TEST(launcher, asks_before_another_computer_copies_its_files) {
    PATHSTR dir;
    lts_begin(lts_step_host);
    lts_told = false;
    LT_Install("launcher-share-own", true, dir);
    lts_large_map(dir);
    snprintf(lts_dest, sizeof(lts_dest), "%s", Test_TempPath("launcher-share-laptop"));
    UPD_RemoveTree(lts_dest);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 7u);
    T_ASSERT(lts_told);
    UPD_RemoveTree(lts_dest), UPD_RemoveTree(dir);
    lts_end();
}
