#ifdef BZ_TESTS
/*
 * t_spell_unit_reach.c - a spell reaches the unit it is aimed at from edge to edge (#3176).
 *
 * 1.29.2 (tools/parity/probes/spell-reach.j and load-events.j), casters that walk up from far away: Storm Bolt (600) left
 * from 663 between the centres at a Footman and 680 at a Kodo Beast, Sleep (800) from 858, and a Kodo Beast swallowed a
 * Footman (100) from 174. Every one is the range and both collisions, less a step. A point is reached from the caster's
 * centre: Blizzard and Flame Strike (800) from 798 and 797. Ours counted between the centres for all of them.
 */
#include "t_utils.h"

#define SUR_WALK 25 // frames; the longest walk below is 2.2 s

static char const sur_rows[] =
    "ID;PWXL;N;E\nB;X7;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\nC;X7;K\"Cool1\"\n"
    "C;X1;Y2;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic\"\nC;X5;K600\nC;X6;K100\nC;X7;K9\n"
    "C;X1;Y3;K\"Aclf\"\nC;X2;K\"Aclf\"\nC;X3;K1\nC;X4;K\"vuln,invu,structure\"\nC;X5;K600\nC;X7;K9\n"
    "C;X1;Y4;K\"Adev\"\nC;X2;K\"Adev\"\nC;X3;K1\nC;X4;K\"ground,nonhero,enemy,organic,neutral\"\nC;X5;K100\nC;X6;K5\nC;X7;K9\n"
    "C;X1;Y5;K\"Advc\"\nC;X2;K\"Advc\"\nC;X3;K1\nC;X6;K1\n"
    "E\n";
static char const sur_profile[] = "[AHtb]\nOrder=thunderbolt\n[Aclf]\nOrder=cloudoffog\n[Adev]\nOrder=devour\n";

static edict_t *sur_unit(uint32_t player, float x, float collision) {
    static UnitAbilities_t const spells = { .abilList = "AHtb,Aclf,Adev,Advc" };
    static UnitWeapons_t const unarmed = { .attacksEnabled = 0 };
    static UnitData_t const quick = { .race = "human" };
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->spawn_time = G_Time(), unit->svflags |= SVF_MONSTER, unit->s.player = player, unit->targtype = TARG_GROUND;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think, unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f, unit->collision = collision, unit->runtime.acquisition_range = 0.0f;
    unit->health.value = unit->health.max_value = 500, unit->mana.value = unit->mana.max_value = 500;
    unit->data.UnitWeapons = &unarmed, unit->data.UnitData = &quick;
    if (!player) unit->data.UnitAbilities = &spells;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

/* How far the caster walked before the spell at a unit (or at its place) `gap` away began, or -1 when it never did. */
static float sur_walked(cstring_t order, float gap, vec2_t collisions, bool at_point) {
    slkTestData_t *rows = parse_slk_string(sur_rows), *old;
    edict_t *caster, *foe;
    float walked = -1.0f;
    uint32_t code = at_point ? MAKEFOURCC('A','c','l','f') : *order == 'd' ? MAKEFOURCC('A','d','e','v') : MAKEFOURCC('A','H','t','b');
    reset_entities(), setup_test_world(), level.time = 1000;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(sur_profile));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    caster = sur_unit(0, 0, collisions.x), foe = sur_unit(1, gap, collisions.y);
    T_ASSERT(at_point ? unit_issueorder(caster, order, &foe->s.origin2) : unit_issuetargetorder(caster, order, foe));
    FOR_LOOP(i, SUR_WALK) {
        if (!S_SpellCooldownReady(caster, code)) { walked = caster->s.origin.x; break; }
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
    }
    G_TestPopAbilityConfig();
    reset_entities(), setup_test_world();
    G_SetSLKRows("AbilityData", old), free_slk_rows(rows);
    return walked;
}

TEST(wc3_spell_unit_reach, a_unit_is_reached_from_edge_to_edge) {
    vec2_t const footman = { 32.0f, 31.0f }, kodo = { 32.0f, 48.0f }, eaten = { 48.0f, 31.0f };
    T_FEQ(sur_walked("thunderbolt", 662.0f, footman, false), 0.0f, 0.01f);
    T_FEQ(sur_walked("thunderbolt", 679.0f, kodo, false), 0.0f, 0.01f);
    T_FEQ(sur_walked("devour", 178.0f, eaten, false), 0.0f, 0.01f);
    /* Past it, only as far as it takes, a step of 27 at the most. */
    float const walked = sur_walked("thunderbolt", 700.0f, footman, false);
    T_ASSERT(walked >= 36.0f && walked <= 65.0f);
}

TEST(wc3_spell_unit_reach, a_point_is_reached_from_the_casters_centre) {
    vec2_t const footman = { 32.0f, 31.0f };
    T_FEQ(sur_walked("cloudoffog", 599.0f, footman, true), 0.0f, 0.01f);
    float const walked = sur_walked("cloudoffog", 662.0f, footman, true);
    T_ASSERT(walked >= 61.0f && walked <= 90.0f);
}
#endif
