#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "../hud/hud_local.h"
#include "../hud/command_card_refresh.h"
#include "../world/g_day_night.h"
#include "common/ui_command_grid.h"
#include "t_utils.h"

/* Issue #2836: Active item abilities (AIda, AIhe, AIha, AIma, AImr, AIre, AIra,
 * AIsp, AIsa, AIvi, AIvu, AIrg/AIsl/AIpr/AIp1, AIfs, AIct, AIdi, AIrs/APrl,
 * AIrv, Aret, Amec, AItb, ANse, Aspp, APwt, AIpv) placed on units or buildings
 * (with aite=0 or aite=1) or inside Spell Books (Aspb) appear as castable
 * command buttons, cast with their retail 1.29.2 order IDs, consume mana,
 * start cooldowns, apply effects, and fire full spell events. Pure powerup
 * item classes (AIgo, AIlu, AIsm, AIam, AIim, AIxm, AIem, AIlm, AImi, AIaa,
 * AIgf, AIrb) and passive item stats (AIde, AIat) stay hidden even when aite=0. */

#define IAC_AIDA0 MAKEFOURCC('A','0','0','G') // custom AIda aite=0 (Mass Cancellation)
#define IAC_AIDA1 MAKEFOURCC('A','0','0','1') // custom AIda aite=1 (control: still visible in 1.29.2)
#define IAC_AIDAD MAKEFOURCC('A','0','0','2') // dummy AIda aite=0 (DataA=0, Area=0)
#define IAC_AIHE0 MAKEFOURCC('A','0','0','3') // custom AIhe aite=0
#define IAC_AIHA0 MAKEFOURCC('A','0','0','4') // custom AIha aite=0
#define IAC_AIMA0 MAKEFOURCC('A','0','0','5') // custom AIma aite=0
#define IAC_AIMR0 MAKEFOURCC('A','0','0','6') // custom AImr aite=0
#define IAC_AIRE0 MAKEFOURCC('A','0','0','7') // custom AIre aite=0
#define IAC_AIRA0 MAKEFOURCC('A','0','0','8') // custom AIra aite=0
#define IAC_AISP0 MAKEFOURCC('A','0','0','9') // custom AIsp aite=0
#define IAC_AISA0 MAKEFOURCC('A','0','0','A') // custom AIsa aite=0
#define IAC_AIVI0 MAKEFOURCC('A','0','0','B') // custom AIvi aite=0
#define IAC_AIVU0 MAKEFOURCC('A','0','0','C') // custom AIvu aite=0
#define IAC_AISL0 MAKEFOURCC('A','0','0','D') // custom AIrg (Scroll of Regen, DataD=1, Area=600) aite=0
#define IAC_AIPR0 MAKEFOURCC('A','0','0','E') // custom AIrg (Clarity Potion, DataD=1, Area=0) aite=0
#define IAC_AIRL0 MAKEFOURCC('A','0','0','F') // custom AIrg (Healing Salve, DataD=0, Rng=500) aite=0
#define IAC_AIFS0 MAKEFOURCC('A','0','0','H') // custom AIfs (Figurine) aite=0
#define IAC_AICT0 MAKEFOURCC('A','0','0','I') // custom AIct (Change TOD) aite=0
#define IAC_AIDI0 MAKEFOURCC('A','0','0','J') // custom AIdi (Point Dispel AoE) aite=0
#define IAC_AIRS0 MAKEFOURCC('A','0','0','K') // custom AIrs (Resurrection) aite=0
#define IAC_AIRV0 MAKEFOURCC('A','0','0','L') // custom AIrv (Reveal Map) aite=0
#define IAC_ARET0 MAKEFOURCC('A','0','0','M') // custom Aret (Retraining) aite=0
#define IAC_AMEC0 MAKEFOURCC('A','0','0','N') // custom Amec (Mechanical Critter) aite=0
#define IAC_AITB0 MAKEFOURCC('A','0','0','O') // custom AItb (Dust of Appearance) aite=0
#define IAC_ANSE0 MAKEFOURCC('A','0','0','P') // custom ANse (Spell Shield AoE) aite=0
#define IAC_AIPV0 MAKEFOURCC('A','0','0','Q') // custom AIpv (Vampirism) aite=0
#define IAC_AIGO0 MAKEFOURCC('A','0','0','R') // custom AIgo (Gold powerup) aite=0 -> MUST STAY HIDDEN
#define IAC_AISM0 MAKEFOURCC('A','0','0','S') // custom AIsm (Str tome) aite=0 -> MUST STAY HIDDEN
#define IAC_AIDE0 MAKEFOURCC('A','0','0','T') // custom AIde (Passive armor) aite=0 -> MUST STAY HIDDEN
#define IAC_BOOK0 MAKEFOURCC('A','0','0','U') // custom Aspb containing active item spells + AIgo

