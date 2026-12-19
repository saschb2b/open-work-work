#ifdef BZ_TESTS
/*
 * t_damage_taken.c: the abilities that lower the damage a unit takes by its attack type (#3084): Elune's Grace (Aegr),
 * the Arcanite Shield's Defend (AIdd), Defend, Magic Defense and the Runed Bracers' spell resistance (AIsr).
 *
 * tools/parity/probes/grace-damage.j and grace-stack.j: in 1.29.2 each one counts for every kind of damage, a script's
 * (with the attack flag or without), a weapon's and a spell's; they multiply, two shields count twice, two bracers once.
 * Ours applied Elune's Grace to a weapon's hits only, Defend to them and to a script's attacks, the bracers to spells
 * only and the Arcanite Shield to nothing. Order: Anti-magic Shell takes the whole amount first, then Hardened Skin,
 * these shares, and the 1-point floor of what they left, before armor and the defense type.
 */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);

#define DTK_SPELLS 0 // attacktype handle; ATTACK_TYPE_NORMAL, the spells
#define DTK_PIERCE 2 // attacktype handle; ATTACK_TYPE_PIERCE
#define DTK_MAGIC 4 // attacktype handle; ATTACK_TYPE_MAGIC
#define DTK_HERO 6 // attacktype handle; ATTACK_TYPE_HERO
#define DTK_D_NORMAL 4 // damagetype handle; DAMAGE_TYPE_NORMAL
#define DTK_D_MAGIC 14 // damagetype handle; DAMAGE_TYPE_MAGIC
#define DTK_D_UNIVERSAL 26 // damagetype handle; DAMAGE_TYPE_UNIVERSAL

/* Stock rows, and a map's own copies: A0eg of Elune's Grace, A0df of Defend. */
static char const dtk_slk[] = "ID;PWXL;N;EBB;Y10;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\n"
    "C;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\nC;Y1;X8;K\"DataF1\"\nC;Y1;X9;K\"DataG1\"\nC;Y1;X10;K\"DataH1\"\n"
    "C;Y2;X1;K\"Aegr\"\nC;X2;K\"AIdd\"\nC;X3;K0.65\nC;X4;K1\nC;X7;K0.8\nC;X9;K1\nC;X10;K1\n"
    "C;Y3;X1;K\"AIdd\"\nC;X2;K\"AIdd\"\nC;X3;K0.7\nC;X4;K1\nC;X7;K1\nC;X9;K1\nC;X10;K1\n"
    "C;Y4;X1;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K0.5\nC;X4;K1\nC;X5;K0.3\nC;X7;K1\nC;X8;K0\nC;X9;K0\nC;X10;K1\n"
    "C;Y5;X1;K\"Amdf\"\nC;X2;K\"Amdf\"\nC;X3;K1\nC;X4;K1\nC;X5;K0.33\nC;X7;K0.33\n"
    "C;Y6;X1;K\"AIsr\"\nC;X2;K\"AIsr\"\nC;X3;K0\nC;X4;K0.33\n"
    "C;Y7;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nC;X5;K1\nC;X6;K1\nC;X7;K1\n"
    "C;Y8;X1;K\"Assk\"\nC;X2;K\"Assk\"\nC;X3;K100\nC;X4;K3\nC;X5;K12\n"
    "C;Y9;X1;K\"A0eg\"\nC;X2;K\"AIdd\"\nC;X3;K0.25\nC;X4;K1\nC;X7;K0.4\nC;X9;K1\nC;X10;K1\n"
    "C;Y10;X1;K\"A0df\"\nC;X2;K\"Adef\"\nC;X3;K0.1\nC;X4;K1\nC;X5;K0.3\nC;X7;K0.2\nC;X8;K0\nC;X9;K0\nC;X10;K1\nE\n";
static char const dtk_items[] = "ID;PWXL;N;EBB;Y3;X3\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
    "C;Y2;X1;K\"arsh\"\nC;X2;K\"AIdd\"\nC;X3;K1\nC;Y3;X1;K\"brac\"\nC;X2;K\"AIsr\"\nC;X3;K1\nE\n";

typedef struct {
    slkTestData_t *rows, *old, *items, *old_items;
    bool loaded;
    edict_t *foe, *unit;
} dtkWorld_t;

