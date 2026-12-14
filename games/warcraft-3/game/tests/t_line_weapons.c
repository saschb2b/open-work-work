#ifdef BZ_TESTS
/*
 * t_line_weapons.c — the line weapons (UnitWeapons weapTp `mline` and `aline`) and the research effect `rasd`.
 *
 * 1.29.2: the Gryphon Rider's attack 1 is `mline` (Magic, range 450, damage point 0.8, spillDist 0, spillRadius 50,
 * damageLoss 0.2, splashTargs `ground,structure,enemy,debris`); the Glaive Thrower's attacks are `aline` (Siege,
 * rings 25/50/150, spillDist 0, spillRadius 50, damageLoss 0.2, splash lists without a side). Storm Hammers (Rhhb)
 * and Impaling Bolt (Repb) are `rasd` 200, "Attack Spill Distance": the damage then spills that far past the target.
 * hgry, ebal, Rhhb and Repb below are those rows with fixed dice (damage 50 and 100); hgr2, ebl2 and Rsd1 are
 * non-stock, so nothing passes on a stock number, a stock effect slot or a hardcoded upgrade id.
 */
#include "test.h"
#include "../skills/s_skills.h"

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);
cstring_t Test_TempPath(cstring_t name);

#define ID_HGRY MAKEFOURCC('h','g','r','y')
#define ID_HGR2 MAKEFOURCC('h','g','r','2')
#define ID_EBAL MAKEFOURCC('e','b','a','l')
#define ID_EBL2 MAKEFOURCC('e','b','l','2')
#define ID_HFOO MAKEFOURCC('h','f','o','o')
#define ID_EDMM MAKEFOURCC('E','d','m','m')
#define ID_RHHB MAKEFOURCC('R','h','h','b')
#define ID_REPB MAKEFOURCC('R','e','p','b')
#define ID_RSD1 MAKEFOURCC('R','s','d','1')

/* Rsd1: two levels in the second effect slot, 120 and 180. */
static char const line_upgrades[] =
    "ID;PWXL;N;EBB;Y4;X9\n"
    "C;Y1;X1;K\"upgradeid\"\nC;Y1;X2;K\"maxlevel\"\nC;Y1;X3;K\"used\"\n"
    "C;Y1;X4;K\"effect1\"\nC;Y1;X5;K\"base1\"\nC;Y1;X6;K\"mod1\"\n"
    "C;Y1;X7;K\"effect2\"\nC;Y1;X8;K\"base2\"\nC;Y1;X9;K\"mod2\"\n"
    "C;Y2;X1;K\"Rhhb\"\nC;Y2;X2;K1\nC;Y2;X3;K1\nC;Y2;X4;K\"rasd\"\nC;Y2;X5;K200\nC;Y2;X6;K\"-\"\n"
    "C;Y2;X7;K\"_\"\nC;Y2;X8;K\"-\"\nC;Y2;X9;K\"-\"\n"
    "C;Y3;X1;K\"Repb\"\nC;Y3;X2;K1\nC;Y3;X3;K1\nC;Y3;X4;K\"rasd\"\nC;Y3;X5;K200\nC;Y3;X6;K\"-\"\n"
    "C;Y3;X7;K\"renw\"\nC;Y3;X8;K2\nC;Y3;X9;K\"-\"\n"
    "C;Y4;X1;K\"Rsd1\"\nC;Y4;X2;K2\nC;Y4;X3;K1\nC;Y4;X4;K\"_\"\n"
    "C;Y4;X7;K\"rasd\"\nC;Y4;X8;K120\nC;Y4;X9;K60\nE\n";

/* hgr2: a line missile with a wider band and half the damage per unit pierced. ebl2: an artillery line that spills
 * 100 by its own row, with no research, and whose list names `enemy`. Edmm has a unit profile in the fixture data
 * (missile art, speed 900); its line missile spills 150 by its own row. */