static char const iac_slk[] =
    "ID;PWXL;N;EBB;Y35;X21\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"hero\"\nC;Y1;X4;K\"item\"\n"
    "C;Y1;X5;K\"levels\"\nC;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Cost1\"\nC;Y1;X8;K\"Rng1\"\n"
    "C;Y1;X9;K\"Area1\"\nC;Y1;X10;K\"Dur1\"\nC;Y1;X11;K\"HeroDur1\"\nC;Y1;X12;K\"targs1\"\n"
    "C;Y1;X13;K\"BuffID1\"\nC;Y1;X14;K\"DataA1\"\nC;Y1;X15;K\"DataB1\"\nC;Y1;X16;K\"DataC1\"\n"
    "C;Y1;X17;K\"DataD1\"\nC;Y1;X18;K\"DataE1\"\nC;Y1;X19;K\"UnitID1\"\n"
    "C;Y1;X20;K\"Cool2\"\nC;Y1;X21;K\"Cost2\"\n"
    /* A00G: AIda aite=0 */
    "C;Y2;X1;K\"A00G\"\nC;Y2;X2;K\"AIda\"\nC;Y2;X3;K0\nC;Y2;X4;K0\nC;Y2;X5;K1\n"
    "C;Y2;X6;K10\nC;Y2;X7;K25\nC;Y2;X9;K600\nC;Y2;X10;K30\nC;Y2;X11;K30\n"
    "C;Y2;X12;K\"ground,air,friend,self,invu,vuln\"\nC;Y2;X13;K\"BIda\"\nC;Y2;X14;K2\n"
    /* A001: AIda aite=1 */
    "C;Y3;X1;K\"A001\"\nC;Y3;X2;K\"AIda\"\nC;Y3;X3;K0\nC;Y3;X4;K1\nC;Y3;X5;K1\n"
    "C;Y3;X6;K10\nC;Y3;X7;K25\nC;Y3;X9;K600\nC;Y3;X10;K30\nC;Y3;X11;K30\n"
    "C;Y3;X12;K\"ground,air,friend,self,invu,vuln\"\nC;Y3;X13;K\"BIda\"\nC;Y3;X14;K2\n"
    /* A002: dummy AIda aite=0 (DataA=0, Area=0, no buff) */
    "C;Y4;X1;K\"A002\"\nC;Y4;X2;K\"AIda\"\nC;Y4;X3;K0\nC;Y4;X4;K0\nC;Y4;X5;K1\n"
    "C;Y4;X6;K5\nC;Y4;X7;K15\nC;Y4;X9;K0\nC;Y4;X10;K0\nC;Y4;X14;K0\n"
    /* A003: AIhe aite=0 */
    "C;Y5;X1;K\"A003\"\nC;Y5;X2;K\"AIhe\"\nC;Y5;X3;K0\nC;Y5;X4;K0\nC;Y5;X5;K1\n"
    "C;Y5;X6;K6\nC;Y5;X7;K10\nC;Y5;X14;K150\n"
    /* A004: AIha aite=0 */
    "C;Y6;X1;K\"A004\"\nC;Y6;X2;K\"AIha\"\nC;Y6;X3;K0\nC;Y6;X4;K0\nC;Y6;X5;K1\n"
    "C;Y6;X6;K8\nC;Y6;X7;K15\nC;Y6;X9;K600\nC;Y6;X12;K\"ground,air,friend,self,organic,vuln,invu\"\nC;Y6;X14;K120\n"
    /* A005: AIma aite=0 */
    "C;Y7;X1;K\"A005\"\nC;Y7;X2;K\"AIma\"\nC;Y7;X3;K0\nC;Y7;X4;K0\nC;Y7;X5;K1\n"
    "C;Y7;X6;K6\nC;Y7;X7;K10\nC;Y7;X14;K100\n"
    /* A006: AImr aite=0 */
    "C;Y8;X1;K\"A006\"\nC;Y8;X2;K\"AImr\"\nC;Y8;X3;K0\nC;Y8;X4;K0\nC;Y8;X5;K1\n"
    "C;Y8;X6;K6\nC;Y8;X7;K10\nC;Y8;X9;K600\nC;Y8;X12;K\"ground,air,friend,self,organic,vuln,invu\"\nC;Y8;X14;K80\n"
    /* A007: AIre aite=0 */
    "C;Y9;X1;K\"A007\"\nC;Y9;X2;K\"AIre\"\nC;Y9;X3;K0\nC;Y9;X4;K0\nC;Y9;X5;K1\n"
    "C;Y9;X6;K6\nC;Y9;X7;K10\nC;Y9;X14;K100\nC;Y9;X15;K50\n"
    /* A008: AIra aite=0 */
    "C;Y10;X1;K\"A008\"\nC;Y10;X2;K\"AIra\"\nC;Y10;X3;K0\nC;Y10;X4;K0\nC;Y10;X5;K1\n"
    "C;Y10;X6;K6\nC;Y10;X7;K10\nC;Y10;X9;K600\nC;Y10;X12;K\"ground,air,friend,self,organic,vuln,invu\"\nC;Y10;X14;K100\nC;Y10;X15;K60\n"
    /* A009: AIsp aite=0 */
    "C;Y11;X1;K\"A009\"\nC;Y11;X2;K\"AIsp\"\nC;Y11;X3;K0\nC;Y11;X4;K0\nC;Y11;X5;K1\n"
    "C;Y11;X6;K6\nC;Y11;X7;K10\nC;Y11;X10;K15\nC;Y11;X11;K15\nC;Y11;X12;K\"air,ground,friend,self,vuln,invu\"\nC;Y11;X13;K\"BIsp\"\nC;Y11;X14;K0.6\n"
    /* A00A: AIsa aite=0 */
    "C;Y12;X1;K\"A00A\"\nC;Y12;X2;K\"AIsa\"\nC;Y12;X3;K0\nC;Y12;X4;K0\nC;Y12;X5;K1\n"
    "C;Y12;X6;K6\nC;Y12;X7;K10\nC;Y12;X9;K600\nC;Y12;X10;K15\nC;Y12;X11;K15\nC;Y12;X12;K\"air,ground,friend,self,vuln,invu\"\nC;Y12;X13;K\"BIsp\"\nC;Y12;X14;K2\n"
    /* A00B: AIvi aite=0 */
    "C;Y13;X1;K\"A00B\"\nC;Y13;X2;K\"AIvi\"\nC;Y13;X3;K0\nC;Y13;X4;K0\nC;Y13;X5;K1\n"
    "C;Y13;X6;K6\nC;Y13;X7;K10\nC;Y13;X10;K15\nC;Y13;X11;K15\nC;Y13;X13;K\"BIiv\"\n"
    /* A00C: AIvu aite=0 */
    "C;Y14;X1;K\"A00C\"\nC;Y14;X2;K\"AIvu\"\nC;Y14;X3;K0\nC;Y14;X4;K0\nC;Y14;X5;K1\n"
    "C;Y14;X6;K6\nC;Y14;X7;K10\nC;Y14;X10;K15\nC;Y14;X11;K15\nC;Y14;X13;K\"Bvul\"\n"
    /* A00D: AIrg scroll (DataD=1, Area=600) aite=0 */
    "C;Y15;X1;K\"A00D\"\nC;Y15;X2;K\"AIrg\"\nC;Y15;X3;K0\nC;Y15;X4;K0\nC;Y15;X5;K1\n"
    "C;Y15;X6;K6\nC;Y15;X7;K10\nC;Y15;X9;K600\nC;Y15;X10;K10\nC;Y15;X11;K10\nC;Y15;X12;K\"air,ground,friend,self,organic,vuln,invu\"\nC;Y15;X13;K\"BIrg,BIrl,BIrm\"\nC;Y15;X14;K100\nC;Y15;X15;K0\nC;Y15;X17;K1\n"
    /* A00E: AIrg clarity (DataD=1, Area=0) aite=0 */
    "C;Y16;X1;K\"A00E\"\nC;Y16;X2;K\"AIrg\"\nC;Y16;X3;K0\nC;Y16;X4;K0\nC;Y16;X5;K1\n"
    "C;Y16;X6;K6\nC;Y16;X7;K10\nC;Y16;X9;K0\nC;Y16;X10;K10\nC;Y16;X11;K10\nC;Y16;X13;K\"BIrg,BIrl,BIrm\"\nC;Y16;X14;K0\nC;Y16;X15;K100\nC;Y16;X17;K1\n"
    /* A00F: AIrg salve (DataD=0, Rng=500 -> unit target!) aite=0 */
    "C;Y17;X1;K\"A00F\"\nC;Y17;X2;K\"AIrg\"\nC;Y17;X3;K0\nC;Y17;X4;K0\nC;Y17;X5;K1\n"
    "C;Y17;X6;K6\nC;Y17;X7;K10\nC;Y17;X8;K500\nC;Y17;X10;K10\nC;Y17;X11;K10\nC;Y17;X12;K\"air,ground,friend,self,organic,vuln,invu\"\nC;Y17;X13;K\"BIrg,BIrl,BIrm\"\nC;Y17;X14;K200\nC;Y17;X15;K0\nC;Y17;X17;K0\n"
    /* A00H: AIfs figurine aite=0 */
    "C;Y18;X1;K\"A00H\"\nC;Y18;X2;K\"AIfs\"\nC;Y18;X3;K0\nC;Y18;X4;K0\nC;Y18;X5;K1\n"
    "C;Y18;X6;K6\nC;Y18;X7;K10\nC;Y18;X10;K30\nC;Y18;X14;K1\nC;Y18;X16;K\"hfoo\"\n"
    /* A00I: AIct change TOD aite=0 */
    "C;Y19;X1;K\"A00I\"\nC;Y19;X2;K\"AIct\"\nC;Y19;X3;K0\nC;Y19;X4;K0\nC;Y19;X5;K1\n"
    "C;Y19;X6;K6\nC;Y19;X7;K10\nC;Y19;X10;K30\nC;Y19;X14;K0\nC;Y19;X15;K0\n"
    /* A00J: AIdi point-targeted area dispel aite=0 */
    "C;Y20;X1;K\"A00J\"\nC;Y20;X2;K\"AIdi\"\nC;Y20;X3;K0\nC;Y20;X4;K0\nC;Y20;X5;K1\n"
    "C;Y20;X6;K6\nC;Y20;X7;K10\nC;Y20;X8;K500\nC;Y20;X9;K250\nC;Y20;X12;K\"air,ground,ward,invu,vuln,tree\"\nC;Y20;X14;K0\nC;Y20;X15;K200\n"
    /* A00K: AIrs resurrection aite=0 */
    "C;Y21;X1;K\"A00K\"\nC;Y21;X2;K\"AIrs\"\nC;Y21;X3;K0\nC;Y21;X4;K0\nC;Y21;X5;K1\n"
    "C;Y21;X6;K6\nC;Y21;X7;K10\nC;Y21;X9;K900\nC;Y21;X14;K2\nC;Y21;X15;K0\n"
    /* A00L: AIrv reveal entire map aite=0 */
    "C;Y22;X1;K\"A00L\"\nC;Y22;X2;K\"AIrv\"\nC;Y22;X3;K0\nC;Y22;X4;K0\nC;Y22;X5;K1\n"
    "C;Y22;X6;K6\nC;Y22;X7;K10\nC;Y22;X10;K5\n"
    /* A00M: Aret retraining aite=0 */
    "C;Y23;X1;K\"A00M\"\nC;Y23;X2;K\"Aret\"\nC;Y23;X3;K0\nC;Y23;X4;K0\nC;Y23;X5;K1\n"
    "C;Y23;X6;K6\nC;Y23;X7;K10\n"
    /* A00N: Amec mechanical critter aite=0 */
    "C;Y24;X1;K\"A00N\"\nC;Y24;X2;K\"Amec\"\nC;Y24;X3;K0\nC;Y24;X4;K0\nC;Y24;X5;K1\n"
    "C;Y24;X6;K6\nC;Y24;X7;K10\nC;Y24;X14;K1\n"
    /* A00O: AItb dust of appearance aite=0 */
    "C;Y25;X1;K\"A00O\"\nC;Y25;X2;K\"AItb\"\nC;Y25;X3;K0\nC;Y25;X4;K0\nC;Y25;X5;K1\n"
    "C;Y25;X6;K6\nC;Y25;X7;K10\nC;Y25;X9;K1000\nC;Y25;X10;K15\nC;Y25;X12;K\"air,ground,ward,enemy,neutral,vuln,invu\"\n"
    /* A00P: ANse spell shield aoe aite=0 */
    "C;Y26;X1;K\"A00P\"\nC;Y26;X2;K\"ANse\"\nC;Y26;X3;K0\nC;Y26;X4;K0\nC;Y26;X5;K1\n"
    "C;Y26;X6;K6\nC;Y26;X7;K10\nC;Y26;X9;K900\nC;Y26;X12;K\"air,ground,friend,invu,vuln,self\"\nC;Y26;X13;K\"BNss\"\n"
    /* A00Q: AIpv vampirism aite=0 */
    "C;Y27;X1;K\"A00Q\"\nC;Y27;X2;K\"AIpv\"\nC;Y27;X3;K0\nC;Y27;X4;K0\nC;Y27;X5;K1\n"
    "C;Y27;X6;K6\nC;Y27;X7;K10\nC;Y27;X10;K15\nC;Y27;X11;K15\nC;Y27;X13;K\"BIpv\"\nC;Y27;X14;K12\nC;Y27;X15;K0.5\n"
    /* Negative controls: powerup AIgo, tome AIsm, passive AIde — all aite=0 */
    "C;Y28;X1;K\"A00R\"\nC;Y28;X2;K\"AIgo\"\nC;Y28;X3;K0\nC;Y28;X4;K0\nC;Y28;X5;K1\nC;Y28;X14;K100\n"
    "C;Y29;X1;K\"A00S\"\nC;Y29;X2;K\"AIsm\"\nC;Y29;X3;K0\nC;Y29;X4;K0\nC;Y29;X5;K1\nC;Y29;X16;K2\n"
    "C;Y30;X1;K\"A00T\"\nC;Y30;X2;K\"AIde\"\nC;Y30;X3;K0\nC;Y30;X4;K0\nC;Y30;X5;K1\nC;Y30;X14;K3\n"
    /* A00U: Spell Book containing A00G (AIda0), A004 (AIha0), A00J (AIdi0), A00R (AIgo0) */
    "C;Y31;X1;K\"A00U\"\nC;Y31;X2;K\"Aspb\"\nC;Y31;X3;K0\nC;Y31;X4;K0\nC;Y31;X5;K1\n"
    "C;Y31;X14;K\"A00G,A004,A00J,A00R\"\nC;Y31;X15;K0\nC;Y31;X16;K4\nC;Y31;X17;K4\nC;Y31;X18;K\"spellbook\"\n"
    /* Stock AInv, AHhb, APwt, Aspp */
    "C;Y32;X1;K\"AInv\"\nC;Y32;X2;K\"AInv\"\nC;Y32;X3;K0\nC;Y32;X4;K0\nC;Y32;X5;K1\nC;Y32;X14;K6\nC;Y32;X16;K1\nC;Y32;X17;K1\nC;Y32;X18;K1\n"
    "C;Y33;X1;K\"AHhb\"\nC;Y33;X2;K\"AHhb\"\nC;Y33;X3;K1\nC;Y33;X4;K0\nC;Y33;X5;K3\nC;Y33;X6;K5\nC;Y33;X7;K65\nC;Y33;X8;K800\nC;Y33;X14;K200\n"
    "C;Y34;X1;K\"APwt\"\nC;Y34;X2;K\"Aeye\"\nC;Y34;X3;K0\nC;Y34;X4;K0\nC;Y34;X5;K1\nC;Y34;X6;K6\nC;Y34;X7;K10\nC;Y34;X8;K500\nC;Y34;X19;K\"oeye\"\n"
    "C;Y35;X1;K\"Aspp\"\nC;Y35;X2;K\"Aspl\"\nC;Y35;X3;K0\nC;Y35;X4;K0\nC;Y35;X5;K1\nC;Y35;X6;K6\nC;Y35;X7;K10\nC;Y35;X8;K700\nC;Y35;X9;K900\nC;Y35;X10;K30\nC;Y35;X12;K\"air,ground,friend,self,organic\"\nC;Y35;X13;K\"Bspl\"\nC;Y35;X14;K0.5\nC;Y35;X15;K4\n"
    "E\n";

