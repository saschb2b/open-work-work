/* t_attack_enclosed_gate.c — a unit ordered onto a gate that closes a walled room walks to the gate's outer face and
 * attacks it (issue #629, NightElfX01's north prison gate DTg1). The chase's field was seeded at the stand cell
 * nearest the gate's centre; a gate four cells deep has its centre cell in the inner half, so for a 3x3-cell mover
 * (collision 32: Archers, Riflemen) that cell lay inside the room, every unit outside read "unreachable" and stood
 * still for good. 1.29.2's units walk up to the gate and break it. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
void unit_stand(edict_t *self);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

#define EG_CELLS 16 // pathing cells a side; 32 world units each over a 512-unit world
#define EG_CELL 32.0f // world units per pathing cell (512 / EG_CELLS)
#define EG_RANGE 128.0f // world units; the attacker's reach, enough to hit the gate from its outer face
#define EG_FRAMES 400 // thinks; 40 s, far more than the 300-unit walk takes at 270 a second

/* The room: walls on columns 4 and 11 and row 15, closed at the bottom by the gate's cells (columns 5..10, rows
 * 8..11, four deep like DTg1). Its inside (columns 5..10, rows 12..14) fits a 3x3 mover and no way leads in. */
static void eg_room(uint8_t *map) {
    FOR_LOOP(y, EG_CELLS) FOR_LOOP(x, EG_CELLS) {
        bool const side = (x == 4 || x == 11) && y >= 8;
        bool const top = y == 15 && x >= 4 && x <= 11;
        bool const gate = x >= 5 && x <= 10 && y >= 8 && y <= 11;
        map[y * EG_CELLS + x] = side || top || gate ? CM_PATHING_UNWALKABLE : 0;
    }
}

/* A debris gate (DTg1's target type) at the centre of the gate cells' columns and of the gate's third row, the cell
 * an even-height footprint is centred on. */
static edict_t *eg_gate(void) {
    static DestructableData_t const data = { .file = "Doodads/TestGate.mdx", .walkable = false };
    edict_t *gate = G_Spawn();
    gate->class_id = MAKEFOURCC('D','T','g','1');
    gate->data.DestructableData = &data;
    G_AddDestructable(gate);
    G_GetDestructable(gate)->placement_solid = true;
    gate->health.value = gate->health.max_value = 500.0f;
    gate->targtype = TARG_DEBRIS;
    gate->s.origin2 = (vec2_t){ 8.0f * EG_CELL, 10.5f * EG_CELL };
    gate->s.origin.x = gate->s.origin2.x;
    gate->s.origin.y = gate->s.origin2.y;
    return gate;
}

/* An attacker of player 0 south of the room with the given collision, ordered onto the gate. */
static edict_t *eg_attacker(edict_t *gate, float collision) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('e','a','r','c'), 8.0f * EG_CELL, 1.5f * EG_CELL);
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->collision = collision;
    ent->unitinfo.MoveSpeed = 270.0f;
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_DEBRIS;
    ent->unit_state->attack1.range = EG_RANGE;
    unit_stand(ent);
    gi.LinkEntity(ent);
    T_ASSERT(S_OrderAttack(ent, gate));
    return ent;
}

static void eg_world(uint8_t *map) {
    reset_entities();
    setup_test_world();
    eg_room(map);
    CM_SetupTestPathmap(EG_CELLS, EG_CELLS, map);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {0.0f, 0.0f}, .max = {EG_CELLS * EG_CELL, EG_CELLS * EG_CELL}));
}

/* Runs the attacker's thinks and the routing jobs until it reaches its gate or EG_FRAMES pass. */
static void eg_run(edict_t *ent, edict_t *gate) {
    FOR_LOOP(frame, EG_FRAMES) {
        ent->currentmove->think(ent);
        CM_ProcessPathJobs(4096);
        if (Vector2_distance(&ent->s.origin2, &gate->s.origin2) - ent->collision <= EG_RANGE)
            return;
    }
}

TEST(wc3_attack_enclosed_gate, a_collision_32_attacker_walks_to_the_gates_outer_face) {
    uint8_t map[EG_CELLS * EG_CELLS];
    eg_world(map);
    edict_t *gate = eg_gate();
    vec2_t const authored = gate->s.origin2;
    edict_t *ent = eg_attacker(gate, 32.0f);
    float const start = ent->s.origin2.y;

    eg_run(ent, gate);

    T_ASSERT(ent->s.origin2.y > start + 3.0f * EG_CELL);
    T_ASSERT(Vector2_distance(&ent->s.origin2, &gate->s.origin2) - ent->collision <= EG_RANGE);
    T_ASSERT(ent->s.origin2.y < 8.0f * EG_CELL); /* outside the room, below the gate */
    T_ASSERT(ent->goalentity == gate);
    T_FEQ(gate->s.origin2.x, authored.x, 0.01f);
    T_FEQ(gate->s.origin2.y, authored.y, 0.01f);
}

/* The collision-31 Footman's 2x2 footprint tied the room and the outside and took the outside: it always walked. */
TEST(wc3_attack_enclosed_gate, a_collision_31_attacker_still_walks_to_the_gate) {
    uint8_t map[EG_CELLS * EG_CELLS];
    eg_world(map);
    edict_t *gate = eg_gate();
    edict_t *ent = eg_attacker(gate, 31.0f);

    eg_run(ent, gate);

    T_ASSERT(Vector2_distance(&ent->s.origin2, &gate->s.origin2) - ent->collision <= EG_RANGE);
    T_ASSERT(ent->s.origin2.y < 8.0f * EG_CELL);
}
#endif
