#include <stdio.h>
#include <string.h>

#include "m2_fixture.h"
#include "tactica/map.h"

#define CHECK(condition, message)                                              \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "map test failed: %s (line %d)\n", (message),      \
                    __LINE__);                                                 \
            return 1;                                                          \
        }                                                                      \
    } while (0)

static tac_reach_map g_reach;
static tac_map_heap g_heap;
static uint16_t g_dist[TAC_MAP_MAX_TILES];

static tac_grid make_grid(uint8_t *cells, uint16_t width, uint16_t height)
{
    tac_grid grid;

    grid.width = width;
    grid.height = height;
    grid.cells = cells;
    grid.terrains = FX_TERRAINS;
    grid.terrain_count = 5u;
    return grid;
}

static int test_mixed_costs_blocking_and_paths(void)
{
    uint8_t cells[6 * 5];
    uint8_t occ[6 * 5];
    tac_grid grid;
    uint16_t path[16];
    int count;

    memset(cells, FX_PLAIN, sizeof(cells));
    memset(occ, TAC_TILE_FREE, sizeof(occ));
    /* Plain 6x5, start (1,2), mov 5 on foot. */
    cells[2 * 6 + 2] = FX_FOREST; /* (2,2) */
    cells[2 * 6 + 3] = FX_HILL;   /* (3,2) */
    cells[2 * 6 + 4] = FX_WATER;  /* (4,2) */
    cells[1 * 6 + 2] = FX_WALL;   /* (2,1) */
    occ[3 * 6 + 2] = TAC_TILE_ENEMY; /* (2,3) blocks */
    occ[1 * 6 + 1] = TAC_TILE_ALLY;  /* (1,1) passable, not a destination */
    grid = make_grid(cells, 6u, 5u);

    tac_map_reach(&grid, occ, 1, 2, TAC_MOVE_FOOT, 5u, &g_reach);
    CHECK(g_reach.start_tile == (uint16_t)(2 * 6 + 1), "start tile recorded");
    CHECK(g_reach.mov == 5u, "mov recorded");
    CHECK(g_reach.dist[2 * 6 + 1] == 0u, "start distance is zero");
    CHECK(g_reach.parent[2 * 6 + 1] == TAC_REACH_NO_PARENT, "start has no parent");

    CHECK(g_reach.dist[2 * 6 + 2] == 2u, "forest entry costs 2");
    CHECK(g_reach.parent[2 * 6 + 2] == (uint16_t)(2 * 6 + 1), "forest parent is start");
    CHECK(g_reach.dist[2 * 6 + 3] == 4u, "hill behind forest costs 4");
    CHECK(g_reach.parent[2 * 6 + 3] == (uint16_t)(2 * 6 + 2), "hill parent is forest");
    CHECK(g_reach.dist[2 * 6 + 4] == TAC_MAP_INF, "water is unreachable on foot");
    CHECK(g_reach.parent[2 * 6 + 4] == TAC_REACH_NO_PARENT, "water has no parent");
    CHECK(g_reach.dist[1 * 6 + 2] == TAC_MAP_INF, "wall is unreachable");
    CHECK(g_reach.dist[3 * 6 + 2] == TAC_MAP_INF, "enemy tile blocks entry");
    CHECK(g_reach.parent[3 * 6 + 2] == TAC_REACH_NO_PARENT, "enemy tile has no parent");

    CHECK(g_reach.dist[1 * 6 + 1] == 1u, "ally tile is passable");
    CHECK(g_reach.dist[0 * 6 + 0] == 3u, "corner costs three plain steps");
    CHECK(g_reach.parent[0 * 6 + 0] == (uint16_t)(0 * 6 + 1),
          "equal-cost parent comes from first inserted predecessor");
    CHECK(g_reach.parent[0 * 6 + 1] == (uint16_t)(1 * 6 + 1) ||
              g_reach.parent[0 * 6 + 1] == (uint16_t)(0 * 6 + 2),
          "corner predecessor has cost 2");

    CHECK(tac_map_is_destination(&g_reach, occ, 6, 5, 1, 2) == 1,
          "start tile is a destination");
    CHECK(tac_map_is_destination(&g_reach, occ, 6, 5, 2, 2) == 1,
          "empty reachable tile is a destination");
    CHECK(tac_map_is_destination(&g_reach, occ, 6, 5, 3, 2) == 1,
          "hill tile is a destination");
    CHECK(tac_map_is_destination(&g_reach, occ, 6, 5, 1, 1) == 0,
          "ally tile is not a destination");
    CHECK(tac_map_is_destination(&g_reach, occ, 6, 5, 2, 3) == 0,
          "enemy tile is not a destination");
    CHECK(tac_map_is_destination(&g_reach, occ, 6, 5, 4, 2) == 0,
          "water tile is not a destination");
    CHECK(tac_map_is_destination(&g_reach, occ, 6, 5, 6, 0) == 0,
          "out of bounds is not a destination");

    count = tac_map_path(&g_reach, 6, 5, 1, 2, 3, 2, path, 16);
    CHECK(count == 3, "path to hill has three tiles");
    CHECK(path[0] == (uint16_t)(2 * 6 + 1) && path[1] == (uint16_t)(2 * 6 + 2) &&
              path[2] == (uint16_t)(2 * 6 + 3),
          "path runs start, forest, hill");

    count = tac_map_path(&g_reach, 6, 5, 1, 2, 0, 0, path, 16);
    CHECK(count == 4, "path to corner has four tiles");
    CHECK(path[0] == (uint16_t)(2 * 6 + 1) && path[count - 1] == 0u,
          "corner path includes start and destination");

    count = tac_map_path(&g_reach, 6, 5, 1, 2, 1, 2, path, 16);
    CHECK(count == 1 && path[0] == (uint16_t)(2 * 6 + 1),
          "staying path is the start tile alone");

    CHECK(tac_map_path(&g_reach, 6, 5, 1, 2, 2, 3, path, 16) == -1,
          "blocked enemy tile has no path");
    CHECK(tac_map_path(&g_reach, 6, 5, 1, 2, 4, 2, path, 16) == -1,
          "impassable water has no path");
    CHECK(tac_map_path(&g_reach, 6, 5, 1, 2, 9, 2, path, 16) == -1,
          "out of bounds destination has no path");
    CHECK(tac_map_path(&g_reach, 6, 5, 0, 0, 3, 2, path, 16) == -1,
          "wrong start coordinates are rejected");
    CHECK(tac_map_path(&g_reach, 6, 5, 1, 2, 3, 2, path, 2) == -1,
          "small output buffer is rejected");
    CHECK(tac_map_path(&g_reach, 6, 5, 1, 2, 3, 2, NULL, 16) == -1,
          "NULL output is rejected");

    /* A flyer crosses water, a foot unit does not. */
    tac_map_reach(&grid, NULL, 1, 2, TAC_MOVE_FLYER, 3u, &g_reach);
    CHECK(g_reach.dist[2 * 6 + 4] == 3u, "flyer crosses forest, hill and water at cost 1 each");
    CHECK(g_reach.dist[2 * 6 + 3] == 2u, "flyer reaches hill in two steps");
    CHECK(tac_map_is_destination(&g_reach, NULL, 6, 5, 4, 2) == 1,
          "flyer can stop on water");
    return 0;
}