static char const line_weapons[] =
    "ID;PWXL;N;EBB;Y7;X40\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"acquire\"\nC;Y1;X4;K\"minRange\"\n"
    "C;Y1;X5;K\"targs1\"\nC;Y1;X6;K\"atkType1\"\nC;Y1;X7;K\"weapTp1\"\nC;Y1;X8;K\"rangeN1\"\nC;Y1;X9;K\"cool1\"\n"
    "C;Y1;X10;K\"dice1\"\nC;Y1;X11;K\"sides1\"\nC;Y1;X12;K\"dmgplus1\"\nC;Y1;X13;K\"dmgpt1\"\n"
    "C;Y1;X14;K\"Farea1\"\nC;Y1;X15;K\"Harea1\"\nC;Y1;X16;K\"Qarea1\"\nC;Y1;X17;K\"Hfact1\"\nC;Y1;X18;K\"Qfact1\"\n"
    "C;Y1;X19;K\"splashTargs1\"\nC;Y1;X20;K\"damageLoss1\"\nC;Y1;X21;K\"spillDist1\"\nC;Y1;X22;K\"spillRadius1\"\n"
    "C;Y1;X23;K\"targs2\"\nC;Y1;X24;K\"atkType2\"\nC;Y1;X25;K\"weapTp2\"\nC;Y1;X26;K\"rangeN2\"\nC;Y1;X27;K\"cool2\"\n"
    "C;Y1;X28;K\"dice2\"\nC;Y1;X29;K\"sides2\"\nC;Y1;X30;K\"dmgplus2\"\nC;Y1;X31;K\"dmgpt2\"\n"
    "C;Y1;X32;K\"Farea2\"\nC;Y1;X33;K\"Harea2\"\nC;Y1;X34;K\"Qarea2\"\nC;Y1;X35;K\"Hfact2\"\nC;Y1;X36;K\"Qfact2\"\n"
    "C;Y1;X37;K\"splashTargs2\"\nC;Y1;X38;K\"damageLoss2\"\nC;Y1;X39;K\"spillDist2\"\nC;Y1;X40;K\"spillRadius2\"\n"
    "C;Y2;X1;K\"hgry\"\nC;Y2;X2;K3\nC;Y2;X3;K500\nC;Y2;X4;K\"-\"\n"
    "C;Y2;X5;K\"ground,structure,debris,item,ward\"\nC;Y2;X6;K\"magic\"\nC;Y2;X7;K\"mline\"\nC;Y2;X8;K450\n"
    "C;Y2;X9;K2.2\nC;Y2;X10;K1\nC;Y2;X11;K1\nC;Y2;X12;K49\nC;Y2;X13;K0.8\n"
    "C;Y2;X14;K\" - \"\nC;Y2;X15;K\" - \"\nC;Y2;X16;K\" - \"\nC;Y2;X17;K\"-\"\nC;Y2;X18;K\"-\"\n"
    "C;Y2;X19;K\"ground,structure,enemy,debris\"\nC;Y2;X20;K0.2\nC;Y2;X21;K0\nC;Y2;X22;K50\n"
    "C;Y2;X23;K\"air\"\nC;Y2;X24;K\"magic\"\nC;Y2;X25;K\"missile\"\nC;Y2;X26;K450\nC;Y2;X27;K2.4\n"
    "C;Y2;X28;K1\nC;Y2;X29;K1\nC;Y2;X30;K49\nC;Y2;X31;K0.8\n"
    "C;Y2;X32;K\"-\"\nC;Y2;X33;K\" - \"\nC;Y2;X34;K\" - \"\nC;Y2;X35;K\" - \"\nC;Y2;X36;K\"-\"\n"
    "C;Y2;X37;K\"_\"\nC;Y2;X38;K0\nC;Y2;X39;K0\nC;Y2;X40;K0\n"
    "C;Y3;X1;K\"ebal\"\nC;Y3;X2;K1\nC;Y3;X3;K1150\nC;Y3;X4;K250\n"
    "C;Y3;X5;K\"ground,structure,debris,wall,item,ward\"\nC;Y3;X6;K\"siege\"\nC;Y3;X7;K\"aline\"\nC;Y3;X8;K1150\n"
    "C;Y3;X9;K3.5\nC;Y3;X10;K1\nC;Y3;X11;K1\nC;Y3;X12;K99\nC;Y3;X13;K0.1\n"
    "C;Y3;X14;K25\nC;Y3;X15;K50\nC;Y3;X16;K150\nC;Y3;X17;K0.4\nC;Y3;X18;K0.25\n"
    "C;Y3;X19;K\"ground,structure,debris,wall\"\nC;Y3;X20;K0.2\nC;Y3;X21;K0\nC;Y3;X22;K50\n"
    "C;Y3;X23;K\"ground,structure,debris,wall,item,ward,tree\"\nC;Y3;X24;K\"siege\"\nC;Y3;X25;K\"aline\"\n"
    "C;Y3;X26;K1150\nC;Y3;X27;K3.5\nC;Y3;X28;K1\nC;Y3;X29;K1\nC;Y3;X30;K99\nC;Y3;X31;K0.1\n"
    "C;Y3;X32;K25\nC;Y3;X33;K50\nC;Y3;X34;K150\nC;Y3;X35;K0.4\nC;Y3;X36;K0.25\n"
    "C;Y3;X37;K\"ground,structure,debris,wall,tree\"\nC;Y3;X38;K0.2\nC;Y3;X39;K0\nC;Y3;X40;K50\n"
    "C;Y4;X1;K\"hgr2\"\nC;Y4;X2;K1\nC;Y4;X3;K500\n"
    "C;Y4;X5;K\"ground\"\nC;Y4;X6;K\"magic\"\nC;Y4;X7;K\"mline\"\nC;Y4;X8;K450\n"
    "C;Y4;X9;K2.2\nC;Y4;X10;K1\nC;Y4;X11;K1\nC;Y4;X12;K99\nC;Y4;X13;K0.5\n"
    "C;Y4;X19;K\"ground,enemy\"\nC;Y4;X20;K0.5\nC;Y4;X21;K0\nC;Y4;X22;K80\n"
    "C;Y5;X1;K\"ebl2\"\nC;Y5;X2;K1\nC;Y5;X3;K1150\n"
    "C;Y5;X5;K\"ground\"\nC;Y5;X6;K\"siege\"\nC;Y5;X7;K\"aline\"\nC;Y5;X8;K1150\n"
    "C;Y5;X9;K3.5\nC;Y5;X10;K1\nC;Y5;X11;K1\nC;Y5;X12;K99\nC;Y5;X13;K0.1\nC;Y5;X14;K25\n"
    "C;Y5;X19;K\"ground,enemy\"\nC;Y5;X20;K0.25\nC;Y5;X21;K100\nC;Y5;X22;K60\n"
    "C;Y6;X1;K\"Edmm\"\nC;Y6;X2;K1\nC;Y6;X3;K500\n"
    "C;Y6;X5;K\"ground\"\nC;Y6;X6;K\"chaos\"\nC;Y6;X7;K\"mline\"\nC;Y6;X8;K450\n"
    "C;Y6;X9;K1.6\nC;Y6;X10;K1\nC;Y6;X11;K1\nC;Y6;X12;K19\nC;Y6;X13;K0.3\n"
    "C;Y6;X19;K\"ground,enemy\"\nC;Y6;X20;K0.2\nC;Y6;X21;K150\nC;Y6;X22;K50\n"
    "C;Y7;X1;K\"hfoo\"\nC;Y7;X2;K0\nE\n";