static char const iac_cfg[] =
    "[CmdCancel]\nArt=Cancel.blp\nButtonpos=3,2\nTip=Cancel (ESC)\nHotkey=27\n"
    "[A00G]\nArt=ReplaceableTextures\\CommandButtons\\BTNScroll.blp\nButtonpos=0,2\nTip=Mass Cancellation [Q]\nUbertip=Cancels towers.\nHotkey=Q\n"
    "[A001]\nArt=ReplaceableTextures\\CommandButtons\\BTNScroll.blp\nButtonpos=1,2\nTip=Scroll Protection [W]\nHotkey=W\n"
    "[A002]\nArt=ReplaceableTextures\\CommandButtons\\BTNScroll.blp\nButtonpos=2,2\nTip=Dummy Scroll [E]\nHotkey=E\n"
    "[A003]\nArt=BTNPotionGreenSmall.blp\nButtonpos=0,1\nTip=Heal [A]\nHotkey=A\n"
    "[A004]\nArt=BTNScrollOfTownPortal.blp\nButtonpos=1,1\nTip=Area Heal [S]\nHotkey=S\n"
    "[A005]\nArt=BTNPotionBlueSmall.blp\nButtonpos=2,1\nTip=Mana [D]\nHotkey=D\n"
    "[A006]\nArt=BTNScrollOfProtection.blp\nButtonpos=3,1\nTip=Area Mana [F]\nHotkey=F\n"
    "[A007]\nArt=BTNPotionRed.blp\nButtonpos=0,0\nTip=Restore [Z]\nHotkey=Z\n"
    "[A008]\nArt=BTNScrollOfHealing.blp\nButtonpos=1,0\nTip=Area Restore [X]\nHotkey=X\n"
    "[A009]\nArt=BTNPotionRed.blp\nButtonpos=2,0\nTip=Speed [C]\nHotkey=C\n"
    "[A00A]\nArt=BTNScrollOfHaste.blp\nButtonpos=3,0\nTip=Area Speed [V]\nHotkey=V\n"
    "[A00B]\nArt=BTNLesserInvisibility.blp\nButtonpos=0,2\nTip=Invis [Q]\nHotkey=Q\n"
    "[A00C]\nArt=BTNGreaterInvulneralbility.blp\nButtonpos=1,2\nTip=Invul [W]\nHotkey=W\n"
    "[A00D]\nArt=BTNScrollOfRegenerationGreen.blp\nButtonpos=2,2\nTip=Regen Scroll [E]\nHotkey=E\n"
    "[A00E]\nArt=BTNPotionOfClarity.blp\nButtonpos=3,2\nTip=Clarity [R]\nHotkey=R\n"
    "[A00F]\nArt=BTNHealingSalve.blp\nButtonpos=0,1\nTip=Salve [A]\nHotkey=A\n"
    "[A00H]\nArt=BTNRedDragon.blp\nButtonpos=1,1\nTip=Figurine [S]\nHotkey=S\n"
    "[A00I]\nArt=BTNMoonStone.blp\nButtonpos=2,1\nTip=Moonstone [D]\nHotkey=D\n"
    "[A00J]\nArt=BTNWandSkull.blp\nButtonpos=3,1\nTip=Area Dispel [F]\nHotkey=F\n"
    "[A00K]\nArt=BTNResurrection.blp\nButtonpos=0,0\nTip=Resurrection [Z]\nHotkey=Z\nOrder=resurrection\n"
    "[A00L]\nArt=BTNPotionOfOmniscience.blp\nButtonpos=1,0\nTip=Omniscience [X]\nHotkey=X\n"
    "[A00M]\nArt=BTNTomeOfRetraining.blp\nButtonpos=2,0\nTip=Retrain [C]\nHotkey=C\n"
    "[A00N]\nArt=BTNMechanicalCritter.blp\nButtonpos=3,0\nTip=Critter [V]\nHotkey=V\nOrder=mechanicalcritter\n"
    "[A00O]\nArt=BTNDustOfAppearance.blp\nButtonpos=0,2\nTip=Dust [Q]\nHotkey=Q\n"
    "[A00P]\nArt=BTNSpellShieldAmulet.blp\nButtonpos=1,2\nTip=Shield AoE [W]\nHotkey=W\nOrder=spellshieldaoe\n"
    "[A00Q]\nArt=BTNPotionOfVampirism.blp\nButtonpos=2,2\nTip=Vamp [E]\nHotkey=E\n"
    "[A00R]\nArt=BTNChestOfGold.blp\nButtonpos=3,2\nTip=Gold [R]\nHotkey=R\n"
    "[A00S]\nArt=BTNTome.blp\nButtonpos=0,1\nTip=Str [A]\nHotkey=A\n"
    "[A00T]\nArt=BTNSteelArmor.blp\nButtonpos=1,1\nTip=Armor [S]\nHotkey=S\n"
    "[A00U]\nArt=BTNSpellBookBLS.blp\nButtonpos=0,2\nTip=ItemBook [B]\nHotkey=B\n"
    "[APwt]\nArt=BTNSentryWard.blp\nButtonpos=0,2\nTip=Watcher [Q]\nHotkey=Q\nOrder=evileye\n"
    "[Aspp]\nArt=BTNSpiritLink.blp\nButtonpos=1,2\nTip=Spirit Link [W]\nHotkey=W\nOrder=spiritlink\n";

