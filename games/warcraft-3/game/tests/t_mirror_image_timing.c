#ifdef BZ_TESTS

/* Mirror Image's cast ends at its effect and the images land later (issue #1376). Retail 1.29.2 (build/retail/mirror.j,
 * three Blademasters at levels 1 to 3 ordered by script from standing): EFFECT and ENDCAST at the end of the castpt, no
 * FINISH, no current order after it; the Blademaster hidden from then on; each image's SUMMON 0.5 s after the effect
 * (DataD) or later the farther it landed, as its missile flies out at the profile's Missilespeed (1000); the
 * Blademaster shown again at its own spot about 0.68 s after the effect and issued `stop`. The engine held the
 * castbsw, fired FINISH, made the images at the effect and never hid the hero. */

#include "t_utils.h"

#define MIT_START 1000u // milliseconds; level.time when the test orders
#define MIT_POINT 0.3f // seconds; the caster's castpt, as the Blademaster's
#define MIT_SWING 0.7f // seconds; the caster's castbsw, which retail did not hold
#define MIT_DELAY 500u // milliseconds; DataD, stock AOmi's 0.5 s before any image lands
#define MIT_SPEED 1000.0f // distance per second; stock AOmi's profile Missilespeed

/* Stock AOmi as 1.29.2's AbilityData.slk has it, with DataA images that deal no damage and take double. */
static char const mit_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\nC;X12;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AOmi\"\nC;X2;K\"AOmi\"\nC;X3;K1\nC;X4;K100\nC;X5;K3\nC;X6;K60\nC;X7;K60\nC;X8;K%u\nC;X9;K0\n"
    "C;X10;K2\nC;X11;K0.5\nC;X12;K\"BOmi\"\nE\n";
static char const mit_profile[] =
    "[AOmi]\nOrder=mirrorimage\nMissilespeed=1000\nMissileart=TestUI\\Models\\anim_pulse.mdx\n";

typedef struct { slkTestData_t *rows, *old; UnitData_t data; } mitFix_t;

static void mit_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_RunDeferredFrees(); /* the illusion on the Blademaster's own spot goes with the frame (#3080) */
    }
}

/* How many of `type` concern `unit` since queue index `from`; `value` filters on the event's value when non-zero. */
static uint32_t mit_count(edict_t const *unit, uint32_t from, EVENTTYPE type, uint32_t value) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        n += evt->edict == unit && evt->type == type && (!value || evt->value == value);
    }
    return n;
}

static bool mit_is_image(edict_t const *unit, edict_t const *caster) {
    return unit->inuse && (unit->aiflags & AI_ILLUSION) && unit->owner == caster;
}

/* An image that landed: the ones made at DataD wait hidden for their missiles (#3080). */
static bool mit_landed(edict_t const *unit, edict_t const *caster) {
    return mit_is_image(unit, caster) && !(unit->s.renderfx & RF_HIDDEN);
}

static uint32_t mit_images(edict_t const *caster) {
    uint32_t n = 0;
    FILTER_EDICTS(u, mit_landed(u, caster)) n++;
    return n;
}

static edict_t *mit_begin(mitFix_t *fix, uint32_t images) {
    char abilities[sizeof(mit_abilities)];
    edict_t *caster;

    reset_entities(); setup_test_world(); level.time = MIT_START;
    snprintf(abilities, sizeof(abilities), mit_abilities, images);
    fix->rows = parse_slk_string(abilities), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(mit_profile));
    caster = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    caster->spawn_time = G_Time(); caster->svflags |= SVF_MONSTER; caster->s.player = 0; caster->targtype = TARG_GROUND;
    caster->stand = unit_stand; caster->die = unit_die; unit_stand(caster);
    caster->s.origin.z = CM_GetHeightAtPoint(0, 0); /* on the ground, as in a map: the missiles fly level from it */
    caster->health.value = caster->health.max_value = 700;
    caster->mana.value = caster->mana.max_value = 500;
    fix->data = *caster->data.UnitData, fix->data.castPoint = MIT_POINT, fix->data.castBackSwing = MIT_SWING;
    caster->data.UnitData = &fix->data;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','O','m','i'), .level = 1);
    return caster;
}

