#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"
#include "t_utils.h"

/* Lost Temple #1916. The southern Berserker is already pursuing the camp's Town Hall target
 * when it looks round again (target-choice.md). The Barracks is 655 from its centre, but within 500 of its edge. */
static void camp_split(float hall, float bar, bool change) {
    static UnitBalance_t const hrow = { .collision = 176 }, brow = { .collision = 144 };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    edict_t *u = boulder_unit("nftb", PLAYER_NEUTRAL_AGGRESSIVE, 0);
    u->collision = 32;
    edict_t *a = boulder_unit("htow", 0, hall), *b = boulder_unit("hbar", 0, -bar);
    a->data.UnitBalance = &hrow;
    b->data.UnitBalance = &brow;
    a->collision = 192;
    b->collision = 128;
    a->s.flags |= EF_BUILDING;
    b->s.flags |= EF_BUILDING;
    a->targtype = b->targtype = TARG_STRUCTURE;
    gi.LinkEntity(a);
    gi.LinkEntity(b);
    u->unit_state->attack1.range = 500;
    u->unit_state->attack1.weapon = WPN_MISSILE;
    u->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_STRUCTURE;
    order_attack(u, a);
    G_CreepGuardAutoCombat(u);
    T_ASSERT(u->goalentity == a);
    level.time = u->orders->target_look;
    u->currentmove->think(u);
    T_ASSERT(u->goalentity == (change ? b : a));
}

TEST(wc3_camp_split, reachable_barracks) { camp_split(710, 582, true); }
TEST(wc3_camp_split, southern_guard) { camp_split(736, 655, true); }
TEST(wc3_camp_split, already_reaches_hall) { camp_split(640, 450, false); }
TEST(wc3_camp_split, beyond_scan) { camp_split(900, 720, false); }
#endif