static UnitBalance_t const iac_bldg_bal = {
    .id = MAKEFOURCC('h','h','o','u'), .speed = 0, .maxHealth = 500, .maxMana = 500, .armor = 5.0f, .type = "structure"
};
static UnitBalance_t const iac_foot_bal = {
    .id = MAKEFOURCC('h','f','o','o'), .speed = 270, .maxHealth = 420, .maxMana = 300, .armor = 2.0f
};
static UnitBalance_t const iac_hero_bal = {
    .id = MAKEFOURCC('H','p','a','l'), .speed = 290, .maxHealth = 650, .maxMana = 300,
    .baseHealth = 100, .baseMana = 0, .baseArmor = 2.0f,
    .strength = 22, .agility = 13, .intelligence = 17, .primaryAttribute = "STR"
};
static UnitData_t const iac_bldg_data = {
    .id = MAKEFOURCC('h','h','o','u'), .race = "human", .valid = true
};
static UnitData_t const iac_foot_data = {
    .id = MAKEFOURCC('h','f','o','o'), .race = "human", .valid = true, .targetType = "ground"
};
static UnitData_t const iac_hero_data = {
    .id = MAKEFOURCC('H','p','a','l'), .race = "human", .valid = true, .targetType = "ground"
};
static UnitAbilities_t const iac_empty_abils = { .id = MAKEFOURCC('h','h','o','u'), .abilList = NULL };
static UnitAbilities_t const iac_hero_abils = { .id = MAKEFOURCC('H','p','a','l'), .abilList = "AInv", .heroAbilList = "AHhb" };
static UnitWeapons_t const iac_no_weap = { .id = MAKEFOURCC('h','h','o','u') };