static char const line_balance[] =
    "ID;PWXL;N;EBB;Y7;X5\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"spd\"\nC;Y1;X4;K\"isbldg\"\nC;Y1;X5;K\"upgrades\"\n"
    "C;Y2;X1;K\"hgry\"\nC;Y2;X2;K825\nC;Y2;X3;K400\nC;Y2;X4;K0\nC;Y2;X5;K\"Rhhb\"\n"
    "C;Y3;X1;K\"ebal\"\nC;Y3;X2;K300\nC;Y3;X3;K270\nC;Y3;X4;K0\nC;Y3;X5;K\"Repb\"\n"
    "C;Y4;X1;K\"hgr2\"\nC;Y4;X2;K825\nC;Y4;X3;K400\nC;Y4;X4;K0\nC;Y4;X5;K\"Rsd1\"\n"
    "C;Y5;X1;K\"ebl2\"\nC;Y5;X2;K300\nC;Y5;X3;K270\nC;Y5;X4;K0\nC;Y5;X5;K\"_\"\n"
    "C;Y6;X1;K\"Edmm\"\nC;Y6;X2;K600\nC;Y6;X3;K270\nC;Y6;X4;K0\nC;Y6;X5;K\"_\"\n"
    "C;Y7;X1;K\"hfoo\"\nC;Y7;X2;K1000\nC;Y7;X3;K270\nC;Y7;X4;K0\nC;Y7;X5;K\"_\"\nE\n";

