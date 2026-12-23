#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "../hud/hud_local.h"
#include "../hud/command_card_refresh.h"
#include "common/ui_command_grid.h"
#include "t_utils.h"
#include "t_aura_clock.h"

/* Issue #2823: Spell Book (Aspb) command-card submenu, sequential cell layout,
 * casting/target-mode navigation, shared cooldowns (DataB/spb2), Base Order ID
 * stacking/merging (DataE/spb5), min/max spell selection (DataC/DataD),
 * multi-level & hero-learnable books, disabled passive containers, and
 * item-granted Spell Books (measured in retail Warcraft III 1.29.2). */

#define SB_T_ASPB MAKEFOURCC('A','s','p','b') // rawcode; stock Spell Book
#define SB_T_A001 MAKEFOURCC('A','0','0','1') // rawcode; unshared interactive book (spb2=0, spb5=spellbook)
#define SB_T_A002 MAKEFOURCC('A','0','0','2') // rawcode; shared-CD book (spb2=1, Cool=10, spb5=spellbook)
#define SB_T_A003 MAKEFOURCC('A','0','0','3') // rawcode; merge peer book (spb2=0, spb5=spellbook)
#define SB_T_A004 MAKEFOURCC('A','0','0','4') // rawcode; distinct-order book (spb2=1, spb5=absorb)
#define SB_T_A005 MAKEFOURCC('A','0','0','5') // rawcode; passive stat + aura container book
#define SB_T_A006 MAKEFOURCC('A','0','0','6') // rawcode; min=2 max=2 subset book (4 spells)
#define SB_T_A007 MAKEFOURCC('A','0','0','7') // rawcode; min=1 max=3 subset book (4 spells)
#define SB_T_A008 MAKEFOURCC('A','0','0','8') // rawcode; 2-level unit book
#define SB_T_A009 MAKEFOURCC('A','0','0','9') // rawcode; 2-level hero-learnable book (aher=1)
#define SB_T_A00I MAKEFOURCC('A','0','0','I') // rawcode; item-granted Spell Book (aite=1, spb2=1)
#define SB_T_A00A MAKEFOURCC('A','0','0','A') // rawcode; custom Roar (instant, 4s CD, 0 mana, authored pos 2,2)
#define SB_T_A00B MAKEFOURCC('A','0','0','B') // rawcode; custom Holy Light (unit target, 6s CD, 0 mana, pos 3,1)
#define SB_T_A00C MAKEFOURCC('A','0','0','C') // rawcode; custom Devotion Aura (+4 armor, unit passive, pos 1,2)
#define SB_T_A00D MAKEFOURCC('A','0','0','D') // rawcode; custom Berserk (instant, 6s CD, 0 mana, pos 3,2)
#define SB_T_A00E MAKEFOURCC('A','0','0','E') // rawcode; custom Critical Strike (100% 2x, unit passive)
#define SB_T_A00F MAKEFOURCC('A','0','0','F') // rawcode; custom Evasion (100%, unit passive)
#define SB_T_A00G MAKEFOURCC('A','0','0','G') // rawcode; custom Bash (100%, +50 dmg, unit passive)
#define SB_T_A00H MAKEFOURCC('A','0','0','H') // rawcode; custom combat passives book (Crit/Ev/Bash/Feedback)
#define SB_T_AID5 MAKEFOURCC('A','I','d','5') // rawcode; Defense Bonus +5
#define SB_T_AIAT MAKEFOURCC('A','I','a','t') // rawcode; Attack Bonus +7
#define SB_T_AISX MAKEFOURCC('A','I','s','x') // rawcode; Attack Speed +20%
#define SB_T_AILF MAKEFOURCC('A','I','l','f') // rawcode; Max Life +150
#define SB_T_AIMZ MAKEFOURCC('A','I','m','z') // rawcode; Max Mana +100
#define SB_T_AIX1 MAKEFOURCC('A','I','x','1') // rawcode; All Stats +2
#define SB_T_AIMS MAKEFOURCC('A','I','m','s') // rawcode; Move Speed +60
#define SB_T_AREL MAKEFOURCC('A','r','e','l') // rawcode; Life Regen +3
#define SB_T_AFBK MAKEFOURCC('A','f','b','k') // rawcode; Feedback (20 mana burn)
#define SB_T_A00J MAKEFOURCC('A','0','0','J') // rawcode; 0s-CD Roar for zero-CD shared book check
#define SB_T_A00K MAKEFOURCC('A','0','0','K') // rawcode; shared-CD book (spb2=1, Cool=10) with 0s-CD A00J
#define SB_T_I001 MAKEFOURCC('I','0','0','1') // rawcode; custom Spell Book item carrying A00I

