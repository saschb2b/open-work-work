#ifndef t_jass_memory_h
#define t_jass_memory_h
#ifdef BZ_TESTS

/* The map script's VM saved to memory and loaded from it again, for tests of what a save keeps of a script. */
#include "t_utils.h"

#define JASS_MEMORY_BYTES (1u << 18) // bytes; more than the VM of any test's script writes

typedef struct {
    uint8_t bytes[JASS_MEMORY_BYTES];
    uint32_t size, at;
} jassMemory_t;

static inline bool jass_memory_write(void *context, void *data, uint32_t size) {
    jassMemory_t *memory = context;
    if (size > sizeof(memory->bytes) - memory->size) return false;
    memcpy(memory->bytes + memory->size, data, size);
    memory->size += size;
    return true;
}

static inline bool jass_memory_read(void *context, void *data, uint32_t size) {
    jassMemory_t *memory = context;
    if (size > memory->size - memory->at) return false;
    memcpy(data, memory->bytes + memory->at, size);
    memory->at += size;
    return true;
}

/* False when the VM could not be written, or not be read again to the last byte. */
static inline bool jass_memory_reload(void) {
    static jassMemory_t memory;
    memory.size = memory.at = 0;
    return jass_writesnapshot(level.vm, &(jassSnapshot_t){ &memory, jass_memory_write }) &&
           jass_readsnapshot(level.vm, &(jassSnapshot_t){ &memory, jass_memory_read }) && memory.at == memory.size;
}

#endif
#endif