static char const line_data[] =
    "ID;PWXL;N;EBB;Y7;X3\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"hgry\"\nC;Y2;X2;K\"air\"\nC;Y2;X3;K\"fly\"\n"
    "C;Y3;X1;K\"ebal\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\n"
    "C;Y4;X1;K\"hgr2\"\nC;Y4;X2;K\"air\"\nC;Y4;X3;K\"fly\"\n"
    "C;Y5;X1;K\"ebl2\"\nC;Y5;X2;K\"ground\"\nC;Y5;X3;K\"foot\"\n"
    "C;Y6;X1;K\"Edmm\"\nC;Y6;X2;K\"ground\"\nC;Y6;X3;K\"foot\"\n"
    "C;Y7;X1;K\"hfoo\"\nC;Y7;X2;K\"ground\"\nC;Y7;X3;K\"foot\"\nE\n";

static char const line_ui[] =
    "ID;PWXL;N;EBB;Y7;X4\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"modelScale\"\nC;Y1;X4;K\"scale\"\n"
    "C;Y2;X1;K\"hgry\"\nC;Y2;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y2;X3;K1\nC;Y2;X4;K1\n"
    "C;Y3;X1;K\"ebal\"\nC;Y3;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y3;X3;K1\nC;Y3;X4;K1\n"
    "C;Y4;X1;K\"hgr2\"\nC;Y4;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y4;X3;K1\nC;Y4;X4;K1\n"
    "C;Y5;X1;K\"ebl2\"\nC;Y5;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y5;X3;K1\nC;Y5;X4;K1\n"
    "C;Y6;X1;K\"Edmm\"\nC;Y6;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y6;X3;K1\nC;Y6;X4;K1\n"
    "C;Y7;X1;K\"hfoo\"\nC;Y7;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y7;X3;K1\nC;Y7;X4;K1\nE\n";

/* The five tables a line-weapon test replaces, and what was there before. */
typedef struct {
    slkTestData_t *rows[5], *old[5];
    bool loaded;
} lineFixture_t;

/* What one attack showed before its damage landed. */
typedef struct {
    bool missile, fixed, hit;
} lineShot_t;

static cstring_t const line_tables[5] = { "UpgradeData", "UnitWeapons", "UnitBalance", "UnitData", "UnitUI" };
static char const *const line_texts[5] = { line_upgrades, line_weapons, line_balance, line_data, line_ui };
static UnitAbilities_t const line_immune_abilities = { .abilList = "Amim" }; /* the Dryad's Spell Immunity */

static void line_begin(lineFixture_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    /* Players 0 and 1 are at war, so a splash list's `enemy` tells them apart. */
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    fix->loaded = game.constants.combatConstantsLoaded;
    game.constants.combatConstantsLoaded = false; /* the stock damage table and MagicImmunesResistDamage=1 */
    FOR_LOOP(i, 5) {
        fix->rows[i] = parse_slk_string(line_texts[i]);
        fix->old[i] = G_SetSLKRows(line_tables[i], fix->rows[i]);
    }
    FOR_LOOP(i, 2) {
        game.clients[i].ps.number = i;
        memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
    }
}

static void line_end(lineFixture_t *fix) {
    reset_entities();
    FOR_LOOP(i, 2) memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
    FOR_LOOP(i, 5) {
        G_SetSLKRows(line_tables[i], fix->old[i]);
        free_slk_rows(fix->rows[i]);
    }
    game.constants.combatConstantsLoaded = fix->loaded;
    setup_test_world();
}

