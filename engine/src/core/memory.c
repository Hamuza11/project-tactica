#include "tactica/memory.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define TAC_KIB (1024u)

static const struct {
    const char *name;
    uint32_t capacity;
} ARENA_DEFS[TAC_ARENA_COUNT] = {
    { "display_list", 128u * TAC_KIB },
    { "content", 2048u * TAC_KIB },
    { "battle", 512u * TAC_KIB },
    { "metadata", 512u * TAC_KIB },
    { "staging", 1024u * TAC_KIB },
    { "audio", 768u * TAC_KIB },
    { "ui_save", 384u * TAC_KIB },
    { "scene_spare", 1024u * TAC_KIB }
};

static tac_arena g_arenas[TAC_ARENA_COUNT];
static uint8_t *g_block;
static uint32_t g_total_capacity;
static int g_ready;

static int is_power_of_two(uint32_t value)
{
    return value != 0u && (value & (value - 1u)) == 0u;
}

void tac_arena_init(tac_arena *arena, void *base, uint32_t capacity, const char *name)
{
    if (arena == NULL) {
        return;
    }
    arena->name = name;
    arena->base = (uint8_t *)base;
    arena->capacity = capacity;
    arena->used = 0u;
}

void tac_arena_reset(tac_arena *arena)
{
    if (arena != NULL) {
        arena->used = 0u;
    }
}

void *tac_arena_alloc(tac_arena *arena, uint32_t size, uint32_t align)
{
    uintptr_t base;
    uintptr_t current;
    uintptr_t aligned;
    uint32_t offset;

    if (arena == NULL || arena->base == NULL || size == 0u ||
        !is_power_of_two(align)) {
        return NULL;
    }

    base = (uintptr_t)arena->base;
    current = base + (uintptr_t)arena->used;
    aligned = (current + (uintptr_t)(align - 1u)) & ~(uintptr_t)(align - 1u);
    if (aligned < current) {
        return NULL;
    }
    offset = (uint32_t)(aligned - base);
    if (offset > arena->capacity || size > arena->capacity - offset) {
        return NULL;
    }

    arena->used = offset + size;
    return (void *)aligned;
}

int tac_mem_init(void)
{
    uint32_t total;
    uint32_t offset;
    uint8_t *raw;
    uintptr_t aligned;
    tac_arena_id id;

    if (g_ready) {
        return 0;
    }

    total = 0u;
    for (id = (tac_arena_id)0; id < TAC_ARENA_COUNT; id = (tac_arena_id)(id + 1)) {
        if (ARENA_DEFS[id].capacity > 0xFFFFFFFFu - total) {
            return -1;
        }
        total += ARENA_DEFS[id].capacity;
    }

    raw = (uint8_t *)malloc((size_t)total + 16u);
    if (raw == NULL) {
        return -1;
    }
    aligned = ((uintptr_t)raw + 15u) & ~(uintptr_t)15u;

    g_block = raw;
    g_total_capacity = total;
    offset = 0u;
    for (id = (tac_arena_id)0; id < TAC_ARENA_COUNT; id = (tac_arena_id)(id + 1)) {
        tac_arena_init(&g_arenas[id], (uint8_t *)(aligned + (uintptr_t)offset),
                       ARENA_DEFS[id].capacity, ARENA_DEFS[id].name);
        offset += ARENA_DEFS[id].capacity;
    }
    g_ready = 1;

    if (tac_arena_alloc(&g_arenas[TAC_ARENA_DISPLAY],
                        ARENA_DEFS[TAC_ARENA_DISPLAY].capacity, 16u) == NULL) {
        tac_mem_shutdown();
        return -1;
    }
    return 0;
}

void tac_mem_shutdown(void)
{
    if (g_block != NULL) {
        free(g_block);
    }
    memset(g_arenas, 0, sizeof(g_arenas));
    g_block = NULL;
    g_total_capacity = 0u;
    g_ready = 0;
}

tac_arena *tac_mem_arena(tac_arena_id id)
{
    if ((int)id < 0 || id >= TAC_ARENA_COUNT) {
        return NULL;
    }
    return &g_arenas[id];
}

void *tac_mem_alloc(tac_arena_id id, uint32_t size, uint32_t align)
{
    return tac_arena_alloc(tac_mem_arena(id), size, align);
}

uint32_t tac_mem_total_capacity(void)
{
    return g_total_capacity;
}
