#ifdef BZ_TESTS

/* #1109. Both unit types carry Acpf. Only the ethereal one should use it on its ordinary two-second
 * turn. The inverse command is a separate reaction to a hit, even if the Walker has no mana. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define AIWF_SPIRIT MAKEFOURCC('o','s','p','m')
#define AIWF_SOLID MAKEFOURCC('o','s','p','w')
#define AIWF_CREEP PLAYER_NEUTRAL_AGGRESSIVE

static char const aiwf_data[] =
    "ID;PWXL;N;E\nB;X4;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Cool1\"\nC;X4;K\"Cost1\"\n"
    "C;X1;Y2;K\"Acpf\"\nC;X2;K\"Acpf\"\nC;X3;K30\nC;X4;K0\n"
    "C;X1;Y3;K\"Aetf\"\nC;X2;K\"Aetf\"\nC;X3;K30\nC;X4;K0\nE\n";
static char const aiwf_ui[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"ospm\"\nC;X2;K\"TestUI\\Models\\anim_projectile.mdx\"\n"
    "C;X1;Y3;K\"ospw\"\nC;X2;K\"TestUI\\Models\\anim_projectile.mdx\"\nE\n";
static UnitAbilities_t const aiwf_forms = { .abilList = "Acpf" };
static UnitWeapons_t const aiwf_weapon = { .attacksEnabled = 1 };

typedef struct { slkTestData_t *data, *ui, *old, *old_ui; } aiwfWorld_t;

static aiwfWorld_t aiwf_begin(void) {
    aiwfWorld_t w = { .data = parse_slk_string(aiwf_data), .ui = parse_slk_string(aiwf_ui) };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    w.old = G_SetSLKRows("AbilityData", w.data);
    w.old_ui = G_SetSLKRows("UnitUI", w.ui);
    T_ASSERT(G_TestPushAbilityConfig("[Acpf]\nOrder=corporealform\n[Aetf]\nOrder=uncorporealform\n"));
    return w;
}

static void aiwf_end(aiwfWorld_t w) {
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitUI", w.old_ui);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.ui);
    free_slk_rows(w.data);
}

static edict_t *aiwf_actor(uint32_t type, uint32_t owner, float x) {
    edict_t *u = alloc_test_unit(type, x, 0);
    u->s.player = owner;
    u->spawn_time = level.time;
    u->svflags |= SVF_MONSTER;
    u->stand = unit_stand;
    u->die = unit_die;
    u->think = monster_think;
    u->movetype = MOVETYPE_STEP;
    u->targtype = TARG_GROUND;
    u->collision = 32;
    u->health.value = u->health.max_value = 500;
    u->mana.value = 0;
    u->mana.max_value = 300;
    u->data.UnitAbilities = owner == 1 ? NULL : &aiwf_forms;
    u->runtime.acquisition_range = 600;
    gi.LinkEntity(u);
    u->stand(u);
    return u;
}

static void aiwf_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

TEST(wc3_ai_cast_walker, idle_without_a_corpse) {
    aiwfWorld_t w = aiwf_begin();
    edict_t *spirit = aiwf_actor(AIWF_SPIRIT, AIWF_CREEP, 0);
    edict_t *solid = aiwf_actor(AIWF_SOLID, AIWF_CREEP, 200);
    edict_t *human = aiwf_actor(AIWF_SPIRIT, 0, 2000);
    uint32_t orders = 0;
    solid->health.value = 80;
    aiwf_run(19);
    T_EQ(spirit->class_id, AIWF_SPIRIT);
    aiwf_run(5);
    T_EQ(spirit->class_id, AIWF_SOLID);
    /* A transform rebinds the unit, so check the order event that preceded it. */
    FOR_LOOP(i, level.events.write) {
        if (G_QueuedEvent(i)->edict == spirit && G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            G_QueuedEvent(i)->value == (int32_t)G_OrderId("corporealform")) orders++;
    }
    T_EQ(orders, 1);
    T_EQ(solid->class_id, AIWF_SOLID);
    T_EQ(human->class_id, AIWF_SPIRIT);
    aiwf_end(w);
}

TEST(wc3_ai_cast_walker, engaged_without_a_corpse) {
    aiwfWorld_t w = aiwf_begin();
    edict_t *spirit = aiwf_actor(AIWF_SPIRIT, AIWF_CREEP, 0);
    edict_t *foe = aiwf_actor(FS_SLKKey("hsor"), 1, 180);
    foe->data.UnitWeapons = &aiwf_weapon;
    foe->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_MAGIC, .weapon = WPN_NORMAL, .damageBase = 10,
        .cooldown = 6, .damagePoint = 0.3f, .range = 500, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    aiwf_run(15);
    T_EQ(S_UnitAttackTarget(foe), spirit);
    T_ASSERT(spirit->health.value < 500);
    T_EQ(spirit->class_id, AIWF_SPIRIT);
    aiwf_run(10);
    T_EQ(spirit->class_id, AIWF_SOLID);
    aiwf_end(w);
}

static void aiwf_hit(uint32_t owner, attackType_t type, int life, bool change) {
    aiwfWorld_t w = aiwf_begin();
    edict_t *solid = aiwf_actor(AIWF_SOLID, owner, 0);
    edict_t *foe = aiwf_actor(FS_SLKKey("hfoo"), 1, 180);
    foe->data.UnitWeapons = &aiwf_weapon;
    foe->unit_state->attack1.type = type;
    solid->health.value = life;
    T_Damage(solid, foe, 10);
    T_EQ(solid->class_id, change ? AIWF_SPIRIT : AIWF_SOLID);
    if (change) {
        T_EQ(G_GetIssuedOrderId(solid), G_OrderId("uncorporealform"));
        T_ASSERT(!S_SpellCooldownReady(solid, FS_SLKKey("Acpf")));
    }
    aiwf_end(w);
}

TEST(wc3_ai_cast_walker, a_physical_hit_checks_life_before_damage) {
    aiwf_hit(AIWF_CREEP, ATK_NORMAL, 100, true);
    aiwf_hit(AIWF_CREEP, ATK_PIERCE, 99, true);
    aiwf_hit(AIWF_CREEP, ATK_NORMAL, 101, false);
}

TEST(wc3_ai_cast_walker, magic_and_human_control_keep_the_walker_solid) {
    aiwf_hit(AIWF_CREEP, ATK_MAGIC, 100, false);
    aiwf_hit(0, ATK_NORMAL, 100, false);
}

#endif