/* The fixture has no unit profile for the attackers, so the missile speed is written here: 900, the Gryphon's. */
static edict_t *line_attacker(uint32_t id, float x, float y) {
    edict_t *unit = unit_create(0, id, &(vec2_t){ x, y }, 0.0f);
    if (unit) unit->unit_state->attack1.projectile.speed = unit->unit_state->attack2.projectile.speed = 900.0f;
    return unit;
}

/* A weaponless Footman of defense type normal with no armor: it takes an attack's damage as rolled, 1000 life. */
static edict_t *line_victim(uint32_t player, float x, float y) {
    edict_t *unit = unit_create(player, ID_HFOO, &(vec2_t){ x, y }, 0.0f);
    if (!unit) return NULL;
    unit->unit_state->defense_type = 4;
    unit->unit_state->armor_value = 0.0f;
    return unit;
}

static float line_lost(edict_t const *unit) { return unit ? 1000.0f - unit->health.value : -1.0f; }

/* One attack through the order and the real scheduler, up to the frame its damage lands on the target. */
static lineShot_t line_attack(edict_t *attacker, edict_t *target) {
    lineShot_t shot = { 0 };
    float const life = target->health.value;
    if (!S_OrderAttack(attacker, target)) return shot;
    FOR_LOOP(i, 4000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
        if (target->health.value < life) {
            shot.hit = true;
            break;
        }
        FILTER_EDICTS(ent, ent->inuse && ent->owner == attacker && ent->movetype == MOVETYPE_FLYMISSILE) {
            shot.missile = true;
            shot.fixed = ent->aiflags & AI_PROJECTILE_FIXED_TARGET;
        }
    }
    return shot;
}

/* A Gryphon Rider throws its hammer: nothing happens to the target at the damage point, a homing missile flies and
 * the damage lands when it arrives. Without Storm Hammers nothing behind the target is touched. */
TEST(wc3_line_weapons, a_line_missile_flies_and_hits_on_arrival) {
    lineFixture_t fix;
    edict_t *gryphon, *target, *behind;

    line_begin(&fix);
    gryphon = line_attacker(ID_HGRY, 0, 0);
    target = line_victim(1, 300, 0);
    behind = line_victim(1, 420, 0);
    T_ASSERT(gryphon && target && behind);
    if (gryphon && target && behind) {
        lineShot_t const shot = line_attack(gryphon, target);
        T_EQ(gryphon->unit_state->attack1.weapon, WPN_MLINE);
        T_ASSERT(shot.hit);
        T_ASSERT(shot.missile);
        T_ASSERT(!shot.fixed);
        T_FEQ(line_lost(target), 50.0f, 0.001f);
        T_FEQ(line_lost(behind), 0.0f, 0.001f);
    }
    line_end(&fix);
}

/* Storm Hammers: the hammer goes on through the enemies within 200 behind the target, inside the 50 wide band, each
 * for 0.8 of what the one before it took. Its splash list names `enemy`, and its attack is Magic. */
TEST(wc3_line_weapons, storm_hammers_pierce_the_enemies_behind_the_target) {
    lineFixture_t fix;
    edict_t *gryphon, *target, *first, *second, *past, *beside, *own, *immune;

    line_begin(&fix);
    gryphon = line_attacker(ID_HGRY, 0, 0);
    target = line_victim(1, 300, 0);
    first = line_victim(1, 420, 0);
    second = line_victim(1, 470, 0);
    past = line_victim(1, 560, 0);
    beside = line_victim(1, 420, 120);
    own = line_victim(0, 380, 30);
    immune = line_victim(1, 495, -30);
    T_ASSERT(gryphon && target && first && second && past && beside && own && immune);
    if (gryphon && target && first && second && past && beside && own && immune) {
        lineShot_t shot;
        immune->data.UnitAbilities = &line_immune_abilities;
        T_FEQ(second->s.origin2.x, 470.0f, 0.5f); /* the units stand where they were put */
        T_FEQ(own->s.origin2.y, 30.0f, 0.5f);
        G_SetPlayerTechResearched(&game.clients[0], ID_RHHB, 1);
        shot = line_attack(gryphon, target);
        T_ASSERT(shot.hit && shot.missile && !shot.fixed);
        T_FEQ(line_lost(target), 50.0f, 0.001f);
        T_FEQ(line_lost(first), 40.0f, 0.001f);
        T_FEQ(line_lost(second), 32.0f, 0.001f);
        T_FEQ(line_lost(past), 0.0f, 0.001f);
        T_FEQ(line_lost(beside), 0.0f, 0.001f);
        T_FEQ(line_lost(own), 0.0f, 0.001f);
        T_FEQ(line_lost(immune), 0.0f, 0.001f);
    }
    line_end(&fix);
}