static int test_equal_cost_ties(void)
{
    uint8_t cells[3 * 3];
    tac_grid grid;
    uint16_t path[8];
    int count;

    memset(cells, FX_PLAIN, sizeof(cells));
    grid = make_grid(cells, 3u, 3u);
    tac_map_reach(&grid, NULL, 1, 1, TAC_MOVE_FOOT, 2u, &g_reach);

    CHECK(g_reach.dist[0] == 2u && g_reach.dist[2] == 2u &&
              g_reach.dist[6] == 2u && g_reach.dist[8] == 2u,
          "all four corners cost 2");
    CHECK(g_reach.parent[0] == 1u, "north-west parent is the north neighbour");
    CHECK(g_reach.parent[2] == 1u, "north-east parent is the north neighbour");
    CHECK(g_reach.parent[8] == 5u, "south-east parent is the east neighbour");
    CHECK(g_reach.parent[6] == 7u, "south-west parent is the south neighbour");

    count = tac_map_path(&g_reach, 3, 3, 1, 1, 2, 2, path, 8);
    CHECK(count == 3 && path[0] == 4u && path[1] == 5u && path[2] == 8u,
          "path follows deterministic parents");
    return 0;
}

static int test_weighted_route_choice(void)
{
    uint8_t cells[5 * 5];
    tac_grid grid;
    uint16_t path[16];
    int count;
    int i;
    int through_forest = 0;

    memset(cells, FX_PLAIN, sizeof(cells));
    cells[2 * 5 + 1] = FX_FOREST;
    cells[2 * 5 + 2] = FX_FOREST;
    cells[2 * 5 + 3] = FX_FOREST;
    grid = make_grid(cells, 5u, 5u);
    tac_map_reach(&grid, NULL, 0, 2, TAC_MOVE_FOOT, 6u, &g_reach);

    CHECK(g_reach.dist[2 * 5 + 1] == 2u, "forest neighbour costs 2 directly");
    CHECK(g_reach.dist[2 * 5 + 2] == 4u, "second forest costs 4");
    CHECK(g_reach.dist[2 * 5 + 4] == 6u, "detour beats the straight forest line");
    CHECK(g_reach.parent[2 * 5 + 4] == (uint16_t)(1 * 5 + 4),
          "destination parent is the tile above it");
    count = tac_map_path(&g_reach, 5, 5, 0, 2, 4, 2, path, 16);
    CHECK(count == 7, "detour path has seven tiles");
    CHECK(path[0] == (uint16_t)(2 * 5 + 0) && path[count - 1] == (uint16_t)(2 * 5 + 4),
          "detour path includes start and destination");
    for (i = 0; i < count; i++) {
        if (path[i] == (uint16_t)(2 * 5 + 2)) {
            through_forest = 1;
        }
    }
    CHECK(through_forest == 0, "detour path avoids the heavy forest interior");
    CHECK(tac_map_path(&g_reach, 5, 5, 0, 2, 2, 2, path, 16) == 3,
          "shorter path to second forest is still found");
    return 0;
}