static void mit_end(mitFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows);
}

TEST(wc3_mirror_image_timing, the_cast_ends_at_the_effect_and_the_images_land_after_data_d) {
    mitFix_t fix;
    edict_t *caster = mit_begin(&fix, 2), *landed[2] = { NULL };
    uint32_t const from = level.events.write, stop = G_OrderId("stop");
    uint32_t effect = 0, at[2] = { 0 }, shown = 0, n = 0;
    vec2_t const origin = caster->s.origin2;

    T_ASSERT(unit_issueimmediateorder(caster, "mirrorimage"));
    while (!effect && G_Time() < MIT_START + 2000) {
        mit_run(1);
        if (mit_count(caster, from, EVENT_PLAYER_UNIT_SPELL_EFFECT, 0)) effect = G_Time();
    }
    T_ASSERT(effect);
    T_EQ(mit_count(caster, from, EVENT_PLAYER_UNIT_SPELL_ENDCAST, 0), 1u); /* at the effect, no castbsw */
    T_EQ(mit_count(caster, from, EVENT_PLAYER_UNIT_SPELL_FINISH, 0), 0u);
    T_EQ(G_GetCurrentOrderId(caster), 0u);
    T_ASSERT(!S_SpellIsCasting(caster));
    T_ASSERT(caster->s.renderfx & RF_HIDDEN);
    T_EQ(mit_images(caster), 0u);
    while (G_Time() < effect + 1000) {
        mit_run(1);
        FILTER_EDICTS(u, n < 2 && mit_landed(u, caster) && u != landed[0]) landed[n] = u, at[n++] = G_Time();
        if (!shown && !(caster->s.renderfx & RF_HIDDEN)) shown = G_Time();
    }
    T_EQ(mit_images(caster), 2u);
    T_EQ(n, 2u);
    T_EQ(mit_count(caster, from, EVENT_PLAYER_UNIT_SUMMON, 0), 3u); /* two images, and the hero's with no unit */
    /* Each landed when its missile, flying from the hero at Missilespeed after DataD, reached it, to the frame. */
    FOR_LOOP(i, n) {
        float const flight = Vector2_distance(&origin, &landed[i]->s.origin2) / MIT_SPEED * 1000.0f;
        T_ASSERT(at[i] + FRAMETIME >= effect + MIT_DELAY + (uint32_t)flight);
        T_ASSERT(at[i] < effect + MIT_DELAY + (uint32_t)flight + FRAMETIME);
    }
    /* No two of the three share a spot: each lands where the ones before it left room. */
    FILTER_EDICTS(a, a == caster || mit_is_image(a, caster))
        FILTER_EDICTS(b, b > a && (b == caster || mit_is_image(b, caster)))
            T_ASSERT(Vector2_distance(&a->s.origin2, &b->s.origin2) >= 16.0f);
    T_ASSERT(shown >= effect + MIT_DELAY);
    T_ASSERT(!G_UnitHasFlag(caster, UNIT_FLAG_PAUSED));
    T_EQ(mit_count(caster, from, EVENT_PLAYER_UNIT_ISSUED_ORDER, stop), 1u);
    /* Its triggers read the stop, which is over once they ran, as any stop (#3293). No script runs here, so call it. */
    T_EQ(G_GetCurrentOrderId(caster), stop);
    G_IssuedOrderEventRan(caster, stop);
    T_EQ(G_GetCurrentOrderId(caster), 0u);
    T_EQ(mit_count(caster, from, EVENT_PLAYER_UNIT_SPELL_ENDCAST, 0), 1u);
    T_EQ(mit_count(caster, from, EVENT_PLAYER_UNIT_SPELL_FINISH, 0), 0u);
    mit_end(&fix);
}