/* Impaling Bolt: the bolt's rings reach 150 around the target as before, and the research carries it on to 200
 * behind it for 0.8 per unit pierced. The Glaive Thrower's splash lists name no side, so the bolt goes through the
 * player's own units as its rings do. */
TEST(wc3_line_weapons, impaling_bolt_pierces_past_the_splash_rings) {
    lineFixture_t fix;
    edict_t *glaive, *target, *behind, *own;

    line_begin(&fix);
    glaive = line_attacker(ID_EBAL, 0, 0);
    target = line_victim(1, 400, 0);
    behind = line_victim(1, 570, 0);
    own = line_victim(0, 595, 20);
    T_ASSERT(glaive && target && behind && own);
    if (glaive && target && behind && own) {
        lineShot_t shot = line_attack(glaive, target);
        T_ASSERT(shot.hit && shot.missile && shot.fixed);
        T_FEQ(line_lost(target), 100.0f, 0.001f);
        T_FEQ(line_lost(behind), 0.0f, 0.001f);
        T_FEQ(line_lost(own), 0.0f, 0.001f);

        G_SetPlayerTechResearched(&game.clients[0], ID_REPB, 1);
        level.time += 4000; /* the 3.5 s weapon cooldown */
        shot = line_attack(glaive, target);
        T_ASSERT(shot.hit && shot.missile && shot.fixed);
        T_FEQ(line_lost(target), 200.0f, 0.001f);
        T_FEQ(line_lost(behind), 80.0f, 0.001f);
        T_FEQ(line_lost(own), 64.0f, 0.001f);
    }
    line_end(&fix);
}

/* The row's own spill distance needs no research, the band is the row's radius and the list's `enemy` spares the
 * player's own unit standing in it. */
TEST(wc3_line_weapons, an_authored_spill_distance_pierces_without_research) {
    lineFixture_t fix;
    edict_t *glaive, *target, *behind, *wide, *past, *own;

    line_begin(&fix);
    glaive = line_attacker(ID_EBL2, 0, 0);
    target = line_victim(1, 400, 0);
    own = line_victim(0, 450, 0);
    behind = line_victim(1, 480, 0);
    wide = line_victim(1, 480, 110);
    past = line_victim(1, 540, 0);
    T_ASSERT(glaive && target && behind && wide && past && own);
    if (glaive && target && behind && wide && past && own) {
        lineShot_t const shot = line_attack(glaive, target);
        T_ASSERT(shot.hit && shot.missile && shot.fixed);
        T_FEQ(line_lost(target), 100.0f, 0.001f);
        T_FEQ(line_lost(behind), 75.0f, 0.001f);
        T_FEQ(line_lost(own), 0.0f, 0.001f);
        T_FEQ(line_lost(wide), 0.0f, 0.001f);
        T_FEQ(line_lost(past), 0.0f, 0.001f);
    }
    line_end(&fix);
}

/* The band carries the weapon's attack type: a Siege bolt does nothing to an ethereal unit behind its target, a
 * Magic hammer hurts it with MiscGame's EtherealDamageBonus (1.66) on top of the 0.8. */
