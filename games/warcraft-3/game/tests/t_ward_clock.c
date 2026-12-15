#ifdef BZ_TESTS
#include "t_utils.h"

/* #2172: four already-facing Witch Doctors ordered 25 ms apart stay 25 ms apart at EFFECT. */
TEST(wc3_ward_clock, cast_point_starts_at_the_order) {
    static char const data[] =
        "ID;PWXL;N;E\nB;X6;Y2;D0\n"
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"UnitID1\"\n"
        "C;Y2;X1;K\"Ahwd\"\nC;X2;K\"Ahwd\"\nC;X3;K1\nC;X4;K73\nC;X5;K500\nC;X6;K\"ohwd\"\nE\n";
    UnitWeapons_t weapons = { .castPoint = 0.35f, .castBackSwing = 0.8f };
    UnitAbilities_t abilities = { .abilList = "Ahwd" };
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *docs[4];
    FOR_LOOP(i, 4) {
        level.time = i ? 1100 : 1000;
        edict_t *doc = docs[i] = alloc_test_unit(FS_SLKKey("odoc"), 0, i * 300);
        doc->data.UnitWeapons = &weapons;
        doc->data.UnitAbilities = &abilities;
        doc->svflags |= SVF_MONSTER;
        doc->health.value = doc->health.max_value = 500;
        doc->stand = unit_stand;
        unit_stand(doc);
        doc->mana.value = doc->mana.max_value = 200;
        level.timer_at = 1000 + i * 25;
        vec2_t point = { 200, i * 300 };
        T_ASSERT(S_CastPointTargetSpell(doc, FS_SLKKey("Ahwd"), &point));
        level.timer_at = 0;
        FILTER_EDICTS(e, e->inuse && e->think == S_SpellTargetApproachThink && e->owner == doc)
            T_EQ(G_GetChannel(e)->phase_end, 1350u + i * 25);
    }
    level.time = 1400;
    G_RunTimers();
    FOR_LOOP(i, 4) T_EQ(docs[i]->mana.value, i < 2 ? 127 : 200);
    G_RunEntities();
    T_EQ(docs[2]->mana.value, 127);
    T_EQ(docs[3]->mana.value, 200);
    level.time = 1500;
    G_RunTimers();
    T_EQ(docs[3]->mana.value, 127);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