static char const sb_test_slk[] =
    "ID;PWXL;N;EBB;Y32;X24\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"hero\"\nC;Y1;X4;K\"item\"\n"
    "C;Y1;X5;K\"levels\"\nC;Y1;X6;K\"reqLevel\"\nC;Y1;X7;K\"levelSkip\"\n"
    "C;Y1;X8;K\"Cool1\"\nC;Y1;X9;K\"Cost1\"\nC;Y1;X10;K\"Rng1\"\nC;Y1;X11;K\"Area1\"\n"
    "C;Y1;X12;K\"Dur1\"\nC;Y1;X13;K\"targs1\"\nC;Y1;X14;K\"BuffID1\"\n"
    "C;Y1;X15;K\"DataA1\"\nC;Y1;X16;K\"DataB1\"\nC;Y1;X17;K\"DataC1\"\nC;Y1;X18;K\"DataD1\"\nC;Y1;X19;K\"DataE1\"\n"
    "C;Y1;X20;K\"DataA2\"\nC;Y1;X21;K\"DataB2\"\nC;Y1;X22;K\"DataC2\"\nC;Y1;X23;K\"DataD2\"\nC;Y1;X24;K\"DataE2\"\n"
    /* Stock base rows */
    "C;Y2;X1;K\"Aspb\"\nC;Y2;X2;K\"Aspb\"\nC;Y2;X3;K0\nC;Y2;X4;K1\nC;Y2;X5;K1\nC;Y2;X19;K\"spellbook\"\n"
    "C;Y3;X1;K\"AInv\"\nC;Y3;X2;K\"AInv\"\nC;Y3;X3;K0\nC;Y3;X4;K0\nC;Y3;X5;K1\nC;Y3;X15;K6\nC;Y3;X17;K1\nC;Y3;X18;K1\nC;Y3;X19;K1\n"
    /* Contained active & passive spells */
    "C;Y4;X1;K\"A00A\"\nC;Y4;X2;K\"Aroa\"\nC;Y4;X3;K0\nC;Y4;X5;K2\nC;Y4;X8;K4\nC;Y4;X9;K0\nC;Y4;X11;K500\nC;Y4;X12;K10\nC;Y4;X14;K\"Broa\"\nC;Y4;X15;K0.25\n"
    "C;Y5;X1;K\"A00B\"\nC;Y5;X2;K\"AHhb\"\nC;Y5;X3;K0\nC;Y5;X5;K1\nC;Y5;X8;K6\nC;Y5;X9;K0\nC;Y5;X10;K800\nC;Y5;X13;K\"air,ground,friend,organic,nonhero,hero\"\nC;Y5;X15;K200\n"
    "C;Y6;X1;K\"A00C\"\nC;Y6;X2;K\"AHad\"\nC;Y6;X3;K0\nC;Y6;X5;K1\nC;Y6;X11;K900\nC;Y6;X13;K\"air,ground,friend,self,vuln,invu\"\nC;Y6;X14;K\"BHad\"\nC;Y6;X15;K4\n"
    "C;Y7;X1;K\"A00D\"\nC;Y7;X2;K\"Absk\"\nC;Y7;X3;K0\nC;Y7;X5;K1\nC;Y7;X8;K6\nC;Y7;X9;K0\nC;Y7;X12;K12\nC;Y7;X14;K\"Bbsk\"\nC;Y7;X15;K0.2\nC;Y7;X16;K0.5\n"
    "C;Y8;X1;K\"A00E\"\nC;Y8;X2;K\"AOcr\"\nC;Y8;X3;K0\nC;Y8;X5;K1\nC;Y8;X15;K100\nC;Y8;X16;K2.0\n"
    "C;Y9;X1;K\"A00F\"\nC;Y9;X2;K\"AEev\"\nC;Y9;X3;K0\nC;Y9;X5;K1\nC;Y9;X15;K1.0\n"
    "C;Y10;X1;K\"A00G\"\nC;Y10;X2;K\"AHbh\"\nC;Y10;X3;K0\nC;Y10;X5;K1\nC;Y10;X15;K100\nC;Y10;X17;K50\n"
    "C;Y11;X1;K\"Afbk\"\nC;Y11;X2;K\"Afbk\"\nC;Y11;X3;K0\nC;Y11;X5;K1\nC;Y11;X15;K20\nC;Y11;X16;K1\nC;Y11;X17;K20\nC;Y11;X18;K1\n"
    /* Item stat passives */
    "C;Y12;X1;K\"AId5\"\nC;Y12;X2;K\"AIde\"\nC;Y12;X4;K1\nC;Y12;X5;K1\nC;Y12;X15;K5\n"
    "C;Y13;X1;K\"AIat\"\nC;Y13;X2;K\"AIat\"\nC;Y13;X4;K1\nC;Y13;X5;K1\nC;Y13;X15;K7\n"
    "C;Y14;X1;K\"AIsx\"\nC;Y14;X2;K\"AIas\"\nC;Y14;X4;K1\nC;Y14;X5;K1\nC;Y14;X15;K0.2\n"
    "C;Y15;X1;K\"AIlf\"\nC;Y15;X2;K\"AIml\"\nC;Y15;X4;K1\nC;Y15;X5;K1\nC;Y15;X15;K150\n"
    "C;Y16;X1;K\"AImz\"\nC;Y16;X2;K\"AImm\"\nC;Y16;X4;K1\nC;Y16;X5;K1\nC;Y16;X15;K100\n"
    "C;Y17;X1;K\"AIx1\"\nC;Y17;X2;K\"AIab\"\nC;Y17;X4;K1\nC;Y17;X5;K1\nC;Y17;X15;K2\nC;Y17;X16;K2\nC;Y17;X17;K2\n"
    "C;Y18;X1;K\"AIms\"\nC;Y18;X2;K\"AIms\"\nC;Y18;X4;K1\nC;Y18;X5;K1\nC;Y18;X15;K60\n"
    "C;Y19;X1;K\"Arel\"\nC;Y19;X2;K\"Arel\"\nC;Y19;X4;K1\nC;Y19;X5;K1\nC;Y19;X15;K3\n"
    /* Custom Spell Books */
    "C;Y20;X1;K\"A001\"\nC;Y20;X2;K\"Aspb\"\nC;Y20;X3;K0\nC;Y20;X4;K0\nC;Y20;X5;K1\nC;Y20;X8;K10\n"
    "C;Y20;X15;K\"A00A,A00B,A00C\"\nC;Y20;X16;K0\nC;Y20;X17;K3\nC;Y20;X18;K3\nC;Y20;X19;K\"spellbook\"\n"
    "C;Y21;X1;K\"A002\"\nC;Y21;X2;K\"Aspb\"\nC;Y21;X3;K0\nC;Y21;X4;K0\nC;Y21;X5;K1\nC;Y21;X8;K10\n"
    "C;Y21;X15;K\"A00A,A00D\"\nC;Y21;X16;K1\nC;Y21;X17;K2\nC;Y21;X18;K2\nC;Y21;X19;K\"spellbook\"\n"
    "C;Y22;X1;K\"A003\"\nC;Y22;X2;K\"Aspb\"\nC;Y22;X3;K0\nC;Y22;X4;K0\nC;Y22;X5;K1\nC;Y22;X8;K10\n"
    "C;Y22;X15;K\"A00D\"\nC;Y22;X16;K0\nC;Y22;X17;K1\nC;Y22;X18;K1\nC;Y22;X19;K\"spellbook\"\n"
    "C;Y23;X1;K\"A004\"\nC;Y23;X2;K\"Aspb\"\nC;Y23;X3;K0\nC;Y23;X4;K0\nC;Y23;X5;K1\nC;Y23;X8;K10\n"
    "C;Y23;X15;K\"A00D\"\nC;Y23;X16;K1\nC;Y23;X17;K1\nC;Y23;X18;K1\nC;Y23;X19;K\"absorb\"\n"
    "C;Y24;X1;K\"A005\"\nC;Y24;X2;K\"Aspb\"\nC;Y24;X3;K0\nC;Y24;X4;K0\nC;Y24;X5;K1\n"
    "C;Y24;X15;K\"AId5,AIat,AIsx,AIlf,AImz,AIx1,AIms,Arel,A00C\"\nC;Y24;X16;K0\nC;Y24;X17;K9\nC;Y24;X18;K9\nC;Y24;X19;K\"ambush\"\n"
    "C;Y25;X1;K\"A00H\"\nC;Y25;X2;K\"Aspb\"\nC;Y25;X3;K0\nC;Y25;X4;K0\nC;Y25;X5;K1\n"
    "C;Y25;X15;K\"A00E,A00F,A00G,Afbk\"\nC;Y25;X16;K0\nC;Y25;X17;K4\nC;Y25;X18;K4\nC;Y25;X19;K\"avatar\"\n"
    "C;Y26;X1;K\"A006\"\nC;Y26;X2;K\"Aspb\"\nC;Y26;X3;K0\nC;Y26;X4;K0\nC;Y26;X5;K1\n"
    "C;Y26;X15;K\"A00A,A00D,A00B,AId5\"\nC;Y26;X16;K0\nC;Y26;X17;K2\nC;Y26;X18;K2\nC;Y26;X19;K\"barkskin\"\n"
    "C;Y27;X1;K\"A007\"\nC;Y27;X2;K\"Aspb\"\nC;Y27;X3;K0\nC;Y27;X4;K0\nC;Y27;X5;K1\n"
    "C;Y27;X15;K\"A00A,A00D,A00B,AId5\"\nC;Y27;X16;K0\nC;Y27;X17;K1\nC;Y27;X18;K3\nC;Y27;X19;K\"banish\"\n"
    "C;Y28;X1;K\"A008\"\nC;Y28;X2;K\"Aspb\"\nC;Y28;X3;K0\nC;Y28;X4;K0\nC;Y28;X5;K2\n"
    "C;Y28;X15;K\"A00A,AId5\"\nC;Y28;X16;K0\nC;Y28;X17;K2\nC;Y28;X18;K2\nC;Y28;X19;K\"blizzard\"\n"
    "C;Y28;X20;K\"A00D,AIlf\"\nC;Y28;X21;K0\nC;Y28;X22;K2\nC;Y28;X23;K2\nC;Y28;X24;K\"blizzard\"\n"
    "C;Y29;X1;K\"A009\"\nC;Y29;X2;K\"Aspb\"\nC;Y29;X3;K1\nC;Y29;X4;K0\nC;Y29;X5;K2\nC;Y29;X6;K1\nC;Y29;X7;K1\n"
    "C;Y29;X15;K\"A00A,AId5\"\nC;Y29;X16;K0\nC;Y29;X17;K2\nC;Y29;X18;K2\nC;Y29;X19;K\"carrionswarm\"\n"
    "C;Y29;X20;K\"A00A,A00D,AIlf\"\nC;Y29;X21;K0\nC;Y29;X22;K3\nC;Y29;X23;K3\nC;Y29;X24;K\"carrionswarm\"\n"
    "C;Y30;X1;K\"A00I\"\nC;Y30;X2;K\"Aspb\"\nC;Y30;X3;K0\nC;Y30;X4;K1\nC;Y30;X5;K1\nC;Y30;X8;K10\n"
    "C;Y30;X15;K\"AId5,A00A\"\nC;Y30;X16;K1\nC;Y30;X17;K2\nC;Y30;X18;K2\nC;Y30;X19;K\"chainlightning\"\n"
    "C;Y31;X1;K\"A00J\"\nC;Y31;X2;K\"Aroa\"\nC;Y31;X3;K0\nC;Y31;X5;K1\nC;Y31;X8;K0\nC;Y31;X9;K0\nC;Y31;X11;K500\nC;Y31;X12;K10\nC;Y31;X14;K\"Broa\"\nC;Y31;X15;K0.25\n"
    "C;Y32;X1;K\"A00K\"\nC;Y32;X2;K\"Aspb\"\nC;Y32;X3;K0\nC;Y32;X4;K0\nC;Y32;X5;K1\nC;Y32;X8;K10\n"
    "C;Y32;X15;K\"A00J,A00D\"\nC;Y32;X16;K1\nC;Y32;X17;K2\nC;Y32;X18;K2\nC;Y32;X19;K\"charm\"\n"
    "E\n";

