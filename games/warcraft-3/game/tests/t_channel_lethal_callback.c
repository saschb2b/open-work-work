#ifdef BZ_TESTS
#include "t_utils.h"
#include "t_channel_clock.h"

static char const clc_rows[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\n"
    "C;X5;K\"Area1\"\nC;X6;K\"Dur1\"\nC;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\n"
    "C;X9;K\"DataB1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"levels\"\n"
    "C;Y2;X1;K\"AUdd\"\nC;X2;K\"AUdd\"\nC;X3;K\"air,ground,structure,ward\"\nC;X4;K1000\n"
    "C;X5;K300\nC;X6;K35\nC;X7;K35\nC;X8;K0.04\nC;X9;K1\nC;X10;K\"BUdd\"\nC;X11;K1\n"
    "C;Y3;X1;K\"AEsf\"\nC;X2;K\"AEsf\"\nC;X3;K\"air,ground,enemy,structure\"\n"
    "C;X5;K1000\nC;X6;K45\nC;X7;K45\nC;X8;K50\nC;X9;K1.5\nC;X11;K1\nE\n";

static void clc_cast(bool starfall) {
    static UnitAbilities_t const abilities = { .abilList = "AEsf,AUdd" };
    edict_t *caster = NULL, *first = NULL, *second = NULL;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(clc_rows), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(
        "function Interrupt takes nothing returns nothing\n call KillUnit(GetEventDamageSource())\nendfunction\n"
        "function main takes nothing returns nothing\n local trigger t = CreateTrigger()\n"
        " local unit a = CreateUnit(Player(1), 'hfoo', 100, 0, 0)\n"
        " call SetUnitUserData(a, 11)\n"
        " call SetUnitUserData(CreateUnit(Player(1), 'hfoo', -100, 0, 0), 12)\n"
        " call SetUnitUserData(CreateUnit(Player(0), 'hfoo', 0, 0, 0), 13)\n"
        " call TriggerRegisterUnitEvent(t, a, EVENT_UNIT_DAMAGED)\n"
        " call TriggerAddAction(t, function Interrupt)\nendfunction\n"));
    FILTER_EDICTS(u, u->inuse && u->user_data == 11) first = u;
    FILTER_EDICTS(u, u->inuse && u->user_data == 12) second = u;
    FILTER_EDICTS(u, u->inuse && u->user_data == 13) caster = u;
    T_ASSERT(first && second && caster);
    if (first && second && caster) {
        caster->data.UnitAbilities = &abilities;
        caster->mana.value = caster->mana.max_value = 500;
        first->health.value = first->health.max_value = 500;
        second->health.value = second->health.max_value = 500;
        first->targtype = second->targtype = TARG_GROUND;
        G_SeedRandom(846); /* The registered Footman gets the earlier deadline. */
        T_ASSERT(starfall ? S_CastNoTargetSpell(caster, FS_SLKKey("AEsf")) :
                           S_CastPointTargetSpell(caster, FS_SLKKey("AUdd"), &(vec2_t){ 0, 0 }));
        T_ASSERT(!M_IsDead(caster));
        channel_test_ticks(35);
        T_ASSERT(M_IsDead(caster));
        T_FEQ(first->health.value, starfall ? 450 : 480, 0.001f);
        T_FEQ(second->health.value, 500, 0.001f);
        T_ASSERT(!S_UnitHasStatus(second, FS_SLKKey("BUdd")));
    }
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_channel_interrupt, starfall) { clc_cast(true); }
TEST(wc3_channel_interrupt, death_and_decay) { clc_cast(false); }
#endif