typedef struct {
    char cmd[32];
    int slot;
    bool indicator;
} iacCapBtn_t;

static struct {
    int stage;
    iacCapBtn_t btns[16];
    uint32_t count;
    void (*old_write)(pfWriteType_t, void const *);
    void (*old_unicast)(edict_t *);
    int (*old_img)(cstring_t);
    bool installed;
} iac_cap;

static int iac_img_index(cstring_t name) { return name && *name ? 1 : 0; }

static void iac_cap_write(pfWriteType_t type, void const *value) {
    if (type == PF_BYTE && iac_cap.stage == 0) { iac_cap.stage = *(int32_t const *)value == svc_layout ? 1 : 9; return; }
    if (type == PF_BYTE && iac_cap.stage == 1) {
        int32_t const layer = *(int32_t const *)value;
        iac_cap.stage = layer == LAYER_COMMANDBAR ? 2 : 9;
        if (layer == LAYER_COMMANDBAR) iac_cap.count = 0;
        return;
    }
    if (type == PF_UIFRAME && iac_cap.stage == 2 && value && iac_cap.count < 16) {
        uiFrame_t const *f = value;
        if (f->flags.type != FT_COMMANDBUTTON && f->flags.type != FT_TEXTURE) return;
        int const slot = UI_CommandSlot(f);
        if (slot <= 0) return;
        iacCapBtn_t *b = iac_cap.btns + iac_cap.count++;
        cstring_t cmd = f->onclick ? f->onclick : "";
        if (!strncmp(cmd, "button ", 7)) cmd += 7;
        memset(b, 0, sizeof(*b));
        strlcpy(b->cmd, cmd, sizeof(b->cmd));
        b->slot = slot - 1;
        b->indicator = f->flags.type == FT_TEXTURE;
    }
}

static void iac_cap_unicast(edict_t *ent) { (void)ent; iac_cap.stage = 0; }

static iacCapBtn_t const *iac_find_cap(cstring_t cmd) {
    FOR_LOOP(i, iac_cap.count) if (!strcmp(iac_cap.btns[i].cmd, cmd)) return iac_cap.btns + i;
    return NULL;
}

typedef struct {
    slkTestData_t *abil, *old_abil;
    edict_t *player;
} iacFixture_t;

static uint32_t iac_count_events(edict_t const *unit, EVENTTYPE type, int32_t value, uint32_t from) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *ev = G_QueuedEvent(i);
        if (ev->type == type && ev->edict == unit && (value < 0 || ev->value == value)) n++;
    }
    return n;
}

static gameCommandButton_t const *iac_find_btn(gameCommandButton_t const *btns, uint8_t count, cstring_t cmd) {
    FOR_LOOP(i, count) if (!strcmp(btns[i].command, cmd)) return btns + i;
    return NULL;
}

static void iac_click_button(edict_t *clent, cstring_t cmd) {
    cstring_t argv[] = { "button", cmd };
    G_ClientCommand(clent, 2, argv);
}

static iacFixture_t iac_begin(void) {
    iacFixture_t fx = { 0 };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    memset(&iac_cap, 0, sizeof(iac_cap));
    iac_cap.old_write = gi.Write;
    iac_cap.old_unicast = gi.unicast;
    iac_cap.old_img = game_test_media.ImageIndex;
    gi.Write = iac_cap_write;
    gi.unicast = iac_cap_unicast;
    game_test_media.ImageIndex = iac_img_index;
    iac_cap.installed = true;
    fx.abil = parse_slk_string(iac_slk);
    fx.old_abil = G_SetSLKRows("AbilityData", fx.abil);
    T_ASSERT(G_TestPushAbilityConfig(iac_cfg));
    G_ResetHeroPassiveCaches();
    fx.player = &g_edicts[0];
    fx.player->inuse = true;
    fx.player->client = &game.clients[0];
    fx.player->client->ps.number = 0;
    fx.player->client->connected = true;
    G_ClearPlayerAbilityAvailability(fx.player->client);
    return fx;
}

static void iac_end(iacFixture_t *fx) {
    G_ClearPlayerAbilityAvailability(fx->player->client);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fx->old_abil);
    free_slk_rows(fx->abil);
    if (iac_cap.installed) {
        gi.Write = iac_cap.old_write;
        gi.unicast = iac_cap.old_unicast;
        game_test_media.ImageIndex = iac_cap.old_img;
        iac_cap.installed = false;
    }
    G_ResetHeroPassiveCaches();
}