static int test_distance_field(void)
{
    uint8_t cells[6 * 4];
    uint8_t sources[6 * 4];
    tac_grid grid;
    int i;

    memset(cells, FX_PLAIN, sizeof(cells));
    memset(sources, 0, sizeof(sources));
    cells[1 * 6 + 2] = FX_WATER; /* (2,1) */
    cells[2 * 6 + 2] = FX_WATER; /* (2,2) */
    cells[3 * 6 + 2] = FX_WALL;  /* (2,3) */
    cells[0 * 6 + 1] = FX_FOREST; /* (1,0) */
    grid = make_grid(cells, 6u, 4u);

    sources[0 * 6 + 0] = 1u; /* source (0,0) */
    sources[3 * 6 + 5] = 1u; /* source (5,3) */
    tac_map_distance_field(&grid, sources, TAC_MOVE_FOOT, g_dist, &g_heap);

    CHECK(g_dist[0] == 0u, "first source is zero");
    CHECK(g_dist[3 * 6 + 5] == 0u, "second source is zero");
    CHECK(g_dist[1] == 2u, "distance uses forest cost 2");
    CHECK(g_dist[2] == 3u, "gap row gives distance 3");
    CHECK(g_dist[1 * 6 + 1] == 2u, "plain tile below forest has distance 2");
    CHECK(g_dist[1 * 6 + 2] == TAC_MAP_INF, "water stays unreachable");
    CHECK(g_dist[2 * 6 + 2] == TAC_MAP_INF, "second water tile stays unreachable");
    CHECK(g_dist[3 * 6 + 2] == TAC_MAP_INF, "wall stays unreachable");
    CHECK(g_dist[0 * 6 + 5] == 3u, "column above second source costs 3");
    CHECK(g_dist[0 * 6 + 4] == 4u, "nearest source wins on the right side");
    CHECK(g_dist[0 * 6 + 3] == 4u, "left source wins for (3,0)");
    CHECK(g_dist[3 * 6 + 3] == 2u, "plain distance near second source");
    CHECK(g_dist[1 * 6 + 4] == 3u, "plain tile two left and one up");
    CHECK(g_dist[1 * 6 + 3] == 4u, "terrain cost is summed around the wall");
    CHECK(g_dist[3 * 5 + 0] == 3u, "left source reaches bottom-left in 3");

    memset(sources, 0, sizeof(sources));
    tac_map_distance_field(&grid, sources, TAC_MOVE_FOOT, g_dist, &g_heap);
    for (i = 0; i < 6 * 4; i++) {
        CHECK(g_dist[i] == TAC_MAP_INF, "no sources means infinity everywhere");
    }
    tac_map_distance_field(&grid, NULL, TAC_MOVE_FOOT, g_dist, &g_heap);
    CHECK(g_dist[0] == TAC_MAP_INF, "NULL sources means infinity");

    /* Units do not block: every plain tile gets a value. */
    sources[1 * 6 + 2] = 1u;
    cells[1 * 6 + 2] = FX_PLAIN;
    cells[2 * 6 + 2] = FX_PLAIN;
    cells[3 * 6 + 2] = FX_PLAIN;
    tac_map_distance_field(&grid, sources, TAC_MOVE_FOOT, g_dist, &g_heap);
    CHECK(g_dist[1 * 6 + 2] == 0u, "source on former water tile");
    CHECK(g_dist[2 * 6 + 2] == 1u, "field passes through former water tile");
    CHECK(g_dist[3 * 6 + 2] == 2u, "field passes through former wall tile");

    /* Flyer ignores water and wall costs. */
    memset(sources, 0, sizeof(sources));
    sources[0] = 1u;
    cells[1 * 6 + 2] = FX_WATER;
    cells[2 * 6 + 2] = FX_WATER;
    cells[3 * 6 + 2] = FX_WALL;
    tac_map_distance_field(&grid, sources, TAC_MOVE_FLYER, g_dist, &g_heap);
    CHECK(g_dist[2 * 6 + 2] == 4u, "flyer distance is Manhattan over water");
    return 0;
}

