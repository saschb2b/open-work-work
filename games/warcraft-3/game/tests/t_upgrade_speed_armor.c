#ifdef BZ_TESTS
/* The research effects rats ("Attack Speed", unreal Base and Mod) and rart ("Armor Type", defenseTypeInt, Base only).
 * 1.29.2: Ghoul Frenzy (Rugf) is rats 0.25 beside rmvx 80, on the Ghoul (cool1 1.3, dmgpt1 0.39, backSw1 0.44);
 * Reinforced Defenses (Rorb) is rart 1, on the Burrow and the Watch Towers, all three defType large, and its tooltip
 * says they become Fortified: the number is added to the type's own defense index (large 2 + 1 = fort 3). The Burrow
 * here has 1000 life and no armor so a hit of 100 reads as the multiplier. Rsp2, Rdf2, ugh2 and hsm1 are non-stock,
 * so no test passes on a stock number, a stock effect slot, a hardcoded upgrade id or on "the armor becomes fort". */
#include "test.h"
#include "../skills/s_skills.h"

void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
cstring_t Test_TempPath(cstring_t name);
cstring_t UI_TestInfoPanelArmorType(edict_t const *ent);

#define ID_UGHO MAKEFOURCC('u','g','h','o')
#define ID_UGH2 MAKEFOURCC('u','g','h','2')
#define ID_HRIF MAKEFOURCC('h','r','i','f')
#define ID_HMTM MAKEFOURCC('h','m','t','m')
#define ID_HFOO MAKEFOURCC('h','f','o','o')
#define ID_OTRB MAKEFOURCC('o','t','r','b')
#define ID_HHOU MAKEFOURCC('h','h','o','u')
#define ID_HSM1 MAKEFOURCC('h','s','m','1')
#define ID_RUGF MAKEFOURCC('R','u','g','f')
#define ID_RORB MAKEFOURCC('R','o','r','b')
#define ID_RSP2 MAKEFOURCC('R','s','p','2')
#define ID_RDF2 MAKEFOURCC('R','d','f','2')
#define DEF_SMALL 0 // defType index; the damage table's first column
#define DEF_LARGE 2 // defType index; "Heavy" in the game's texts
#define DEF_FORT 3 // defType index; Fortified
#define DEF_DIVINE 6 // defType index; the last but one
#define DEF_NONE 7 // defType index; the last, "Unarmored"

/* Rsp2: two levels of attack speed in the second effect slot, 0.1 and 0.2. Rdf2: two defense types up, third slot. */
static char const speed_armor_upgrades[] =
    "ID;PWXL;N;EBB;Y5;X12\n"
    "C;Y1;X1;K\"upgradeid\"\nC;Y1;X2;K\"maxlevel\"\nC;Y1;X3;K\"used\"\n"
    "C;Y1;X4;K\"effect1\"\nC;Y1;X5;K\"base1\"\nC;Y1;X6;K\"mod1\"\n"
    "C;Y1;X7;K\"effect2\"\nC;Y1;X8;K\"base2\"\nC;Y1;X9;K\"mod2\"\n"
    "C;Y1;X10;K\"effect3\"\nC;Y1;X11;K\"base3\"\nC;Y1;X12;K\"mod3\"\n"
    "C;Y2;X1;K\"Rugf\"\nC;Y2;X2;K1\nC;Y2;X3;K1\nC;Y2;X4;K\"rats\"\nC;Y2;X5;K0.25\nC;Y2;X6;K\"-\"\n"
    "C;Y2;X7;K\"rmvx\"\nC;Y2;X8;K80\nC;Y2;X9;K\"-\"\nC;Y2;X10;K\"_\"\nC;Y2;X11;K\"-\"\nC;Y2;X12;K\"-\"\n"
    "C;Y3;X1;K\"Rorb\"\nC;Y3;X2;K1\nC;Y3;X3;K1\nC;Y3;X4;K\"rart\"\nC;Y3;X5;K1\nC;Y3;X6;K\"-\"\n"
    "C;Y3;X7;K\"_\"\nC;Y3;X8;K\"-\"\nC;Y3;X9;K\"-\"\nC;Y3;X10;K\"_\"\nC;Y3;X11;K\"-\"\nC;Y3;X12;K\"-\"\n"
    "C;Y4;X1;K\"Rsp2\"\nC;Y4;X2;K2\nC;Y4;X3;K1\nC;Y4;X4;K\"_\"\n"
    "C;Y4;X7;K\"rats\"\nC;Y4;X8;K0.1\nC;Y4;X9;K0.1\nC;Y4;X10;K\"_\"\n"
    "C;Y5;X1;K\"Rdf2\"\nC;Y5;X2;K1\nC;Y5;X3;K1\nC;Y5;X4;K\"_\"\nC;Y5;X7;K\"_\"\n"
    "C;Y5;X10;K\"rart\"\nC;Y5;X11;K2\nE\n";