static char const sb_test_item_slk[] =
    "ID;PWXL;N;EBB;Y2;X8\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"cooldownID\"\n"
    "C;Y1;X5;K\"uses\"\nC;Y1;X6;K\"usable\"\nC;Y1;X7;K\"perishable\"\nC;Y1;X8;K\"droppable\"\n"
    "C;Y2;X1;K\"I001\"\nC;Y2;X2;K\"item.mdl\"\nC;Y2;X3;K\"A00I\"\nC;Y2;X4;K\"A00I\"\n"
    "C;Y2;X5;K0\nC;Y2;X6;K1\nC;Y2;X7;K0\nC;Y2;X8;K1\nE\n";

static char const sb_test_cfg[] =
    "[CmdCancel]\nArt=Cancel.blp\nButtonpos=3,2\nTip=Cancel (ESC)\nHotkey=27\n"
    "[A001]\nArt=BTNSpellBookBLS.blp\nButtonpos=0,2\nTip=Spell Book 1\nHotkey=B\n"
    "[A002]\nArt=BTNSpellBookBLS.blp\nButtonpos=1,2\nTip=Shared Book\nHotkey=V\n"
    "[A003]\nArt=BTNSpellBookBLS.blp\nButtonpos=2,2\nTip=Merge Peer\nHotkey=N\n"
    "[A004]\nArt=BTNSpellBookBLS.blp\nButtonpos=2,1\nTip=Distinct Book\nHotkey=G\n"
    "[A005]\nArt=BTNSpellBookBLS.blp\nButtonpos=3,1\nTip=Passive Book\n"
    "[A009]\nArt=BTNSpellBookBLS.blp\nResearchart=BTNSpellBookBLS.blp\nButtonpos=0,2\nResearchbuttonpos=0,0\nTip=Hero Book\nResearchtip=Learn Hero Book\nHotkey=B\n"
    "[A00A]\nArt=BTNBattleRoar.blp\nButtonpos=2,2\nTip=Book Roar\nHotkey=Q\nOrder=roar\n"
    "[A00B]\nArt=BTNHolyBolt.blp\nButtonpos=3,1\nTip=Book Holy Light\nHotkey=W\nOrder=holybolt\n"
    "[A00C]\nArt=PASBTNDevotion.blp\nButtonpos=1,2\nTip=Book Devotion Aura\n"
    "[A00D]\nArt=BTNBerserkForTrolls.blp\nButtonpos=3,2\nTip=Book Berserk\nHotkey=R\nOrder=berserk\n"
    "[A00J]\nArt=BTNBattleRoar.blp\nButtonpos=0,0\nTip=Zero CD Roar\nHotkey=T\nOrder=roar\n"
    "[A00K]\nArt=BTNSpellBookBLS.blp\nButtonpos=1,1\nTip=Zero CD Shared Book\nHotkey=Z\n"
    "[I001]\nArt=BTNSpellBookBLS.blp\nName=Custom Spell Book Item\n";