/* Issue #1483. Retail 1.29.2 (build/retail/mirror2.j and mirror3.j) put the images and the hero on a circle of 128
 * around a centre 32 west and 64 south of where the hero stood, each in the middle of its 32-unit cell (on the edge of two
 * the one towards the hero); the missiles flew there with their Missileart; the hero's `stop` came with a SUMMON naming no
 * unit. The engine put them on a ring round the hero, drew no missile and fired no such SUMMON. */
TEST(wc3_mirror_image_timing, images_land_on_retails_circle_after_visible_missiles) {
    static vec2_t const spots[3] = { { -16, 48 }, { -144, -112 }, { 80, -112 } }; /* angles 90, 210 and 330 */
    mitFix_t fix;
    edict_t *caster = mit_begin(&fix, 2);
    uint32_t const from = level.events.write;
    uint32_t effect = 0, flying = 0, found = 0, nulls = 0;
    int32_t stop_at = -1, null_at = -1;
    vec2_t const min = CM_GetWorldBounds().min;

    T_EQ(fmodf(min.x, 32.0f), 0.0f); /* cell centres at 16 + 32k, as the spots below assume */
    T_EQ(fmodf(min.y, 32.0f), 0.0f);
    T_ASSERT(unit_issueimmediateorder(caster, "mirrorimage"));
    while (!effect && G_Time() < MIT_START + 2000) {
        mit_run(1);
        if (mit_count(caster, from, EVENT_PLAYER_UNIT_SPELL_EFFECT, 0)) effect = G_Time();
    }
    mit_run(MIT_DELAY / FRAMETIME); /* DataD over: the spot 51 away was reached at once, the two farther are flown to */
    FILTER_EDICTS(e, e->inuse && e->owner == caster && e->movetype == MOVETYPE_FLYMISSILE)
        flying += e->s.model && !(e->svflags & SVF_NOCLIENT);
    T_EQ(flying, 2u);
    mit_run(10);
    FILTER_EDICTS(u, u == caster || mit_is_image(u, caster))
        FOR_LOOP(i, 3) found += Vector2_distance(&u->s.origin2, spots + i) < 0.5f;
    T_EQ(found, 3u);
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict != caster) continue;
        if (evt->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && evt->value == G_OrderId("stop")) stop_at = (int32_t)i;
        if (evt->type == EVENT_PLAYER_UNIT_SUMMON && !evt->source) null_at = (int32_t)i, nulls++;
    }
    T_EQ(nulls, 1u);
    T_ASSERT(stop_at >= 0 && null_at > stop_at);
    mit_end(&fix);
}

/* #3349: the first spot is on the Blademaster's left, the next ones follow clockwise, and he takes one of them. Rows of
 * tools/parity/probes/image-circle.j: an image for each spot in the order 1.29.2 made them, from where he stood. Ours
 * began at the top of the circle whichever way he faced. */