/* The Ghouls acquire nothing by themselves (150), so one only fights the victim put beside it. */
static char const speed_armor_weapons[] =
    "ID;PWXL;N;EBB;Y9;X13\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"acquire\"\n"
    "C;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"atkType1\"\nC;Y1;X6;K\"weapTp1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\n"
    "C;Y1;X9;K\"dice1\"\nC;Y1;X10;K\"sides1\"\nC;Y1;X11;K\"dmgplus1\"\nC;Y1;X12;K\"dmgpt1\"\nC;Y1;X13;K\"backSw1\"\n"
    "C;Y2;X1;K\"ugho\"\nC;Y2;X2;K1\nC;Y2;X3;K150\n"
    "C;Y2;X4;K\"ground,structure,debris,item,ward\"\nC;Y2;X5;K\"normal\"\nC;Y2;X6;K\"normal\"\nC;Y2;X7;K90\n"
    "C;Y2;X8;K1.3\nC;Y2;X9;K1\nC;Y2;X10;K1\nC;Y2;X11;K12\nC;Y2;X12;K0.39\nC;Y2;X13;K0.44\n"
    "C;Y3;X1;K\"ugh2\"\nC;Y3;X2;K1\nC;Y3;X3;K150\n"
    "C;Y3;X4;K\"ground,structure,debris,item,ward\"\nC;Y3;X5;K\"normal\"\nC;Y3;X6;K\"normal\"\nC;Y3;X7;K90\n"
    "C;Y3;X8;K2.4\nC;Y3;X9;K1\nC;Y3;X10;K1\nC;Y3;X11;K12\nC;Y3;X12;K0.39\nC;Y3;X13;K0.44\n"
    "C;Y4;X1;K\"hrif\"\nC;Y4;X2;K1\nC;Y4;X3;K150\n"
    "C;Y4;X4;K\"ground,structure,debris,air,item,ward\"\nC;Y4;X5;K\"pierce\"\nC;Y4;X6;K\"instant\"\nC;Y4;X7;K400\n"
    "C;Y4;X8;K1.5\nC;Y4;X9;K1\nC;Y4;X10;K1\nC;Y4;X11;K20\nC;Y4;X12;K0.17\nC;Y4;X13;K0.5\n"
    "C;Y5;X1;K\"hmtm\"\nC;Y5;X2;K1\nC;Y5;X3;K150\n"
    "C;Y5;X4;K\"ground,structure,debris,item,ward\"\nC;Y5;X5;K\"siege\"\nC;Y5;X6;K\"instant\"\nC;Y5;X7;K400\n"
    "C;Y5;X8;K3.5\nC;Y5;X9;K1\nC;Y5;X10;K1\nC;Y5;X11;K60\nC;Y5;X12;K0.5\nC;Y5;X13;K0.5\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K0\n"
    "C;Y7;X1;K\"otrb\"\nC;Y7;X2;K0\n"
    "C;Y8;X1;K\"hhou\"\nC;Y8;X2;K0\n"
    "C;Y9;X1;K\"hsm1\"\nC;Y9;X2;K0\nE\n";