/* A unit of player 0 with the abilities LIST, Large (every attack type 1.0 but Magic 2.0) and without armor, and a foe. */
static dtkWorld_t dtk_begin(UnitAbilities_t const *list) {
    dtkWorld_t w = { .loaded = game.constants.combatConstantsLoaded };
    reset_entities(); setup_test_world(); level.time = 1000;
    game.constants.combatConstantsLoaded = false;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.rows = parse_slk_string(dtk_slk), w.old = G_SetSLKRows("AbilityData", w.rows);
    w.items = parse_slk_string(dtk_items), w.old_items = G_SetSLKRows("ItemData", w.items);
    w.unit = alloc_test_unit(MAKEFOURCC('e','a','r','c'), 0, 0);
    w.foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 0);
    w.unit->data.UnitAbilities = list;
    w.unit->s.player = 0, w.foe->s.player = 1;
    w.unit->svflags |= SVF_MONSTER, w.foe->svflags |= SVF_MONSTER;
    w.unit->targtype = w.foe->targtype = TARG_GROUND;
    w.unit->spawn_time = w.foe->spawn_time = level.time;
    w.unit->unit_state->defense_type = 2, w.unit->unit_state->armor_value = 0.0f;
    w.unit->health.value = w.unit->health.max_value = 1000.0f;
    return w;
}

static void dtk_end(dtkWorld_t *w) {
    game.constants.combatConstantsLoaded = w->loaded;
    G_SetSLKRows("ItemData", w->old_items), free_slk_rows(w->items);
    G_SetSLKRows("AbilityData", w->old), free_slk_rows(w->rows);
}

static void dtk_hold(edict_t *unit, cstring_t id, uint32_t slot) {
    edict_t *item = alloc_test_unit(FS_SLKKey(id), 16.0f + (float)slot, 0);
    item->targtype = TARG_ITEM;
    G_AddItem(item);
    G_GetItem(item)->in_world = true, G_GetItem(item)->inventory_slot = -1;
    T_ASSERT(G_AddItemToSlot(unit, item, slot));
}

static float dtk_script(dtkWorld_t const *w, float amount, uint32_t atk, uint32_t dtype, bool attack) {
    return G_ScriptDamageAmount(w->unit, &MAKE(scriptDamage_t, .source = w->foe, .amount = amount, .atk = atk,
                                               .dtype = dtype, .attack = attack));
}

TEST(wc3_damage_taken, a_script_s_damage_meets_elunes_grace) {
    static UnitAbilities_t const grace = { .abilList = "Aegr" };
    dtkWorld_t w = dtk_begin(&grace);
    for (int attack = 0; attack < 2; attack++) {
        T_FEQ(dtk_script(&w, 20, DTK_SPELLS, DTK_D_NORMAL, attack), 16.0f, 0.001f);
        T_FEQ(dtk_script(&w, 20, DTK_PIERCE, DTK_D_NORMAL, attack), 13.0f, 0.001f);
        T_FEQ(dtk_script(&w, 20, DTK_MAGIC, DTK_D_UNIVERSAL, attack), 32.0f, 0.001f);
        T_FEQ(dtk_script(&w, 20, DTK_HERO, DTK_D_NORMAL, attack), 20.0f, 0.001f);
    }
    T_ASSERT(G_ActorRemoveSkill(w.unit, MAKEFOURCC('A','e','g','r')));
    T_FEQ(dtk_script(&w, 20, DTK_PIERCE, DTK_D_NORMAL, false), 20.0f, 0.001f);
    dtk_end(&w);
}

/* Storm Bolt took 80 of an Archer and Blizzard 24; ours took 100 and 30. A weapon's arrow was right already. */
TEST(wc3_damage_taken, spells_and_weapons_meet_elunes_grace) {
    static UnitAbilities_t const grace = { .abilList = "Aegr" };
    dtkWorld_t w = dtk_begin(&grace);
    T_ASSERT(S_SpellDamage(w.unit, w.foe, 100));
    T_FEQ(w.unit->health.value, 920.0f, 0.001f);
    T_ASSERT(S_SpellTickDamage(w.unit, w.foe, 10, TICK_PLAIN));
    T_FEQ(w.unit->health.value, 912.0f, 0.001f);
    T_FEQ(G_AttackDamageWithType(w.foe, w.unit, 100, ATK_PIERCE), 65.0f, 0.001f);
    T_FEQ(G_AttackDamageWithType(w.foe, w.unit, 100, ATK_MAGIC), 160.0f, 0.001f);
    T_FEQ(G_AttackDamageWithType(w.foe, w.unit, 100, ATK_SPELLS), 80.0f, 0.001f);
    T_FEQ(G_AttackDamageWithType(w.foe, w.unit, 100, ATK_NORMAL), 100.0f, 0.001f);
    dtk_end(&w);
}