static int test_attack_helpers(void)
{
    uint8_t flags[8 * 8];
    int count;
    int x;
    int y;

    CHECK(tac_map_attack_range(5, 5, 5, 5, 1, 1) == 0, "same tile is out of range 1");
    CHECK(tac_map_attack_range(5, 5, 6, 5, 1, 1) == 1, "adjacent is range 1");
    CHECK(tac_map_attack_range(5, 5, 7, 5, 2, 2) == 1, "distance 2 is range 2..2");
    CHECK(tac_map_attack_range(5, 5, 6, 5, 2, 2) == 0, "adjacent is outside 2..2");
    CHECK(tac_map_attack_range(5, 5, 8, 5, 2, 2) == 0, "distance 3 is outside 2..2");
    CHECK(tac_map_attack_range(5, 5, 6, 6, 1, 2) == 1, "diagonal distance 2");
    CHECK(tac_map_attack_range(5, 5, 4, 6, 1, 2) == 1, "negative dx counts");
    CHECK(tac_map_attack_range(5, 5, 5, 5, 3, 2) == 0, "inverted range never matches");

    memset(flags, 0, sizeof(flags));
    tac_map_attack_tiles(8, 8, 4, 4, 1, 1, flags);
    count = 0;
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            count += flags[y * 8 + x];
        }
    }
    CHECK(count == 4, "range 1 marks four neighbours");
    CHECK(flags[4 * 8 + 3] == 1u && flags[4 * 8 + 5] == 1u &&
              flags[3 * 8 + 4] == 1u && flags[5 * 8 + 4] == 1u,
          "range 1 marks the right neighbours");
    CHECK(flags[4 * 8 + 4] == 0u, "center is not marked");
    CHECK(flags[3 * 8 + 3] == 0u, "diagonal is not marked for range 1");

    memset(flags, 0, sizeof(flags));
    tac_map_attack_tiles(8, 8, 4, 4, 2, 2, flags);
    count = 0;
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            count += flags[y * 8 + x];
        }
    }
    CHECK(count == 8, "range 2 marks eight tiles");
    CHECK(flags[2 * 8 + 4] == 1u && flags[6 * 8 + 4] == 1u &&
              flags[4 * 8 + 2] == 1u && flags[4 * 8 + 6] == 1u &&
              flags[3 * 8 + 3] == 1u,
          "range 2 includes the diagonal ring");

    memset(flags, 0, sizeof(flags));
    tac_map_attack_tiles(8, 8, 0, 0, 1, 2, flags);
    count = 0;
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            count += flags[y * 8 + x];
        }
    }
    CHECK(count == 5, "corner range 1..2 marks five in-bounds tiles");
    CHECK(flags[0] == 0u, "center stays clear in the corner case");
    CHECK(flags[1] == 1u && flags[8] == 1u && flags[2] == 1u &&
              flags[16] == 1u && flags[9] == 1u,
          "corner range marks the expected five tiles");

    /* Existing flag bits are kept when a tile is marked again. */
    memset(flags, 0, sizeof(flags));
    flags[0] = 3u;
    tac_map_attack_tiles(8, 8, 0, 0, 1, 2, flags);
    CHECK(flags[0] == 3u, "attack_tiles ORs into existing flags");
    CHECK(flags[1] == 1u, "attack_tiles sets new flags");

    memset(flags, 0, sizeof(flags));
    tac_map_attack_tiles(8, 8, 4, 4, 3, 2, flags);
    tac_map_attack_tiles(8, 8, 4, 4, 1, 1, NULL);
    CHECK(flags[4 * 8 + 3] == 0u, "inverted range marks nothing");
    return 0;
}