static char const speed_armor_balance[] =
    "ID;PWXL;N;EBB;Y9;X7\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"spd\"\nC;Y1;X4;K\"isbldg\"\n"
    "C;Y1;X5;K\"defType\"\nC;Y1;X6;K\"realdef\"\nC;Y1;X7;K\"upgrades\"\n"
    "C;Y2;X1;K\"ugho\"\nC;Y2;X2;K340\nC;Y2;X3;K270\nC;Y2;X4;K0\nC;Y2;X5;K\"large\"\nC;Y2;X6;K0\n"
    "C;Y2;X7;K\"Ruar,Rume,Rugf,Ruac,Rupm,Rguv\"\n"
    "C;Y3;X1;K\"ugh2\"\nC;Y3;X2;K340\nC;Y3;X3;K270\nC;Y3;X4;K0\nC;Y3;X5;K\"large\"\nC;Y3;X6;K0\nC;Y3;X7;K\"Rsp2\"\n"
    "C;Y4;X1;K\"hrif\"\nC;Y4;X2;K500\nC;Y4;X3;K270\nC;Y4;X4;K0\nC;Y4;X5;K\"medium\"\nC;Y4;X6;K0\nC;Y4;X7;K\"_\"\n"
    "C;Y5;X1;K\"hmtm\"\nC;Y5;X2;K500\nC;Y5;X3;K270\nC;Y5;X4;K0\nC;Y5;X5;K\"large\"\nC;Y5;X6;K0\nC;Y5;X7;K\"_\"\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K1000\nC;Y6;X3;K270\nC;Y6;X4;K0\nC;Y6;X5;K\"normal\"\nC;Y6;X6;K0\nC;Y6;X7;K\"_\"\n"
    "C;Y7;X1;K\"otrb\"\nC;Y7;X2;K1000\nC;Y7;X3;K0\nC;Y7;X4;K1\nC;Y7;X5;K\"large\"\nC;Y7;X6;K0\n"
    "C;Y7;X7;K\"Rosp,Rorb,Rgfo\"\n"
    "C;Y8;X1;K\"hhou\"\nC;Y8;X2;K1000\nC;Y8;X3;K0\nC;Y8;X4;K1\nC;Y8;X5;K\"large\"\nC;Y8;X6;K0\nC;Y8;X7;K\"_\"\n"
    "C;Y9;X1;K\"hsm1\"\nC;Y9;X2;K1000\nC;Y9;X3;K0\nC;Y9;X4;K1\nC;Y9;X5;K\"small\"\nC;Y9;X6;K0\nC;Y9;X7;K\"Rdf2\"\nE\n";

static char const speed_armor_data[] =
    "ID;PWXL;N;EBB;Y9;X3\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"ugho\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"ugh2\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\n"
    "C;Y4;X1;K\"hrif\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\n"
    "C;Y5;X1;K\"hmtm\"\nC;Y5;X2;K\"ground\"\nC;Y5;X3;K\"foot\"\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K\"ground\"\nC;Y6;X3;K\"foot\"\n"
    "C;Y7;X1;K\"otrb\"\nC;Y7;X2;K\"structure\"\nC;Y7;X3;K\"_\"\n"
    "C;Y8;X1;K\"hhou\"\nC;Y8;X2;K\"structure\"\nC;Y8;X3;K\"_\"\n"
    "C;Y9;X1;K\"hsm1\"\nC;Y9;X2;K\"structure\"\nC;Y9;X3;K\"_\"\nE\n";

static char const speed_armor_ui[] =
    "ID;PWXL;N;EBB;Y9;X4\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"modelScale\"\nC;Y1;X4;K\"scale\"\n"
    "C;Y2;X1;K\"ugho\"\nC;Y2;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y2;X3;K1\nC;Y2;X4;K1\n"
    "C;Y3;X1;K\"ugh2\"\nC;Y3;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y3;X3;K1\nC;Y3;X4;K1\n"
    "C;Y4;X1;K\"hrif\"\nC;Y4;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y4;X3;K1\nC;Y4;X4;K1\n"
    "C;Y5;X1;K\"hmtm\"\nC;Y5;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y5;X3;K1\nC;Y5;X4;K1\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y6;X3;K1\nC;Y6;X4;K1\n"
    "C;Y7;X1;K\"otrb\"\nC;Y7;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y7;X3;K1\nC;Y7;X4;K1\n"
    "C;Y8;X1;K\"hhou\"\nC;Y8;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y8;X3;K1\nC;Y8;X4;K1\n"
    "C;Y9;X1;K\"hsm1\"\nC;Y9;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y9;X3;K1\nC;Y9;X4;K1\nE\n";

/* The five tables one test replaces, what was there before, and the combat-constants switch it turns off. */
typedef struct {
    slkTestData_t *rows[5], *old[5];
    bool loaded;
} speedArmorFixture_t;

/* What a unit's attack showed: the cooldown its first swing set, and the time from that swing to the next, both ms. */
typedef struct {
    uint32_t cooldown, interval;
} swingTimes_t;

static cstring_t const speed_armor_tables[5] = { "UpgradeData", "UnitWeapons", "UnitBalance", "UnitData", "UnitUI" };
static char const *const speed_armor_texts[5] = {
    speed_armor_upgrades,
    speed_armor_weapons,
    speed_armor_balance,
    speed_armor_data,
    speed_armor_ui,
};