TEST(wc3_line_weapons, an_ethereal_unit_in_the_band_takes_magic_only) {
    lineFixture_t fix;
    edict_t *attacker, *target, *behind;

    line_begin(&fix);
    attacker = line_attacker(ID_EBL2, 0, 0);
    target = line_victim(1, 400, 0);
    behind = line_victim(1, 480, 0);
    T_ASSERT(attacker && target && behind);
    if (attacker && target && behind) {
        T_NOT_NULL(S_SpellApplyTimedStatus(behind, "BHbn", 1, 60));
        T_ASSERT(unit_hasstatusstate(behind, WC3_STATUS_STATE_ETHEREAL));
        T_ASSERT(line_attack(attacker, target).hit);
        T_FEQ(line_lost(target), 100.0f, 0.001f);
        T_FEQ(line_lost(behind), 0.0f, 0.001f);

        G_FreeEdict(attacker);
        G_SetPlayerTechResearched(&game.clients[0], ID_RHHB, 1);
        attacker = line_attacker(ID_HGRY, 100, 0);
        T_ASSERT(attacker != NULL);
        if (attacker) {
            T_ASSERT(line_attack(attacker, target).hit);
            T_FEQ(line_lost(target), 150.0f, 0.001f);
            T_FEQ(line_lost(behind), 66.4f, 0.001f); /* 50 * 0.8 * 1.66, fraction kept (#1663) */
        }
    }
    line_end(&fix);
}

/* rasd is read from the upgrade row, whatever its id, slot and level: Rsd1 gives 120 and then 180. It is the
 * owner's research, so the other player's units, a captured unit and a revoked research have none of it, and a
 * unit made after the research has it. The band is the row's 80 and each unit pierced halves the damage. */
TEST(wc3_line_weapons, the_spill_distance_is_the_owners_researched_level) {
    lineFixture_t fix;
    edict_t *rider, *later, *target, *wide, *near, *far;

    line_begin(&fix);
    rider = line_attacker(ID_HGR2, 0, 0);
    target = line_victim(1, 300, 0);
    wide = line_victim(1, 360, 70);
    near = line_victim(1, 410, 0);
    far = line_victim(1, 460, 0);
    T_ASSERT(rider && target && wide && near && far);
    if (rider && target && wide && near && far) {
        T_ASSERT(line_attack(rider, target).hit);
        T_FEQ(line_lost(target), 100.0f, 0.001f);
        T_FEQ(line_lost(wide) + line_lost(near) + line_lost(far), 0.0f, 0.001f);

        G_SetPlayerTechResearched(&game.clients[0], ID_RSD1, 1);
        level.time += 4000; /* the weapon cooldown */
        T_ASSERT(line_attack(rider, target).hit);
        T_FEQ(line_lost(wide), 50.0f, 0.001f);
        T_FEQ(line_lost(near), 25.0f, 0.001f);
        T_FEQ(line_lost(far), 0.0f, 0.001f); /* 160 behind: past level 1's 120 */

        /* One armed unit at a time: an idle rider would pick the footmen as targets of its own. */
        G_FreeEdict(rider);
        G_SetPlayerTechResearched(&game.clients[0], ID_RSD1, 2);
        later = line_attacker(ID_HGR2, 0, 0);
        T_ASSERT(later != NULL);
        if (later) {
            level.time += 4000;
            T_ASSERT(line_attack(later, target).hit);
            T_FEQ(line_lost(wide), 100.0f, 0.001f);
            T_FEQ(line_lost(near), 50.0f, 0.001f);
            T_FEQ(line_lost(far), 12.5f, 0.001f); /* the third unit pierced: 100 / 8, fraction kept (#1663) */

            /* Player 1 has not researched it: the captured rider's hammer stops at its target. */
            G_SetUnitPlayer(later, 1);
            memset(level.alliances, 0, sizeof(level.alliances));
            G_SetUnitPlayer(target, 0);
            G_SetUnitPlayer(far, 0);
            level.time += 4000;
            T_ASSERT(line_attack(later, target).hit);
            T_FEQ(line_lost(target), 400.0f, 0.001f);
            T_FEQ(line_lost(far), 12.5f, 0.001f);
            G_SetUnitPlayer(later, 0);
            G_SetUnitPlayer(target, 1);
            G_SetUnitPlayer(far, 1);

            /* SetPlayerTechResearched lowering the level takes the follow-through away again. */
            G_SetPlayerTechResearched(&game.clients[0], ID_RSD1, 0);
            level.time += 4000;
            T_ASSERT(line_attack(later, target).hit);
            T_FEQ(line_lost(target), 500.0f, 0.001f);
            T_FEQ(line_lost(wide), 100.0f, 0.001f);
            T_FEQ(line_lost(near), 50.0f, 0.001f);
        }
    }
    line_end(&fix);
}