static UnitBalance_t const sb_hero_bal = {
    .id = MAKEFOURCC('H','p','a','l'), .speed = 290, .maxHealth = 650, .maxMana = 300,
    .baseHealth = 100, .baseMana = 0, .baseArmor = 2.0f,
    .strength = 22, .agility = 13, .intelligence = 17, .primaryAttribute = "STR"
};
static UnitBalance_t const sb_foot_bal = {
    .id = MAKEFOURCC('h','f','o','o'), .speed = 270, .maxHealth = 420, .maxMana = 0, .armor = 2.0f
};
static UnitWeapons_t const sb_hero_weap = {
    .id = MAKEFOURCC('H','p','a','l'), .attacksEnabled = 1,
    .attack1 = { .damageBase = 20, .damageDice = 1, .damageSides = 1, .cooldown = 2.0f, .weaponType = "normal" }
};
static UnitAbilities_t const sb_hero_abils = {
    .id = MAKEFOURCC('H','p','a','l'), .abilList = "AInv", .heroAbilList = "A009"
};
static UnitAbilities_t const sb_foot_abils = {
    .id = MAKEFOURCC('h','f','o','o'), .abilList = NULL
};

typedef struct {
    char cmd[32];
    char tip[128];
    int slot; /* 0..11 (y * 4 + x) */
    bool indicator;
} sbCapturedBtn_t;

static struct {
    int stage;
    sbCapturedBtn_t btns[16];
    uint32_t count;
    void (*old_write)(pfWriteType_t, void const *);
    void (*old_unicast)(edict_t *);
    int (*old_img)(cstring_t);
    bool installed;
} sb_cap;

static int sb_img_index(cstring_t name) { return name && *name ? 1 : 0; }

static void sb_cap_write(pfWriteType_t type, void const *value) {
    if (type == PF_BYTE && sb_cap.stage == 0) {
        sb_cap.stage = *(int32_t const *)value == svc_layout ? 1 : 9;
        return;
    }
    if (type == PF_BYTE && sb_cap.stage == 1) {
        int32_t const layer = *(int32_t const *)value;
        sb_cap.stage = layer == LAYER_COMMANDBAR ? 2 : 9;
        if (layer == LAYER_COMMANDBAR) sb_cap.count = 0;
        return;
    }
    if (type == PF_UIFRAME && sb_cap.stage == 2 && value && sb_cap.count < 16) {
        uiFrame_t const *f = value;
        if (f->flags.type != FT_COMMANDBUTTON && f->flags.type != FT_TEXTURE) return;
        int const slot = UI_CommandSlot(f);
        if (slot <= 0) return;
        sbCapturedBtn_t *b = sb_cap.btns + sb_cap.count++;
        cstring_t cmd = f->onclick ? f->onclick : "";
        if (!strncmp(cmd, "button ", 7)) cmd += 7;
        memset(b, 0, sizeof(*b));
        strlcpy(b->cmd, cmd, sizeof(b->cmd));
        if (f->tooltip) strlcpy(b->tip, f->tooltip, sizeof(b->tip));
        b->slot = slot - 1;
        b->indicator = f->flags.type == FT_TEXTURE;
    }
}

static void sb_cap_unicast(edict_t *ent) { (void)ent; sb_cap.stage = 0; }

static sbCapturedBtn_t const *sb_find_cap(cstring_t cmd) {
    FOR_LOOP(i, sb_cap.count) if (!strcmp(sb_cap.btns[i].cmd, cmd)) return sb_cap.btns + i;
    return NULL;
}

static sbCapturedBtn_t const *sb_find_tip(cstring_t needle) {
    FOR_LOOP(i, sb_cap.count) if (strstr(sb_cap.btns[i].tip, needle)) return sb_cap.btns + i;
    return NULL;
}

typedef struct {
    slkTestData_t *abil, *old_abil, *item, *old_item;
    edict_t *player;
} sbFixture_t;

static sbFixture_t sb_begin(void) {
    sbFixture_t fx = { 0 };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    memset(&sb_cap, 0, sizeof(sb_cap));
    sb_cap.old_write = gi.Write;
    sb_cap.old_unicast = gi.unicast;
    sb_cap.old_img = game_test_media.ImageIndex;
    gi.Write = sb_cap_write;
    gi.unicast = sb_cap_unicast;
    game_test_media.ImageIndex = sb_img_index;
    sb_cap.installed = true;
    fx.abil = parse_slk_string(sb_test_slk);
    fx.old_abil = G_SetSLKRows("AbilityData", fx.abil);
    fx.item = parse_slk_string(sb_test_item_slk);
    fx.old_item = G_SetSLKRows("ItemData", fx.item);
    T_ASSERT(G_TestPushAbilityConfig(sb_test_cfg));
    G_ResetHeroPassiveCaches();
    fx.player = &g_edicts[0];
    fx.player->inuse = true;
    fx.player->client = &game.clients[0];
    fx.player->client->ps.number = 0;
    fx.player->client->connected = true;
    G_ClearPlayerAbilityAvailability(fx.player->client);
    return fx;
}

static void sb_end(sbFixture_t *fx) {
    G_ClearPlayerAbilityAvailability(fx->player->client);
    G_TestPopAbilityConfig();
    G_SetSLKRows("ItemData", fx->old_item);
    G_SetSLKRows("AbilityData", fx->old_abil);
    free_slk_rows(fx->item);
    free_slk_rows(fx->abil);
    if (sb_cap.installed) {
        gi.Write = sb_cap.old_write;
        gi.unicast = sb_cap.old_unicast;
        game_test_media.ImageIndex = sb_cap.old_img;
        sb_cap.installed = false;
    }
    G_ResetHeroPassiveCaches();
}

static edict_t *sb_spawn_hero(float x, float y, uint32_t player) {
    edict_t *h = alloc_test_unit(MAKEFOURCC('H','p','a','l'), x, y);
    h->svflags |= SVF_MONSTER;
    h->s.player = player;
    h->targtype = TARG_GROUND;
    h->spawn_time = G_Time();
    h->data.UnitBalance = &sb_hero_bal;
    h->data.UnitWeapons = &sb_hero_weap;
    h->data.UnitAbilities = &sb_hero_abils;
    h->health.max_value = h->health.value = 650.0f;
    h->mana.max_value = h->mana.value = 300.0f;
    G_HeroInitializeProgression(h);
    h->unit_state->hero.level = 5;
    h->unit_state->hero.skillpoints = 5;
    G_RecomputeHeroStats(h);
    return h;
}

static edict_t *sb_spawn_foot(float x, float y, uint32_t player) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    u->svflags |= SVF_MONSTER;
    u->s.player = player;
    u->targtype = TARG_GROUND;
    u->spawn_time = G_Time();
    u->data.UnitBalance = &sb_foot_bal;
    u->data.UnitWeapons = &sb_hero_weap;
    u->data.UnitAbilities = &sb_foot_abils;
    u->health.max_value = u->health.value = 420.0f;
    u->mana.max_value = u->mana.value = 100.0f;
    return u;
}