/* A map's copy has its own shares; the old lookup went by the rawcode Aegr and its row. */
TEST(wc3_damage_taken, a_map_s_own_copy_has_its_own_shares) {
    static UnitAbilities_t const copy = { .abilList = "A0eg" };
    dtkWorld_t w = dtk_begin(&copy);
    T_FEQ(dtk_script(&w, 20, DTK_PIERCE, DTK_D_NORMAL, false), 5.0f, 0.001f);
    T_FEQ(dtk_script(&w, 20, DTK_SPELLS, DTK_D_NORMAL, false), 8.0f, 0.001f);
    unit_addstatus(w.unit, "A0df", 1);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_NORMAL, false), 2.5f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_SPELLS, DTK_D_NORMAL, false), 8.0f, 0.001f);
    dtk_end(&w);
}

/* A Footman with Defend up, Aegr and AIdd by script took 20.31 of 89.29: 0.5 x 0.65 x 0.7. */
TEST(wc3_damage_taken, defend_grace_and_the_shield_multiply) {
    static UnitAbilities_t const own = { .abilList = "Aegr" };
    dtkWorld_t w = dtk_begin(&own);
    T_ASSERT(G_ActorAddSkill(w.unit, MAKEFOURCC('A','I','d','d')));
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_MAGIC, false), 45.5f, 0.001f);
    unit_addstatus(w.unit, "Adef", 1);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_MAGIC, false), 22.75f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_MAGIC, true), 22.75f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_SPELLS, DTK_D_MAGIC, false), 80.0f, 0.001f);
    /* An arrow meets each once: attack_damage_type holds all of them, S_HumanAttackDamage no longer adds Defend's. */
    w.foe->unit_state->attack1.type = ATK_PIERCE;
    S_ResolveAttackHit(w.foe, w.unit, 100);
    T_FEQ(w.unit->health.value, 1000.0f - 22.75f, 0.01f);
    dtk_end(&w);
}

TEST(wc3_damage_taken, two_shields_count_twice_and_two_bracers_once) {
    static UnitAbilities_t const bag = { .abilList = "AInv" };
    dtkWorld_t w = dtk_begin(&bag);
    dtk_hold(w.unit, "arsh", 0);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_MAGIC, false), 70.0f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_SPELLS, DTK_D_MAGIC, false), 100.0f, 0.001f);
    dtk_hold(w.unit, "arsh", 1);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_MAGIC, false), 49.0f, 0.001f);
    dtk_hold(w.unit, "brac", 2);
    T_FEQ(dtk_script(&w, 100, DTK_SPELLS, DTK_D_MAGIC, false), 67.0f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_MAGIC, DTK_D_MAGIC, false), 200.0f, 0.001f);
    dtk_hold(w.unit, "brac", 3);
    T_FEQ(dtk_script(&w, 100, DTK_SPELLS, DTK_D_MAGIC, false), 67.0f, 0.001f);
    T_ASSERT(S_SpellDamage(w.unit, w.foe, 100));
    T_FEQ(w.unit->health.value, 933.0f, 0.001f);
    dtk_end(&w);
}

/* A Knight with Magic Defense on was spell-immune and took 33 % of ATTACK_TYPE_NORMAL; ours changed his speed only. */
TEST(wc3_damage_taken, magic_defense_is_spell_immunity) {
    static UnitAbilities_t const knight = { .abilList = "Amdf" };
    dtkWorld_t w = dtk_begin(&knight);
    T_ASSERT(!S_UnitSpellImmune(w.unit));
    T_FEQ(dtk_script(&w, 100, DTK_SPELLS, DTK_D_UNIVERSAL, false), 100.0f, 0.001f);
    unit_addstatus(w.unit, "Amdf", 1);
    T_ASSERT(S_UnitSpellImmune(w.unit));
    T_FEQ(dtk_script(&w, 100, DTK_SPELLS, DTK_D_UNIVERSAL, false), 33.0f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_UNIVERSAL, false), 100.0f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_MAGIC, false), 0.0f, 0.001f);
    T_ASSERT(!S_SpellDamage(w.unit, w.foe, 100));
    dtk_end(&w);
}

/* An Archer (Medium) took 0.65 of 1 and 0.98 of 1.5 piercing: the floor is 1 or what the share left, if less. */
TEST(wc3_damage_taken, the_floor_is_what_the_share_left) {
    static UnitAbilities_t const grace = { .abilList = "Aegr" };
    dtkWorld_t w = dtk_begin(&grace);
    w.unit->unit_state->defense_type = 1;
    T_FEQ(dtk_script(&w, 1.0f, DTK_PIERCE, DTK_D_NORMAL, false), 0.65f, 0.001f);
    T_FEQ(dtk_script(&w, 1.5f, DTK_PIERCE, DTK_D_NORMAL, false), 0.975f, 0.001f);
    T_FEQ(dtk_script(&w, 1.5f, DTK_MAGIC, DTK_D_NORMAL, false), 1.0f, 0.001f);
    T_FEQ(dtk_script(&w, 1.5f, DTK_SPELLS, DTK_D_NORMAL, false), 1.2f, 0.001f);
    dtk_end(&w);
}