TEST(wc3_mirror_image_timing, the_circle_turns_with_the_blademaster) {
    static struct { uint32_t images; float facing; vec2_t at, spots[4]; } const casts[] = {
        { 1, 45, { 0, 0 }, { { -112, 16 }, { 48, -144 } } },
        { 1, 110, { 40, 70 }, { { -152, -118 }, { 104, -22 } } },
        { 2, 0, { 0, 0 }, { { -16, 48 }, { 80, -112 }, { -144, -112 } } },
        { 2, 300, { 0, 0 }, { { 80, -16 }, { -16, -176 }, { -144, -16 } } },
        { 3, 0, { 5, 9 }, { { -21, 71 }, { 107, -57 }, { -21, -185 }, { -149, -57 } } },
        { 3, 200, { 27, 30 }, { { 21, -174 }, { -139, -110 }, { -75, 50 }, { 85, -14 } } },
    };
    FOR_LOOP(k, sizeof(casts) / sizeof(*casts)) {
        mitFix_t fix;
        edict_t *caster = mit_begin(&fix, casts[k].images), *made[4] = { NULL };
        uint32_t n = 0, his = 0;
        G_TestPopAbilityConfig(); /* missiles so slow that none lands in the frame the images are made in */
        T_ASSERT(G_TestPushAbilityConfig("[AOmi]\nOrder=mirrorimage\nMissilespeed=100\n"));
        caster->s.origin2 = casts[k].at, caster->s.origin.x = casts[k].at.x, caster->s.origin.y = casts[k].at.y;
        caster->facing = caster->s.angle = DEG2RAD(casts[k].facing);
        gi.LinkEntity(caster);
        T_ASSERT(unit_issueimmediateorder(caster, "mirrorimage"));
        for (uint32_t i = 0; i < 20 && !n; i++) {
            mit_run(1);
            FILTER_EDICTS(u, n < 4 && mit_is_image(u, caster)) made[n++] = u;
        }
        T_EQ(n, casts[k].images + 1);
        FOR_LOOP(i, n) {
            vec2_t const off = Vector2_sub(&made[i]->s.origin2, &casts[k].at);
            T_FEQ(off.x, casts[k].spots[i].x, 0.5f);
            T_FEQ(off.y, casts[k].spots[i].y, 0.5f);
        }
        mit_run(25);
        T_EQ(mit_images(caster), casts[k].images);
        FOR_LOOP(i, n) {
            vec2_t const off = Vector2_sub(&caster->s.origin2, &casts[k].at);
            his += Vector2_distance(&off, casts[k].spots + i) < 0.5f && !mit_is_image(made[i], caster);
        }
        T_EQ(his, 1u); /* he stands where the one image went */
        mit_end(&fix);
    }
}

/* A game saved while the missiles fly keeps them: each still lands its image, and the Blademaster's brings it back. */
TEST(wc3_mirror_image_timing, missiles_in_flight_survive_save_load) {
    cstring_t file = Test_TempPath("wc3-mirror-image-missiles.bin");
    mitFix_t fix;
    edict_t *caster = mit_begin(&fix, 2), *self = NULL;
    uint32_t const from = level.events.write;

    T_ASSERT(unit_issueimmediateorder(caster, "mirrorimage"));
    while (!mit_count(caster, from, EVENT_PLAYER_UNIT_SPELL_EFFECT, 0) && G_Time() < MIT_START + 2000) mit_run(1);
    FILTER_EDICTS(e, e->inuse && e->think == mirror_image_think && e->goalentity == caster) self = e;
    T_NOT_NULL(self);
    if (self) {
        T_ASSERT(WriteGame(file));
        self->think = NULL, self->owner = NULL;
        T_ASSERT(ReadGame(file));
        T_ASSERT(self->think == mirror_image_think);
        T_ASSERT(S_SpellChannelOwner(self) == caster);
        T_ASSERT(caster->s.renderfx & RF_HIDDEN);
        mit_run(MIT_DELAY / FRAMETIME); /* and again with missiles in the air (#1483) */
        self = NULL;
        FILTER_EDICTS(e, e->inuse && e->owner == caster && e->movetype == MOVETYPE_FLYMISSILE) self = e;
        T_NOT_NULL(self);
        T_ASSERT(WriteGame(file));
        if (self) self->currentmove = NULL, self->owner = NULL;
        T_ASSERT(ReadGame(file));
        T_ASSERT(self && self->currentmove && S_SpellChannelOwner(self) == caster);
        mit_run(10);
        T_EQ(mit_images(caster), 2u);
        FILTER_EDICTS(e, mit_is_image(e, caster)) T_ASSERT(!(e->s.renderfx & RF_HIDDEN)); /* his spot's is gone (#3080) */
        T_ASSERT(!(caster->s.renderfx & RF_HIDDEN));
        T_ASSERT(!G_UnitHasFlag(caster, UNIT_FLAG_PAUSED));
    }
    remove(file);
    mit_end(&fix);
}

#endif