static edict_t *sb_spawn_item(uint32_t id, float x, float y) {
    edict_t *it = G_Spawn();
    it->class_id = id;
    it->s.origin2 = (vec2_t){ x, y };
    it->spawn_time = G_Time();
    G_BindEntityData(it);
    SP_SpawnItem(it);
    return it;
}

static void sb_select(edict_t *player, edict_t *unit) {
    FOR_SELECTED_UNITS(player->client, s) G_DeselectEntity(player->client, s);
    G_SelectEntity(player->client, unit);
    G_FocusSelectedUnit(player->client, unit);
    Get_Commands_f(player);
}

static void sb_click_btn(edict_t *player, cstring_t cmd) {
    cstring_t argv[] = { "button", cmd };
    G_ClientCommand(player, 2, argv);
}

TEST(wc3_spellbook, interactive_submenu_layout_escape_and_casting) {
    sbFixture_t fx = sb_begin();
    edict_t *hero = sb_spawn_hero(0.0f, 0.0f, 0);
    edict_t *ally = sb_spawn_foot(100.0f, 0.0f, 0);
    edict_t *direct = sb_spawn_foot(-200.0f, 0.0f, 0);
    gameCommandButton_t root[12];
    uint8_t root_count;

    ally->health.value = 150.0f;
    T_ASSERT(G_ActorAddSkill(hero, SB_T_A001));
    T_ASSERT(G_ActorAddSkill(direct, SB_T_A00A));

    /* Root command card exposes A001 at 0,2 and hides all contained spells. */
    root_count = G_GetCommandButtons(hero, root, 12);
    { bool saw_book = false;
      FOR_LOOP(i, root_count) {
          if (!strcmp(root[i].command, "A001")) { saw_book = true; T_EQ(root[i].x, 0u); T_EQ(root[i].y, 2u); }
          T_ASSERT(strcmp(root[i].command, "A00A") != 0);
          T_ASSERT(strcmp(root[i].command, "A00B") != 0);
          T_ASSERT(strcmp(root[i].command, "A00C") != 0);
      }
      T_ASSERT(saw_book);
    }

    /* JASS direct order: works on direct owner, refused when only inside Spell Book; book's valid BaseOrderID succeeds. */
    T_ASSERT(unit_issueimmediateorder(direct, "roar"));
    T_ASSERT(!unit_issueimmediateorder(hero, "roar"));
    T_ASSERT(!unit_issueimmediateorder(hero, "spellbook")); /* "spellbook" is not in 1.29.2's order table */
    T_ASSERT(G_ActorAddSkill(hero, SB_T_A004));
    T_ASSERT(unit_issueimmediateorder(hero, "absorb")); /* registered DataE BaseOrderID succeeds */
    T_ASSERT(G_ActorRemoveSkill(hero, SB_T_A004));
    S_SpellResetCooldowns(hero);

    /* Open A001 submenu: sequential placement ignores authored Buttonpos, passive shown, Cancel at 3,2. */
    sb_select(fx.player, hero);
    sb_click_btn(fx.player, "A001");
    T_NOT_NULL(fx.player->client->menu.cmdbutton);
    T_NOT_NULL(fx.player->client->menu.refresh);
    { sbCapturedBtn_t const *b0 = sb_find_cap("A00A"), *b1 = sb_find_cap("A00B"),
                            *b2 = sb_find_tip("Book Devotion Aura"), *bc = sb_find_cap(STR_CmdCancel);
      T_NOT_NULL(b0); T_EQ(b0->slot, 0); T_ASSERT(!b0->indicator);
      T_NOT_NULL(b1); T_EQ(b1->slot, 1); T_ASSERT(!b1->indicator);
      T_NOT_NULL(b2); T_EQ(b2->slot, 2); T_ASSERT(b2->indicator);
      T_NOT_NULL(bc); T_EQ(bc->slot, 11);
    }

    /* Disabling a single contained spell hides it while keeping sibling cell positions. */
    G_SetPlayerAbilityAvailable(fx.player->client, SB_T_A00B, false);
    G_UpdateClientCommandCards();
    T_NOT_NULL(sb_find_cap("A00A"));
    T_NULL(sb_find_cap("A00B"));
    { sbCapturedBtn_t const *b2 = sb_find_tip("Book Devotion Aura");
      T_NOT_NULL(b2); T_EQ(b2->slot, 2);
    }
    G_SetPlayerAbilityAvailable(fx.player->client, SB_T_A00B, true);
    G_UpdateClientCommandCards();
    T_NOT_NULL(sb_find_cap("A00B"));

    /* Escape closes the Spell Book back to root command card. */
    CMD_CancelCommand(fx.player);
    T_NULL(fx.player->client->menu.cmdbutton);
    T_NOT_NULL(sb_find_cap("A001"));

    /* Unshared book (spb2=0): casting instant spell A00A executes it and keeps the book open. */
    sb_click_btn(fx.player, "A001");
    sb_click_btn(fx.player, "A00A");
    T_ASSERT(!S_SpellCooldownReady(hero, SB_T_A00A));
    T_ASSERT(S_SpellCooldownReady(hero, SB_T_A001));
    T_NOT_NULL(fx.player->client->menu.cmdbutton);
    T_NOT_NULL(sb_find_cap("A00A"));

    /* Target-mode cancel from inside Spell Book returns to the open Spell Book (not root card). */
    sb_click_btn(fx.player, "A00B");
    T_NOT_NULL(fx.player->client->menu.on_entity_selected);
    T_ASSERT(G_CancelTargetMode(fx.player));
    T_NULL(fx.player->client->menu.on_entity_selected);
    T_NOT_NULL(fx.player->client->menu.cmdbutton);
    T_NOT_NULL(sb_find_cap("A00B"));

    /* Completing a unit-target cast inside unshared Spell Book heals ally and keeps book open. */
    sb_click_btn(fx.player, "A00B");
    { char num[16];
      snprintf(num, sizeof(num), "%u", (unsigned)ally->s.number);
      cstring_t sel_argv[] = { "select", num };
      G_ClientCommand(fx.player, 2, sel_argv);
    }
    T_ASSERT(ally->health.value > 250.0f);
    T_ASSERT(!S_SpellCooldownReady(hero, SB_T_A00B));
    T_NOT_NULL(fx.player->client->menu.cmdbutton);
    T_NOT_NULL(sb_find_cap("A00B"));

    /* Open Spell Book survives G_RefreshCommandCardPreservingMode. */
    G_RefreshCommandCardPreservingMode(fx.player);
    T_NOT_NULL(fx.player->client->menu.cmdbutton);

    sb_end(&fx);
}