static void speed_armor_begin(speedArmorFixture_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->loaded = game.constants.combatConstantsLoaded;
    game.constants.combatConstantsLoaded = false; /* the stock damage table and 2% attack speed per Agility point */
    FOR_LOOP(i, 5) {
        fix->rows[i] = parse_slk_string(speed_armor_texts[i]);
        fix->old[i] = G_SetSLKRows(speed_armor_tables[i], fix->rows[i]);
    }
    FOR_LOOP(i, 2) {
        game.clients[i].ps.number = i;
        memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
    }
}

static void speed_armor_end(speedArmorFixture_t *fix) {
    reset_entities();
    FOR_LOOP(i, 2) memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
    FOR_LOOP(i, 5) {
        G_SetSLKRows(speed_armor_tables[i], fix->old[i]);
        free_slk_rows(fix->rows[i]);
    }
    game.constants.combatConstantsLoaded = fix->loaded;
    setup_test_world();
}

static edict_t *speed_armor_unit(uint32_t player, uint32_t id, float x, float y) {
    return unit_create(player, id, &(vec2_t){ x, y }, 0.0f);
}

/* Two swings through the order and the real scheduler against an unarmed Footman of the other player put in reach.
 * A swing starting is the one thing that moves the weapon's cooldown deadline while the rate stays the same. The weapon
 * is ready at first: a cooldown left from the swings before would follow the rate the test has changed since (#3280). */
static swingTimes_t swing_times(edict_t *attacker) {
    swingTimes_t out = { 0 };
    vec2_t const at = attacker->s.origin2;
    edict_t *victim = speed_armor_unit(attacker->s.player ^ 1, ID_HFOO, at.x + 80.0f, at.y);
    uint32_t last, first = 0;
    if (!victim || !S_OrderAttack(attacker, victim)) return out;
    last = attacker->unit_state->attack_cooldown_end_time = 0;
    FOR_LOOP(i, 10000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
        if (attacker->unit_state->attack_cooldown_end_time == last) continue;
        last = attacker->unit_state->attack_cooldown_end_time;
        if (first) {
            out.interval = G_Time() - first;
            break;
        }
        first = G_Time();
        out.cooldown = last - first;
    }
    G_FreeEdict(victim);
    return out;
}

/* What a rolled 100 of the attacker's weapon takes from a unit: the swing's own damage step (attack type against
 * defense type, then armor) and the hit resolution after it; the unit is healed again. */
static float hit_of_100(edict_t *attacker, edict_t *target) {
    float const life = target->health.value;
    float lost;
    S_ResolveAttackHit(attacker, target, 100); /* the roll: the hit takes the attack type and armor itself */
    lost = life - target->health.value;
    target->health.value = life;
    return lost;
}

/* The next swing starts on the first frame at or after the cooldown, never before it. */
#define T_SWINGS(times, ms) do { \
    swingTimes_t const got_ = (times); \
    T_ASSERT(abs((int)got_.cooldown - (int)(ms)) <= 1); \
    T_ASSERT(got_.interval >= got_.cooldown && got_.interval < got_.cooldown + 2 * FRAMETIME); \
} while (0)

/* Ghoul Frenzy: a Ghoul swings every 1.3 s, and every 1.3 / 1.25 = 1.04 s once it is researched, the Ghouls that
 * exist and the ones trained later, and only the researching player's. */
TEST(wc3_upgrade_speed_armor, ghoul_frenzy_shortens_the_time_between_a_ghouls_swings) {
    speedArmorFixture_t fix;
    edict_t *ghoul, *later, *theirs;

    speed_armor_begin(&fix);
    ghoul = speed_armor_unit(0, ID_UGHO, 0, 0);
    theirs = speed_armor_unit(1, ID_UGHO, 0, 600);
    T_ASSERT(ghoul && theirs);
    if (ghoul && theirs) {
        swingTimes_t before = swing_times(ghoul), after;
        T_SWINGS(before, 1300);

        G_SetPlayerTechResearched(&game.clients[0], ID_RUGF, 1);
        T_FEQ(ghoul->unitinfo.MoveSpeed, 350.0f, 0.001f); /* the rmvx half of the same row */
        after = swing_times(ghoul);
        T_SWINGS(after, 1040);
        T_ASSERT(after.interval < before.interval);
        T_SWINGS(swing_times(theirs), 1300);

        later = speed_armor_unit(0, ID_UGHO, -600, 0);
        T_ASSERT(later != NULL);
        if (later) T_SWINGS(swing_times(later), 1040);

        /* SetPlayerTechResearched lowering the level takes the bonus away again. */
        G_SetPlayerTechResearched(&game.clients[0], ID_RUGF, 0);
        T_SWINGS(swing_times(ghoul), 1300);
    }
    speed_armor_end(&fix);
}