static edict_t *iac_spawn_bldg(uint32_t player, float x, float y, cstring_t abil) {
    edict_t *e = alloc_test_unit(MAKEFOURCC('h','h','o','u'), x, y);
    e->s.player = player;
    e->svflags |= SVF_MONSTER;
    e->targtype = TARG_GROUND;
    e->spawn_time = G_Time();
    e->data.UnitBalance = &iac_bldg_bal;
    e->data.UnitData = &iac_bldg_data;
    e->data.UnitAbilities = &iac_empty_abils;
    e->data.UnitWeapons = &iac_no_weap;
    e->health.value = e->health.max_value = 500.0f;
    e->mana.value = e->mana.max_value = 500.0f;
    e->collision = 64.0f;
    e->stand = unit_stand;
    if (abil && strlen(abil) == 4) G_ActorAddSkill(e, FS_SLKKey(abil));
    return e;
}

static edict_t *iac_spawn_foot(uint32_t player, float x, float y) {
    edict_t *e = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    e->s.player = player;
    e->svflags |= SVF_MONSTER;
    e->targtype = TARG_GROUND;
    e->spawn_time = G_Time();
    e->data.UnitBalance = &iac_foot_bal;
    e->data.UnitData = &iac_foot_data;
    e->data.UnitAbilities = &iac_empty_abils;
    e->data.UnitWeapons = &iac_no_weap;
    e->health.value = e->health.max_value = 420.0f;
    e->mana.value = e->mana.max_value = 300.0f;
    e->collision = 32.0f;
    return e;
}

static edict_t *iac_spawn_hero(uint32_t player, float x, float y) {
    edict_t *e = alloc_test_unit(MAKEFOURCC('H','p','a','l'), x, y);
    e->s.player = player;
    e->svflags |= SVF_MONSTER;
    e->targtype = TARG_GROUND;
    e->spawn_time = G_Time();
    e->data.UnitBalance = &iac_hero_bal;
    e->data.UnitData = &iac_hero_data;
    e->data.UnitAbilities = &iac_hero_abils;
    e->data.UnitWeapons = &iac_no_weap;
    e->health.value = e->health.max_value = 650.0f;
    e->mana.value = e->mana.max_value = 300.0f;
    e->collision = 32.0f;
    G_HeroInitializeProgression(e);
    e->unit_state->hero.level = 1;
    e->unit_state->hero.skillpoints = 1;
    G_RecomputeHeroStats(e);
    return e;
}

TEST(wc3_item_ability_commands, aida_aite_zero_on_building_command_card_and_cast) {
    iacFixture_t fx = iac_begin();
    edict_t *clent = fx.player;
    edict_t *bldg = iac_spawn_bldg(0, 0.0f, 0.0f, "A00G");
    edict_t *ally = iac_spawn_foot(0, 120.0f, 0.0f);
    gameCommandButton_t btns[COMMAND_CARD_CELLS];
    uint8_t count;

    /* A00G (custom AIda with aite=0) must expose a command button on the building. */
    T_ASSERT(S_AbilityHasCommand(FindAbilityForCommand("A00G")));
    count = G_GetCommandButtons(bldg, btns, COMMAND_CARD_CELLS);
    gameCommandButton_t const *btn = iac_find_btn(btns, count, "A00G");
    T_NOT_NULL(btn);
    if (btn) {
        T_EQ(btn->x, 0u);
        T_EQ(btn->y, 2u);
        T_EQ(btn->hotkey, (uint32_t)'Q');
        T_EQ(btn->manacost, 25u);
        T_ASSERT(!btn->indicator);
        T_ASSERT(!btn->disabled);
        T_ASSERT(strstr(btn->art, "BTNScroll") != NULL);
    }

    /* Clicking the button casts A00G, emits order 852269 (unnamed), pays mana, starts CD,
     * applies BIda to nearby ally, and fires all five spell lifecycle events. */
    G_SelectEntity(clent->client, bldg);
    uint32_t const from = level.events.write;
    iac_click_button(clent, "A00G");
    T_FEQ(bldg->mana.value, 475.0f, 0.1f);
    T_ASSERT(!S_SpellCooldownReady(bldg, IAC_AIDA0));
    T_ASSERT(unit_findstatus(ally, MAKEFOURCC('B','I','d','a')) != NULL);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_ISSUED_ORDER, 852269, from), 1u);
    T_ASSERT(G_OrderId2String(852269) == NULL);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_SPELL_CHANNEL, (int32_t)IAC_AIDA0, from), 1u);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_SPELL_CAST, (int32_t)IAC_AIDA0, from), 1u);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)IAC_AIDA0, from), 1u);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_SPELL_FINISH, (int32_t)IAC_AIDA0, from), 1u);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_SPELL_ENDCAST, (int32_t)IAC_AIDA0, from), 1u);

    /* Dummy AIda (DataA=0, Area=0, no buff, no nearby targets — Burbenog TD Mass Cancellation pattern)
     * must still cast via JASS IssueImmediateOrderById(852269) and fire all spell events. */
    edict_t *dummy_bldg = iac_spawn_bldg(0, 1500.0f, 1500.0f, "A002");
    uint32_t const from2 = level.events.write;
    T_ASSERT(G_IssueImmediateOrderById(dummy_bldg, 852269));
    T_FEQ(dummy_bldg->mana.value, 485.0f, 0.1f);
    T_ASSERT(!S_SpellCooldownReady(dummy_bldg, IAC_AIDAD));
    T_EQ(iac_count_events(dummy_bldg, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)IAC_AIDAD, from2), 1u);
    iac_end(&fx);
}

TEST(wc3_item_ability_commands, aite_one_visible_while_powerups_and_passives_stay_hidden) {
    iacFixture_t fx = iac_begin();
    edict_t *bldg = iac_spawn_bldg(0, 0.0f, 0.0f, "A001");
    gameCommandButton_t btns[COMMAND_CARD_CELLS];
    uint8_t count;

    G_ActorAddSkill(bldg, IAC_AIGO0);
    G_ActorAddSkill(bldg, IAC_AISM0);
    G_ActorAddSkill(bldg, IAC_AIDE0);
    count = G_GetCommandButtons(bldg, btns, COMMAND_CARD_CELLS);

    /* Retail 1.29.2: active item abilities stay visible regardless of aite=1; pure powerups
     * (AIgo, AIsm, etc.) and passive stat bonuses (AIde) stay hidden even when aite=0. */
    T_NOT_NULL(iac_find_btn(btns, count, "A001"));
    T_ASSERT(iac_find_btn(btns, count, "A00R") == NULL);
    T_ASSERT(iac_find_btn(btns, count, "A00S") == NULL);
    T_ASSERT(iac_find_btn(btns, count, "A00T") == NULL);
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIgo")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIlu")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIsm")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIam")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIim")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIxm")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIem")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIlm")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AImi")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIaa")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIgf")));
    T_ASSERT(!S_AbilityHasCommand(FindAbilityForCommand("AIrb")));
    iac_end(&fx);
}