TEST(wc3_spellbook, shared_cooldown_and_base_order_stacking) {
    sbFixture_t fx = sb_begin();
    edict_t *hero = sb_spawn_hero(0.0f, 0.0f, 0);

    T_ASSERT(G_ActorAddSkill(hero, SB_T_A002)); /* spb2=1, Cool=10, spb5=spellbook, A00A(4s), A00D(6s) */
    T_ASSERT(G_ActorAddSkill(hero, SB_T_A004)); /* spb2=1, Cool=10, spb5=absorb, A00D(6s) */
    sb_select(fx.player, hero);

    /* Open shared-CD book A002 and cast A00A (4s): book goes on 4s cooldown (spell's CD, not book's 10s) and closes. */
    sb_click_btn(fx.player, "A002");
    sb_click_btn(fx.player, "A00A");
    T_FEQ(S_SpellCooldownRemaining(hero, SB_T_A00A), 4.0f, 0.1f);
    T_FEQ(S_SpellCooldownRemaining(hero, SB_T_A002), 4.0f, 0.1f);
    T_ASSERT(S_SpellCooldownReady(hero, SB_T_A004)); /* distinct BaseOrderID unaffected */
    T_NULL(fx.player->client->menu.cmdbutton); /* closed back to root */

    /* Re-opening A002 while on cooldown is refused; distinct book A004 opens normally. */
    sb_click_btn(fx.player, "A002");
    T_NULL(fx.player->client->menu.cmdbutton);
    sb_click_btn(fx.player, "A004");
    T_NOT_NULL(fx.player->client->menu.cmdbutton);
    T_NOT_NULL(sb_find_cap("A00D"));
    CMD_CancelCommand(fx.player);

    /* After 4.1s, A002 is ready again. */
    level.time += 4100;
    T_ASSERT(S_SpellCooldownReady(hero, SB_T_A002));

    /* Same BaseOrderID merging: disabled A003 (spb5=spellbook, A00D) merges into enabled A001 (spb5=spellbook). */
    T_ASSERT(G_ActorRemoveSkill(hero, SB_T_A002));
    T_ASSERT(G_ActorRemoveSkill(hero, SB_T_A004));
    G_SetPlayerAbilityAvailable(fx.player->client, SB_T_A003, false);
    T_ASSERT(G_ActorAddSkill(hero, SB_T_A001));
    T_ASSERT(G_ActorAddSkill(hero, SB_T_A003));
    sb_select(fx.player, hero);
    T_NOT_NULL(sb_find_cap("A001"));
    T_NULL(sb_find_cap("A003")); /* disabled book hidden from root card */
    sb_click_btn(fx.player, "A001");
    T_NOT_NULL(sb_find_cap("A00A"));
    T_NOT_NULL(sb_find_cap("A00B"));
    T_NOT_NULL(sb_find_tip("Book Devotion Aura"));
    { sbCapturedBtn_t const *merged = sb_find_cap("A00D");
      T_NOT_NULL(merged); T_EQ(merged->slot, 3);
    }

    sb_end(&fx);
}

TEST(wc3_spellbook, disabled_book_passives_levels_and_removal) {
    sbFixture_t fx = sb_begin();
    edict_t *hero = sb_spawn_hero(0.0f, 0.0f, 0);
    edict_t *ally = sb_spawn_foot(100.0f, 0.0f, 0);
    edict_t *foe = sb_spawn_foot(150.0f, 0.0f, 1);
    float const base_hp = hero->health.max_value;
    float const base_mp = hero->mana.max_value;
    float const base_arm = G_UnitArmorValue(hero);
    float const base_ally_arm = G_UnitArmorValue(ally);
    float const base_ms = S_UnitMoveSpeed(hero);
    float const base_regen = hero->unit_state->health_regen_bonus;
    int32_t const base_str = (int32_t)hero->unit_state->hero.str;
    int32_t const base_dmg = hero->unit_state->attack1.damageBase;
    float const base_temp_dmg = hero->unit_state->attack1.temporaryDamageBonus;
    gameCommandButton_t root[12];
    uint8_t root_count;

    /* Disable A005 and A00H BEFORE adding them (standard WC3 hidden-passive container idiom). */
    G_SetPlayerAbilityAvailable(fx.player->client, SB_T_A005, false);
    G_SetPlayerAbilityAvailable(fx.player->client, SB_T_A00H, false);
    T_ASSERT(G_ActorAddSkill(hero, SB_T_A005));
    T_ASSERT(G_ActorAddSkill(hero, SB_T_A00H));

    /* Neither disabled books nor any contained passives appear on the root card. */
    root_count = G_GetCommandButtons(hero, root, 12);
    FOR_LOOP(i, root_count) {
        T_ASSERT(strcmp(root[i].command, "A005") != 0);
        T_ASSERT(strcmp(root[i].command, "A00H") != 0);
        T_ASSERT(strcmp(root[i].command, "A00C") != 0);
        T_ASSERT(strcmp(root[i].command, "Afbk") != 0);
    }

    /* GetUnitAbilityLevel reports 1 for disabled books and all contained abilities. */
    T_EQ(G_UnitAbilityLevel(hero, SB_T_A005), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AID5), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AIAT), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AISX), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AILF), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AIMZ), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AIX1), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AIMS), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AREL), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_A00C), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_A00E), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_A00F), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_A00G), 1u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AFBK), 1u);

    /* Run aura update so A00C Devotion Aura applies to hero and ally. */
    auras_begin();
    S_UpdateUnitPassiveEffects(hero);
    S_UpdateUnitPassiveEffects(ally);

    /* Verify all stat & passive effects are live. */
    T_FEQ(hero->health.max_value, base_hp + 150.0f + 50.0f, 0.5f); /* AIlf +150, AIx1 +2 str (+50) */
    T_FEQ(hero->mana.max_value, base_mp + 100.0f + 30.0f, 0.5f);   /* AImz +100, AIx1 +2 int (+30) */
    T_EQ((int32_t)hero->unit_state->hero.str, base_str + 2);
    T_EQ(hero->unit_state->attack1.damageBase, base_dmg + 2);  /* AIx1 +2 primary str */
    T_FEQ(hero->unit_state->attack1.temporaryDamageBonus, base_temp_dmg + 7.0f, 0.01f); /* AIat +7 */
    T_FEQ(S_UnitMoveSpeed(hero), base_ms + 60.0f, 0.5f);
    T_FEQ(hero->unit_state->health_regen_bonus, base_regen + 3.0f, 0.01f);
    T_FEQ(G_UnitArmorValue(hero), base_arm + 5.0f + 0.6f + 4.0f, 0.1f); /* AId5 +5, +2 agi (+0.6), A00C aura (+4) */
    T_FEQ(G_UnitArmorValue(ally), base_ally_arm + 4.0f, 0.1f);
    T_ASSERT(unit_status_modifier_total(hero, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT) >= 0.19f);

    /* Combat passives inside disabled A00H: 100% Crit, 100% Evasion, 100% Bash, Feedback. */
    T_FEQ(S_CriticalStrikeMultiplier(hero, 100.0f), 2.0f, 0.01f);
    T_ASSERT(S_EvasionRoll(hero));
    T_EQ(S_ResolveAbilityAlias(hero, MAKEFOURCC('A','H','b','h')).alias, SB_T_A00G);
    { float const fd = S_FeedbackDamage(hero, foe, 50.0f);
      T_FEQ(fd, 70.0f, 0.1f);
      T_FEQ(foe->mana.value, 80.0f, 0.1f);
    }

    /* UnitRemoveAbility on a contained passive removes it directly and reverts its bonus. */
    T_ASSERT(G_ActorRemoveSkill(hero, SB_T_AID5));
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AID5), 0u);
    T_FEQ(G_UnitArmorValue(hero), base_arm + 0.6f + 4.0f, 0.1f);

    /* Removing disabled Spell Books reverts all remaining stats and combat passives. */
    T_ASSERT(G_ActorRemoveSkill(hero, SB_T_A005));
    T_ASSERT(G_ActorRemoveSkill(hero, SB_T_A00H));
    T_EQ(G_UnitAbilityLevel(hero, SB_T_A005), 0u);
    T_EQ(G_UnitAbilityLevel(hero, SB_T_AILF), 0u);
    T_FEQ(hero->health.max_value, base_hp, 0.5f);
    T_FEQ(hero->mana.max_value, base_mp, 0.5f);
    T_EQ((int32_t)hero->unit_state->hero.str, base_str);
    T_EQ(hero->unit_state->attack1.damageBase, base_dmg);
    T_FEQ(hero->unit_state->attack1.temporaryDamageBonus, base_temp_dmg, 0.01f);
    T_FEQ(S_UnitMoveSpeed(hero), base_ms, 0.5f);
    T_FEQ(hero->unit_state->health_regen_bonus, base_regen, 0.01f);
    T_ASSERT(unit_status_modifier_total(hero, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT) < 0.01f);
    T_FEQ(S_CriticalStrikeMultiplier(hero, 100.0f), 1.0f, 0.01f);
    T_ASSERT(!S_EvasionRoll(hero));

    sb_end(&fx);
}

