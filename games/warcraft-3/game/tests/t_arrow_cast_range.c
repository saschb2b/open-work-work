#ifdef BZ_TESTS
/*
 * t_arrow_cast_range.c - the range an arrow ordered at a unit is shot from (#1445).
 *
 * 1.29.2 shoots an arrow ordered at a unit from its ability's Rng, not from the weapon's range
 * (tools/parity/probes/arrow-cast-range.j): a Priestess of the Moon with Searing Arrows level 2 (Rng2 700, weapon
 * range 600) shot a Footman 715 away without a step, and a Dark Ranger with Black Arrow level 2 walked only to 761
 * away. The engine walked both into the weapon's 600. Here the weapon reaches 600 and the arrow's Rng1 700, both edge
 * to edge (the archer's and the Footman's 16 collision).
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define ACR_EDGE 32.0f // world units; the archer's and the Footman's collision together, center to edge to edge
#define ACR_FRAMES 30 // frames; 3 s, time to walk 150 at 270 a second and shoot
#define ACR_STEP 30.0f // world units; more than a frame's walk at 270 a second, the slack a stop is measured with

static char const acr_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X7;K\"Rng1\"\n"
    "C;X1;Y2;K\"AHfa\"\nC;X2;K\"AHfa\"\nC;X3;K1\nC;X4;K7\nC;X5;K20\nC;X6;K\"enemy,ground,organic\"\nC;X7;K700\n"
    "E\n";

static char const acr_profile[] = "[AHfa]\nOrder=flamingarrows\nUnorder=unflamingarrows\n";

typedef struct { slkTestData_t *rows, *old; edict_t *archer, *foe; } acrWorld_t;

/* Player 0's idle archer with Searing Arrows facing player 1's paused Footman `edge` away, edge to edge. */
static acrWorld_t acr_begin(float edge) {
    static UnitAbilities_t none = { .abilList = "" };
    acrWorld_t w = { parse_slk_string(acr_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(acr_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('h','r','i','f'), 0, -(edge + ACR_EDGE) * i);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f; unit->collision = 16.0f;
        unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1500.0f);
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w.foe : &w.archer) = unit;
    }
    w.archer->s.angle = -M_PI / 2;
    w.foe->unit_state->attack1.type = ATK_NONE;
    w.archer->data.UnitAbilities = &none;
    w.archer->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','f','a'), .level = 1);
    w.archer->mana.value = w.archer->mana.max_value = 500;
    return w;
}

static void acr_end(acrWorld_t *w) {
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* Order the arrow and run until its CHANNEL: the edge-to-edge distance the archer shot from, -1 if it never did. */
static float acr_shoot(acrWorld_t *w) {
    uint32_t seen = level.events.write;
    T_ASSERT(unit_issuetargetorder(w->archer, "flamingarrowstarg", w->foe));
    FOR_LOOP(f, ACR_FRAMES + 1) {
        if (f) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *e = G_QueuedEvent(seen);
            if (e->type == EVENT_PLAYER_UNIT_SPELL_CHANNEL && e->edict == w->archer)
                return Vector2_distance(&w->archer->s.origin2, &w->foe->s.origin2) - ACR_EDGE;
        }
    }
    return -1.0f;
}

/* 650 away, past the weapon's 600 and inside the arrow's 700: shot from where the archer stands. */
TEST(wc3_arrow_cast_range, an_arrow_inside_its_rng_is_shot_without_a_step) {
    acrWorld_t w = acr_begin(650.0f);
    T_FEQ(acr_shoot(&w), 650.0f, 0.5f);
    acr_end(&w);
}

/* 800 away, past both: the archer walks until the arrow's 700 reaches, not the weapon's 600. */
TEST(wc3_arrow_cast_range, an_arrow_past_its_rng_walks_only_into_it) {
    acrWorld_t w = acr_begin(800.0f);
    float const shot = acr_shoot(&w);
    T_ASSERT(shot <= 700.0f && shot > 700.0f - ACR_STEP);
    acr_end(&w);
}

/* With no arrow armed the weapon's own 600 holds: a plain Attack 650 away walks in. */
TEST(wc3_arrow_cast_range, a_plain_attack_keeps_the_weapons_range) {
    acrWorld_t w = acr_begin(650.0f);
    T_EQ(S_ArrowCastRange(w.archer), 0.0f);
    T_ASSERT(unit_issuetargetorder(w.archer, "attack", w.foe));
    FOR_LOOP(f, 5) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_ASSERT(Vector2_distance(&w.archer->s.origin2, &w.foe->s.origin2) - ACR_EDGE < 650.0f - 1.0f);
    acr_end(&w);
}
#endif