/* A Mountain Giant with both (armor factor 0.6048) took 34.60 of 100, 1.00 of 14 and 3.15 of 20 piercing from an enemy:
 * 12 off first, then 65 %. From his own player he took the hit without the 12 off, and so of magical, universal and
 * enhanced damage: Hardened Skin is for an attack's normal damage. */
TEST(wc3_damage_taken, hardened_skin_comes_first_and_only_against_others_normal_damage) {
    static UnitAbilities_t const giant = { .abilList = "Assk,Aegr" };
    dtkWorld_t w = dtk_begin(&giant);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_NORMAL, true), 57.2f, 0.001f);
    T_FEQ(dtk_script(&w, 20, DTK_PIERCE, DTK_D_NORMAL, true), 5.2f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_MAGIC, true), 65.0f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_UNIVERSAL, true), 65.0f, 0.001f);
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_NORMAL, false), 65.0f, 0.001f);
    w.foe->s.player = w.unit->s.player;
    T_FEQ(dtk_script(&w, 100, DTK_PIERCE, DTK_D_NORMAL, true), 65.0f, 0.001f);
    dtk_end(&w);
}

/* 100-point Thunder Bolts at a shelled Archer and a shelled Paladin: three did nothing and the fourth dealt 80 and 70,
 * so the shell's 300 takes the bolt and not what the unit would have lost. Ours gave the Paladin 4.3 bolts. */
TEST(wc3_damage_taken, the_shell_absorbs_the_whole_spell) {
    static UnitAbilities_t const grace = { .abilList = "Aegr" };
    dtkWorld_t w = dtk_begin(&grace);
    heroabilitystatus_t *shell;
    T_ASSERT(unit_addtimedstatus(w.unit, "Bam2", 1, 60.0f));
    shell = unit_findstatus(w.unit, MAKEFOURCC('B','a','m','2'));
    T_ASSERT(shell);
    if (shell) shell->pool = 300.0f;
    FOR_LOOP(i, 3) {
        (void)S_SpellDamage(w.unit, w.foe, 100);
        T_FEQ(w.unit->health.value, 1000.0f, 0.001f);
    }
    T_ASSERT(S_SpellDamage(w.unit, w.foe, 100));
    T_FEQ(w.unit->health.value, 920.0f, 0.001f);
    dtk_end(&w);
}

/* Each bolt the shell ate raised the damage event with 0 as it landed, as a script's hit does; ours raised none. */
TEST(wc3_damage_taken, an_absorbed_spell_raises_the_event_with_zero) {
    dtkWorld_t w = dtk_begin(NULL);
    edict_t *unit = NULL;
    heroabilitystatus_t *shell;
    T_ASSERT(run_test_jass(
        "globals\n  integer n = 0\n  real sum = 0.0\nendglobals\n"
        "function dtk_hit takes nothing returns nothing\n"
        "  set n = n + 1\n  set sum = sum + GetEventDamage()\nendfunction\n"
        "function dtk_none takes nothing returns nothing\n"
        "  call BJassAssert(n == 0, \"no event yet\")\nendfunction\n"
        "function dtk_one takes nothing returns nothing\n"
        "  call BJassAssert(n == 1 and sum == 0.0, \"one event with 0\")\nendfunction\n"
        "function dtk_two takes nothing returns nothing\n"
        "  call BJassAssert(n == 2 and sum > 0.0, \"the second spell got through\")\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local unit u = CreateUnit(Player(1), 'hfoo', 256.0, 256.0, 0.0)\n"
        "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)\n"
        "  call TriggerAddAction(t, function dtk_hit)\nendfunction\n"));
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.origin.x == 256.0f) unit = &g_edicts[i];
    T_NOT_NULL(unit);
    if (unit) {
        unit->health.value = unit->health.max_value = 1000.0f;
        T_ASSERT(unit_addtimedstatus(unit, "Bam2", 1, 60.0f));
        if ((shell = unit_findstatus(unit, MAKEFOURCC('B','a','m','2')))) shell->pool = 100.0f;
        T_ASSERT(!S_SpellDamage(unit, w.foe, 0));
        T_ASSERT(check_jass("dtk_none"));
        T_ASSERT(!S_SpellDamage(unit, w.foe, 100));
        T_ASSERT(check_jass("dtk_one"));
        T_ASSERT(S_SpellDamage(unit, w.foe, 100));
        T_ASSERT(check_jass("dtk_two"));
    }
    dtk_end(&w);
}
#endif