TEST(wc3_spellbook, minmax_multilevel_hero_learnable_and_items) {
    sbFixture_t fx = sb_begin();
    edict_t *u_mm = sb_spawn_foot(0.0f, 0.0f, 0);
    edict_t *u_mm2 = sb_spawn_foot(50.0f, 0.0f, 0);
    edict_t *u_lvl = sb_spawn_foot(100.0f, 0.0f, 0);
    edict_t *hero = sb_spawn_hero(200.0f, 0.0f, 0);
    edict_t *carrier = sb_spawn_hero(300.0f, 0.0f, 0);
    float const lvl_base_hp = u_lvl->health.max_value;
    float const lvl_base_arm = G_UnitArmorValue(u_lvl);

    /* Min == Max (2,2 out of 4): deterministically takes first 2 spells. */
    T_ASSERT(G_ActorAddSkill(u_mm, SB_T_A006));
    T_EQ(G_UnitAbilityLevel(u_mm, SB_T_A00A), 1u);
    T_EQ(G_UnitAbilityLevel(u_mm, SB_T_A00D), 1u);
    T_EQ(G_UnitAbilityLevel(u_mm, SB_T_A00B), 0u);
    T_EQ(G_UnitAbilityLevel(u_mm, SB_T_AID5), 0u);

    /* Min < Max (1,3 out of 4): selects between 1 and 3 spells. */
    T_ASSERT(G_ActorAddSkill(u_mm2, SB_T_A007));
    { uint32_t chosen = (G_UnitAbilityLevel(u_mm2, SB_T_A00A) > 0) + (G_UnitAbilityLevel(u_mm2, SB_T_A00D) > 0) +
                        (G_UnitAbilityLevel(u_mm2, SB_T_A00B) > 0) + (G_UnitAbilityLevel(u_mm2, SB_T_AID5) > 0);
      T_ASSERT(chosen >= 1u && chosen <= 3u);
    }

    /* Multi-level unit book A008: L1 (A00A, AId5) -> L2 (A00D, AIlf) -> back to L1. */
    T_ASSERT(G_ActorAddSkill(u_lvl, SB_T_A008));
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_A00A), 1u);
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_AID5), 1u);
    T_FEQ(G_UnitArmorValue(u_lvl), lvl_base_arm + 5.0f, 0.1f);
    T_EQ(G_UnitSetAbilityLevel(u_lvl, SB_T_A00A, 2), 2u); /* SetUnitAbilityLevel on contained spell */
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_A00A), 2u);

    T_EQ(G_UnitSetAbilityLevel(u_lvl, SB_T_A008, 2), 2u);
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_A00A), 0u);
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_AID5), 0u);
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_A00D), 1u);
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_AILF), 1u);
    T_FEQ(G_UnitArmorValue(u_lvl), lvl_base_arm, 0.1f);
    T_FEQ(u_lvl->health.max_value, lvl_base_hp + 150.0f, 0.5f);

    T_EQ(G_UnitSetAbilityLevel(u_lvl, SB_T_A008, 1), 1u);
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_A00A), 1u);
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_AID5), 1u);
    T_EQ(G_UnitAbilityLevel(u_lvl, SB_T_AILF), 0u);
    T_FEQ(u_lvl->health.max_value, lvl_base_hp, 0.5f);
    T_FEQ(G_UnitArmorValue(u_lvl), lvl_base_arm + 5.0f, 0.1f);

    /* Hero-learnable Spell Book A009: inactive before learning, L1 -> L2 swaps contained abilities. */
    { float const h_hp0 = hero->health.max_value, h_arm0 = G_UnitArmorValue(hero);
      T_EQ(G_UnitAbilityLevel(hero, SB_T_A009), 0u);
      T_EQ(G_UnitAbilityLevel(hero, SB_T_AID5), 0u);
      T_ASSERT(G_HeroLearnSkill(hero, SB_T_A009));
      T_EQ(G_UnitAbilityLevel(hero, SB_T_A009), 1u);
      T_EQ(G_UnitAbilityLevel(hero, SB_T_A00A), 1u);
      T_FEQ(G_UnitArmorValue(hero), h_arm0 + 5.0f, 0.1f);
      T_ASSERT(G_HeroLearnSkill(hero, SB_T_A009));
      T_EQ(G_UnitAbilityLevel(hero, SB_T_A009), 2u);
      T_EQ(G_UnitAbilityLevel(hero, SB_T_AID5), 0u);
      T_EQ(G_UnitAbilityLevel(hero, SB_T_A00D), 1u);
      T_FEQ(G_UnitArmorValue(hero), h_arm0, 0.1f);
      T_FEQ(hero->health.max_value, h_hp0 + 150.0f, 0.5f);
    }

    /* Item-granted Spell Book I001 (A00I: AId5 + A00A, spb2=1): passive applies, use opens submenu, drop reverts. */
    { float const c_arm0 = G_UnitArmorValue(carrier);
      edict_t *item = sb_spawn_item(SB_T_I001, carrier->s.origin2.x, carrier->s.origin2.y);
      T_NOT_NULL(item);
      T_ASSERT(G_PickupItem(carrier, item));
      T_EQ(G_UnitAbilityLevel(carrier, SB_T_A00I), 1u);
      T_EQ(G_UnitAbilityLevel(carrier, SB_T_AID5), 1u);
      T_EQ(G_UnitAbilityLevel(carrier, SB_T_A00A), 1u);
      T_FEQ(G_UnitArmorValue(carrier), c_arm0 + 5.0f, 0.1f);

      /* Unit Spell Book (A003, DataE="spellbook") and item Spell Book (I001, DataE="spellbook") stay separate. */
      T_ASSERT(G_ActorAddSkill(carrier, SB_T_A003));
      sb_select(fx.player, carrier);
      T_NULL(sb_find_cap("A00I")); /* item Spell Book lives in inventory, not root card */
      sb_click_btn(fx.player, "A003");
      T_NOT_NULL(sb_find_cap("A00D"));
      T_NULL(sb_find_cap("A00A")); /* item book's spell does not leak into unit book */
      CMD_CancelCommand(fx.player);

      G_UseItemWithController(carrier, 0, fx.player);
      T_NOT_NULL(fx.player->client->menu.cmdbutton);
      T_NOT_NULL(sb_find_cap("A00A"));
      T_NULL(sb_find_cap("A00D")); /* unit book's spell does not leak into item book */
      sb_click_btn(fx.player, "A00A");
      T_FEQ(S_SpellCooldownRemaining(carrier, SB_T_A00I), 4.0f, 0.1f);
      T_NULL(fx.player->client->menu.cmdbutton);
      T_ASSERT(G_InventoryItem(carrier, 0) == item); /* Spell Book item not consumed */
      T_ASSERT(G_ActorRemoveSkill(carrier, SB_T_A003));

      T_ASSERT(G_DropItem(carrier, 0));
      T_EQ(G_UnitAbilityLevel(carrier, SB_T_A00I), 0u);
      T_EQ(G_UnitAbilityLevel(carrier, SB_T_AID5), 0u);
      T_FEQ(G_UnitArmorValue(carrier), c_arm0, 0.1f);
    }

    sb_end(&fx);
}

