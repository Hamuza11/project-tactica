#ifndef TACTICA_MAP_H
#define TACTICA_MAP_H

#include <stdint.h>

#include "tactica/defs.h"

typedef struct {
    int32_t x;
    int32_t y;
    int32_t max_x;
    int32_t max_y;
} tac_camera;

void tac_camera_init(tac_camera *camera, int32_t map_px_w, int32_t map_px_h,
                     int32_t viewport_w, int32_t viewport_h);
void tac_camera_clamp(tac_camera *camera, int32_t map_px_w, int32_t map_px_h,
                      int32_t viewport_w, int32_t viewport_h);
int tac_camera_follow(tac_camera *camera, int32_t tile_x, int32_t tile_y,
                      int32_t tile_size, int32_t map_px_w, int32_t map_px_h,
                      int32_t viewport_w, int32_t viewport_h);

/* Grid view used by the map algorithms. */
typedef struct {
    uint16_t width;
    uint16_t height;
    const uint8_t *cells; /* terrain index per tile */
    const tac_terrain_def *terrains;
    uint8_t terrain_count;
} tac_grid;

#define TAC_MAP_INF 0xFFFFu
#define TAC_TILE_FREE 0u
#define TAC_TILE_ENEMY 1u  /* blocked */
#define TAC_TILE_ALLY 2u   /* passable, not a destination */
#define TAC_REACH_NO_PARENT 0xFFFFu

typedef struct {
    uint16_t tile[TAC_MAP_MAX_TILES];
    uint16_t cost[TAC_MAP_MAX_TILES];
    uint32_t order[TAC_MAP_MAX_TILES];
    uint16_t pos[TAC_MAP_MAX_TILES];
    uint16_t size;
    uint32_t next_order;
} tac_map_heap;

typedef struct {
    uint16_t dist[TAC_MAP_MAX_TILES];
    uint16_t parent[TAC_MAP_MAX_TILES];
    uint16_t start_tile;
    uint8_t mov;
    tac_map_heap heap;
} tac_reach_map;

int tac_map_in_bounds(int width, int height, int x, int y);

/* Dijkstra reachable set. occupancy is width*height TAC_TILE_* values or NULL. */
void tac_map_reach(const tac_grid *grid, const uint8_t *occupancy, int start_x,
                   int start_y, uint8_t move_type, uint8_t mov,
                   tac_reach_map *out);
int tac_map_is_destination(const tac_reach_map *reach, const uint8_t *occupancy,
                           int width, int height, int x, int y);
/* Rebuild the path from start to destination. Returns tile count or -1. */
int tac_map_path(const tac_reach_map *reach, int width, int height, int start_x,
                 int start_y, int dest_x, int dest_y, uint16_t *out_tiles,
                 int cap);
/* Terrain-only distance from the source tiles; units do not block. */
void tac_map_distance_field(const tac_grid *grid, const uint8_t *sources,
                            uint8_t move_type, uint16_t *out_dist,
                            tac_map_heap *heap);
int tac_map_attack_range(int from_x, int from_y, int to_x, int to_y,
                         int min_range, int max_range);
/* Mark tiles within range of a center by OR-ing 1 into flags. */
void tac_map_attack_tiles(int width, int height, int center_x, int center_y,
                          int min_range, int max_range, uint8_t *flags);

#endif