static int test_camera_behaviour(void)
{
    tac_camera camera;

    tac_camera_init(&camera, 384, 256, 320, 240);
    CHECK(camera.x == 0 && camera.y == 0, "camera starts at origin");
    CHECK(camera.max_x == 64 && camera.max_y == 16, "camera clamp bounds");

    CHECK(tac_camera_follow(&camera, 19, 12, 16, 384, 256, 320, 240) == 0,
          "camera stays still inside viewport");
    CHECK(camera.x == 0 && camera.y == 0, "camera unchanged inside viewport");
    CHECK(tac_camera_follow(&camera, 20, 12, 16, 384, 256, 320, 240) == 1,
          "camera follows one tile at column 20");
    CHECK(camera.x == 16 && camera.y == 0, "camera x steps by one tile");
    tac_camera_follow(&camera, 23, 14, 16, 384, 256, 320, 240);
    CHECK(camera.x == 64 && camera.y == 0, "camera x clamps at max");
    tac_camera_follow(&camera, 23, 15, 16, 384, 256, 320, 240);
    CHECK(camera.y == 16, "camera y scrolls on the last row");
    tac_camera_follow(&camera, 0, 0, 16, 384, 256, 320, 240);
    CHECK(camera.x == 0 && camera.y == 0, "camera returns to origin");

    camera.x = 999;
    camera.y = -50;
    tac_camera_clamp(&camera, 384, 256, 320, 240);
    CHECK(camera.x == 64 && camera.y == 0, "clamp fixes out-of-range camera");

    tac_camera_init(&camera, 128, 128, 320, 240);
    CHECK(camera.max_x == 0 && camera.max_y == 0, "small map has no camera range");
    CHECK(tac_camera_follow(&camera, 7, 7, 16, 128, 128, 320, 240) == 0,
          "small map camera never moves");

    tac_camera_init(&camera, 384, 256, 288, 240);
    CHECK(camera.max_x == 96, "forecast viewport widens camera range");
    tac_camera_follow(&camera, 23, 12, 16, 384, 256, 288, 240);
    CHECK(camera.x == 96, "forecast camera clamps at 96");
    return 0;
}