TEST(wc3_spellbook, edge_cases_abillist_zero_cd_enabled_merge_and_multiselect) {
    static UnitAbilities_t const abil_list_book = {
        .id = MAKEFOURCC('h','f','o','o'), .abilList = "A005"
    };
    sbFixture_t fx = sb_begin();
    edict_t *u_native = sb_spawn_foot(0.0f, 0.0f, 0);
    edict_t *h1 = sb_spawn_hero(100.0f, 0.0f, 0);
    edict_t *h2 = sb_spawn_hero(200.0f, 0.0f, 0);
    float const nat_hp0 = u_native->health.max_value;
    float const nat_temp_dmg0 = u_native->unit_state->attack1.temporaryDamageBonus;

    /* Unit with Aspb in UnitAbilities::abilList: A_UNIT_INIT applies passives exactly once. */
    u_native->data.UnitAbilities = &abil_list_book;
    S_UnitAbilityEvent(u_native, A_UNIT_INIT);
    T_FEQ(u_native->health.max_value, nat_hp0 + 150.0f, 0.5f);
    T_FEQ(u_native->unit_state->attack1.temporaryDamageBonus, nat_temp_dmg0 + 7.0f, 0.01f);
    T_ASSERT(G_ActorRemoveSkill(u_native, SB_T_A005));
    T_FEQ(u_native->health.max_value, nat_hp0, 0.5f);
    T_FEQ(u_native->unit_state->attack1.temporaryDamageBonus, nat_temp_dmg0, 0.01f);

    /* Add-then-disable keeps passives live while hiding the book button. */
    { float const h1_hp0 = h1->health.max_value;
      T_ASSERT(G_ActorAddSkill(h1, SB_T_A005));
      T_FEQ(h1->health.max_value, h1_hp0 + 200.0f, 0.5f);
      G_SetPlayerAbilityAvailable(fx.player->client, SB_T_A005, false);
      T_FEQ(h1->health.max_value, h1_hp0 + 200.0f, 0.5f);
      sb_select(fx.player, h1);
      T_NULL(sb_find_cap("A005"));
      G_SetPlayerAbilityAvailable(fx.player->client, SB_T_A005, true);
      T_ASSERT(G_ActorRemoveSkill(h1, SB_T_A005));
      T_FEQ(h1->health.max_value, h1_hp0, 0.5f);
    }

    /* Two ENABLED books sharing BaseOrderID="spellbook" both appear on root card and merge in submenu. */
    T_ASSERT(G_ActorAddSkill(h1, SB_T_A001));
    T_ASSERT(G_ActorAddSkill(h1, SB_T_A003));
    T_ASSERT(G_ActorAddSkill(h1, SB_T_A00K)); /* spb2=1, Cool=10, contains 0s-CD A00J */
    sb_select(fx.player, h1);
    T_NOT_NULL(sb_find_cap("A001"));
    T_NOT_NULL(sb_find_cap("A003"));
    sb_click_btn(fx.player, "A003");
    T_NOT_NULL(sb_find_cap("A00A"));
    T_NOT_NULL(sb_find_cap("A00D"));
    CMD_CancelCommand(fx.player);

    /* Casting a 0s-cooldown spell inside a spb2=1 Cool=10 book leaves book CD at 0s and keeps it open. */
    sb_click_btn(fx.player, "A00K");
    sb_click_btn(fx.player, "A00J");
    T_ASSERT(S_SpellCooldownReady(h1, SB_T_A00K));
    T_ASSERT(S_SpellBookIsOpen(fx.player->client));

    /* Multi-selected units: preserve open Spell Book across G_RefreshCommandCardPreservingMode,
     * then cleanly reset on switching selection to a unit without that book. */
    G_SelectEntity(fx.player->client, h2);
    G_RefreshCommandCardPreservingMode(fx.player);
    T_ASSERT(S_SpellBookIsOpen(fx.player->client));
    sb_select(fx.player, h2);
    T_ASSERT(!S_SpellBookIsOpen(fx.player->client));

    sb_end(&fx);
}
#endif