/* The bonus is Base + Mod per further level, from whichever effect slot holds it, and it is one more term of the sum
 * the other attack-speed sources go into: 2% per Agility point here, as Gloves of Haste and Bloodlust add theirs. */
TEST(wc3_upgrade_speed_armor, attack_speed_research_scales_by_level_and_adds_to_other_bonuses) {
    speedArmorFixture_t fix;
    edict_t *unit, *ghoul;

    speed_armor_begin(&fix);
    unit = speed_armor_unit(0, ID_UGH2, 0, 0);
    ghoul = speed_armor_unit(0, ID_UGHO, 0, 600);
    T_ASSERT(unit && ghoul);
    if (unit && ghoul) {
        T_SWINGS(swing_times(unit), 2400);
        G_SetPlayerTechResearched(&game.clients[0], ID_RSP2, 1);
        T_SWINGS(swing_times(unit), 2182); /* 2.4 / 1.1 */
        G_SetPlayerTechResearched(&game.clients[0], ID_RSP2, 2);
        T_SWINGS(swing_times(unit), 2000); /* 2.4 / 1.2 */
        T_SWINGS(swing_times(ghoul), 1300); /* a Ghoul does not list Rsp2 */

        unit->unit_state->hero.agi = 15; /* +30% */
        T_SWINGS(swing_times(unit), 1600); /* 2.4 / (1 + 0.2 + 0.3) */
    }
    speed_armor_end(&fix);
}

/* Reinforced Defenses: a Burrow is Heavy (large), so Piercing and Siege both deal 1.00; researched it is Fortified,
 * Piercing deals 0.35 and Siege 1.50. The Burrows that stand and the ones built later, only the researching player's,
 * and only the buildings that list the upgrade. The info panel's armor icon follows the unit. */
TEST(wc3_upgrade_speed_armor, reinforced_defenses_makes_burrows_fortified) {
    speedArmorFixture_t fix;
    edict_t *burrow, *later, *theirs, *farm, *rifle, *mortar;

    speed_armor_begin(&fix);
    burrow = speed_armor_unit(0, ID_OTRB, 0, 0);
    theirs = speed_armor_unit(1, ID_OTRB, 0, 600);
    farm = speed_armor_unit(0, ID_HHOU, 600, 0);
    rifle = speed_armor_unit(1, ID_HRIF, 300, 300);
    mortar = speed_armor_unit(1, ID_HMTM, 300, -300);
    T_ASSERT(burrow && theirs && farm && rifle && mortar);
    if (burrow && theirs && farm && rifle && mortar) {
        T_EQ(burrow->unit_state->defense_type, DEF_LARGE);
        T_FEQ(hit_of_100(rifle, burrow), 100.0f, 0.001f);
        T_FEQ(hit_of_100(mortar, burrow), 100.0f, 0.001f);
        T_STREQ(UI_TestInfoPanelArmorType(burrow), "large");

        G_SetPlayerTechResearched(&game.clients[0], ID_RORB, 1);
        T_EQ(burrow->unit_state->defense_type, DEF_FORT);
        T_FEQ(hit_of_100(rifle, burrow), 35.0f, 0.001f);
        T_FEQ(hit_of_100(mortar, burrow), 150.0f, 0.001f);
        T_STREQ(UI_TestInfoPanelArmorType(burrow), "fort");
        T_EQ(theirs->unit_state->defense_type, DEF_LARGE);
        T_FEQ(hit_of_100(rifle, theirs), 100.0f, 0.001f);
        T_EQ(farm->unit_state->defense_type, DEF_LARGE);
        T_FEQ(hit_of_100(mortar, farm), 100.0f, 0.001f);

        later = speed_armor_unit(0, ID_OTRB, -600, 0);
        T_ASSERT(later != NULL);
        if (later) {
            T_FEQ(hit_of_100(rifle, later), 35.0f, 0.001f);
            T_FEQ(hit_of_100(mortar, later), 150.0f, 0.001f);
        }

        /* SetPlayerTechResearched lowering the level gives the Burrows their own armor back. */
        G_SetPlayerTechResearched(&game.clients[0], ID_RORB, 0);
        T_EQ(burrow->unit_state->defense_type, DEF_LARGE);
        T_FEQ(hit_of_100(rifle, burrow), 100.0f, 0.001f);
        if (later) T_EQ(later->unit_state->defense_type, DEF_LARGE);
    }
    speed_armor_end(&fix);
}

