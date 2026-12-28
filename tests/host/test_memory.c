#include <stdint.h>
#include <stdio.h>

#include "tactica/memory.h"

#define TAC_KIB (1024u)

#define CHECK(condition, message)                                              \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "memory test failed: %s (line %d)\n", (message),   \
                    __LINE__);                                                 \
            return 1;                                                          \
        }                                                                      \
    } while (0)

static const uint32_t EXPECTED_CAPACITY[TAC_ARENA_COUNT] = {
    128u * TAC_KIB,
    2048u * TAC_KIB,
    512u * TAC_KIB,
    512u * TAC_KIB,
    1024u * TAC_KIB,
    768u * TAC_KIB,
    384u * TAC_KIB,
    1024u * TAC_KIB
};

static int test_small_arena(void)
{
    uint8_t buffer[256];
    tac_arena arena;
    void *p1;
    void *p2;
    void *p3;

    tac_arena_init(&arena, buffer, sizeof(buffer), "test");
    CHECK(arena.used == 0u, "new arena is empty");

    p1 = tac_arena_alloc(&arena, 10u, 16u);
    CHECK(p1 == (void *)buffer, "first aligned allocation starts at base");
    CHECK(arena.used == 10u, "used tracks raw bytes");
    p2 = tac_arena_alloc(&arena, 1u, 16u);
    CHECK(p2 == (void *)(buffer + 16), "second allocation is 16-byte aligned");
    CHECK(arena.used == 17u, "used after second allocation");
    p3 = tac_arena_alloc(&arena, 8u, 16u);
    CHECK(p3 == (void *)(buffer + 32), "third allocation is 16-byte aligned");
    CHECK(arena.used == 40u, "used after third allocation");

    CHECK(tac_arena_alloc(&arena, 256u, 16u) == NULL, "overflow returns NULL");
    CHECK(arena.used == 40u, "failed allocation leaves used unchanged");
    CHECK(tac_arena_alloc(&arena, 8u, 0u) == NULL, "zero alignment rejected");
    CHECK(tac_arena_alloc(&arena, 8u, 3u) == NULL, "non-power-of-two alignment rejected");
    CHECK(tac_arena_alloc(&arena, 0u, 16u) == NULL, "zero size rejected");

    tac_arena_reset(&arena);
    CHECK(arena.used == 0u, "reset clears used bytes");
    CHECK(tac_arena_alloc(&arena, 256u, 1u) == (void *)buffer,
          "full arena can be allocated after reset");
    CHECK(tac_arena_alloc(&arena, 1u, 1u) == NULL, "full arena rejects another byte");
    return 0;
}

static int test_boot_budget(void)
{
    uint32_t expected_total = 0u;
    uint32_t sum = 0u;
    int id;
    tac_arena *display;
    tac_arena *content;
    void *block;

    for (id = 0; id < TAC_ARENA_COUNT; id++) {
        expected_total += EXPECTED_CAPACITY[id];
    }
    CHECK(expected_total == 6400u * TAC_KIB, "budget table is 6,400 KiB");

    CHECK(tac_mem_init() == 0, "tac_mem_init succeeds");
    CHECK(tac_mem_total_capacity() == expected_total, "total capacity matches budget");

    for (id = 0; id < TAC_ARENA_COUNT; id++) {
        tac_arena *arena = tac_mem_arena((tac_arena_id)id);
        CHECK(arena != NULL, "arena exists");
        CHECK(arena->capacity == EXPECTED_CAPACITY[id], "arena capacity matches budget");
        CHECK((((uintptr_t)arena->base) & 15u) == 0u, "arena base is 16-byte aligned");
        if (id != TAC_ARENA_DISPLAY) {
            CHECK(arena->used == 0u, "non-display arena starts unused");
        }
        sum += arena->capacity;
    }
    CHECK(sum == expected_total, "arena capacities sum to total");

    display = tac_mem_arena(TAC_ARENA_DISPLAY);
    CHECK(display->used == display->capacity, "display list is carved at boot");
    CHECK(display->capacity == 128u * TAC_KIB, "display list is 128 KiB");

    content = tac_mem_arena(TAC_ARENA_CONTENT);
    block = tac_mem_alloc(TAC_ARENA_CONTENT, 128u, 16u);
    CHECK(block != NULL, "arena allocation succeeds");
    CHECK(content->used == 128u, "arena used updates");
    CHECK((((uintptr_t)block) & 15u) == 0u, "allocation is 16-byte aligned");
    CHECK(tac_mem_alloc(TAC_ARENA_CONTENT, 2048u * TAC_KIB, 16u) == NULL,
          "over-budget allocation fails");
    CHECK(tac_mem_arena(TAC_ARENA_COUNT) == NULL, "invalid arena id returns NULL");

    tac_mem_shutdown();
    CHECK(tac_mem_arena(TAC_ARENA_DISPLAY)->base == NULL, "shutdown clears arenas");
    CHECK(tac_mem_total_capacity() == 0u, "shutdown clears total");
    return 0;
}

int main(void)
{
    if (test_small_arena() != 0) {
        return 1;
    }
    if (test_boot_budget() != 0) {
        return 1;
    }
    printf("memory test ok\n");
    return 0;
}
