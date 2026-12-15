#ifdef BZ_TESTS
#include "t_utils.h"

bool check_jass(cstring_t func);

static char const sht_rows[] =
    "ID;PWXL;N;E\nB;X13;Y4;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Dur1\"\nC;X5;K\"Rng1\"\n"
    "C;X6;K\"Area1\"\nC;X7;K\"DataA1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"DataB1\"\nC;X10;K\"levels\"\n"
    "C;X11;K\"DataC1\"\nC;X12;K\"DataD1\"\nC;X13;K\"UnitID1\"\n"
    "C;Y2;X1;K\"AUim\"\nC;X2;K\"AUim\"\nC;X3;K\"ground,enemy\"\nC;X4;K2\nC;X5;K700\n"
    "C;X6;K250\nC;X7;K600\nC;X8;K\"BUim\"\nC;X9;K0.3\nC;X10;K1\nC;X11;K75\nC;X12;K1\n"
    "C;Y3;X1;K\"AUin\"\nC;X2;K\"AUin\"\nC;X4;K3\nC;X6;K250\nC;X7;K50\nC;X10;K1\nC;X11;K1\nC;X13;K\"hfoo\"\n"
    "C;Y4;X1;K\"ANpi\"\nC;X2;K\"ANpi\"\nC;X6;K180\nC;X7;K10\nC;X10;K1\nE\n";

static char const sht_script[] =
    "globals\n unit victim\n unit source\n timer clock\n integer hits = 0\n integer array at\n"
    " real array amount\n boolean valid = true\n boolean remove = false\n real life\nendglobals\n"
    "function hit takes nothing returns nothing\n"
    " set hits = hits + 1\n set at[hits] = R2I(TimerGetElapsed(clock)*1000.0 + 0.5)\n"
    " set amount[hits] = GetEventDamage()\n"
    " if hits == 1 then\n set source = GetEventDamageSource()\n endif\n"
    " set valid = valid and source == GetEventDamageSource() and source != null\n"
    " if GetEventDamage() == 0.0 then\n"
    " set valid = valid and GetUnitAbilityLevel(victim, 'BUim') == 0\n endif\n"
    " if remove and (amount[hits] == 0 or amount[hits] == 50) then\n call RemoveUnit(source)\n endif\nendfunction\n"
    "function arm takes nothing returns nothing\n set remove = true\nendfunction\n"
    "function removed takes nothing returns nothing\n"
    " call BJassAssert((amount[1] == 75 and hits == 2) or (amount[1] == 50 and hits == 1), \"extra hit\")\nendfunction\n"
    "function sample takes nothing returns nothing\n set life = GetWidgetLife(victim)\nendfunction\n"
    "function main takes nothing returns nothing\n local trigger t = CreateTrigger()\n"
    " set victim = CreateUnit(Player(1), 'hfoo', 100, 0, 0)\n"
    " call TriggerRegisterUnitEvent(t, victim, EVENT_UNIT_DAMAGED)\n call TriggerAddAction(t, function hit)\n"
    " set clock = CreateTimer()\n call TimerStart(clock, 5.0, false, null)\n"
    " call TimerStart(CreateTimer(), 1.05, false, function sample)\nendfunction\n"
    "function impale takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 3 and amount[1] == 75 and at[1] == 1000, \"landing\")\n"
    " call BJassAssert(amount[2] == 0 and at[2] == 3000 and amount[3] == 0 and at[3] == 3020, \"zeros\")\nendfunction\n"
    "function inferno takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 2 and amount[1] == 50 and amount[2] == 10, \"hits\")\n"
    " call BJassAssert(at[1] == 1000 and at[2] == 1010, \"pulse\")\nendfunction\n"
    "function regen takes nothing returns nothing\n"
    " call BJassAssert(R2S(life) == \"360.012\", \"life\")\nendfunction\n";

static void sht_run(bool impale, bool remove_source) {
    UnitAbilities_t spells = { .abilList = "AUim" }, passive = { .abilList = "ANpi" };
    UnitBalance_t balance = { .healthRegenType = "always", .healthRegen = 0.25f };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    T_ASSERT(run_test_jass(sht_script));
    if (remove_source) T_ASSERT(check_jass("arm"));
    slkTestData_t *rows = parse_slk_string(sht_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = alloc_test_unit(FS_SLKKey("Ucrl"), 0, 0);
    caster->s.player = 0;
    caster->svflags |= SVF_MONSTER;
    caster->health.value = caster->health.max_value = 500;
    caster->data.UnitAbilities = &spells;
    FILTER_EDICTS(u, u->inuse && u->class_id == FS_SLKKey("hfoo")) {
        u->targtype = TARG_GROUND;
        u->data.UnitBalance = &balance;
        u->health.value = u->health.max_value = 420;
    }
    if (impale) {
        T_ASSERT(S_CastPointTargetSpell(caster, FS_SLKKey("AUim"), &(vec2_t){ 600, 0 }));
    } else {
        S_InfernoLand(caster, FS_SLKKey("AUin"), 1, &(vec2_t){ 100, 0 });
        FILTER_EDICTS(u, u->inuse && u->summon_ability == FS_SLKKey("AUin")) u->data.UnitAbilities = &passive;
    }
    while (level.time < (impale ? 4100u : 2100u)) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
    }
    T_ASSERT(check_jass(remove_source ? "removed" : impale ? "impale" : "inferno"));
    if (!impale && !remove_source) T_ASSERT(check_jass("regen"));
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_spell_hits, impale) { sht_run(true, false); }
TEST(wc3_spell_hits, inferno) { sht_run(false, false); }
TEST(wc3_spell_hits, remove_lord_at_expiry) { sht_run(true, true); }
TEST(wc3_spell_hits, remove_infernal_in_blast) { sht_run(false, true); }
#endif