TEST(wc3_item_ability_commands, sibling_no_target_item_abilities_cast_via_button_and_order_id) {
    iacFixture_t fx = iac_begin();
    edict_t *bldg = iac_spawn_bldg(0, 0.0f, 0.0f, "A003");
    edict_t *ally = iac_spawn_foot(0, 100.0f, 0.0f);
    edict_t *enemy = iac_spawn_foot(1, 150.0f, 0.0f);

    /* AIhe (852272) heals caster */
    bldg->health.value = 200.0f;
    uint32_t from = level.events.write;
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852272));
    T_FEQ(bldg->health.value, 350.0f, 0.1f);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)IAC_AIHE0, from), 1u);

    /* AIha (852273) heals friendly unit in area */
    G_ActorAddSkill(bldg, IAC_AIHA0);
    ally->health.value = 100.0f;
    from = level.events.write;
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852273));
    T_FEQ(ally->health.value, 220.0f, 0.1f);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)IAC_AIHA0, from), 1u);

    /* AIma (852276) restores caster mana; AImr (852277) restores ally mana */
    G_ActorAddSkill(bldg, IAC_AIMA0);
    G_ActorAddSkill(bldg, IAC_AIMR0);
    bldg->mana.value = 200.0f;
    ally->mana.value = 50.0f;
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852276));
    T_FEQ(bldg->mana.value, 290.0f, 0.1f); /* -10 cost + 100 restored */
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852277));
    T_FEQ(ally->mana.value, 130.0f, 0.1f);

    /* AIre (852281) & AIra (852282) */
    G_ActorAddSkill(bldg, IAC_AIRE0);
    G_ActorAddSkill(bldg, IAC_AIRA0);
    bldg->health.value = 200.0f;
    ally->health.value = 100.0f;
    ally->mana.value = 50.0f;
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852281));
    T_FEQ(bldg->health.value, 300.0f, 0.1f);
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852282));
    T_FEQ(ally->health.value, 200.0f, 0.1f);
    T_FEQ(ally->mana.value, 110.0f, 0.1f);

    /* AIsp & AIsa (852285), AIvi (852287), AIvu (852288) */
    edict_t *u_spd = iac_spawn_foot(0, 50.0f, 50.0f);
    G_ActorAddSkill(u_spd, IAC_AISP0);
    T_ASSERT(G_IssueImmediateOrderById(u_spd, 852285));
    T_ASSERT(unit_findstatus(u_spd, MAKEFOURCC('B','I','s','p')) != NULL);

    G_ActorAddSkill(bldg, IAC_AISA0);
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852285));
    T_ASSERT(unit_findstatus(ally, MAKEFOURCC('B','I','s','p')) != NULL);

    G_ActorAddSkill(bldg, IAC_AIVI0);
    G_ActorAddSkill(bldg, IAC_AIVU0);
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852287));
    T_ASSERT(unit_findstatus(bldg, MAKEFOURCC('B','I','i','v')) != NULL);
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852288));
    T_ASSERT(unit_findstatus(bldg, MAKEFOURCC('B','v','u','l')) != NULL);

    /* Custom AIrg (Scroll of Regen A00D & Clarity A00E, order 852609) */
    edict_t *b_reg = iac_spawn_bldg(0, 0.0f, 100.0f, "A00D");
    T_ASSERT(S_AbilityHasCommand(FindAbilityForCommand("A00D")));
    T_ASSERT(G_IssueImmediateOrderById(b_reg, 852609));
    T_ASSERT(unit_findstatus(ally, MAKEFOURCC('B','I','r','l')) != NULL ||
             unit_findstatus(ally, MAKEFOURCC('B','I','r','g')) != NULL);

    edict_t *b_clr = iac_spawn_bldg(0, 0.0f, 200.0f, "A00E");
    b_clr->mana.value = 100.0f;
    T_ASSERT(G_IssueImmediateOrderById(b_clr, 852609));
    T_ASSERT(unit_findstatus(b_clr, MAKEFOURCC('B','I','r','g')) != NULL ||
             unit_findstatus(b_clr, MAKEFOURCC('B','I','r','m')) != NULL);

    /* AIct (852621), AIrv (852612), AItb (852625), ANse (spellshieldaoe), AIpv (852623) */
    G_ActorAddSkill(bldg, IAC_AICT0);
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852621));
    T_ASSERT(level.timeofday.false_time.active);

    G_ActorAddSkill(bldg, IAC_AITB0);
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852625));
    T_ASSERT(unit_findstatus(enemy, MAKEFOURCC('B','d','e','t')) != NULL);

    /* ANse asks for a point: 1.29.2 takes the order without one and shields nobody (item-ability-units.j, #2995).
     * This case expected the shields around the caster at once. */
    uint32_t const shield = G_OrderId("spellshieldaoe");
    G_ActorAddSkill(bldg, IAC_ANSE0);
    T_ASSERT(G_IssueImmediateOrderById(bldg, shield));
    T_ASSERT(unit_findstatus(ally, MAKEFOURCC('B','N','s','s')) == NULL);
    T_ASSERT(G_IssuePointOrderById(bldg, shield, &ally->s.origin2));
    T_ASSERT(unit_findstatus(ally, MAKEFOURCC('B','N','s','s')) != NULL);

    G_ActorAddSkill(bldg, IAC_AIPV0);
    T_ASSERT(G_IssueImmediateOrderById(bldg, 852623));
    T_ASSERT(unit_findstatus(bldg, MAKEFOURCC('B','I','p','v')) != NULL);

    /* Aret (852471) refuses non-hero, succeeds on hero with learned skill */
    G_ActorAddSkill(bldg, IAC_ARET0);
    T_ASSERT(!G_IssueImmediateOrderById(bldg, 852471));
    edict_t *hero = iac_spawn_hero(0, 0.0f, -100.0f);
    hero->mana.value = 100.0f;
    G_ActorAddSkill(hero, IAC_ARET0);
    hero->unit_state->ranks[0].code = MAKEFOURCC('A','H','h','b');
    hero->unit_state->ranks[0].level = 1;
    hero->unit_state->hero.skillpoints = 0;
    T_ASSERT(G_IssueImmediateOrderById(hero, 852471));
    T_EQ(hero->unit_state->hero.skillpoints, 1u);

    /* AIrs (resurrection) refuses with no corpses */
    G_ActorAddSkill(bldg, IAC_AIRS0);
    T_ASSERT(!G_IssueImmediateOrderById(bldg, G_OrderId("resurrection")));
    iac_end(&fx);
}

