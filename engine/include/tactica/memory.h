#ifndef TACTICA_MEMORY_H
#define TACTICA_MEMORY_H

#include <stdint.h>

/*
 * Fixed main-RAM arenas reserved at boot. Normal play never calls malloc.
 * The capacities match the PSP-1000 budget in docs/02-psp-graphics-and-memory.md.
 */
typedef enum {
    TAC_ARENA_DISPLAY = 0,
    TAC_ARENA_CONTENT,
    TAC_ARENA_BATTLE,
    TAC_ARENA_METADATA,
    TAC_ARENA_STAGING,
    TAC_ARENA_AUDIO,
    TAC_ARENA_UI_SAVE,
    TAC_ARENA_SPARE,
    TAC_ARENA_COUNT
} tac_arena_id;

typedef struct {
    const char *name;
    uint8_t *base;
    uint32_t capacity;
    uint32_t used;
} tac_arena;

void tac_arena_init(tac_arena *arena, void *base, uint32_t capacity, const char *name);
void tac_arena_reset(tac_arena *arena);
void *tac_arena_alloc(tac_arena *arena, uint32_t size, uint32_t align);

int tac_mem_init(void);
void tac_mem_shutdown(void);
tac_arena *tac_mem_arena(tac_arena_id id);
void *tac_mem_alloc(tac_arena_id id, uint32_t size, uint32_t align);
uint32_t tac_mem_total_capacity(void);

#endif