/* A line missile's weapon gets its launch art and speed from the unit profile at spawn and again after a load, and
 * a hammer in flight keeps its follow-through through a saved game. */
TEST(wc3_line_weapons, a_line_missile_in_flight_survives_a_saved_game) {
    lineFixture_t fix;
    cstring_t filename = Test_TempPath("wc3-line-weapons-save-test.bin");
    edict_t *hunter, *target, *behind, *missile = NULL;
    uint32_t numbers[3], flying = 0;

    line_begin(&fix);
    hunter = unit_create(0, ID_EDMM, &(vec2_t){ 0, 0 }, 0.0f);
    target = line_victim(1, 400, 0);
    behind = line_victim(1, 500, 0);
    T_ASSERT(hunter && target && behind);
    if (hunter && target && behind) {
        uint32_t const model = hunter->unit_state->attack1.projectile.model;
        T_EQ(hunter->unit_state->attack1.weapon, WPN_MLINE);
        T_FEQ(hunter->unit_state->attack1.projectile.speed, 900.0f, 0.001f);
        T_ASSERT(model != 0);
        numbers[0] = hunter->s.number; numbers[1] = target->s.number; numbers[2] = behind->s.number;
        T_ASSERT(S_OrderAttack(hunter, target));
        FOR_LOOP(i, 2000 / FRAMETIME) {
            level.time += FRAMETIME;
            G_RunEntities();
            FILTER_EDICTS(ent, ent->inuse && ent->owner == hunter && ent->movetype == MOVETYPE_FLYMISSILE) missile = ent;
            if (missile) break;
        }
        T_NOT_NULL(missile);
        T_FEQ(line_lost(target), 0.0f, 0.001f);
        if (missile && G_GetArtillery(missile)) {
            flying = missile->s.number;
            T_FEQ(G_GetArtillery(missile)->spill_distance, 150.0f, 0.001f);
            T_FEQ(G_GetArtillery(missile)->damage_loss, 0.2f, 0.001f);
            hunter->unit_state->attack1.projectile.model = 99; /* a process-owned index: a load registers it again */
            T_ASSERT(WriteGame(filename));
            G_GetArtillery(missile)->spill_distance = G_GetArtillery(missile)->damage_loss = 0.0f;
            T_ASSERT(ReadGame(filename));
            remove(filename);
            hunter = &globals.edicts[numbers[0]]; target = &globals.edicts[numbers[1]];
            behind = &globals.edicts[numbers[2]]; missile = &globals.edicts[flying];
            T_ASSERT(hunter->inuse && target->inuse && behind->inuse && missile->inuse && G_GetArtillery(missile));
            if (hunter->inuse && target->inuse && behind->inuse && missile->inuse && G_GetArtillery(missile)) {
                T_EQ(hunter->unit_state->attack1.projectile.model, model);
                T_FEQ(G_GetArtillery(missile)->spill_distance, 150.0f, 0.001f);
                T_FEQ(G_GetArtillery(missile)->damage_loss, 0.2f, 0.001f);
                FOR_LOOP(i, 2000 / FRAMETIME) {
                    level.time += FRAMETIME;
                    G_RunEntities();
                    if (target->health.value < 1000.0f) break;
                }
                T_FEQ(line_lost(target), 20.0f, 0.001f);
                T_FEQ(line_lost(behind), 16.0f, 0.001f);
            }
        } else {
            T_ASSERT(missile && G_GetArtillery(missile));
        }
    }
    line_end(&fix);
}
#endif