TEST(wc3_item_ability_commands, point_and_unit_target_item_abilities_and_spellbook) {
    iacFixture_t fx = iac_begin();
    edict_t *clent = fx.player;
    edict_t *bldg = iac_spawn_bldg(0, 0.0f, 0.0f, "A00J");
    edict_t *far_ally = iac_spawn_foot(0, 400.0f, 0.0f);
    edict_t *near_ally = iac_spawn_foot(0, 0.0f, 0.0f);

    /* AIdi (A00J, aite=0) is POINT-targeted on a unit/building (retail 1.29.2: PORD 852271). */
    T_EQ(S_SpellTargetTypeForCode(S_SpellAbilityForCode(IAC_AIDI0), IAC_AIDI0), SPELL_TARGET_POINT);
    S_SpellApplyTimedStatus(far_ally, "BIsp", 1, 20.0f);
    S_SpellApplyTimedStatus(near_ally, "BIsp", 1, 20.0f);
    uint32_t const from = level.events.write;
    vec2_t const target_pt = { 400.0f, 0.0f };
    T_ASSERT(G_IssuePointOrderById(bldg, 852271, &target_pt));
    T_ASSERT(unit_findstatus(far_ally, MAKEFOURCC('B','I','s','p')) == NULL);
    T_ASSERT(unit_findstatus(near_ally, MAKEFOURCC('B','I','s','p')) != NULL);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, 852271, from), 1u);
    T_EQ(iac_count_events(bldg, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)IAC_AIDI0, from), 1u);

    /* Custom AIrg Healing Salve (A00F, DataD=0, Rng=500) stays UNIT-targeted. */
    T_EQ(S_SpellTargetTypeForCode(S_SpellAbilityForCode(IAC_AIRL0), IAC_AIRL0), SPELL_TARGET_UNIT);

    /* APwt (code=Aeye) is POINT-targeted and Aspp (code=Aspl) is UNIT-targeted when on a unit. */
    T_ASSERT(S_AbilityHasCommand(FindAbilityForCommand("APwt")));
    T_EQ(S_SpellTargetTypeForCode(S_SpellAbilityForCode(MAKEFOURCC('A','P','w','t')), MAKEFOURCC('A','P','w','t')),
         SPELL_TARGET_POINT);
    T_ASSERT(S_AbilityHasCommand(FindAbilityForCommand("Aspp")));
    T_EQ(S_SpellTargetTypeForCode(S_SpellAbilityForCode(MAKEFOURCC('A','s','p','p')), MAKEFOURCC('A','s','p','p')),
         SPELL_TARGET_UNIT);

    /* Inside Spell Book (A00U): A00G (AIda), A004 (AIha), A00J (AIdi) are active clickable spells,
     * while A00R (AIgo) is excluded/non-command. */
    edict_t *caster = iac_spawn_foot(0, 0.0f, -150.0f);
    G_ActorAddSkill(caster, IAC_BOOK0);
    G_SelectEntity(clent->client, caster);
    iac_click_button(clent, "A00U");
    T_ASSERT(S_SpellBookIsOpen(clent->client));
    /* Retail 1.29.2: A00G/A004/A00J are active clickable spells in slots 0..2; A00R (AIgo) leaves slot 3 blank. */
    { iacCapBtn_t const *b0 = iac_find_cap("A00G"), *b1 = iac_find_cap("A004"), *b2 = iac_find_cap("A00J");
      T_NOT_NULL(b0); if (b0) { T_EQ(b0->slot, 0); T_ASSERT(!b0->indicator); }
      T_NOT_NULL(b1); if (b1) { T_EQ(b1->slot, 1); T_ASSERT(!b1->indicator); }
      T_NOT_NULL(b2); if (b2) { T_EQ(b2->slot, 2); T_ASSERT(!b2->indicator); }
      T_ASSERT(iac_find_cap("A00R") == NULL);
      T_EQ(iac_cap.count, 4u); /* A00G, A004, A00J + CmdCancel */
    }
    uint32_t const sb_from = level.events.write;
    iac_click_button(clent, "A00G");
    T_FEQ(caster->mana.value, 275.0f, 0.1f);
    T_EQ(iac_count_events(caster, EVENT_PLAYER_UNIT_SPELL_EFFECT, (int32_t)IAC_AIDA0, sb_from), 1u);
    /* Clicking A00J (AIdi) inside Spell Book enters point target mode. */
    iac_click_button(clent, "A00J");
    T_ASSERT(S_SpellPointTargetMode(clent));

    /* Inventory item use regression guard: carried AIda and AIdi still use A_ITEM_USE directly. */
    edict_t *hero = iac_spawn_hero(0, 0.0f, 0.0f);
    G_SelectEntity(clent->client, hero);
    abilityitem_t const aida_item = S_AbilityItem(IAC_AIDA0);
    abilityCall_t const item_call = MAKE(abilityCall_t, .item = &aida_item, .entity = clent);
    T_ASSERT(aida_item.ability && (aida_item.ability->flags & AB_ITEM));
    T_ASSERT(S_AbilityMessage(clent, A_ITEM_USE, &item_call));
    T_ASSERT(unit_findstatus(near_ally, MAKEFOURCC('B','I','d','a')) != NULL);

    S_SpellApplyTimedStatus(near_ally, "BIsp", 1, 20.0f);
    abilityitem_t const aidi_item = S_AbilityItem(IAC_AIDI0);
    abilityCall_t const dispel_call = MAKE(abilityCall_t, .item = &aidi_item, .entity = clent);
    T_ASSERT(aidi_item.ability && (aidi_item.ability->flags & AB_ITEM));
    T_ASSERT(S_AbilityMessage(clent, A_ITEM_USE, &dispel_call));
    T_ASSERT(unit_findstatus(near_ally, MAKEFOURCC('B','I','s','p')) == NULL);
    iac_end(&fx);
}
#endif
