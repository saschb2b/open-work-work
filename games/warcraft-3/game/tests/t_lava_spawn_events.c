#ifdef BZ_TESTS
#include "t_utils.h"

#define LSE_LAVA MAKEFOURCC('A', 'N', 'l', 'm')
#define LSE_WATER MAKEFOURCC('A', 'H', 'w', 'e')

static char const lse_abilities[] =
    "ID;PWXL;N;EBB;Y3;X12\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Dur1\"\n"
    "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"DataC1\"\nC;Y1;X8;K\"DataD1\"\n"
    "C;Y1;X9;K\"DataE1\"\nC;Y1;X10;K\"DataF1\"\nC;Y1;X11;K\"UnitID1\"\nC;Y1;X12;K\"BuffID1\"\n"
    "C;Y2;X1;K\"ANlm\"\nC;Y2;X2;K\"ANlm\"\nC;Y2;X3;K1\nC;Y2;X4;K30\n"
    "C;Y2;X5;K1\nC;Y2;X6;K2\nC;Y2;X7;K3\nC;Y2;X8;K0.25\nC;Y2;X9;K8\nC;Y2;X10;K2\n"
    "C;Y2;X11;K\"hfoo\"\nC;Y2;X12;K\"BNlm\"\n"
    "C;Y3;X1;K\"AHwe\"\nC;Y3;X2;K\"AHwe\"\nC;Y3;X3;K1\nC;Y3;X4;K30\n"
    "C;Y3;X5;K1\nC;Y3;X11;K\"hfoo\"\nE\n";

static void lse_cast(edict_t *caster, uint32_t code) {
    abilityitem_t item = S_AbilityItem(code);
    spellTarget_t target = MAKE(spellTarget_t, .type = SPELL_TARGET_NONE);
    T_ASSERT(S_AbilityMessage(caster, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &target)));
}

static uint32_t lse_count_events(uint32_t from, EVENTTYPE type, edict_t const *caster, uint32_t code) {
    uint32_t count = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->type != type) continue;
        T_EQ(event->edict, caster);
        T_ASSERT(event->source && !M_IsDead(event->source) && event->source->owner == caster &&
                 event->source->summon_ability == code);
        count++;
    }
    return count;
}

static uint32_t lse_spawn_group(edict_t *caster, edict_t **summons, uint32_t capacity) {
    uint32_t count = 0;
    FILTER_EDICTS(unit, unit->inuse && unit->owner == caster && unit->summon_ability == LSE_LAVA) {
        if (count < capacity) summons[count] = unit;
        count++;
    }
    return count;
}

static edict_t *lse_split_after_hits(edict_t *parent) {
    FOR_LOOP(i, 2) S_LavaSpawnAttackHit(parent);
    T_ASSERT(!S_LavaSpawnIsSplitting(parent));
    S_LavaSpawnAttackHit(parent);
    FILTER_EDICTS(marker, marker->inuse && marker->owner == parent && marker->think == lava_spawn_split_think) {
        T_EQ(marker->freetime, G_Time() + 2000u);
        return marker;
    }
    T_ASSERT(false);
    return NULL;
}

TEST(wc3_lava_spawn_events, casts_publish_summon_and_splits_keep_the_event_count) {
    static char const ui_slk[] =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"scale\"\nC;Y1;X3;K\"file\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K1\nC;Y2;X3;K\"TestUI\\\\Models\\\\anim_pulse.mdx\"\nE\n";
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(lse_abilities), *old = G_SetSLKRows("AbilityData", rows);
    slkTestData_t *ui = parse_slk_string(ui_slk), *old_ui = G_SetSLKRows("UnitUI", ui);
    edict_t *firelord = alloc_test_unit(FS_SLKKey("Nfir"), 256, 256);
    edict_t *archmage = alloc_test_unit(FS_SLKKey("Hamg"), 384, 512);
    edict_t *summons[2] = {0};
    uint32_t const capacity = sizeof(summons) / sizeof(summons[0]);
    firelord->s.player = archmage->s.player = 0;

    uint32_t from = level.events.write;
    lse_cast(archmage, LSE_WATER);
    T_EQ(lse_count_events(from, EVENT_PLAYER_UNIT_SUMMON, archmage, LSE_WATER), 1);
    T_EQ(lse_count_events(from, EVENT_UNIT_SUMMON, archmage, LSE_WATER), 1);
    from = level.events.write;
    lse_cast(firelord, LSE_LAVA);
    T_EQ(lse_count_events(from, EVENT_PLAYER_UNIT_SUMMON, firelord, LSE_LAVA), 1);
    T_EQ(lse_count_events(from, EVENT_UNIT_SUMMON, firelord, LSE_LAVA), 1);

    from = level.events.write;
    uint32_t count = lse_spawn_group(firelord, summons, capacity);
    T_EQ(count, 1);
    FOR_LOOP(wave, 2) {
        if (count != (1u << wave)) break;
        edict_t *markers[2] = {0};
        FOR_LOOP(i, count) markers[i] = lse_split_after_hits(summons[i]);
        level.time += 1999;
        FOR_LOOP(i, count) if (markers[i]) lava_spawn_split_think(markers[i]);
        T_EQ(lse_spawn_group(firelord, summons, capacity), count);
        level.time++;
        FOR_LOOP(i, count) if (markers[i]) lava_spawn_split_think(markers[i]);
        count = lse_spawn_group(firelord, summons, capacity);
        T_EQ(count, 2u << wave);
    }
    T_EQ(lse_count_events(from, EVENT_PLAYER_UNIT_SUMMON, firelord, LSE_LAVA), 0);
    T_EQ(lse_count_events(from, EVENT_UNIT_SUMMON, firelord, LSE_LAVA), 0);

    G_SetSLKRows("AbilityData", old);
    G_SetSLKRows("UnitUI", old_ui);
    free_slk_rows(rows);
    free_slk_rows(ui);
}
#endif