/* The number is steps up from the type's own defense, not a type of its own: 2 on a small building is large
 * (Piercing 2.00 becomes 1.00), from the third effect slot. */
TEST(wc3_upgrade_speed_armor, armor_type_research_counts_up_from_the_types_own_defense) {
    speedArmorFixture_t fix;
    edict_t *hut, *rifle;

    speed_armor_begin(&fix);
    hut = speed_armor_unit(0, ID_HSM1, 0, 0);
    rifle = speed_armor_unit(1, ID_HRIF, 300, 0);
    T_ASSERT(hut && rifle);
    if (hut && rifle) {
        T_EQ(hut->unit_state->defense_type, DEF_SMALL);
        T_FEQ(hit_of_100(rifle, hut), 200.0f, 0.001f);
        G_SetPlayerTechResearched(&game.clients[0], ID_RDF2, 1);
        T_EQ(hut->unit_state->defense_type, DEF_LARGE);
        T_FEQ(hit_of_100(rifle, hut), 100.0f, 0.001f);

        /* A sum past the last type (divine 6 + 2) is held to the last one, none, and logged. */
        G_SetPlayerTechResearched(&game.clients[0], ID_RDF2, 0);
        T_EQ(hut->unit_state->defense_type, DEF_SMALL);
        hut->unit_state->defense_type = DEF_DIVINE; /* as a script's BlzSetUnitIntegerField('udty') leaves it */
        G_SetPlayerTechResearched(&game.clients[0], ID_RDF2, 1);
        T_EQ(hut->unit_state->defense_type, DEF_NONE);
    }
    speed_armor_end(&fix);
}

/* A saved game brings both back; a building that changes hands takes the new owner's research; one that becomes
 * another type has that type's armor. */
TEST(wc3_upgrade_speed_armor, both_effects_follow_the_unit_through_save_capture_and_morph) {
    speedArmorFixture_t fix;
    cstring_t filename = Test_TempPath("wc3-upgrade-speed-armor-save-test.bin");
    edict_t *burrow, *ghoul;
    uint32_t burrow_number, ghoul_number;

    speed_armor_begin(&fix);
    burrow = speed_armor_unit(0, ID_OTRB, 0, 0);
    ghoul = speed_armor_unit(0, ID_UGHO, 0, 600);
    T_ASSERT(burrow && ghoul);
    if (burrow && ghoul) {
        burrow_number = burrow->s.number;
        ghoul_number = ghoul->s.number;
        G_SetPlayerTechResearched(&game.clients[0], ID_RORB, 1);
        G_SetPlayerTechResearched(&game.clients[0], ID_RUGF, 1);
        T_ASSERT(WriteGame(filename));
        burrow->unit_state->defense_type = DEF_SMALL;
        memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
        T_ASSERT(ReadGame(filename));
        remove(filename);
        burrow = &globals.edicts[burrow_number];
        ghoul = &globals.edicts[ghoul_number];
        T_ASSERT(burrow->inuse && burrow->class_id == ID_OTRB && ghoul->inuse && ghoul->class_id == ID_UGHO);
        if (burrow->inuse && burrow->class_id == ID_OTRB && ghoul->inuse && ghoul->class_id == ID_UGHO) {
            T_EQ(burrow->unit_state->defense_type, DEF_FORT);
            T_SWINGS(swing_times(ghoul), 1040);

            /* Player 1 has not researched it: the captured Burrow is Heavy, and Fortified again with its owner. */
            G_SetUnitPlayer(burrow, 1);
            T_EQ(burrow->unit_state->defense_type, DEF_LARGE);
            G_SetUnitPlayer(burrow, 0);
            T_EQ(burrow->unit_state->defense_type, DEF_FORT);

            T_ASSERT(G_TransformUnitType(burrow, ID_HHOU));
            T_EQ(burrow->unit_state->defense_type, DEF_LARGE);
        }
    }
    speed_armor_end(&fix);
}
#endif