static int test_guards(void)
{
    uint8_t cells[16];
    tac_grid grid;
    int i;

    CHECK(tac_map_in_bounds(4, 4, 0, 0) == 1, "origin is in bounds");
    CHECK(tac_map_in_bounds(4, 4, 3, 3) == 1, "far corner is in bounds");
    CHECK(tac_map_in_bounds(4, 4, 4, 0) == 0, "x == width is out of bounds");
    CHECK(tac_map_in_bounds(4, 4, 0, -1) == 0, "negative y is out of bounds");
    CHECK(tac_map_in_bounds(0, 4, 0, 0) == 0, "zero width has no bounds");

    tac_map_reach(NULL, NULL, 0, 0, TAC_MOVE_FOOT, 4u, &g_reach);
    CHECK(g_reach.start_tile == TAC_REACH_NO_PARENT, "NULL grid has no start");
    for (i = 0; i < 16; i++) {
        CHECK(g_reach.dist[i] == TAC_MAP_INF, "NULL grid distances are infinite");
    }
    tac_map_reach(NULL, NULL, 0, 0, TAC_MOVE_FOOT, 4u, NULL);

    memset(cells, FX_PLAIN, sizeof(cells));
    grid = make_grid(cells, 4u, 4u);
    tac_map_reach(&grid, NULL, -1, 0, TAC_MOVE_FOOT, 4u, &g_reach);
    CHECK(g_reach.start_tile == TAC_REACH_NO_PARENT, "negative start has no start tile");
    CHECK(g_reach.dist[0] == TAC_MAP_INF, "negative start reaches nothing");
    tac_map_reach(&grid, NULL, 4, 0, TAC_MOVE_FOOT, 4u, &g_reach);
    CHECK(g_reach.dist[0] == TAC_MAP_INF, "x == width start reaches nothing");
    tac_map_reach(&grid, NULL, 0, 0, TAC_MOVE_FOOT, 4u, &g_reach);
    CHECK(g_reach.dist[15] == TAC_MAP_INF,
          "movement budget limits distance");
    CHECK(tac_map_is_destination(&g_reach, NULL, 4, 4, 3, 3) == 0,
          "tile beyond movement is not a destination");
    CHECK(tac_map_is_destination(NULL, NULL, 4, 4, 0, 0) == 0,
          "NULL reach is not a destination");

    grid.width = 0u;
    tac_map_reach(&grid, NULL, 0, 0, TAC_MOVE_FOOT, 4u, &g_reach);
    CHECK(g_reach.dist[0] == TAC_MAP_INF, "zero width grid reaches nothing");
    grid = make_grid(cells, 65u, 4u);
    tac_map_reach(&grid, NULL, 0, 0, TAC_MOVE_FOOT, 4u, &g_reach);
    CHECK(g_reach.dist[0] == TAC_MAP_INF, "oversized grid is rejected");

    grid = make_grid(cells, 4u, 4u);
    tac_map_distance_field(NULL, NULL, TAC_MOVE_FOOT, g_dist, &g_heap);
    CHECK(g_dist[0] == TAC_MAP_INF, "NULL grid distance is infinite");
    tac_map_distance_field(&grid, NULL, TAC_MOVE_FOOT, g_dist, &g_heap);
    CHECK(g_dist[0] == TAC_MAP_INF, "empty field starts infinite");
    grid.width = 0u;
    tac_map_distance_field(&grid, NULL, TAC_MOVE_FOOT, g_dist, &g_heap);
    CHECK(g_dist[0] == TAC_MAP_INF, "zero width distance field is infinite");
    return 0;
}

int main(void)
{
    if (test_mixed_costs_blocking_and_paths() != 0) {
        return 1;
    }
    if (test_equal_cost_ties() != 0) {
        return 1;
    }
    if (test_weighted_route_choice() != 0) {
        return 1;
    }
    if (test_distance_field() != 0) {
        return 1;
    }
    if (test_attack_helpers() != 0) {
        return 1;
    }
    if (test_camera_behaviour() != 0) {
        return 1;
    }
    if (test_guards() != 0) {
        return 1;
    }
    printf("map test ok\n");
    return 0;
}
